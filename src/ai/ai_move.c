/*
 * Moves of the computer player: where a transport can unload, which HQ or terrain to go to, and how the
 * selected unit walks toward its target without ending its turn on a bad cell. The last functions decide
 * what the empty and loaded transports do.
 */

#include "unit.h"
#include "co.h"
#include "turn.h"
#include "editor.h"
#include "ai.h"

/* Value of the selected unit, 0 to 99, compared with the percentages of its type */
#define SELECTED_UNIT_ROLL ((u8)(gSelectedUnit->aiRoll % 100u))

#define NO_CELL            9999   /* x of a target position when nothing was found */
#define NO_COST            0x7FFF /* higher than any movement cost */
#define MAX_TRAVEL_COST    0x78
#define EXTENDED_CELL_COST 0x79 /* marks the cells added around a movement range */

#define AIR_UNIT_TYPE 16 /* a flying unit, to measure distances over any terrain */

#define MAP_HAS_PORTS 2 /* bit of gMapPropertyKinds */

#define ACTION_MOVE              2
#define TRANSPORT_REQUEST_LANDER 3

/* The byte of struct Unit used when a unit looks for a transport, with the widths needed here */
struct TransportRequestUnit
{
    u8 filler00[9];
    u8 unk09Bit0 : 3;
    u8 transportRequest : 3;
    u8 unk09Bit6 : 2;
};

/* Shared functions, with the parameter types that the callers of this file need */
typedef s32 (*MovementRangeFunction)(u16 x, u16 y, u8 unitType, s32 maxCost, s32 arg4);
typedef void (*OrderActionFunction)(s16 x, s16 y, s32 action, s32 arg3, s32 arg4);
typedef u8 (*CellTestFunction)(s16 x, s16 y);

/*
 * If the selected transport may unload on the terrain at (x, y), finds a free cell next to it that the
 * transport can reach and unload from. Returns 0, or -1 if there is none.
 */
s32 FindUnloadingCellNextTo(s32 x, s32 y, struct AiTargetPosition *out)
{
    s32 cell;
    s32 terrain;
    s32 type;
    s32 noCell;
    struct TransportRules *rules;

    type = gSelectedUnit->type;
    rules = gUnitStats[type].transportRules;
    cell = gMap->rowOffsets[y] + x;
    terrain = TERRAIN_TYPE(gMap->terrain[cell]);
    if (rules->canUnloadOnTerrain[terrain] != 0)
    {
        noCell = NO_CELL;
        out->x = noCell;
        ConsiderUnloadingCell(x - 1, y, out);
        ConsiderUnloadingCell(x + 1, y, out);
        ConsiderUnloadingCell(x, y - 1, out);
        ConsiderUnloadingCell(x, y + 1, out);
        if (out->x == noCell)
            return -1;
        return 0;
    }
    return -1;
}

/*
 * Writes the cell (x, y) to out if it is free, within the movement range of the selected transport, and
 * of a terrain where it may unload.
 */
void ConsiderUnloadingCell(s32 x, s32 y, struct AiTargetPosition *out)
{
    struct MapData *map;
    struct TransportRules *rules;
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
    if (map->units[cell] != gSelectedUnitId && map->units[cell] != 0)
        return;
    if (gRangeMap[y][x] < 0)
        return;
    if (gRangeMap[y][x] == EXTENDED_CELL_COST)
        return;

    rules = gUnitStats[gSelectedUnit->type].transportRules;
    if (rules->canUnloadOnTerrain[TERRAIN_TYPE(map->terrain[cell])] == 0)
        return;

    out->x = x;
    out->y = y;
}

/*
 * Gives the highest movement cost the selected unit should travel. On maps with ports, ground units are
 * limited to a number of turns of movement set by the parameters of the computer player.
 */
