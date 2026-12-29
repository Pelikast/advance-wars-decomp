#ifndef SYSTEM_H
#define SYSTEM_H

/* System: tasks, keys, interrupts, memory, random numbers and transfers to video memory. */

#include "constants.h"
#include "task_work.h"

struct HeapBlock;
struct KeyState;
struct SpriteAnimationSet;
struct Vector3D;

/* The meaning depends on the command */
union TaskCommandArgument
{
    void *script; /* task script to start, wait for, jump to or end; event script for command 11 */
    void (*function)(); /* command 2: called once with the task */
    bool8 (*condition)(); /* wait command: called with the task until it returns 1; return width not checked */
    struct Task *task; /* command 14: task to end */
    s32 speed; /* move commands: pixels per frame */
};

struct TaskCommand
{
    /* 0x00 */ union TaskCommandArgument argument;
    /* 0x04 */ u16 value; /* depends on the command: frames to wait or to move, number of the task to end, priority of the new task (low byte) */
    /* 0x06 */ u16 commandNumber; /* index in the table of command functions: 0 and 9 = delay, 2 = call, 3 = jump, 5 = wait for the end of a script, 6 = start a task, 11 = start an event, 13 to 15 = end a task */
};

/* Linked list of entries sorted by ascending priority (0x10 bytes), used for the tasks run every frame. */
struct PriorityList
{
    /* 0x00 */ u8 flags; /* bit 0 = the first entry was removed while being visited, so the walk restarts at the new first entry */
    /* 0x01 */ u8 capacity; /* number of entries in the storage */
    /* 0x02 */ u8 entryCount; /* entries in use */
    /* 0x03 */ u8 filler03[1];
    /* 0x04 */ void *currentEntry; /* entry being visited, 0 = none */
    /* 0x08 */ void *firstEntry; /* entry with the lowest priority value */
    /* 0x0c */ void *entries; /* storage of the entries, 12 bytes each */
};

/*
 * One entry of a priority list (0xC bytes): a value, the next entry and the priority that sets its place in
 * the list.
 */
struct PriorityListEntry
{
    /* 0x00 */ s32 value; /* value stored by the user of the list, 0 = unused entry */
    /* 0x04 */ struct PriorityListEntry *next; /* next entry in ascending order of priority, 0 = last */
    /* 0x08 */ u8 priority; /* 0 to 255, lowest first */
};

/*
 * One of the 48 entries of the queue of pending memory transfers (0xC bytes): copy, decompression or clear.
 */
struct MemoryTransfer
{
    /* 0x00 */ u32 source; /* address; for the clears, address of the area to clear */
    /* 0x04 */ u32 destination; /* address, not used by the clears */
    /* 0x08 */ u16 size; /* bytes, not used by the decompressions */
    /* 0x0a */ u8 type; /* 0 and 1 = copy, 2 = copy with CpuSet, 3 = decompress, 4 = clear by 16 bits, 5 = clear by 32 bits */
    /* 0x0b */ u8 filler0B[1];
};

/*
 * 3D transformation matrix (0x30 bytes): a 3x3 rotation part followed by a translation, used for the
 * rotating ring of digits.
 */
struct Matrix3D
{
    /* 0x00 */ s32 rotation[3][3]; /* 12 fractional bits, 0x1000 = 1.0 */
    /* 0x24 */ s32 translationX; /* the translation is ignored when only a rotation is applied */
    /* 0x28 */ s32 translationY;
    /* 0x2c */ s32 translationZ;
};

/* Data of RunAcceleratedMoveCommand */
struct AcceleratedMoveData
{
    /* 0x00 */ f32 speedX; /* pixels per frame */
    /* 0x04 */ f32 speedY; /* pixels per frame */
    /* 0x08 */ f32 accelerationX; /* added to speedX each frame */
    /* 0x0c */ f32 accelerationY; /* added to speedY each frame */
    /* 0x10 */ f32 frameCount; /* length of the move, stored as a float but copied to the integer framesLeft of the task */
};

