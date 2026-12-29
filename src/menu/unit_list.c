/*
 * Unit list screen: sorting the units of the current army, showing cargo branches,
 * drawing the rows and refreshing the screen.
 */

#include "text.h"
#include "map.h"
#include "unit.h"
#include "turn.h"
#include "menu.h"
#include "ai.h"
#include "lib.h"

#define UNIT_FLAG_HAS_CARGO 0x10
#define UNIT_LIST_END       0xFF

enum
{
    UNIT_LIST_SORT_TYPE = 0,
    UNIT_LIST_SORT_HP = 1,
    UNIT_LIST_SORT_FUEL = 2,
    UNIT_LIST_SORT_AMMO = 3
};

extern u16 gUnitListTextStyles[];
extern u16 gTextCargoBranchLast[];
extern u16 gTextCargoBranchMiddle[];
extern u16 gTextCargoBranchNested[];
extern u16 gTextFree[];
extern u16 gTextNone[];
extern u16 gTextAmmoSeparator[];

/* Number of unit types in the tables (gUnitStats, gUnitTypeListOrder). */
#define UNIT_TYPE_COUNT 25

/* Places per army in gUnits. */
#define UNIT_SLOTS 0x40

/* Highest displayed HP or fuel, also the last value used when sorting by ammo. */
#define SORT_VALUE_MAX 100

/* Ammo values standing for the special cases while sorting: free ammo, and no ammo at all. */
#define SORT_AMMO_FREE 0
#define SORT_AMMO_NONE 100

/* Number of unit types in the tables (gUnitStats, gUnitTypeListOrder). */
#define UNIT_TYPE_COUNT 25

/* Places per army in gUnits, and length of the unit list. */
#define UNIT_SLOTS 0x40

/* Highest HP or fuel, also the value that marks no ammo while sorting. */
#define SORT_VALUE_MAX 100

/* Rows of the unit list visible at once. */
#define UNIT_LIST_ROWS 6

/* Columns (in tiles) of the fields of a row in the unit list. */
#define LIST_COLUMN_NAME           8
#define LIST_COLUMN_HP             16
#define LIST_COLUMN_FUEL           19
#define LIST_COLUMN_FUEL_SEPARATOR 20
#define LIST_COLUMN_FUEL_MAX       22
#define LIST_COLUMN_AMMO           24
#define LIST_COLUMN_AMMO_TEXT      25
#define LIST_COLUMN_AMMO_MAX       27

/* Blank tile written over the area of the list before drawing it. */
#define TILE_BLANK 0x174

/* Width and height in tiles of the area of the unit list. */
#define LIST_AREA_WIDTH  28
#define LIST_AREA_HEIGHT 12

/* Armies in gPlayers[].army, in the order of the emblems. */
enum
{
    ARMY_ORANGE_STAR = 1,
    ARMY_BLUE_MOON = 2,
    ARMY_GREEN_EARTH = 3,
    ARMY_YELLOW_COMET = 4,
    ARMY_BLACK_HOLE = 5
};

/*
 * Builds the unit list of the current army, sorted by type (sortColumn = 0), HP (1), fuel (2) or
 * ammo (3) in the chosen direction, with carried units placed just after their transport.
 */
