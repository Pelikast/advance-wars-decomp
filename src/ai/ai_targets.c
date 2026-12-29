/*
 * AI target selection: lists nearby capturable properties, attack targets, repair and supply
 * places, and transport pickups, then chooses the best cell for the selected unit.
 */

#include "map.h"
#include "unit.h"
#include "turn.h"
#include "battle.h"
#include "fog.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"
#include "lib.h"

#define AI_NO_TARGET            9999   /* x of an empty target position */
#define AI_TARGET_USED          0x7FFF /* movement cost given to a list entry once taken */
#define AI_WORST_SCORE          0x7FFF /* starting value when looking for the lowest score */
#define AI_LONG_RANGE_MOVEMENT  120    /* movement points used to look several turns ahead */
#define ATTACK_RING_FIRST_MARK  0x79   /* range map value of the first ring added by the attack range */
#define LANDER_COST_UNREACHABLE 0x7F
#define MIN_WEIGHTED_DAMAGE     5000 /* damage percentage * weight percentage: 50% */

#define UNITS_PER_ARMY       64
#define UNIT_ID_ARMY(unitId) ((unitId) & 0xC0) /* same values as gActiveArmyUnitBase */
#define UNIT_ID_SLOT(unitId) ((unitId) & 0x3F) /* place of the unit in its army */

#define PRODUCTION_SITE_AIRPORT 4

#define AI_NEED_NONE             0
#define AI_NEED_SUPPLY           1
#define TRANSPORT_REQUEST_LANDER 3

extern const u8 gAcceptedTransportRequests[];
extern const u8 gDamageWeightLimits[];
extern const u8 gDamageWeights[];
extern u8 gTerrainSupplyPropertyKinds[];
extern u8 gUnitDailyFuelUse[];
extern u8 gUnitSupplyPropertyKinds[];

#define MAX(a, b) ((a) < (b) ? (b) : (a))

#define UNIT_DAMAGE(table, attackerType, defenderType) ((table)[(attackerType) - 1][(defenderType) - 1])

#define DAMAGE_WITH_CO(table, attackerType, defenderType, player) \
    (UNIT_DAMAGE(table, attackerType, defenderType) \
         ? UNIT_DAMAGE(table, attackerType, defenderType) \
               * CO_EFFECTS(player).unitModifiers[attackerType]->attackPercent / 100 \
               * CO_EFFECTS(player).attackPercent / 100 \
         : 0)

/* struct Unit with the AI bits divided as the functions of this file read them. */
struct AiUnitView
{
    u8 type;
    u8 flags;
    u8 x;
    u8 y;
    u8 filler04[5];
    u8 need : 3;             /* AI_NEED_ */
    u8 transportRequest : 3; /* kind of transport the unit asks for */
    u8 transportState : 2;   /* on a transport a unit could not use: 1 = APC or copter, 2 = Lander */
    u8 aiRoll;
    u8 unk0B;
};

#define AI_UNIT(unit) ((struct AiUnitView *)(unit))

/*
 * Lists the properties the selected unit could reach over several turns and capture, picks the
 * nearest one not already chosen too often and moves the unit toward it; ends the unit's decision
 * if there is none.
 */
void MoveTowardPropertyToCapture(void)
{
    struct CellPosition pos;
    s32 unitCount;
    struct AiTarget *targetList;

    targetList = (struct AiTarget *)gAiTargetList;
    TryUnloadTransport();
    SetRangeMapBuffer((s32)gMap->rangeMap);
    gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, AI_LONG_RANGE_MOVEMENT,
                           0);
    ListCapturablePropertiesInRange_AiTargets(targetList);
    unitCount = CountOwnUnitsByRole(1);
    pos.value.cell.x = AI_NO_TARGET;
    ChooseNearestPropertyTarget(unitCount, gAiParameters->distantCaptureTargetCount, 0, targetList, &pos);
    if (pos.value.cell.x == AI_NO_TARGET)
    {
        EndAiUnitDecision();
    }
    MoveUnitTowardCell(&pos);
}

