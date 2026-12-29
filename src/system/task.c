/*
 * Task system: the 40 scripted tasks, how they are started, ended and looked up, and the sprite
 * animations a task can own.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"

#define TASK_COUNT 40

/* Bits of Task.isWaitingToRun. */
#define TASK_FLAG_WAITING    0x01
#define TASK_FLAG_HAS_SPRITE 0x02

/* Flag bit of Task.priority: tasks with it are skipped by RunUnflaggedTasks. */
#define TASK_PRIORITY_FLAG 0x80

/* A sprite slot argument of 0xFF means "any free slot". */
#define SPRITE_SLOT_ANY 0xFF

extern bool8 (*gTaskCommandFunctions[])(u8);

/* The sprite attributes, with the tile and palette numbers held by the second word. */
struct SpriteTileAndPalette
{
    s32 word0;
    s32 tile : 10;
    u16 priority : 2;
    u16 palette : 4;
};

union SpriteTileAttributes
{
    struct SpriteTileAndPalette bits;
    s32 words[2];
};

/* HasPendingTasks really returns a byte; shifting it to the top of a word tests it, needed to match. */
#define HAS_PENDING_TASKS() ((HasPendingTasks() << 24) != 0)

/* Low 7 bits of Task.priority hold the running order. */
#define TASK_PRIORITY_MASK 0x7F

/* One command of a task script: an argument word, and a parameter read in different widths. */
union TaskScriptCommandParam
{
    s32 word;
    u16 delay;
    s16 taskIndex;
    u8 priority;
};

struct TaskScriptCommand
{
    s32 arg;
    union TaskScriptCommandParam param;
};

/* Halfword of the work area cleared by the jump command of a task script (task offset 0x38). */
#define TASK_JUMP_CLEARED_HALFWORD 0x0e

/* Returns how many of the 40 task entries are free. */
u8 CountFreeTasks(void)
{
    u8 count = 0;
    u8 i;

    for (i = 0; i < TASK_COUNT; i++)
    {
        if (gTasks[i].script == NULL)
            count++;
    }
    return count;
}

/*
 * Marks all 40 task entries as free without calling their end functions, and clears the flag
 * tested by task scripts.
 */
void ResetTasks(void)
{
    u8 i;

    for (i = 0; i < TASK_COUNT; i++)
        gTasks[i].script = NULL;
    gScriptCancelRequested = 0;
}

/*
 * Fills task entry taskNumber with script and priority, and resets its delay, callbacks, data and
 * work fields. The waiting flag is left for the caller to set.
 */
void InitTask(s32 script, u8 taskNumber, u8 priority)
{
    gTasks[taskNumber].script = (void *)script;
    gTasks[taskNumber].command = (void *)script;
    gTasks[taskNumber].delay = 0;
    gTasks[taskNumber].endFunction = NULL;
    gTasks[taskNumber].work.sprite.commandState = 0;
    gTasks[taskNumber].priority = priority;
    gTasks[taskNumber].data = NULL;
    gTasks[taskNumber].updateFunction = NULL;
    gTasks[taskNumber].work.sprite.unk28 = gTasks[taskNumber].work.sprite.unk2C =
        gTasks[taskNumber].work.sprite.unk30 = gTasks[taskNumber].work.sprite.unk34 = -1;
    gTasks[taskNumber].work.sprite.unk24 = 0;
    gTasks[taskNumber].work.sprite.unk22 = 0;
    gTasks[taskNumber].work.sprite.unk20 = 0;
    gTasks[taskNumber].work.sprite.unk1E = 0;
}

/*
 * Starts script in task entry index, runs its first script commands and restores the current task;
 * returns the entry number.
 */
s8 StartTaskInSlot(s32 script, s16 index, u8 priority)
{
    s16 savedIndex = gCurrentTask;

    gCurrentTask = index;
    InitTask(script, index, priority);
    gTasks[index].flags = 0;
    RunTaskScript(index);
    gCurrentTask = savedIndex;
    return index;
}

/*
 * Starts script in task entry index like StartTaskInSlot, but with flag 4 set in the task; returns
 * the entry number.
 */
s8 StartFlaggedTaskInSlot(s32 script, u8 index, u8 priority)
{
    u16 savedIndex = gCurrentTask;

    gCurrentTask = index;
    InitTask(script, index, priority);
    gTasks[index].flags = 4;
    RunTaskScript(index);
    gCurrentTask = savedIndex;
    return index;
}

