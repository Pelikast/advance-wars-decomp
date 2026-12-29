/*
 * AI landing plans for transports: choosing where a Lander or Transport Copter carrying troops
 * should unload, listing reachable landing sites and ordering the unloading.
 */

#include "map.h"
#include "unit.h"
#include "turn.h"
#include "battle.h"
#include "editor.h"
#include "ai.h"
#include "lib.h"

/* Landing plan for each cargo role, and unload check for a second carried unit. */
extern void (*gLandingPlanFunctions[])(void);
extern void (*gSecondUnloadCheckFunctions[])(s32, s32, struct AiTargetPosition *);

/*
 * Fills the range map with the cost for a unit type to reach each cell from (x, y), up to maxCost;
 * the cast passes full words, which is needed to match.
 */
#define CALCULATE_RANGE_FROM(x, y, unitType, maxCost) \
    ((s32 (*)(s32, s32, s32, s32, s32))gMovementRangeFunction)(x, y, unitType, maxCost, 0)

/* View of byte 0x09 of a unit as three bit fields; the middle one holds a transport request. */
struct UnitRoleBits
{
    u8 filler[9];
    u8 unk09Bit0_2 : 3;
    u8 role : 3;
    u8 unk09Bit6_7 : 2;
};

/* Markers in PropertyGroupEntry.x: end of one group, end of the whole set. */
#define PROPERTY_GROUP_END 0xFE
#define PROPERTY_SET_END   0xFF

/* Highest index of a property group in PropertyGroupSets.groupStarts. */
#define PROPERTY_GROUP_LAST_INDEX 31

/* Number of property entries scanned by FindEnemyHqInPropertySet. */
#define HQ_SEARCH_ENTRY_LIMIT 32

/* Position x stored in AiTargetPosition when no cell was found. */
#define TARGET_NONE 0x270F

/* Number of entries in the default cargo role table, indexed by unit type. */
#define CARGO_ROLE_TABLE_SIZE 0x19

/* Highest role a transport may have; a higher one is replaced by role 1. */
#define LAST_TRANSPORT_ROLE 7

/* Action code given to OrderAiUnitAction. */
#define ACTION_UNLOAD 7

/* Orders the transport to move to pos and unload; the signed coordinates are needed to match. */
#define ORDER_UNLOAD_AT(pos, firstDirection, secondDirection) \
    ((void (*)(s16, s16, u8, u8, u8))OrderAiUnitAction)((pos)->x, (pos)->y, ACTION_UNLOAD, firstDirection, \
                                                        secondDirection)

/* Cell next to a transport where a carried unit is unloaded. */
enum
{
    UNLOAD_NONE,
    UNLOAD_UP,
    UNLOAD_RIGHT,
    UNLOAD_DOWN,
    UNLOAD_LEFT
};

/* Large movement allowance used to list every marked landing site. */
#define LANDING_SEARCH_RANGE 0x78

/* Number of places of an army in the unit table. */
#define UNITS_PER_ARMY 0x40

/*
 * Empty function, first entry of the table of landing plans for computer transports: no landing is
 * planned.
 */
void PlanNoLanding(void)
{
}

/*
 * Marks the shoals and ports from which the cargo could reach an enemy HQ, then sends the selected
 * transport to one of them; ends the decision if no HQ is found.
 */
void PlanLandingNearEnemyHq(void)
{
    s32 targetX;
    s32 targetY;
    s32 x;
    s32 y;
    s32 cell;
    s32 terrain;

    if (FindEnemyHqInPropertySet(GetCargoPropertyGroupSet(), &targetX, &targetY) == 0)
        EndAiUnitDecision();
    SetRangeMapBuffer((s32)gMap->rangeMap);
    CALCULATE_RANGE_FROM(targetX, targetY, gAiWorkValue, gAiParameters->maxRangeCost);
    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] < 0)
                continue;
            cell = gMap->rowOffsets[y] + x;
            terrain = TERRAIN_TYPE(gMap->terrain[cell]);
            if (terrain == TERRAIN_SHOAL || terrain == TERRAIN_PORT)
                gMap->markedCells[cell]++;
        }
    }
    MoveToMarkedLandingSite();
}

/*
 * Looks for a property group to capture where allied armed ground units are fewer than allied foot
 * soldiers, marks the shoals and ports nearby and sends the transport there; if there is no such
 * group, falls back to landing near properties to capture.
 */
