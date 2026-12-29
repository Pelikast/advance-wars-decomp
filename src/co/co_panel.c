/*
 * CO panel drawing and the power meter: the active player's CO portrait, the meter tiles and
 * colours, the funds or day display of a player, and the panel that slides away from the cursor.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"
#include "title.h"
#include "sound.h"
#include "lib.h"

/* One entry of gPowerMeterSegments: where a meter segment comes from and where it goes. */
struct PowerMeterSegment
{
    u16 baseTile;      /* first tile of the segment in the CO face graphics */
    u16 tilesPerFrame; /* tiles added for each frame of the meter */
    u16 destTile;      /* first tile in video memory */
    u16 filler;
};

/* Fill level of the power meter: 118 steps from empty to full. */
#define POWER_METER_MAX_FILL 0x76

extern s16 gActiveCoPortraitPositions[];
extern u8 gCoBattlePortraitIds[];
extern u16 gCoPanelPlayer;
extern s32 gCoPanelSpriteLayout[];
extern s32 gCoPortraitLeftSpriteLayout[];
extern s32 gCoPortraitRightSpriteLayout[];
extern u8 gDayLabelText[];
extern u8 gFundsSymbolText[];
extern u8 gHiddenFundsText[];
extern u16 gPowerMeterArmyColors[];
extern u16 gPowerMeterReadyColors[];
extern u8 gPowerMeterSegmentFrames[];
extern struct PowerMeterSegment gPowerMeterSegments[];

/* VRAM and palette offsets used by the CO panel graphics. */
#define TILE_VRAM_BASE                   0x06010000
#define CO_FACE_SPRITE_TILE_VRAM         0x06010640
#define CO_PORTRAIT_PALETTE_OFFSET       0x2E0
#define POWER_METER_COLOR_PALETTE_OFFSET 0x2FC
#define CO_FACE_PALETTE_OFFSET           0x3C0

/* Sizes passed to LoadPalette and QueueCopy, in bytes. */
#define PALETTE_16_COLORS_BYTES 0x20
#define PALETTE_ONE_COLOR_BYTES 2
#define CO_FACE_SPRITE_BYTES    0x80

/* The CO battle portrait is 5 rows of 5 tiles, starting at a fixed tile in VRAM. */
#define CO_PORTRAIT_TILE_BASE     0x14D
#define CO_PORTRAIT_TILES_PER_ROW 5
#define CO_PORTRAIT_ROW_BYTES     0xA0

/* Sprite coordinates are 9-bit fields and wrap around. */
#define SPRITE_COORD_MASK 0x1FF

/* Sound played when the CO Power has just become ready. */
#define SOUND_CO_POWER_READY 0x75

/* Cursor half-screen thresholds (cursor position in pixels). */
#define CELL_SIZE_PIXELS       16
#define CURSOR_LEFT_HALF_MAX_X 0x7F
#define CURSOR_TOP_HALF_MAX_Y  0x4F

/* CO panel horizontal positions in pixels. */
#define CO_PANEL_LEFT_X              3
#define CO_PANEL_RIGHT_X             0xA0
#define CO_PANEL_WIDTH               0x57
#define CO_PANEL_SLIDE_LEFT_START_X  (-0x57)
#define CO_PANEL_SLIDE_RIGHT_START_X 0xFA

/* Power meter: 15 segments whose per-fill frames start every 14 entries. */
#define POWER_METER_SEGMENT_COUNT 15
#define POWER_METER_FRAME_STRIDE  0xE

/*
 * Draws the large portrait of the active player's CO in the lower left or lower right of the
 * screen, depending on which half of the map the player's HQ lies in.
 */
