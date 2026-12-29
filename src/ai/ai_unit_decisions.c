/*
 * AI unit decisions: taking the next unit from the computer player's queue, ordering its action
 * and sending the pending action to the other consoles in link play.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "versus.h"
#include "link.h"
#include "ai.h"

enum
{
    AI_ACTION_MOVE = 2,
    AI_ACTION_CAPTURE = 3,
    AI_ACTION_ATTACK = 4,
    AI_ACTION_SUPPLY = 5,
    AI_ACTION_UNLOAD = 7,
    AI_ACTION_JOIN = 9,
    AI_ACTION_DIVE = 0xA,
    AI_ACTION_SURFACE = 0xB
};

enum
{
    AI_SITE_BASE = 2,
    AI_SITE_AIRPORT = 4,
    AI_SITE_PORT = 6
};

/* Values of gAiState set here */
enum
{
    AI_STATE_QUEUE_END = 1,
    AI_STATE_ACTION_ORDERED = 3
};

/* Values of transportRequest in struct AiUnitView */
enum
{
    TRANSPORT_REQUEST_NONE = 0,
    TRANSPORT_REQUEST_APC = 1,
    TRANSPORT_REQUEST_COPTER = 2
};

#define LINK_ACTION_USE_CO_POWER 0xE
#define NO_TARGET_CELL           0x270F
#define MAP_HAS_AIRPORT          1 /* bit of gMapPropertyKinds */

#define UNIT_FLAG_AI_SELECTED 0x04 /* unit whose action is being decided */
#define UNIT_ARMY_MASK        0xC0 /* parts of a unit number */
#define UNIT_INDEX_MASK       0x3F

#define OUT_OF_REACH        0xFF /* in the range map */
#define UNLIMITED_MOVEMENT  0x78
#define ADJACENT_CELL_COST  0x79 /* given to the cells added around the range */
#define MAX_JOINED_HP       120
#define HOLD_ENEMY_DISTANCE 3 /* movement points of an Infantry */
#define DIVE_ENEMY_DISTANCE 6 /* cells */

/* Queue entry of a phase that decides something without selecting a unit */
#define AI_QUEUE_NO_UNIT 0x40

/* Entry of the queue now processed; the volatile reads are needed to match */
#define CURRENT_QUEUE_ENTRY (*(vu8 *)gAiUnitQueuePosition)

/* Position of a cell, written as two halves of one word (needed to match) or read as usual. */
union PackedCell
{
    struct
    {
        u32 x : 16;
        u32 y : 16;
    } packed;
    struct AiTargetPosition position;
    struct CellPosition cell;
};

/* struct Unit with its HP read as a byte and the real widths of the AI fields. */
struct AiUnitView
{
    u8 type, flags, x, y;
    u8 hp : 7;
    u8 bit7 : 1;
    u8 filler05[4];
    u8 supplyNeed : 3;
    u8 transportRequest : 3;
    u8 reservedPlaces : 2;
    u8 aiRoll, unk0B;
};

/* Other parameter widths under which these functions are called; needed to match. */
typedef void OrderActionFunc(s16 x, s16 y, s32 actionCode, u8 parameter1, s32 parameter2);
typedef s32 MovementRangeFunc(s32 x, s32 y, u8 unitType, s32 movementPoints, s32 option);

typedef void LongjmpFunc(void *, s32);
extern volatile LongjmpFunc j_longjmp;

/* The AI decision flags byte, read as bit fields (the header declares it as a plain byte). */
struct AiDecisionFlags
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 rest : 6;
};

/*
 * Takes the next unit of the computer player's list, selects it, tries a retreat for supply or
 * repair, then runs the decision function of the current phase. The AI state then tells whether an
 * action was ordered or the end of the list was reached.
 */