/*
 * Starts a task in a free entry and returns its number, or -1 if no entry is free.
 */
s8 CreateTaskGetIndex(s32 script, u8 priority)
{
    s8 taskNumber;

    taskNumber = FindTaskByScript(0);
    if (taskNumber != -1)
    {
        StartTaskInSlot(script, taskNumber, priority);
    }
    return taskNumber;
}

/*
 * Starts a task in a free entry with flag 4 set and returns it, or NULL if no entry is free.
 */
struct Task *CreateTask(const void *script, u8 priority)
{
    struct Task *entry;
    s8 slot = FindTaskByScript(0);

    if (slot == -1)
    {
        entry = NULL;
    }
    else
    {
        StartFlaggedTaskInSlot((s32)script, slot, priority);
        entry = &gTasks[slot];
    }
    return entry;
}

/*
 * Frees a task entry, calls its end function if it has one, and frees its sprite if it owns one.
 */
void EndTask(s16 taskNumber)
{
    void (*endFunction)(struct Task *);
    u16 savedTask = gCurrentTask;

    gTasks[taskNumber].script = NULL;
    endFunction = gTasks[taskNumber].endFunction;
    if (endFunction != NULL)
    {
        gCurrentTask = taskNumber;
        endFunction(&gTasks[taskNumber]);
    }
    if (gTasks[taskNumber].flags & TASK_FLAG_HAS_SPRITE)
    {
        DisableSpriteTaskTransform(taskNumber);
        FreeSprite(gTasks[taskNumber].work.sprite.animationNumber);
    }
    gCurrentTask = savedTask;
}

/*
 * Ends the first task started with the given script and returns its number, or -1 if none is
 * running.
 */
s8 EndTaskByScript(s32 id)
{
    u8 i;

    for (i = 0; i < TASK_COUNT; i++)
    {
        if ((s32)gTasks[i].script == id)
        {
            EndTask(i);
            return i;
        }
    }
    return -1;
}

/*
 * Ends the task at the given address and returns its number, or -1 if the address is not a task.
 */
s8 EndTaskByPointer(void *entry)
{
    u8 i;

    for (i = 0; i < TASK_COUNT; i++)
    {
        if (&gTasks[i] == entry)
        {
            EndTask(i);
            return i;
        }
    }
    return -1;
}

/* Returns 1 if the task entry is in use, otherwise 0. */
u8 IsTaskActive(s16 taskNumber)
{
    if (gTasks[taskNumber].script != NULL)
    {
        return 1;
    }
    return 0;
}

/*
 * Starts task script together with a sprite animation using animation script and frame table, and
 * links them; returns the task number or -1.
 */
s8 CreateSpriteTask(s32 script, u8 taskPriority, s32 animationScript, s32 frameTable, u8 spritePriority)
{
    u8 rawTask;
    s8 taskNumber;

    rawTask = FindTaskByScript(0);
    taskNumber = (s8)rawTask;
    if (taskNumber != -1)
    {
        s8 sprite = (s8)CreateSprite(animationScript, frameTable, spritePriority);

        if (sprite == -1)
            return sprite;
        gTasks[taskNumber].work.sprite.animationNumber = sprite;
        StartTaskInSlot(script, taskNumber, taskPriority);
        gTasks[taskNumber].flags |= TASK_FLAG_HAS_SPRITE;
        gSpriteAnimations[sprite].taskNumber = taskNumber;
    }
    return (s8)rawTask;
}

/*
 * Starts task script together with animation number animation of an animation set, and links them;
 * returns the task number or -1.
 */
s8 CreateSpriteTaskFromSet(s32 script, u8 taskPriority, s32 animationSet, u16 animation, u8 spritePriority)
{
    u8 rawTask;
    s8 taskNumber;
    s8 sprite;

    rawTask = FindTaskByScript(0);
    taskNumber = (s8)rawTask;
    if (taskNumber != -1)
    {
        sprite = (s8)CreateSpriteAnimationFromSet(animationSet, (s16)animation, spritePriority);
        if (sprite == -1)
            return sprite;
        gTasks[taskNumber].work.sprite.animationNumber = sprite;
        StartTaskInSlot(script, taskNumber, taskPriority);
        gTasks[taskNumber].flags |= TASK_FLAG_HAS_SPRITE;
        gSpriteAnimations[sprite].taskNumber = taskNumber;
    }
    return (s8)rawTask;
}

