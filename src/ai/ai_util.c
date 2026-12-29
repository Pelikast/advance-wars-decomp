/*
 * Computer player helpers: reachable cell search, AI target and property lists, unit counts
 * by type, role or domain, and map layer filling.
 */

#include "unit.h"
#include "turn.h"
#include "editor.h"
#include "ai.h"

#define UNITS_PER_PLAYER 64

/* Movement cost of an AI target entry that has already been used. */
#define AI_TARGET_USED 0x7FFF

/* Lower part of the flags byte at offset 9, laid out as three bit-fields. */
struct UnitAiFlags
{
    u8 filler[9];
    u8 unk09_0 : 3;
    u8 unk09_3 : 3;
    u8 unk09_6 : 2;
};

#define MAX_MAP_HEIGHT 40

/* Movement cost saying that a cell or an AI target is out of reach or already used. */
#define MOVEMENT_COST_NONE 0x7FFF

#define CAPTURE_SCORE_HQ       30
#define CAPTURE_SCORE_PROPERTY 1

/*
 * Moves *px and *py to the empty cell the selected unit can reach this turn that is cheapest to
 * reach from that position; no direct caller is known.
 */
void FindReachableCellNearestTo(s16 *px, s16 *py)
{
    s16 x, y;
    s32 lowestCost;
    u16 nearestX, nearestY;

    SetRangeMapBuffer((s32)gMap->distanceMap);
    /* The shared prototype of gMovementRangeFunction does not fit the call. */
    ((s32 (*)(s32, s32, u8, s32, s32))gMovementRangeFunction)(*px, *py, gSelectedUnit->type, 0x78, 0);
    SetRangeMapBuffer((s32)gMap->rangeMap);
    CalculateUnitMovementRange(gSelectedUnit);

    lowestCost = MOVEMENT_COST_NONE;
    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] >= 0)
            {
                s32 cell = gMap->rowOffsets[y] + x;
                if (gMap->units[cell] == 0)
                {
                    u8 cost = (u8)gMap->distanceMap[cell];
                    if (cost <= lowestCost)
                    {
                        lowestCost = cost;
                        nearestX = x;
                        nearestY = y;
                    }
                }
            }
        }
    }
    *px = nearestX;
    *py = nearestY;
}

/*
 * Same as above, comparing the costs on their 16-bit value: needed to match.
 * Returns the AI target entry with the lowest movement cost and marks it as used, or NULL
 * if none is left.
 */
struct AiTarget *TakeNearestListedProperty(void)
{
    struct AiTarget *entry;
    struct AiTarget *best;
    s16 bestCost;
    s16 cost;

    entry = (struct AiTarget *)gAiTargetList;
    best = NULL;
    bestCost = MOVEMENT_COST_NONE;
    while (1)
    {
        cost = entry->movementCost;
        if (cost < 0)
        {
            break;
        }
        if ((s32)cost << 16 < ((s32)((u16)bestCost)) << 16)
        {
            best = entry;
            bestCost = entry->movementCost;
        }
        entry++;
    }
    if (best != NULL)
        best->movementCost = MOVEMENT_COST_NONE;
    return best;
}

/*
 * Counts the units of the army in turn whose unit type has the given value as aiRole
 * (2 = transport, 1 seems to be foot soldiers). The table is loaded inside the loop: needed to
 * match.
 */
s32 CountOwnUnitsByRole(s32 role)
{
    s32 count;
    struct UnitStats *unitTypeTable;
    s32 i;
    struct Unit *unit;

    count = 0;
    for (i = gActiveArmyUnitBase; i < gActiveArmyUnitBase + UNITS_PER_PLAYER; i++)
    {
        unitTypeTable = gUnitStats;
        unit = &gUnits[i];
        if (unitTypeTable[unit->type].aiRole == role)
        {
            count++;
        }
    }
    return count;
}

/*
 * Counts the units of the army in turn whose domain has a bit in common with the given mask. The
 * table is loaded inside the loop: needed to match.
 */
s32 CountOwnUnitsByDomain(s32 mask)
{
    s32 count;
    struct UnitStats *unitTypeTable;
    s32 i;
    struct Unit *unit;

    count = 0;
    for (i = gActiveArmyUnitBase; i < gActiveArmyUnitBase + UNITS_PER_PLAYER; i++)
    {
        unitTypeTable = gUnitStats;
        unit = &gUnits[i];
        if (mask & unitTypeTable[unit->type].domain)
            count++;
    }
    return count;
}