/* Data of RunArcMoveCommand */
struct ArcMoveData
{
    /* 0x00 */ f32 offsetX; /* end point relative to the start, pixels */
    /* 0x04 */ f32 offsetY; /* end point relative to the start, pixels */
    /* 0x08 */ f32 speedX; /* pixels per frame; with offsetX, gives the length of the move */
    /* 0x0c */ f32 accelerationY; /* gravity, added to the vertical speed each frame */
};

/* The layout depends on the script command */
union MoveCommandParameters
{
    struct AcceleratedMoveData accelerated;
    struct ArcMoveData arc;
};

struct MoveCommandData
{
    /* 0x00 */ union MoveCommandParameters parameters; /* the data of an arc move is only 0x10 bytes long */
};

struct Task
{
    /* 0x00 */ void *script; /* starting script, 0 = free entry */
    /* 0x04 */ void *command; /* current script command, 8 bytes each */
    /* 0x08 */ void (*updateFunction)(); /* 0 = none */
    /* 0x0c */ void (*endFunction)(); /* called when the task ends, 0 = none */
    /* 0x10 */ u16 delay; /* frames to wait */
    /* 0x12 */ u16 flags; /* bit 0 = waiting to run, bit 1 = owns a sprite, bit 2 = set by CreateTask */
    /* 0x14 */ u8 priority; /* low 7 bits = priority, 0x80 = flag */
    /* 0x15 */ u8 filler15[3];
    /* 0x18 */ void *data; /* data given to the task, such as the item table of a menu; 0 when created */
    /* 0x1c */ union TaskWork work; /* layout depends on the kind of task */
};

/* ---- variables ---- */

extern u16 gPreviousKeys;
extern struct Task gTasks[];
extern s32 gRandomState;
extern u8 gIsFrameReady;
extern s32 gMainCallback;
extern volatile u16 gCopyImmediately;
extern s32 gInterruptVector;
extern u8 gBattleDebugTaskScript;

/* ---- functions ---- */

/* system/interrupt.c */
void nullsub_800F064(void);
void nullsub_800F068(void);
void InitInterruptHandlers(s32 mainHandler);
void SetInterruptHandler(u16 interruptNumber, s32 handler);

/* system/callbacks.c */
void ClearDeferredCallbacks(void);
void QueueDeferredCallback(s32 callback);
void RunDeferredCallbacks(void);
void ClearFrameCallbacks(void);
void AddFrameCallback(s32 callback);
void RemoveFrameCallback(s32 callback);
void RunFrameCallbacks(void);

/* system/transfer_queue.c */
s32 GetTransferQueueCount(void);
s16 GetTransferQueueTotalSize(void);
void ClearTransferQueue(void);
void CopyMemory16(s32 source, s32 dest, s32 size);
void CopyMemory(s32 source, s32 dest, s32 size);
void CopyMemoryFast(s32 source, s32 dest, s32 size);
void DecompressViaTempBuffer(s32 source, s32 dest, s32 size);
void DecompressNow(void);
void Decompress(u8 *source, s32 dest);
s16 QueueDecompress(u32 source, u32 dest);
s32 QueueClear16(u32 address, s32 size);
s32 QueueClear32(u32 address, s32 size);
s32 QueueCopy(const void *source, void *dest, u16 size);
s32 QueueCopyAlways(u32 source, u32 dest, u16 size);
s32 QueueCpuCopy(u32 source, u32 dest, u16 size);
void FlushTransferQueue(void);
void DrawTransferQueueDebug(void);

/* system/key_input.c */
void InitKeyInput(void);
void SetKeyRepeatTiming(s16 delay, s16 interval);
void ReadKeyInput(void);

/* system/random.c */
void SeedRandom(s32 seed);
u32 GetRandomNumber(void);
s32 RollPercentChance(u16 percent);

/* system/display_interrupts.c */
void SetHBlankIrqFlag(void);
void DisableHBlankInterrupt(void);
void StartHBlankHandlerDeferred(s32 handler);
void StopHBlankHandlerDeferred(void);
void StartHBlankHandler(s32 handler);
void StopHBlankHandler(void);
void EnableVBlankInterrupt(void);
void DisableVBlankInterrupt(void);