/*
 * Hides the sprite owned by taskNumber (enabled = 1) or shows it again (0).
 */
void SetSpriteTaskHidden(s16 taskNumber, u8 enabled)
{
    s32 attributes[2];

    ReadSpriteTaskAttributes(taskNumber, attributes);
    ((struct SpriteAttributeBits *)attributes)->isHidden = enabled;
    SetSpriteTaskAttributes(taskNumber, attributes[0], attributes[1]);
}

/*
 * Makes the sprite owned by taskNumber blink, drawn only on odd frames (enabled = 1), or stops
 * the blinking (0).
 */
void SetSpriteTaskBlinking(s16 taskNumber, u8 enabled)
{
    s32 attributes[2];

    ReadSpriteTaskAttributes(taskNumber, attributes);
    ((struct SpriteAttributeBits *)attributes)->isBlinking = enabled;
    SetSpriteTaskAttributes(taskNumber, attributes[0], attributes[1]);
}

/* Frees all sprite animations and transform slots. */
void ResetSprites(void)
{
    ResetSpriteAnimations();
}

/* Draws all active sprite animations. */
void DrawSprites(void)
{
    DrawSpriteAnimations();
}

/* Advances all active sprite animations by one step. */
void UpdateSprites(void)
{
    UpdateSpriteAnimations();
}

/* Frees sprite animation number spriteNumber; used when the task that owns it ends. */
void FreeSprite(s16 spriteNumber)
{
    FreeSpriteAnimation(spriteNumber);
}

/*
 * Creates a sprite animation with animation script and frame table in the given slot, or in any
 * free entry if slot is SPRITE_SLOT_ANY; returns its number or -1.
 */
s8 CreateSpriteInSlot(s16 slot, s32 animationScript, s32 frameTable, u8 priority)
{
    if (slot == SPRITE_SLOT_ANY)
    {
        return CreateSpriteAnimation(animationScript, frameTable, priority);
    }
    return CreateSpriteAnimationAt(slot, animationScript, frameTable, priority);
}

/*
 * Creates a sprite animation with animation script and frame table in any free entry; returns its
 * number or -1.
 */
s16 CreateSprite(s32 animationScript, s32 frameTable, u8 priority)
{
    return CreateSpriteInSlot(SPRITE_SLOT_ANY, animationScript, frameTable, priority);
}

/* Moves the sprite owned by taskNumber to x and y in pixels. */
void SetSpriteTaskPosition(s16 taskNumber, s16 x, s16 y)
{
    SetSpriteAnimationPosition(gTasks[taskNumber].work.sprite.animationNumber, x, y);
}

/* Writes to x and y the position in pixels of the sprite owned by taskNumber. */
void GetSpriteTaskPosition(s16 taskNumber, s16 *x, s16 *y)
{
    GetSpriteAnimationPosition(gTasks[taskNumber].work.sprite.animationNumber, x, y);
}

/* Replaces the eight bytes of sprite attributes of the sprite owned by taskNumber. */
void SetSpriteTaskAttributes(s16 taskNumber, s32 flags, s32 tileAndPalette)
{
    struct SpriteAnimation *animations = gSpriteAnimations;
    struct Task *tasks = gTasks;
    union SpriteAttributes *firstAttributes;
    union SpriteAttributes *attributes;
    s32 offset;

    /* &animations[number].attributes, computed in this order: needed to match */
    offset = tasks[taskNumber].work.sprite.animationNumber * sizeof(struct SpriteAnimation);
    firstAttributes = &animations->attributes;
    attributes = (union SpriteAttributes *)((u8 *)firstAttributes + offset);
    attributes->words[0] = flags;
    attributes->words[1] = tileAndPalette;
}

/*
 * Copies the sprite attributes of the sprite owned by taskNumber to the two words at attributes.
 * No result is set; the return type is needed to match.
 */
s64 GetSpriteTaskAttributes(s32 *attributes, s16 taskNumber)
{
    *(u64 *)attributes = gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber].attributes.all;
}

/*
 * Copies the sprite attributes of the sprite owned by taskNumber into a buffer; same as
 * GetSpriteTaskAttributes with the parameters swapped.
 */