void DrawActiveCoPortrait(void)
{
    u8 *graphics = (u8 *)gBattleCoPortraitGraphics;
    u8 *portraitIds = gCoBattlePortraitIds;
    u16 playerNumber = gActivePlayer;
    struct Player *base = gPlayers;
    struct Player *player;
    u8 portraitId;
    s32 tiles;
    s32 palette;
    u16 row;

    player = (struct Player *)((s32)(playerNumber * 0x68) + (s32)base);
    portraitId = portraitIds[player->co];
    tiles = *((s32 *)(graphics + (portraitId * 8)));
    graphics += 4;
    palette = *((s32 *)(graphics + (portraitId * 8)));
    row = 0;
    if (player->hqX < (gMap->width >> 1))
    {
        DrawSprite(gActiveCoPortraitPositions[0], gActiveCoPortraitPositions[1], gCoPortraitLeftSpriteLayout,
                   0);
    }
    else
    {
        DrawSprite(gActiveCoPortraitPositions[2], gActiveCoPortraitPositions[3], gCoPortraitRightSpriteLayout,
                   0);
    }
    QueueCopy((void *)tiles, ((row + CO_PORTRAIT_TILE_BASE) << 5) + TILE_VRAM_BASE, CO_PORTRAIT_ROW_BYTES);
    row += CO_PORTRAIT_TILES_PER_ROW;
    QueueCopy((void *)(tiles + 0xA0), ((row + CO_PORTRAIT_TILE_BASE) << 5) + TILE_VRAM_BASE,
              CO_PORTRAIT_ROW_BYTES);
    row += CO_PORTRAIT_TILES_PER_ROW;
    QueueCopy((void *)(tiles + 0x140), ((row + CO_PORTRAIT_TILE_BASE) << 5) + TILE_VRAM_BASE,
              CO_PORTRAIT_ROW_BYTES);
    row += CO_PORTRAIT_TILES_PER_ROW;
    QueueCopy((void *)(tiles + 0x1E0), ((row + CO_PORTRAIT_TILE_BASE) << 5) + TILE_VRAM_BASE,
              CO_PORTRAIT_ROW_BYTES);
    row += CO_PORTRAIT_TILES_PER_ROW;
    QueueCopy((void *)(tiles + 0x280), ((row + CO_PORTRAIT_TILE_BASE) << 5) + TILE_VRAM_BASE,
              CO_PORTRAIT_ROW_BYTES);
    LoadPalette(palette, CO_PORTRAIT_PALETTE_OFFSET, PALETTE_16_COLORS_BYTES);
}

/*
 * Cycles one palette colour of the power meter in the CO panel: the ready colour cycle when the
 * CO Power is ready, otherwise the cycle of the current player's army.
 */
void AnimateCoPowerMeterColor(void)
{
    volatile u32 frameCounter;
    s32 armyOffset;
    s32 colorPointer;

    frameCounter = gFrameCounter;
    if ((u32)(u16)(gCoPanelPlayer - 1) <= 3U && gGameState.coPowersEnabled != 0)
    {
        if ((IsCoPowerReady((u8)gCoPanelPlayer) << 24) != 0)
        {
            LoadPaletteImmediately(&gPowerMeterReadyColors[(frameCounter >> 1) & 0xF],
                                   POWER_METER_COLOR_PALETTE_OFFSET, PALETTE_ONE_COLOR_BYTES);
            return;
        }
        armyOffset = (gPlayers[gCoPanelPlayer].army - 1) << 5;
        colorPointer = (s32)&gPowerMeterArmyColors[(frameCounter >> 2) & 0xF];
        LoadPaletteImmediately((void *)(armyOffset + colorPointer), POWER_METER_COLOR_PALETTE_OFFSET,
                               PALETTE_ONE_COLOR_BYTES);
    }
}

/*
 * Limits player's power meter to the CO Power cost, converts it to a fill level from 0 to
 * 118, and queues the copy of the matching meter tiles to video memory.
 */
void LoadCoPowerMeterTiles(s32 player)
{
    u8 meterPlayer;
    s32 currentMeter;
    s32 scaledMeter;
    u8 fill;
    u8 segment;
    u8 *segmentBase;
    u16 *segmentFields;

    meterPlayer = player;
    currentMeter = GetCoPowerMeter(meterPlayer);
    if (currentMeter > GetCoPowerCost(meterPlayer))
    {
        SetCoPowerMeter(meterPlayer, GetCoPowerCost(meterPlayer));
    }
    if (GetCoPowerMeter(meterPlayer) < 0)
    {
        fill = 0;
    }
    else
    {
        scaledMeter = POWER_METER_MAX_FILL * GetCoPowerMeter(meterPlayer);
        fill = Div(scaledMeter, GetCoPowerCost(meterPlayer));
    }
    segment = 0;
    do
    {
        segmentBase = (u8 *)gPowerMeterSegments;
        segmentFields = (u16 *)(segmentBase + (segment * 8));
        QueueCopy((u8 *)(((segmentFields[0]
                           + (gPowerMeterSegmentFrames[segment + (fill * POWER_METER_FRAME_STRIDE)]
                              * segmentFields[1]))
                          << 5)
                         + (&gCoFaceGraphics)),
                  (segmentFields[2] << 5) + TILE_VRAM_BASE, (u16)(segmentFields[1] << 5));
        segment += 1;
    } while ((u32)segment <= POWER_METER_SEGMENT_COUNT - 1);
}

