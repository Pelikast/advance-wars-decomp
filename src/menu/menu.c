/*
 * Menus: opening, drawing, cursor, buttons and closing of the item menus used on the battle map
 * and on the full screen pages, the stack of menus to reopen, and the framed windows drawn
 * behind them.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "turn.h"
#include "menu.h"
#include "campaign.h"
#include "editor.h"
#include "sound.h"
#include "lib.h"

#define PIXELS_PER_ROW 16

/* Rules that the events of a battle can put on an action. */
#define RULE_FORBIDDEN   1
#define RULE_RUNS_SCRIPT 2

#define TILEMAP_WIDTH     32
#define BLANK_TEXT_TILE   0x174
#define BLANK_WINDOW_TILE 0x33F
#define FIRST_WINDOW_TILE 0x330

/* Corners of a window, with background palette 8. */
#define WINDOW_TOP_LEFT_TILE     0x8330
#define WINDOW_TOP_RIGHT_TILE    0x8332
#define WINDOW_BOTTOM_LEFT_TILE  0x8360
#define WINDOW_BOTTOM_RIGHT_TILE 0x8362

#define BG0_TILEMAP_VRAM      0x06007000
#define DIALOGUE_TILEMAP_VRAM 0x0600E800
#define WINDOW_TILES_VRAM     (0x06000000 + FIRST_WINDOW_TILE * 0x20)
#define BG_TILESET_SIZE       0x4000

/* Position of a palette of 16 colors in palette memory. */
#define PALETTE_SIZE              0x20
#define BG_PALETTE_OFFSET(number) ((number) * PALETTE_SIZE)
#define SPRITE_PALETTE(number)    (0x200 + (number) * PALETTE_SIZE)

/* Address stored for a function in Thumb code: bit 0 is set. */
#define THUMB_FUNCTION(function) ((void (*)())((u8 *)(function) + 1))

typedef void (*MenuItemFunction)(u8 item, u8 row, u8 state);

/* Cursor of a scrolling list. */
struct ListCursor
{
    u8 position;
    u8 lastPosition;
    u8 visibleRows;
    u8 firstVisible;
    u8 topMargin;    /* closer to the top than this, the list scrolls up */
    u8 bottomMargin; /* further from the top than this, the list scrolls down */
};

extern u8 gMenuCursorTaskScript;
extern u8 gArmyWindowSpritePalettes;
extern struct MenuStackEntry gMenuStack[];
extern struct MenuStackEntry *gMenuStackTop;

/* Window tiles, each in two alternating versions. */
extern const u16 gWindowTopEdgeTiles[2];
extern const u16 gWindowLeftEdgeTiles[2];
extern const u16 gWindowInteriorTiles[2];
extern const u16 gWindowInteriorRightTiles[2];
extern const u16 gWindowRightEdgeTiles[2];
extern const u16 gWindowBottomEdgeTiles[2];

/* Turns off hardware window 0. */
void DisableHardwareWindow0(void)
{
    gDispCnt.window0Enabled = 0;
}

/*
 * Turns on hardware window 0 over a rectangle given in pixels. All layers show inside and
 * outside, but color effects work only inside.
 */
void EnableHardwareWindow0(s16 x, s16 y, s16 width, s16 height)
{
    gDispCnt.window0Enabled = 1;
    REG_WIN0H = (x << 8) | (x + width);
    REG_WIN0V = (y << 8) | (y + height);
    REG_WININ = 0x3F;
    REG_WINOUT = 0x1F;
}

/*
 * Runs the function of the selected item for the button just pressed: Select, A (with an error
 * sound if the item is greyed out) or B.
 */
