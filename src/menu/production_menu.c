/*
 * Production menu: lists the units a property can build, draws their names and prices, and lets
 * the player choose one to deploy.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "link.h"
#include "ai.h"
#include "sound.h"

#define PRODUCTION_MENU_VISIBLE_ROWS 7
#define PRODUCTION_MENU_TEXT_LEFT    1
#define PRODUCTION_MENU_TEXT_RIGHT   15
#define PRODUCTION_MENU_TEXT_TOP     5
#define PRODUCTION_MENU_TEXT_BOTTOM  18

#define PRODUCTION_MENU_WINDOW_X      1
#define PRODUCTION_MENU_WINDOW_Y      4
#define PRODUCTION_MENU_WINDOW_WIDTH  15
#define PRODUCTION_MENU_WINDOW_HEIGHT 16

#define PRODUCTION_MENU_ICON_COLUMN  2
#define PRODUCTION_MENU_NAME_COLUMN  4
#define PRODUCTION_MENU_PRICE_COLUMN 14
#define PRODUCTION_MENU_CURSOR_X     8
#define PRODUCTION_MENU_CURSOR_Y     40

#define BG0_TILEMAP_WIDTH 32
#define BG0_BLANK_TILE    0x174

#define PERCENT_FULL     100
#define PRICE_UNIT_FUNDS 10

#define GREYED_UNIT_TILE 0x100

#define TERRAIN_LAB 18

/* One row of the production list: unit type and whether the player can afford it. */
struct ProductionMenuEntry
{
    u8 id;    /* unit type, 0 = end of the list */
    u8 state; /* MENU_ITEM_ENABLED or MENU_ITEM_GREYED_OUT */
    u8 filler[2];
};

extern u8 gDigitCharacters;
extern struct ProductionMenuEntry gProductionList[];
extern u16 gProductionListCount;
extern u8 gProductionMenuCharacters;
extern u8 gProductionMenuTaskScript;
extern u8 gUnitLimitText;

#define PRODUCTION_MENU_ARROW_X        0x44
#define PRODUCTION_MENU_TOP_ARROW_Y    0x2A
#define PRODUCTION_MENU_BOTTOM_ARROW_Y 0x96

#define PRODUCTION_MENU_CURSOR_GRAPHIC_X        0x10
#define PRODUCTION_MENU_CURSOR_GRAPHIC_Y_OFFSET 8
#define PRODUCTION_MENU_TILE_SIZE               16

/*
 * Finds which kinds of units the property at x, y can build, lists them, starts the production
 * menu and locks map input.
 */
void OpenProductionMenu(s16 x, s16 y)
{
    s32 domain = 0;

    switch (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]))
    {
    case TERRAIN_HQ:
    case TERRAIN_BASE:
        domain = DOMAIN_GROUND;
        break;
    case TERRAIN_AIRPORT:
        domain = DOMAIN_AIR;
        break;
    case TERRAIN_PORT:
        domain = DOMAIN_SEA;
        break;
    case TERRAIN_LAB:
        domain = 8;
        break;
    }

    BuildProductionList(domain);
    CreateTaskGetIndex(&gProductionMenuTaskScript, 0);
    LockMapInput();
}

/*
 * Fills the production list with the unit types whose domain matches the given domain, marking
 * with 2 those the active player cannot afford at the CO's price.
 */
void BuildProductionList(u8 domain)
{
    u8 i;
    u8 count;
    u8 id;

    count = 0;
    for (i = 0; gProductionUnitOrder[i] != -1; i++)
    {
        id = gProductionUnitOrder[i];
        if (domain & gUnitStats[id].domain)
        {
            if (gPlayers[gActivePlayer].funds
                < (gUnitStats[id].cost + CO_EFFECTS(gActivePlayer).unitModifiers[id]->price)
                      * CO_EFFECTS(gActivePlayer).pricePercent / PERCENT_FULL * PRICE_UNIT_FUNDS)
            {
                gProductionList[count].state = MENU_ITEM_GREYED_OUT;
            }
            else
            {
                gProductionList[count].state = MENU_ITEM_ENABLED;
            }
            gProductionList[count++].id = id;
        }
    }
    gProductionListCount = count;
    gProductionList[count].id = 0;
}

/* Erases the text area of the production menu on background 0 (columns 1 to 15, rows 5 to 18). */
void ClearProductionMenuRows(void)
{
    s16 row;
    s16 column;

    for (row = PRODUCTION_MENU_TEXT_TOP; row <= PRODUCTION_MENU_TEXT_BOTTOM; row++)
    {
        for (column = PRODUCTION_MENU_TEXT_LEFT; column <= PRODUCTION_MENU_TEXT_RIGHT; column++)
            gBg0TilemapBuffer[row * BG0_TILEMAP_WIDTH + column] = BG0_BLANK_TILE;
    }
    RequestBg0TilemapUpdate();
}