/*
 * Fills the list with every property inside the range map that is not allied with the selected
 * unit (x, y, movement cost), ends it with -1 and returns the number of entries.
 */
s32 ListCapturablePropertiesInRange_AiTargets(struct AiTarget *entry)
{
    struct AiTarget *list = entry;
    s32 y;
    s32 x;

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] < 0)
                continue;
            if (gIsPropertyTerrain[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])] == 0)
                continue;
            if (IsPropertyAlliedWithUnit(gSelectedUnitId, gMap->terrain[gMap->rowOffsets[y] + x]) == 1)
                continue;
            entry->x = x;
            entry->y = y;
            entry->movementCost = gRangeMap[y][x];
            entry++;
        }
    }
    entry->movementCost = -1;
    return entry - list;
}

/*
 * Widens the range map by the attack range of the selected unit, one ring at a time.
 */
void ExtendRangeByAttackRange(void)
{
    struct UnitStats *statsTable = gUnitStats;
    struct UnitStats *stats;
    s32 i;
    u8 range;

    stats = &statsTable[gSelectedUnit->type];
    if (stats->maxRange > 1)
    {
        range = stats->maxRange;
    }
    else
    {
        range = stats->minRange;
    }
    for (i = 0; i < range; i++)
    {
        ExtendRangeByOneCell(ATTACK_RING_FIRST_MARK + i);
    }
}

/*
 * Takes the nearest property from a target list whose claim counter selected by kind does not
 * exceed the number of units divided by the number of properties (limited to the enemy property
 * count), increments that counter and stores its position; leaves it unchanged if none fits.
 */
void ChooseNearestPropertyTarget(s32 unitCount, s32 propertyCount, u8 claimKind, struct AiTarget *targetList,
                                 struct AiTargetPosition *outPosition)
{
    struct AiTargetPosition pos;
    s32 quota;
    s32 propertyNumber;
    struct Property *properties;
    struct Property *property;
    u8 *claimCounters;
    u8 *claimCounter;

    if (propertyCount > *(volatile s32 *)&gEnemyPropertyCount)
        propertyCount = *(volatile s32 *)&gEnemyPropertyCount;
    quota = unitCount / propertyCount;
nextProperty: /* a loop statement does not match */
    pos.x = AI_NO_TARGET;
    TakeNearestListEntry(targetList, &pos);
    if (pos.x != AI_NO_TARGET)
    {
        propertyNumber = gMap->propertyNumbers[gMap->rowOffsets[pos.y] + pos.x];
        properties = gProperties;
        /* &properties[propertyNumber], written this way to match */
        property = (struct Property *)(propertyNumber * sizeof(struct Property) + (s32)properties);
        /* The counters of the other kinds follow aiClaimCount. */
        claimCounters = &property->aiClaimCount;
        claimCounter = claimCounters + claimKind;
        if (quota < *claimCounter)
            goto nextProperty;
        (*claimCounter)++;
        outPosition->x = pos.x;
        outPosition->y = pos.y;
    }
}

/*
 * Finds the entry with the lowest value in a target list, marks it as used, stores its x and y in
 * the position (x = 9999 if none is left) and returns its value.
 */
s16 TakeNearestListEntry(struct AiTarget *entry, struct AiTargetPosition *position)
{
    struct AiTarget *bestEntry;
    s16 bestCost = AI_TARGET_USED;

    for (; entry->movementCost != -1; entry++)
    {
        if (entry->movementCost <= bestCost)
        {
            bestCost = entry->movementCost;
            bestEntry = entry;
        }
    }
    if (bestCost == AI_TARGET_USED)
    {
        position->x = AI_NO_TARGET;
    }
    else
    {
        bestEntry->movementCost = AI_TARGET_USED;
        position->x = bestEntry->x;
        position->y = bestEntry->y;
    }
    return bestCost;
}