void DecideNextAiUnitAction(void)
{
    struct Unit *unit;

    if (*(vu8 *)&gLinkMessageAwaitingAck != 0)
        return;

    if (CURRENT_QUEUE_ENTRY == 0)
    {
        gAiState = AI_STATE_QUEUE_END;
        return;
    }

    if (CURRENT_QUEUE_ENTRY != AI_QUEUE_NO_UNIT)
    {
        gSelectedUnitId = CURRENT_QUEUE_ENTRY;
        gSelectedUnit = unit = &gUnits[gSelectedUnitId];
        gAiUnitParameters = &gAiParameters->data.unitTypes[unit->type - 1];

        if ((unit->flags & UNIT_FLAG_ACTED) || unit->type == 0)
        {
            gAiUnitQueuePosition++;
            return;
        }

        gMoveOrigin.value.cell.x = unit->x;
        gMoveOrigin.value.cell.y = unit->y;

        ((struct AiDecisionFlags *)&gAiDecisionFlags)->bit0 = 0;
        ((struct AiDecisionFlags *)&gAiDecisionFlags)->bit1 = 0;

        gPendingAction.actionCode = 0;
        gPendingAction.isOrdered = 0;
        gPendingAction.parameter1 = 0;
        gPendingAction.parameter2 = 0;

        gMap->units[gMap->rowOffsets[unit->y] + unit->x] = 0;

        gSelectedUnit->flags |= UNIT_FLAG_AI_SELECTED;
        gSelectedUnit->aiRoll = GetRandomNumber() % 100;
        SetAllowedStopPropertyKind();
    }
    else
    {
        gPendingAction.isOrdered = FALSE;
    }

    /* The decision functions come back here with j_longjmp as soon as the decision is made. */
    if (j_setjmp(gAiDecisionJumpBuffer) == 0)
    {
        if (CURRENT_QUEUE_ENTRY != AI_QUEUE_NO_UNIT)
            TryRetreatForSupplyOrRepair();

        ((struct AiDecisionFlags *)&gAiDecisionFlags)->bit1 = 0;
        ((void (*)(void))gAiDecisionFunction)();
    }

    if (!gPendingAction.isOrdered)
    {
        /* The local copies and the two identical assignments are needed to match. */
        vu8 **queuePosition = (vu8 **)&gAiUnitQueuePosition;
        struct Unit *selectedUnit;

        if (**queuePosition != AI_QUEUE_NO_UNIT)
        {
            struct MapData *map = gMap;
            struct Unit **selection = &gSelectedUnit;
            struct Unit *restoredUnit = *selection;

            selection = NULL; /* needed to match */
            map->units[map->rowOffsets[restoredUnit->y] + restoredUnit->x] = gSelectedUnitId;
            selectedUnit = gSelectedUnit;
        }
        else
        {
            selectedUnit = gSelectedUnit;
        }
        selectedUnit->flags &= ~UNIT_FLAG_AI_SELECTED;
        (*queuePosition)++;
        return;
    }

    gAiUnitQueuePosition++;
    gAiState = AI_STATE_ACTION_ORDERED;
}

/*
 * Copies the computer player's pending action (code, unit, positions, parameters, random state,
 * packed path and remaining fuel) into the link action message and queues it for the other
 * consoles.
 */
void SendLinkPendingAction(void)
{
    s32 i;

    gLinkActionMessage.code = gPendingAction.actionCode;
    gLinkActionMessage.destinationX = gPendingAction.destinationX;
    gLinkActionMessage.destinationY = gPendingAction.destinationY;
    gLinkActionMessage.originX = gPendingAction.originX;
    gLinkActionMessage.originY = gPendingAction.originY;
    gLinkActionMessage.unitNumber = gPendingAction.unitNumber;
    gLinkActionMessage.randomState = (s32)gPendingAction.randomState;
    gLinkActionMessage.parameter1 = gPendingAction.parameter1;
    gLinkActionMessage.parameter2 = gPendingAction.parameter2;
    gLinkActionMessage.fuel = gPendingAction.fuel;
    i = 0;
    do
    {
        gLinkActionMessage.pathOrWeather[i] = gPendingAction.packedPath[i];
        i++;
    } while (i <= 5);
    QueueLinkMessage((u8 *)&gLinkActionMessage);
}

/*
 * Records the action chosen for the selected unit (destination, action code and two parameters)
 * with its movement path, sends it over the link if needed, and ends the decision by jumping
 * back. A Submarine ordered to move dives near enemies or surfaces when already dived.
 */
