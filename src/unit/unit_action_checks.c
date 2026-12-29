/*
 * Checks and target lists for unit actions: cells a carried unit can be dropped on, direct and
 * indirect attacks, supply, loading and unloading, and the range lists of targets.
 */

#include "map.h"
#include "unit.h"
#include "turn.h"
#include "battle.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"

extern u8 gUnitTypeCanSupply[];

/* Sides of a cell where a carried unit can be dropped, as returned by GetUnloadDirections. */
enum
{
    UNLOAD_DIRECTION_UP = 0x01,
    UNLOAD_DIRECTION_DOWN = 0x02,
    UNLOAD_DIRECTION_LEFT = 0x04,
    UNLOAD_DIRECTION_RIGHT = 0x08
};

/* The top two bits of a unit number in the map layers select its army, 64 units each. */
#define UNIT_NUMBER_ARMY_MASK 0xC0

/* Byte offset of effects[0].unitModifiers inside struct CoData. */
#define CO_DATA_UNIT_MODIFIERS_OFFSET 0x40

/*
 * Tells whether cell x, y is inside the map, has no unit on it and has terrain that the given
 * unit type can enter.
 */
u8 IsCellFreeForUnitType(s16 x, s16 y, s32 unitType)
{
    s32 cell;

    if (x < 0)
        return 0;
    if (y < 0)
        return 0;
    if (x >= gMap->width)
        return 0;
    if (y >= gMap->height)
        return 0;
    cell = gMap->rowOffsets[y] + x;
    if (gMap->units[cell] != 0)
        return 0;
    if (gUnitStats[unitType].movementCosts[TERRAIN_TYPE(gMap->terrain[cell])] < 0)
        return 0;
    return 1;
}

/*
 * Returns the sides of cell x, y where the carried unit unitNumber can be dropped, as a mask of
 * UNLOAD_DIRECTION_* bits; 0 if there is no carried unit.
 */
u8 GetUnloadDirections(s32 x, s32 y, u32 unitNumber)
{
    s32 column;
    s32 row;
    struct Unit *unit;
    u8 directions;
    u8 isFreeAbove;

    directions = 0;
    if (unitNumber == 0)
        return 0;
    unit = gUnits + unitNumber;
    row = y;
    if (IsCellFreeForUnitType((s16)(x - 1), row, unit->type) == 1)
    {
        directions = UNLOAD_DIRECTION_LEFT;
    }
    if (IsCellFreeForUnitType((s16)(x + 1), row, unit->type) == 1)
    {
        directions |= UNLOAD_DIRECTION_RIGHT;
    }
    column = x;
    isFreeAbove = IsCellFreeForUnitType(column, (s16)(y - 1), unit->type);
    if (isFreeAbove == 1)
    {
        directions |= UNLOAD_DIRECTION_UP;
    }
    if (IsCellFreeForUnitType(column, (s16)(y + 1), unit->type) == 1)
    {
        directions |= UNLOAD_DIRECTION_DOWN;
    }
    return directions;
}

/*
 * Tells whether a unit can attack adjacent targets: either its type has a weapon that uses no
 * ammo, or its maximum range, CO bonus included, is at most 1, and it has ammo.
 */
s32 CanUnitAttackDirectly(struct Unit *unit)
{
    struct UnitStats *statsTable;
    struct UnitStats *stats;
    struct Player *player;
    s32 idx;
    s32 owner;
    s32 playersBase;
    u8 maxRange;
    u8 *table;
    u8 *modifierTable;
    struct CoUnitModifiers *modifier;
    s32 range;

    statsTable = gUnitStats;
    idx = unit->type;
    stats = &statsTable[idx];
    if (stats->unlimitedAmmoWeapon == 1)
        return 1;

    if (stats->maxRange > 1)
    {
        maxRange = stats->maxRange;
        table = (u8 *)gCoData;
        /* The type first, then the power state and the CO of the unit's owner. */
        idx <<= 2;
        owner = (s32)(unit - gUnits) >> 6;
        playersBase = (s32)gPlayers;
        /* gPlayers[0] is neutral, the armies start at 1. */
        player = (struct Player *)(owner * sizeof(struct Player) + playersBase + sizeof(struct Player));
        idx += player->coPowerState * sizeof(struct CoEffects);
        /* Without CO Powers, the effects of the default CO are used. */
        if (gGameState.coPowerRule != 0)
            idx += player->co * sizeof(struct CoData);
        else
            idx += sizeof(struct CoData);
        modifierTable = table + CO_DATA_UNIT_MODIFIERS_OFFSET;
        modifier = *(struct CoUnitModifiers **)(modifierTable + idx);
        range = maxRange + modifier->range;
    }
    else
    {
        range = stats->maxRange;
    }

    if (range > 1 || unit->ammo == 0)
        return 0;
    return 1;
}