/*
 * Fills the list with the visible enemy units inside the range map to which the selected unit
 * would do enough base damage, adjusted for its CO and a weight (weighted result of at least 50%),
 * with x, y and movement cost, ended by -1.
 */
void ListEnemyUnitsWorthAttacking(struct AiTarget *entry)
{
    u8 weights[5];
    s32 army;
    s32 player;
    s32 weightIndex;
    s32 unitId;
    u16 damage;

    /* Division by UNITS_PER_ARMY; the separate shifts are needed to match. */
    player = (gSelectedUnitId >> 1 >> 1 >> 1 >> 1 >> 1 >> 1) + 1;
    CopyMemory_StringMemory(weights, gDamageWeights, sizeof(weights));
    weightIndex = GetDamageWeightIndex(gSelectedUnit->damageDealt);
    for (army = 0; army < 4; army++)
    {
        if (!((gPlayers[gActivePlayer].enemyMask >> army) & 1))
            continue;
        for (unitId = army * UNITS_PER_ARMY; unitId < army * UNITS_PER_ARMY + UNITS_PER_ARMY; unitId++)
        {
            struct Unit *unit = &gUnits[unitId];

            if (unit->type != 0 && gRangeMap[unit->y][unit->x] > 0
                && (unit->type != UNIT_SUBMARINE || IsUnitDetectedByActivePlayer(unitId))
                && IsCellVisibleToPlayer(gActivePlayer, unit->x, unit->y))
            {
                damage =
                    (u16)MAX(DAMAGE_WITH_CO(gMainWeaponDamage, gSelectedUnit->type, unit->type, player),
                             DAMAGE_WITH_CO(gSecondaryWeaponDamage, gSelectedUnit->type, unit->type, player));
                if ((u16)(damage * weights[weightIndex]) >= MIN_WEIGHTED_DAMAGE)
                {
                    entry->x = unit->x;
                    entry->y = unit->y;
                    entry->movementCost = gRangeMap[unit->y][unit->x];
                    entry++;
                }
            }
        }
    }
    entry->movementCost = -1;
}

/*
 * Returns the rank (1 to 5) of a value among the limits 500, 1000, 2000, 4000 and 65535; the rank
 * is used as index in the damage weight table.
 */
u8 GetDamageWeightIndex(u16 value)
{
    u16 thresholds[5];
    u8 i;

    CopyMemory_StringMemory((u8 *)thresholds, gDamageWeightLimits, sizeof(thresholds));
    i = 0;
    while (TRUE)
    {
        if (value <= thresholds[i])
            return i + 1;
        i++;
    }
}

/*
 * Fills the list with the cells in range that are properties of the active player, or terrain
 * 0x10, and that have properties to capture nearby (x, y, movement cost), ended by -1.
 */
void ListOwnPropertiesNearCaptures(struct AiTarget *entry)
{
    s32 y;
    s32 x;
    u8 opportunities;

    /* The nested blocks are needed to match. */
    do
    {
        do
        {
            do
            {
                do
                {
                    do
                    {
                        do
                        {
                            do
                            {
                                do
                                {
                                    y = 0;
                                } while (0);
                            } while (0);
                        } while (0);
                    } while (0);
                } while (0);
            } while (0);
        } while (0);
    } while (0);
    for (; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] >= 0)
            {
                if (gIsPropertyTerrain[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])] != 0
                    && TERRAIN_OWNER(gMap->terrain[gMap->rowOffsets[y] + x]) == gActivePlayerOwnerBits)
                    opportunities = gMap->captureOpportunities[gMap->rowOffsets[y] + x];
                else if (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]) == 0x10)
                    opportunities = gMap->captureOpportunities[gMap->rowOffsets[y] + x];
                else
                    continue;
                if (opportunities != 0)
                {
                    entry->x = x;
                    entry->y = y;
                    gRangeMap[y][x] += 0; /* needed to match */
                    entry->movementCost = gRangeMap[y][x];
                    entry++;
                }
            }
        }
    }
    entry->movementCost = -1;
}

