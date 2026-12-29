/*
 * Main menu: screen title loading and sliding, completion marks of the menu entries, and later
 * the entry slots, cursor, animations, input and drawing of the main menu.
 */

#include "system.h"
#include "text.h"
#include "co.h"
#include "battle.h"
#include "menu.h"
#include "link.h"
#include "save.h"
#include "title.h"
#include "sound.h"
#include "lib.h"

#define MENU_MARK_COMPLETE 0x0D
#define MENU_MARK_NONE     0xFF

extern struct MainMenu *gMainMenu;
extern struct MainMenuEntry gMainMenuEntries2[];
extern void *gScreenTitleGraphics[];
extern u8 gMenuDepth;
extern u16 gScreenTitleSlidePosition;
extern u8 gScreenTitleState;
extern u8 gScreenTitleSprite;

struct TrainingProgress
{
    u8 filler[0x14];
    s32 score;
};

extern u8 gMenuEntryToTitleScript;
extern u8 gTitleToMenuEntryScript;
extern u8 gMenuLabelAnimations;
extern u32 gMenuDescriptions[];

extern u8 gMenuDescriptionScript;
extern u16 gMenuCursorGlowColors[];
extern u8 gMenuEntryToReselect;

extern u8 gMainMenuCursorGraphics;

extern u8 gMenuDescriptionWindowEdgeTile;
extern u8 gMenuDescriptionWindowTilemap;
extern u8 gMenuCursorTiles;

extern u8 gSpecialMenuLabelColors;
extern u16 gSavedGameMarkColors[];
extern u8 gMenuLabelSprite;
extern u8 gSavedGameMarkSprite;
extern const u8 gMainMenuDisplayTaskScript[];

extern const u8 gMainMenuTaskScript[];

struct PlayerProgressHead
{
    u8 pad[0x18];
    u16 lastMenuEntry;
};

#define PALETTE_BYTES        0x20
#define OBJ_VRAM_BASE        0x06010000
#define OBJ_PALETTE_INDEX    0x10
#define SPRITE_X_MASK        0x1FF
#define SPRITE_PALETTE_SHIFT 12
#define SPRITE_SCALE_FULL    0x100
#define SPRITE_SCALE_SNAP    8

#define TITLE_GRAPHICS_VRAM           0x06015F00
#define TITLE_PALETTE_OFFSET          0x380
#define TITLE_FLAG_USE_PARENT_PALETTE 0x100
#define TITLE_SLIDE_MASK              0xFF
#define TITLE_SLIDE_UNCHANGED         2
#define TITLE_SLIDE_VISIBLE_START     0x64
#define TITLE_SLIDE_DONE              0xBE
#define TITLE_SLIDE_LAST_HIDDEN       0x63
#define TITLE_SLIDE_SPEED             5
#define TITLE_HIDDEN_X                0xFFA6

#define FIELD_TRAINING_TOP_RANK 4
#define RANK_UNPLAYED           0xFF
#define WAR_ROOM_FIRST_MAP      0x60
#define WAR_ROOM_TOP_RANK       5
#define CAMPAIGN_STAGE_OFFSET   0x1D
#define CAMPAIGN_FINAL_STAGE    4
#define PLAYER_RANK_SCORE_STEP  0x14
#define PLAYER_TOP_RANK         0x5F
#define LAST_MENU_ENTRY_INDEX   0x18

#define LABEL_GRAPHICS_OFFSET 4
#define SLOT_X_OFFSCREEN      0x100
#define TOP_SLOT_Y            0x40
#define TITLE_X_FIXED         0x2100
#define TITLE_Y_FIXED         0xC00
#define FIXED_POINT_ONE       256
#define PIXEL_SNAP_LIMIT      0xFF

#define ENTRY_X_FIXED       0x5500
#define ENTRY_Y_FIXED       0x5000
#define MENU_LABEL_TILE     0x2F8
#define DESCRIPTION_X       2
#define DESCRIPTION_Y       0xE
#define DESCRIPTION_WIDTH   0x10
#define DESCRIPTION_HEIGHT  4
#define DESCRIPTION_TILE    0x174
#define MENU_ENTRY_MASK     0x7F
#define SLOT_VRAM_BASE      0x06012F00
#define SLOT_VRAM_SIZE      0x800
#define SLOT_PALETTE_FIRST  0x16
#define MENU_LINE_Y         0x40
#define MENU_LINE_WRAP_Y    0xB0
#define MENU_LINE_X_MIN     0x14
#define SLOT_X_OFFSET       0x38
#define SLOT_Y_OFFSET       0x50
#define MENU_TOTAL_HEIGHT   0xD8
#define SLOT_Y_OFFSCREEN    0xC0
#define SLOT_WRAP_Y         0xB8
#define SLOT_COUNT_MIN      4
#define SLOT_COUNT_SPLIT    5
#define CURSOR_MARKER_TILE  0x2174
#define CURSOR_GLOW_COUNT   8
#define CURSOR_GLOW_COLORS  15
#define CURSOR_GLOW_PALETTE 0x240
#define CURSOR_SWAY_RANGE   8
#define CURSOR_Y_OFFSET     8
#define CURSOR_RIGHT_FLIP   0x1000
#define MARKER_SPAN         0x7B
#define MARKER_INSET_MARGIN 0xC

#define CO_PALETTE_OFFSET           0x2A0
#define PANEL_PALETTE_OFFSET        0x80
#define WINDOW_TEXT_PALETTE_OFFSET  0x60
#define ENTRY_PALETTE_OFFSET        0x3A0
#define PANEL_TILES_VRAM            0x06001000
#define DESCRIPTION_EDGE_TILES_VRAM 0x06001120
#define CURSOR_TILES_VRAM           0x06012D00
#define CURSOR_TILES_SRC_VRAM       0x06012E80
#define CURSOR_TILES_SIZE           0x80
#define PANEL_TILES_SIZE            0x100
#define SLOT_HEIGHT                 0x20
#define SLOT_WRAP_MAX               0xE0
#define SLOT_WRAP_SPAN              0x128
#define ANIM_SCROLL_STEP            4
#define TITLE_ANIM_X                0x41
#define TITLE_ANIM_Y                0x10
#define TITLE_ANIM_PALETTE          0xC
#define TITLE_RETURN_ANIM_X         0x20
#define TITLE_RETURN_SLIDE          0x164
#define SUBMENU_HIDDEN_Y_MIN        0x40
#define SUBMENU_HIDDEN_Y_MAX        0xC0