void GetAiTravelCostLimit(u8 *limit)
{
    u32 cost;

    *limit = MAX_TRAVEL_COST;
    if (gMapPropertyKinds & MAP_HAS_PORTS)
    {
        if (gUnitStats[gSelectedUnit->type].domain == DOMAIN_GROUND)
        {
            cost = gAiParameters->maxTravelTurns * gUnitStats[gSelectedUnit->type].movementPoints;
            *limit = cost;
            if ((u8)cost > MAX_TRAVEL_COST)
                *limit = MAX_TRAVEL_COST;
        }
    }
}

/* Finds the enemy HQ with the lowest cost in the range map. Returns 0, or -1 if none can be reached. */
s32 FindNearestEnemyHq(struct AiTargetPosition *out)
{
    s16 bestCost = NO_COST;

    if (gPlayers[gActivePlayer].enemyMask & 1)
        ConsiderPlayerHq(1, &bestCost, out);
    if (gPlayers[gActivePlayer].enemyMask & 2)
        ConsiderPlayerHq(2, &bestCost, out);
    if (gPlayers[gActivePlayer].enemyMask & 4)
        ConsiderPlayerHq(3, &bestCost, out);
    if (gPlayers[gActivePlayer].enemyMask & 8)
        ConsiderPlayerHq(4, &bestCost, out);
    if (bestCost != NO_COST)
        return 0;
    return -1;
}

/*
 * If the player is in the game and has an HQ that costs less to reach than bestCost, stores its cost and
 * its position.
 */
void ConsiderPlayerHq(u8 playerNumber, s16 *bestCost, struct AiTargetPosition *out)
{
    struct Player *player = &gPlayers[playerNumber];

    if (IsPlayerInGame(playerNumber) && HasPlayerHq(playerNumber))
    {
        if (gRangeMap[player->hqY][player->hqX] >= 0 && gRangeMap[player->hqY][player->hqX] < *bestCost)
        {
            *bestCost = gRangeMap[player->hqY][player->hqX];
            out->x = player->hqX;
            out->y = player->hqY;
        }
    }
}

/*
 * Moves the selected unit toward the nearest port, or cell of sea or shoal, at
 * most 7 cells away from a position, whatever lies between. Ends the decision if there is none.
 */
void MoveUnitToShoalOrPortNear(struct AiTargetPosition *position)
{
    struct AiTargetPosition target;
    s32 x, y;
    s32 bestCost = MAX_TRAVEL_COST;

    target.x = NO_CELL;
    ((MovementRangeFunction)gMovementRangeFunction)(position->x, position->y, AIR_UNIT_TYPE, 7, 0);
    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] >= 0 && gRangeMap[y][x] < bestCost)
            {
                switch (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]))
                {
                case TERRAIN_SEA:
                case TERRAIN_PORT:
                case TERRAIN_SHOAL:
                    bestCost = gRangeMap[y][x];
                    target.x = x;
                    target.y = y;
                    break;
                }
            }
        }
    }
    if (target.x != NO_CELL)
        MoveUnitTowardCell(&target);
    else
        EndAiUnitDecision();
}

/*
 * Orders the selected unit to move to the cell of its range that is nearest to the target and where it may
 * stop, avoiding the cells under threat if it is cautious, then ends its decision.
 */