/* system/utilities.c */
s32 GetIdleAnimationFrame(void);
void RunTaskCallback(struct Task *task);
void StartCallbackTask(s32 callback);
void PutSimpleTextTile(u16 column, u16 row, u16 tile);
void DrawSimpleTextChar(u16 column, u16 row, u8 character);
void DrawSimpleText(s16 column, u32 row, u8 *text);
void CopyBytes(u8 *source, u8 *destination, s32 count);
void ClearBytes_Utilities(s8 *buffer, s32 count);
void StartScreenTask(s32 (*setup)(void), s32 (*update)(void), s32 (*end)(void));
void UpdateScreenTask(struct Task *task);
void RunScreenTaskEndCallback(struct Task *task);
void SignalScreenTaskEnd(void);
void TrimTrailingSpaces(u8 *string);
s32 IsOnScreen(s32 x, s32 y, s32 size);
void DebugPrint(s32 format, s32 arg1, s32 arg2, ...);
void Unused_Utilities(void);

/* system/key_input_2.c */
void InitKeyStates(void);
void UpdateKeyState(struct KeyState *keyState, s16 keys);
void ReadKeys(void);
void IgnoreBSelectStartKeys(u16 *keys);

/* system/heap.c */
s32 CreateHeap(s32 start, u32 size);
s32 InitHeap(void);
void *AllocateFromHeap(struct HeapBlock *heap, u32 requestedSize);
void *AllocateMemory(s32 size);
s32 FreeToHeap(struct HeapBlock *heap, void *memory);
void FreeMemory(void *memory);
s32 ReallocateMemory(u8 *memory, u32 newSize);
s8 *AllocateClearedMemory(s32 count, s32 size);
u32 *AllocateAlignedMemory(s32 align, u32 size);