void PlanLandingToSupportFootSoldiers(void)
{
    s32 groupSet;
    s32 groupIndex;
    s32 targetX;
    s32 targetY;
    s32 x;
    s32 y;
    s32 cell;
    s32 terrain;

    groupIndex = -1;
    groupSet = GetCargoPropertyGroupSet();
    while (1)
    {
        groupIndex++;
        if (FindNextGroupWithPropertyToCapture(&groupSet, &groupIndex, &targetX, &targetY) == 0)
            PlanLandingNearPropertiesToCapture();
        CALCULATE_RANGE_FROM(targetX, targetY, UNIT_INFANTRY, gAiParameters->maxRangeCost);
        if (CountAlliedGroundUnitsWithAmmoInRange() >= CountAlliedFootSoldiersInRange())
            continue;
        for (y = 0; y < gMap->height; y++)
        {
            for (x = 0; x < gMap->width; x++)
            {
                if (gRangeMap[y][x] < 0)
                    continue;
                cell = gMap->rowOffsets[y] + x;
                terrain = TERRAIN_TYPE(gMap->terrain[cell]);
                if (terrain == TERRAIN_SHOAL || terrain == TERRAIN_PORT)
                    gMap->markedCells[cell]++;
            }
        }
        MoveToMarkedLandingSite();
    }
}

/*
 * Looks for a property group to capture where allied armed ground units are fewer than the
 * property score plus 5, marks the shoals and ports from which the cargo can reach it and sends
 * the transport there; returns if no group fits.
 */
void PlanLandingNearPropertiesToCapture(void)
{
    s32 groupSet;
    s32 groupIndex;
    s32 targetX;
    s32 targetY;
    s32 x;
    s32 y;
    s32 cell;
    s32 terrain;

    groupIndex = -1;
    groupSet = GetCargoPropertyGroupSet();
    while (TRUE)
    {
        groupIndex++;
        if (!FindNextGroupWithPropertyToCapture(&groupSet, &groupIndex, &targetX, &targetY))
            return;
        CALCULATE_RANGE_FROM(targetX, targetY, gAiWorkValue, gAiParameters->maxRangeCost);
        if (CountAlliedGroundUnitsWithAmmoInRange() >= ScoreCapturablePropertiesInRange() + 5)
            continue;
        for (y = 0; y < gMap->height; y++)
        {
            for (x = 0; x < gMap->width; x++)
            {
                if (gRangeMap[y][x] < 0)
                    continue;
                cell = gMap->rowOffsets[y] + x;
                terrain = TERRAIN_TYPE(gMap->terrain[cell]);
                if (terrain == TERRAIN_SHOAL || terrain == TERRAIN_PORT)
                    gMap->markedCells[cell]++;
            }
        }
        MoveToMarkedLandingSite();
    }
}

/*
 * Looks for a property group with enemy ground units near it and too few allied foot soldiers with
 * ammo (fewer than enemies + 5), marks the shoals and ports in reach as landing sites and sends
 * the transport there.
 */
void PlanLandingAgainstEnemyGroundUnits(void)
{
    s32 groupSet;
    s32 groupIndex;
    s32 targetX;
    s32 targetY;
    s32 x;
    s32 y;
    s32 cell;
    s32 terrain;
    s32 enemies;

    groupIndex = -1;
    groupSet = GetCargoPropertyGroupSet();
    while (1)
    {
        groupIndex++;
        if (!FindNextPropertyGroup(&groupSet, &groupIndex, &targetX, &targetY))
            return;
        CALCULATE_RANGE_FROM(targetX, targetY, gAiWorkValue, gAiParameters->maxRangeCost);
        enemies = CountEnemyGroundUnitsInRange();
        if (enemies == 0)
            continue;
        if (CountAlliedFootSoldiersWithAmmoInRange() >= enemies + 5)
            continue;
        for (y = 0; y < gMap->height; y++)
        {
            for (x = 0; x < gMap->width; x++)
            {
                if (gRangeMap[y][x] < 0)
                    continue;
                cell = gMap->rowOffsets[y] + x;
                terrain = TERRAIN_TYPE(gMap->terrain[cell]);
                if (terrain == TERRAIN_SHOAL || terrain == TERRAIN_PORT)
                    gMap->markedCells[cell]++;
            }
        }
        MoveToMarkedLandingSite();
    }
}