/*
 * Tells whether a unit can attack from a distance: it has ammo and its maximum range, CO bonus
 * included, is not 1.
 */
s32 CanUnitAttackIndirectly(struct Unit *unit)
{
    struct UnitStats *statsTable;
    struct UnitStats *stats;
    struct Player *player;
    s32 idx;
    s32 owner;
    s32 playersBase;
    u8 maxRange;
    u8 *table;
    u8 *modifierTable;
    struct CoUnitModifiers *modifier;
    s32 range;

    statsTable = gUnitStats;
    idx = unit->type;
    stats = &statsTable[idx];
    if (stats->maxRange > 1)
    {
        maxRange = stats->maxRange;
        table = (u8 *)gCoData;
        /* The type first, then the power state and the CO of the unit's owner. */
        idx <<= 2;
        owner = (s32)(unit - gUnits) >> 6;
        playersBase = (s32)gPlayers;
        /* gPlayers[0] is neutral, the armies start at 1. */
        player = (struct Player *)(owner * sizeof(struct Player) + playersBase + sizeof(struct Player));
        idx += player->coPowerState * sizeof(struct CoEffects);
        /* Without CO Powers, the effects of the default CO are used. */
        if (gGameState.coPowerRule != 0)
            idx += player->co * sizeof(struct CoData);
        else
            idx += sizeof(struct CoData);
        modifierTable = table + CO_DATA_UNIT_MODIFIERS_OFFSET;
        modifier = *(struct CoUnitModifiers **)(modifierTable + idx);
        range = maxRange + modifier->range;
    }
    else
    {
        range = stats->maxRange;
    }

    if (range == 1 || unit->ammo == 0)
        return 0;
    return 1;
}

/* Tells whether the type of a unit is marked in the table of unit types able to supply others. */
u8 CanUnitSupply(struct Unit *unit)
{
    if (gUnitTypeCanSupply[unit->type] != 0)
        return 1;
    return 0;
}

/*
 * Tells whether cell x, y holds a unit of the active army, other than the selected one, that can
 * be supplied and lacks ammo or fuel.
 */
u8 NeedsSupplyAt(s16 x, s16 y)
{
    u8 unitNumber;
    u32 armyBase;
    struct Unit *unit;

    if (x < 0)
        return 0;
    if (x >= gMap->width)
        return 0;
    if (y < 0)
        return 0;
    if (y >= gMap->height)
        return 0;
    unitNumber = gMap->drawnUnits[gMap->rowOffsets[y] + x];
    if (unitNumber == 0)
        return 0;
    armyBase = unitNumber & UNIT_NUMBER_ARMY_MASK;
    if (armyBase != gActiveArmyUnitBase)
        return 0;
    unit = gUnits + unitNumber;
    if (unit == gSelectedUnit)
        return 0;
    if (gUnitTypeCanBeSupplied[unit->type] == 0)
        return 0;
    if (gUnitStats[unit->type].maxAmmo != unit->ammo)
        return 1;
    if (gUnitStats[unit->type].maxFuel != unit->fuel)
        return 1;
    return 0;
}

/*
 * Tells whether the transport unit on cell x, y can drop at least one of its two carried units
 * on an adjacent cell where unloading is allowed.
 */