void HandleMenuButtons(struct MenuTask *menu)
{
    if (gKeyState->pressed & KEY_SELECT)
    {
        u8 row = menu->cursorRow;
        u8 item = menu->visibleItems[row];
        MenuItemFunction function = menu->items[item].onSelect;

        if (function != NULL)
            function(item, row, menu->itemStates[item]);
    }
    else if (gKeyState->pressed & KEY_A)
    {
        u8 row;
        u8 item;
        MenuItemFunction function;

        if (((s32 (*)(s32))ApplyActionRule)(menu->items[menu->visibleItems[menu->cursorRow]].action)
            != RULE_RUNS_SCRIPT)
        {
            if (menu->itemStates[menu->visibleItems[menu->cursorRow]] & MENU_ITEM_GREYED_OUT)
                PlaySoundEffect(SOUND_ERROR);
            else
                PlaySoundEffect(SOUND_CONFIRM);

            row = menu->cursorRow;
            item = menu->visibleItems[row];
            function = menu->items[item].onConfirm;
            if (function != NULL)
                function(item, row, menu->itemStates[item]);
        }
    }
    else if (gKeyState->pressed & KEY_B)
    {
        u8 row;
        u8 item;
        MenuItemFunction function;

        EndTaskByScript((s32)&gInstantTextNextFrameTaskScript);
        row = menu->cursorRow;
        item = menu->visibleItems[row];
        function = menu->items[item].onCancel;
        if (function != NULL)
            function(item, row, menu->itemStates[item]);
        PlaySoundEffect(SOUND_CANCEL);
    }
}

/* Runs the highlight function of the item under the cursor, if it has one. */
void RunMenuItemHighlightFunction(struct MenuTask *menu)
{
    u8 row = menu->cursorRow;
    u8 item = menu->visibleItems[row];
    MenuItemFunction function = menu->items[item].onHighlight;

    if (function != NULL)
        function(item, row, menu->itemStates[item]);
}

/*
 * Moves the menu cursor with Up and Down, wrapping around only on a fresh key press. Returns 1 if
 * it moved.
 */
s32 MoveMenuCursor(struct MenuTask *menu)
{
    s32 hasMoved = 0;
    u32 rowCount = menu->visibleItemCount;

    if (rowCount > 1)
    {
        if (gKeyState->repeated & KEY_UP)
        {
            if (menu->cursorRow == 0)
            {
                if (gKeyState->repeated == gKeyState->pressed)
                    menu->cursorRow = rowCount;
                else
                    return 0;
            }
            menu->cursorRow--;
            hasMoved = 1;
            PlaySoundEffect(SOUND_CURSOR);
        }
        if (gKeyState->repeated & KEY_DOWN)
        {
            if (menu->cursorRow == menu->visibleItemCount - 1)
            {
                if (gKeyState->repeated == gKeyState->pressed)
                    menu->cursorRow = 0xFF; /* becomes 0 just below */
                else
                    return 0;
            }
            menu->cursorRow++;
            hasMoved = 1;
            PlaySoundEffect(SOUND_CURSOR);
        }
        if (hasMoved == 1)
            goto moved; /* needed to match */
    }
    return 0;

moved:
    RunMenuItemHighlightFunction(menu);
    return 1;
}

/* Fills the tilemap buffer of background 0 with the blank tile. */
void ClearBg0Tilemap(void)
{
    s32 i;

    for (i = 0; i < 0x400; i++)
        ((s16 *)gBg0TilemapBuffer)[i] = BLANK_TEXT_TILE;
}

/*
 * Clears background 0 and writes the text of each visible item, one every two tile rows, with
 * another style for greyed out items.
 */
void DrawMenuItems(struct MenuTask *menu)
{
    s16 row;
    u8 item;
    u32 greyedOut;

    gBg0ScrollX = *(vu16 *)&gBg0ScrollY = 0;
    ClearBg0Tilemap();

    for (row = 0; row < menu->visibleItemCount; row++)
    {
        item = menu->visibleItems[row];
        /* Negative if greyed out: the sign bit gives the style, needed to match. */
        greyedOut = -(u8)(MENU_ITEM_GREYED_OUT & menu->itemStates[item]);
        DrawTextImmediately(menu->x + 1, (u16)menu->y + 1 + row * 2, gBg0TilemapBuffer,
                            menu->items[item].text, 0x8000, greyedOut >> 31);
    }

    QueueCopy(gBg0TilemapBuffer, (void *)BG0_TILEMAP_VRAM, sizeof(gBg0TilemapBuffer));
}

