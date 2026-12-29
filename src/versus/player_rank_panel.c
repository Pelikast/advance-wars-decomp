/*
 * Player rank panel of the versus mode: displays the rank and name of a player with an animated
 * panel, icon and title. All the sprites exchange their coordinates through a small work structure
 * pointed to by gPlayerRankPanel.
 */

#include "system.h"
#include "text.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "sound.h"

#define SOUND_PLAYER_RANK_ICON      0x79
#define FULL_SPRITE_SCALE           0x100
#define DOUBLE_SPRITE_SCALE         0x200
#define SCALE_SNAP_THRESHOLD        8
#define RANK_TITLE_FLASH_END        40
#define PLAYER_RANK_CHANGE_FINISHED 0xFF

extern struct PlayerRankPanel *gPlayerRankPanel;
extern u8 gPlayerRankLevel;
extern u8 gPlayerRankTitleFlashTiles;
extern u8 gPlayerRankTitleFlashAnimSet;
extern u8 gPlayerRankTitleFlashScript;
extern u16 *gPlayerRankTitleFlashPalettes[];
extern u8 gPlayerRankIconAnimSet;
extern u8 gPlayerRankIconScript;
extern u8 gPlayerRankTitleFirstHalfWidths[];
extern u8 gPlayerRankTitleSecondHalfBounds[];
extern u8 gPlayerRankPanelNameSprite;
extern u8 gPlayerRankPanelNameScript;
extern u8 gPlayerRankTitleScript;
extern u8 gPlayerRankPanelSlideScript;
extern u8 gPlayerRankPanelAnimations;
extern u8 gPlayerRankPanelOpeningScript;
extern u8 gPlayerRankPanelScript;
extern u8 gPlayerRankDigitTiles;
extern u32 gPlayerRankTitleStepGraphics[];
extern u32 gPlayerRankPanelGraphics[];
extern u32 gPlayerRankPanelBuffer;
extern u8 gPlayerRankTitleFirstHalfWidths[];

/* Palette addresses in palette RAM (palette index shifted by 5). */
#define PALETTE_PLAYER_RANK_FLASH 0x200 /* palette 16 */
#define PALETTE_PLAYER_RANK_TEXT  0x360 /* palette 27 */
#define PALETTE_PLAYER_RANK_TITLE 0x380 /* palette 28 */
#define PALETTE_SIZE              0x20  /* 16 colors, 2 bytes each */

/* Tile offsets of the player rank panel parts, relative to its first tile. */
#define PANEL_TILE_RANK_TENS    0x1D
#define PANEL_TILE_RANK_ONES    0x1E
#define PANEL_TILE_ICON_TOP     0xC0
#define PANEL_TILE_ICON_BOTTOM  0xC8
#define PANEL_TILE_NAME         0xD0
#define PANEL_TILE_TITLE_TOP    0xDC
#define PANEL_TILE_TITLE_BOTTOM 0xE4
#define PANEL_TILE_FLASH        0xEC

/* Address of a sprite tile in video memory. */
#define TILE_VRAM_ADDRESS(tile) (0x06010000 + ((tile) << 5))

#define SCREEN_X_WRAP   0x1FF /* position wraps around the screen */
#define TITLE_X_OFFSET  (-16) /* center of the title relative to the panel */
#define TITLE_MAX_WIDTH 0x30  /* width of the bounding box of the title */

#define SOUND_PLAYER_RANK_PANEL_SPIN 0x84
#define SPIN_SPEED_START             0x7D0
#define SPIN_TIMER_START             0x32
#define SPIN_END_TURN                0x28
#define SPIN_SPEED_DIVISOR           40
#define SLIDE_END_OFFSET             0x19C /* -100 pixels wrapped to 9 bits */
#define PLAYER_RANK_PANEL_SIZE       0x24
#define PANEL_SPRITE_PRIORITY        0x7F
#define ICON_SPRITE_PRIORITY         0x7E
#define PANEL_PALETTE_COUNT          0x60 /* number of palettes loaded for the panel */

