/*
 * Unit list screen: lists the active player's units sorted by type, HP, fuel or ammo, lets the
 * player choose one with the cursor, and returns the chosen unit to the map when the list closes.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "ai.h"
#include "sound.h"

enum
{
    SORT_BY_TYPE = 0,
    SORT_BY_HP = 1,
    SORT_BY_FUEL = 2,
    SORT_BY_AMMO = 3
};

#define VISIBLE_UNIT_ROWS 6

/* The cursor flash delay and phase are in the unnamed part of the unit list task work area. */
#define UNIT_LIST_FLASH_DELAY(task) (*(u16 *)&(task)->filler23[1])
#define UNIT_LIST_FLASH_TIMER(task) (*(u16 *)&(task)->filler23[3])

extern u8 gUnitCountIconPaletteNumber;
extern u8 gUnitListCursorFillTiles;
extern u8 gUnitListCursorSprite;
extern const u8 gUnitListScreenScript[];
extern u8 gUnitListSortColumnPositions[];
extern s32 *gUnitListSortHighlightSprites[];
extern u16 gUnitListWindowTilemap[];

/*
 * Sets up the unit list screen: resets cursor, scroll and sort column, loads tiles and palettes,
 * sorts the units, and prints the army name, cursor position / unit count, funds and rows.
 */
void InitUnitListScreen(struct UnitListTask *task)
{
    u16 afterTank;
    u16 afterRecon;
    u16 afterAPC;
    u16 afterCruiser;
    s32 displayedPosition;
    s32 tileIndex;
    u8 *spriteGraphics;
    s32 zero = 0;

    task->chosenUnit = 0;
    task->arrowTimer = 0;
    task->sortColumn = 0;
    task->cursorIndex = 0;
    task->scrollIndex = 0;

    tileIndex = 0x156;
    LoadSpritePicture((u16)(LoadSpritePicture(tileIndex, 0x43) + tileIndex), 0x44);
    LoadArmyEmblemGraphics(gActivePlayer, 0x158);

    tileIndex += 6;
    afterTank = LoadSpritePicture(tileIndex, UNIT_TANK) + tileIndex;
    afterRecon = afterTank + LoadSpritePicture(afterTank, UNIT_RECON);
    afterAPC = afterRecon + LoadSpritePicture(afterRecon, UNIT_APC);
    afterCruiser = afterAPC + LoadSpritePicture(afterAPC, UNIT_CRUISER);
    LoadSpritePicture((u16)(afterCruiser + LoadSpritePicture(afterCruiser, 0x31)), 0x19);

    CopyMemory(&gStatusTabCursorTiles, 0x060129A0, 0x60);
    CopyMemory(&gStatusTabCursorTiles + 0x20, 0x06012A00, 0x40);
    CopyMemory(&gUnitListCursorFillTiles, 0x06012A40, 0x40);
    CopyMemory(&gUnitListCursorFillTiles, 0x06012A80, 0x40);

    spriteGraphics = (u8 *)gSpriteGraphicsInfo;
    LoadPalette((gUnitCountIconPaletteNumber << 5) + &gSpritePalettes, 0x3C0, 0x20);
    LoadPaletteAlt(gStatusTabCursorArmyColors[gPlayers[gActivePlayer].army - 1], 0x3DE, 2);
    LoadPalette((spriteGraphics[4] << 5) + &gSpritePalettes, 0x280, 0x20);
    LoadPalette((spriteGraphics[0xCC] << 5) + &gSpritePalettes, 0x2A0, 0x20);
    LoadPalette((gUnitCountIconPaletteNumber << 5) + &gSpritePalettes, 0x2C0, 0x20);

    DrawSprite(0xE, ((((s32)task->cursorIndex - (s32)task->scrollIndex) << 0x14) + 0x3A0000) >> 0x10,
               &gUnitListCursorSprite, 0xE54D);
    ResetStringCache(0);
    ClearBg0TilemapBuffer();
    ClearBg2TilemapBuffer();

    DrawTilemapRect(gBg2TilemapBuffer, gUnitListWindowTilemap, 1, 0, 0x8330);
    BuildSortedUnitList(task, task->sortColumn);

    DrawTextImmediately(4, 1, gBg0TilemapBuffer, gArmyNames2[gPlayers[gActivePlayer].army], 0x8000, zero);

    if (task->unitCount == 0)
        displayedPosition = task->unitCount;
    else
        displayedPosition = task->cursorIndex + 1;

    DrawNumber(0x10, 1, gBg0TilemapBuffer, displayedPosition, 0x8000, 0);
    DrawTextImmediately(0x11, 1, gBg0TilemapBuffer, gTextFuelSeparator, 0x8000, 0);
    DrawNumber(0x13, 1, gBg0TilemapBuffer, task->unitCount, 0x8000, 0);
    DrawNumber(0x1B, 1, gBg0TilemapBuffer, gPlayers[gActivePlayer].funds, 0x8000, 0);

    DrawUnitListRows(task);
    RequestBg0TilemapUpdate();
    RequestBg2TilemapUpdate();
}

