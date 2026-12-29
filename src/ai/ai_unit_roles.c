/*
 * AI unit roles: the functions that decide what a computer unit does for each role, from moving
 * toward an enemy HQ to retreating out of threat, and the helpers that choose targets or transports.
 */

#include "map.h"
#include "unit.h"
#include "turn.h"
#include "editor.h"
#include "ai.h"

#define AI_TARGET_NONE     0x270F /* map cell sentinel: no target found */
#define AI_MAX_TRAVEL_COST 0x78   /* travel cost given to the range calculation */
#define NO_LANDING_SITE    0x7F   /* marked landing cost when there is no landing site */

#define AI_ACTION_MOVE  2 /* OrderAiUnitAction: move to a cell */
#define AI_ACTION_BOARD 6 /* OrderAiUnitAction: load into a transport */

#define AI_DECISION_RETREATING 0x02 /* gAiDecisionFlags: unit is retreating for supply or repair */

/* The same four bytes as an AI target, a map cell or a packed value. */
union AiTargetStorage
{
    struct AiTargetPosition target;
    struct CellPosition position;
    s32 packed;
};

/* Byte 0x09 of a unit seen by the AI: the transport request sits at bits 3 to 5. */
struct UnitTransportRequestView
{
    u8 filler00[9];
    u8 filler09 : 3;
    u8 transportRequest : 3;
    u8 transportState : 2;
};

/* One 0x70-byte entry of the per-type transport rules table: the pointer sits at offset 0. */
struct TransportRulesEntry
{
    struct TransportRules *rules;
    u8 filler04[0x6C];
};

extern void (*gAiRoleFunctions[])(void);

typedef void LongjmpFunc(void *, s32);
extern volatile LongjmpFunc j_longjmp;

/* Empty function used for computer unit role 0. */
void DoNothingForAiRole(void)
{
}

/*
 * Computer unit role 1 (the default): moves toward the nearest enemy HQ, ships going to a shoal or
 * port near it; if no HQ can be reached, goes to a Lander pickup point.
 */
void MoveTowardEnemyHq(void)
{
    u8 unitType;
    u8 *domain;
    u8 movementType;
    struct UnitStats *stats = gUnitStats;
    u8 travelCostLimit;
    struct CellPosition target;

    unitType = gSelectedUnit->type;
    domain = &stats[unitType].domain;
    movementType = unitType;
    if (*domain == DOMAIN_SEA)
    {
        do
        {
            movementType = 0x11;
        } while (0); /* needed to match */
    }
    GetAiTravelCostLimit(&travelCostLimit);
    gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, movementType, travelCostLimit, 0);
    ExtendRangeByAttackRange();
    if (FindNearestEnemyHq(&target) == -1)
    {
        MoveToLanderPickupPoint();
    }
    else if (stats[gSelectedUnit->type].domain == DOMAIN_SEA)
    {
        MoveUnitToShoalOrPortNear(&target);
    }
    else
    {
        MoveUnitTowardCell(&target);
    }
    EndAiUnitDecision();
}

/*
 * Computer unit role 2: moves toward the nearest Infantry or Mech of its own army (a Lander if the
 * unit is a ship) that no other computer unit has chosen yet, and counts it as chosen.
 */
void MoveToEscortFootSoldierOrLander(void)
{
    u8 travelCostLimit;
    union AiTargetStorage target;
    s32 targetList;

    targetList = gAiTargetList;
    GetAiTravelCostLimit(&travelCostLimit);
    gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, travelCostLimit, 0);
    ExtendRangeByAttackRange();
    if (gUnitStats[gSelectedUnit->type].domain == DOMAIN_SEA)
    {
        ListUntargetedLandersInRange((void *)targetList);
    }
    else
    {
        ListUntargetedFootSoldiersInRange((void *)targetList);
    }
    target.packed = (target.packed & 0xFFFF0000) | AI_TARGET_NONE;
    TakeNearestListEntry((void *)targetList, &target.target);
    if (target.target.x == AI_TARGET_NONE)
    {
        MoveToLanderPickupPoint();
    }
    gAiUnitTargetCounts[gMap->units[gMap->rowOffsets[target.target.y] + target.target.x] & 0x3F]++;
    MoveUnitTowardCell(&target.position);
    EndAiUnitDecision();
}

/*
 * Computer unit role 3: calculates the unit's long range map, then moves toward a near property
 * not owned by its team, spreading direct and indirect attackers separately over the properties.
 */