/* Counts the units of the given type in the army in turn. */
s32 CountOwnUnitsOfType(s32 unitType)
{
    struct Unit *unit;
    s32 count;
    s32 i;

    count = 0;
    for (i = gActiveArmyUnitBase; i < gActiveArmyUnitBase + UNITS_PER_PLAYER; i++)
    {
        unit = &gUnits[i];
        if (unit->type == unitType)
            count++;
    }
    return count;
}

/* Counts the units of the given type in all armies that are enemies of the player in turn. */
s32 CountEnemyUnitsOfType(s32 unitType)
{
    s32 count;
    s32 i;
    s32 unitNumber;

    count = 0;
    for (i = 0; i < 4; i++)
    {
        if (((gPlayers[gActivePlayer].enemyMask >> i) & 1) == 0)
            continue;
        for (unitNumber = i * UNITS_PER_PLAYER; unitNumber < i * UNITS_PER_PLAYER + UNITS_PER_PLAYER;
             unitNumber++)
        {
            if (gUnits[unitNumber].type == unitType)
                count++;
        }
    }
    return count;
}

/*
 * Takes properties from the AI target list, nearest first, until one has the claimCount at the
 * given offset not above limit. Increments that claimCount and returns the property, or NULL if
 * none is left.
 */
struct Property *ClaimNearestPropertyBelowLimit(s32 limit, s32 offset)
{
    struct AiTarget *entry;
    struct Property *property;
    u8 *claimCount;
    u8 *counterBase;

    while (1)
    {
        entry = TakeNearestListedProperty();
        if (entry == NULL)
            return NULL;
        property = &gProperties[gMap->propertyNumbers[gMap->rowOffsets[entry->y] + entry->x]];
        counterBase = (u8 *)property + 3;
        claimCount = counterBase + offset;
        if (*claimCount > limit)
            continue;
        (*claimCount)++;
        return property;
    }
}

/* Fills a whole map layer with a byte value, for every row and column of the map. */
void FillMapLayer_AiUtil(s32 layer, u8 fillValue)
{
    s32 y;
    s32 x;
    u32 rowAddresses[MAX_MAP_HEIGHT];

    for (y = 0; y < gMap->height; y++)
        rowAddresses[y] = gMap->rowOffsets[y] + layer;

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
            *(u8 *)(rowAddresses[y] + x) = fillValue;
    }
}

/* Returns the movement points of the unit's type, or its remaining fuel if that is lower. */
s32 GetMovementPointsLimitedByFuel(struct Unit *unit)
{
    struct UnitStats *unitTypeTable = gUnitStats;
    struct UnitStats *typeStats = &unitTypeTable[unit->type];

    if (typeStats->movementPoints > unit->fuel)
        return unit->fuel;
    return typeStats->movementPoints;
}

/*
 * Counts the foot soldiers of the player in turn and allies that stand inside the range map and
 * whose type carries ammo (maximum ammo not zero).
 */
s32 CountAlliedFootSoldiersWithAmmoInRange(void)
{
    s32 count;
    s32 i;
    s32 unitNumber;

    count = 0;
    for (i = 0; i < 4; i++)
    {
        if ((gPlayers[gActivePlayer].enemyMask >> i) & 1)
            continue;
        for (unitNumber = i * UNITS_PER_PLAYER; unitNumber < i * UNITS_PER_PLAYER + UNITS_PER_PLAYER;
             unitNumber++)
        {
            struct Unit *unit = &gUnits[unitNumber];

            if (unit->type <= 2 && gUnitProductionSiteKinds[unit->type] == 2
                && gUnitStats[unit->type].maxAmmo != 0 && gRangeMap[unit->y][unit->x] != -1)
                count++;
        }
    }
    return count;
}

/*
 * Counts the ground units (built at bases) of the player in turn and allies that stand inside the
 * range map and whose type carries ammo.
 */
s32 CountAlliedGroundUnitsWithAmmoInRange(void)
{
    s32 count;
    s32 i;
    s32 unitNumber;

    count = 0;
    for (i = 0; i < 4; i++)
    {
        if ((gPlayers[gActivePlayer].enemyMask >> i) & 1)
            continue;
        for (unitNumber = i * UNITS_PER_PLAYER; unitNumber < i * UNITS_PER_PLAYER + UNITS_PER_PLAYER;
             unitNumber++)
        {
            struct Unit *unit = &gUnits[unitNumber];

            if (unit->type != 0 && gUnitProductionSiteKinds[unit->type] == 2
                && gUnitStats[unit->type].maxAmmo != 0 && gRangeMap[unit->y][unit->x] != -1)
                count++;
        }
    }
    return count;
}