void OrderAiUnitAction(u16 x, u16 y, u8 actionCode, u8 parameter1, u8 parameter2)
{
    s32 enemyCount;
    s32 row;
    s32 column;
    s16 destinationX;
    s16 destinationY;

    enemyCount = 0;
    if (gSelectedUnit->type == UNIT_SUBMARINE && actionCode == AI_ACTION_MOVE)
    {
        FillRangeMap(OUT_OF_REACH);
        FillRangeDiamond(x, y, DIVE_ENEMY_DISTANCE, 0);
        for (row = 0; row < gMap->height; row++)
        {
            for (column = 0; column < gMap->width; column++)
            {
                if (gRangeMap[row][column] < 0)
                    continue;
                if (gMap->units[gMap->rowOffsets[row] + column] == 0)
                    continue;
                if (AreUnitsAllied(gSelectedUnitId, gMap->units[gMap->rowOffsets[row] + column]) != 0)
                    continue;
                enemyCount++;
            }
        }
        if (enemyCount != 0 && !(gSelectedUnit->flags & UNIT_FLAG_DIVED))
            actionCode = AI_ACTION_DIVE;
        else if (gSelectedUnit->flags & UNIT_FLAG_DIVED)
            actionCode = AI_ACTION_SURFACE;
    }
    CalculateUnitMovementRange(gSelectedUnit);
    destinationX = x;
    destinationY = y;
    BuildMovementPath(destinationX, destinationY, gMoveDirections);
    PackMoveDirections(gMoveDirections, &gPendingActionPath);
    /* A move to the cell where the unit already is needs no action. */
    if (gSelectedUnit->x == destinationX && gSelectedUnit->y == destinationY && actionCode == AI_ACTION_MOVE)
        j_longjmp(gAiDecisionJumpBuffer, 1);
    gPendingAction.unitNumber = gSelectedUnitId;
    gPendingAction.randomState = (u32)gRandomState;
    gPendingAction.originX = gMoveOrigin.value.cell.x;
    gPendingAction.originY = gMoveOrigin.value.cell.y;
    gPendingAction.destinationX = x;
    gPendingAction.destinationY = y;
    gPendingAction.actionCode = actionCode;
    gPendingAction.parameter1 = parameter1;
    gPendingAction.parameter2 = parameter2;
    gPendingAction.fuel = gSelectedUnit->fuel - gMovementPathCost;
    gPendingAction.isOrdered = TRUE;
    if (gGameState.linkPlay)
        SendLinkPendingAction();
    j_longjmp(gAiDecisionJumpBuffer, 1);
}

/*
 * Orders the selected unit to capture the property it stands on, or else the free capturable
 * property in reach with the highest movement cost, plus a bonus for an HQ or a production
 * property; returns if there is none.
 */
void TryCaptureProperty(void)
{
    s32 bestX;
    s32 bestY;
    s32 bestScore;
    s32 y;
    s32 x;
    s32 score;

    bestX = -1;
    bestScore = 0;
    TryHoldPropertyAgainstInfantry();
    if (IsCapturablePropertyAt(gSelectedUnit->x, gSelectedUnit->y) == 1)
        OrderAiUnitAction(gSelectedUnit->x, gSelectedUnit->y, AI_ACTION_CAPTURE, 0, 0);
    CalculateUnitMovementRange(gSelectedUnit);

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] < 0)
                continue;
            if (IsCapturablePropertyAt(x, y) != 1)
                continue;
            if (gMap->units[gMap->rowOffsets[y] + x] != 0)
                continue;

            if (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]) == TERRAIN_HQ)
            {
                score = gRangeMap[y][x] + 8;
                if (score > bestScore)
                {
                    bestX = x;
                    bestY = y;
                    bestScore = score;
                    continue;
                }
            }

            if (gTerrainProductionSiteKinds[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])] != 0)
            {
                score = gRangeMap[y][x] + 4;
                if (score > bestScore)
                {
                    bestX = x;
                    bestY = y;
                    bestScore = score;
                    continue;
                }
            }

            score = gRangeMap[y][x];
            if (score > bestScore)
            {
                bestX = x;
                bestY = y;
                bestScore = score;
            }
        }
    }

    if (bestX != -1)
        ((OrderActionFunc *)OrderAiUnitAction)(bestX, bestY, AI_ACTION_CAPTURE, 0, 0);
}