/*
 * Looks for a property group with properties to capture and too few allied foot soldiers around
 * (fewer than the property score + 2), marks the shoals and ports in reach as landing sites and
 * sends the transport there.
 */
void PlanLandingForCapture(void)
{
    s32 groupSet;
    s32 groupIndex;
    s32 targetX;
    s32 targetY;
    s32 x;
    s32 y;
    s32 cell;
    s32 terrain;
    s32 propertyScore;

    groupIndex = -1;
    groupSet = GetCargoPropertyGroupSet();
    while (TRUE)
    {
        groupIndex++;
        if (!FindNextGroupWithPropertyToCapture(&groupSet, &groupIndex, &targetX, &targetY))
            return;
        CALCULATE_RANGE_FROM(targetX, targetY, gAiWorkValue, gAiParameters->maxRangeCost);
        propertyScore = ScoreCapturablePropertiesInRange();
        if (propertyScore != 0 && CountAlliedFootSoldiersInRange() < propertyScore + 2)
        {
            for (y = 0; y < gMap->height; y++)
            {
                for (x = 0; x < gMap->width; x++)
                {
                    if (gRangeMap[y][x] < 0)
                        continue;
                    cell = gMap->rowOffsets[y] + x;
                    terrain = TERRAIN_TYPE(gMap->terrain[cell]);
                    if (terrain == TERRAIN_SHOAL || terrain == TERRAIN_PORT)
                        gMap->markedCells[cell]++;
                }
            }
            MoveToMarkedLandingSite();
        }
    }
}

/*
 * Looks for a property group near which the army has ground units marked for this purpose, and
 * lands the cargo there; if no group is left, falls back to the plan for properties to capture.
 */
void PlanLandingNearMarkedGroundUnits(void)
{
    s32 groupSet;
    s32 groupIndex;
    s32 targetX;
    s32 targetY;
    s32 x;
    s32 y;
    s32 cell;
    s32 terrain;

    groupIndex = -1;
    groupSet = GetCargoPropertyGroupSet();
    while (TRUE)
    {
        groupIndex++;
        if (!FindNextPropertyGroup(&groupSet, &groupIndex, &targetX, &targetY))
            PlanLandingNearPropertiesToCapture();
        CALCULATE_RANGE_FROM(targetX, targetY, gAiWorkValue, gAiParameters->maxRangeCost);
        if (CountMarkedGroundUnitsInRange() == 0)
            continue;
        for (y = 0; y < gMap->height; y++)
        {
            for (x = 0; x < gMap->width; x++)
            {
                if (gRangeMap[y][x] < 0)
                    continue;
                cell = gMap->rowOffsets[y] + x;
                terrain = TERRAIN_TYPE(gMap->terrain[cell]);
                if (terrain == TERRAIN_SHOAL || terrain == TERRAIN_PORT)
                    gMap->markedCells[cell]++;
            }
        }
        MoveToMarkedLandingSite();
    }
}

/*
 * Clears the landing site layer, then calls the landing plan that matches the role of the first
 * unit carried by the selected transport, or a default plan based on its unit type.
 */
void PlanLandingForCargo(void)
{
    u8 defaultRoles[CARGO_ROLE_TABLE_SIZE];
    u8 *roles = defaultRoles; /* needed to match */
    struct Unit *unit;

    FillMemory(defaultRoles, 0, CARGO_ROLE_TABLE_SIZE);
    roles[UNIT_INFANTRY] = 8;
    roles[UNIT_MECH] = 8;
    roles[UNIT_APC] = 8;
    roles[9] = 9;

    FillMapLayer_AiUtil(gMap->markedCells, 0);
    SetRangeMapBuffer((s32)gMap->rangeMap);

    unit = &gUnits[gSelectedUnit->cargo[0]];
    gAiWorkValue = unit->type;

    if (gSelectedUnit->aiRole > LAST_TRANSPORT_ROLE)
        gSelectedUnit->aiRole = 1;

    if (unit->aiRole != 0)
        gLandingPlanFunctions[unit->aiRole]();
    else
        gLandingPlanFunctions[defaultRoles[gAiWorkValue]]();
}

