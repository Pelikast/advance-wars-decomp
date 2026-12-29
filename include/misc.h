#ifndef MISC_H
#define MISC_H

/* Functions whose part in the game is not known. */

#include "constants.h"

struct Task;

/* ---- variables ---- */

extern u8 gMapSetupTaskScript;

/* ---- functions ---- */

/* misc/map_setup_2.c */
void CreateUnitsFromTaskList(struct Task *task);
s32 IsMapTransitionRunning(void);
void StartMapSetupTask(void);
void StartMapTransition(s32 unused, void *unitList);
void UpdateDebugMapSelect(void);
void UpdateDebugPauseMenu(void);
void UpdateDebugVictoryScreen(void);

/* misc/debug_menu.c */
void DebugScreenStub(void);
void UpdateDebugFlagControl(struct Task *task);
void OpenDebugFlagControl(void);
u32 IsDebugFlagControlOpen(void);
void InitDebugProgressEditor(struct Task *task);
void UpdateDebugProgressEditor(struct Task *task);
void ApplyDebugProgressEdits(struct Task *task);
void OpenDebugProgressEditor(void);
void InitDebugBackupUtility(struct Task *task);
void WriteDebugBackupToFlash(void);
void ReadDebugBackupFromFlash(void);
void ClearDebugBackupFlash(void);
void UpdateDebugBackupUtility(struct Task *task);
void OpenDebugBackupUtility(void);
void CheckDebugProgressEditorShortcut(void);
void CheckDebugBackupUtilityShortcut(struct Task *task);
void EndDebugShortcutTask(void);
u32 IsDebugShortcutTaskRunning(void);

/* misc/debug_player_menu.c */
void PlayScriptStepSound(void);
s32 StepValueInRange(s32 currentValue, s32 step, s32 minValue, s32 maxValue, u8 wrap);
void InitDebugPlayerMenu(struct Task *task);
void UpdateDebugPlayerMenu(struct Task *task);
void OpenDebugPlayerMenu(void);
void DebugUnlockAll(void);

#endif /* MISC_H */
