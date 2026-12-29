/*
 * Pending actions: a move and the action that follows it, ordered by the computer player or
 * received over the link, run one step at a time.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "campaign.h"
#include "versus.h"
#include "link.h"
#include "ai.h"

enum
{
    ACTION_BUY = 1,
    ACTION_MOVE = 2,
    ACTION_CAPTURE = 3,
    ACTION_ATTACK = 4,
    ACTION_SUPPLY = 5,
    ACTION_LOAD = 6,
    ACTION_UNLOAD = 7,
    ACTION_JOIN = 9,
    ACTION_DIVE = 10,
    ACTION_SURFACE = 11,
    ACTION_END_TURN = 12,
    ACTION_BUY_WITH_ROLE = 13,
    ACTION_CO_POWER = 14,
    ACTION_DESTROY = 16,
    ACTION_SURRENDER = 17
};

enum
{
    PENDING_STEP_START = 0,
    PENDING_STEP_MOVE = 1,
    PENDING_STEP_PERFORM = 2,
    PENDING_STEP_ATTACK = 3,
    PENDING_STEP_SHOW_TARGET = 4,
    PENDING_STEP_FINISH_UNLOAD = 5,
    PENDING_STEP_FINISH = 6
};

/* Action code 15: copies the pending fuel to the selected unit; no other effect is known. */
#define ACTION_SET_FUEL 15

/*
 * Runs the current step of the pending action of a computer or remote player: start, move,
 * perform, attack, show target, finish unloading or finish.
 */
void UpdatePendingAction(void)
{
    s16 step;

    gUnloadedUnitCount = 0;
    step = (s16) * (vu16 *)&gPendingActionStep;
    switch (step)
    {
    case PENDING_STEP_START:
        StartPendingAction();
        return;
    case PENDING_STEP_MOVE:
        StartPendingActionMove();
        return;
    case PENDING_STEP_PERFORM:
        PerformPendingAction();
        return;
    case PENDING_STEP_ATTACK:
        ExecutePendingAttack();
        return;
    case PENDING_STEP_SHOW_TARGET:
        ShowPendingAttackTarget();
        return;
    case PENDING_STEP_FINISH_UNLOAD:
        FinishPendingUnload();
        return;
    case PENDING_STEP_FINISH:
        FinishPendingAction();
    default:
        return;
    }
}

/*
 * Step 0: seeds the random numbers from the action, selects its unit, sets origin and destination
 * and scrolls the map to the unit; actions without a move go straight to step 2.
 */
void StartPendingAction(void)
{
    SeedRandom(gPendingAction.randomState);

    if (gPendingAction.actionCode == ACTION_BUY || gPendingAction.actionCode == ACTION_BUY_WITH_ROLE
        || gPendingAction.actionCode == ACTION_END_TURN || gPendingAction.actionCode == ACTION_CO_POWER
        || gPendingAction.actionCode == ACTION_SET_FUEL || gPendingAction.actionCode == ACTION_DESTROY
        || gPendingAction.actionCode == ACTION_SURRENDER)
    {
        if (gPendingAction.actionCode == ACTION_SET_FUEL)
        {
            gSelectedUnitId = gPendingAction.unitNumber;
            gSelectedUnit = &gUnits[gSelectedUnitId];
            gSelectedUnit->fuel = gPendingAction.fuel;
        }
        if (gPendingAction.actionCode == ACTION_DESTROY)
        {
            gSelectedUnitId = gPendingAction.unitNumber;
            gSelectedUnit = &gUnits[gSelectedUnitId];
            ScrollMapToCell(gSelectedUnit->x, gSelectedUnit->y);
        }
        gPendingActionStep = PENDING_STEP_PERFORM;
    }
    else
    {
        gSelectedUnitId = gPendingAction.unitNumber;
        gSelectedUnit = &gUnits[gSelectedUnitId];
        gMoveOrigin.value.cell.x = gPendingAction.originX;
        gMoveOrigin.value.cell.y = gPendingAction.originY;
        gMoveDestination.value.cell.x = gPendingAction.destinationX;
        gMoveDestination.value.cell.y = gPendingAction.destinationY;
        gSelectedUnit->flags &= ~4;
        if (gTurnState == 0x10)
        {
            gMovementPathCost = 0;
            gSelectedUnit->fuel = gPendingAction.fuel;
            gPendingActionStep = PENDING_STEP_MOVE;
        }
        if (gGameState.linkPlay == 0 || gRemoteTurnStep != 4)
            ScrollMapToCell(gSelectedUnit->x, gSelectedUnit->y);
        gPendingActionStep = PENDING_STEP_MOVE;
    }
}

/*
 * Step 1: creates the moving unit sprite, unpacks the path of the pending action and sets the unit
 * off, then goes to step 2.
 */
void StartPendingActionMove(void)
{
    CreateMovingUnitFromUnit(gSelectedUnit);
    RefreshMapUnits();
    UnpackMoveDirections(&gPendingActionPath, gMoveDirections);
    ((s32 (*)(void *))StartSelectedUnitMove)(gMoveDirections);
    gPendingActionStep = PENDING_STEP_PERFORM;
}