/* Draws the CO panel of the active player at x = arg0 at the top of the screen. */
void DrawActivePlayerCoPanel(s16 arg0)
{
    DrawCoPanel(arg0, 0, gActivePlayer);
}

/*
 * Draws the CO panel (face, power meter, and funds or day number) of player playerNumber at
 * x = x, y = y; funds appear as '?' when fog hides them, and a sound plays when the CO Power has
 * just become ready.
 */
void DrawCoPanel(s16 x, s16 y, u16 playerNumber)
{
    gCoPanelPlayer = playerNumber;
    if (gGameState.noRepairProperty != 0)
    {
        ((s32 (*)(u16, u16, void *))DrawDebugString)((x + 9) & SPRITE_COORD_MASK, y + 9, gDayLabelText);
        ((s32 (*)(u16, u16, u32))DrawNumberFirstFont)((x + 0x39) & SPRITE_COORD_MASK, y + 8, gCurrentDay);
    }
    else
    {
        ((s32 (*)(u16, u16, void *))DrawDebugString)((x + 9) & SPRITE_COORD_MASK, y + 9, gFundsSymbolText);
        if (gGameState.fog != 0 && (gPlayers[playerNumber].viewFlags & 2) == 0)
        {
            ((s32 (*)(u16, u16, void *))DrawDebugString)((x + 0x39) & SPRITE_COORD_MASK, y + 9,
                                                         gHiddenFundsText);
        }
        else
        {
            ((s32 (*)(u16, u16, u32))DrawNumberFirstFont)((x + 0x39) & SPRITE_COORD_MASK, y + 8,
                                                          gPlayers[playerNumber].funds);
        }
    }
    DrawSprite(x & SPRITE_COORD_MASK, y, gCoPanelSpriteLayout, 0);
    LoadPalette(GetCoPalette(gPlayers[playerNumber].co), CO_FACE_PALETTE_OFFSET, PALETTE_16_COLORS_BYTES);
    LoadCoSmallFaceSpriteTiles(gPlayers[playerNumber].co, 0x2A);
    QueueCopy(GetCoSmallFaceTiles(gPlayers[playerNumber].co), (void *)CO_FACE_SPRITE_TILE_VRAM,
              CO_FACE_SPRITE_BYTES);
    LoadCoPowerMeterTiles((u8)playerNumber);
    if (CheckCoPowerNewlyReady(playerNumber))
        PlaySoundEffect(SOUND_CO_POWER_READY);
}

/*
 * Moves the CO panel one step out through the left edge of the screen, then in from the right edge
 * to x = CO_PANEL_RIGHT_X.
 */
void SlideCoPanelToRight(void)
{
    if (gCoPanelPosition.coPanelX <= CO_PANEL_LEFT_X)
    {
        gCoPanelPosition.coPanelSide = 1;
        gCoPanelPosition.coPanelX -= (gCoPanelPosition.coPanelX + CO_PANEL_WIDTH) / 2;
        if (gCoPanelPosition.coPanelX <= -(CO_PANEL_WIDTH - 1))
            gCoPanelPosition.coPanelX = CO_PANEL_SLIDE_RIGHT_START_X;
    }

    if (gCoPanelPosition.coPanelX > CO_PANEL_RIGHT_X)
    {
        gCoPanelPosition.coPanelX -= (gCoPanelPosition.coPanelX - CO_PANEL_RIGHT_X) / 2;
        if (gCoPanelPosition.coPanelX <= CO_PANEL_RIGHT_X + 1)
            gCoPanelPosition.coPanelX = CO_PANEL_RIGHT_X;
    }
}

/*
 * Moves the CO panel one step out through the right edge of the screen, then in from the left edge
 * to x = CO_PANEL_LEFT_X.
 */