/*
 * Returns which of the three property group sets fits the cargo unit being studied: each set is
 * for one of the three domain values of ground units.
 */
s32 GetCargoPropertyGroupSet(void)
{
    switch (gUnitStats[gAiWorkValue].domain)
    {
    case 4:
        return 2;
    case 2:
        return 1;
    case 1:
    default:
        return 0;
    }
}

/*
 * Searches the first entries of property group set groupSet for an HQ not allied with the selected
 * unit; stores its x in hqX and y in hqY and returns 1 if found.
 */
bool8 FindEnemyHqInPropertySet(s32 groupSet, s32 *hqX, s32 *hqY)
{
    s32 entryIndex;
    s32 x;
    s32 y;

    for (entryIndex = 0; entryIndex < HQ_SEARCH_ENTRY_LIMIT; entryIndex++)
    {
        x = gPropertyGroups[gActivePlayer].entries[groupSet][entryIndex].x;
        if (x == PROPERTY_SET_END)
            break;
        y = gPropertyGroups[gActivePlayer].entries[groupSet][entryIndex].y;
        if (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]) == TERRAIN_HQ
            && !IsPropertyAlliedWithUnit(gSelectedUnitId, gMap->terrain[gMap->rowOffsets[y] + x]))
        {
            *hqX = x;
            *hqY = y;
            return TRUE;
        }
    }
    return FALSE;
}

/*
 * From group groupIndex of property set groupSet onward, finds the first property not allied with
 * the selected unit; stores its position in targetX and targetY, updates the group index and
 * returns 1, or 0 if there is none.
 */
u8 FindNextGroupWithPropertyToCapture(s32 *groupSet, s32 *groupIndex, s32 *targetX, s32 *targetY)
{
    s32 entryIndex;
    s32 x;
    s32 y;

    entryIndex = gPropertyGroups[gActivePlayer].groupStarts[*groupSet][*groupIndex];
    while (entryIndex != PROPERTY_SET_END)
    {
        x = gPropertyGroups[gActivePlayer].entries[*groupSet][entryIndex].x;
        if (x == PROPERTY_GROUP_END)
        {
            (*groupIndex)++;
            if (*groupIndex > PROPERTY_GROUP_LAST_INDEX)
                break;
            entryIndex = gPropertyGroups[gActivePlayer].groupStarts[*groupSet][*groupIndex];
        }
        else
        {
            y = gPropertyGroups[gActivePlayer].entries[*groupSet][entryIndex].y;
            if (IsPropertyAlliedWithUnit(gSelectedUnitId, gMap->terrain[gMap->rowOffsets[y] + x]) == 0)
            {
                *targetX = x;
                *targetY = y;
                return 1;
            }
            entryIndex++;
        }
    }
    return 0;
}

/*
 * From group groupIndex of property set groupSet onward, finds the next group that is not empty
 * and stores the position of its first property in targetX and targetY; returns 0 when none is
 * left.
 */
bool8 FindNextPropertyGroup(s32 *groupSet, s32 *groupIndex, s32 *targetX, s32 *targetY)
{
    s32 setIndex;
    u8 entryIndex;

    /* setIndex set inside the index: needed to match */
    entryIndex = gPropertyGroups[gActivePlayer].groupStarts[setIndex = *groupSet][*groupIndex];
    while (entryIndex != PROPERTY_SET_END)
    {
        if (gPropertyGroups[gActivePlayer].entries[setIndex][entryIndex].x != PROPERTY_GROUP_END)
        {
            *targetX = gPropertyGroups[gActivePlayer].entries[setIndex][entryIndex].x;
            *targetY = gPropertyGroups[gActivePlayer].entries[setIndex][entryIndex].y;
            return 1;
        }
        (*groupIndex)++;
        if (*groupIndex > PROPERTY_GROUP_LAST_INDEX)
            break;
        entryIndex = gPropertyGroups[gActivePlayer].groupStarts[setIndex][*groupIndex];
    }
    return 0;
}

/*
 * Orders the selected transport to unload at a marked landing site it can reach this turn, or
 * otherwise to move toward one.
 */
void MoveToMarkedLandingSite(void)
{
    struct AiTargetPosition target;

    CalculateUnitMovementRange(gSelectedUnit);
    ListLandingSitesInRange();
    if (FindReachableLandingSite(&target) == 1)
        OrderUnloadAtLandingSite(&target);
    MoveTowardDistantLandingSite();
}