/*
 * Finds the own unit in reach most in need of supply, clears its need code and orders the selected
 * unit to move next to it and supply; returns if there is none.
 */
void TrySupplyUnitInReach(void)
{
    s32 unitNumber;
    union PackedCell destination;
    struct Unit *unit;

    CalculateUnitMovementRange(gSelectedUnit);
    ExtendRangeByOneCell(ADJACENT_CELL_COST);
    FindUnitMostInNeedOfSupply(&unitNumber);
    if (unitNumber != -1)
    {
        destination.packed.x = NO_TARGET_CELL;
        FindBestCellNextToUnit(unitNumber, &destination.position);
        if (destination.position.x != NO_TARGET_CELL)
        {
            unit = &gUnits[unitNumber];
            ((struct AiUnitView *)unit)->supplyNeed = 0;
            ((OrderActionFunc *)OrderAiUnitAction)(destination.position.x, destination.position.y,
                                                   AI_ACTION_SUPPLY, unitNumber, 0);
        }
    }
}

/*
 * Holds a threatened property if needed, then tries to attack the best target if the unit's random
 * number is below its attack percentage or if the CO Power is active.
 */
void TryAttackByChance(void)
{
    TryHoldPropertyAgainstInfantry();
    if (gAiUnitParameters->attackPercent > (u8)(gSelectedUnit->aiRoll % 100)
        || (u16)IsCoPowerActive(gActivePlayer) != 0)
    {
        TryAttackBestTarget();
    }
}

/*
 * Holds a threatened property if needed, otherwise attacks the best target, otherwise acts
 * according to the unit's assigned role.
 */
void AttackOrRunAiUnitRole(void)
{
    TryHoldPropertyAgainstInfantry();
    TryAttackBestTarget();
    RunAiUnitRole();
}

/*
 * Decision function of a phase without units: resets the counters of how many computer units have
 * chosen each own unit. The parameters are not used.
 */
void RunAiClearTargetCounts(void *unused1, void *unused2)
{
    ClearAiUnitTargetCounts();
}

/*
 * If the active player's power meter is full and the condition function of its CO agrees, uses the
 * CO Power and sends the action over the link if needed.
 */
void DecideCoPowerUse(void)
{
    u8 (*shouldUsePower)(void);

    if ((u8)IsCoPowerReady(gActivePlayer) != 0)
    {
        shouldUsePower = (u8 (*)(void))gCoData[gPlayers[gActivePlayer].co].shouldUseCoPower;
        if (shouldUsePower != NULL && shouldUsePower() == 1)
        {
            if (gGameState.linkPlay)
                SendLinkUnitAction(LINK_ACTION_USE_CO_POWER, 0, (u8)gActivePlayer, 0);
            UseCoPower(gActivePlayer);
        }
    }
}

/*
 * For a selected transport without cargo, runs the movement decision for an APC or a Transport
 * Copter.
 */
void DecideEmptyTransportAction(void)
{
    if (gSelectedUnit->aiReservedPlaces == 0)
    {
        switch (gSelectedUnit->type)
        {
        case UNIT_APC:
            MoveTransportToPickupOrAttack();
            return;
        case UNIT_TRANSPORT_COPTER:
            MoveTransportToPickupOrLoadingCell();
            break;
        }
    }
}

/*
 * For a loaded APC or Transport Copter, orders it to move and unload its cargo on a free property
 * that can be captured, or else on the free cell in reach with the highest value of the capture
 * opportunities layer; returns if neither exists.
 */