/* Restarts the cursor colour flash in the middle of its cycle and pauses it for 16 frames. */
void ResetUnitListCursorFlash(struct UnitListTask *task)
{
    UNIT_LIST_FLASH_TIMER(task) = 0x31;
    UNIT_LIST_FLASH_DELAY(task) = 0x10;
}

/* Moves the cursor colour along the current army's colour ramp once the pause has run out. */
void UpdateUnitListCursorFlash(struct UnitListTask *task)
{
    u16 flashFrame;
    u16 delay;

    if (UNIT_LIST_FLASH_TIMER(task) > 0x61)
        UNIT_LIST_FLASH_TIMER(task) = 0;
    if (UNIT_LIST_FLASH_TIMER(task) <= 0x30)
        flashFrame = UNIT_LIST_FLASH_TIMER(task);
    else
        flashFrame = 0x62 - UNIT_LIST_FLASH_TIMER(task);

    LoadPaletteAlt(gStatusTabCursorArmyColors[gPlayers[gActivePlayer].army - 1]
                       + ((u32)((flashFrame / 7U) << 0x10) >> 0xF),
                   0x3DE, 2);

    delay = UNIT_LIST_FLASH_DELAY(task);
    if (delay == 0)
        UNIT_LIST_FLASH_TIMER(task) = UNIT_LIST_FLASH_TIMER(task) + 1;
    else
        UNIT_LIST_FLASH_DELAY(task) = delay - 1;
}

/*
 * Handles the unit list keys: up/down move the cursor, L/R move by six rows, left/right change the
 * sort column, Start/Select reverse the order; then refreshes the list if something changed.
 */