/*
 * Loads the screen title at index titleIndex into sprite tile tile and sprite palette palette.
 * The low byte of slideFlags is the slide position to start from, and bit 0x100 takes the
 * palette of the parent menu entry.
 */
void LoadScreenTitle(u16 titleIndex, u16 tile, u16 palette, s32 slideFlags)
{
    u16 titleFlags;
    s32 slidePosition;
    u16 paletteIndex;

    titleFlags = slideFlags;
    paletteIndex = gMenuDepth;
    if (titleFlags & TITLE_FLAG_USE_PARENT_PALETTE)
    {
        paletteIndex = (u16)(paletteIndex - 1);
    }
    if (titleFlags == 0)
    {
        paletteIndex = 0;
    }
    paletteIndex = gMainMenuEntries2[gMenuPath[paletteIndex]].palette;
    ((void (*)(void *, u32))DecompressNow)(gScreenTitleGraphics[titleIndex], (tile << 5) + OBJ_VRAM_BASE);
    slidePosition = TITLE_SLIDE_MASK & titleFlags;
    switch (slidePosition)
    {
    case TITLE_SLIDE_UNCHANGED:
        break;
    case TITLE_SLIDE_VISIBLE_START:
    case 1:
        if (gMenuDepth == 0)
        {
            paletteIndex = 0;
        }
        gScreenTitleSlidePosition = (u16)slidePosition;
        gScreenTitleState = 0;
        break;
    case 3:
        paletteIndex = 2;
        /* fallthrough */
    case 0:
        gScreenTitleSlidePosition = (u16)slidePosition;
        gScreenTitleState = 0;
        break;
    }
    LoadPalette((paletteIndex << 5) + &gMenuEntryPalettes, (u16)((palette + OBJ_PALETTE_INDEX) << 5),
                PALETTE_BYTES);
}

/*
 * Slides the screen title in or out from the left at the top of the screen according to its state,
 * then draws it with sprite tile tile and palette palette.
 */
void DrawScreenTitle(u16 tile, u16 palette)
{
    u32 nextSlide;
    u32 previousSlide;
    u16 x;

    switch (gScreenTitleState)
    {
    case 0:
        nextSlide = gScreenTitleSlidePosition + TITLE_SLIDE_SPEED;
        gScreenTitleSlidePosition = nextSlide;
        if ((s32)(s16)nextSlide > TITLE_SLIDE_DONE)
        {
            gScreenTitleSlidePosition = TITLE_SLIDE_DONE;
        }
        break;
    case 1:
        previousSlide = gScreenTitleSlidePosition - TITLE_SLIDE_SPEED;
        gScreenTitleSlidePosition = previousSlide;
        if ((s32)(previousSlide << 0x10) < 0)
        {
            gScreenTitleSlidePosition = 0;
        }
        break;
    case 2:
        gScreenTitleSlidePosition = TITLE_SLIDE_DONE;
        break;
    case 3:
        gScreenTitleSlidePosition = 0;
        break;
    }
    if ((s32)(s16)gScreenTitleSlidePosition <= TITLE_SLIDE_LAST_HIDDEN)
    {
        x = TITLE_HIDDEN_X;
    }
    else
    {
        x = gScreenTitleSlidePosition - TITLE_SLIDE_DONE;
    }
    DrawSprite(x & SPRITE_X_MASK, 0, &gScreenTitleSprite, (u16)((palette << SPRITE_PALETTE_SHIFT) | tile));
}

/*
 * Returns 1 if every Field Training map has a recorded rank of at least FIELD_TRAINING_TOP_RANK,
 * 4 being the best rank given in that mode.
 */
s32 HasTopRankInAllFieldTrainingMaps(void)
{
    s32 allTopRank = 1;
    u8 i;

    BuildMapListForGameMode(GAME_MODE_FIELD_TRAINING);
    for (i = 0; i < gMapList.lastIndex + 1; i++)
    {
        if (gFieldTrainingRanks[i] < FIELD_TRAINING_TOP_RANK || gFieldTrainingRanks[i] == RANK_UNPLAYED)
            allTopRank = 0;
    }
    return allTopRank;
}

/*
 * Returns 1 if every War Room map in the list has a record whose best score gives the top rank
 * (WAR_ROOM_TOP_RANK).
 */
s32 HasTopRankInAllWarRoomMaps(void)
{
    s32 allTopRank = 1;
    u8 oldGameMode;
    u8 i;

    BuildMapListForGameMode(GAME_MODE_WAR_ROOM);
    oldGameMode = gGameState.gameMode;
    gGameState.gameMode = GAME_MODE_WAR_ROOM;
    for (i = 0; i < gMapList.lastIndex + 1; i++)
    {
        if (gWarRoomRecords[gMapList.mapNumbers[i] - WAR_ROOM_FIRST_MAP].places[0].days == 0
            || GetRankFromScore(
                   (s16)gWarRoomRecords[gMapList.mapNumbers[i] - WAR_ROOM_FIRST_MAP].places[0].score)
                   <= WAR_ROOM_TOP_RANK - 1)
        {
            allTopRank = 0;
            break;
        }
    }
    gGameState.gameMode = oldGameMode;
    return allTopRank;
}

/* Returns 1 if the campaign progress stage is CAMPAIGN_FINAL_STAGE, probably its final stage. */
s32 HasCompletedAllCampaigns(void)
{
    s32 completed = 1;

    if (gPlayerProgress[CAMPAIGN_STAGE_OFFSET] != CAMPAIGN_FINAL_STAGE)
    {
        completed = 0;
    }
    return completed;
}

/* Returns 1 if every War Room map in the list has a record. */
s32 HasClearedAllWarRoomMaps(void)
{
    s32 allCleared = 1;
    u8 i;
    u8 mapNumber;

    BuildMapListForGameMode(GAME_MODE_WAR_ROOM);
    for (i = 0; i < gMapList.lastIndex + 1; i++)
    {
        mapNumber = gMapList.mapNumbers[i];
        if (gWarRoomRecords[mapNumber - WAR_ROOM_FIRST_MAP].places[0].days == 0)
        {
            allCleared = 0;
            break;
        }
    }
    return allCleared;
}

/*
 * For each of the 25 main menu entries, stores MENU_MARK_COMPLETE if its goal is fully completed
 * (shop, campaign, War Room, Field Training, player rank), otherwise MENU_MARK_NONE.
 */