void MoveTowardCapturableProperty(void)
{
    u8 travelCostLimit;
    union AiTargetStorage target;
    s32 targetList;
    s32 ownUnitCount;
    s32 selectionType;
    u8 aiParam;

    targetList = gAiTargetList;
    GetAiTravelCostLimit(&travelCostLimit);
    gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, travelCostLimit, 0);
    ExtendRangeByAttackRange();
    ListCapturablePropertiesInRange_AiTargets((void *)targetList);
    if ((u32)gUnitStats[gSelectedUnit->type].minRange > 1U)
    {
        ownUnitCount = CountOwnUnitsByRole(4);
        aiParam = gAiParameters->attackerTargetCount;
        selectionType = 1;
    }
    else
    {
        ownUnitCount = CountOwnUnitsByRole(5);
        aiParam = gAiParameters->attackerTargetCount;
        selectionType = 2;
    }
    target.packed = (target.packed & 0xFFFF0000) | AI_TARGET_NONE;
    ((s32 (*)(s32, u8, s32, s32, void *))ChooseNearestPropertyTarget)(ownUnitCount, aiParam, selectionType,
                                                                      targetList, &target.target);
    if (target.target.x == AI_TARGET_NONE)
    {
        MoveToLanderPickupPoint();
    }
    MoveUnitTowardCell(&target.position);
    EndAiUnitDecision();
}

/*
 * Same choice of property as role 3, but uses the range map already calculated by the caller; used
 * by role 5 when it finds no target of its own.
 */
void MoveTowardCapturablePropertyInRange(void)
{
    union AiTargetStorage target;
    s32 targetList;
    s32 ownUnitCount;
    s32 selectionType;
    u8 aiParam;

    targetList = gAiTargetList;
    ListCapturablePropertiesInRange_AiTargets((void *)targetList);
    if ((u32)gUnitStats[gSelectedUnit->type].minRange > 1U)
    {
        ownUnitCount = CountOwnUnitsByRole(4);
        aiParam = gAiParameters->attackerTargetCount;
        selectionType = 1;
    }
    else
    {
        ownUnitCount = CountOwnUnitsByRole(5);
        aiParam = gAiParameters->attackerTargetCount;
        selectionType = 2;
    }
    target.packed = (target.packed & 0xFFFF0000) | AI_TARGET_NONE;
    ((s32 (*)(s32, u8, s32, s32, void *))ChooseNearestPropertyTarget)(ownUnitCount, aiParam, selectionType,
                                                                      targetList, &target.target);
    if (target.target.x == AI_TARGET_NONE)
    {
        MoveToLanderPickupPoint();
    }
    MoveUnitTowardCell(&target.position);
    EndAiUnitDecision();
}

/*
 * Computer unit role 4: moves toward the nearest enemy unit it can damage well; if the enemy is
 * beyond the cells it can travel to, follows a distance map calculated from the enemy for unit
 * type 0x10 (an air unit).
 */
void MoveTowardEnemyWorthAttacking(void)
{
    u8 travelCostLimit;
    union AiTargetStorage target;
    s32 targetList;

    targetList = gAiTargetList;
    GetAiTravelCostLimit(&travelCostLimit);
    gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, travelCostLimit, 0);
    ExtendRangeByAttackRange();
    ListEnemyUnitsWorthAttacking((void *)targetList);
    target.packed = (target.packed & 0xFFFF0000) | AI_TARGET_NONE;
    TakeNearestListEntry((void *)targetList, &target.target);
    if (target.target.x == AI_TARGET_NONE)
    {
        MoveToLanderPickupPoint();
    }
    else if (gRangeMap[target.target.y][target.target.x] <= 0x79)
    {
        MoveUnitTowardCell(&target.position);
    }
    SetRangeMapBuffer((s32)gMap->distanceMap);
    ((s32 (*)(u16, u16, u16, u16, s32))gMovementRangeFunction)(target.target.x, target.target.y, 0x10, 0x78,
                                                               0);
    ((s32 (*)(void *))MoveUnitAlongDistanceMap)(&target.target);
    EndAiUnitDecision();
}

/*
 * Computer unit role 5: moves toward the nearest property of its own army that is marked in the
 * cell layer +0x376A (probably one to defend); without one, goes toward a capturable property as
 * in role 3.
 */
void MoveTowardMarkedOwnProperty(void)
{
    u8 travelCostLimit;
    union AiTargetStorage target;
    s32 targetList;

    targetList = gAiTargetList;
    GetAiTravelCostLimit(&travelCostLimit);
    gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, travelCostLimit, 0);
    ExtendRangeByAttackRange();
    ListOwnPropertiesNearCaptures((void *)targetList);
    target.packed = (target.packed & 0xFFFF0000) | AI_TARGET_NONE;
    TakeNearestListEntry((void *)targetList, &target.target);
    if (target.target.x == AI_TARGET_NONE)
    {
        MoveTowardCapturablePropertyInRange();
    }
    MoveUnitTowardCell(&target.position);
    EndAiUnitDecision();
}