/* system/task.c */
u8 CountFreeTasks(void);
void ResetTasks(void);
void InitTask(s32 script, u8 taskNumber, u8 priority);
s8 StartTaskInSlot(s32 script, s16 index, u8 priority);
s8 StartFlaggedTaskInSlot(s32 script, u8 index, u8 priority);
s8 CreateTaskGetIndex(s32 script, u8 priority);
struct Task *CreateTask(const void *script, u8 priority);
void EndTask(s16 taskNumber);
s8 EndTaskByScript(s32 id);
s8 EndTaskByPointer(void *entry);
u8 IsTaskActive(s16 taskNumber);
s8 CreateSpriteTask(s32 script, u8 taskPriority, s32 animationScript, s32 frameTable, u8 spritePriority);
s8 CreateSpriteTaskFromSet(s32 script, u8 taskPriority, s32 animationSet, u16 animation, u8 spritePriority);
void SetSpriteTaskHidden(s16 taskNumber, u8 enabled);
void SetSpriteTaskBlinking(s16 taskNumber, u8 enabled);
void ResetSprites(void);
void DrawSprites(void);
void UpdateSprites(void);
void FreeSprite(s16 spriteNumber);
s8 CreateSpriteInSlot(s16 slot, s32 animationScript, s32 frameTable, u8 priority);
s16 CreateSprite(s32 animationScript, s32 frameTable, u8 priority);
void SetSpriteTaskPosition(s16 taskNumber, s16 x, s16 y);
void GetSpriteTaskPosition(s16 taskNumber, s16 *x, s16 *y);
void SetSpriteTaskAttributes(s16 taskNumber, s32 flags, s32 tileAndPalette);
s64 GetSpriteTaskAttributes(s32 *attributes, s16 taskNumber);
void ReadSpriteTaskAttributes(s16 taskNumber, void *attributes);
s16 GetSpriteTaskSignal(s16 taskNumber);
s16 TakeSpriteTaskAnimationSignal(s16 taskNumber);
void SetSpriteTaskAnimationScript(s16 taskNumber, s32 script);
void SetSpriteTaskAnimation(s16 taskNumber, u16 animationNumber);
void SetSpriteTaskAnimationTable(s16 taskNumber, struct SpriteAnimationSet *set, u16 animationNumber);
void SetSpriteTaskFrameTable(s16 taskNumber, s32 frameTable);
void SetSpriteTaskScaleX(s16 taskNumber, s16 scaleX);
u16 GetSpriteTaskScaleX(s16 taskNumber);
void SetSpriteTaskScaleY(s16 taskNumber, s16 scaleY);
u16 GetSpriteTaskScaleY(s16 taskNumber);
void SetSpriteTaskScale(s16 taskNumber, s16 scaleX, s16 scaleY);
void SetSpriteTaskTileAndPalette(s16 taskNumber, u16 tile, u16 palette);
void SetSpriteTaskAngle(s16 taskNumber, s16 angle);
s16 GetSpriteTaskAngle(s16 taskNumber);
void SetSpriteTaskCallback(s16 taskNumber, s32 graphicsSource);
void RunAllTasks(void);
void RunUnflaggedTasks(void);
void RunPendingTask(u8 taskNumber);
void RunTaskScript(u8 taskNumber);
void RunPendingTasksByPriority(void);
s32 HasPendingTasks(void);
s8 FindTaskByScript(s32 script);
bool8 IsTaskScriptRunning(s32 script);
void Unused_Task(void);
void ClearTaskUpdateFunction(u8 taskIndex);
void SetTaskEndFunction(u8 taskIndex, s32 function);
void SetTaskUpdateFunction(u8 taskIndex, s32 function);
s32 GetTaskUpdateFunction(u8 taskIndex);
void SetTaskScriptPosition(u8 taskIndex, const void *command);
void SetTaskPriority(u8 taskIndex, s8 priority);
u8 GetTaskPriority(u8 taskIndex);
s32 RunTaskCommandEnd(u8 taskIndex);
bool8 RunTaskCommandStartTask(u8 taskIndex);
s32 RunTaskCommandWaitForScriptEnd(u8 taskIndex);
s32 RunTaskCommandSetUpdateFunction(u8 taskIndex);
s32 RunTaskCommandDelay(u8 taskIndex);
s32 RunTaskCommandCallFunction(u8 taskIndex);
s32 RunTaskCommandJump(u8 taskIndex);
s32 RunTaskCommandJumpUnused(u8 taskIndex);
s32 RunTaskCommandHalt(void);
s32 RunTaskCommandSetEndFunction(u8 taskIndex);
bool8 RunTaskCommandStartEvent(u8 taskIndex);
bool8 RunTaskCommandWaitForEvents(u8 taskIndex);
s32 RunTaskCommandEndTask(u8 taskIndex);
bool8 RunTaskCommandEndTaskByPointer(u8 taskIndex);
bool8 RunTaskCommandEndTaskByScript(u8 taskIndex);

/* system/task_script_commands.c */
u8 RunWaitUntilCommand(u8 taskId);
s32 RunWaitWhileCommand(u8 taskId);
u8 RunFadeOutToBlackCommand(u8 taskId);
u8 RunFadeInFromBlackCommand(u8 taskId);
u8 RunFadeOutToWhiteCommand(u8 taskId);
u8 RunFadeInFromWhiteCommand(u8 taskId);
u8 RunJumpIfCancelledCommand(u8 taskId);
s32 RunSetCancelledCommand(u8 taskId);
u8 RunPlayMusicCommand(u8 taskId);
u8 RunPlaySoundEffectCommand(u8 taskId);
u8 RunWipeOutCommand(u8 taskId);
u8 RunWipeInCommand(u8 taskId);
s32 RunMoveAlongPathCommand(u8 taskId);
void UpdateSpriteTaskMotion(u8 taskId);
s32 RunAcceleratedMoveCommand(u8 taskId);
s32 RunHorizontalMoveCommand(u8 taskId);
s32 RunVerticalMoveCommand(u8 taskId);
s32 RunArcMoveCommand(u8 taskId);
u8 RunSetAnimationScriptCommand(u8 taskId);
u8 RunSetAnimationCommand(u8 taskId);