void SlideCoPanelToLeft(void)
{
    if (gCoPanelPosition.coPanelX > CO_PANEL_RIGHT_X - 1)
    {
        gCoPanelPosition.coPanelSide = 0;
        gCoPanelPosition.coPanelX -= (gCoPanelPosition.coPanelX - CO_PANEL_SLIDE_RIGHT_START_X) / 2;
        if (gCoPanelPosition.coPanelX > CO_PANEL_SLIDE_RIGHT_START_X - 2)
            gCoPanelPosition.coPanelX = CO_PANEL_SLIDE_LEFT_START_X;
    }

    if (gCoPanelPosition.coPanelX <= CO_PANEL_LEFT_X - 1)
    {
        gCoPanelPosition.coPanelX -= (gCoPanelPosition.coPanelX - CO_PANEL_LEFT_X) / 2;
        if (gCoPanelPosition.coPanelX > CO_PANEL_LEFT_X - 2)
            gCoPanelPosition.coPanelX = CO_PANEL_LEFT_X;
    }
}

/*
 * Slides the CO panel to the side away from the cursor when the cursor is in the upper half of the
 * screen, otherwise keeps its side, then draws it.
 */
void DrawSlidingCoPanel(void)
{
    s32 cursorScreenX = (u16)(s16)((gCursorPosition.value.cell.x * CELL_SIZE_PIXELS) - gMap->scrollX);

    if ((s16)(s32)((gCursorPosition.value.cell.y * CELL_SIZE_PIXELS) - gMap->scrollY)
        <= CURSOR_TOP_HALF_MAX_Y)
    {
        if ((s32)(s16)cursorScreenX <= CURSOR_LEFT_HALF_MAX_X)
            SlideCoPanelToRight();
        else
            SlideCoPanelToLeft();
    }
    else if (gCoPanelPosition.coPanelSide == 1)
    {
        SlideCoPanelToRight();
    }
    else
    {
        SlideCoPanelToLeft();
    }
    DrawActivePlayerCoPanel((s16)gCoPanelPosition.coPanelX);
}

/* Puts the active player's CO panel directly at its left position (x = 3) and draws it. */
void DrawCoPanelOnLeft(void)
{
    gCoPanelPosition.coPanelSide = 0;
    gCoPanelPosition.coPanelX = gCoPanelSidePositions[0];
    ((s32 (*)())DrawActivePlayerCoPanel)();
}

/* Puts the active player's CO panel directly at its right position (x = 0xA0) and draws it. */
void DrawCoPanelOnRight(void)
{
    gCoPanelPosition.coPanelSide = 1;
    gCoPanelPosition.coPanelX = gCoPanelSidePositions[1];
    ((s32 (*)())DrawActivePlayerCoPanel)();
}

/*
 * Draws the CO panel on the side away from the cursor without sliding, keeping its current side
 * when the cursor is in the lower half of the screen.
 */
void DrawCoPanelAwayFromCursor(void)
{
    struct CellPosition *position = &gCursorPosition;
    s32 cursorScreenX = (u16)(s16)((position->value.cell.x * CELL_SIZE_PIXELS) - gMap->scrollX);

    if ((s16)(s32)((position->value.cell.y * CELL_SIZE_PIXELS) - gMap->scrollY) <= CURSOR_TOP_HALF_MAX_Y)
    {
        if ((s32)(s16)cursorScreenX <= CURSOR_LEFT_HALF_MAX_X)
            DrawCoPanelOnRight();
        else
            DrawCoPanelOnLeft();
    }
    else if (gCoPanelPosition.coPanelSide == 0)
    {
        DrawCoPanelOnLeft();
    }
    else
    {
        DrawCoPanelOnRight();
    }
}

/*
 * Queues the drawing of the CO panel in mode mode: 0 sliding away from the cursor, 1 on the left,
 * 2 on the right, 3 away from the cursor without sliding.
 */
void QueueCoPanel(u32 mode)
{
    u8 command = mode;
    void *callback;

    switch (command)
    {
    case 0:
        callback = (u8 *)DrawSlidingCoPanel + 1;
        goto queue;
    case 1:
        callback = (u8 *)DrawCoPanelOnLeft + 1;
        goto queue;
    case 2:
        callback = (u8 *)DrawCoPanelOnRight + 1;
queue:
        QueueDrawCallback((s32)callback, 0);
        return;
    case 3:
        QueueDrawCallback((s32)((u8 *)DrawCoPanelAwayFromCursor + 1), 0);
        return;
    }
}