/*
 * Computer unit role 6: moves toward a cell with good terrain defense in a map sector where enemy
 * strength is high, counting aircraft and ships only if the map has airports or ports.
 */
void MoveTowardStrongestEnemySector(void)
{
    u32 bestValue;
    u8 travelCostLimit;
    struct AiTargetPosition target;
    s32 row, column;
    u8 bestDefense;
    s32 sectorColumn, sectorRow;
    u32 value;
    s32 defense;

    bestValue = 1;
    bestDefense = 0;
    GetAiTravelCostLimit(&travelCostLimit);
    gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, travelCostLimit,
                           bestDefense);
    target.x = AI_TARGET_NONE;
    for (row = 0; row < gMap->height; row++)
    {
        for (column = 0; column < gMap->width; column++)
        {
            if (gRangeMap[row][column] < 0)
                continue;
            sectorColumn = column / 4;
            sectorRow = row / 4;
            value = gSectorInfluenceMap[sectorRow].sectors[sectorColumn].strengths[1][0]
                    + gSectorInfluenceMap[sectorRow].sectors[sectorColumn].strengths[1][1]
                    + gSectorInfluenceMap[sectorRow].sectors[sectorColumn].strengths[1][2];
            if (gMapPropertyKinds & 1)
                value += gSectorInfluenceMap[sectorRow].sectors[sectorColumn].strengths[1][3];
            if (gMapPropertyKinds & 2)
                value += gSectorInfluenceMap[sectorRow].sectors[sectorColumn].strengths[1][4];
            if (bestValue <= value)
            {
                bestValue = value;
                if (gUnitStats[gSelectedUnit->type].domain != DOMAIN_AIR)
                    defense = gTerrainDefense[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[row] + column])];
                else
                    defense = 0;
                if (bestDefense < defense)
                {
                    bestDefense = defense;
                    target = (struct AiTargetPosition){column, row};
                }
            }
        }
    }
    if (target.x == AI_TARGET_NONE)
        MoveToLanderPickupPoint();
    MoveUnitTowardCell((struct CellPosition *)&target);
    EndAiUnitDecision();
}

/*
 * Computer unit role 7: moves toward a cell within 5 movement points of the active player's own
 * HQ, preferring high terrain defense and a short distance to the HQ.
 */
void MoveToDefendHq(void)
{
    u8 travelCostLimit[4];
    struct AiTargetPosition target;
    s32 bestDefense;
    u8 minDistance;
    s32 i;
    s32 j;
    s32 defense;
    u8 hqX;
    u8 hqY;
    u8 type;

    bestDefense = 0;
    minDistance = 0xFF;
    if (!IsPlayerInGame(gActivePlayer) || !((s32 (*)(s32))HasPlayerHq)(gActivePlayer))
    {
        EndAiUnitDecision();
        return;
    }
    hqX = gPlayers[gActivePlayer].hqX;
    hqY = gPlayers[gActivePlayer].hqY;
    SetRangeMapBuffer((s32)gMap->distanceMap);
    gMovementRangeFunction(hqX, hqY, type, 5, bestDefense);
    if (gUnitStats[gSelectedUnit->type].domain == DOMAIN_AIR)
        type = 0;
    GetAiTravelCostLimit(travelCostLimit);
    SetRangeMapBuffer((s32)gMap->rangeMap);
    gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, travelCostLimit[0],
                           bestDefense);
    target.x = AI_TARGET_NONE;

    for (i = 0; i < gMap->height; i++)
    {
        for (j = 0; j < gMap->width; j++)
        {
            if (gRangeMap[i][j] < 0)
                continue;
            if (gMap->distanceMap[gMap->rowOffsets[i] + j] <= 0)
                continue;
            if (gUnitStats[gSelectedUnit->type].domain != DOMAIN_AIR)
                defense = gTerrainDefense[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[i] + j])];
            else
                defense = 0;
            if (bestDefense <= defense && minDistance > gMap->distanceMap[gMap->rowOffsets[i] + j])
            {
                bestDefense = defense;
                minDistance = gMap->distanceMap[gMap->rowOffsets[i] + j];
                target = (struct AiTargetPosition){j, i};
            }
        }
    }
    if (target.x == AI_TARGET_NONE)
        EndAiUnitDecision();
    MoveUnitTowardCell((struct CellPosition *)&target);
    EndAiUnitDecision();
}