void UpdateMenuCompletionMarks(void)
{
    u8 entryIndex;
    s8 mark;
    u8 *completionMarks;

    entryIndex = 0;
    do
    {
        mark = MENU_MARK_NONE;
        switch (entryIndex)
        {
        case 0:
            if ((u8)HasUnownedShopItem() == 0)
                mark = MENU_MARK_COMPLETE;
            break;
        case 1:
            if ((u8)HasCompletedAllCampaigns() != 0)
                mark = MENU_MARK_COMPLETE;
            break;
        case 6:
            if ((u8)HasTopRankInAllWarRoomMaps() != 0)
                mark = MENU_MARK_COMPLETE;
            break;
        case 9:
            if ((u8)HasTopRankInAllFieldTrainingMaps() != 0)
                mark = MENU_MARK_COMPLETE;
            break;
        case 21:
            if ((u8)HasClearedAllWarRoomMaps() != 0)
            {
                struct TrainingProgress *progress = (struct TrainingProgress *)gPlayerProgress;

                if ((Div(progress->score, PLAYER_RANK_SCORE_STEP) + 1) > PLAYER_TOP_RANK
                    || Div(progress->score, PLAYER_RANK_SCORE_STEP) == PLAYER_TOP_RANK)
                {
                    mark = MENU_MARK_COMPLETE;
                }
            }
            break;
        case 22:
            if ((u8)HasClearedAllWarRoomMaps() != 0)
                mark = MENU_MARK_COMPLETE;
            break;
        case 23:
        {
            struct TrainingProgress *progress = (struct TrainingProgress *)gPlayerProgress;

            if ((Div(progress->score, PLAYER_RANK_SCORE_STEP) + 1) > PLAYER_TOP_RANK
                || Div(progress->score, PLAYER_RANK_SCORE_STEP) == PLAYER_TOP_RANK)
            {
                mark = MENU_MARK_COMPLETE;
            }
        }
        break;
        }
        completionMarks = gMainMenu->completionMarks;
        completionMarks[entryIndex] = mark;
        entryIndex += 1;
    } while ((u32)entryIndex <= LAST_MENU_ENTRY_INDEX);
}

/*
 * Clears the transition flag of the main menu at the start of a transition between a menu entry
 * and the screen title; the flag is not read anywhere seen.
 */
void ClearMenuTransitionFlag(void)
{
    gMainMenu->transitionFlag = 0;
}

/*
 * Halfway through the flip of the chosen menu entry, replaces its picture with the screen title of
 * the submenu being opened.
 */
void SwitchMenuEntryToTitlePicture(void)
{
    SetSpriteTaskAnimation(gCurrentTask, 1);
    ((void (*)(void *, u32))DecompressNow)(
        gScreenTitleGraphics[gMainMenuEntries2[gMenuPath[gMenuDepth - 1]].screenTitle], TITLE_GRAPHICS_VRAM);
}

/*
 * First step of the return to the parent menu: gives the moving sprite the title picture and
 * colours of the submenu being left.
 */
void BeginTitleToMenuEntry(void)
{
    SetSpriteTaskAnimation(gCurrentTask, 1);
    ((void (*)(void *, u32))DecompressNow)(
        gScreenTitleGraphics[gMainMenuEntries2[gMenuPath[gMenuDepth]].screenTitle], TITLE_GRAPHICS_VRAM);
    LoadPalette((gMainMenuEntries2[gMenuPath[gMenuDepth]].palette << 5) + &gMenuEntryPalettes,
                TITLE_PALETTE_OFFSET, PALETTE_BYTES);
    ClearMenuTransitionFlag();
}

/*
 * Halfway through the flip of the returning title, replaces its picture with the label of the
 * matching menu entry.
 */
void SwitchTitleToMenuEntryPicture(void)
{
    u8 *entries;
    s32 entryIndex;
    s32 labelOffset;
    void *graphics;

    SetSpriteTaskAnimation(gCurrentTask, 0);
    entries = (u8 *)gMainMenuEntries2;
    entryIndex = gMenuPath[gMenuDepth];
    labelOffset = LABEL_GRAPHICS_OFFSET;
    graphics = *(void **)((entryIndex * sizeof(struct MainMenuEntry)) + (entries + labelOffset));
    ((void (*)(void *, void *))DecompressNow)(graphics, (void *)TITLE_GRAPHICS_VRAM);
}

/*
 * First step of opening a submenu: moves the chosen entry off screen and loads its colours for the
 * sprite that turns into the title.
 */
void BeginMenuEntryToTitle(void)
{
    u32 palette;

    gMainMenu->slotX[gMainMenu->selectedSlot] = SLOT_X_OFFSCREEN;
    palette = gMainMenuEntries2[gMenuPath[gMenuDepth]].palette;
    LoadPalette((palette << 5) + &gMenuEntryPalettes, TITLE_PALETTE_OFFSET, PALETTE_BYTES);
    ClearMenuTransitionFlag();
}

/*
 * Puts the selected menu entry (slot 0) back at its normal position when the returning title
 * animation ends.
 */
void RestoreSelectedMenuEntry(void)
{
    gMainMenu->slotY[0] = TOP_SLOT_Y;
    UpdateMenuEntryX(0);
}

/*
 * Halves the horizontal scale of the moving menu label on each call until it is 0, the first half
 * of its flip.
 */
void ShrinkMenuLabelWidth(void)
{
    s16 scale;

    scale = GetSpriteTaskScaleX(gCurrentTask);
    scale -= scale / 2;
    if (scale / 2 == 0)
    {
        scale = 0;
    }
    SetSpriteTaskScaleX(gCurrentTask, scale);
    if (scale == 0)
    {
        ClearTaskUpdateFunction((u8)gCurrentTask);
    }
}

/*
 * Brings the horizontal scale of the moving menu label halfway to full size on each call until it
 * is reached, the second half of its flip.
 */
void GrowMenuLabelWidth(void)
{
    s16 scale;

    scale = GetSpriteTaskScaleX(gCurrentTask);
    scale += (SPRITE_SCALE_FULL - scale) / 2;
    if (SPRITE_SCALE_FULL - scale <= SPRITE_SCALE_SNAP)
    {
        scale = SPRITE_SCALE_FULL;
    }
    SetSpriteTaskScaleX(gCurrentTask, scale);
    if (scale == SPRITE_SCALE_FULL)
    {
        ClearTaskUpdateFunction((u8)gCurrentTask);
    }
}