void ReadSpriteTaskAttributes(s16 taskNumber, void *attributes)
{
    *(u64 *)attributes = gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber].attributes.all;
}

/*
 * Returns the signal value last set by the animation script of the sprite owned by taskNumber.
 */
s16 GetSpriteTaskSignal(s16 taskNumber)
{
    return GetSpriteAnimationSignal(gTasks[taskNumber].work.sprite.animationNumber);
}

/* Returns and clears the signal value of the sprite animation owned by taskNumber. */
s16 TakeSpriteTaskAnimationSignal(s16 taskNumber)
{
    return TakeSpriteAnimationSignal(gTasks[taskNumber].work.sprite.animationNumber);
}

/* Restarts the sprite animation of taskNumber on the animation script, with no delay. */
void SetSpriteTaskAnimationScript(s16 taskNumber, s32 script)
{
    struct SpriteAnimation *animation;

    animation = &gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber];
    animation->delay = 0;
    animation->script = (s16 *)script;
    animation->currentCommand = (s16 *)script;
}

/* Restarts the sprite of taskNumber on an animation number of its current animation set. */
void SetSpriteTaskAnimation(s16 taskNumber, u16 animationNumber)
{
    struct SpriteAnimation *animation;
    struct SpriteAnimationSet *set;
    s16 *script;

    animation = &gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber];
    animation->delay = 0;
    set = animation->animationSet;
    script = *(animationNumber + set->scripts); /* this order is needed to match */
    animation->script = script;
    animation->currentCommand = script;
}

/* Gives the sprite of taskNumber a new animation set and starts its numbered animation. */
void SetSpriteTaskAnimationTable(s16 taskNumber, struct SpriteAnimationSet *set, u16 animationNumber)
{
    struct SpriteAnimation *animation;
    s16 *script;

    animation = &gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber];
    animation->delay = 0;
    script = *(animationNumber + set->scripts); /* this order is needed to match */
    animation->script = script;
    animation->currentCommand = script;
    animation->animationSet = set;
    animation->frameTable = set->frameTable;
}

/* Sets the shared frame table of the sprite animation of taskNumber. */
void SetSpriteTaskFrameTable(s16 taskNumber, s32 frameTable)
{
    gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber].frameTable = (void **)frameTable;
}

/* Sets the horizontal scale of the sprite animation of taskNumber. */
void SetSpriteTaskScaleX(s16 taskNumber, s16 scaleX)
{
    gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber].scaleX = scaleX;
}

/* Returns the horizontal scale of the sprite animation of taskNumber. */
u16 GetSpriteTaskScaleX(s16 taskNumber)
{
    return gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber].scaleX;
}

/* Sets the vertical scale of the sprite animation of taskNumber. */
void SetSpriteTaskScaleY(s16 taskNumber, s16 scaleY)
{
    gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber].scaleY = scaleY;
}

/* Returns the vertical scale of the sprite animation of taskNumber. */
u16 GetSpriteTaskScaleY(s16 taskNumber)
{
    return gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber].scaleY;
}

/* Sets both scales of the sprite of taskNumber: horizontal and vertical. */
void SetSpriteTaskScale(s16 taskNumber, s16 scaleX, s16 scaleY)
{
    gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber].scaleX = scaleX;
    gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber].scaleY = scaleY;
}

/*
 * Changes the tile number (10 bits) and the palette number (4 bits) in the attributes of the
 * sprite owned by taskNumber, keeping the rest.
 */
void SetSpriteTaskTileAndPalette(s16 taskNumber, u16 tile, u16 palette)
{
    union SpriteTileAttributes attributes;

    ReadSpriteTaskAttributes(taskNumber, &attributes);
    attributes.bits.tile = tile;
    attributes.bits.palette = palette;
    SetSpriteTaskAttributes(taskNumber, attributes.words[0], attributes.words[1]);
}

/* Sets the rotation angle of the sprite animation of taskNumber. */
void SetSpriteTaskAngle(s16 taskNumber, s16 angle)
{
    gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber].angle = angle;
}

/* Returns the rotation angle of the sprite animation of taskNumber. */
s16 GetSpriteTaskAngle(s16 taskNumber)
{
    return gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber].angle;
}

