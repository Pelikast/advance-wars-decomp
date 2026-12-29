/*
 * Opening scene with three horizontal bands: reveal with flashes, squash the bands into lines,
 * and merge the lines.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "ai.h"
#include "title.h"
#include "lib.h"

/* Low byte of the outside-window control: layers shown outside the windows. */
struct WindowOutsideBits
{
    u8 bg0 : 1;
    u8 bg1 : 1;
    u8 bg2 : 1;
    u8 bg3 : 1;
    u8 sprites : 1;
    u8 blend : 1;
    u8 unused : 2;
};

extern u8 gBandFlashScript;
extern u16 gBandPictureTilemap[];
extern u16 *gBandLineScrollBuffers[2];
extern s16 gBandLineScrollBuffer2;
extern s16 gBandSquashHeights[];

extern u8 gBandLineSprite;
extern s16 gBandLineDistances[];
extern u8 gBandsSquashScript;
extern u8 gBandLinesScript;

/* Vertical geometry of the three bands of the opening scene. */
#define BAND_HALF_HEIGHT       24 /* half height of a band in screen lines */
#define BAND_SPACING           56 /* lines between band centers and stride of the line buffer */
#define BAND_TILE_HEIGHT       6  /* band height in tile rows */
#define BAND_TILE_SPACING      7  /* same distance as BAND_SPACING, in tile rows */
#define BAND_BUFFER_CENTER     25 /* line of the center of a band in the per-line scroll buffer */
#define BAND_BLANK_TILEMAP_ROW 51 /* row of the gap between two bands, shown to hide a band */

/* White flash that reveals a band, and the slow scroll of the band pictures. */
#define BAND_WIPE_FRAMES            10
#define BAND_WIPE_START_HALF_HEIGHT 4
#define BAND_WIPE_GROWTH            ((BAND_HALF_HEIGHT - BAND_WIPE_START_HALF_HEIGHT) / BAND_WIPE_FRAMES)
#define BAND_WIPE_STEP_X            (SCREEN_WIDTH / BAND_WIPE_FRAMES)
#define BLEND_MAX_BRIGHTNESS        16 /* full brightening: the flash is white */
#define BAND_SCROLL_STEP            24 /* pixels scrolled by the fast background each frame */
#define BAND_MIDDLE_SCROLL_OFFSET   0x70

/* Screen lines where the per-line interrupt handlers switch band. */
#define BAND_MIDDLE_LINE 52
#define BAND_BOTTOM_LINE 108

/* Timing of the scene that reveals the bands and of the squash into lines. */
#define BAND_REVEAL_INTERVAL      27 /* frames between the reveals of two bands */
#define BAND_WINDOWS_CLOSE_FRAMES 8  /* frames left when the reveal windows are closed */
#define BAND_SQUASH_FRAMES        27 /* frames the bands take to squash into lines */

/* Tilemaps and tiles of the band pictures and of the band backgrounds. */
#define TILEMAP_WIDTH              32
#define SCREEN_TILE_ROWS           20
#define BAND_BLANK_TILE            0x3C0
#define BAND_BACKGROUND_TILES_VRAM 0x06008000
#define BAND_BACKGROUND_TILES_SIZE 0x800
#define CO_PICTURE_TILES           0x140 /* tiles used by one CO picture, and its offset in the tilemap */
#define PALETTE_BYTES              0x20  /* bytes of a 16-color palette */
#define TILEMAP_PALETTE_BANK(n)    ((n) << 12)

/* Interrupt handlers run in Thumb mode: bit 0 of the handler address must be set. */
#define THUMB_HANDLER(function) ((s32) & (function) + 1)

/* Color blending effects of the blend control register. */
enum
{
    BLEND_NONE = 0,
    BLEND_TRANSLUCENT = 1,
    BLEND_BRIGHTEN = 2,
    BLEND_DARKEN = 3
};

#define BAND_LINE_SCROLL_BUFFER0_ADDR 0x02000000

#define BAND_LINE_FADE_FRAMES     16
#define BAND_LINE_HOLD_FRAMES     24
#define BAND_MERGED_HOLD_FRAMES   15
#define BAND_LINE_MERGE_THRESHOLD 4

#define BAND_LINE_TOP_Y    21
#define BAND_LINE_MIDDLE_Y 77
#define BAND_LINE_BOTTOM_Y 133

#define BAND_BLEND_WEIGHT 8