/* Counts the enemy ground units (built at bases) that stand inside the range map. */
s32 CountEnemyGroundUnitsInRange(void)
{
    s32 count;
    s32 player;
    s32 unitNumber;
    struct Unit *unit;

    count = 0;
    for (player = 0; player < 4; player++)
    {
        if (((gPlayers[gActivePlayer].enemyMask >> player) & 1) == 0)
            continue;
        for (unitNumber = player * UNITS_PER_PLAYER;
             unitNumber < player * UNITS_PER_PLAYER + UNITS_PER_PLAYER; unitNumber++)
        {
            unit = &gUnits[unitNumber];
            if (unit->type != 0 && gUnitProductionSiteKinds[unit->type] == 2
                && gRangeMap[unit->y][unit->x] != -1)
                count++;
        }
    }
    return count;
}

/*
 * Counts the Infantry and Mech units of the player in turn and allies that stand inside the range
 * map.
 */
s32 CountAlliedFootSoldiersInRange(void)
{
    s32 count;
    s32 i;
    s32 unitNumber;

    count = 0;
    for (i = 0; i < 4; i++)
    {
        if ((gPlayers[gActivePlayer].enemyMask >> i) & 1)
            continue;
        for (unitNumber = i * UNITS_PER_PLAYER; unitNumber < i * UNITS_PER_PLAYER + UNITS_PER_PLAYER;
             unitNumber++)
        {
            struct Unit *unit = &gUnits[unitNumber];

            if ((unit->type == UNIT_INFANTRY || unit->type == UNIT_MECH) && gRangeMap[unit->y][unit->x] != -1)
                count++;
        }
    }
    return count;
}

/*
 * Counts the enemy Infantry and Mech units that stand inside the range map; no direct caller is
 * known.
 */
s32 CountEnemyFootSoldiersInRange(void)
{
    s32 count;
    s32 player;
    s32 unitNumber;

    count = 0;
    for (player = 0; player < 4; player++)
    {
        if (((gPlayers[gActivePlayer].enemyMask >> player) & 1) == 0)
            continue;
        for (unitNumber = player * UNITS_PER_PLAYER;
             unitNumber < player * UNITS_PER_PLAYER + UNITS_PER_PLAYER; unitNumber++)
        {
            if ((gUnits[unitNumber].type == UNIT_INFANTRY || gUnits[unitNumber].type == UNIT_MECH)
                && gRangeMap[gUnits[unitNumber].y][gUnits[unitNumber].x] != -1)
                count++;
        }
    }
    return count;
}

/*
 * Adds up the properties inside the range map that do not belong to the selected unit's team: 30
 * points for an HQ, 1 for any other.
 */
s32 ScoreCapturablePropertiesInRange(void)
{
    s32 y;
    s32 x;
    s32 total = 0;

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] < 0)
                continue;
            if (gIsPropertyTerrain[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])] == 0)
                continue;
            if (IsPropertyAlliedWithUnit(gSelectedUnitId, gMap->terrain[gMap->rowOffsets[y] + x]) != 0)
                continue;
            if (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]) == TERRAIN_HQ)
                total += CAPTURE_SCORE_HQ;
            else
                total += CAPTURE_SCORE_PROPERTY;
        }
    }
    return total;
}

/*
 * Counts the ground units of the army in turn that stand inside the range map and whose low 3
 * bits of the byte at +9 equal 1; the meaning of that field is not known.
 */
s32 CountMarkedGroundUnitsInRange(void)
{
    struct Unit *unit;
    s32 count;
    s32 unitNumber;

    count = 0;
    for (unitNumber = gActiveArmyUnitBase; unitNumber < gActiveArmyUnitBase + UNITS_PER_PLAYER; unitNumber++)
    {
        unit = &gUnits[unitNumber];
        if (unit->type != 0 && gUnitProductionSiteKinds[unit->type] == 2
            && ((struct UnitAiFlags *)unit)->unk09_0 == 1 && gRangeMap[unit->y][unit->x] != -1)
        {
            count++;
        }
    }
    return count;
}