/*
 * Lists the marked landing sites within a very long range, takes the nearest one beyond this
 * turn's movement and moves the selected transport toward it; ends the decision if there is none.
 */
void MoveTowardDistantLandingSite(void)
{
    struct CellPosition target;
    s8 movementCost;
    struct AiTarget *entry;

    gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, LANDING_SEARCH_RANGE, 0);
    ListLandingSitesInRange();
nextSite: /* goto instead of a loop: needed to match */
    entry = (struct AiTarget *)gAiTargetList;
    target.value.cell.x = TARGET_NONE;
    TakeNearestListEntry(entry, (struct AiTargetPosition *)&target);
    if (target.value.cell.x == TARGET_NONE)
        EndAiUnitDecision();
    movementCost = gRangeMap[target.value.cell.y][target.value.cell.x];
    if (movementCost <= GetMovementPointsLimitedByFuel(gSelectedUnit))
        goto nextSite;
    MoveUnitTowardCell(&target);
}

/*
 * Chooses the unload directions for the one or two units carried, lowers the boarding count and
 * orders the transport to move to landing site pos and unload.
 */
void OrderUnloadAtLandingSite(struct AiTargetPosition *pos)
{
    struct AiTargetPosition first;
    struct AiTargetPosition second;
    u8 direction;
    u8 secondDirection;
    s32 firstX;
    s32 firstY;
    s32 x;
    s32 y;

    if (FindFirstCargoUnloadCell(pos->x, pos->y, &first))
    {
        /* neighbouring cells differ by 1: 3 + 1 is left, 3 - 1 right, 2 - 1 up and 2 + 1 down */
        direction = UNLOAD_NONE;
        firstX = first.x;
        x = pos->x;
        if (firstX != x)
        {
            direction = x - firstX + 3;
            y = pos->y;
        }
        else
        {
            firstY = first.y;
            y = pos->y;
            if (firstY != y)
                direction = firstY - y + 2;
        }
        gAiSharedWorkByte = direction;
        if (FindSecondCargoUnloadCell(x, y, &second) == 1)
        {
            secondDirection = UNLOAD_NONE;
            if (second.x != pos->x)
                secondDirection = pos->x - second.x + 3;
            else if (second.y != pos->y)
                secondDirection = second.y - pos->y + 2;
            gSelectedUnit->aiReservedPlaces -= 2;
            ORDER_UNLOAD_AT(pos, direction, secondDirection);
        }
        else if (direction != UNLOAD_NONE)
        {
            gSelectedUnit->aiReservedPlaces--;
            ORDER_UNLOAD_AT(pos, direction, UNLOAD_NONE);
        }
    }
}

/*
 * Stores in out the first listed landing site within this turn's movement that has room to unload
 * Infantry next to it and returns 1; otherwise stores the nearest listed site and returns 0.
 */
u8 FindReachableLandingSite(struct AiTargetPosition *out)
{
    struct AiTarget *entry;
    s32 movementPoints;

    entry = (struct AiTarget *)gAiTargetList;
    movementPoints = GetMovementPointsLimitedByFuel(gSelectedUnit);
    out->x = TARGET_NONE;

    while (entry->movementCost != -1)
    {
        if (entry->movementCost <= movementPoints && (u8)CanUnloadInfantryAroundCell(entry->x, entry->y) == 1)
        {
            out->x = entry->x;
            out->y = entry->y;
            return 1;
        }
        entry++;
    }

    entry = (struct AiTarget *)gAiTargetList;
    if (out->x == TARGET_NONE)
        TakeNearestListEntry(entry, out);
    return 0;
}

/*
 * Builds the list of marked landing sites inside the range map, each with x, y and movement cost,
 * ended by a cost of -1.
 */
void ListLandingSitesInRange(void)
{
    s32 x;
    s32 y;
    struct AiTarget *entry;

    entry = (struct AiTarget *)gAiTargetList;
    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] >= 0)
            {
                s32 cell;

                cell = gMap->rowOffsets[y] + x;
                if (gMap->markedCells[cell] != 0)
                {
                    entry->x = x;
                    entry->y = y;
                    entry->movementCost = gRangeMap[y][x];
                    entry++;
                }
            }
        }
    }
    entry->movementCost = -1;
}

