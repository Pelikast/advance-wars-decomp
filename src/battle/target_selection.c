/*
 * Choosing a target for an action: cycling through a list of units with the direction keys,
 * or moving a free cursor inside the range of the action.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "editor.h"
#include "ai.h"
#include "sound.h"

#define SOUND_TARGET_SELECT 0x77

extern struct CellPosition gTargetPosition;

/* Empty function with no known caller, placed just before the target selection code. */
void Unused_TargetSelection(void)
{
}

/*
 * Begins the choice of a target among the listed units: counts the targets, selects the first one,
 * starts the range animation and plays a sound.
 */
void InitTargetSelection(void)
{
    struct TargetListEntry *targetEntry;

    do
    {
        targetEntry = gTargetList;
    } while (0);
    gActionTarget = 0;
    gTasks[gCurrentTask].work.targetSelection.targetIndex = 0;
    while (targetEntry->data.target.unitNumber != 0)
    {
        targetEntry++;
    }
    gTasks[gCurrentTask].work.targetSelection.targetCount = targetEntry - gTargetList;
    StartRangeExpandAnimation();
    PlaySoundEffect(SOUND_TARGET_SELECT);
}

/*
 * Lets the player go through the listed targets with the direction keys; A stores the chosen unit
 * number, B cancels with -1 and puts the cursor back on the attacker.
 */
void UpdateTargetSelection(void)
{
    s8 mapScrollTask;
    s8 rangeExpandTask;
    u16 pressedKeys;
    u16 previousIndex;
    struct Unit *unit;

    mapScrollTask = FindTaskByScript((s32)&gMapScrollTask);
    if (mapScrollTask != NO_TASK)
        return;
    rangeExpandTask = FindTaskByScript((s32)&gRangeExpandTask);
    if (rangeExpandTask != NO_TASK)
        return;

    pressedKeys = gKeyState->pressed;

    if (pressedKeys & KEY_B)
    {
        gCursorPosition.value.cell.x = gMoveDestination.value.cell.x;
        gCursorPosition.value.cell.y = gMoveDestination.value.cell.y;
        gActionTarget = -1;
        EndTask(gCurrentTask);
        HideAttackRange(); /* the shared prototype is not this function's */
        ScrollMapToCell(gCursorPosition.value.cell.x, (s16)gCursorPosition.value.cell.y);
        return;
    }

    if (pressedKeys & KEY_A)
    {
        if (((s32 (*)(s32))ApplyActionRule)(0xF) == 2)
            return;
        gActionTarget =
            gTargetList[gTasks[gCurrentTask].work.targetSelection.targetIndex].data.target.unitNumber;
        EndTask(gCurrentTask);
        HideAttackRange();
        return;
    }

    previousIndex = gTasks[gCurrentTask].work.targetSelection.targetIndex;

    if (gKeyState->repeated & (KEY_DOWN | KEY_RIGHT))
    {
        gTasks[gCurrentTask].work.targetSelection.targetIndex = previousIndex + 1;
        if ((u16)gTasks[gCurrentTask].work.targetSelection.targetIndex
            == gTasks[gCurrentTask].work.targetSelection.targetCount)
            gTasks[gCurrentTask].work.targetSelection.targetIndex = 0;
    }

    if (gKeyState->repeated & (KEY_UP | KEY_LEFT))
    {
        if (gTasks[gCurrentTask].work.targetSelection.targetIndex <= 0)
            gTasks[gCurrentTask].work.targetSelection.targetIndex =
                gTasks[gCurrentTask].work.targetSelection.targetCount;
        gTasks[gCurrentTask].work.targetSelection.targetIndex--;
    }

    if (previousIndex != (u16)gTasks[gCurrentTask].work.targetSelection.targetIndex)
        PlaySoundEffect(SOUND_TARGET_SELECT);

    unit = &gUnits[gTargetList[gTasks[gCurrentTask].work.targetSelection.targetIndex].data.target.unitNumber];
    gCursorPosition.value.cell.x = unit->x;
    gCursorPosition.value.cell.y = unit->y;
    ScrollMapToCell(unit->x, unit->y);

    if (FindTaskByScript((s32)&gMapScrollTask) != NO_TASK)
    {
        ResetBlendAndWindows();
        return;
    }

    DrawMapCursor(2);
    QueueMapInfoPanel();
}

/*
 * Begins the choice of a target cell with a free cursor: puts the cursor on the attacker and
 * starts the range animation.
 */
void InitFreeTargetSelection(void)
{
    gActionTarget = 0;
    gCursorPosition.value.cell.x = gMoveDestination.value.cell.x;
    gCursorPosition.value.cell.y = gMoveDestination.value.cell.y;
    StartRangeExpandAnimation();
}

/*
 * Returns 1 if the cursor cell is in range and is either hidden by fog or holds a unit that passes
 * the team check, otherwise 0.
 */
u8 CanTargetCursorCell(void)
{
    struct MapData *map = gMap;
    int cellIndex = map->rowOffsets[gCursorPosition.value.cell.y] + gCursorPosition.value.cell.x;

    if (map->rangeMap[cellIndex] >= 0
        && (map->vision[cellIndex] == 0
            || (map->units[cellIndex] != 0 && IsUnitAlliedWithActivePlayer(map->units[cellIndex]))))
        return 1;
    return 0;
}

/*
 * Moves the cursor freely inside the range; A on a valid cell stores the cell and the unit found
 * there, B cancels with -1.
 */
void UpdateFreeTargetSelection(void)
{
    UpdateCursorDriftOffset();
    MoveCursorInMoveRange();
    ScrollMapToCursor();
    if (CanTargetCursorCell())
    {
        DrawMapCursor(2);
        if (KEY_A & gKeyState->pressed)
        {
            EndTask(gCurrentTask);
            gTargetPosition.value.cell.x = gCursorPosition.value.cell.x;
            gTargetPosition.value.cell.y = gCursorPosition.value.cell.y;
            gActionTarget = gMap->drawnUnits[gMap->rowOffsets[gCursorPosition.value.cell.y]
                                             + gCursorPosition.value.cell.x];
            HideAttackRange();
            return;
        }
    }
    else
    {
        DrawMapCursor(1);
    }
    if (KEY_B & gKeyState->pressed)
    {
        gCursorPosition.value.cell.x = gMoveDestination.value.cell.x;
        gCursorPosition.value.cell.y = gMoveDestination.value.cell.y;
        gActionTarget = -1;
        EndTask(gCurrentTask);
        HideAttackRange();
    }
}