/*
 * Fills the list with the Infantry and Mech units of the active army inside the range map that
 * no computer unit has chosen yet (x, y, movement cost), ended by -1.
 */
void ListUntargetedFootSoldiersInRange(struct AiTarget *entry)
{
    s32 x;
    s32 y;

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            gRangeMap[y][x] += 0; /* needed to match */
            if (gRangeMap[y][x] >= 0)
            {
                s32 unitId = gMap->units[gMap->rowOffsets[y] + x];

                if (unitId != 0 && UNIT_ID_ARMY(unitId) == gActiveArmyUnitBase)
                {
                    struct Unit *unit = &gUnits[unitId];

                    if (unit->type <= UNIT_MECH && gAiUnitTargetCounts[UNIT_ID_SLOT(unitId)] == 0)
                    {
                        do /* needed to match */
                        {
                            entry->x = x;
                            entry->y = y;
                            entry->movementCost = gRangeMap[y][x];
                            entry++;
                        } while (0);
                    }
                }
            }
        }
    }
    entry->movementCost = -1;
}

/*
 * Fills the list with the Landers of the active army inside the range map that no computer unit
 * has chosen yet (x, y, movement cost), ended by -1.
 */
void ListUntargetedLandersInRange(struct AiTarget *entry)
{
    s32 x;
    s32 y;

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            gRangeMap[y][x] += 0; /* needed to match */
            if (gRangeMap[y][x] >= 0)
            {
                s32 unitId = gMap->units[gMap->rowOffsets[y] + x];

                if (unitId != 0 && UNIT_ID_ARMY(unitId) == gActiveArmyUnitBase)
                {
                    struct Unit *unit = &gUnits[unitId];

                    if (unit->type == UNIT_LANDER && gAiUnitTargetCounts[UNIT_ID_SLOT(unitId)] == 0)
                    {
                        do /* needed to match */
                        {
                            entry->x = x;
                            entry->y = y;
                            entry->movementCost = gRangeMap[y][x];
                            entry++;
                        } while (0);
                    }
                }
            }
        }
    }
    entry->movementCost = -1;
}

/*
 * Fills the list with the active player's properties in range of the kind that builds the selected
 * unit's type, if they are free or occupied by the unit itself (x, y, movement cost), ended by -1.
 */
void ListRepairPropertiesInRange(struct AiTarget *entry)
{
    s32 x;
    s32 y;
    s32 siteKind;

    siteKind = gUnitProductionSiteKinds[gSelectedUnit->type];
    /* The nested blocks are needed to match. */
    do
    {
        do
        {
            do
            {
                do
                {
                    do
                    {
                        do
                        {
                            do
                            {
                                do
                                {
                                    y = 0;
                                } while (0);
                            } while (0);
                        } while (0);
                    } while (0);
                } while (0);
            } while (0);
        } while (0);
    } while (0);
    for (; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] >= 0)
            {
                if (TERRAIN_OWNER(gMap->terrain[gMap->rowOffsets[y] + x]) == gActivePlayerOwnerBits
                    && gTerrainProductionSiteKinds[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])]
                           == siteKind)
                {
                    if (gMap->units[gMap->rowOffsets[y] + x] == 0
                        || gMap->units[gMap->rowOffsets[y] + x] == gSelectedUnitId)
                    {
                        struct Unit *selectedUnit;
                        struct AiTarget *nextEntry;

                        if (gMap->units[gMap->rowOffsets[y] + x] == gSelectedUnitId)
                        {
                            struct Unit *occupant = &gUnits[gMap->units[gMap->rowOffsets[y] + x]];

                            if (occupant->aiRole == 5)
                                continue;
                        }
                        selectedUnit = gSelectedUnit;
                        entry->movementCost = 0;
                        /* Never true here: a cell occupied by another unit was refused above. */
                        if (gMap->units[gMap->rowOffsets[y] + x] != 0
                            && gMap->units[gMap->rowOffsets[y] + x] != gSelectedUnitId)
                            entry->movementCost = gUnitStats[selectedUnit->type].movementPoints * 5;
                        entry->movementCost += gRangeMap[y][x];
                        gRangeMap[y][x] += 0; /* needed to match, like nextEntry */
                        entry->x = x;
                        entry->y = y;
                        nextEntry = entry + 1;
                        entry = nextEntry;
                    }
                }
            }
        }
    }
    entry->movementCost = -1;
}

