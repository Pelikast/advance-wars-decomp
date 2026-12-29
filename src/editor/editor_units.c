/*
 * Map editor: placing and removing units on the map, and keeping the editor's counts of the
 * units of each army up to date.
 */

#include "map.h"
#include "unit.h"
#include "editor.h"
#include "ai.h"

#define EDITOR_ITEM_ERASER        0x19
#define EDITOR_ARMY_MASK          0xC0
#define EDITOR_UNIT_TYPE_MASK     0x3F
#define MAX_EDITOR_UNITS_PER_ARMY 50
#define TERRAIN_TYPE_COUNT        20
#define MOVEMENT_COST_IMPASSABLE  0xFF

#define EDITOR_ARMY_SHIFT 6

/* Recounts the units of each of the four armies and stores the totals in the editor state. */
void UpdateEditorUnitCounts(void)
{
    gMapEditor->placedCounts[1] = CountPlayerUnits(1);
    gMapEditor->placedCounts[2] = CountPlayerUnits(2);
    gMapEditor->placedCounts[3] = CountPlayerUnits(3);
    gMapEditor->placedCounts[4] = CountPlayerUnits(4);
}

/*
 * Places the selected unit on the cell under the cursor, or removes the unit there when the
 * eraser is selected. Returns 1 if a unit was placed, 2 if one was erased, -1 if the placement
 * was refused, and 0 if nothing changed.
 */
s32 PlaceSelectedUnit(void)
{
    s32 placementStatus;
    s32 cellItem;
    s32 x;
    s32 y;
    s32 armyNumber;

    placementStatus = 0;
    gActivePlayer = armyNumber = gMapEditor->unitArmy;
    gActiveArmyUnitBase = (armyNumber - 1) << 6;
    x = gMapEditor->cursorX;
    y = gMapEditor->cursorY;
    if (gMapEditor->selectedUnit == EDITOR_ITEM_ERASER)
    {
        if (RemoveUnitAt(1, x, y) != 0)
        {
            /* RedrawMap takes no arguments here, unlike its shared prototype. */
            RedrawMap();
            placementStatus = 2;
        }
    }
    else
    {
        cellItem = GetEditorUnitItemAt(x, y);
        if (cellItem != gMapEditor->selectedUnit)
        {
            if (cellItem == EDITOR_ITEM_ERASER)
            {
                cellItem = -1;
            }
            else if (CountPlayerUnits(gMapEditor->unitArmy) >= MAX_EDITOR_UNITS_PER_ARMY
                     && (cellItem >> EDITOR_ARMY_SHIFT) + 1 != gMapEditor->unitArmy)
            {
                return -1;
            }
            if (gMovementCosts[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])
                               + gUnitStats[gMapEditor->selectedUnit & EDITOR_UNIT_TYPE_MASK].movementType
                                     * TERRAIN_TYPE_COUNT]
                != MOVEMENT_COST_IMPASSABLE)
            {
                if (cellItem > 0)
                    RemoveUnitAt(0, x, y);
                if (CountPlayerUnits(gMapEditor->unitArmy) < MAX_EDITOR_UNITS_PER_ARMY
                    && CreateReadyUnit(x, y, gMapEditor->selectedUnit & EDITOR_UNIT_TYPE_MASK) == 1)
                    placementStatus = 1;
            }
            else
            {
                placementStatus = -1;
            }
        }
    }
    if (placementStatus > 0)
        UpdateEditorUnitCounts();
    return placementStatus;
}

/*
 * Removes the unit on cell x, y, with an explosion when withExplosion is not 0, and refreshes
 * the editor's unit counts. Returns 1 if there was a unit, otherwise 0.
 */
s32 RemoveUnitAt(s32 withExplosion, s32 x, s32 y)
{
    s32 removed;
    struct Unit *unit;

    removed = 0;
    if (gMap->units[gMap->rowOffsets[y] + x] != 0)
    {
        unit = &gUnits[gMap->units[gMap->rowOffsets[y] + x]];
        if (withExplosion != 0)
        {
            StartUnitDestruction(unit);
        }
        else
        {
            unit->type = 0;
        }
        UpdateEditorUnitCounts();
        removed = 1;
    }
    return removed;
}

/*
 * Returns the editor item number for the unit on cell x, y (unit type plus the army bits), or
 * the eraser item if the cell is empty.
 */
s32 GetEditorUnitItemAt(s32 x, s32 y)
{
    s32 editorItem;
    s32 unitNumber;
    s32 armyBits;
    struct Unit *unit;

    editorItem = EDITOR_ITEM_ERASER;
    unitNumber = gMap->units[gMap->rowOffsets[y] + x];
    armyBits = unitNumber & EDITOR_ARMY_MASK;
    if (unitNumber > 0)
    {
        unit = &gUnits[unitNumber];
        editorItem = unit->type | armyBits;
    }
    return editorItem;
}

/*
 * Removes the unit on cell x, y without an explosion if its movement class cannot enter the
 * terrain there.
 */
void RemoveUnitIfTerrainImpassable(s32 x, s32 y)
{
    s32 cellItem;

    cellItem = GetEditorUnitItemAt(x, y);
    if (cellItem > 0)
    {
        if (gMovementCosts[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])
                           + gUnitStats[cellItem & EDITOR_UNIT_TYPE_MASK].movementType * TERRAIN_TYPE_COUNT]
            == MOVEMENT_COST_IMPASSABLE)
        {
            RemoveUnitAt(0, x, y);
        }
    }
}