/* Sprite attributes of the three line sprites and of the merged line. */
#define BAND_LINE_SPRITE_ATTR_1      0x1000
#define BAND_LINE_SPRITE_ATTR_2      0x2000
#define BAND_LINE_SPRITE_ATTR_3      0x3000
#define BAND_LINE_SPRITE_ATTR_MERGE  0x5000
#define BAND_LINE_SPRITE_ATTR_MERGED 0x5C00

#define OBJ_PALETTE_OFFSET           0x200
#define OPENING_SPRITE_PALETTE_BYTES (7 * PALETTE_BYTES)
#define OPENING_SPRITE_TILES_VRAM    0x06010000

#define OPENING_MERGE_START_POSITION (-0xCA)

#define BAND_SQUASH_START_FRAME 19
#define BAND_MERGE_START_FRAME  46

/*
 * Sets up the windows and the full brightening used to reveal a horizontal band with a white
 * flash, and prepares the task that opens and fades the window. The task may be null to set only
 * the display.
 */
void InitBandFlash(struct Task *task)
{
    if (task != NULL)
    {
        task->work.bandFlash.timer = BAND_WIPE_FRAMES;
        task->work.bandFlash.halfHeight = BAND_WIPE_START_HALF_HEIGHT;
    }

    ResetBlendRegisters();

    gBlendCnt.effect = BLEND_BRIGHTEN;
    gBlendCnt.firstTargetBg0 = 1;
    gBlendCnt.firstTargetBg1 = 1;
    gBlendCnt.firstTargetBg2 = 1;
    gBlendCnt.firstTargetBg3 = 1;
    gBlendCnt.firstTargetSprites = 1;

    gBlendCnt.secondTargetBg0 = 0;
    gBlendCnt.secondTargetBg1 = 0;
    gBlendCnt.secondTargetBg2 = 0;
    gBlendCnt.secondTargetBg3 = 0;
    gBlendCnt.secondTargetSprites = 0;

    gBlendBrightness = BLEND_MAX_BRIGHTNESS;

    gDispCnt.window0Enabled = 1;
    gDispCnt.window1Enabled = 1;

    gWindowInside.window0Bg0 = 1;
    gWindowInside.window0Bg1 = 1;
    gWindowInside.window0Bg2 = 1;
    gWindowInside.window0Bg3 = 1;
    gWindowInside.window0Sprites = 0;
    gWindowInside.window0Blend = 1;

    gWindowInside.window1Bg0 = 1;
    gWindowInside.window1Bg1 = 1;
    gWindowInside.window1Bg2 = 1;
    gWindowInside.window1Bg3 = 1;
    gWindowInside.window1Sprites = 0;
    gWindowInside.window1Blend = 0;

    ((struct WindowOutsideBits *)&gWindowOutside)->bg0 = 0;
    ((struct WindowOutsideBits *)&gWindowOutside)->bg1 = 0;
    ((struct WindowOutsideBits *)&gWindowOutside)->bg2 = 0;
    ((struct WindowOutsideBits *)&gWindowOutside)->bg3 = 0;
    ((struct WindowOutsideBits *)&gWindowOutside)->sprites = 1;
    ((struct WindowOutsideBits *)&gWindowOutside)->blend = 0;

    gWindow0Left = 0;
    gWindow0Top = 0;
    gWindow0Right = 0;
    gWindow0Bottom = 0;
}

/*
 * Opens window 0 across the screen from the left or the right while the band grows in height.
 * Once the whole band is revealed, sets the timer for the fade and removes this handler.
 */