/*
 * Requests the characters for the production menu's digits and unit names, in one set for units
 * too expensive and another for affordable ones; the loader itself is empty in this version.
 */
void LoadProductionMenuCharacters(void)
{
    u16 charset;
    u16 i;
    u16 j;
    struct ProductionMenuEntry *entry;

    charset = ((u16 (*)(s32))LoadYesNoCharacters)(0);
    charset = LoadCharacterSet(&gDigitCharacters, charset, 1, 1);
    i = 0;
    if (gProductionList[0].id != 0)
    {
        do
        {
            entry = &gProductionList[i];
            if (entry->state == MENU_ITEM_GREYED_OUT)
            {
                charset = AppendCharactersToSlot((s32)gUnitStats[entry->id].name, 1, 1);
            }
            i++;
        } while (gProductionList[i].id != 0);
    }
    LoadCharacterSet(&gProductionMenuCharacters, charset, 0, 0);
    j = 0;
    if (gProductionList[0].id != 0)
    {
        do
        {
            if (gProductionList[j].state == MENU_ITEM_ENABLED)
            {
                AppendCharactersToSlot((s32)gUnitStats[gProductionList[j].id].name, 0, 0);
            }
            j++;
        } while (gProductionList[j].id != 0);
    }
}

/*
 * Draws up to seven rows of the production menu from list entry firstRow: unit icon, name and
 * price, in another palette if too expensive.
 */
void DrawProductionMenuRows(s16 firstRow)
{
    u16 i;
    u16 pal;
    u16 tile;
    u32 cost;

    for (i = 0; i < PRODUCTION_MENU_VISIBLE_ROWS && gProductionList[firstRow + i].id != 0; i++)
    {
        if (gProductionList[firstRow + i].state == MENU_ITEM_ENABLED)
        {
            pal = 0;
            tile = gActiveArmyUnitBase;
        }
        else
        {
            pal = 1;
            tile = GREYED_UNIT_TILE;
        }
        DrawTextImmediately(PRODUCTION_MENU_NAME_COLUMN, i * 2 + PRODUCTION_MENU_TEXT_TOP, gBg0TilemapBuffer,
                            gUnitStats[gProductionList[firstRow + i].id].name, 0x8000, pal);
        cost = (gUnitStats[gProductionList[firstRow + i].id].cost
                + CO_EFFECTS(gActivePlayer).unitModifiers[gProductionList[firstRow + i].id]->price)
               * CO_EFFECTS(gActivePlayer).pricePercent / PERCENT_FULL * PRICE_UNIT_FUNDS;
        DrawNumber(PRODUCTION_MENU_PRICE_COLUMN, i * 2 + PRODUCTION_MENU_TEXT_TOP, gBg0TilemapBuffer, cost,
                   0x8000, pal);
        DrawUnitIcon(gBg0TilemapBuffer, PRODUCTION_MENU_ICON_COLUMN, i * 2 + PRODUCTION_MENU_TEXT_TOP,
                     gProductionList[firstRow + i].id, tile, 0, 0);
    }
    RequestBg0TilemapUpdate();
}

/*
 * First step of the production menu task: resets the cursor row and scroll position, draws the
 * window and first rows, plays a sound and opens the preview of the first unit.
 */
void InitProductionMenu(void)
{
    struct Task *task;

    RedrawMap();
    SaveCursorPosition();
    /* needed to match: the stored value is read back into gBg0ScrollY */
    gBg0ScrollY = (gBg0ScrollX = 0, *(vu16 *)&gBg0ScrollX);
    task = &gTasks[gCurrentTask];
    task->work.productionMenu.top = 0;
    task->work.productionMenu.cursor = 0;
    task->work.productionMenu.lastIndex = gProductionListCount - 1;
    LoadProductionMenuCharacters();
    DrawWindow(PRODUCTION_MENU_WINDOW_X, PRODUCTION_MENU_WINDOW_Y, PRODUCTION_MENU_WINDOW_WIDTH,
               PRODUCTION_MENU_WINDOW_HEIGHT);
    DrawProductionMenuRows(0);
    SetCursorPixelPosition(PRODUCTION_MENU_CURSOR_X, PRODUCTION_MENU_CURSOR_Y);
    PlaySoundEffect(SOUND_CONFIRM);
    OpenUnitTypePreview(gProductionList[0].id);
    QueueCoPanel(1);
}

/* Erases the text area of the production menu and draws its rows again from list entry firstRow. */
void RedrawProductionMenuRows(u16 firstRow)
{
    ClearProductionMenuRows();
    DrawProductionMenuRows((s16)firstRow);
}

/*
 * After the menu cursor has moved, scrolls the production list by one row if the cursor is at the
 * top or bottom of the seven visible rows, redraws the rows and previews the chosen unit type.
 */