/*
 * Checks that cell (x, y) is free and is terrain where a Lander can unload, then stores in out a
 * neighbouring free cell that the first unit carried can enter; returns 0 if there is none.
 */
u8 FindFirstCargoUnloadCell(s32 x, s32 y, struct AiTargetPosition *out)
{
    s32 cell;
    s32 terrain;
    struct TransportRules *rules;
    struct Unit *unit;

    cell = gMap->rowOffsets[y] + x;
    if (gMap->units[cell] != 0)
        return 0;
    rules = gUnitStats[UNIT_LANDER].transportRules;
    terrain = TERRAIN_TYPE(gMap->terrain[cell]);
    if (rules->canUnloadOnTerrain[terrain] == 0)
        return 0;
    unit = &gUnits[gSelectedUnit->cargo[0]];
    out->x = TARGET_NONE;
    SetUnloadCellIfFree(x - 1, y, unit->type, out);
    SetUnloadCellIfFree(x + 1, y, unit->type, out);
    SetUnloadCellIfFree(x, y - 1, unit->type, out);
    SetUnloadCellIfFree(x, y + 1, unit->type, out);
    if (out->x == TARGET_NONE)
        return 0;
    return 1;
}

/*
 * Stores (x, y) in out if the cell is on the map, holds no unit and can be entered by a unit of
 * the given type.
 */
void SetUnloadCellIfFree(s32 x, s32 y, s32 type, struct AiTargetPosition *out)
{
    struct MapData *map;
    s32 cell;

    if (x < 0)
        return;
    if (y < 0)
        return;
    map = gMap;
    if (x >= map->width)
        return;
    if (y >= map->height)
        return;
    cell = map->rowOffsets[y] + x;
    if (map->units[cell] != 0)
        return;
    if (gUnitStats[type].movementCosts[TERRAIN_TYPE(map->terrain[cell])] != -1)
    {
        out->x = x;
        out->y = y;
    }
}

/*
 * Returns 1 if cell (x, y) holds no unit and at least one of its four neighbours is free and can
 * be entered by Infantry.
 */
s32 CanUnloadInfantryAroundCell(s32 x, s32 y)
{
    s32 left;
    s32 up;
    s32 right;
    s32 down;
    s32 cell;

    cell = gMap->rowOffsets[y] + x;
    if (gMap->units[cell] != 0)
        return 0;
    left = IsCellFreeForInfantry(x - 1, y);
    right = IsCellFreeForInfantry(x + 1, y);
    up = IsCellFreeForInfantry(x, y - 1);
    down = IsCellFreeForInfantry(x, y + 1);
    if (left + right + up + down > 0)
        return 1;
    return 0;
}

/* Returns 1 if cell (x, y) is on the map, holds no unit and has terrain that Infantry can enter. */
s32 IsCellFreeForInfantry(s32 x, s32 y)
{
    struct MapData *map;
    s32 cell;

    if (x < 0)
        return 0;
    if (y < 0)
        return 0;
    map = gMap;
    if (x >= map->width)
        return 0;
    if (y >= map->height)
        return 0;
    cell = map->rowOffsets[y] + x;
    if (map->units[cell] != 0)
        return 0;
    if (gUnitStats[UNIT_INFANTRY].movementCosts[TERRAIN_TYPE(map->terrain[cell])] == -1)
        return 0;
    return 1;
}

/*
 * If the selected transport carries a second unit, looks for a free cell next to (x, y) other
 * than the one used by the first unit, checks that unloading there is useful, stores it in out
 * and returns 1.
 */
u8 FindSecondCargoUnloadCell(s32 x, s32 y, struct AiTargetPosition *out)
{
    struct AiTargetPosition candidate;
    struct Unit *unit;
    s32 foundLeft, foundRight, foundUp;

    if (gSelectedUnit->cargo[1] != 0)
    {
        unit = &gUnits[gSelectedUnit->cargo[1]];
        foundLeft = SetSecondUnloadCellIfFree(x - 1, y, unit->type, UNLOAD_LEFT, &candidate);
        foundRight = SetSecondUnloadCellIfFree(x + 1, y, unit->type, UNLOAD_RIGHT, &candidate);
        foundUp = SetSecondUnloadCellIfFree(x, y - 1, unit->type, UNLOAD_UP, &candidate);
        if (foundLeft + foundRight + foundUp
                + SetSecondUnloadCellIfFree(x, y + 1, unit->type, UNLOAD_DOWN, &candidate)
            != 0)
        {
            out->x = TARGET_NONE;
            CheckSecondCargoUnload(candidate.x, candidate.y, out);
            if (out->x != TARGET_NONE)
                return 1;
        }
    }
    return 0;
}