/*
 * Step 2: places the unit at its destination and performs the action by code: 1 buy, 2 move, 3
 * capture, 4 attack, 5 supply, 6 load, 7 unload, 9 join, 10 dive, 11 surface, 12 end turn, 13 buy
 * with a role, 14 CO Power, 15 set fuel, 16 destroy the unit, 17 surrender.
 * The shared finish move is reached with a goto, as the actions that end a move need it.
 */
void PerformPendingAction(void)
{
    u32 code;

    if ((gPendingAction.actionCode != ACTION_BUY) && (gPendingAction.actionCode != ACTION_BUY_WITH_ROLE)
        && (gPendingAction.actionCode != ACTION_END_TURN) && (gPendingAction.actionCode != ACTION_CO_POWER)
        && (gPendingAction.actionCode != ACTION_SET_FUEL) && (gPendingAction.actionCode != ACTION_DESTROY)
        && (gPendingAction.actionCode != ACTION_SURRENDER))
    {
        gSelectedUnit->flags = (u8)(1 | gSelectedUnit->flags);
        gSelectedUnit->x = gMoveDestination.value.cell.x;
        gSelectedUnit->y = gMoveDestination.value.cell.y;
        RefreshMapUnits();
    }
    code = gPendingAction.actionCode - 1;
    switch (code)
    {
    case ACTION_BUY - 1:
        BuyPendingUnit();
        break;
    case ACTION_BUY_WITH_ROLE - 1:
        BuyPendingUnitWithRole();
        break;
    case ACTION_END_TURN - 1:
        EndTurnFromPendingAction();
        break;
    case ACTION_CO_POWER - 1:
        UsePendingCoPower();
        break;
    case ACTION_CAPTURE - 1:
        CaptureProperty();
    case ACTION_MOVE - 1:
finish_move:
        FinishUnitMove();
        break;
    case ACTION_ATTACK - 1:
        StartPendingAttackTargetDisplay();
        return;
    case ACTION_LOAD - 1:
        LoadUnitIntoTransport();
        goto finish_move;
    case ACTION_UNLOAD - 1:
        UnloadPendingCargo(1);
        UnloadPendingCargo(0);
        gPendingActionStep = PENDING_STEP_FINISH_UNLOAD;
        return;
    case ACTION_JOIN - 1:
        JoinUnits();
        goto finish_move;
    case ACTION_SUPPLY - 1:
        StartSupplyTaskForAi();
        break;
    case ACTION_DIVE - 1:
        DiveSelectedUnit();
        goto finish_move;
    case ACTION_SURFACE - 1:
        SurfaceSelectedUnit();
        goto finish_move;
    case ACTION_DESTROY - 1:
        DestroySelectedUnit();
        break;
    case ACTION_SURRENDER - 1:
        SurrenderActivePlayerAndPause();
        break;
    }
    gAiState = 2;
    gPendingActionStep = PENDING_STEP_START;
}

/* Buys the unit described by the pending action and sets the finish step. */
void BuyPendingUnit(void)
{
    struct PendingAction *action = &gPendingAction;

    BuyUnit(action->destinationX, action->destinationY, action->unitNumber);
    gPendingActionStep = PENDING_STEP_FINISH;
}

/*
 * Buys the unit described by the pending action, clears its computer player data and gives it the
 * role in the first parameter, then sets the finish step.
 */
void BuyPendingUnitWithRole(void)
{
    struct PendingAction *action = &gPendingAction;
    struct MapData *map;
    struct Unit *unit;
    struct Unit **units;
    u8 *fields;
    u8 id;

    BuyUnit(action->destinationX, action->destinationY, action->unitNumber);
    units = &gUnits;
    map = gMap;
    id = map->units[map->rowOffsets[action->destinationY] + action->destinationX];
    unit = &(*units)[id];
    fields = (u8 *)unit;
    /* the byte of AI flags at offset 9 is a group of bitfields, cleared as a whole byte */
    fields[10] = fields[9] = 0;
    unit->aiRole = action->parameter1;
    gPendingActionStep = PENDING_STEP_FINISH;
}

/*
 * Ends the turn: sets the turn state to 1, readies the army's units, resets the computer player's
 * state and copies a game state value and the weather data from the pending action.
 */
void EndTurnFromPendingAction(void)
{
    s32 i;

    gTurnState = 1;
    ReadyActiveArmyUnits();
    gAiState = 0;
    gGameState.nextWeather = gPendingAction.parameter1;
    gWeatherState.unk00 = gPendingAction.parameter2;
    gWeatherState.rainChance = gPendingAction.packedPath[0];
    gWeatherState.snowChance = gPendingAction.packedPath[1];
    for (i = 0; i <= 3; i++)
        gWeatherState.turnCounts[i + 1] = gPendingAction.packedPath[i + 2];
}

/* Uses the CO Power of the player given in the first parameter of the pending action. */
void UsePendingCoPower(void)
{
    UseCoPower(gPendingAction.parameter1);
}