/*
 * Calls the function for the selected unit's role (byte +0xB, 0 to 7); an invalid role is replaced
 * by 1.
 */
void RunAiUnitRole(void)
{
    if (gSelectedUnit->aiRole > 7)
    {
        gSelectedUnit->aiRole = 1;
    }
    gAiRoleFunctions[gSelectedUnit->aiRole]();
}

/*
 * For a ground unit with no target it can reach, asks for a Lander and boards one in reach, or
 * else moves to the shoal or port with the lowest combined distance for the unit and a Lander,
 * stopping next to it.
 */
void MoveToLanderPickupPoint(void)
{
    struct CellPosition pos;
    u8 bestCost;
    u8 *list;
    s32 x, y, offset, terrain;

    list = (u8 *)gAiTargetList;
    bestCost = NO_LANDING_SITE;
    if (!(gMapPropertyKinds & 2))
        EndAiUnitDecision();
    if (gIsLanderCargoType[gSelectedUnit->type - 1] == 0)
        EndAiUnitDecision();
    ((struct UnitTransportRequestView *)gSelectedUnit)->transportRequest = 3;
    TryBoardReachableTransport();
    if (ListAvailableLanders(list) == 0)
        EndAiUnitDecision();
    CalculateLanderCostToLandingSites(list);
    gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, AI_MAX_TRAVEL_COST, 0);
    pos.value.cell.x = AI_TARGET_NONE;
    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] < 0)
                continue;
            offset = gMap->rowOffsets[y] + x;
            terrain = TERRAIN_TYPE(gMap->terrain[offset]);
            if (terrain == TERRAIN_SHOAL || terrain == TERRAIN_PORT)
            {
                if (gMap->markedCells[offset] != NO_LANDING_SITE
                    && gRangeMap[y][x] + gMap->markedCells[offset] < bestCost)
                {
                    pos.value.cell.x = x;
                    pos.value.cell.y = y;
                    bestCost = gRangeMap[y][x] + gMap->markedCells[gMap->rowOffsets[y] + x];
                }
            }
        }
    }
    if (pos.value.cell.x == AI_TARGET_NONE)
        EndAiUnitDecision();
    if (gRangeMap[pos.value.cell.y][pos.value.cell.x] > GetMovementPointsLimitedByFuel(gSelectedUnit))
    {
        MoveUnitTowardCell(&pos);
    }
    else
    {
        CalculateUnitMovementRange(gSelectedUnit);
        if ((u8)FindFreeAdjacentCell(&pos) == 0)
            EndAiUnitDecision();
        ((s32 (*)(s16, s16, s32, s32, s32))OrderAiUnitAction)(pos.value.cell.x, pos.value.cell.y, 2, 0, 0);
    }
}

/*
 * Ends the decision for the selected unit by jumping back to the saved point; if it may not stay
 * on its current cell, first orders it to a suitable cell that is close and has good terrain
 * defense.
 */
void EndAiUnitDecision(void)
{
    s32 bestX = -1;
    s32 bestScore = 0;
    s32 bestY;
    s32 x, y, score, terrainDefense, distance, value;
    struct UnitStats *stats;

    if (CanAiUnitStopAtCell(gSelectedUnit->x, gSelectedUnit->y) == 0)
    {
        CalculateUnitMovementRange(gSelectedUnit);
        for (y = 0; y < gMap->height; y++)
        {
            for (x = 0; x < gMap->width; x++)
            {
                if (gRangeMap[y][x] < 0)
                    continue;
                value = gRangeMap[y][x];
                stats = &gUnitStats[gSelectedUnit->type];
                if (stats->domain != DOMAIN_AIR)
                {
                    terrainDefense = gTerrainDefense[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])];
                    distance = value - 20;
                    score = terrainDefense - distance;
                }
                else
                {
                    score = 20 - value;
                }
                if (score > bestScore && CanAiUnitStopAtCell((s16)x, (s16)y) != 0)
                {
                    bestX = x;
                    bestY = y;
                    bestScore = score;
                }
            }
        }
        if (bestX != -1)
            ((s32 (*)(s16, s16, s32, s32, s32))OrderAiUnitAction)((s16)bestX, (s16)bestY, AI_ACTION_MOVE, 0,
                                                                  0);
    }
    j_longjmp(&gAiDecisionJumpBuffer, 1);
}

/*
 * If enemies threaten the selected unit's cell, moves it to the nearest reachable cell that is not
 * threatened, or, if there is none and it is not retreating for supply or repair, to the reachable
 * cell with the best terrain defense.
 */