/*
 * Fills the list with the units of the active army in range that can supply the selected unit;
 * for copters, also Cruisers with a free place (x, y, movement cost), ended by -1.
 */
void ListSupplyUnitsInRange(struct AiTarget *entry)
{
    struct Unit *unit;
    s32 unitId;
    s32 isCopter;

    isCopter = 0;
    if (gSelectedUnit->type == UNIT_BATTLE_COPTER || gSelectedUnit->type == UNIT_TRANSPORT_COPTER)
        isCopter = -1;
    for (unitId = gActiveArmyUnitBase; unitId < gActiveArmyUnitBase + UNITS_PER_ARMY; unitId++)
    {
        unit = &gUnits[unitId];
        if (unit->type == 0)
            continue;
        if (CanUnitSupply(unit) && gUnitTypeCanBeSupplied[gSelectedUnit->type] != 0)
        {
            if (gRangeMap[unit->y][unit->x] >= 0 && unit->flags != UNIT_FLAG_CARRIED)
            {
                entry->x = unit->x;
                entry->y = unit->y;
                entry->movementCost = gRangeMap[unit->y][unit->x];
                entry++;
            }
        }
        else if (isCopter && unit->type == UNIT_CRUISER && unit->cargo[1] == 0
                 && gRangeMap[unit->y][unit->x] >= 0)
        {
            entry->x = unit->x;
            entry->y = unit->y;
            entry->movementCost = gRangeMap[unit->y][unit->x];
            entry++;
        }
    }
    entry->movementCost = -1;
}

/*
 * Fills the list with the places in range where the selected unit can get supplies: own
 * supplying units (for copters, empty Cruisers instead) and free own properties of the right kind
 * (x, y, movement cost), ended by -1.
 */
void ListSupplySourcesInRange(struct AiTarget *entry)
{
    s32 x;
    s32 y;
    s32 isCopter = 0;
    s32 propertyKind;

    propertyKind = gUnitSupplyPropertyKinds[gSelectedUnit->type];
    if (gSelectedUnit->type == UNIT_BATTLE_COPTER || gSelectedUnit->type == UNIT_TRANSPORT_COPTER)
        isCopter = -1;
    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] >= 0)
            {
                if (gMap->units[gMap->rowOffsets[y] + x] != 0)
                {
                    if (UNIT_ID_ARMY(gMap->units[gMap->rowOffsets[y] + x]) == gActiveArmyUnitBase)
                    {
                        struct Unit *unit = &gUnits[gMap->units[gMap->rowOffsets[y] + x]];

                        if (!isCopter && CanUnitSupply(unit)
                            && gUnitTypeCanBeSupplied[gSelectedUnit->type] != 0)
                        {
                            entry->x = x;
                            entry->y = y;
                            entry->movementCost = gRangeMap[y][x];
                            entry++;
                        }
                        else if (isCopter && unit->type == UNIT_CRUISER && unit->cargo[0] == 0)
                        {
                            entry->x = x;
                            entry->y = y;
                            entry->movementCost = gRangeMap[y][x];
                            entry++;
                        }
                    }
                }
                else if (gTerrainSupplyPropertyKinds[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])]
                             == propertyKind
                         && TERRAIN_OWNER(gMap->terrain[gMap->rowOffsets[y] + x]) == gActivePlayerOwnerBits)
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
 * Fills the list with the units of the active army in range that ask for a transport (seemingly a
 * Lander), that no transport has chosen yet and that have a usable landing site next to them
 * (x, y, movement cost), ended by -1.
 */