void TryUnloadTransport(void)
{
    s32 y, x, dropX;
    struct AiTargetPosition stop;
    s32 dropY;
    s32 best;
    s32 stopX;
    s32 stopY;
    u8 direction; /* from the transport to the unloading cell: 1 = up, 2 = right, 3 = down, 4 = left */

    best = 0;
    stopX = -1;

    if (gSelectedUnit->aiReservedPlaces == 0)
        return;
    if (gSelectedUnit->type != UNIT_APC && gSelectedUnit->type != UNIT_TRANSPORT_COPTER)
        return;

    CalculateUnitMovementRange(gSelectedUnit);
    ExtendRangeByOneCell(ADJACENT_CELL_COST);

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] < 0)
                continue;
            if (IsCapturablePropertyAt(x, y) != 1)
                continue;
            if (gMap->units[gMap->rowOffsets[y] + x] != 0)
                continue;
            if (gRangeMap[y][x] <= best)
                continue;
            if (FindUnloadingCellNextTo(x, y, &stop) != 0)
                continue;
            dropX = x;
            dropY = y;
            stopX = stop.x;
            stopY = stop.y;
            best = gRangeMap[y][dropX];
        }
    }

    if (stopX > 0)
    {
        gProperties[gMap->propertyNumbers[gMap->rowOffsets[stopY] + stopX]].aiClaimCount++;
        gSelectedUnit->aiReservedPlaces--;
        if (dropX != stopX)
            direction = stopX - dropX + 3;
        else if (dropY != stopY)
            direction = dropY - stopY + 2;
        ((OrderActionFunc *)OrderAiUnitAction)(stopX, stopY, AI_ACTION_UNLOAD, direction, 0);
        return;
    }

    best = 0;
    stopX = -1;

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] < 0)
                continue;
            if (gMap->captureOpportunities[gMap->rowOffsets[y] + x] <= best)
                continue;
            if (gMap->units[gMap->rowOffsets[y] + x] != 0)
                continue;
            if (FindUnloadingCellNextTo(x, y, &stop) != 0)
                continue;
            dropX = x;
            dropY = y;
            stopX = stop.x;
            stopY = stop.y;
            best = gMap->captureOpportunities[gMap->rowOffsets[y] + dropX];
        }
    }

    if (stopX > 0)
    {
        gSelectedUnit->aiReservedPlaces--;
        if (dropX != stopX)
            direction = stopX - dropX + 3;
        else if (dropY != stopY)
            direction = dropY - stopY + 2;
        ((OrderActionFunc *)OrderAiUnitAction)(stopX, stopY, AI_ACTION_UNLOAD, direction, 0);
    }
}

/*
 * For a selected transport with cargo, runs the movement decision for an APC or a Transport
 * Copter.
 */
void DecideLoadedTransportAction(void)
{
    if (gSelectedUnit->aiReservedPlaces != 0)
    {
        switch (gSelectedUnit->type)
        {
        case UNIT_APC:
            MoveLoadedTransportTowardProperty();
            return;
        case UNIT_TRANSPORT_COPTER:
            MoveTowardPropertyToCapture();
            break;
        }
    }
}

/* Makes the selected unit act according to its assigned role. The parameters are not used. */
void DecideActionByUnitRole(void *unused1, void *unused2)
{
    RunAiUnitRole();
}

/*
 * Decides for a foot soldier, in order: join a unit on a property to capture, capture, attack,
 * move toward a property not yet claimed by too many units, or look for a transport.
 */
void DecideFootSoldierAction(void)
{
    u8 travelLimit;
    union CellPositionValue target;
    u8 targetX;
    u8 targetY;
    struct Property *property;

    TryJoinUnitOnProperty();
    TryCaptureProperty();
    if (gAiUnitParameters->attackPercent < (u8)(gSelectedUnit->aiRoll % 100)
        || (u16)IsCoPowerActive(gActivePlayer) != 0)
    {
        TryAttackBestTarget();
    }
    GetAiTravelCostLimit(&travelLimit);
    gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, travelLimit, 0);
    ListCapturablePropertiesInRange();
    property = ClaimNearestPropertyBelowLimit(CountOwnUnitsByRole(1) / gAiParameters->captureTargetCount, 0);
    if (property != NULL)
    {
        ((struct AiUnitView *)gSelectedUnit)->transportRequest = TRANSPORT_REQUEST_NONE;
        targetX = property->x;
        targetY = property->y;
        if (gMapPropertyKinds & MAP_HAS_AIRPORT)
        {
            RequestTransportIfFaster(targetX, targetY, UNIT_TRANSPORT_COPTER, TRANSPORT_REQUEST_COPTER);
        }
        else
        {
            RequestTransportIfFaster(targetX, targetY, UNIT_APC, TRANSPORT_REQUEST_APC);
        }
        target.packed = targetX | (targetY << 16);
        MoveUnitTowardCell((struct CellPosition *)&target);
        return;
    }
    if (gMapPropertyKinds & MAP_HAS_AIRPORT)
    {
        ((struct AiUnitView *)gSelectedUnit)->transportRequest = TRANSPORT_REQUEST_COPTER;
        TryBoardReachableTransport();
        gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, UNIT_TRANSPORT_COPTER, UNLIMITED_MOVEMENT,
                               0);
        if (ListCapturablePropertiesInRange_AiTargets((void *)gAiTargetList) != 0)
        {
            gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type,
                                   UNLIMITED_MOVEMENT, -1);
            target.cell.x = NO_TARGET_CELL;
            FindEmptyTransportCopterInRange((struct CellPosition *)&target);
            if (target.cell.x != NO_TARGET_CELL)
            {
                MoveUnitTowardCell((struct CellPosition *)&target);
            }
        }
        else
        {
            MoveToLanderPickupPoint();
        }
    }
    MoveToLanderPickupPoint();
}