void MoveUnitTowardCell(struct AiTargetPosition *target)
{
    s16 bestDistance;
    s16 bestX, bestY;
    u8 avoidedThreats;
    s16 y, x;

    avoidedThreats = 0;
    SetRangeMapBuffer((s32)gMap->distanceMap);
    ((MovementRangeFunction)gMovementRangeFunction)(target->x, target->y, gSelectedUnit->type,
                                                    MAX_TRAVEL_COST, avoidedThreats);
    if (gAiUnitParameters->cautionPercent >= SELECTED_UNIT_ROLL)
    {
        BuildThreatMap();
        avoidedThreats = gUnitStats[gSelectedUnit->type].threatClassMask;
    }
    SetRangeMapBuffer((s32)gMap->rangeMap);
    CalculateUnitMovementRange(gSelectedUnit);
    /* A unit that is always cautious may step back to be safe, the others never do. */
    if (gAiUnitParameters->cautionPercent == 100)
        bestDistance = NO_COST;
    else
        bestDistance = gMap->distanceMap[gMap->rowOffsets[gSelectedUnit->y] + gSelectedUnit->x];
    bestX = -1;
    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] < 0)
                continue;
            /* Unsigned, so that the negative "out of reach" counts as very far. */
            if ((u8)gMap->distanceMap[gMap->rowOffsets[y] + x] > bestDistance)
                continue;
            if (avoidedThreats & gMap->threatMasks[gMap->rowOffsets[y] + x])
                continue;
            if (!CanAiUnitStopAtCell(x, y))
                continue;
            /* Ports are left to the ships. */
            if (gUnitStats[gSelectedUnit->type].domain != DOMAIN_SEA
                && TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]) == TERRAIN_PORT)
                continue;
            bestDistance = gMap->distanceMap[gMap->rowOffsets[y] + x];
            bestX = x;
            bestY = y;
        }
    }
    if (bestX >= 0)
        ((OrderActionFunction)OrderAiUnitAction)(bestX, bestY, ACTION_MOVE, 0, 0);
    if (gAiDecisionFlags & 2)
    {
        if (gAiUnitParameters->cautionPercent > SELECTED_UNIT_ROLL)
            MoveUnitOutOfThreat();
        EndAiUnitDecision();
    }
    EndAiUnitDecision();
}

/*
 * Like MoveUnitTowardCell, but follows the distance map already calculated by the caller instead of going
 * to a target cell, and never stops on a port.
 */
void MoveUnitAlongDistanceMap(void)
{
    s16 y;
    s16 x;
    s16 bestDistance;
    s16 bestX;
    s16 bestY;
    s32 avoidedThreats;

    avoidedThreats = 0;
    if (gAiUnitParameters->cautionPercent >= SELECTED_UNIT_ROLL)
    {
        BuildThreatMap();
        avoidedThreats = gUnitStats[gSelectedUnit->type].threatClassMask;
    }
    SetRangeMapBuffer((s32)gMap->rangeMap);
    CalculateUnitMovementRange(gSelectedUnit);
    bestDistance = gMap->distanceMap[gMap->rowOffsets[gSelectedUnit->y] + gSelectedUnit->x];
    bestX = -1;
    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] < 0)
                continue;
            /* Unsigned, so that the negative "out of reach" counts as very far. */
            if ((u8)gMap->distanceMap[gMap->rowOffsets[y] + x] > bestDistance)
                continue;
            if (avoidedThreats & gMap->threatMasks[gMap->rowOffsets[y] + x])
                continue;
            if (!CanAiUnitStopAtCell(x, y))
                continue;
            if (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]) == TERRAIN_PORT)
                continue;
            bestDistance = gMap->distanceMap[gMap->rowOffsets[y] + x];
            bestX = x;
            bestY = y;
        }
    }
    if (bestX >= 0)
        ((OrderActionFunction)OrderAiUnitAction)(bestX, bestY, ACTION_MOVE, 0, 0);
    if (gAiDecisionFlags & 2)
    {
        if (gAiUnitParameters->cautionPercent > SELECTED_UNIT_ROLL)
            MoveUnitOutOfThreat();
        EndAiUnitDecision();
    }
    EndAiUnitDecision();
}

/*
 * Tells whether the selected unit may end its move at (x, y). The cell must be free. Neutral properties are
 * refused, those of other players are left to foot soldiers unless they are near an enemy HQ, and those of
 * its own player that must stay clear are only accepted in special cases.
 */