void ListUnitsAwaitingLanderInRange(struct AiTarget *entry)
{
    struct Unit *unit;
    s32 unitId;
    struct AiTargetPosition site;

    for (unitId = gActiveArmyUnitBase; unitId < gActiveArmyUnitBase + UNITS_PER_ARMY; unitId++)
    {
        unit = &gUnits[unitId];
        if (unit->type != 0 && AI_UNIT(unit)->transportRequest == TRANSPORT_REQUEST_LANDER
            && gAiUnitTargetCounts[UNIT_ID_SLOT(unitId)] == 0 && gRangeMap[unit->y][unit->x] != -1
            && (u8)FindLandingSiteNextToCell(unit->x, unit->y, &site) == TRUE)
        {
            entry->x = unit->x;
            entry->y = unit->y;
            entry->movementCost = gRangeMap[unit->y][unit->x];
            entry++;
        }
    }
    entry->movementCost = -1;
}

/*
 * Stores in out the number of the own unit in range that is marked as needing supply and has the
 * most urgent fuel state (low fuel, high daily use), or -1 if there is none.
 */
void FindUnitMostInNeedOfSupply(s32 *outUnitId)
{
    s32 unitId;
    struct Unit *unit;
    s16 bestScore = AI_WORST_SCORE;

    *outUnitId = -1;
    for (unitId = gActiveArmyUnitBase; unitId < gActiveArmyUnitBase + UNITS_PER_ARMY; unitId++)
    {
        s16 score;

        unit = &gUnits[unitId];
        if (unit->type == 0)
            continue;
        if (gUnitTypeCanBeSupplied[unit->type] == 0)
            continue;
        if (unit->flags == UNIT_FLAG_CARRIED)
            continue;
        if (AI_UNIT(unit)->need != AI_NEED_SUPPLY)
            continue;
        if (unit == gSelectedUnit)
            continue;
        if (gRangeMap[unit->y][unit->x] < 0)
            continue;
        score = (5 - gUnitDailyFuelUse[unit->type]) * 16;
        score += unit->fuel;
        if (score < bestScore)
        {
            *outUnitId = unit - gUnits;
            bestScore = score;
        }
    }
}

/*
 * Fills the list with the positions of the active army's Landers that are still available as
 * transports, ends it with -1 and returns their number (the list must be gAiTargetList).
 */
s32 ListAvailableLanders(struct AiTarget *entry)
{
    struct Unit *unit;
    s32 unitId = gActiveArmyUnitBase;

    /* This loop form and the volatile read are needed to match. */
    if (unitId < gActiveArmyUnitBase + UNITS_PER_ARMY)
    {
        do
        {
            unit = &(*(struct Unit *volatile *)&gUnits)[unitId];
            if (unit->type == UNIT_LANDER && AI_UNIT(unit)->transportState <= 1)
            {
                entry->x = unit->x;
                entry->y = unit->y;
                entry->movementCost = 0;
                entry++;
            }
            unitId++;
        } while (unitId < gActiveArmyUnitBase + UNITS_PER_ARMY);
    }
    entry->movementCost = -1;
    return entry - (struct AiTarget *)gAiTargetList;
}

/*
 * For every shoal and port cell, stores in the marked cells layer the lowest movement cost for any
 * Lander of the list to reach it (0x7F if none can).
 */
void CalculateLanderCostToLandingSites(struct AiTarget *lander)
{
    s32 x;
    s32 y;
    s32 cell;
    s32 terrain;

    FillMapLayer_AiUtil(gMap->markedCells, LANDER_COST_UNREACHABLE);
    SetRangeMapBuffer((s32)gMap->rangeMap);
    while (lander->movementCost != -1)
    {
        gMovementRangeFunction(lander->x, lander->y, UNIT_LANDER, AI_LONG_RANGE_MOVEMENT, -1);
        for (y = 0; y < gMap->height; y++)
        {
            for (x = 0; x < gMap->width; x++)
            {
                if (gRangeMap[y][x] < 0)
                    continue;
                cell = gMap->rowOffsets[y] + x;
                terrain = TERRAIN_TYPE(gMap->terrain[cell]);
                if (terrain == TERRAIN_SHOAL || terrain == TERRAIN_PORT)
                {
                    if (gRangeMap[y][x] < gMap->markedCells[cell])
                        gMap->markedCells[cell] = gRangeMap[y][x];
                }
            }
        }
        lander++;
    }
}