void MoveUnitOutOfThreat(void)
{
    s32 best;
    s32 bestDefense;
    s32 bestX;
    s32 bestY;
    s32 y;
    s32 x;
    s32 defense;

    best = 0x7FFF;
    bestX = -1;
    bestDefense = 0;
    BuildThreatMap();

    if (!(gUnitStats[gSelectedUnit->type].threatClassMask
          & gMap->threatMasks[gMap->rowOffsets[gSelectedUnit->y] + gSelectedUnit->x]))
        return;

    CalculateUnitMovementRange(gSelectedUnit);

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] < 0)
                continue;
            if (gUnitStats[gSelectedUnit->type].threatClassMask & gMap->threatMasks[gMap->rowOffsets[y] + x])
                continue;
            if (gRangeMap[y][x] > best)
                continue;
            if (CanAiUnitStopAtCell(x, y) == 0)
                continue;
            best = gRangeMap[y][x];
            bestX = x;
            bestY = y;
        }
    }

    if (bestX != -1)
        ((s32 (*)(s16, s16, s32, s32, s32))OrderAiUnitAction)(bestX, bestY, AI_ACTION_MOVE, 0, 0);

    if (gAiDecisionFlags & AI_DECISION_RETREATING)
        return;

    bestX = -1;
    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] < 0)
                continue;
            if (gUnitStats[gSelectedUnit->type].domain != DOMAIN_AIR)
                defense = gTerrainDefense[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])];
            else
                defense = 0;
            if (defense < bestDefense)
                continue;
            if (CanAiUnitStopAtCell(x, y) == 0)
                continue;
            bestDefense = defense;
            bestX = x;
            bestY = y;
        }
    }
    if (bestX != -1)
        ((s32 (*)(s16, s16, s32, s32, s32))OrderAiUnitAction)(bestX, bestY, AI_ACTION_MOVE, 0, 0);
}

/*
 * If a suitable transport is in reach, orders the selected unit to load into it, clears its
 * transport request and adds 1 to the transport's boarding state.
 */
void TryBoardReachableTransport(void)
{
    struct AiTargetPosition pos;
    struct Unit *p;

    pos.x = AI_TARGET_NONE;
    CalculateUnitMovementRange(gSelectedUnit);
    FindReachableTransport(((struct UnitTransportRequestView *)gSelectedUnit)->transportRequest, &pos);
    if (pos.x != AI_TARGET_NONE)
    {
        ((struct UnitTransportRequestView *)gSelectedUnit)->transportRequest = 0;
        p = &gUnits[gMap->units[gMap->rowOffsets[pos.y] + pos.x]];
        ((struct UnitTransportRequestView *)p)->transportState++;
        ((s32 (*)(s16, s16, s32, u8, s32))OrderAiUnitAction)(pos.x, pos.y, AI_ACTION_BOARD, 0, 0);
    }
}

/*
 * Finds a reachable APC, Transport Copter or Lander of the army that can carry the selected unit
 * and still has room, and writes its x, y to out; Landers count only if the unit asked for one,
 * and the first argument is not used.
 */
void FindReachableTransport(u8 a, struct AiTargetPosition *out)
{
    int i;
    struct Unit *unit;
    struct TransportRules *entry;

    for (i = gActiveArmyUnitBase; i < gActiveArmyUnitBase + 0x40; i++)
    {
        unit = &gUnits[i];
        if (unit->type == 0)
            continue;
        if (unit->flags == UNIT_FLAG_CARRIED)
            continue;
        if (gRangeMap[unit->y][unit->x] < 0)
            continue;
        entry = *(struct TransportRules **)((u8 *)&gUnitTransportData + (unit->type * 0x70));
        entry = ((struct TransportRulesEntry *)&gUnitTransportData)[unit->type].rules;
        if (entry->canCarryType[gSelectedUnit->type] == 0)
            continue;
        if (entry->canUnloadOnTerrain[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[unit->y] + unit->x])] == 0)
            continue;
        switch (unit->type)
        {
        case UNIT_APC:
        case UNIT_TRANSPORT_COPTER:
            if (unit->aiReservedPlaces == 0 && unit->cargo[0] == 0)
                goto found;
            unit->aiReservedPlaces = 1;
            break;
        case UNIT_LANDER:
            if (((struct UnitTransportRequestView *)gSelectedUnit)->transportRequest == 3)
            {
                if (unit->aiReservedPlaces != 2 && unit->cargo[1] == 0)
                    goto found;
                unit->aiReservedPlaces = 2;
            }
            break;
        }
    }
    return;

found:
    out->x = unit->x;
    out->y = unit->y;
}