void UpdateUnitListInput(struct UnitListTask *task)
{
    s32 redraw;
    u16 scrollLimit;
    s32 nextScroll;
    s32 lastScroll;
    u8 newCursor;

    redraw = 0;

    if (gKeyState->repeated & KEY_UP)
    {
        if (task->cursorIndex == 0)
            return;
        task->cursorIndex--;
        redraw = 1;
        ResetUnitListCursorFlash(task);
        newCursor = task->cursorIndex;
        if (newCursor == task->scrollIndex && newCursor != 0)
            task->scrollIndex = newCursor - 1;
        else if (task->cursorIndex == task->scrollIndex - 1)
            task->scrollIndex = task->cursorIndex;
        PlaySoundEffect(SOUND_CURSOR);
    }

    if (gKeyState->repeated & KEY_DOWN)
    {
        if (task->cursorIndex >= task->unitCount - 1)
            return;
        task->cursorIndex++;
        redraw = 1;
        ResetUnitListCursorFlash(task);
        if ((u32)task->unitCount <= VISIBLE_UNIT_ROWS - 1)
            scrollLimit = 0;
        else
            scrollLimit = task->unitCount - VISIBLE_UNIT_ROWS;
        if (task->cursorIndex - task->scrollIndex == VISIBLE_UNIT_ROWS - 1
            && task->scrollIndex < (s16)scrollLimit)
            task->scrollIndex = task->scrollIndex + 1;
        else
        {
            nextScroll = task->scrollIndex + 1;
            if (task->cursorIndex - nextScroll > VISIBLE_UNIT_ROWS - 2)
                task->scrollIndex = nextScroll;
        }
        PlaySoundEffect(SOUND_CURSOR);
    }

    if (gKeyState->repeated & KEY_L)
    {
        if (task->scrollIndex == 0)
            return;
        redraw = 1;
        scrollLimit = task->cursorIndex - task->scrollIndex;
        if (task->cursorIndex - (s16)scrollLimit <= VISIBLE_UNIT_ROWS - 1)
        {
            task->cursorIndex = scrollLimit;
            task->scrollIndex = 0;
        }
        else
        {
            task->cursorIndex -= VISIBLE_UNIT_ROWS;
            task->scrollIndex -= VISIBLE_UNIT_ROWS;
        }
        PlaySoundEffect(SOUND_CURSOR);
    }

    if (gKeyState->repeated & KEY_R)
    {
        u8 cur;
        cur = task->scrollIndex;
        lastScroll = task->unitCount - VISIBLE_UNIT_ROWS;
        if (cur >= lastScroll)
            return;
        redraw = 1;
        scrollLimit = task->cursorIndex - cur;
        if (task->cursorIndex - (s16)scrollLimit + VISIBLE_UNIT_ROWS * 2 > task->unitCount)
        {
            task->scrollIndex = lastScroll;
            task->cursorIndex = lastScroll + scrollLimit;
        }
        else
        {
            task->cursorIndex += VISIBLE_UNIT_ROWS;
            task->scrollIndex += VISIBLE_UNIT_ROWS;
        }
        PlaySoundEffect(SOUND_CURSOR);
    }

    if (gKeyState->repeated & KEY_LEFT)
    {
        if (task->sortColumn == SORT_BY_TYPE)
            task->sortColumn = SORT_BY_AMMO;
        else
            task->sortColumn--;
        redraw = 1;
        ResetUnitListCursorFlash(task);
        PlaySoundEffect(SOUND_CURSOR);
    }

    if (gKeyState->repeated & KEY_RIGHT)
    {
        if ((u32)task->sortColumn > SORT_BY_FUEL)
            task->sortColumn = SORT_BY_TYPE;
        else
            task->sortColumn++;
        redraw = 1;
        ResetUnitListCursorFlash(task);
        PlaySoundEffect(SOUND_CURSOR);
    }

    if (gKeyState->pressed & (KEY_SELECT | KEY_START))
    {
        if (task->unitCount == 0)
            return;
        gUnitListSortDescending = (gUnitListSortDescending + 1) & 1;
        redraw = 1;
        PlaySoundEffect(SOUND_CURSOR);
    }

    if (redraw == 1)
        RefreshUnitList(task);
}

/*
 * Draws the highlight and two swaying arrows around the current sort column, and the up and down
 * scroll arrows when more units exist above or below.
 */
void DrawUnitListArrows(struct UnitListTask *task)
{
    u8 *arrowTimer;
    u8 frameCounter;
    u16 sway;
    s32 column;

    arrowTimer = &task->arrowTimer;
    if ((u32)(*arrowTimer) > 0x1DU)
    {
        *arrowTimer = 0;
    }
    sway = *arrowTimer;
    frameCounter = sway;
    if ((u32)sway > 0xEU)
    {
        sway = (u16)(0x1E - sway);
    }
    sway = (u16)((u32)sway / 5U);
    *arrowTimer = frameCounter + 1;

    DrawSprite((s16)(gUnitListSortColumnPositions[task->sortColumn * 3 + 1] - sway), 0x28, &gSprite8x8,
               0x6157);
    DrawSprite((s16)((gUnitListSortColumnPositions[task->sortColumn * 3 + 2] + sway) | 0x1000), 0x28,
               &gSprite8x8, 0x6157);

    column = task->sortColumn;
    DrawSprite(gUnitListSortColumnPositions[column * 3] - 4, 0x28, gUnitListSortHighlightSprites[column],
               0xE54D);

    if (task->scrollIndex != 0)
    {
        DrawBobbingArrow(0x19, 0x38, 4);
    }
    if (task->unitCount > 5U && (s32)task->scrollIndex < (s32)task->unitCount - 6)
    {
        DrawBobbingArrow(0x19, 0x97, 5);
    }
}