/*
 * Sends an empty Lander to a shoal or port cell where it can pick up a waiting unit, or to a free
 * port if there is none; for a Lander with cargo, plans the landing.
 */
void DecideLanderAction(void)
{
    union PackedCell pos; /* waiting unit, then landing site next to it */
    void *waitingUnits;
    u8 found;
    s8 distance;

    waitingUnits = (void *)gAiTargetList;
    SetRangeMapBuffer((s32)gMap->rangeMap);
    if (gSelectedUnit->aiReservedPlaces == 0)
    {
        gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, UNLIMITED_MOVEMENT,
                               1);
        ExtendRangeByOneCell(ADJACENT_CELL_COST);
        ListUnitsAwaitingLanderInRange(waitingUnits);
nextUnit: /* a goto instead of a loop: needed to match */
        pos.packed.x = NO_TARGET_CELL;
        TakeNearestListEntry(waitingUnits, &pos.position);
        if (pos.position.x == NO_TARGET_CELL)
        {
            MoveLanderToNearestFreePort();
            return;
        }
        gAiUnitTargetCounts[gMap->units[gMap->rowOffsets[pos.position.y] + pos.position.x]
                            & UNIT_INDEX_MASK]++;
        found = FindLandingSiteNextToCell(pos.position.x, pos.position.y, &pos.position);
        if (found != 1)
            goto nextUnit;
        ((MovementRangeFunc *)gMovementRangeFunction)(pos.position.x, pos.position.y, gSelectedUnit->type,
                                                      UNLIMITED_MOVEMENT, 1);
        distance = gRangeMap[gSelectedUnit->y][gSelectedUnit->x];
        if (distance > GetMovementPointsLimitedByFuel(gSelectedUnit))
        {
            MoveUnitTowardCell(&pos.cell);
            return;
        }
        ((OrderActionFunc *)OrderAiUnitAction)(pos.position.x, pos.position.y, AI_ACTION_MOVE, 0, 0);
        return;
    }
    PlanLandingForCargo();
}

/*
 * Moves the selected Lander toward the free port with the lowest movement cost, or ends its
 * decision if there is none.
 */
void MoveLanderToNearestFreePort(void)
{
    union PackedCell pos;
    s32 i;
    s32 count;
    s16 best;

    best = 0x7FFF; /* above any distance */
    pos.packed.x = NO_TARGET_CELL;
    count = ListAiFreeProductionSites();
    for (i = 0; i < count; i++)
    {
        if (gAiProductionSites[i].kind == AI_SITE_PORT)
        {
            s8 distance;

            gMovementRangeFunction(gAiProductionSites[i].x, gAiProductionSites[i].y, UNIT_LANDER,
                                   UNLIMITED_MOVEMENT, 0);
            distance = gRangeMap[gSelectedUnit->y][gSelectedUnit->x];
            if (distance < best)
            {
                best = distance;
                pos.packed.x = gAiProductionSites[i].x;
                pos.packed.y = gAiProductionSites[i].y;
            }
        }
    }
    if (pos.packed.x == NO_TARGET_CELL)
    {
        EndAiUnitDecision();
    }
    SetRangeMapBuffer((s32)gMap->distanceMap);
    ((MovementRangeFunc *)gMovementRangeFunction)(pos.packed.x, pos.packed.y, UNIT_LANDER, UNLIMITED_MOVEMENT,
                                                  0);
    ((void (*)(struct CellPosition *))MoveUnitAlongDistanceMap)(&pos.cell);
}