u8 CanUnloadAnyUnitAt(struct Unit *unit, s32 x, s32 y)
{
    struct TransportRules *rules;
    s32 cell;
    u8 terrain;

    rules = gUnitStats[unit->type].transportRules;
    cell = gMap->rowOffsets[(s16)y] + (s16)x;
    terrain = TERRAIN_TYPE(gMap->terrain[cell]);
    if (rules->canUnloadOnTerrain[terrain] != 0)
    {
        if (GetUnloadDirections((s16)x, (s16)y, unit->cargo[0]) != 0)
            return 1;
        if (GetUnloadDirections((s16)x, (s16)y, unit->cargo[1]) != 0)
            return 1;
    }
    return 0;
}

/*
 * Tells whether the transport unit on cell x, y can drop its first carried unit on an adjacent
 * cell where unloading is allowed.
 */
u8 CanUnloadFirstUnitAt(struct Unit *unit, s32 x, s32 y)
{
    struct TransportRules *transportRules = gUnitStats[unit->type].transportRules;
    s32 cell = gMap->rowOffsets[(s16)y] + (s16)x;
    u8 terrain = TERRAIN_TYPE(gMap->terrain[cell]);

    if (transportRules->canUnloadOnTerrain[terrain] == 0)
        return 0;
    if (GetUnloadDirections((s16)x, (s16)y, unit->cargo[0]) != 0)
        return 1;
    return 0;
}

/*
 * Tells whether the transport unit on cell x, y can drop its second carried unit on an adjacent
 * cell where unloading is allowed.
 */
u8 CanUnloadSecondUnitAt(struct Unit *unit, s32 x, s32 y)
{
    struct TransportRules *transportRules = gUnitStats[unit->type].transportRules;
    s32 cell = gMap->rowOffsets[(s16)y] + (s16)x;
    u8 terrain = TERRAIN_TYPE(gMap->terrain[cell]);

    if (transportRules->canUnloadOnTerrain[terrain] == 0)
        return 0;
    if (GetUnloadDirections((s16)x, (s16)y, unit->cargo[1]) != 0)
        return 1;
    return 0;
}

/*
 * Tells whether cell x, y holds an allied transport that can take the selected unit on board, on
 * terrain where loading is allowed.
 */
u8 CanSelectedUnitLoadAt(s32 x, s32 y)
{
    struct Unit *unit;
    s32 unitNumber;

    unitNumber = gMap->units[gMap->rowOffsets[(s16)y] + (s16)x];
    unit = &gUnits[unitNumber];
    if (unitNumber != 0 && AreUnitsAllied(unitNumber, gSelectedUnitId) != 0
        && CanTransportLoadUnitType((u8 *)&gUnits[unitNumber], gSelectedUnit->type) != 0
        && gUnitStats[unit->type].transportRules->canUnloadOnTerrain[TERRAIN_TYPE(
               gMap->terrain[gMap->rowOffsets[(s16)y] + (s16)x])]
               != 0)
        return 1;
    return 0;
}

/*
 * Tells whether cell x, y is a property that does not belong to the team of the selected unit;
 * the type of the unit is not checked.
 */
u8 IsCapturablePropertyAt(s16 x, s16 y)
{
    if (IsPropertyAlliedWithUnit(gSelectedUnitId, gMap->terrain[gMap->rowOffsets[y] + x]) != 1)
    {
        switch (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]))
        {
        case TERRAIN_CITY:
        case TERRAIN_HQ:
        case TERRAIN_AIRPORT:
        case TERRAIN_PORT:
        case TERRAIN_BASE:
        case 17:
        case 18:
            return 1;
        }
    }
    return 0;
}

/* Tells whether cell x, y is a base, airport or port owned by the active player. */
s8 IsActivePlayerProductionSiteAt(s16 x, s16 y)
{
    if (TERRAIN_OWNER(gMap->terrain[gMap->rowOffsets[y] + x]) != gActivePlayerOwnerBits)
        return 0;
    switch (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]))
    {
    case TERRAIN_AIRPORT:
    case TERRAIN_PORT:
    case TERRAIN_BASE:
        return 1;
    }
    return 0;
}