void BuildSortedUnitList(struct UnitListTask *task, s32 sortColumn)
{
    u8 buffer[UNIT_SLOTS];
    u8 count;
    u8 writeIndex;
    s8 maxOrder;
    s8 sortKey;
    s8 order;
    u8 unitId;
    u8 listIndex;
    u8 cargoIndex;
    u8 nestedIndex;
    struct Unit *unit;
    s16 firstCargo, secondCargo, nestedFirstCargo, nestedSecondCargo;

    count = 0;
    writeIndex = 0;
    maxOrder = 0;
    for (sortKey = 0; sortKey < UNIT_TYPE_COUNT; sortKey++)
    {
        if (gUnitTypeListOrder[sortKey] > 0)
        {
            for (unitId = 1; unitId < UNIT_SLOTS; unitId++)
            {
                if (gUnitTypeListOrder[sortKey] > maxOrder)
                    maxOrder = gUnitTypeListOrder[sortKey];
            }
        }
    }
    if (gUnitListSortDescending == 0)
    {
        for (order = 1; order < maxOrder + 1; order++)
        {
            for (sortKey = 0; sortKey < UNIT_TYPE_COUNT; sortKey++)
            {
                if (gUnitTypeListOrder[sortKey] == order)
                {
                    for (unitId = 1; unitId < UNIT_SLOTS; unitId++)
                    {
                        unit = &gUnits[gActiveArmyUnitBase + unitId];
                        if (unit->type == sortKey)
                        {
                            gUnitList[count] = unitId;
                            count++;
                        }
                    }
                }
            }
        }
        gUnitList[count] = UNIT_LIST_END;
        task->unitCount = count;
        if (sortColumn == UNIT_LIST_SORT_TYPE)
        {
            for (listIndex = 0; listIndex < count; listIndex++)
                buffer[listIndex] = gUnitList[listIndex];
        }
        else
        {
            for (sortKey = 0; sortKey <= SORT_VALUE_MAX; sortKey++)
            {
                for (listIndex = 0; listIndex < count; listIndex++)
                {
                    unitId = gUnitList[listIndex];
                    unit = &gUnits[gActiveArmyUnitBase + unitId];
                    if (sortColumn == UNIT_LIST_SORT_HP && unit->hp != sortKey)
                        continue;
                    if (sortColumn == UNIT_LIST_SORT_FUEL && unit->fuel != sortKey)
                        continue;
                    if (sortColumn == UNIT_LIST_SORT_AMMO)
                    {
                        if (sortKey == 0)
                        {
                            if (unit->ammo != 0)
                                continue;
                            if (gUnitStats[unit->type].unlimitedAmmoWeapon == 0)
                                continue;
                        }
                        else if (sortKey == SORT_VALUE_MAX)
                        {
                            if (unit->ammo != 0 || gUnitStats[unit->type].unlimitedAmmoWeapon != 0)
                                continue;
                        }
                        else if (unit->ammo != sortKey)
                            continue;
                    }
                    buffer[writeIndex] = unitId;
                    writeIndex++;
                }
            }
        }
    }
    else
    {
        for (order = maxOrder; order > 0; order--)
        {
            for (sortKey = 0; sortKey < UNIT_TYPE_COUNT; sortKey++)
            {
                if (gUnitTypeListOrder[sortKey] == order)
                {
                    for (unitId = 1; unitId < UNIT_SLOTS; unitId++)
                    {
                        unit = &gUnits[gActiveArmyUnitBase + unitId];
                        if (unit->type == sortKey)
                        {
                            gUnitList[count] = unitId;
                            count++;
                        }
                    }
                }
            }
        }
        gUnitList[count] = UNIT_LIST_END;
        task->unitCount = count;
        if (sortColumn == UNIT_LIST_SORT_TYPE)
        {
            for (listIndex = 0; listIndex < count; listIndex++)
                buffer[listIndex] = gUnitList[listIndex];
        }
        else
        {
            for (sortKey = SORT_VALUE_MAX; sortKey >= 0; sortKey--)
            {
                for (listIndex = 0; listIndex < count; listIndex++)
                {
                    unitId = gUnitList[listIndex];
                    unit = &gUnits[gActiveArmyUnitBase + unitId];
                    if (sortColumn == UNIT_LIST_SORT_HP && unit->hp != sortKey)
                        continue;
                    if (sortColumn == UNIT_LIST_SORT_FUEL && unit->fuel != sortKey)
                        continue;
                    if (sortColumn == UNIT_LIST_SORT_AMMO)
                    {
                        if (sortKey == 0)
                        {
                            if (unit->ammo != 0)
                                continue;
                            if (gUnitStats[unit->type].unlimitedAmmoWeapon == 0)
                                continue;
                        }
                        else if (sortKey == SORT_VALUE_MAX)
                        {
                            if (unit->ammo != 0 || gUnitStats[unit->type].unlimitedAmmoWeapon != 0)
                                continue;
                        }
                        else if (unit->ammo != sortKey)
                            continue;
                    }
                    buffer[writeIndex] = unitId;
                    writeIndex++;
                }
            }
        }
    }
    writeIndex = 0;
    for (listIndex = 0; listIndex < count; listIndex++)
    {
        unitId = buffer[listIndex];
        if (unitId != UNIT_LIST_END)
        {
            unit = &gUnits[gActiveArmyUnitBase + unitId];
            if (!(unit->flags & UNIT_FLAG_CARRIED))
            {
                gUnitList[writeIndex] = unitId;
                buffer[listIndex] |= 0xFF;
                writeIndex++;
                if (unit->flags & UNIT_FLAG_HAS_CARGO)
                {
                    firstCargo = unit->cargo[0] - gActiveArmyUnitBase;
                    secondCargo = unit->cargo[1] - gActiveArmyUnitBase;
                    for (cargoIndex = 0; cargoIndex < count; cargoIndex++)
                    {
                        if (buffer[cargoIndex] == firstCargo || buffer[cargoIndex] == secondCargo)
                        {
                            gUnitList[writeIndex] = buffer[cargoIndex];
                            unit = &gUnits[gActiveArmyUnitBase + gUnitList[writeIndex]];
                            buffer[cargoIndex] |= 0xFF;
                            writeIndex++;
                            if (unit->flags & UNIT_FLAG_HAS_CARGO)
                            {
                                nestedFirstCargo = unit->cargo[0] - gActiveArmyUnitBase;
                                nestedSecondCargo = unit->cargo[1] - gActiveArmyUnitBase;
                                for (nestedIndex = 0; nestedIndex < count; nestedIndex++)
                                {
                                    if (buffer[nestedIndex] == nestedFirstCargo
                                        || buffer[nestedIndex] == nestedSecondCargo)
                                    {
                                        gUnitList[writeIndex] = buffer[nestedIndex];
                                        buffer[nestedIndex] |= 0xFF;
                                        writeIndex++;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    gUnitList[writeIndex] = UNIT_LIST_END;
}

/*
 * Returns how deeply a listed unit is nested in transports: 0 if it is on the map, 1 if it is
 * carried, 2 if the transport carrying it is carried itself.
 */
u16 GetUnitCargoDepth(struct UnitListTask *list, u16 unitId)
{
    u16 depth = 0;
    u16 i;
    struct Unit *unit = &gUnits[gActiveArmyUnitBase + unitId];

    if (unit->flags & UNIT_FLAG_CARRIED)
    {
        depth = 1;
        if (!(unit->flags & UNIT_FLAG_HAS_CARGO))
        {
            for (i = 0; i < list->unitCount; i++)
            {
                unit = &gUnits[gUnitList[i] + gActiveArmyUnitBase];
                if ((unit->flags & UNIT_FLAG_CARRIED)
                    && (unitId == unit->cargo[0] - gActiveArmyUnitBase
                        || unitId == unit->cargo[1] - gActiveArmyUnitBase))
                    depth++;
            }
        }
    }
    return depth;
}

/*
 * Chooses the branch symbol drawn before a carried unit in the unit list: 1 if the same transport
 * still has cargo after it in the list, 2 if the transport carrying it does, 0 if neither. depth is
 * the nesting depth of the unit and start is its place in the list.
 */
u16 GetCargoBranchType(struct UnitListTask *list, u16 unitId, u16 depth, u16 start)
{
    u16 i;
    u16 firstCargo, secondCargo;
    struct Unit *unit;
    u16 branchType = 0;

    if (depth == 1)
    {
        for (i = 0; i < list->unitCount; i++)
        {
            unit = &gUnits[gUnitList[i] + gActiveArmyUnitBase];
            if (unit->flags & UNIT_FLAG_HAS_CARGO)
            {
                firstCargo = unit->cargo[0] - gActiveArmyUnitBase;
                secondCargo = unit->cargo[1] - gActiveArmyUnitBase;
                if (unitId == firstCargo || unitId == secondCargo)
                {
                    for (i = start + 1; i < list->unitCount; i++)
                    {
                        if (gUnitList[i] == firstCargo || gUnitList[i] == secondCargo)
                        {
                            branchType++;
                            break;
                        }
                    }
                    break;
                }
            }
        }
    }
    else
    {
        for (i = 0; i < list->unitCount; i++)
        {
            unit = &gUnits[gActiveArmyUnitBase + gUnitList[i]];
            if ((unit->flags & UNIT_FLAG_HAS_CARGO)
                && (unitId == unit->cargo[0] - gActiveArmyUnitBase
                    || unitId == unit->cargo[1] - gActiveArmyUnitBase))
            {
                unitId = gUnitList[i];
                for (i = 0; i < list->unitCount; i++)
                {
                    unit = &gUnits[gUnitList[i] + gActiveArmyUnitBase];
                    if (unit->flags & UNIT_FLAG_HAS_CARGO)
                    {
                        firstCargo = unit->cargo[0] - gActiveArmyUnitBase;
                        secondCargo = unit->cargo[1] - gActiveArmyUnitBase;
                        if (unitId == firstCargo || unitId == secondCargo)
                        {
                            for (i = start + 1; i < list->unitCount; i++)
                            {
                                if (gUnitList[i] == firstCargo || gUnitList[i] == secondCargo)
                                {
                                    branchType += 2;
                                    break;
                                }
                            }
                            break;
                        }
                    }
                }
            }
        }
    }
    return branchType;
}

/*
 * Draws the visible rows of the unit list from the first visible entry: branch symbol, unit icon,
 * name, HP, and fuel and ammo with their maximums.
 */
void DrawUnitListRows(struct UnitListTask *task)
{
    u16 pal[2];
    u16 i;
    u8 id;
    u16 x;
    struct Unit *unit;
    u8 paletteIndex;
    s32 hp;
    u16 attr;
    s32 flag;

    CopyMemory_StringMemory(pal, gUnitListTextStyles, 4);
    for (i = 0; i < UNIT_LIST_ROWS && gUnitList[task->scrollIndex + i] != UNIT_LIST_END; i++)
    {
        id = gUnitList[task->scrollIndex + i];
        unit = &gUnits[gActiveArmyUnitBase + id];
        if (unit->type == 0)
            break;
        x = GetUnitCargoDepth(task, id) + 1;
        if (unit->flags & UNIT_FLAG_CARRIED)
        {
            switch (GetCargoBranchType(task, id, x - 1, task->scrollIndex + i))
            {
            default:
                DrawTextImmediately(x, i * 2 + 7, gBg0TilemapBuffer, gTextCargoBranchLast, 0x8000, 0);
                break;
            case 1:
                DrawTextImmediately(x, i * 2 + 7, gBg0TilemapBuffer, gTextCargoBranchMiddle, 0x8000, 0);
                break;
            case 2:
                DrawTextImmediately(x - 1, i * 2 + 7, gBg0TilemapBuffer, gTextCargoBranchNested, 0x8000, 0);
                break;
            }
        }
        /* flag keeps the acted bit for the palette choice a few lines below. */
        if (gUnits[id + gActiveArmyUnitBase].flags & (flag = UNIT_FLAG_ACTED))
            attr = 0x100;
        else
            attr = gActiveArmyUnitBase;
        DrawUnitIcon(gBg0TilemapBuffer, x + 1, i * 2 + 7, unit->type, attr, unit->cargo[0],
                     unit->capturePoints);
        paletteIndex = (unit->flags >> 3) & flag;
        DrawTextImmediately(LIST_COLUMN_NAME, i * 2 + 7, gBg0TilemapBuffer,
                            (u16 *)gUnitStats[unit->type].name, 0x8000, pal[paletteIndex]);
        hp = DISPLAYED_HP(unit->hp);
        DrawNumber(LIST_COLUMN_HP, i * 2 + 7, gBg0TilemapBuffer, hp, 0x8000, pal[paletteIndex]);
        DrawNumber(LIST_COLUMN_FUEL, i * 2 + 7, gBg0TilemapBuffer, unit->fuel, 0x8000, pal[paletteIndex]);
        DrawTextImmediately(LIST_COLUMN_FUEL_SEPARATOR, i * 2 + 7, gBg0TilemapBuffer, gTextFuelSeparator,
                            0x8000, pal[paletteIndex]);
        DrawNumber(LIST_COLUMN_FUEL_MAX, i * 2 + 7, gBg0TilemapBuffer, gUnitStats[unit->type].maxFuel, 0x8000,
                   pal[paletteIndex]);
        if (gUnitStats[unit->type].maxAmmo == 0)
        {
            if (gUnitStats[unit->type].unlimitedAmmoWeapon != 0)
                DrawTextImmediately(LIST_COLUMN_AMMO_TEXT, i * 2 + 7, gBg0TilemapBuffer, gTextFree, 0x8000,
                                    pal[paletteIndex]);
            else
                DrawTextImmediately(LIST_COLUMN_AMMO_TEXT, i * 2 + 7, gBg0TilemapBuffer, gTextNone, 0x8000,
                                    pal[paletteIndex]);
        }
        else
        {
            DrawNumber(LIST_COLUMN_AMMO, i * 2 + 7, gBg0TilemapBuffer, unit->ammo, 0x8000, pal[paletteIndex]);
            DrawTextImmediately(LIST_COLUMN_AMMO_TEXT, i * 2 + 7, gBg0TilemapBuffer, gTextAmmoSeparator,
                                0x8000, pal[paletteIndex]);
            DrawNumber(LIST_COLUMN_AMMO_MAX, i * 2 + 7, gBg0TilemapBuffer, gUnitStats[unit->type].maxAmmo,
                       0x8000, pal[paletteIndex]);
        }
    }
}

/*
 * Sorts the unit list again, clears its area, then prints the number of the selected entry above
 * the rows and draws the visible rows.
 */
void RefreshUnitList(struct UnitListTask *task)
{
    BuildSortedUnitList(task, task->sortColumn);
    FillTilemapRect(&gBg0TilemapBuffer, 0xF, 1, 1, 2, TILE_BLANK);
    FillTilemapRect(&gBg0TilemapBuffer, 1, 7, LIST_AREA_WIDTH, LIST_AREA_HEIGHT, TILE_BLANK);
    DrawNumber(LIST_COLUMN_HP, 1, &gBg0TilemapBuffer, task->cursorIndex + 1, 0x8000, 0);
    DrawUnitListRows(task);
    RequestBg0TilemapUpdate();
}

/*
 * Loads the emblem picture of the army of player ang0 at a sprite tile: Orange Star (army 0 or 1)
 * is picture 0, then Blue Moon, Green Earth, Yellow Comet and Black Hole.
 */
void LoadArmyEmblemGraphics(u16 player, s16 spriteTile)
{
    u16 tile;

    tile = spriteTile;
    switch (gPlayers[player].army)
    {
    default:
        LoadSpritePicture(tile, 0);
        return;
    case ARMY_BLUE_MOON:
        LoadSpritePicture(tile, 1);
        return;
    case ARMY_GREEN_EARTH:
        LoadSpritePicture(tile, 2);
        return;
    case ARMY_YELLOW_COMET:
        LoadSpritePicture(tile, 3);
        return;
    case ARMY_BLACK_HOLE:
        LoadSpritePicture(tile, 4);
        return;
    }
}