/* Sets the source address of the frame tiles of the sprite animation of taskNumber. */
void SetSpriteTaskCallback(s16 taskNumber, s32 graphicsSource)
{
    gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber].callback = (void (*)())graphicsSource;
}

/*
 * Marks every active task as waiting to run, then runs the waiting tasks in priority order until
 * none is left.
 */
void RunAllTasks(void)
{
    u8 i;

    for (i = 0; i < TASK_COUNT; i++)
    {
        if (gTasks[i].script != NULL)
        {
            gTasks[i].flags |= TASK_FLAG_WAITING;
        }
    }
    do
    {
        RunPendingTasksByPriority();
    } while (HAS_PENDING_TASKS());
}

/* Same as RunAllTasks, but skips the tasks whose priority byte has TASK_PRIORITY_FLAG set. */
void RunUnflaggedTasks(void)
{
    u8 i;
    struct Task *task;

    for (i = 0; i < TASK_COUNT; i++)
    {
        task = &gTasks[i];
        if (task->script != NULL && !(task->priority & TASK_PRIORITY_FLAG))
        {
            task->flags |= TASK_FLAG_WAITING;
        }
    }
    do
    {
        RunPendingTasksByPriority();
    } while (HAS_PENDING_TASKS());
}

/*
 * If taskNumber is waiting to run, makes it the current task, clears its waiting mark, calls its
 * update function if it has one, then continues its script.
 */
void RunPendingTask(u8 taskNumber)
{
    void (*updateFunction)(struct Task *);

    if (gTasks[taskNumber].flags & TASK_FLAG_WAITING)
    {
        gCurrentTask = taskNumber;
        gTasks[taskNumber].flags &= ~TASK_FLAG_WAITING;
        updateFunction = (void (*)(struct Task *))gTasks[taskNumber].updateFunction;
        if (updateFunction != NULL)
            updateFunction(&gTasks[taskNumber]);
        RunTaskScript(taskNumber);
    }
}

/*
 * Counts down the delay of taskNumber and, when it is over and no update function is set, executes
 * script commands until one returns 0.
 */
void RunTaskScript(u8 taskNumber)
{
    bool8 (*commandFunction)(u8);

    if (gTasks[taskNumber].script != NULL)
    {
        if (gTasks[taskNumber].delay != 0)
        {
            gTasks[taskNumber].delay--;
            if (gTasks[taskNumber].delay != 0)
                return;
        }
        if (gTasks[taskNumber].updateFunction != NULL)
            return;
        if (gTasks[taskNumber].script == NULL)
            return;
        if (gTasks[taskNumber].command == NULL)
            return;
        do
        {
            commandFunction =
                gTaskCommandFunctions[((struct TaskCommand *)gTasks[taskNumber].command)->commandNumber];
        } while (commandFunction(taskNumber) != 0);
    }
}

/*
 * Collects the tasks waiting to run, sorts them by the low 7 bits of their priority (lowest first)
 * and runs those still active.
 */
void RunPendingTasksByPriority(void)
{
    u8 arr[TASK_COUNT];
    u8 count;
    u8 i;
    u8 j;
    u8 taskNumber;

    count = i = 0;
    for (; i < TASK_COUNT; i++)
    {
        if (gTasks[i].script != 0 && (gTasks[i].flags & TASK_FLAG_WAITING))
        {
            arr[count] = i;
            count++;
        }
    }
    if (count != 0)
    {
        if (count != 1)
        {
            for (i = 0; i < count - 1; i++)
            {
                for (j = i + 1; j < count; j++)
                {
                    if ((gTasks[arr[i]].priority & TASK_PRIORITY_MASK)
                        > (gTasks[arr[j]].priority & TASK_PRIORITY_MASK))
                    {
                        taskNumber = arr[i];
                        arr[i] = arr[j];
                        arr[j] = taskNumber;
                    }
                }
            }
        }
        for (i = 0; i < count; i++)
        {
            if (gTasks[arr[i]].script != 0)
                RunPendingTask(arr[i]);
        }
    }
}

/* Returns 1 if at least one active task is still waiting to run in this pass, otherwise 0. */
s32 HasPendingTasks(void)
{
    u8 i;

    for (i = 0; i <= TASK_COUNT - 1; i++)
    {
        if (gTasks[i].script != 0 && (gTasks[i].flags & TASK_FLAG_WAITING))
            return 1;
    }
    return 0;
}