u8 CanAiUnitStopAtCell(s16 x, s16 y)
{
    if (gMap->units[gMap->rowOffsets[y] + x] != gSelectedUnitId && gMap->units[gMap->rowOffsets[y] + x] != 0)
        return FALSE;
    if (!gIsPropertyTerrain[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])])
        return TRUE;
    if (TERRAIN_OWNER(gMap->terrain[gMap->rowOffsets[y] + x]) != gActivePlayerOwnerBits)
    {
        if (TERRAIN_OWNER(gMap->terrain[gMap->rowOffsets[y] + x]) == 0)
            return FALSE;
        if (gSelectedUnit->type <= UNIT_MECH)
            return TRUE;
        if (((CellTestFunction)IsCellNearEnemyHq)(x, y) == TRUE)
            return TRUE;
        return FALSE;
    }
    if (gKeepClearPropertyKinds[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])] == 0
        || gKeepClearPropertyKinds[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])]
               == gAllowedStopPropertyKind
        || (gAiDecisionFlags & 2))
        return TRUE;
    return FALSE;
}

/*
 * Moves the selected empty transport toward a cell where it can pick up a foot soldier (search mode 0). If
 * there is none, it may leave a threatened cell or try to attack, then its decision ends.
 */
void MoveTransportToPickupOrAttack(void)
{
    struct AiTargetPosition target;

    SetRangeMapBuffer((s32)gMap->distanceMap);
    gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, MAX_TRAVEL_COST, -1);
    ExtendRangeByOneCell(EXTENDED_CELL_COST);
    target.x = NO_CELL;
    FindFootSoldierPickupCell(0, &target);
    if (target.x != NO_CELL)
    {
        MoveUnitTowardCell(&target);
    }
    else
    {
        if (gAiUnitParameters->cautionPercent > SELECTED_UNIT_ROLL)
            MoveUnitOutOfThreat();
        if (gAiUnitParameters->attackPercent > SELECTED_UNIT_ROLL || (u16)IsCoPowerActive(gActivePlayer))
            TryAttackBestTarget();
    }
    EndAiUnitDecision();
}

/*
 * Moves the selected empty transport toward a cell where it can pick up a foot soldier (search mode 1). If
 * there is none, it may leave a threatened cell, or goes to the nearest loading cell.
 */
void MoveTransportToPickupOrLoadingCell(void)
{
    struct AiTargetPosition target;

    SetRangeMapBuffer((s32)gMap->distanceMap);
    gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, MAX_TRAVEL_COST, 0);
    ExtendRangeByOneCell(EXTENDED_CELL_COST);
    target.x = NO_CELL;
    FindFootSoldierPickupCell(1, &target);
    if (target.x != NO_CELL)
        MoveUnitTowardCell(&target);
    else if (gAiUnitParameters->cautionPercent > SELECTED_UNIT_ROLL)
        MoveUnitOutOfThreat();
    MoveTransportToNearestLoadingCell();
}

/*
 * Tries to unload the selected transport, or else moves it toward the nearest property to capture. If there
 * is none and the map has ports but no airports, asks for a Lander and goes to board it.
 */
void MoveLoadedTransportTowardProperty(void)
{
    struct AiTargetPosition target;
    s32 unitCount;
    s32 targetList = gAiTargetList;

    TryUnloadTransport();
    SetRangeMapBuffer((s32)gMap->rangeMap);
    gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, MAX_TRAVEL_COST, 0);
    ListCapturablePropertiesInRange_AiTargets((void *)targetList);
    unitCount = CountOwnUnitsByRole(1);
    target.x = NO_CELL;
    ChooseNearestPropertyTarget(unitCount, gAiParameters->transportTargetCount, 0, targetList, &target.x);
    if (target.x != NO_CELL)
    {
        MoveUnitTowardCell(&target);
    }
    else if (gMapPropertyKinds == MAP_HAS_PORTS)
    {
        ((struct TransportRequestUnit *)gSelectedUnit)->transportRequest = TRANSPORT_REQUEST_LANDER;
        TryBoardReachableTransport();
        MoveToLanderPickupPoint();
    }
    EndAiUnitDecision();
}
