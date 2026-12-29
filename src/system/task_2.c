/*
 * Task system: a priority list of functions called every frame, and the C entry point of the
 * program that prepares it and starts the game.
 */

#include "system.h"

#define MAX_TASKS                  16
#define TASK_PRIORITY_AFTER_VBLANK 30 /* lowest priority run after the vertical blank wait */
#define VBLANK_STATUS_FLAG         1  /* bit 0 of the display status register */

typedef void (*TaskFunc)(void);

struct PriorityList gTaskList;
struct PriorityListEntry gTaskEntries[MAX_TASKS];

/* Empties the main task list and gives it its storage of 16 entries. */
void InitTaskList(void)
{
    InitPriorityList(&gTaskList, gTaskEntries, MAX_TASKS);
}

/* Turns all interrupts off and empties the task list, at the very start of the program. */
void InitTaskSystem(void)
{
    SetEnabledInterrupts(0, 0);
    InitTaskList();
}

/*
 * C entry point of the game: turns interrupts off, prepares the task list, then starts the main
 * game routine.
 */
void AgbMain(void)
{
    InitTaskSystem();
    RunGame();
}

/*
 * Registers the function func as a task run every frame with the given priority, or changes its
 * priority if already registered; returns its slot or -1.
 */
s32 AddTask(u32 func, u32 priority)
{
    s32 slot;

    slot = FindEntryIndex(&gTaskList, func);
    if (slot == -1)
        return AddEntry(&gTaskList, func, priority);
    if (GetEntryPriority(&gTaskList, slot) == priority)
        return slot;
    return SetEntryPriority(&gTaskList, slot, priority);
}

/* Removes the task in the given slot from the task list. */
void RemoveTask(s32 slot)
{
    RemoveEntry(&gTaskList, slot);
}

/* Removes the task that is currently running from the task list. */
void RemoveCurrentTask(void)
{
    RemoveTask(GetCurrentEntryIndex(&gTaskList));
}

/*
 * Runs all tasks in priority order: those below priority 30 first, then waits for the start of the
 * next vertical blank and runs the others.
 */
void RunTasks(void)
{
    TaskFunc func;

    for (func = (TaskFunc)GetFirstEntryValue(&gTaskList);
         func != NULL && GetCurrentEntryPriority(&gTaskList) < TASK_PRIORITY_AFTER_VBLANK;
         func = (TaskFunc)GetNextEntryValue(&gTaskList))
        func();
    while (REG_DISPSTAT & VBLANK_STATUS_FLAG)
        ;
    while (!(REG_DISPSTAT & VBLANK_STATUS_FLAG))
        ;
    while (func != NULL)
    {
        func();
        func = (TaskFunc)GetNextEntryValue(&gTaskList);
    }
}

/* Waits until the screen is no longer in vertical blank. */
void WaitForVBlankEnd(void)
{
    while (1)
    {
        if (!(REG_DISPSTAT & VBLANK_STATUS_FLAG))
            break;
    }
}

/* Runs all tasks once, then waits for the end of vertical blank. */
void RunTasksForOneFrame(void)
{
    RunTasks();
    WaitForVBlankEnd();
}