/* Size of the extra memory block of the player rank panel. */
#define PLAYER_RANK_PANEL_BUFFER_SIZE 0x28

/*
 * Widens the flashing sprite that covers the old rank title each frame until it has its full
 * width, then plays the rank icon sound and stops the update.
 */
void StretchPlayerRankTitleFlash(void)
{
    s16 scale;
    u32 remaining;
    u16 halfWidth;
    u16 roundedScale;
    s16 finalScale;

    scale = GetSpriteTaskScaleX(gCurrentTask);
    remaining = FULL_SPRITE_SCALE - scale;
    halfWidth = scale + ((s32)(remaining + (remaining >> 0x1F)) >> 1);
    roundedScale = halfWidth;
    if ((s32)(FULL_SPRITE_SCALE - (s16)halfWidth) <= SCALE_SNAP_THRESHOLD)
        roundedScale = FULL_SPRITE_SCALE;
    finalScale = (s16)roundedScale;
    SetSpriteTaskScaleX(gCurrentTask, finalScale);
    if (finalScale == FULL_SPRITE_SCALE)
    {
        PlaySoundEffect(SOUND_PLAYER_RANK_ICON);
        ClearTaskUpdateFunction((u8)gCurrentTask);
    }
}

/* Sets the panel flag that stops the rank title from being drawn during the rank change. */
void HidePlayerRankTitle(void)
{
    gPlayerRankPanel->isTitleHidden = 1;
}

/* Fix: FlashNewPlayerRankTitle — store through a temporary so the address is loaded after the call. */
void FlashNewPlayerRankTitle(struct Task *task)
{
    s32 level;

    switch (task->work.playerRankTitleFlash.frame)
    {
    case 0:
        gPlayerRankPanel->iconChangeSignal++;
        /* fall through */
    case 4:
    case 8:
    case 12:
    case 16:
    case 20:
        LoadPalette(gPlayerRankTitleFlashPalettes[task->work.playerRankTitleFlash.paletteIndex], 0x200, 0x20);
        task->work.playerRankTitleFlash.paletteIndex =
            (s16)((u16)task->work.playerRankTitleFlash.paletteIndex + 1);
        break;
    case RANK_TITLE_FLASH_END:
        gPlayerRankPanel->isTitleHidden = 0;
        level = GetPlayerRankLevel(0);
        gPlayerRankLevel = level;
        EndTaskByScript((s32)&gPlayerRankTitleFlashScript);
        ClearTaskUpdateFunction(*(u8 *)&gCurrentTask);
        break;
    }

    task->work.playerRankTitleFlash.frame = (s16)((u16)task->work.playerRankTitleFlash.frame + 1);
}

/*
 * Runs one step of the animation that replaces the displayed rank with the player's current one:
 * load graphics, start the title flash, then load the new number and title. Returns 0 when done.
 */
u8 UpdatePlayerRankChange(void)
{
    s8 task;
    u32 level;

    if (gPlayerRankLevel != (u8)GetPlayerRankLevel(0))
    {
        switch ((s8)gPlayerRankPanel->rankChangeStep)
        {
        case 0:
            ((s32 (*)(void *, s32))DecompressNow)(
                &gPlayerRankTitleFlashTiles, TILE_VRAM_ADDRESS(gPlayerRankPanel->tile + PANEL_TILE_FLASH));
            LoadPalette(&gPlayerRankTitleFlashPalette, PALETTE_PLAYER_RANK_FLASH, PALETTE_SIZE);
            gPlayerRankPanel->rankChangeStep = (u8)(gPlayerRankPanel->rankChangeStep + 1);
            /* fall through */
        case 1:
            task =
                CreateSpriteTaskFromSet(&gPlayerRankTitleFlashScript, 0, &gPlayerRankTitleFlashAnimSet, 0, 0);
            SetSpriteTaskTileAndPalette(task, (u16)(gPlayerRankPanel->tile + PANEL_TILE_FLASH), 0);
            SetSpriteTaskPosition(task, (s16)(gPlayerRankPanel->x - 0x61), (s16)(gPlayerRankPanel->y + 0x1A));
            EnableSpriteTaskTransform(task);
            DisableSpriteTaskDoubleSize(task);
            SetSpriteTaskScaleX(task, 0);
            SetSpriteTaskScaleY(task, FULL_SPRITE_SCALE);
            gPlayerRankPanel->rankChangeStep = (u8)(gPlayerRankPanel->rankChangeStep + 1);
            break;
        case 2:
            level = GetPlayerRankLevel(0) << 24;
            LoadPlayerRankNumberTiles(gPlayerRankPanel->tile, level >> 24);
            LoadPlayerRankTitleGraphics(level >> 24, gPlayerRankPanel->tile);
            gPlayerRankPanel->rankChangeStep = (u8)(gPlayerRankPanel->rankChangeStep + 1);
            break;
        }
    }
    else
    {
        gPlayerRankPanel->rankChangeStep = PLAYER_RANK_CHANGE_FINISHED;
    }
    return (u8)(gPlayerRankPanel->rankChangeStep + 1);
}