/* Returns the number of the first task started with the given script, or -1 if there is none. */
s8 FindTaskByScript(s32 script)
{
    u8 i;

    for (i = 0; i <= TASK_COUNT - 1; i++)
    {
        if ((s32)gTasks[i].script == script)
            return (s8)i;
    }
    return -1;
}

/* Returns TRUE if a task started with the given script is active. */
bool8 IsTaskScriptRunning(s32 script)
{
    u8 i;

    for (i = 0; i < TASK_COUNT; i++)
    {
        if ((s32)gTasks[i].script == script)
            return TRUE;
    }
    return FALSE;
}

/* Empty stub with no direct caller. */
void Unused_Task(void)
{
}

/* Removes the update function of a task, so its script can continue. */
void ClearTaskUpdateFunction(u8 taskIndex)
{
    gTasks[taskIndex].updateFunction = 0;
}

/* Sets the function called when a task ends. */
void SetTaskEndFunction(u8 taskIndex, s32 function)
{
    gTasks[taskIndex].endFunction = (void (*)())function;
}

/* Sets the function called each time a task runs; its script waits while one is set. */
void SetTaskUpdateFunction(u8 taskIndex, s32 function)
{
    gTasks[taskIndex].updateFunction = (void (*)())function;
}

/* Returns the update function of a task, or 0 if none is set. */
s32 GetTaskUpdateFunction(u8 taskIndex)
{
    return (s32)gTasks[taskIndex].updateFunction;
}

/*
 * Makes a task continue at the given script command and cancels its delay; the script that
 * identifies the task is unchanged.
 */
void SetTaskScriptPosition(u8 taskIndex, const void *command)
{
    gTasks[taskIndex].command = (void *)command;
    gTasks[taskIndex].delay = 0;
}

/*
 * Sets the priority byte of a task: the low 7 bits give the running order, and the high flag bit
 * excludes it from RunUnflaggedTasks.
 */
void SetTaskPriority(u8 taskIndex, s8 priority)
{
    gTasks[taskIndex].priority = priority;
}

/* Returns the priority byte of a task, including its high flag bit. */
u8 GetTaskPriority(u8 taskIndex)
{
    return gTasks[taskIndex].priority;
}

/* Task script commands 7 and 8: ends the task itself. */
s32 RunTaskCommandEnd(u8 taskIndex)
{
    EndTask(taskIndex);
    return 0;
}

/*
 * Task script command 6: starts another task with the script and the priority byte given in the
 * command, then goes on.
 */
bool8 RunTaskCommandStartTask(u8 taskIndex)
{
    CreateTaskGetIndex(((struct TaskScriptCommand *)gTasks[taskIndex].command)->arg,
                       ((struct TaskScriptCommand *)gTasks[taskIndex].command)->param.priority);
    gTasks[taskIndex].command = (struct TaskScriptCommand *)gTasks[taskIndex].command + 1;
    return 1;
}

/*
 * Task script command 5: waits as long as a task started with the script given in the command is
 * active.
 */
s32 RunTaskCommandWaitForScriptEnd(u8 taskIndex)
{
    u8 i;

    for (i = 0; i <= TASK_COUNT - 1; i++)
    {
        if ((s32)gTasks[i].script == ((struct TaskScriptCommand *)gTasks[taskIndex].command)->arg)
            return 0;
    }
    gTasks[taskIndex].command = (struct TaskScriptCommand *)gTasks[taskIndex].command + 1;
    return 1;
}

/*
 * Task script command 1: sets the update function of the task from the command and stops the script
 * until that function is cleared.
 */
s32 RunTaskCommandSetUpdateFunction(u8 taskIndex)
{
    gTasks[taskIndex].updateFunction =
        (void (*)())((struct TaskScriptCommand *)gTasks[taskIndex].command)->arg;
    gTasks[taskIndex].command = (struct TaskScriptCommand *)gTasks[taskIndex].command + 1;
    return 0;
}

/*
 * Task script commands 0 and 9: pauses the script for the number of runs given in the command.
 */
s32 RunTaskCommandDelay(u8 taskIndex)
{
    gTasks[taskIndex].delay = ((struct TaskScriptCommand *)gTasks[taskIndex].command)->param.delay;
    gTasks[taskIndex].command = (struct TaskScriptCommand *)gTasks[taskIndex].command + 1;
    return 0;
}