/*
 * Replaces pos with a neighbouring cell that is in range, holds no unit and is neither a shoal nor
 * a property; returns 0 if there is none.
 */
bool8 FindFreeAdjacentCell(struct CellPosition *pos)
{
    struct CellPosition found;

    found.value.cell.x = AI_NO_TARGET;
    SetCellIfFreeOfUnitAndProperty(pos->value.cell.x - 1, pos->value.cell.y, &found);
    SetCellIfFreeOfUnitAndProperty(pos->value.cell.x + 1, pos->value.cell.y, &found);
    SetCellIfFreeOfUnitAndProperty(pos->value.cell.x, pos->value.cell.y - 1, &found);
    SetCellIfFreeOfUnitAndProperty(pos->value.cell.x, pos->value.cell.y + 1, &found);
    if (found.value.cell.x == AI_NO_TARGET)
        return FALSE;
    pos->value.cell.x = found.value.cell.x;
    pos->value.cell.y = found.value.cell.y;
    return TRUE;
}

/*
 * Returns 1 if cell (x, y) is at most 2 columns and 2 rows away from the HQ of an enemy player.
 */
s32 IsCellNearEnemyHq(u16 x, u16 y)
{
    s32 i = 0;
    u8 enemyMask = gPlayers[gActivePlayer].enemyMask;
    u8 *hq = &gPlayers[1].hqX; /* hq[0] = hqX, hq[1] = hqY */
    s16 dx;
    s16 dy;

    for (; i < 4; hq += sizeof(struct Player), i++)
    {
        if ((enemyMask >> i) & 1)
        {
            dx = x - hq[0] + 2;
            dy = y - hq[1] + 2;
            if (dx >= 0 && dx <= 4 && dy >= 0 && dy <= 4)
                return 1;
        }
    }
    return 0;
}

/*
 * Stores the kind of property that builds the selected unit's type as the kind it may stop on, or
 * 0 for an air unit that needs nothing.
 */
void SetAllowedStopPropertyKind(void)
{
    if (gUnitProductionSiteKinds[gSelectedUnit->type] == PRODUCTION_SITE_AIRPORT)
    {
        if (AI_UNIT(gSelectedUnit)->need == AI_NEED_NONE)
        {
            gAllowedStopPropertyKind = 0;
            return;
        }
    }
    gAllowedStopPropertyKind = gUnitProductionSiteKinds[gSelectedUnit->type];
}

/*
 * Finds a free cell where the selected transport can load a foot soldier that asks for transport
 * and can reach the cell this turn, taking the lowest value of the distance map; requestGroup
 * selects which request kinds are accepted and out receives the position.
 */