/*
 * First step of the menu task: runs the highlight function of the item on the starting row, which
 * is not always the first one.
 */
void HighlightInitialMenuItem(struct MenuTask *menu)
{
    RunMenuItemHighlightFunction(menu);
}

/*
 * Runs every frame while a menu is open: moves the cursor or handles the buttons, then, if the
 * menu is still open, passes the selected row to the cursor task.
 */
void UpdateMenu(struct MenuTask *menu)
{
    if ((u8)MoveMenuCursor(menu) == 0)
        HandleMenuButtons(menu);

    if (FindTaskByScript((s32)&gMenuTaskScript) != -1)
        menu->cursorTask->work.menuCursor.row = menu->cursorRow;
}

/* Puts the cursor back on its map cell, erases the menu text and ends the cursor task. */
void ClearMenuTextAndCursor(struct MenuTask *menu)
{
    ResetCursorPixelPosition();
    ClearBg0Tilemap();
    QueueCopy(gBg0TilemapBuffer, (void *)BG0_TILEMAP_VRAM, sizeof(gBg0TilemapBuffer));
    EndTaskByPointer(menu->cursorTask);
}

/*
 * End function of the full screen menus: removes the text and cursor, then clears the whole
 * visible area of background 2.
 */
void CleanUpFullScreenMenu(struct MenuTask *menu)
{
    ClearMenuTextAndCursor(menu);
    FillTilemapRect(gBg2TilemapBuffer, 0, 0, 32, 20, BLANK_WINDOW_TILE);
    RequestBgTilemapUpdate(2);
}

/*
 * End function of the menus opened over the battle map: removes the text and cursor, restores the
 * map layers, redraws the units and supply warnings, and unlocks map input.
 */
void CleanUpMapMenu(struct MenuTask *menu)
{
    ClearMenuTextAndCursor(menu);
    /* The four values are ignored, but needed to match. */
    ((void (*)(s32, s32, s32, s32))RestoreDefaultLayers)(0, 1, 6, 12);
    DrawVisibleUnits();
    DrawVisibleSupplyWarnings();
    UnlockMapInput();
}

/* First step of the menu cursor task: places the cursor directly on the selected row. */
void InitMenuCursor(struct Task *task)
{
    SetCursorPixelPosition(task->work.menuCursor.x,
                           task->work.menuCursor.y + task->work.menuCursor.row * PIXELS_PER_ROW);
}

/*
 * Runs every frame of the menu cursor task: updates a smoothed position, which is not used for
 * the drawing, and draws the cursor at the selected row.
 */
void UpdateMenuCursor(struct Task *task)
{
    u16 y = task->work.menuCursor.y;
    u32 sum = (s16)(y + 16 + task->work.menuCursor.row * 32) + task->work.menuCursor.smoothedY;

    task->work.menuCursor.smoothedY = (sum + (sum >> 31)) >> 1; /* signed sum / 2, needed to match */
    DrawMenuCursor(task->work.menuCursor.x, y + task->work.menuCursor.row * PIXELS_PER_ROW, 3);
}

/* State function of the menu items that are always shown and can be chosen. */
s32 GetMenuItemStateEnabled(void)
{
    return MENU_ITEM_ENABLED;
}

/* State function of the menu items that are always shown but greyed out. */
s32 GetMenuItemStateGreyedOut(void)
{
    return MENU_ITEM_GREYED_OUT;
}

/* State function of the menu items that are always left out of the menu. */
s32 GetMenuItemStateHidden(void)
{
    return MENU_ITEM_HIDDEN;
}