/*
 * Task script command 2: calls the function given in the command once with the task as parameter,
 * then goes on if the task is still active.
 */
s32 RunTaskCommandCallFunction(u8 taskIndex)
{
    s32 (*func)(s32 *);
    s32 *task;

    func = (s32 (*)(s32 *))((struct TaskScriptCommand *)gTasks[taskIndex].command)->arg;
    task = (s32 *)&gTasks[taskIndex];
    func(task);
    gTasks[taskIndex].command = (struct TaskScriptCommand *)gTasks[taskIndex].command + 1;
    if (task[0] != 0)
        return 1;
    return 0;
}

/*
 * Task script command 3: continues at the script address given in the command, clearing the delay
 * and the work halfword at task offset 0x38.
 */
s32 RunTaskCommandJump(u8 taskIndex)
{
    gTasks[taskIndex].command =
        (struct TaskScriptCommand *)((struct TaskScriptCommand *)gTasks[taskIndex].command)->arg;
    gTasks[taskIndex].delay = 0;
    gTasks[taskIndex].work.halfwords[TASK_JUMP_CLEARED_HALFWORD] = 0;
    return 1;
}

/*
 * Exact copy of the jump command of task scripts, with no direct caller and no known entry in the
 * command table.
 */
s32 RunTaskCommandJumpUnused(u8 taskIndex)
{
    gTasks[taskIndex].command =
        (struct TaskScriptCommand *)((struct TaskScriptCommand *)gTasks[taskIndex].command)->arg;
    gTasks[taskIndex].delay = 0;
    gTasks[taskIndex].work.halfwords[TASK_JUMP_CLEARED_HALFWORD] = 0;
    return 1;
}

/* Task script command 4: does not move on, so the script stays here while the task remains active. */
s32 RunTaskCommandHalt(void)
{
    return 0;
}

/* Task script command 10: sets the function called when the task ends, then goes on. */
s32 RunTaskCommandSetEndFunction(u8 taskIndex)
{
    gTasks[taskIndex].endFunction = (void (*)())((struct TaskScriptCommand *)gTasks[taskIndex].command)->arg;
    gTasks[taskIndex].command = (struct TaskScriptCommand *)gTasks[taskIndex].command + 1;
    return 1;
}

/* Task script command 11: starts the event script given in the command, then goes on. */
bool8 RunTaskCommandStartEvent(u8 taskIndex)
{
    StartEvent(((struct TaskScriptCommand *)gTasks[taskIndex].command)->arg);
    gTasks[taskIndex].command = (struct TaskScriptCommand *)gTasks[taskIndex].command + 1;
    return TRUE;
}

/* Task script command 12: waits until no event script is running any more. */
bool8 RunTaskCommandWaitForEvents(u8 taskIndex)
{
    if (IsAnyEventActive() != 0)
        return 0;
    gTasks[taskIndex].command = (struct TaskScriptCommand *)gTasks[taskIndex].command + 1;
    return 1;
}

/* Task script command 13: ends the task whose number is given in the command, then goes on. */
s32 RunTaskCommandEndTask(u8 taskIndex)
{
    EndTask(((struct TaskScriptCommand *)gTasks[taskIndex].command)->param.taskIndex);
    gTasks[taskIndex].command = (struct TaskScriptCommand *)gTasks[taskIndex].command + 1;
    return 1;
}

/* Task script command 14: ends the task whose entry address is given in the command, then goes on. */
bool8 RunTaskCommandEndTaskByPointer(u8 taskIndex)
{
    EndTaskByPointer((void *)((struct TaskScriptCommand *)gTasks[taskIndex].command)->arg);
    gTasks[taskIndex].command = (struct TaskScriptCommand *)gTasks[taskIndex].command + 1;
    return TRUE;
}

/*
 * Task script command 15: ends the first task started with the script given in the command, then
 * goes on.
 */
bool8 RunTaskCommandEndTaskByScript(u8 taskIndex)
{
    EndTaskByScript(((struct TaskScriptCommand *)gTasks[taskIndex].command)->arg);
    gTasks[taskIndex].command = (struct TaskScriptCommand *)gTasks[taskIndex].command + 1;
    return TRUE;
}