/* Plays the rank icon sound when the icon appears, only for panel types 0 and 1. */
void PlayPlayerRankIconSound(void)
{
    if ((u32)gPlayerRankPanel->panelType <= 1U)
        PlaySoundEffect(SOUND_PLAYER_RANK_ICON);
}

/*
 * Keeps the rank icon placed on the panel until the rank change animation asks for the icon to
 * change.
 */
void WaitPlayerRankIconChange(void)
{
    /* The 32-bit read at the byte field is needed to match. */
    if ((s8)(*(s32 *)&gPlayerRankPanel->iconChangeSignal) != 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    UpdatePlayerRankSpritePosition();
}

/* Fix: ShrinkOldPlayerRankIcon — narrow GetPlayerRankLevel to u8 before passing. */
void ShrinkOldPlayerRankIcon(void)
{
    s16 scale;
    s16 stepScale;
    s16 finalScale;
    u16 newScale;

    scale = GetSpriteTaskScaleX(gCurrentTask);
    stepScale = scale;
    newScale = stepScale - ((s32)(stepScale + ((u32)(scale << 0x10) >> 0x1F)) >> 1);
    if (((s32)((s16)newScale + ((u32)(newScale << 0x10) >> 0x1F)) >> 1) == 0)
        newScale = 0;
    finalScale = (s16)newScale;
    SetSpriteTaskScaleX(gCurrentTask, finalScale);
    if (finalScale == 0)
    {
        LoadPlayerRankIconTiles((u8)GetPlayerRankLevel(0), gPlayerRankPanel->tile);
        ClearTaskUpdateFunction((u8)gCurrentTask);
    }
}

/* Increases one scale value of the new rank icon until it reaches its normal size. */
void GrowNewPlayerRankIcon(void)
{
    s16 scale;
    u32 remaining;
    u16 newScale;
    u16 roundedScale;
    s16 finalScale;

    scale = GetSpriteTaskScaleX(gCurrentTask);
    remaining = FULL_SPRITE_SCALE - scale;
    newScale = scale + ((s32)(remaining + (remaining >> 0x1F)) >> 1);
    roundedScale = newScale;
    if ((s32)(FULL_SPRITE_SCALE - (s16)newScale) <= SCALE_SNAP_THRESHOLD)
        roundedScale = FULL_SPRITE_SCALE;
    finalScale = (s16)roundedScale;
    SetSpriteTaskScaleX(gCurrentTask, finalScale);
    if (finalScale == FULL_SPRITE_SCALE)
        ClearTaskUpdateFunction((u8)gCurrentTask);
}

/* Marks the rank change animation as finished. */
void FinishPlayerRankChange(void)
{
    gPlayerRankPanel->rankChangeStep = PLAYER_RANK_CHANGE_FINISHED;
}

/* Fix: CreatePlayerRankIcon — use the narrow task index everywhere. */
void CreatePlayerRankIcon(u16 x, u16 y, u16 tile)
{
    s16 spriteTask;
    s32 shiftedTask;
    s32 scale;

    shiftedTask = CreateSpriteTaskFromSet(&gPlayerRankIconScript, 0, &gPlayerRankIconAnimSet, 0, 0x7E)
                  << 0x18;
    shiftedTask >>= 8;
    spriteTask = (s16)(((u32)shiftedTask) >> 0x10);
    SetSpriteTaskTileAndPalette(spriteTask, tile, 0);
    SetSpriteTaskPosition(spriteTask, (s16)x, (s16)y);
    EnableSpriteTaskTransform(spriteTask);
    if ((u32)gPlayerRankPanel->panelType <= 1U)
    {
        EnableSpriteTaskDoubleSize(spriteTask);
        scale = DOUBLE_SPRITE_SCALE;
    }
    else
    {
        DisableSpriteTaskDoubleSize(spriteTask);
        scale = FULL_SPRITE_SCALE;
    }
    SetSpriteTaskScaleX(spriteTask, scale);
    SetSpriteTaskScaleY(spriteTask, scale);
}

/*
 * Sets the x and y offsets shared by all parts of the player rank panel.
 */
void SetPlayerRankPanelOffset(s16 x, s16 y)
{
    struct PlayerRankPanel *panel = gPlayerRankPanel;

    panel->offsetX = x;
    panel->offsetY = y;
}

/* Returns the shared x offset of the player rank panel. */
u16 GetPlayerRankPanelOffsetX(void)
{
    return gPlayerRankPanel->offsetX;
}

/* Draws the two halves of the rank title as sprites, centred using the width of each half. */
void DrawPlayerRankTitle(void)
{
    s32 levelIndex;
    u16 boundsIndex;
    u8 *firstHalfWidth;
    s32 centeringPad;
    u16 t;
    int panelX;

    levelIndex = gPlayerRankLevel - 1;
    boundsIndex = (u16)((levelIndex / 6) << 1);
    firstHalfWidth = &gPlayerRankTitleFirstHalfWidths[(u16)(levelIndex % 6)];
    centeringPad = 0x30 - (*firstHalfWidth + gPlayerRankTitleSecondHalfBounds[boundsIndex + 1]);
    panelX = gPlayerRankPanel->x + 0xFFF0;
    t = (u16)((centeringPad >> 1) + panelX);
    DrawSprite((gPlayerRankPanel->titleOffsetX + t - 4) & 0x1FF,
               (s16)(gPlayerRankPanel->y + gPlayerRankPanel->offsetY), &gSprite32x16,
               (u16)((gPlayerRankPanel->partsFirstTile + 0xDC) | ~0x3FFF));
    t = (u16)(t + (*firstHalfWidth - gPlayerRankTitleSecondHalfBounds[boundsIndex]));
    DrawSprite((gPlayerRankPanel->titleOffsetX + t - 2) & 0x1FF,
               (s16)(gPlayerRankPanel->y + gPlayerRankPanel->offsetY), &gSprite32x16,
               (u16)((gPlayerRankPanel->partsFirstTile + 0xE4) | ~0x3FFF));
}

/* Copies the panel's x offset for the title and draws the rank title unless it is hidden. */
void UpdatePlayerRankTitle(void)
{
    struct PlayerRankPanel *panel = gPlayerRankPanel;

    panel->titleOffsetX = panel->offsetX;
    if (panel->isTitleHidden == 0)
        DrawPlayerRankTitle();
}

/* Fix: RenderPlayerNameTiles — load the first byte through the array. */
void RenderPlayerNameTiles(u16 tileBase)
{
    u16 blank;
    s32 x;
    u16 index;
    vu32 *dma;
    u8 character;
    s32 offset;

    index = 0;
    x = 0;
    blank = 0;
    dma = (vu32 *)0x040000D4;
    dma[0] = (u32)&blank;
    dma[1] = (tileBase << 5) + 0x06011A00;
    dma[2] = 0x810000C0;
    dma[2];
    if (gPlayerProgress[0] != 0)
    {
        do
        {
            character = gPlayerProgress[index];
            offset = ((x >> 2) & 0xFE) + 0xD0;
            x += RenderCharacterTiles(character, ((tileBase + offset) << 5) + 0x06010000, x, 0);
            x += 1;
            index += 1;
        } while (gPlayerProgress[index] != 0);
    }
}

/* Renders the player's name into the rank panel's tiles, except for panel type 3. */
void LoadPlayerRankPanelName(void)
{
    if (gPlayerRankPanel->panelType != 3)
        RenderPlayerNameTiles(gPlayerRankPanel->tile);
}

/* Draws the sprites showing the player's name on the rank panel, following the panel's offsets. */
void DrawPlayerRankPanelName(void)
{
    DrawSprite((gPlayerRankPanel->x + gPlayerRankPanel->offsetX + 9) & SCREEN_X_WRAP,
               (s16)(gPlayerRankPanel->y + gPlayerRankPanel->offsetY - 0x1C), &gPlayerRankPanelNameSprite,
               (u16)((gPlayerRankPanel->partsFirstTile + PANEL_TILE_NAME) | 0xB000));
}

/* Starts the task that renders and draws the player's name on the rank panel. */
void StartPlayerRankPanelNameTask(void)
{
    CreateTaskGetIndex((s32)&gPlayerRankPanelNameScript, 0);
}

/*
 * Records the position of the rank panel, creates its icon, loads the palettes of the title and of
 * the name, and starts the task that draws the title.
 */
void CreatePlayerRankPanelParts(void)
{
    char position;
    u16 *positionY;
    struct PlayerRankPanel *panel;
    u16 x;
    u16 y;
    u16 tile;

    GetSpriteTaskPosition(gCurrentTask, (s16 *)&position, (s16 *)((&position) + 2));
    positionY = (u16 *)(((s8 *)&position) + 2);
    panel = gPlayerRankPanel;
    x = *((u16 *)&position);
    panel->x = (s16)(x - 4);
    y = *positionY;
    panel->y = (s16)(y + 2);
    tile = panel->tile;
    panel->partsFirstTile = tile;
    CreatePlayerRankIcon((u16)(x + 0x2A), (u16)(y + 7), (u16)(tile + PANEL_TILE_ICON_TOP));
    LoadPalette(&gPlayerRankTitlePalette, PALETTE_PLAYER_RANK_TITLE, PALETTE_SIZE);
    LoadPalette(&gWindowTextPalette, PALETTE_PLAYER_RANK_TEXT, PALETTE_SIZE);
    CreateTaskGetIndex((s32)&gPlayerRankTitleScript, 0);
}

/* Plays the panel spin sound, called in the panel script just before the rank panel spins in. */
void PlayPlayerRankPanelSpinSound(void)
{
    PlaySoundEffect(SOUND_PLAYER_RANK_PANEL_SPIN);
}

/*
 * Records the start position of the rank panel and resets its spin speed, turn counter, offsets
 * and rank change state.
 */
void InitPlayerRankPanelMotion(void)
{
    volatile u8 position;
    s16 *positionY;
    struct Task *task;
    struct PlayerRankPanel *panel;

    task = &gTasks[gCurrentTask];
    GetSpriteTaskPosition(gCurrentTask, (s16 *)&position, (s16 *)((&position) + 2));
    positionY = (s16 *)(((s8 *)&position) + 2);
    panel = gPlayerRankPanel;
    panel->spinStartX = *(u16 *)&position;
    panel->spinStartY = *positionY;
    panel->spinSpeed = SPIN_SPEED_START;
    panel->quarterTurns = 0;
    panel->slideX = 0;
    task->work.playerRankPanelSpin.scale = SPIN_TIMER_START;
    panel->offsetX = 0;
    panel->offsetY = 0;
    panel->rankChangeStep = 0;
    gPlayerRankPanel->iconChangeSignal = 0;
}

/*
 * Slides the rank panel sideways while it flips over by vertical scaling, slowing down and
 * swapping its two faces, and ends after 40 quarter turns.
 */
void UpdatePlayerRankPanelSpin(void)
{
    struct Task *task;
    s32 screenX;
    s16 scaleStep;
    s16 yScale;

    task = &gTasks[gCurrentTask];
    if (gPlayerRankPanel->panelType == 0)
    {
        if (gPlayerRankPanel->slideX < 100)
            gPlayerRankPanel->slideX += 5;
    }
    else
    {
        if (gPlayerRankPanel->slideX > -100)
            gPlayerRankPanel->slideX -= 3;
    }
    screenX = ((s16)gPlayerRankPanel->spinStartX + gPlayerRankPanel->slideX) & SCREEN_X_WRAP;
    SetSpriteTaskPosition(gCurrentTask, screenX, gPlayerRankPanel->spinStartY);
    gPlayerRankPanel->spinSpeed--;
    scaleStep = gPlayerRankPanel->spinSpeed / SPIN_SPEED_DIVISOR;
    if (scaleStep <= 0)
    {
        gPlayerRankPanel->spinSpeed = 1;
        scaleStep = 1;
    }
    task->work.playerRankPanelSpin.negativeScale = -task->work.playerRankPanelSpin.scale;
    yScale = GetSpriteTaskScaleY(gCurrentTask);
    switch (gPlayerRankPanel->quarterTurns & 3)
    {
    case 0:
        yScale -= scaleStep;
        if (yScale < 0)
        {
            ((s32 (*)(u16, u16, s32))LoadPlayerRankPanelGraphics)(gPlayerRankPanel->tile,
                                                                  gPlayerRankPanel->palette, 1);
            gPlayerRankPanel->quarterTurns++;
        }
        break;
    case 1:
        yScale -= scaleStep;
        if (yScale < task->work.playerRankPanelSpin.negativeScale)
            yScale = task->work.playerRankPanelSpin.negativeScale;
        if (yScale == task->work.playerRankPanelSpin.negativeScale)
            gPlayerRankPanel->quarterTurns++;
        break;
    case 2:
        yScale += scaleStep;
        if (yScale > 0)
        {
            ((s32 (*)(u16, u16, s32))LoadPlayerRankPanelGraphics)(gPlayerRankPanel->tile,
                                                                  gPlayerRankPanel->palette, 2);
            gPlayerRankPanel->quarterTurns++;
        }
        break;
    case 3:
        yScale += scaleStep;
        if (yScale > task->work.playerRankPanelSpin.scale)
            yScale = task->work.playerRankPanelSpin.scale;
        if (yScale == task->work.playerRankPanelSpin.scale)
            gPlayerRankPanel->quarterTurns++;
        break;
    }
    task->work.playerRankPanelSpin.scale += 2;
    if (task->work.playerRankPanelSpin.scale > FULL_SPRITE_SCALE)
        task->work.playerRankPanelSpin.scale = FULL_SPRITE_SCALE;
    SetSpriteTaskScaleY(gCurrentTask, yScale);
    if (gPlayerRankPanel->quarterTurns == SPIN_END_TURN)
        ClearTaskUpdateFunction(gCurrentTask);
}

/* Adds 1 to the ready counter of the rank panel, which the next dialogue waits for. */
void SignalPlayerRankPanelReady(void)
{
    gPlayerRankPanelReady += 1;
}

/*
 * Task step that moves the rank panel's shared x offset 4 pixels left per call until it reaches
 * -100, then ends.
 */
void SlidePlayerRankPanelLeft(void)
{
    struct PlayerRankPanel *panel;
    u16 offset;
    u16 endOffset;

    panel = gPlayerRankPanel;
    offset = (panel->offsetX - 4) & SCREEN_X_WRAP;
    panel->offsetX = offset;
    endOffset = SLIDE_END_OFFSET;
    if ((s16)offset <= SLIDE_END_OFFSET - 1)
    {
        panel->offsetX = endOffset;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Remembers the starting position of the current rank panel or rank icon sprite in its task and,
 * if the panel type is 3, starts the task that slides the panel left.
 */
void InitPlayerRankSpritePosition(void)
{
    volatile u8 position;
    struct Task *task;
    void *positionY;

    task = &gTasks[gCurrentTask];
    positionY = (&position) + 2;
    GetSpriteTaskPosition(gCurrentTask, (s16 *)&position, (s16 *)positionY);
    task->work.playerRankSpritePosition.startX = *(s16 *)((s8 *)&position + 0);
    task->work.playerRankSpritePosition.startY = *(s16 *)positionY;
    if (*(s16 *)&gPlayerRankPanel->panelType == 3)
        CreateTaskGetIndex((s32)&gPlayerRankPanelSlideScript, 0);
}

/*
 * Places the current rank panel or rank icon sprite at its remembered position plus the panel's
 * shared x and y offsets.
 */
void UpdatePlayerRankSpritePosition(void)
{
    struct Task *task;
    struct PlayerRankPanel *panel;
    s16 x;
    s16 y;

    task = &gTasks[gCurrentTask];
    panel = gPlayerRankPanel;
    x = task->work.playerRankSpritePosition.startX + panel->offsetX;
    y = task->work.playerRankSpritePosition.startY + panel->offsetY;
    SetSpriteTaskPosition(gCurrentTask, x, y);
}

/* Reserves the working data of the player rank panel. */
void AllocatePlayerRankPanel(void)
{
    gPlayerRankPanel = AllocateMemory(PLAYER_RANK_PANEL_SIZE);
}

/* Frees the working data of the player rank panel. */
void FreePlayerRankPanel(void)
{
    FreeMemory((s32)gPlayerRankPanel);
}

/*
 * Creates the player rank panel sprite at a position with the given sprite tile and palette,
 * and the panel type; types 0 and 1 use a script that starts with the opening animation.
 */
void CreatePlayerRankPanel(u16 x, u16 y, u16 tile, u32 palette, s32 panelType)
{
    s32 *script;
    s16 scaleY;
    s8 task;
    u16 type;
    u16 paletteValue;
    u16 tileValue;

    tileValue = tile;
    paletteValue = palette;
    type = (u16)panelType;
    script = (s32 *)&gPlayerRankPanelScript;
    if ((u32)type <= 1U)
        script = (s32 *)&gPlayerRankPanelOpeningScript;
    task = CreateSpriteTaskFromSet(script, 0, &gPlayerRankPanelAnimations, 0, PANEL_SPRITE_PRIORITY);
    SetSpriteTaskTileAndPalette(task, tileValue, paletteValue);
    SetSpriteTaskPosition(task, (s16)x, (s16)y);
    gPlayerRankPanel->isTitleHidden = 0;
    gPlayerRankPanel->tile = tileValue;
    gPlayerRankPanel->palette = paletteValue;
    gPlayerRankPanel->panelType = type;
    EnableSpriteTaskTransform(task);
    DisableSpriteTaskDoubleSize(task);
    scaleY = FULL_SPRITE_SCALE;
    if ((u32)type <= 1U)
        scaleY = 0;
    SetSpriteTaskScale(task, FULL_SPRITE_SCALE, scaleY);
}

/*
 * Copies the two digits of the displayed rank number (97 minus the level) into the panel's sprite
 * tiles, which start at tile tileBase.
 */
void LoadPlayerRankNumberTiles(u16 tileBase, u16 level)
{
    u16 rankNumber;
    u16 tileValue;
    u32 sourceOffset;

    tileValue = tileBase;
    rankNumber = 0x61 - level;
    CopyMemory(((u32)((rankNumber / 10U) << 0x10) >> 0xB) + (u8 *)&gPlayerRankDigitTiles,
               TILE_VRAM_ADDRESS(tileValue + PANEL_TILE_RANK_TENS), 0x20);
    sourceOffset = ((u32)((rankNumber % 10U) << 0x10) >> 0xB) + 0x140;
    CopyMemory(sourceOffset + (u8 *)&gPlayerRankDigitTiles,
               TILE_VRAM_ADDRESS(tileValue + PANEL_TILE_RANK_ONES), 0x20);
}

/*
 * Copies the two pictures of the icon for a rank level (one of 6 for the level within its group,
 * one of 16 for the group) into the panel's sprite tiles, which start at tile tileBase.
 */
void LoadPlayerRankIconTiles(u16 level, u16 tileBase)
{
    s32 index;
    u16 tileValue;
    u32 sourceOffset;

    tileValue = tileBase;
    index = level - 1;
    CopyMemory(((u32)((index % 6) << 0x10) >> 8) + (u8 *)&gPlayerRankIconTiles,
               TILE_VRAM_ADDRESS(tileValue + PANEL_TILE_ICON_TOP), 0x100);
    sourceOffset = ((u32)((index / 6) << 0x10) >> 8) + 0x600;
    CopyMemory(sourceOffset + (u8 *)&gPlayerRankIconTiles,
               TILE_VRAM_ADDRESS(tileValue + PANEL_TILE_ICON_BOTTOM), 0x100);
}

/*
 * Decompresses the two graphics, probably the halves of the rank title, for a rank level (one of
 * 6 and one of 16) into the panel's sprite tiles, which start at tile tileBase.
 */
void LoadPlayerRankTitleGraphics(u16 level, u16 tileBase)
{
    s32 index;
    s32 tileValue;
    u16 idx;

    index = level - 1;
    tileValue = tileBase;
    idx = index % 6;
    Decompress((void *)gPlayerRankTitleStepGraphics[idx],
               TILE_VRAM_ADDRESS(tileValue + PANEL_TILE_TITLE_TOP));
    idx = index / 6;
    Decompress((void *)gPlayerRankTitleGroupGraphics[idx],
               TILE_VRAM_ADDRESS(tileValue + PANEL_TILE_TITLE_BOTTOM));
}

/*
 * Loads the rank panel graphics at a sprite tile and its palettes at a sprite palette; the lowest
 * bit of flags selects the picture (even values also get the rank number), and only flags = 0
 * loads the icon and title.
 */
void LoadPlayerRankPanelGraphics(s16 tile, u32 palette, u32 flags)
{
    s32 pictureIndex;
    u16 flagsValue;
    u16 tileValue;
    u16 paletteValue;

    tileValue = tile;
    paletteValue = palette;
    flagsValue = flags;
    pictureIndex = 1;
    ((s32 (*)(s32, s32))DecompressNow)(gPlayerRankPanelGraphics[pictureIndex = pictureIndex & flagsValue],
                                       (tileValue << 5) + 0x06010000);
    if (pictureIndex == 0)
        LoadPlayerRankNumberTiles(tileValue, gPlayerRankLevel);
    if (flagsValue == 0)
    {
        LoadPlayerRankIconTiles(gPlayerRankLevel, tileValue);
        LoadPlayerRankTitleGraphics(gPlayerRankLevel, tileValue);
    }
    LoadPalette(&gPlayerRankPanelPalettes, (u16)((paletteValue + 0x10) << 5), PANEL_PALETTE_COUNT);
}

/* Ends all tasks of the player rank panel and frees its extra memory block. */
void ClosePlayerRankPanel(void)
{
    EndTaskByScript((s32)&gPlayerRankPanelOpeningScript);
    EndTaskByScript((s32)&gPlayerRankPanelScript);
    EndTaskByScript((s32)&gPlayerRankIconScript);
    EndTaskByScript((s32)&gPlayerRankTitleScript);
    EndTaskByScript((s32)&gPlayerRankPanelNameScript);
    FreePlayerRankPanelBuffer();
}

/*
 * Computes the player's rank level (previous nonzero asks for the previously shown level),
 * reserves memory and loads the rank panel graphics at a sprite tile and palette.
 */
void InitPlayerRankPanel(u16 tile, u16 palette, u8 previous)
{
    s32 level;

    level = GetPlayerRankLevel(previous);
    gPlayerRankLevel = level;
    gPlayerRankPanelBuffer = AllocateMemory(PLAYER_RANK_PANEL_BUFFER_SIZE);
    ((s32 (*)(u16, u16, s32))LoadPlayerRankPanelGraphics)(tile, palette, 0);
}

/* Frees the 0x28-byte block reserved when the player rank panel was set up. */
void FreePlayerRankPanelBuffer(void)
{
    FreeMemory(gPlayerRankPanelBuffer);
}