/* Closes the open menu; no caller seen, probably meant as a menu item function. */
void CloseMenuFromItem(void)
{
    CloseMenu();
}

/* Function run by menu items when B is pressed: closes the open menu. The parameters are not used. */
void CloseMenuOnCancel(void)
{
    CloseMenu();
}

/*
 * Function run by menu items when B is pressed: closes the menu only if neither cargo slot has an
 * unload result yet, so an unload cannot be cancelled.
 */
void CloseMenuOnCancelUnlessUnloaded(void)
{
    if (gUnloadResults[0] + gUnloadResults[1] == 0)
        CloseMenu();
}

/*
 * Returns the width of a text in pixels. Codes 9 and 10 take two bytes and count as 16 pixels,
 * probably icons; one pixel is added before each character that follows an icon.
 */
s32 GetTextWidth(u8 *text)
{
    s32 iconCount;
    u16 width;
    s32 character;
    s32 firstIconCode;

    width = 0;
    iconCount = 0;
    while (*text != 0)
    {
        firstIconCode = 9; /* variable needed to match */
        character = *text;
        if (character <= 10 && character >= firstIconCode)
        {
            width += 16;
            text += 2;
            iconCount++;
        }
        else
        {
            if (width != 0 && iconCount != 0)
                width++;
            width += gFontCharacterWidths[character];
            text++;
        }
    }
    return width;
}

/* Returns the width of a text in tiles of 8 pixels: pixel width plus 3, divided by 8. */
u16 GetTextWidthInTiles(u8 *text)
{
    return ((u16)GetTextWidth(text) + 3) / 8;
}

/*
 * Computes again the state of every item of the open menu, then redraws its texts and window at
 * the right size.
 */
void RefreshMenu(void)
{
    struct MenuTask *menu;
    struct MenuItem *item;
    s16 rowCount;
    u16 textWidth;
    u16 height;
    s32 i;
    u8 rule;
    s32 state;
    u16 width;

    rowCount = 0;
    height = 16;
    textWidth = 0;
    menu = (struct MenuTask *)FindTaskPointerByScript((s32)&gMenuTaskScript);
    i = 0;
    item = menu->items;
    while (item->action != MENU_ITEMS_END)
    {
        rule = GetActionRule(item->action);
        if (rule == RULE_FORBIDDEN)
        {
            menu->itemStates[i] = rule; /* same value as MENU_ITEM_HIDDEN */
        }
        else
        {
            state = item->getState();
            menu->itemStates[i] = state;
            if (!(state & MENU_ITEM_HIDDEN))
            {
                menu->visibleItems[rowCount++] = i;
                width = GetTextWidthInTiles(item->text);
                if (textWidth < width)
                    textWidth = width;
                height += PIXELS_PER_ROW;
            }
        }
        i++;
        item = &menu->items[i];
    }
    menu->itemCount = i;
    menu->visibleItemCount = rowCount;
    DrawMenuItems(menu);
    DrawWindow(menu->x, menu->y, textWidth + 2, height / 8);
}

/* Opens a menu with the cursor on a given row, without emptying the stack of remembered menus. */
struct MenuTask *OpenSubmenuAtRow(struct MenuItem *items, u16 x, u16 y, u16 menuType, u16 row)
{
    return CreateMenu(items, x, y, menuType, row);
}

/* Empties the stack of remembered menus and opens a menu with the cursor on a given row. */
struct MenuTask *OpenMenuAtRow(struct MenuItem *items, u16 x, u16 y, u16 menuType, u16 row)
{
    ResetMenuStack();
    return CreateMenu(items, x, y, menuType, row);
}

/*
 * Creates the menu and cursor tasks, keeps the items that are not hidden and draws the window. The
 * position is in tiles; the menu type selects what is cleaned up at the end.
 */
