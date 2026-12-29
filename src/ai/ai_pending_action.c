/*
 * Computer player pending actions: showing and carrying out an ordered attack, finishing an
 * action, unloading cargo, and the dive, surface and destroy effects of the selected unit.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "ai.h"

#define TARGET_DISPLAY_FRAMES     30
#define AI_STATE_DECIDE_NEXT_UNIT 2
#define UNLOAD_DIRECTION_BLOCKED  5
#define UNIT_FLAGS_WITHOUT_DIVED  0xDF

/* Army index (0 to 3) of a unit from its place in the unit table. */
#define UNIT_ARMY_INDEX(unit) ((((unit) - gUnits) & 0xC0) >> 6)

enum
{
    PENDING_STEP_FINISHED = 0,
    PENDING_STEP_ATTACK = 3,
    PENDING_STEP_SHOW_ATTACK_TARGET = 4
};

extern u8 gUnloadDirectionPaths[4][2];
extern s16 gUnloadedUnitTasks[2];

/* Movement path bytes used when an unloading unit is blocked. */
#define MOVE_DIRECTION_STOPPED 10
#define MOVE_PATH_TERMINATOR   0xFF

/*
 * If the cell of the pending action's target unit is visible, scrolls the map to it and goes to
 * the step that shows the target; otherwise goes straight to the attack step.
 */
void StartPendingAttackTargetDisplay(void)
{
    s32 index;
    u8 y;
    u8 x;

    index = gMap->rowOffsets[(y = gUnits[gPendingAction.parameter1].y)]
            + (x = gUnits[gPendingAction.parameter1].x);
    if (gMap->drawnVision[index] != 0)
    {
        ScrollMapToCell(x, y);
        gAiWorkValue = 0;
        gPendingActionStep = PENDING_STEP_SHOW_ATTACK_TARGET;
    }
    else
    {
        gPendingActionStep = PENDING_STEP_ATTACK;
    }
}

/*
 * Holds the cursor (type 2) on the target unit of the pending attack for about 30 frames, or until
 * A is held, then goes to the attack step.
 */
void ShowPendingAttackTarget(void)
{
    struct Unit *unit;

    unit = &gUnits[gPendingAction.parameter1];
    gCursorPosition.value.cell.x = unit->x;
    gCursorPosition.value.cell.y = unit->y;
    DrawMapCursor(2);
    gAiWorkValue += 1;
    if (gAiWorkValue > TARGET_DISPLAY_FRAMES || (KEY_A & gKeyState->held))
    {
        gPendingActionStep = PENDING_STEP_ATTACK;
    }
}

/*
 * Places the selected unit and attacks the target unit stored in the pending action, then marks
 * the action as finished.
 */
void ExecutePendingAttack(void)
{
    PlaceUnitAndAttackForAi(gPendingAction.parameter1);
    gAiState = AI_STATE_DECIDE_NEXT_UNIT;
    gPendingActionStep = PENDING_STEP_FINISHED;
}

/*
 * Task version of the pending attack: places the selected unit, attacks the stored target, then
 * removes the task's update function so that its script continues.
 */
void ExecutePendingAttackInTask(void)
{
    PlaceUnitAndAttackForAi(gPendingAction.parameter1);
    ClearTaskUpdateFunction(gCurrentTask);
}

/* Sets up the map screen again and starts the fade in task. */
void ReloadMapScreenWithFadeIn(void)
{
    InitMapScreen();
    CreateTaskGetIndex((s32)&gFadeInTaskScript, 0);
}

/*
 * Sets the computer player's state to decide the next unit and marks the pending action as
 * finished; it has no direct caller, so it is probably used by a task script.
 */
void FinishPendingActionInTask(void)
{
    gAiState = AI_STATE_DECIDE_NEXT_UNIT;
    gPendingActionStep = PENDING_STEP_FINISHED;
}

/*
 * Once no unit is moving on the map, removes the moving units created for the unloaded cargo,
 * completes the transport's move and marks the action as finished.
 */
void FinishPendingUnload(void)
{
    s32 isMoving;

    isMoving = gIsUnitMoving;
    if (isMoving == 0)
    {
        if (gUnloadedUnitTasks[0] != 0)
        {
            RemoveMovingUnit(gUnloadedUnitTasks[0]);
        }
        if (gUnloadedUnitTasks[1] != 0)
        {
            RemoveMovingUnit(gUnloadedUnitTasks[1]);
        }
        FinishUnitMove();
        gAiState = AI_STATE_DECIDE_NEXT_UNIT;
        gPendingActionStep = isMoving;
    }
}

/* Marks the pending action as finished. */
void FinishPendingAction(void)
{
    gAiState = AI_STATE_DECIDE_NEXT_UNIT;
    gPendingActionStep = PENDING_STEP_FINISHED;
}

/*
 * Unloads one cargo slot as the pending action says: 0 = nothing, 1 to 4 = direction plus 1,
 * 5 = the unit is blocked and only the stopped animation is shown.
 */
void UnloadPendingCargo(u8 cargoSlot)
{
    u8 *parameters;
    u8 *command;
    struct Unit *unit;

    gUnloadedUnitTasks[cargoSlot] = 0;
    /* parameter1 and parameter2 hold one unload command per cargo slot. */
    parameters = (u8 *)&gPendingAction;
    parameters = parameters + 6;
    command = parameters + cargoSlot;
    if (*command == UNLOAD_DIRECTION_BLOCKED)
    {
        unit = &gUnits[gSelectedUnit->cargo[cargoSlot]];
        gMoveDirections[0] = MOVE_DIRECTION_STOPPED;
        gMoveDirections[1] = MOVE_PATH_TERMINATOR;
        CreateMovingUnitOnPath(gMoveDestination.value.cell.x, gMoveDestination.value.cell.y,
                               UNIT_ARMY_INDEX(gSelectedUnit), unit->type, (s32)&gMoveDirections[0]);
        return;
    }
    if (*command != 0)
    {
        gActionTarget = *command - 1;
        unit = &gUnits[gSelectedUnit->cargo[cargoSlot]];
        gUnloadedUnitTasks[cargoSlot] = CreateMovingUnitOnPath(
            gMoveDestination.value.cell.x, gMoveDestination.value.cell.y, UNIT_ARMY_INDEX(gSelectedUnit),
            unit->type, (s32)&gUnloadDirectionPaths[gActionTarget]);
        UnloadUnitFromTransport(cargoSlot);
        gUnloadedUnitCount++;
        PlayInfantryUnloadSound(unit->type);
    }
}

/* Shows the dive effect and sets the submerged flag of the selected unit. */
void DiveSelectedUnit(void)
{
    ShowDiveEffect();
    gSelectedUnit->flags = (u8)(UNIT_FLAG_DIVED | gSelectedUnit->flags);
}

/* Shows the surfacing effect and clears the submerged flag of the selected unit. */
void SurfaceSelectedUnit(void)
{
    ShowSurfaceEffect();
    gSelectedUnit->flags = (u8)(UNIT_FLAGS_WITHOUT_DIVED & gSelectedUnit->flags);
}

/* Starts the explosion and removal of the selected unit. */
void DestroySelectedUnit(void)
{
    StartUnitDestruction(gSelectedUnit);
}