void FindFootSoldierPickupCell(s32 requestGroup, struct CellPosition *out)
{
    s16 bestDistance;
    s16 bestCellDistance;
    struct CellPosition pos;
    s32 unitId;
    s32 y;
    s32 x;
    struct Unit *unit;
    u8 acceptedRequests[2][4];

    bestDistance = AI_WORST_SCORE;
    CopyMemory_StringMemory(acceptedRequests[0], gAcceptedTransportRequests, sizeof(acceptedRequests));
    SetRangeMapBuffer((s32)gMap->rangeMap);
    GetMovementPointsLimitedByFuel(gSelectedUnit);
    for (unitId = gActiveArmyUnitBase; unitId < gActiveArmyUnitBase + UNITS_PER_ARMY; unitId++)
    {
        unit = &gUnits[unitId];
        if (unit->type > UNIT_MECH)
            continue;
        if (gAiUnitTargetCounts[UNIT_ID_SLOT(unitId)] != 0)
            continue;
        if (acceptedRequests[requestGroup][AI_UNIT(unit)->transportRequest] == 0)
            continue;
        if (gMap->distanceMap[gMap->rowOffsets[unit->y] + unit->x] > bestDistance)
            continue;
        gMovementRangeFunction(unit->x, unit->y, UNIT_INFANTRY, gUnitStats[unit->type].movementPoints, -1);
        bestCellDistance = AI_WORST_SCORE;
        pos.value.cell.x = AI_NO_TARGET;
        for (y = 0; y < gMap->height; y++)
        {
            for (x = 0; x < gMap->width; x++)
            {
                if (gRangeMap[y][x] < 0)
                    continue;
                if (gMap->distanceMap[gMap->rowOffsets[y] + x] > bestCellDistance)
                    continue;
                if (gMap->units[gMap->rowOffsets[y] + x] != 0)
                    continue;
                if (gUnitStats[gSelectedUnit->type].transportRules->canUnloadOnTerrain[TERRAIN_TYPE(
                        gMap->terrain[gMap->rowOffsets[y] + x])]
                    == 0)
                    continue;
                if (IsPropertyAlliedWithUnit(gSelectedUnitId, gMap->terrain[gMap->rowOffsets[y] + x]) == 1
                    && gKeepClearPropertyKinds[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])] != 0)
                    continue;
                pos.value.cell.x = x;
                pos.value.cell.y = y;
                bestCellDistance = gMap->distanceMap[gMap->rowOffsets[y] + x];
            }
        }
        if (pos.value.cell.x != AI_NO_TARGET)
        {
            out->value.cell.x = pos.value.cell.x;
            out->value.cell.y = pos.value.cell.y;
            bestDistance = gMap->distanceMap[gMap->rowOffsets[pos.value.cell.y] + pos.value.cell.x];
        }
    }
    if (out->value.cell.x != AI_NO_TARGET)
    {
        /* A cell chosen above is empty, so this counts unit 0 and not the foot soldier. */
        gAiUnitTargetCounts[UNIT_ID_SLOT(
            gMap->units[gMap->rowOffsets[out->value.cell.y] + out->value.cell.x])]++;
    }
}

/* Sets to 0 the 64 counters of how many computer units have chosen each own unit as target. */
void ClearAiUnitTargetCounts(void)
{
    s32 i;

    for (i = 0; i < UNITS_PER_ARMY; i++)
    {
        gAiUnitTargetCounts[i] = 0;
    }
}

/*
 * Looks for a free shoal or port cell in range next to cell (x, y), stores it in out and returns
 * 1, or 0 with x = 9999 if there is none.
 */
s32 FindLandingSiteNextToCell(s32 x, s32 y, struct AiTargetPosition *out)
{
    out->x = AI_NO_TARGET;
    SetCellIfFreeLandingSite(x - 1, y, out);
    SetCellIfFreeLandingSite(x + 1, y, out);
    SetCellIfFreeLandingSite(x, y - 1, out);
    SetCellIfFreeLandingSite(x, y + 1, out);
    if (out->x == AI_NO_TARGET)
        return FALSE;
    return TRUE;
}

/*
 * Stores (x, y) in out if the cell is on the map, is a shoal or port in range (range marks 0x78
 * and 0x79 excluded), and holds no unit other than the selected one.
 */
void SetCellIfFreeLandingSite(s32 x, s32 y, struct AiTargetPosition *out)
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
    if (map->units[cell] != gSelectedUnitId && map->units[cell] != 0)
        return;
    if (gRangeMap[y][x] < 0)
        return;
    if (gRangeMap[y][x] == ATTACK_RING_FIRST_MARK - 1)
        return;
    if (gRangeMap[y][x] == ATTACK_RING_FIRST_MARK)
        return;
    terrain = TERRAIN_TYPE(map->terrain[cell]);
    if (terrain == TERRAIN_SHOAL || terrain == TERRAIN_PORT)
    {
        out->x = x;
        out->y = y;
    }
}