struct MenuTask *CreateMenu(struct MenuItem *items, u16 x, u16 y, u16 menuType, u16 row)
{
    struct MenuTask *menu;
    struct Task *cursorTask;
    struct MenuItem *item;
    s32 i;
    s16 rowCount;
    u16 textWidth;
    u16 height;
    u8 rule;
    s32 state;
    u16 width;

    rowCount = 0;
    height = 16;
    textWidth = 0;
    menu = (struct MenuTask *)CreateTask(&gMenuTaskScript, 0);
    menu->menuType = menuType;
    switch (menuType)
    {
    case MENU_FULL_SCREEN:
        menu->endFunction = THUMB_FUNCTION(CleanUpFullScreenMenu);
        break;
    case MENU_ON_MAP:
        menu->endFunction = THUMB_FUNCTION(CleanUpMapMenu);
        break;
    }
    menu->items = items;
    i = 0;
    item = items;
    while (item->action != MENU_ITEMS_END)
    {
        rule = GetActionRule(item->action);
        if (rule == RULE_FORBIDDEN)
        {
            menu->itemStates[i] = rule; /* same value as MENU_ITEM_HIDDEN */
        }
        else
        {
            state = item->getState();
            menu->itemStates[i] = state;
            if (!(state & MENU_ITEM_HIDDEN))
            {
                menu->visibleItems[rowCount++] = i;
                width = GetTextWidthInTiles(item->text);
                if (textWidth < width)
                    textWidth = width;
                height += PIXELS_PER_ROW;
            }
        }
        i++;
        item = &menu->items[i];
    }
    menu->itemCount = i;
    menu->visibleItemCount = rowCount;
    menu->cursorRow = menu->initialCursorRow = row;
    menu->unk3C = 0;
    menu->x = x;
    menu->y = y;
    cursorTask = CreateTask(&gMenuCursorTaskScript, 0);
    menu->cursorTask = cursorTask;
    cursorTask->work.menuCursor.x = (x + 1) * 8;
    cursorTask->work.menuCursor.y = (y + 1) * 8;
    cursorTask->work.menuCursor.row = row;
    DrawMenuItems(menu);
    DrawWindow(menu->x, menu->y, textWidth + 2, height / 8);
    PlaySoundEffect(SOUND_CONFIRM);
    return menu;
}

/*
 * Empties the stack of remembered menus and opens a menu with the cursor on the first row. The
 * result is never set.
 */
u8 OpenMenu(struct MenuItem *items, u16 x, u16 y, u16 menuType)
{
    ResetMenuStack();
    OpenMenuAtRow(items, x, y, menuType, 0);
}

/*
 * Opens a menu with the cursor on the first row, without emptying the stack of remembered menus.
 * The result is never set.
 */
u8 OpenSubmenu(struct MenuItem *items, u16 x, u16 y, u16 menuType)
{
    OpenSubmenuAtRow(items, x, y, menuType, 0);
}

/* Closes the open menu by ending its task. The result is never set. */
u16 CloseMenu(void)
{
    EndTaskByScript((s32)&gMenuTaskScript);
}

/*
 * Moves the cursor of a scrolling list up by one and scrolls if needed. Returns 0 if it is already
 * at the top.
 */
s32 MoveListCursorUp(struct ListCursor *list)
{
    if (list->position == 0)
        return 0;

    list->position--;
    if (list->position - list->firstVisible < list->topMargin && list->firstVisible != 0)
        list->firstVisible--;
    return 1;
}

/*
 * Moves the cursor of a scrolling list down by one and scrolls if needed. Returns 0 if it is
 * already at the bottom.
 */
s32 MoveListCursorDown(struct ListCursor *list)
{
    u8 lastFirstVisible = list->lastPosition - list->visibleRows;

    if (list->lastPosition <= list->position)
        return 0;

    list->position++;
    if (list->position - list->firstVisible > list->bottomMargin && list->firstVisible <= lastFirstVisible)
        list->firstVisible++;
    return 1;
}