void UpdateBandFlashWipe(struct Task *task)
{
    if (task->work.bandFlash.fromLeft != 0)
    {
        gWindow0Left = 0;
        gWindow0Top = task->work.bandFlash.y - task->work.bandFlash.halfHeight;
        gWindow0Right = task->work.bandFlash.x;
        gWindow0Bottom = task->work.bandFlash.y + task->work.bandFlash.halfHeight;
    }
    else
    {
        gWindow0Left = task->work.bandFlash.x;
        gWindow0Top = task->work.bandFlash.y - task->work.bandFlash.halfHeight;
        gWindow0Right = SCREEN_WIDTH;
        gWindow0Bottom = task->work.bandFlash.y + task->work.bandFlash.halfHeight;
    }
    task->work.bandFlash.halfHeight += BAND_WIPE_GROWTH;
    task->work.bandFlash.x += task->work.bandFlash.stepX;
    if (--task->work.bandFlash.timer < 0)
    {
        task->work.bandFlash.timer = BLEND_MAX_BRIGHTNESS;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Fades the white flash away, then extends window 1 down to the bottom of the revealed band so
 * that the band stays visible for the rest of the scene.
 */
void UpdateBandFlashFade(struct Task *task)
{
    task->work.bandFlash.timer--;
    gBlendBrightness = task->work.bandFlash.timer;
    if (task->work.bandFlash.timer == 0)
    {
        gWindow1Left = 0;
        gWindow1Top = 0;
        gWindow1Right = SCREEN_WIDTH;
        gWindow1Bottom = task->work.bandFlash.y + BAND_HALF_HEIGHT;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Screen-line interrupt handler: sets the horizontal scroll of the top band and arms the handler
 * of the middle band at the first line below it.
 */
void SetTopBandScroll(void)
{
    gBg1ScrollX = gOpeningScenePosition / 4;
    gBg3ScrollX = (0 - gFrameCounter) * BAND_SCROLL_STEP;
    SetVCountLine(BAND_MIDDLE_LINE);
    SetVCountHandler(THUMB_HANDLER(SetMiddleBandScroll));
}

/*
 * Screen-line interrupt handler: scrolls the middle band in the opposite direction and arms the
 * handler of the bottom band at the first line below it.
 */
void SetMiddleBandScroll(void)
{
    REG_BG1HOFS = BAND_MIDDLE_SCROLL_OFFSET - gOpeningScenePosition / 4;
    REG_BG3HOFS = gFrameCounter * BAND_SCROLL_STEP;
    SetVCountLine(BAND_BOTTOM_LINE);
    SetVCountHandler(THUMB_HANDLER(SetBottomBandScroll));
}

/*
 * Screen-line interrupt handler: sets the scroll of the bottom band and arms the top band handler
 * again for the next frame, in vertical blank.
 */
void SetBottomBandScroll(void)
{
    REG_BG1HOFS = gOpeningScenePosition / 4;
    REG_BG3HOFS = (0 - gFrameCounter) * BAND_SCROLL_STEP;
    SetVCountLine(SCREEN_HEIGHT);
    SetVCountHandler(THUMB_HANDLER(SetTopBandScroll));
}

/*
 * Sets up the opening scene with three horizontal bands, each with a CO picture and a fast-
 * scrolling background, all hidden at first.
 */
void InitBandsRevealScene(struct Task *task)
{
    task->work.bandsScene.duration = GetOpeningSceneDuration(gOpeningSceneIndex++);
    task->work.bandsScene.timer = 0;
    gOpeningScenePosition = 0;
    SetupBackgrounds(&gDefaultBackgroundSetup);
    ClearBgTile(BAND_BLANK_TILE);
    ResetWindowRegisters();
    ResetBlendRegisters();
    FillTilemapRect(&gBg1TilemapBuffer, 0, 0, TILEMAP_WIDTH, SCREEN_TILE_ROWS, BAND_BLANK_TILE);
    ClearBg3TilemapBuffer();
    gDispCnt.showBg0 = 0;
    gDispCnt.showBg1 = 1;
    gDispCnt.showBg2 = 0;
    gDispCnt.showBg3 = 1;
    LoadCoBgPicture(1, 0, 0);
    LoadCoBgPicture(2, CO_PICTURE_TILES, 1);
    LoadCoBgPicture(4, 2 * CO_PICTURE_TILES, 2);
    DrawTilemapRect(&gBg1TilemapBuffer, gBandPictureTilemap, 0, 0, 0);
    DrawTilemapRect(&gBg1TilemapBuffer, gBandPictureTilemap, 0, BAND_TILE_SPACING,
                    CO_PICTURE_TILES + TILEMAP_PALETTE_BANK(1));
    DrawTilemapRect(&gBg1TilemapBuffer, gBandPictureTilemap, 0, 2 * BAND_TILE_SPACING,
                    2 * CO_PICTURE_TILES + TILEMAP_PALETTE_BANK(2));
    QueueCopy(&gBandBackgroundTiles, BAND_BACKGROUND_TILES_VRAM, BAND_BACKGROUND_TILES_SIZE);
    LoadPalette(&gBandBackgroundPalettes, 3 * PALETTE_BYTES, PALETTE_BYTES);
    LoadPalette(&gBandBackgroundPalettes + PALETTE_BYTES, 4 * PALETTE_BYTES, PALETTE_BYTES);
    LoadPalette(&gBandBackgroundPalettes + 3 * PALETTE_BYTES, 5 * PALETTE_BYTES, PALETTE_BYTES);
    DrawTilemapRect_ScreenUtil(&gBg3TilemapBuffer, &gBandBackgroundTilemap, 0, 0, BAND_TILE_HEIGHT,
                               TILEMAP_PALETTE_BANK(3));
    DrawTilemapRect_ScreenUtil(&gBg3TilemapBuffer, &gBandBackgroundTilemap, 0, BAND_TILE_SPACING,
                               BAND_TILE_HEIGHT, TILEMAP_PALETTE_BANK(4));
    DrawTilemapRect_ScreenUtil(&gBg3TilemapBuffer, &gBandBackgroundTilemap, 0, 2 * BAND_TILE_SPACING,
                               BAND_TILE_HEIGHT, TILEMAP_PALETTE_BANK(5));
    RequestBg1TilemapUpdate();
    RequestBg3TilemapUpdate();
    SetVCountLine(SCREEN_HEIGHT);
    SetVCountHandler(THUMB_HANDLER(SetTopBandScroll));
    InitBandFlash(0);
}

/*
 * Reveals the three CO bands one after another (every 27 frames), advancing the background
 * scroll and closing the windows shortly before the end.
 */
void UpdateBandsRevealScene(struct Task *task)
{
    struct Task *flash;
    s16 timer;

    timer = task->work.bandsScene.timer;
    switch (timer)
    {
    case 0:
        flash = CreateTask(&gBandFlashScript, 0);
        flash->work.bandFlash.fromLeft = 1;
        flash->work.bandFlash.x = 0;
        flash->work.bandFlash.y = BAND_HALF_HEIGHT;
        flash->work.bandFlash.stepX = BAND_WIPE_STEP_X;
        break;
    case BAND_REVEAL_INTERVAL:
        flash = CreateTask(&gBandFlashScript, 0);
        flash->work.bandFlash.fromLeft = 0;
        flash->work.bandFlash.x = SCREEN_WIDTH;
        flash->work.bandFlash.y = BAND_HALF_HEIGHT + BAND_SPACING;
        flash->work.bandFlash.stepX = -BAND_WIPE_STEP_X;
        break;
    case 2 * BAND_REVEAL_INTERVAL:
        flash = CreateTask(&gBandFlashScript, 0);
        flash->work.bandFlash.fromLeft = 1;
        flash->work.bandFlash.x = 0;
        flash->work.bandFlash.y = BAND_HALF_HEIGHT + 2 * BAND_SPACING;
        flash->work.bandFlash.stepX = BAND_WIPE_STEP_X;
        break;
    }
    task->work.bandsScene.timer++;
    gOpeningScenePosition -= 1;
    if (task->work.bandsScene.duration == BAND_WINDOWS_CLOSE_FRAMES)
    {
        gWindow0Left = 0;
        gWindow0Top = 0;
        gWindow0Right = 0;
        gWindow0Bottom = 0;
        gWindow1Left = 0;
        gWindow1Top = 0;
        gWindow1Right = 0;
        gWindow1Bottom = 0;
    }
    if (--task->work.bandsScene.duration < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Per-line interrupt handler: sets the vertical scroll of backgrounds 1 and 3 for the next screen
 * line from the buffer of the frame being displayed.
 */
void SetBandLineScroll(void)
{
    u16 nextLine = REG_VCOUNT + 1;
    u16 *buffer = gBandLineScrollBuffers[gFrameCounter & 1];

    REG_BG1VOFS = buffer[nextLine];
    REG_BG3VOFS = buffer[nextLine];
}

/*
 * Clears the two per-line scroll buffers, installs the per-line handler and sets a 27-frame timer
 * for flattening the bands.
 */
void InitBandsSquash(struct Task *task)
{
    u16 **buffers;
    s16 *scrollBufferA;
    s16 *scrollBufferB;
    s32 handler;
    s32 zero;
    s32 count;

    buffers = gBandLineScrollBuffers;
    scrollBufferA = (s16 *)BAND_LINE_SCROLL_BUFFER0_ADDR;
    buffers[0] = (u16 *)BAND_LINE_SCROLL_BUFFER0_ADDR;
    scrollBufferB = &gBandLineScrollBuffer2;
    buffers[1] = (u16 *)&gBandLineScrollBuffer2;
    handler = THUMB_HANDLER(SetBandLineScroll);
    zero = 0;
    count = SCREEN_HEIGHT - 1;
    do
    {
        *scrollBufferA = zero;
        *scrollBufferB = zero;
        scrollBufferB += 1;
        scrollBufferA += 1;
        count -= 1;
    } while (count >= 0);
    SetHBlankHandler(handler);
    gWindow0Left = 0;
    gWindow0Top = 0;
    gWindow0Right = SCREEN_WIDTH;
    gWindow0Bottom = 1;
    task->work.bandsScene.timer = BAND_SQUASH_FRAMES;
}

/*
 * Fills the per-line scroll buffer of the next frame so that the three bands are squashed
 * vertically, each to the half height read from a table for the current frame.
 */
void UpdateBandsSquash(struct Task *task)
{
    s16(*buffer)[BAND_SPACING];
    s32 halfHeight;
    s32 i;
    s32 scroll;

    halfHeight = gBandSquashHeights[task->work.bandsScene.timer];
    buffer = (s16(*)[BAND_SPACING])gBandLineScrollBuffers[1 - (gFrameCounter & 1)];

    for (i = -BAND_BUFFER_CENTER; i < BAND_HALF_HEIGHT; i++)
    {
        buffer[0][BAND_BUFFER_CENTER + i] = BAND_BLANK_TILEMAP_ROW - BAND_BUFFER_CENTER - i;
        buffer[1][BAND_BUFFER_CENTER + i] = BAND_BLANK_TILEMAP_ROW - BAND_SPACING - BAND_BUFFER_CENTER - i;
        buffer[2][BAND_BUFFER_CENTER + i] =
            BAND_BLANK_TILEMAP_ROW - 2 * BAND_SPACING - BAND_BUFFER_CENTER - i;
    }

    for (i = -halfHeight; i < halfHeight; i++)
    {
        scroll = (i * BAND_HALF_HEIGHT) / halfHeight - i;
        buffer[0][BAND_BUFFER_CENTER + i] = scroll;
        buffer[1][BAND_BUFFER_CENTER + i] = scroll;
        buffer[2][BAND_BUFFER_CENTER + i] = scroll;
    }

    if (--task->work.bandsScene.timer == 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Sets up transparency and the y positions of the three line sprites that replace the flattened
 * bands.
 */
void InitBandLines(struct Task *task)
{
    ResetBlendRegisters();

    gBlendCnt.effect = BLEND_TRANSLUCENT;
    gBlendCnt.firstTargetBg0 = 0;
    gBlendCnt.firstTargetBg1 = 0;
    gBlendCnt.firstTargetBg2 = 0;
    gBlendCnt.firstTargetBg3 = 0;
    gBlendCnt.firstTargetSprites = 1;

    gBlendCnt.secondTargetBg0 = 0;
    gBlendCnt.secondTargetBg1 = 1;
    gBlendCnt.secondTargetBg2 = 0;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendCnt.secondTargetSprites = 0;

    gBlendWeightA = BAND_BLEND_WEIGHT;
    gBlendWeightB = BAND_BLEND_WEIGHT;
    ((struct WindowOutsideBits *)&gWindowOutside)->blend = 1;

    task->work.bandLines.timer = BAND_LINE_FADE_FRAMES;
    task->work.bandLines.topY = BAND_LINE_TOP_Y;
    task->work.bandLines.middleY = BAND_LINE_MIDDLE_Y;
    task->work.bandLines.bottomY = BAND_LINE_BOTTOM_Y;
}

/*
 * Blends from the flattened bands to three line sprites, then hides and clears backgrounds 1 and
 * 3.
 */
void UpdateBandLinesFadeIn(struct Task *task)
{
    u32 weight;
    s16 topY;
    s16 bottomY;

    task->work.bandLines.topY = BAND_LINE_TOP_Y;
    task->work.bandLines.middleY = BAND_LINE_MIDDLE_Y;
    task->work.bandLines.bottomY = BAND_LINE_BOTTOM_Y;
    DrawSprite(0, BAND_LINE_MIDDLE_Y, &gBandLineSprite, BAND_LINE_SPRITE_ATTR_2);
    topY = (s16)task->work.bandLines.topY;
    DrawSprite(0, topY, &gBandLineSprite, BAND_LINE_SPRITE_ATTR_1);
    bottomY = (s16)task->work.bandLines.bottomY;
    DrawSprite(0, bottomY, &gBandLineSprite, BAND_LINE_SPRITE_ATTR_3);
    gBlendWeightB = weight = *(u16 *)&task->work.bandLines.timer;
    gBlendWeightA = BLEND_MAX_BRIGHTNESS - weight;
    weight = weight - 1;
    *(u16 *)&task->work.bandLines.timer = weight;
    if ((s16)weight < 0)
    {
        gDispCnt.showBg1 = 0;
        gDispCnt.showBg3 = 0;
        FillTilemapRect(&gBg1TilemapBuffer, 0, 0, TILEMAP_WIDTH, SCREEN_TILE_ROWS, BAND_BLANK_TILE);
        ClearBg3TilemapBuffer();
        RequestBg1TilemapUpdate();
        RequestBg3TilemapUpdate();
        *(u16 *)&task->work.bandLines.timer = BAND_LINE_HOLD_FRAMES;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Draws the three lines with the outer two moving towards the middle one, following a distance
 * table.
 */
void UpdateBandLinesMerge(struct Task *task)
{
    s32 distance;
    s32 attr;
    s32 remaining;
    s16 timerValue;

    distance = gBandLineDistances[task->work.bandLines.timer];
    timerValue = task->work.bandLines.timer;
    if (timerValue > BAND_LINE_MERGE_THRESHOLD)
    {
        attr = BAND_LINE_SPRITE_ATTR_2;
    }
    else
    {
        attr = BAND_LINE_SPRITE_ATTR_MERGE;
    }
    DrawSprite(0, *(s16 *)&task->work.bandLines.middleY, &gBandLineSprite, attr);
    DrawSprite(0, (s16)(task->work.bandLines.middleY - distance), &gBandLineSprite, BAND_LINE_SPRITE_ATTR_1);
    DrawSprite(0, (s16)(task->work.bandLines.middleY + distance), &gBandLineSprite, BAND_LINE_SPRITE_ATTR_3);
    remaining = (s32) * (u16 *)&task->work.bandLines.timer - 1;
    *(u16 *)&task->work.bandLines.timer = remaining;
    if ((remaining << 16) < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
        task->work.bandLines.timer = BAND_MERGED_HOLD_FRAMES;
    }
}

/* Removes the per-line and screen-line interrupt handlers used to scroll the bands. */
void ClearBandScrollHandlers(void)
{
    SetHBlankHandler(0);
    SetVCountHandler(0);
}

/* Draws the single merged line until its timer ends. */
void UpdateMergedBandLine(struct Task *task)
{
    s32 remaining;

    DrawSprite(0, *(s16 *)&task->work.bandLines.middleY, &gBandLineSprite, BAND_LINE_SPRITE_ATTR_MERGED);
    remaining = (s32) * (u16 *)&task->work.bandLines.timer - 1;
    *(u16 *)&task->work.bandLines.timer = remaining;
    if ((remaining << 16) < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Sets up the opening scene where the three CO bands, already visible, will flatten into lines and
 * merge.
 */
void InitBandsMergeScene(struct Task *task)
{
    s32 zero;

    task->work.bandsScene.duration = GetOpeningSceneDuration(gOpeningSceneIndex++);
    zero = 0;
    gOpeningScenePosition = OPENING_MERGE_START_POSITION;
    task->work.bandsScene.timer = zero;

    SetBgTilesetAddress(&gBg0Cnt, zero);
    SetBgTilesetAddress(&gBg1Cnt, zero);
    SetBgTilesetAddress(&gBg2Cnt, 0x8000);
    SetBgTilesetAddress(&gBg3Cnt, 0x8000);

    SetBgTilemapAddress(&gBg0Cnt, 0x7000);
    SetBgTilemapAddress(&gBg1Cnt, 0xF000);
    SetBgTilemapAddress(&gBg2Cnt, 0x7800);
    SetBgTilemapAddress(&gBg3Cnt, 0xF800);

    RLUnCompVram(&gOpeningSpriteTiles, OPENING_SPRITE_TILES_VRAM);
    LoadPalette(&gOpeningSpritePalettes, OBJ_PALETTE_OFFSET, OPENING_SPRITE_PALETTE_BYTES);
    ClearBgTile(BAND_BLANK_TILE);
    ResetWindowRegisters();
    ResetBlendRegisters();
    FillTilemapRect(&gBg1TilemapBuffer, 0, 0, TILEMAP_WIDTH, SCREEN_TILE_ROWS, BAND_BLANK_TILE);
    ClearBg3TilemapBuffer();

    gDispCnt.showBg0 = 0;
    gDispCnt.showBg1 = 1;
    gDispCnt.showBg2 = 0;
    gDispCnt.showBg3 = 1;

    LoadCoBgPicture(1, 0, 0);
    LoadCoBgPicture(4, 2 * CO_PICTURE_TILES, 2);
    LoadCoBgPicture(2, CO_PICTURE_TILES, 1);

    DrawTilemapRect(&gBg1TilemapBuffer, gBandPictureTilemap, 0, 0, zero);
    DrawTilemapRect(&gBg1TilemapBuffer, gBandPictureTilemap, 0, BAND_TILE_SPACING,
                    CO_PICTURE_TILES + TILEMAP_PALETTE_BANK(1));
    DrawTilemapRect(&gBg1TilemapBuffer, gBandPictureTilemap, 0, 2 * BAND_TILE_SPACING,
                    2 * CO_PICTURE_TILES + TILEMAP_PALETTE_BANK(2));

    QueueCopy(&gBandBackgroundTiles, BAND_BACKGROUND_TILES_VRAM, BAND_BACKGROUND_TILES_SIZE);

    LoadPalette(&gBandBackgroundPalettes, 3 * PALETTE_BYTES, PALETTE_BYTES);
    LoadPalette(&gBandBackgroundPalettes + PALETTE_BYTES, 4 * PALETTE_BYTES, PALETTE_BYTES);
    LoadPalette(&gBandBackgroundPalettes + 3 * PALETTE_BYTES, 5 * PALETTE_BYTES, PALETTE_BYTES);

    DrawTilemapRect_ScreenUtil(&gBg3TilemapBuffer, &gBandBackgroundTilemap, 0, 0, BAND_TILE_HEIGHT,
                               TILEMAP_PALETTE_BANK(3));
    DrawTilemapRect_ScreenUtil(&gBg3TilemapBuffer, &gBandBackgroundTilemap, 0, BAND_TILE_SPACING,
                               BAND_TILE_HEIGHT, TILEMAP_PALETTE_BANK(4));
    DrawTilemapRect_ScreenUtil(&gBg3TilemapBuffer, &gBandBackgroundTilemap, 0, 2 * BAND_TILE_SPACING,
                               BAND_TILE_HEIGHT, TILEMAP_PALETTE_BANK(5));

    RequestBg1TilemapUpdate();
    RequestBg3TilemapUpdate();
    SetVCountLine(SCREEN_HEIGHT);
    SetVCountHandler(THUMB_HANDLER(SetTopBandScroll));

    gDispCnt.window0Enabled = 1;

    gWindowInside.window0Bg0 = 0;
    gWindowInside.window0Bg1 = 0;
    gWindowInside.window0Bg2 = 0;
    gWindowInside.window0Bg3 = 0;
    gWindowInside.window0Sprites = 0;

    ((struct WindowOutsideBits *)&gWindowOutside)->bg0 = 1;
    ((struct WindowOutsideBits *)&gWindowOutside)->bg1 = 1;
    ((struct WindowOutsideBits *)&gWindowOutside)->bg2 = 1;
    ((struct WindowOutsideBits *)&gWindowOutside)->bg3 = 1;
    ((struct WindowOutsideBits *)&gWindowOutside)->sprites = 1;
}

/*
 * Runs the band merging scene: starts the squash at frame 19 and the line animation at frame 46,
 * until the scene time ends.
 */
void UpdateBandsMergeScene(struct Task *task)
{
    s16 timer;
    s32 remaining;

    gOpeningScenePosition -= 1;
    timer = task->work.bandsScene.timer;
    switch (timer)
    {
    case BAND_SQUASH_START_FRAME:
        CreateTask(&gBandsSquashScript, 0);
        break;
    case BAND_MERGE_START_FRAME:
        CreateTask(&gBandLinesScript, 0);
        break;
    }
    task->work.bandsScene.timer = (s16)((u16)task->work.bandsScene.timer + 1);
    remaining = *(u16 *)&task->work.bandsScene.duration - 1;
    *(u16 *)&task->work.bandsScene.duration = remaining;
    if ((remaining << 16) < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}