/*
 * Stores (x, y) in out and returns 1 if the cell is on the map, free, can be entered by a unit of
 * the given type, and its direction is not the one already used by the first unit.
 */
s32 SetSecondUnloadCellIfFree(s32 x, s32 y, s32 type, s32 direction, struct AiTargetPosition *out)
{
    struct MapData *map;
    s32 cell;

    if (x < 0)
        return 0;
    if (y < 0)
        return 0;
    map = gMap;
    if (x >= map->width)
        return 0;
    if (y >= map->height)
        return 0;
    if (direction == gAiSharedWorkByte)
        return 0;
    cell = map->rowOffsets[y] + x;
    if (map->units[cell] != 0)
        return 0;
    if (gUnitStats[type].movementCosts[TERRAIN_TYPE(map->terrain[cell])] != -1)
    {
        out->x = x;
        out->y = y;
        return 1;
    }
    return 0;
}

/*
 * Does nothing, so no cell is accepted and the second unit carried is not unloaded; used for cargo
 * roles 0 and 9.
 */
void RejectSecondUnload(void)
{
}

/*
 * Accepts unload cell (x, y) by storing it in out if the property set for the cargo's movement
 * type contains an enemy HQ.
 */
void AcceptUnloadIfEnemyHqListed(s32 x, s32 y, struct AiTargetPosition *out)
{
    s32 hqX;
    s32 hqY;

    if (FindEnemyHqInPropertySet(GetCargoPropertyGroupSet(), &hqX, &hqY) == 1)
    {
        out->x = x;
        out->y = y;
    }
}

/*
 * Accepts unload cell (x, y) if fewer allied ground units with ammo than allied foot soldiers
 * stand within Infantry reach of it.
 */
void AcceptUnloadToSupportFootSoldiers(s32 x, s32 y, struct AiTargetPosition *best)
{
    s32 score;

    CALCULATE_RANGE_FROM(x, y, UNIT_INFANTRY, gAiParameters->maxRangeCost);
    score = CountAlliedGroundUnitsWithAmmoInRange();
    if (score < CountAlliedFootSoldiersInRange())
    {
        best->x = x;
        best->y = y;
    }
}

/*
 * Accepts unload cell (x, y) if the number of allied ground units with ammo around it is lower
 * than the score of the properties to capture there plus 5.
 */
void AcceptUnloadNearPropertiesToCapture(s32 x, s32 y, struct AiTargetPosition *pos)
{
    s32 score;

    CALCULATE_RANGE_FROM(x, y, gAiWorkValue, gAiParameters->maxRangeCost);
    score = CountAlliedGroundUnitsWithAmmoInRange();
    if (score < ScoreCapturablePropertiesInRange() + 5)
    {
        pos->x = x;
        pos->y = y;
    }
}

/*
 * Accepts unload cell (x, y) if enemy ground units are in reach and allied foot soldiers with ammo
 * there number fewer than the enemies plus 5.
 */
void AcceptUnloadAgainstEnemyGroundUnits(s32 x, s32 y, struct AiTargetPosition *out)
{
    s32 enemies;

    CALCULATE_RANGE_FROM(x, y, gAiWorkValue, gAiParameters->maxRangeCost);
    enemies = CountEnemyGroundUnitsInRange();
    if (enemies != 0 && CountAlliedFootSoldiersWithAmmoInRange() < enemies + 5)
    {
        out->x = x;
        out->y = y;
    }
}

/*
 * Accepts unload cell (x, y) if the number of allied foot soldiers around it is lower than the
 * score of the properties to capture there plus 2.
 */
void AcceptUnloadForCapture(s32 x, s32 y, struct AiTargetPosition *pos)
{
    s32 score;

    CALCULATE_RANGE_FROM(x, y, gAiWorkValue, gAiParameters->maxRangeCost);
    score = CountAlliedFootSoldiersInRange();
    if (score < ScoreCapturablePropertiesInRange() + 2)
    {
        pos->x = x;
        pos->y = y;
    }
}

