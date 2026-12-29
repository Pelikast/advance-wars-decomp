/*
 * Battle sequence helpers: waits for action target selection and map scrolling, tells whether a
 * battle task is running, and saves or restores the position of a unit before its move.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"

extern struct CellPosition gSavedMoveOrigin;

/* Task step that waits for target selection and map scrolling to end, then reopens the unit action
 * menu if the choice was cancelled (negative target), or places the unit and attacks the target. */
void ApplyActionTargetChoice(void)
{
    s8 targetTask;
    s8 otherTask;

    targetTask = FindTaskByScript(&gAttackTargetSelectionTask);
    if (targetTask == NO_TASK)
    {
        otherTask = FindTaskByScript(&gAlternateTargetSelectionTask);
        if (otherTask == targetTask && FindTaskByScript(&gMapScrollTask) == otherTask)
        {
            if (gActionTarget < 0)
            {
                UnlockMapInput();
                EndTask(gCurrentTask);
                OpenUnitActionMenu();
                return;
            }
            PlaceUnitAndAttack((u8)gActionTarget);
            ClearTaskUpdateFunction((u8)gCurrentTask);
        }
    }
}

/* Returns 1 if a battle task is running, with or without combat animation, otherwise 0. */
u8 IsBattleRunning(void)
{
    s8 task;

    task = FindTaskByScript(&gUnanimatedBattleTask);
    if (task == NO_TASK && FindTaskByScript(&gAnimatedBattleTask) == task)
        return 0;
    return 1;
}

/* Saves the position of the selected unit before its move. */
void SaveMoveOrigin(void)
{
    gSavedMoveOrigin.value.cell.x = gMoveOrigin.value.cell.x;
    gSavedMoveOrigin.value.cell.y = gMoveOrigin.value.cell.y;
}

/* Restores the position of the selected unit before its move. */
void RestoreMoveOrigin(void)
{
    gMoveOrigin.value.cell.x = gSavedMoveOrigin.value.cell.x;
    gMoveOrigin.value.cell.y = gSavedMoveOrigin.value.cell.y;
}