/* Writes the top border of a window in a tilemap. */
void DrawWindowTopRow(u16 *tilemap, s16 width)
{
    u16 edgeTiles[2];
    u16 i;

    CopyMemory_StringMemory((u8 *)edgeTiles, (u8 *)gWindowTopEdgeTiles, sizeof(edgeTiles));
    *tilemap = WINDOW_TOP_LEFT_TILE;
    tilemap++;
    for (i = 0; i < width - 2; i++)
    {
        *tilemap = edgeTiles[i & 1];
        tilemap++;
    }
    *tilemap = WINDOW_TOP_RIGHT_TILE;
}

/* Writes one inside row of a window in a tilemap; pattern (0 or 1) alternates from row to row. */
void DrawWindowMiddleRow(u16 *tilemap, s16 width, s16 pattern)
{
    u16 leftTiles[2];
    u16 interiorTiles[2];
    u16 lastColumnTiles[2];
    u16 rightTiles[2];
    u16 i;

    CopyMemory_StringMemory((u8 *)leftTiles, (u8 *)gWindowLeftEdgeTiles, sizeof(leftTiles));
    CopyMemory_StringMemory((u8 *)interiorTiles, (u8 *)gWindowInteriorTiles, sizeof(interiorTiles));
    CopyMemory_StringMemory((u8 *)lastColumnTiles, (u8 *)gWindowInteriorRightTiles, sizeof(lastColumnTiles));
    CopyMemory_StringMemory((u8 *)rightTiles, (u8 *)gWindowRightEdgeTiles, sizeof(rightTiles));
    *tilemap = leftTiles[pattern];
    tilemap++;
    for (i = 0; i < width - 3; i++)
    {
        *tilemap = interiorTiles[pattern];
        tilemap++;
    }
    tilemap[0] = lastColumnTiles[pattern];
    tilemap[1] = rightTiles[pattern];
}

/* Writes the bottom border of a window in a tilemap. */
void DrawWindowBottomRow(u16 *tilemap, s16 width)
{
    u16 edgeTiles[2];
    u16 i;

    CopyMemory_StringMemory((u8 *)edgeTiles, (u8 *)gWindowBottomEdgeTiles, sizeof(edgeTiles));
    *tilemap = WINDOW_BOTTOM_LEFT_TILE;
    tilemap++;
    for (i = 0; i < width - 2; i++)
    {
        *tilemap = edgeTiles[i & 1];
        tilemap++;
    }
    *tilemap = WINDOW_BOTTOM_RIGHT_TILE;
}

/*
 * Draws an empty framed window on background 2 and sets the window layer order. Position and size
 * are in tiles.
 */
void DrawWindow(s16 x, s16 y, s16 width, u16 height)
{
    u16 *tilemap;
    u16 i;
    u16 pattern;

    tilemap = gBg2TilemapBuffer + x + y * TILEMAP_WIDTH;
    DrawWindowTopRow(tilemap, width);
    tilemap += TILEMAP_WIDTH;
    pattern = 1;
    for (i = 0; i < (s16)height - 2; i++)
    {
        DrawWindowMiddleRow(tilemap, width, pattern);
        tilemap += TILEMAP_WIDTH;
        pattern = 1 - pattern;
    }
    DrawWindowBottomRow(tilemap, width);
    RequestBgTilemapUpdate(2);
    SetMenuWindowLayers();
}

/*
 * Draws an empty framed window in the tilemap buffer of the dialogue window, then copies the first
 * 8 rows of the buffer to video memory. Position and size are in tiles.
 */