/* system/ram_code.c */
void LoadRamCode(void);
void DrawMapPreviewPass1(void *source);
void DrawMapPreviewPass2(void *source);
void CallUnusedRamRoutine(s32 destination, u16 width, u16 height);
void DrawSprite(s16 x, s16 y, s32 data, u16 attributes);
void DrawTextWithRamRoutine(s32 textState, s32 tilemapDestination, u16 c);

/* system/screen_callbacks.c */
void SetMapScreenCallbacks(void);
void SetMenuScreenCallbacks(void);
void SetMainCallback(s32 callback);
void SetVBlankCallback(s32 callback);
u32 GetMainCallback(void);
u32 GetVBlankCallback(void);
void RunVBlankCallback(void);
void AnimateArrowTiles(void);
void BlinkMapTiles(void);
void UpdateMenuVBlank(void);
void UpdateMenuFrame(void);
void UpdateMapVBlank(void);
void UpdateMapFrame(void);
void UpdateBattleVBlank(void);
void UpdateBattleFrame(void);
void SetBattleFrameSkip(void);
void ResetFrameSkip(void);

/* system/main.c */
void HangForever_Main(void);
void InitGameSystems(void);
void SetBattleScreenCallbacks(void);
void StartBattleDebug(void);
void StartOpening(void);
void ResetGame(void);
void RunGame(void);
void CheckSoftResetKeys(void);

/* system/matrix.c */
void RotateVector(struct Vector3D *vector, struct Matrix3D *matrix, struct Vector3D *rotated);
void MultiplyMatrices(struct Matrix3D *first, struct Matrix3D *second, struct Matrix3D *product);
void SetIdentityMatrix(struct Matrix3D *matrix);
void CopyMatrix(struct Matrix3D *source, struct Matrix3D *dest);
void SetRotationMatrixX(struct Matrix3D *matrix, s16 angle);
void SetRotationMatrixY(struct Matrix3D *matrix, s16 angle);
void SetRotationMatrixZ(struct Matrix3D *matrix, s16 angle);

/* system/task_2.c */
void InitTaskList(void);
void InitTaskSystem(void);
void AgbMain(void);
s32 AddTask(u32 func, u32 priority);
void RemoveTask(s32 slot);
void RemoveCurrentTask(void);
void RunTasks(void);
void WaitForVBlankEnd(void);
void RunTasksForOneFrame(void);

/* system/interrupt_2.c */
void nullsub_807ADB0(void);
void InitInterrupts(void);
void SetInterruptHandler_Interrupt(s32 index, void *handler);
void SetEnabledInterrupts(s32 mode, u32 flags);

/* system/trigonometry.c */
s16 GetSin(s32 degrees);
s16 GetCos(s32 angle);

/* system/priority_list.c */
s32 FindFreeEntryIndex(struct PriorityList *list);
s32 InsertEntryAtIndex(struct PriorityList *list, s32 index, s32 entryValue, s32 priority);
void InitPriorityList(struct PriorityList *list, struct PriorityListEntry *entries, s32 count);
s32 GetFirstEntryValue(struct PriorityList *list);
s32 GetNextEntryValue(struct PriorityList *list);
s32 AddEntry(struct PriorityList *list, s32 entryValue, s32 priority);
s32 RemoveEntry(struct PriorityList *list, s32 index);
u32 GetCurrentEntryIndex(struct PriorityList *list);
s32 GetCurrentEntryPriority(struct PriorityList *list);
u8 GetMaxEntryPriority(struct PriorityList *list);
void ShiftAllEntryPriorities(struct PriorityList *list, s32 delta);
s32 ShiftOtherEntryPriorities(struct PriorityList *list, s32 index, s32 delta);
u32 GetEntryPriority(struct PriorityList *list, s32 index);
s32 SetEntryPriority(struct PriorityList *list, s32 index, s32 priority);
s32 AdjustEntryPriority(struct PriorityList *list, s32 index, s32 delta);
u32 FindEntryIndex(struct PriorityList *list, s32 entryValue);

/* written in assembly, or part of the compiler library */
s32 j_setjmp(void *);
void intr_main(void);

#endif /* SYSTEM_H */