/*
 * Handles the unit list keys and draws the row cursor if the list is not empty, then draws the
 * arrows, the army emblem and the heading icons.
 */
void UpdateUnitListCursorAndSprites(struct UnitListTask *task)
{
    if (task->unitCount != 0)
    {
        UpdateUnitListInput(task);
        DrawSprite(0xE, (s32)(((task->cursorIndex - task->scrollIndex) << 0x14) + 0x3A0000) >> 0x10,
                   &gUnitListCursorSprite, 0xE54D);
    }
    DrawUnitListArrows(task);
    DrawSprite(0xC, 8, &gSprite16x16, 0x4158);
    DrawSprite(0x6A, 8, &gSprite16x16, 0x6168);
    DrawSprite(0xA2, 8, &gSprite16x16, 0x616C);
    DrawSprite(0x4C, 0x20, &gSprite16x16, 0x5170);
    DrawSprite(0x7A, 0x20, &gSprite16x16, 0x5164);
    DrawSprite(0x9D, 0x20, &gSprite16x16, 0x6160);
    DrawSprite(0xC8, 0x20, &gSprite16x16, 0x615C);
}

/*
 * Runs the unit list each frame: A chooses the unit (or the outermost transport carrying it) and
 * closes the screen, B cancels, otherwise the cursor and sprites are updated.
 */
void UpdateUnitListScreen(struct UnitListTask *task)
{
    s16 idx;
    u8 unitNumber;

    if (gKeyState->pressed & KEY_A)
    {
        idx = task->cursorIndex;
        while (idx >= 0)
        {
            unitNumber = gUnitList[idx];
            if (GetUnitCargoDepth(task, unitNumber) == 0)
            {
                break;
            }
            idx--;
        }

        task->chosenUnit = unitNumber;
        PlaySoundEffect(SOUND_CONFIRM);
        ClearTaskUpdateFunction(gCurrentTask);
    }
    else if (gKeyState->pressed & KEY_B)
    {
        PlaySoundEffect(SOUND_CANCEL);
        ClearTaskUpdateFunction(gCurrentTask);
        gScriptCancelRequested = 1;
    }
    else
    {
        UpdateUnitListCursorFlash(task);
        UpdateUnitListCursorAndSprites(task);
    }
}

/*
 * Redraws the map, then clears the background 0 (text) tilemap and requests its update; used by
 * three screen scripts, including the unit list, when they close.
 */
void RedrawMapAndClearText(void)
{
    RedrawMap();
    ClearBg0TilemapBuffer();
    RequestBg0TilemapUpdate();
}

/* Empties the cache of rendered strings with a tile offset of 0; a script step shared by three screens. */
void ResetStringCacheToStart(void)
{
    ResetStringCache(0);
}

/* After the unit list closes, places the map cursor on the chosen unit, if any, and scrolls the map to it. */
void MoveCursorToListedUnit(struct UnitListTask *task)
{
    struct Unit *unit;
    u16 *unitNumber;

    if (*(u16 *)&task->chosenUnit != 0)
    {
        unitNumber = (u16 *)&task->chosenUnit;
        unit = (struct Unit *)((u8 *)gUnits + (gActiveArmyUnitBase + *unitNumber) * 0xC);
        ScrollMapToCell(unit->x, unit->y);
    }
}

/* Starts the task script of the unit list screen. */
void OpenUnitListScreen(void)
{
    CreateTask(gUnitListScreenScript, 0);
}