void DrawWindowInDialogueBuffer(s16 x, s16 y, u16 width, u16 height)
{
    u16 *tilemap;
    u16 pattern;
    u16 i;

    tilemap = gDialogueWindowTilemapBuffer + x + y * TILEMAP_WIDTH;
    DrawWindowTopRow(tilemap, width);
    tilemap += TILEMAP_WIDTH;
    pattern = 1;
    for (i = 0; i < (s16)height - 2; i++)
    {
        DrawWindowMiddleRow(tilemap, width, pattern);
        tilemap += TILEMAP_WIDTH;
        pattern = 1 - pattern;
    }
    DrawWindowBottomRow(tilemap, width);
    CopyMemory((s32)gDialogueWindowTilemapBuffer, DIALOGUE_TILEMAP_VRAM, 8 * TILEMAP_WIDTH * sizeof(u16));
}

/*
 * Turns off hardware window 0 and restores the usual background order with blending off; used when
 * leaving or clearing a map menu or an information screen.
 */
void RestoreDefaultLayers(void)
{
    DisableHardwareWindow0();
    SetDefaultLayers();
}

/*
 * Loads the window colors of the army of a player and the matching sprite palette. Player 0 loads
 * only the neutral window colors.
 */
void LoadWindowPalette(u16 player)
{
    if (player == 0)
    {
        LoadPalette((s32)&gNeutralWindowPalette, BG_PALETTE_OFFSET(8), PALETTE_SIZE);
        return;
    }
    LoadPalette((s32)(&gArmyWindowPalettes + (gPlayers[player].army - 1) * PALETTE_SIZE),
                BG_PALETTE_OFFSET(8), PALETTE_SIZE);
    LoadPalette((s32)(&gArmyWindowSpritePalettes + (gPlayers[player].army - 1) * PALETTE_SIZE),
                SPRITE_PALETTE(7), PALETTE_SIZE);
}

/* Loads the colors of the army of a player, entry army + 4 of the table, into background palette 11. */
void LoadPlayerArmyPalette(u16 player)
{
    LoadPalette((s32)(&gArmyPalettes + (gPlayers[player].army + 4) * PALETTE_SIZE), BG_PALETTE_OFFSET(11),
                PALETTE_SIZE);
}

/* Loads the window tiles for background 2 and the window colors of a player (0 = neutral). */
void LoadWindowGraphics(u16 player)
{
    Decompress(&gWindowTiles, gBg2Cnt.tilesetBlock * BG_TILESET_SIZE + WINDOW_TILES_VRAM);
    LoadWindowPalette(player);
}

/*
 * Loads the window tiles for background 2 and copies the window colors of the first army straight
 * to background palette 8; no caller seen.
 */
void LoadFirstArmyWindowGraphics(void)
{
    Decompress(&gWindowTiles, gBg2Cnt.tilesetBlock * BG_TILESET_SIZE + WINDOW_TILES_VRAM);
    QueueCopy(&gArmyWindowPalettes, (void *)(0x05000000 + BG_PALETTE_OFFSET(8)), PALETTE_SIZE);
}

/* Empties the stack of remembered menus. */
void ResetMenuStack(void)
{
    gMenuStackTop = gMenuStack;
}

/* If a menu is open, remembers it on the menu stack so that it can be reopened later. */
void PushCurrentMenu(void)
{
    struct MenuTask *menu = (struct MenuTask *)FindTaskPointerByScript((s32)&gMenuTaskScript);

    if (menu != NULL)
    {
        gMenuStackTop->items = menu->items;
        gMenuStackTop->cursorRow = menu->cursorRow;
        gMenuStackTop->x = menu->x;
        gMenuStackTop->y = menu->y;
        gMenuStackTop->menuType = menu->menuType;
        gMenuStackTop++;
    }
}

/* Takes the last remembered menu off the menu stack, if there is one, and opens it again. */
void ReopenPreviousMenu(void)
{
    if (gMenuStackTop != gMenuStack)
    {
        gMenuStackTop--;
        CreateMenu(gMenuStackTop->items, gMenuStackTop->x, gMenuStackTop->y, (s8)gMenuStackTop->menuType,
                   (s8)gMenuStackTop->cursorRow);
    }
}

/* Loops endlessly, stopping the program; no caller seen. */
void HangForever(void)
{
    while (1)
        ;
}