/*
 * Stores the position of the moving menu label in its task, multiplied by 256, before it starts to
 * move.
 */
void InitMenuLabelMovement(void)
{
    struct Task *task;
    s16 x;
    s16 y;

    task = &gTasks[gCurrentTask];
    GetSpriteTaskPosition(gCurrentTask, &x, &y);
    task->work.menuLabel.x = (s32)(x << 8);
    task->work.menuLabel.y = (s32)(y << 8);
}

/*
 * Moves the menu label smoothly to the screen title position (33, 12), then shows the real screen
 * title in its place.
 */
void MoveMenuLabelToTitlePosition(void)
{
    struct Task *task;
    s32 currentX;
    s32 currentY;
    s32 dx;
    s32 dy;

    task = &gTasks[gCurrentTask];
    currentX = task->work.menuLabel.x;
    dx = (currentX - TITLE_X_FIXED) / 4;
    currentY = task->work.menuLabel.y;
    dy = (currentY - TITLE_Y_FIXED) / 4;
    task->work.menuLabel.x = currentX - dx;
    task->work.menuLabel.y = currentY - dy;
    if (dx <= PIXEL_SNAP_LIMIT)
    {
        task->work.menuLabel.x = TITLE_X_FIXED;
    }
    if (dy <= PIXEL_SNAP_LIMIT)
    {
        task->work.menuLabel.y = TITLE_Y_FIXED;
    }
    SetSpriteTaskPosition(gCurrentTask, task->work.menuLabel.x / FIXED_POINT_ONE,
                          task->work.menuLabel.y / FIXED_POINT_ONE);
    if (dx == 0 && dy == 0)
    {
        gScreenTitleState = 2;
        LoadScreenTitle(gMainMenuEntries2[gMenuPath[gMenuDepth - 1]].screenTitle, 0, 4,
                        TITLE_FLAG_USE_PARENT_PALETTE | TITLE_SLIDE_UNCHANGED);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Moves the menu label smoothly from the screen title back to the position of the selected entry. */
void MoveMenuLabelToEntryPosition(void)
{
    struct Task *task;
    s32 currentX;
    s32 currentY;
    s32 dx;
    s32 dy;

    task = &gTasks[gCurrentTask];
    currentX = task->work.menuLabel.x;
    dx = (ENTRY_X_FIXED - currentX) / 4;
    currentY = task->work.menuLabel.y;
    dy = (ENTRY_Y_FIXED - currentY) / 4;
    task->work.menuLabel.x = currentX + dx;
    task->work.menuLabel.y = currentY + dy;
    if (dx <= PIXEL_SNAP_LIMIT)
    {
        task->work.menuLabel.x = ENTRY_X_FIXED;
    }
    if (dy <= PIXEL_SNAP_LIMIT)
    {
        task->work.menuLabel.y = ENTRY_Y_FIXED;
    }
    SetSpriteTaskPosition(gCurrentTask, task->work.menuLabel.x / FIXED_POINT_ONE,
                          task->work.menuLabel.y / FIXED_POINT_ONE);
    if (dx == 0 && dy == 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Creates the sprite that flips and moves from the chosen menu entry to the screen title;
 * parameters are x, y and palette.
 */
void StartMenuEntryToTitleAnimation(u16 x, u16 y, u16 palette)
{
    s8 sprite;

    sprite = CreateSpriteTaskFromSet(&gMenuEntryToTitleScript, 0, &gMenuLabelAnimations, 0, 0);
    SetSpriteTaskTileAndPalette(sprite, MENU_LABEL_TILE, palette);
    SetSpriteTaskPosition(sprite, (s16)x, (s16)y);
    EnableSpriteTaskTransform(sprite);
    DisableSpriteTaskDoubleSize(sprite);
    SetSpriteTaskScaleX(sprite, SPRITE_SCALE_FULL);
    SetSpriteTaskScaleY(sprite, SPRITE_SCALE_FULL);
}

/*
 * Creates the sprite that moves from the screen title back to its menu entry and flips; parameters
 * are x, y and palette.
 */
void StartTitleToMenuEntryAnimation(u16 x, u16 y, u16 palette)
{
    s8 sprite;

    sprite = CreateSpriteTaskFromSet(&gTitleToMenuEntryScript, 0, &gMenuLabelAnimations, 0, 0);
    SetSpriteTaskTileAndPalette(sprite, MENU_LABEL_TILE, palette);
    SetSpriteTaskPosition(sprite, (s16)x, (s16)y);
    EnableSpriteTaskTransform(sprite);
    DisableSpriteTaskDoubleSize(sprite);
    SetSpriteTaskAnimation(sprite, 1);
    SetSpriteTaskScaleX(sprite, SPRITE_SCALE_FULL);
    SetSpriteTaskScaleY(sprite, SPRITE_SCALE_FULL);
}

/* Erases the description text area at the bottom of the main menu. */
void ClearMenuDescription(void)
{
    EndTextTasks();
    FillTilemapRect(&gBg0TilemapBuffer, DESCRIPTION_X, DESCRIPTION_Y, DESCRIPTION_WIDTH, DESCRIPTION_HEIGHT,
                    DESCRIPTION_TILE);
    RequestBg0TilemapUpdate();
}

/* Prints the description of the selected main menu entry. */
void PrintMenuDescription(void)
{
    u8 *buffer = &gBg0TilemapBuffer;
    u32 *descriptions = gMenuDescriptions;
    struct MainMenu *menu = gMainMenu;
    u8 *selectedSlot = &menu->selectedSlot;
    u8 *slotEntries = menu->slotEntries;
    u32 description = descriptions[slotEntries[*selectedSlot] & MENU_ENTRY_MASK];

    StartInstantText(DESCRIPTION_X, DESCRIPTION_Y, (s32 *)buffer, description, 0x3000, 0x100);
}

/* Restarts the task that erases the old menu description and prints that of the selected entry. */
void RestartMenuDescription(void)
{
    EndTaskByScript((s32)&gMenuDescriptionScript);
    CreateTask(&gMenuDescriptionScript, 0);
}

/* Puts visible entry number entry in on-screen slot and loads its label graphics and palette. */
void LoadMenuEntrySlot(u8 slot, u8 entry)
{
    s8 entryIndex;

    gMainMenu->slotEntries[slot] = gVisibleMenuEntries[entry];
    entryIndex = gMainMenu->slotEntries[slot] & MENU_ENTRY_MASK;
    ((s32 (*)(s32, s32))DecompressNow)((s32)gMainMenuEntries2[entryIndex].labelGraphics,
                                       (slot << 11) + SLOT_VRAM_BASE);
    LoadPalette((gMainMenuEntries2[entryIndex].palette << 5) + &gMenuEntryPalettes,
                (slot + SLOT_PALETTE_FIRST) << 5, PALETTE_BYTES);
}

/*
 * Draws the two swaying markers on either side of the selected main menu entry and cycles their
 * glowing colours.
 */
void DrawMenuSelectionCursor(void)
{
    s32 entryIndex;
    u16 leftOffset;
    u16 rightOffset;
    u8 sway;
    u16 colourIndex;

    entryIndex = gMainMenu->slotEntries[gMainMenu->selectedSlot] & MENU_ENTRY_MASK;
    leftOffset = gMainMenuEntries2[entryIndex].markerInset - MARKER_INSET_MARGIN;
    rightOffset = MARKER_SPAN - gMainMenuEntries2[entryIndex].markerInset;
    sway = (gFrameCounter & 0x1F) >> 1;
    if (sway & 8)
        sway = 0xF - sway;
    DrawSprite((leftOffset + gMainMenu->slotX[gMainMenu->selectedSlot] - sway) & SPRITE_X_MASK,
               gMainMenu->slotY[gMainMenu->selectedSlot] + CURSOR_Y_OFFSET, &gSprite16x16,
               CURSOR_MARKER_TILE);
    DrawSprite(((gMainMenu->slotX[gMainMenu->selectedSlot] + rightOffset + sway) & SPRITE_X_MASK)
                   | CURSOR_RIGHT_FLIP,
               gMainMenu->slotY[gMainMenu->selectedSlot] + CURSOR_Y_OFFSET, &gSprite16x16,
               CURSOR_MARKER_TILE);
    for (colourIndex = 0; colourIndex < CURSOR_GLOW_COUNT; colourIndex++)
    {
        s32 paletteOffset =
            gMainMenuEntries2[gMainMenu->slotEntries[gMainMenu->selectedSlot] & MENU_ENTRY_MASK]
                .markerGlowPalette
            * PALETTE_BYTES;
        u16 *color = &gMenuCursorGlowColors[(gFrameCounter + colourIndex) % CURSOR_GLOW_COLORS];
        paletteOffset += (u32)color;
        LoadPaletteAlt(paletteOffset, (u16)((colourIndex + 1) * 2 + CURSOR_GLOW_PALETTE), 2);
    }
}

/* Makes backgrounds 1 and 2 semi-transparent over background 3 and the sprites for the main menu. */
void SetupMainMenuBlending(void)
{
    ResetBlendRegisters();
    gBlendCnt.effect = 1;
    gBlendCnt.firstTargetBg1 = 1;
    gBlendCnt.firstTargetBg2 = 1;
    gBlendCnt.secondTargetSprites = 1;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendWeightA = 0xF;
    gBlendWeightB = 6;
}

/*
 * Computes and stores the x position of menu slot from its y position, so that the entries lie on
 * a slanted line.
 */
void UpdateMenuEntryX(u16 slot)
{
    u8 *yBase;
    u32 offset;
    s32 *base;
    s32 *slotX;
    s32 *slotY;
    s32 x;

    offset = (u32)(slot << 0x10);
    x = SLOT_X_OFFSET;
    base = (s32 *)gMainMenu;
    offset >>= 0xE;
    slotX = (s32 *)((((u8 *)base) + x) + offset);
    yBase = ((u8 *)base) + SLOT_Y_OFFSET;
    slotY = (s32 *)(yBase + offset);
    x = ((((s32)((MENU_LINE_Y - (*slotY)) << 1)) / 3) + MENU_LINE_X_MIN) & SPRITE_X_MASK;
    *slotX = x;
    if ((*slotY) > MENU_LINE_WRAP_Y)
    {
        *slotX = x + 0xFFFFFEAA;
    }
}

/*
 * Returns the x position on the slanted line for menu slot, computed from its y position, without
 * storing it.
 */
s32 GetMenuEntryX(u16 slot)
{
    s32 y;
    s32 x;

    y = gMainMenu->slotY[slot];
    x = (u16)(((((MENU_LINE_Y - y) << 1) / 3) + MENU_LINE_X_MIN) & SPRITE_X_MASK);
    if (y > MENU_LINE_WRAP_Y)
    {
        x = (u16)(x + ((s16)(-342)));
    }
    return (s16)(u16)x;
}

/* Sets the menu depth to 0, so that the main menu starts at its top level. */
void ResetMenuDepth(void)
{
    gMenuDepth = 0;
}

/*
 * Fills the 4 or 6 on-screen slots with the visible entries, starting from the last selected one,
 * and loads their graphics; startMode is 0 to place them directly, 1 to start them off screen on
 * the right, 2 to start them off screen before they spread out from the selected entry.
 */
void SetupMenuEntrySlots(u16 startMode)
{
    s16 i;
    s16 k;
    s16 best;

    gMainMenu->entryCount = 0;
    for (i = 0; gVisibleMenuEntries[i] != 0xFF; i++)
        gMainMenu->entryCount++;
    if (gMainMenu->entryCount < SLOT_COUNT_SPLIT)
        gMainMenu->slotCount = SLOT_COUNT_MIN;
    else
        gMainMenu->slotCount = 6;
    best = 0;
    for (i = 0; i < gMainMenu->entryCount; i++)
    {
        if (gMenuEntryToReselect == 0x16 || gMenuEntryToReselect == 0x17)
        {
            if ((gVisibleMenuEntries[i] & MENU_ENTRY_MASK) == (gMenuPath[gMenuDepth] & MENU_ENTRY_MASK)
                || (gVisibleMenuEntries[i] & MENU_ENTRY_MASK) == gMenuEntryToReselect)
                best = i;
        }
        else
        {
            if ((gVisibleMenuEntries[i] & MENU_ENTRY_MASK) == (gMenuPath[gMenuDepth] & MENU_ENTRY_MASK))
                best = i;
        }
    }
    k = best;
    for (i = 0; i < gMainMenu->slotCount / 2; i++)
    {
        if (k >= gMainMenu->entryCount)
            k -= gMainMenu->entryCount;
        gMainMenu->slotEntries[i] = gVisibleMenuEntries[k];
        k++;
    }
    k = best + (gMainMenu->entryCount - gMainMenu->slotCount / 2);
    for (; i < gMainMenu->slotCount; i++)
    {
        if (k >= gMainMenu->entryCount)
            k -= gMainMenu->entryCount;
        gMainMenu->slotEntries[i] = gVisibleMenuEntries[k];
        k++;
    }
    gMainMenu->slotSpacing = MENU_TOTAL_HEIGHT / gMainMenu->slotCount;
    for (i = 0; i < gMainMenu->slotCount; i++)
    {
        s32 entry = gMainMenu->slotEntries[i] & MENU_ENTRY_MASK;

        ((s32 (*)(s32, s32))DecompressNow)((s32)gMainMenuEntries2[entry].labelGraphics,
                                           SLOT_VRAM_BASE + i * SLOT_VRAM_SIZE);
        LoadPalette((void *)((gMainMenuEntries2[entry].palette << 5) + &gMenuEntryPalettes),
                    (u16)((i + SLOT_PALETTE_FIRST) * PALETTE_BYTES), PALETTE_BYTES);
        k = i * gMainMenu->slotSpacing + MENU_LINE_Y;
        if (k >= SLOT_WRAP_Y)
            k -= MENU_TOTAL_HEIGHT;
        k &= 0xFF;
        gMainMenu->slotY[i] = gMainMenu->slotTargetY[i] = k;
        switch (startMode)
        {
        case 0:
            UpdateMenuEntryX(i);
            break;
        case 2:
            gMainMenu->slotY[i] = SLOT_Y_OFFSCREEN;
        case 1:
            gMainMenu->slotX[i] = SLOT_X_OFFSCREEN;
            break;
        }
    }
    gMainMenu->selectedSlot = 0;
}

/*
 * Sets up the main menu screen: callbacks, backgrounds, graphics, palettes, entries, completion
 * marks, title and description.
 */
void InitMainMenuScreen(void)
{
    u16 entryOffset;

    SetMainCallback(&UpdateMenuFrame + 1);
    SetVBlankCallback(&UpdateMenuVBlank + 1);
    SetupBackgrounds(&gDefaultBackgroundSetup);
    gMainMenu->animationState = 0;
    gMainMenu->isCancelled = 0;
    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    ClearBg3TilemapBuffer();
    ResetStringCache(0);
    LoadMenuBackground_MenuBackground(0, 0, 0);
    SetupMenuEntrySlots(0);
    UpdateMenuCompletionMarks();
    if (gMenuDepth != 0)
    {
        LoadScreenTitle(gMainMenuEntries2[gMenuPath[gMenuDepth - 1]].screenTitle, 0, 4, 0);
    }
    else
    {
        LoadScreenTitle(6, 0, 4, 1);
    }
    LoadCoPortraitGraphics(0, 0x28);
    LoadPalette(GetCoPalette(0), CO_PALETTE_OFFSET, PALETTE_BYTES);
    CopyMemory(&gPanelTiles, PANEL_TILES_VRAM, PANEL_TILES_SIZE);
    CopyMemory(&gPanelTiles, PANEL_TILES_VRAM + PANEL_TILES_SIZE, PANEL_TILES_SIZE);
    CopyMemory(&gMenuDescriptionWindowEdgeTile, DESCRIPTION_EDGE_TILES_VRAM, 0x20);
    DrawTilemapRect(&gBg1TilemapBuffer, &gScreenTitlePanelTilemap, 0, 1, 0x4080);
    DrawTilemapRect(&gBg1TilemapBuffer, &gMenuDescriptionWindowTilemap, 1, 0xD, 0x4088);
    LoadPalette(&gPanelPalette, PANEL_PALETTE_OFFSET, PALETTE_BYTES);
    LoadPalette(&gMenuEntryPalettes, 0x3C0, PALETTE_BYTES);
    LoadPalette(&gMenuEntryPalettes, 0x3E0, PALETTE_BYTES);
    ((s32 (*)(void *, s32))DecompressNow)(&gMainMenuCursorGraphics, CURSOR_TILES_VRAM);
    entryOffset = 0x94;
    LoadPalette((*(u8 *)((u16 *)gMainMenuEntries2 + entryOffset) << 5) + &gMenuEntryPalettes,
                ENTRY_PALETTE_OFFSET, PALETTE_BYTES);
    LoadPalette(&gMenuEntryPalettes, 0x240, PALETTE_BYTES);
    CopyMemory(&gMenuCursorTiles, CURSOR_TILES_SRC_VRAM, CURSOR_TILES_SIZE);
    LoadPalette(&gWindowTextPalette, WINDOW_TEXT_PALETTE_OFFSET, PALETTE_BYTES);
    CreateTask(&gMenuDescriptionScript, 0);
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
    SetupMainMenuBlending();
}

/*
 * Advances the current main menu animation: scrolling the entries (states 1 and 2), opening a
 * submenu (3 to 6) or returning to the parent menu (7 to 10); state 0 means idle.
 */
void UpdateMainMenuAnimation(void)
{
    s16 i;
    s16 moving;
    s16 position;
    s16 targetX;
    s16 sourceIndex;

    switch (gMainMenu->animationState)
    {
    case 1:
    case 2:
        gMainMenu->scrollDistanceLeft -= 4;
        for (i = 0; i < gMainMenu->slotCount; i++)
        {
            if (gMainMenu->animationState & 1)
            {
                gMainMenu->slotY[i] = (gMainMenu->slotY[i] + 4) & 0xff;
            }
            else
            {
                gMainMenu->slotY[i] = (gMainMenu->slotY[i] - 4) & 0xff;
                if (gMainMenu->slotY[i] + 0x20 > 0xd8)
                    gMainMenu->slotY[i] = (gMainMenu->slotY[i] - 0x128) & 0xff;
            }
            if (gMainMenu->slotY[i] >= 0xb8 && gMainMenu->slotY[i] < 0xe0)
                gMainMenu->slotY[i] = (gMainMenu->slotY[i] - 0xd8) & 0xff;
            UpdateMenuEntryX(i);
            if (gMainMenu->scrollDistanceLeft <= 0)
            {
                for (i = 0; i < gMainMenu->slotCount; i++)
                {
                    if (gMainMenu->animationState & 1)
                    {
                        sourceIndex = i + 1;
                        if (i == gMainMenu->slotCount - 1)
                            sourceIndex = 0;
                    }
                    else
                    {
                        sourceIndex = i - 1;
                        if (i == 0)
                            sourceIndex = gMainMenu->slotCount - 1;
                    }
                    gMainMenu->slotY[i] = gMainMenu->slotTargetY[sourceIndex] & 0xff;
                    UpdateMenuEntryX(i);
                }
                for (i = 0; i < gMainMenu->slotCount; i++)
                    gMainMenu->slotTargetY[i] = gMainMenu->slotY[i];
                RestartMenuDescription();
                gMainMenu->animationState = 0;
                return;
            }
        }
        break;
    case 3:
        StartMenuEntryToTitleAnimation((gMainMenu->slotX[gMainMenu->selectedSlot] + 0x41) & 0x1ff,
                                       gMainMenu->slotY[gMainMenu->selectedSlot] + 0x10, 0xc);
        ((void (*)(void *, u32))DecompressNow)(
            gMainMenuEntries2[gMainMenu->slotEntries[gMainMenu->selectedSlot] & 0x7f].labelGraphics,
            0x06015F00);
        gScreenTitleState = 1;
        gMainMenu->animationState = 4;
    case 4:
        moving = 0;
        for (i = 0; i < gMainMenu->slotCount; i++)
        {
            if (i != gMainMenu->selectedSlot)
            {
                if (gMainMenu->slotY[i] < 0x40 || gMainMenu->slotY[i] > 0xc0)
                {
                    if ((position = gMainMenu->slotY[i]) < 0xc0)
                        position |= 0x100;
                    gMainMenu->slotY[i] = (position + 0xe0) / 2;
                    if ((gMainMenu->slotY[i] - 0xe0) / 2 == 0)
                        gMainMenu->slotY[i] = 0xe0;
                    else
                        moving++;
                }
                else
                {
                    gMainMenu->slotY[i] = (gMainMenu->slotY[i] + 0xb8) / 2;
                    if ((gMainMenu->slotY[i] - 0xb8) / 2 == 0)
                        gMainMenu->slotY[i] = 0xb8;
                    else
                        moving++;
                }
                UpdateMenuEntryX(i);
                if (moving == 0)
                    gMainMenu->animationState = 5;
            }
        }
        break;
    case 5:
        EnterSubmenu(gMainMenu->slotEntries[gMainMenu->selectedSlot]);
        SetupMenuEntrySlots(1);
        gMenuDepth++;
        gMainMenu->animationState = 6;
    case 6:
        moving = 0;
        for (i = 0; i < gMainMenu->slotCount; i++)
        {
            targetX = GetMenuEntryX(i);
            position = gMainMenu->slotX[i];
            if (targetX != position)
            {
                if (targetX > 0x100 && position < 0x180)
                    position += 0x200;
                if ((position -= 10) < targetX)
                    position = targetX;
                gMainMenu->slotX[i] = position & 0x1ff;
                if (gMainMenu->slotX[i] != targetX)
                    moving++;
            }
        }
        if (moving == 0)
        {
            EndTaskByScript((s32)&gMenuEntryToTitleScript);
            RestartMenuDescription();
            gMainMenu->animationState = 0;
        }
        break;
    case 7:
        gMenuDepth--;
        gScreenTitleState = 3;
        StartTitleToMenuEntryAnimation(0x20, 0xc, 0xc);
        gMainMenu->animationState = 8;
        break;
    case 8:
        position = 6;
        if (gMenuDepth != 0)
            position = gMainMenuEntries2[gMenuPath[gMenuDepth - 1]].screenTitle;
        LoadScreenTitle(position, 0, 4, 0x164);
        gMainMenu->animationState = 9;
    case 9:
        moving = 0;
        for (i = 0; i < gMainMenu->slotCount; i++)
        {
            if ((position = gMainMenu->slotX[i]) != 0x100)
            {
                if (position < 0x180)
                    position += 0x200;
                position += 10;
                if (position > 0x300)
                    position = 0x100;
                gMainMenu->slotX[i] = position & 0x1ff;
                if (gMainMenu->slotX[i] != targetX)
                    moving++;
            }
        }
        if (moving == 0)
        {
            ReturnToParentMenu();
            SetupMenuEntrySlots(2);
            gMainMenu->animationState = 10;
        }
        break;
    case 10:
        moving = 0;
        for (i = 1; i < gMainMenu->slotCount; i++)
        {
            if (i < gMainMenu->slotCount / 2)
            {
                position = (gMainMenu->slotY[i] + gMainMenu->slotTargetY[i]) / 2;
                if ((position - gMainMenu->slotTargetY[i]) / 2 == 0)
                    position = gMainMenu->slotTargetY[i];
                else
                    moving++;
            }
            else
            {
                if ((position = gMainMenu->slotTargetY[i]) < 0x40 && gMainMenu->slotY[i] >= 0xc0)
                    position |= 0x100;
                position = ((position + gMainMenu->slotY[i]) / 2) & 0xff;
                if ((gMainMenu->slotTargetY[i] - position) / 2 == 0)
                    position = gMainMenu->slotTargetY[i];
                else
                    moving++;
            }
            gMainMenu->slotY[i] = position;
            UpdateMenuEntryX(i);
        }
        if (moving == 0)
        {
            EndTaskByScript((s32)&gTitleToMenuEntryScript);
            RestartMenuDescription();
            gMainMenu->animationState = 0;
        }
        break;
    }
}

/*
 * Handles the keys in the main menu: up/down scrolls the entries, A or Start chooses an entry or
 * opens its submenu, B goes back or cancels; also advances the running menu animation.
 */
void UpdateMainMenuInput(void)
{
    u16 targetSlot;
    s16 targetEntry;
    s16 entryIndex;
    u8 selectedEntry;

    if (gMainMenu->animationState == 0)
    {
        if (gKeyState->pressed & 0xB)
        {
            u8 currentEntry = gMenuPath[gMenuDepth];
            if ((u8)(currentEntry - 0x16) <= 1)
                gMenuEntryToReselect = currentEntry;
            if (gKeyState->pressed & 9)
            {
                gMenuPath[gMenuDepth] = gMainMenu->slotEntries[gMainMenu->selectedSlot] & MENU_ENTRY_MASK;
                if (gMenuDepth == 0)
                    ((struct PlayerProgressHead *)gPlayerProgress)->lastMenuEntry = gMenuPath[gMenuDepth];
                PlaySoundEffect(0x71);
                if (HasVisibleSubmenu(gMainMenu->slotEntries[gMainMenu->selectedSlot]) == 0)
                {
                    gSelectedMenuEntry = selectedEntry = gMenuPath[gMenuDepth];
                }
                else
                {
                    gMainMenu->animationState = 3;
                    return;
                }
            }
            else
            {
                PlaySoundEffect(SOUND_CANCEL);
                if (gMenuDepth != 0)
                {
                    gMainMenu->animationState = 7;
                    return;
                }
                gMainMenu->isCancelled++;
            }
            EndTextTasks();
            ClearTaskUpdateFunction(gCurrentTask);
            return;
        }

        if (gKeyState->held & 0xC0)
        {
            targetSlot = (gMainMenu->selectedSlot + gMainMenu->slotCount / 2) % gMainMenu->slotCount;

            if (gKeyState->held & 0x40)
            {
                gMainMenu->animationState = 1;
                targetEntry = gMainMenu->slotEntries[(gMainMenu->selectedSlot + gMainMenu->slotCount / 2 + 1)
                                                     % gMainMenu->slotCount];
                for (entryIndex = 0; entryIndex < gMainMenu->entryCount; entryIndex++)
                {
                    if (gVisibleMenuEntries[entryIndex] == targetEntry)
                    {
                        entryIndex--;
                        if (entryIndex < 0)
                            entryIndex = gMainMenu->entryCount - 1;
                        break;
                    }
                }
                selectedEntry = gMainMenu->selectedSlot;
                if (selectedEntry == 0)
                    selectedEntry = gMainMenu->slotCount;
                gMainMenu->selectedSlot = selectedEntry - 1;
            }
            else
            {
                gMainMenu->animationState = 2;
                targetEntry = gMainMenu->slotEntries[(gMainMenu->selectedSlot + gMainMenu->slotCount / 2 - 1)
                                                     % gMainMenu->slotCount];
                for (entryIndex = 0; entryIndex < gMainMenu->entryCount; entryIndex++)
                {
                    if (gVisibleMenuEntries[entryIndex] == targetEntry)
                    {
                        entryIndex++;
                        if (entryIndex > gMainMenu->entryCount - 1)
                            entryIndex = 0;
                        break;
                    }
                }
                if (gMainMenu->selectedSlot == gMainMenu->slotCount - 1)
                    gMainMenu->selectedSlot = 0;
                else
                    gMainMenu->selectedSlot++;
            }

            gMenuPath[gMenuDepth] = gMainMenu->slotEntries[gMainMenu->selectedSlot];
            gMainMenu->scrollDistanceLeft = gMainMenu->slotSpacing;
            LoadMenuEntrySlot(targetSlot, entryIndex);
            PlaySoundEffect(SOUND_CURSOR);
        }
        else
        {
            DrawMenuSelectionCursor();
        }
    }

    if (gMainMenu->animationState != 0)
        UpdateMainMenuAnimation();
}

/* Sets the task script flag if the player left the main menu with B at the top level. */
void SignalMainMenuCancelled(void)
{
    if (gMainMenu->isCancelled != 0)
    {
        gScriptCancelRequested = 1;
    }
}

/*
 * Draws the main menu sprites: large CO picture, screen title, entry labels and the glowing mark
 * on entries with a saved game.
 */
void DrawMainMenu(void)
{
    u8 slot;
    u16 colorIndex;
    u16 palette;

    DrawSprite(0x98, 4, &gCoPortraitSprite, 0x5C28);
    DrawScreenTitle(0, 4);
    for (slot = 0; slot < gMainMenu->slotCount; slot++)
    {
        if (gMainMenu->slotEntries[slot] & 0x80)
        {
            u16 x = 0x42;
            u16 cur = gMainMenu->slotY[gMainMenu->selectedSlot];
            u16 y = (gMainMenu->slotY[slot] + 0x18) & 0xff;

            palette = 0xe;
            if (y > cur && y < cur + 0x20)
                palette = 0xf;
            DrawSprite((x + gMainMenu->slotX[slot]) & 0x1ff, y, &gSavedGameMarkSprite,
                       (palette << 12) | 0xd68);
        }
        if (gMainMenu->completionMarks[gMainMenu->slotEntries[slot] & 0x7f] == 0xd)
            palette = 0xd;
        else
            palette = slot + 6;
        DrawSprite(gMainMenu->slotX[slot] & 0x1ff, gMainMenu->slotY[slot] & 0xff, &gMenuLabelSprite,
                   (slot * 0x40 + 0x178) | (palette << 12) | 0xc00);
    }
    colorIndex = (gFrameCounter % 120) >> 2;
    colorIndex %= 15;
    LoadPaletteAlt(&gSavedGameMarkColors[colorIndex], 0x3fe, 2);
}

/*
 * Cycles the eight glowing colours of sprite palette 13, used by special menu labels, and queues
 * the drawing of the main menu.
 */
void UpdateMainMenuDisplay(void)
{
    u32 nextIndex;
    u16 colourIndex;
    u8 *color;

    colourIndex = 0;
    do
    {
        color = ((((u32)(((u32)(gFrameCounter + colourIndex)) >> 1)) % 15U) * 2) + (&gSpecialMenuLabelColors);
        nextIndex = colourIndex + 1;
        LoadPaletteAlt(color, ((u32)((nextIndex << 0x11) + 0x03A00000)) >> 0x10, 2);
        colourIndex = nextIndex;
    } while (((u32)colourIndex) <= 7U);
    QueueDrawCallback(&DrawMainMenu + 1, 0x7F);
}

/* Starts the task that draws the main menu every frame. */
void StartMainMenuDisplayTask(void)
{
    CreateTask(gMainMenuDisplayTaskScript, 0);
}

/* Ends the task that draws the main menu. */
void EndMainMenuDisplayTask(void)
{
    EndTaskByScript((s32)gMainMenuDisplayTaskScript);
}

/* Registers the scrolling of the menu background picture as a repeated callback. */
void StartMenuBackgroundScroll_MainMenu(void)
{
    AddFrameCallback(&ScrollMenuBackground + 1);
}

/* Starts the task script that runs the main menu screen. */
void StartMainMenu(void)
{
    CreateTask(gMainMenuTaskScript, 0);
}

/* Stores the given entry as the selected main menu entry at the top level. */
void SetTopMenuEntry(u16 entry)
{
    gMenuPath[0] = entry;
}