/*
 * Calls the unload check that matches the role or type of the second unit carried; the check stores cell (x, y) in out if unloading there is useful.
 */
void CheckSecondCargoUnload(s32 x, s32 y, struct AiTargetPosition *out)
{
    u8 defaultRoles[CARGO_ROLE_TABLE_SIZE];
    u8 *roles = defaultRoles; /* needed to match */
    struct Unit *unit;

    FillMemory(defaultRoles, 0, CARGO_ROLE_TABLE_SIZE);
    roles[UNIT_INFANTRY] = 8;
    roles[UNIT_MECH] = 8;
    roles[UNIT_APC] = 8;
    roles[9] = 9;

    unit = &gUnits[gSelectedUnit->cargo[1]];
    gAiWorkValue = unit->type;

    if (gSelectedUnit->aiRole > LAST_TRANSPORT_ROLE)
        gSelectedUnit->aiRole = 1;

    if (unit->aiRole != 0)
        gSecondUnloadCheckFunctions[unit->aiRole](x, y, out);
    else
        gSecondUnloadCheckFunctions[defaultRoles[gAiWorkValue]](x, y, out);
}

/*
 * If cell (targetX, targetY) is more than two turns away and transport type transportType would
 * get there sooner than the selected unit, records transport request requestRole and tries to
 * board a transport in reach.
 */
void RequestTransportIfFaster(s32 targetX, s32 targetY, s32 transportType, s32 requestRole)
{
    s8 rangeDistance;
    u16 transportScore;
    s32 unitScore;

    rangeDistance = gRangeMap[targetY][targetX];
    if (rangeDistance > gUnitStats[gSelectedUnit->type].movementPoints * 2)
    {
        CALCULATE_RANGE_FROM(gSelectedUnit->x, gSelectedUnit->y, transportType, LANDING_SEARCH_RANGE);
        ExtendRangeByOneCell(LANDING_SEARCH_RANGE + 1);
        transportScore = (gRangeMap[targetY][targetX] * 3) / gUnitStats[transportType].movementPoints;
        unitScore = (rangeDistance * 4) / gUnitStats[gSelectedUnit->type].movementPoints;
        if ((s16)unitScore > (s16)transportScore)
        {
            ((struct UnitRoleBits *)gSelectedUnit)->role = requestRole;
            TryBoardReachableTransport();
        }
    }
}

/*
 * Stores in out the position of an empty Transport Copter of the army in turn that stands inside
 * the range map; the last one found is kept.
 */
void FindEmptyTransportCopterInRange(struct AiTargetPosition *out)
{
    struct Unit *unit;
    int i;

    for (i = gActiveArmyUnitBase; i < gActiveArmyUnitBase + UNITS_PER_ARMY; i++)
    {
        unit = &gUnits[i];
        if (unit->type == UNIT_TRANSPORT_COPTER && unit->cargo[0] == 0 && gRangeMap[unit->y][unit->x] != -1)
        {
            out->x = unit->x;
            out->y = unit->y;
        }
    }
}

/*
 * Reads the combat screen keys again and again until one of the keys in mask keyMask is pressed;
 * no caller is known.
 */
void WaitForBattleKeys(u16 keyMask)
{
    do
    {
        ReadBattleKeys();
    } while (!(keyMask & gBattleKeysPressed));
}

/*
 * Stores (x, y) in out if the cell is on the map, inside the range map, holds no unit, and is
 * neither a shoal nor a property.
 */
void SetCellIfFreeOfUnitAndProperty(s32 x, s32 y, struct AiTargetPosition *out)
{
    struct MapData *map;
    s32 cell;
    s32 terrain;

    if (x < 0)
        return;
    if (y < 0)
        return;
    map = gMap;
    if (x >= map->width)
        return;
    if (y >= map->height)
        return;
    cell = map->rowOffsets[y] + x;
    if (map->units[cell] != 0)
        return;
    if (gRangeMap[y][x] < 0)
        return;
    terrain = TERRAIN_TYPE(map->terrain[cell]);
    if (terrain == TERRAIN_SHOAL || terrain == TERRAIN_PORT)
        return;
    if (gIsPropertyTerrain[terrain] != 0)
        return;
    out->x = x;
    out->y = y;
}