/*
 * Makes the selected APC supply a unit in reach, or else move toward the own unit most in need of
 * supply; ends the decision if there is none.
 */
void DecideApcSupplyAction(void)
{
    s32 unitNumber;
    union PackedCell pos;

    TrySupplyUnitInReach();
    gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, UNLIMITED_MOVEMENT, 1);
    ExtendRangeByOneCell(ADJACENT_CELL_COST);
    FindUnitMostInNeedOfSupply(&unitNumber);
    if (unitNumber == -1)
    {
        EndAiUnitDecision();
    }
    pos.packed.x = gUnits[unitNumber].x;
    pos.packed.y = gUnits[unitNumber].y;
    MoveUnitTowardCell(&pos.cell);
}

/*
 * Orders the selected unit to join a unit of the same type and army that stands on a property to
 * capture, if it is in reach and their HP add up to at most 120.
 */
void TryJoinUnitOnProperty(void)
{
    s32 y;
    s32 x;
    s32 unitNumber;
    struct Unit *unit;

    CalculateUnitMovementRange(gSelectedUnit);

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] < 0)
                continue;

            unitNumber = gMap->units[gMap->rowOffsets[y] + x];
            if (unitNumber == 0)
                continue;

            if ((unitNumber & UNIT_ARMY_MASK) != gActiveArmyUnitBase)
                continue;

            if (IsCapturablePropertyAt(x, y) == 0)
                continue;

            unit = &gUnits[unitNumber];
            if (unit->type != gSelectedUnit->type)
                continue;

            if (unit->hp + gSelectedUnit->hp > MAX_JOINED_HP)
                continue;

            ((OrderActionFunc *)OrderAiUnitAction)(x, y, AI_ACTION_JOIN, 0, 0);
        }
    }
}

/*
 * If the selected unit stands on its own army's property (except the kinds to keep clear) and
 * enemy Infantry is within 3 movement points, makes it stay there and ends its decision; otherwise
 * returns.
 */
void TryHoldPropertyAgainstInfantry(void)
{
    s16 y, x;
    struct Unit *unit;

    if (TERRAIN_OWNER(gMap->terrain[gMap->rowOffsets[gSelectedUnit->y] + gSelectedUnit->x])
        == gActivePlayerOwnerBits)
    {
        if (gKeepClearPropertyKinds[TERRAIN_TYPE(
                gMap->terrain[gMap->rowOffsets[gSelectedUnit->y] + gSelectedUnit->x])]
            == 0)
        {
            gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, UNIT_INFANTRY, HOLD_ENEMY_DISTANCE, 0);
            for (y = 0; y < gMap->height; y++)
            {
                for (x = 0; x < gMap->width; x++)
                {
                    if (gRangeMap[y][x] < 0)
                        continue;

                    if (gMap->units[gMap->rowOffsets[y] + x] == 0)
                        continue;

                    unit = &gUnits[gMap->units[gMap->rowOffsets[y] + x]];
                    if (AreUnitsAllied(gSelectedUnitId, (s16)(unit - gUnits)) == 0
                        && unit->type == UNIT_INFANTRY)
                        OrderAiUnitAction(gSelectedUnit->x, gSelectedUnit->y, AI_ACTION_MOVE, 0, 0);
                }
            }
        }
    }
}

/*
 * Builds the threat map, the attack range and the target list, then orders the selected unit to
 * attack the target with the best score; returns if there is none.
 */
void TryAttackBestTarget(void)
{
    struct TargetListEntry *best;

    BuildThreatMap();
    CalculateSelectedUnitAttackRange();
    if (((s32 (*)(void))BuildAiTargetList)() != 0)
    {
        best = SelectBestTarget();
        if (best != NULL)
        {
            ((OrderActionFunc *)OrderAiUnitAction)(best->data.target.x, best->data.target.y, AI_ACTION_ATTACK,
                                                   best->data.target.unitNumber, 0);
        }
    }
}