/*
 * Fills the target list with the enemy units inside the range map that the selected unit has a
 * weapon against, and returns their number.
 */
s32 ListAttackTargetsInRange(void)
{
    struct Target *p = (struct Target *)gTargetList;
    s32 row;
    s32 column;
    u8 unitNumber;

    for (row = 0; row < gMap->height; row++)
    {
        for (column = 0; column < gMap->width; column++)
        {
            if (gRangeMap[row][column] < 0)
                continue;

            unitNumber = gMap->units[gMap->rowOffsets[row] + column];
            if (unitNumber == 0)
                continue;

            if (AreUnitsAllied(gSelectedUnitId, unitNumber) == 1)
                continue;

            ((void (*)(u8, u8, void *))CalculateBattleForecast)(gSelectedUnitId, unitNumber,
                                                                &gMoveDestination);
            if (gBattleAttacker.weapon != 0)
            {
                p->unitNumber = unitNumber;
                p++;
            }
        }
    }

    p->unitNumber = 0;
    return p - (struct Target *)gTargetList;
}

/*
 * Fills the target list with the positions of all cells inside the range map whose entry in the
 * vision layer is 0, and returns their number.
 */
s32 ListFreeCellsInRange(void)
{
    s32 x;
    s32 y;
    struct Target *target = (struct Target *)gTargetList;

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] >= 0)
            {
                s32 cell = gMap->rowOffsets[y] + x;

                if (gMap->vision[cell] == 0)
                {
                    target->unitNumber = 0;
                    target->x = x;
                    target->y = y;
                    target++;
                }
            }
        }
    }
    target->unitNumber = 0;
    return target - (struct Target *)gTargetList;
}

/*
 * If the selected unit is Infantry or Mech, lists the properties it can capture inside the range
 * map with their position and movement cost, and returns their number.
 */
s32 ListCapturablePropertiesInRange(void)
{
    s32 count;
    s32 x;
    s32 y;
    struct AiTarget *target;

    count = 0;
    target = (struct AiTarget *)gAiTargetList;
    if ((u8)(gSelectedUnit->type - 1) > 1)
        return 0;

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] >= 0)
            {
                if (IsCapturablePropertyAt(x, y) == 1)
                {
                    count++;
                    target->x = x;
                    target->y = y;
                    target->movementCost = gRangeMap[y][x];
                    target++;
                }
            }
        }
    }
    target->movementCost = -1;
    return count;
}

/*
 * Fills the target list with the units inside the range map that can take the selected unit on
 * board, and returns their number.
 */
s32 ListTransportsInRange(void)
{
    struct Target *p = (struct Target *)gTargetList;
    s32 row;
    s32 column;
    u8 unitNumber;

    for (row = 0; row < gMap->height; row++)
    {
        for (column = 0; column < gMap->width; column++)
        {
            if (gRangeMap[row][column] < 0)
                continue;

            unitNumber = gMap->units[gMap->rowOffsets[row] + column];
            if (unitNumber == 0)
                continue;

            if (((u8 (*)(u8, u8))CanTransportLoadUnit)(unitNumber, gSelectedUnitId))
            {
                p->unitNumber = unitNumber;
                p++;
            }
        }
    }

    p->unitNumber = 0;
    return p - (struct Target *)gTargetList;
}

/*
 * Adds one entry to the target list for each unit inside the range map that needs supply and
 * returns their number; the unit number stored is never set, so only the count is usable.
 */
s32 ListUnitsToSupplyInRange(void)
{
    struct Target *p = (struct Target *)gTargetList;
    s32 x;
    s32 y;
    s8 movementCost;
    u16 unused;

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            movementCost = gRangeMap[y][x];
            if (movementCost >= 0 && NeedsSupplyAt((s16)x, (s16)y) != 0)
            {
                p->unitNumber = unused;
                p++;
            }
        }
    }
    p->unitNumber = 0;
    return ((s32)p - (s32)gTargetList) >> 3;
}