void ScrollProductionMenu(struct Task *task)
{
    if (task->work.productionMenu.cursor == task->work.productionMenu.top
        && task->work.productionMenu.cursor > 0)
    {
        task->work.productionMenu.top--;
    }
    if (task->work.productionMenu.cursor == task->work.productionMenu.top + PRODUCTION_MENU_VISIBLE_ROWS - 1
        && task->work.productionMenu.top
               <= task->work.productionMenu.lastIndex - PRODUCTION_MENU_VISIBLE_ROWS)
    {
        task->work.productionMenu.top++;
    }
    ClearProductionMenuRows();
    DrawProductionMenuRows(task->work.productionMenu.top);
    ChangeUnitTypePreview(gProductionList[task->work.productionMenu.cursor].id);
}

/*
 * Runs the production menu each frame: A builds the chosen unit at the remembered cell (refused if
 * too expensive or if the unit limit is reached), B cancels, up and down move the cursor.
 */
void UpdateProductionMenu(void)
{
    s32 cursorRow;
    struct Task *task;

    QueueCoPanel(1);
    if ((u8)IsCoDialogueActive() != 0)
        return;

    task = &gTasks[gCurrentTask];

    if (gKeyState->pressed & KEY_A)
    {
        if (gProductionList[task->work.productionMenu.cursor].state == MENU_ITEM_GREYED_OUT)
        {
            PlaySoundEffect(SOUND_ERROR);
            return;
        }

        PlaySoundEffect(SOUND_CONFIRM);

        if (gProductionList[task->work.productionMenu.cursor].id == 0x2B)
        {
            if (((s32 (*)(s32))ApplyActionRule)(gProductionList[task->work.productionMenu.cursor].id + 0x2A)
                == 2)
                return;
        }

        if (FindFreeUnitSlot() == 0)
        {
            ShowUnitLimitMessage();
            return;
        }

        BuyUnit(gSavedCursorPosition.value.cell.x, gSavedCursorPosition.value.cell.y,
                gProductionList[task->work.productionMenu.cursor].id);

        gMoveDestination.value.cell.x = gSavedCursorPosition.value.cell.x;
        gMoveDestination.value.cell.y = gSavedCursorPosition.value.cell.y;

        if (gGameState.linkPlay != 0)
        {
            SendLinkUnitAction(1, gProductionList[task->work.productionMenu.cursor].id, 0, 0);
        }
    }

    if (gKeyState->pressed & KEY_B)
        PlaySoundEffect(SOUND_CANCEL);

    if (gKeyState->pressed & (KEY_A | KEY_B))
    {
        ClearTaskUpdateFunction((u8)gCurrentTask);
        ClearProductionMenuRows();
        EndUnitInfoPanel();
        return;
    }

    if ((gKeyState->repeated & KEY_DOWN)
        && (s32)task->work.productionMenu.cursor < (s32)task->work.productionMenu.lastIndex)
    {
        task->work.productionMenu.cursor = (s16)((u16)task->work.productionMenu.cursor + 1);
        ScrollProductionMenu(task);
        PlaySoundEffect(SOUND_CURSOR);
    }

    if ((gKeyState->repeated & KEY_UP) && (s32)task->work.productionMenu.cursor > 0)
    {
        task->work.productionMenu.cursor = (s16)((u16)task->work.productionMenu.cursor - 1);
        ScrollProductionMenu(task);
        PlaySoundEffect(SOUND_CURSOR);
    }

    gCursorPosition.value.cell.x = 1;

    cursorRow = ((u16)task->work.productionMenu.cursor - (u16)task->work.productionMenu.top) + 2;

    gCursorPosition.value.cell.y = cursorRow;

    DrawMenuCursor(PRODUCTION_MENU_CURSOR_GRAPHIC_X,
                   (s16)(cursorRow * PRODUCTION_MENU_TILE_SIZE + PRODUCTION_MENU_CURSOR_GRAPHIC_Y_OFFSET), 3);

    if (task->work.productionMenu.top != 0)
        DrawBobbingArrow(PRODUCTION_MENU_ARROW_X, PRODUCTION_MENU_TOP_ARROW_Y, 4);

    if ((s32)(task->work.productionMenu.top + PRODUCTION_MENU_VISIBLE_ROWS) < (s32)(s16)gProductionListCount)
        DrawBobbingArrow(PRODUCTION_MENU_ARROW_X, PRODUCTION_MENU_BOTTOM_ARROW_Y, 5);
}

/*
 * Last step of the production menu: queues the CO panel, puts the cursor back on its map cell and
 * unlocks map input.
 */
void FinishProductionMenu(void)
{
    QueueCoPanel(1);
    RestoreCursorPosition();
    ((s32 (*)(s32))LoadMapCharactersStub)(0);
    UnlockMapInput();
}

/* Shows the message saying that the player already has 50 units deployed. */
void ShowUnitLimitMessage(void)
{
    StartCoDialogue(&gUnitLimitText, 0, 0);
}
