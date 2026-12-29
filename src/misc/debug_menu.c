/*
 * Debug menu screens: a flag control screen to toggle unlock flags, a progress editor to change
 * the player's progress values, and a backup utility to read, write or clear the flash save.
 */

#include "system.h"
#include "text.h"
#include "battle.h"
#include "menu.h"
#include "save.h"
#include "misc.h"

/* Rows of the debug EDIT screen; the last row is read only. */
#define DEBUG_PROGRESS_ROW_COUNT 8
#define DEBUG_PROGRESS_LAST_ROW  6

/* Highest unlock flag index selectable in the debug FLAG CONTROL screen. */
#define MAX_DEBUG_FLAG_INDEX 6

/* Screen positions of the debug texts and numbers. */
#define DEBUG_TOP_Y      8
#define FLAG_INDEX_X     0x28
#define FLAG_STATE_X     0x38
#define PROGRESS_VALUE_X 0x68

/* Frames Select must be held before the backup utility shortcut opens. */
#define BACKUP_SHORTCUT_HOLD_FRAMES 90

/* Lines of the debug BACKUP UTL screen; the last line index is BACKUP_LINE_COUNT - 1. */
#define BACKUP_LINE_COUNT 3

enum
{
    BACKUP_LINE_READ = 0,  /* copy the flash save into RAM */
    BACKUP_LINE_WRITE = 1, /* copy the RAM save image into the flash */
    BACKUP_LINE_CLEAR = 2  /* erase the flash save, then reset the game */
};

/* Word at offset 0x24 of gPlayerProgress: only its outer bytes survive a reset. */
#define PROGRESS_RESET_KEEP_MASK 0xFFF000FF

/* Scripts, titles, labels and value tables of the debug screens. */
extern u8 gDebugFlagControlScript;
extern u8 gDebugFlagControlTitle;
extern u8 gDebugFlagLabel;
extern u8 *gDebugFlagStateTexts[];
extern u8 gDebugProgressEditorTitle;
extern u8 *gDebugProgressEditorLabels[];
extern u16 gDebugProgressEditorMaxValues[];
extern u16 gDebugProgressEditorSteps[];
extern const u8 gDebugProgressEditorScript[];
extern u8 gDebugMenuCursorText;
extern u8 gDebugBackupUtilityTitle;
extern u8 *gDebugBackupUtilityLabels[];
extern const u8 gDebugBackupUtilityScript[];
extern u8 gDebugShortcutScript;

/*
 * Empty function called at the start of each update of the debug progress editor and the backup
 * utility.
 */
void DebugScreenStub(void)
{
}

/*
 * Runs the debug FLAG CONTROL screen: Up and Down choose an unlock flag (0-6), Left clears it,
 * Right sets it, and A or B saves the progress and leaves.
 */
void UpdateDebugFlagControl(struct Task *task)
{
    s32 unlocked;

    unlocked = GetUnlockFlag(task->work.debugFlagControl.flagIndex);
    if (unlocked > 0)
        unlocked = 1;
    DrawDebugString(0, 0, &gDebugFlagControlTitle);
    DrawDebugString(0, DEBUG_TOP_Y, &gDebugFlagLabel);
    DrawNumberSecondFont(FLAG_INDEX_X, DEBUG_TOP_Y, task->work.debugFlagControl.flagIndex);
    DrawDebugString(FLAG_STATE_X, DEBUG_TOP_Y, gDebugFlagStateTexts[unlocked]);
    if ((KEY_A | KEY_B) & gKeyState->pressed)
    {
        SaveProgress();
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    if (KEY_LEFT & gKeyState->pressed)
    {
        SetUnlockFlag(task->work.debugFlagControl.flagIndex, 0);
        return;
    }
    if (KEY_RIGHT & gKeyState->pressed)
    {
        SetUnlockFlag(task->work.debugFlagControl.flagIndex, 1);
        return;
    }
    if ((KEY_UP & gKeyState->repeated) && task->work.debugFlagControl.flagIndex > 0)
        task->work.debugFlagControl.flagIndex = (s16)((u16)task->work.debugFlagControl.flagIndex - 1);
    if ((KEY_DOWN & gKeyState->repeated) && task->work.debugFlagControl.flagIndex <= MAX_DEBUG_FLAG_INDEX - 1)
        task->work.debugFlagControl.flagIndex = (s16)((u16)task->work.debugFlagControl.flagIndex + 1);
}

/* Loads the debug font and starts the debug FLAG CONTROL screen. */
void OpenDebugFlagControl(void)
{
    LoadDebugFont();
    CreateTask(&gDebugFlagControlScript, 0);
}

/* Returns 1 if the debug FLAG CONTROL screen is running, otherwise 0. */
u32 IsDebugFlagControlOpen(void)
{
    s32 taskId;

    taskId = ~FindTaskByScript(&gDebugFlagControlScript);
    return (u32)((0 - taskId) | taskId) >> 0x1F;
}

/* Copies the progress values shown by the debug EDIT screen into its task. */
void InitDebugProgressEditor(struct Task *task)
{
    u8 *progress;
    s32 sum;

    progress = gPlayerProgress;
    task->work.debugProgressEditor.values[0] = progress[0x1D];
    task->work.debugProgressEditor.values[1] = progress[0x1F];
    task->work.debugProgressEditor.values[2] = progress[0x20];
    task->work.debugProgressEditor.values[3] = *(s32 *)(progress + 0x10);
    task->work.debugProgressEditor.values[4] = *(s32 *)(progress + 0x14);
    task->work.debugProgressEditor.values[5] = 0;
    sum = progress[0x1C0] + progress[0x1C1];
    sum += progress[0x1C2];
    sum += progress[0x1C3];
    task->work.debugProgressEditor.values[6] = sum != 0;
    task->work.debugProgressEditor.values[7] = gSaveFlashPresent;
}

/*
 * Runs the debug EDIT screen: Up and Down choose a value, Left and Right change it, R sets all to
 * maximum, L resets everything including the unlocks, A confirms and B cancels.
 */
void UpdateDebugProgressEditor(struct Task *task)
{
    u8 row;
    u32 y;
    u8 cursor;
    u16 maxValue;
    s32 step;
    u8 **labels;

    DebugScreenStub();
    DrawDebugString(0, 0, &gDebugProgressEditorTitle);
    row = 0;
    labels = gDebugProgressEditorLabels;
    do
    {
        y = (u32)row << 0x13;
        y += 0x80000;
        y >>= 0x10;
        DrawDebugString(0, y, labels[row]);
        DrawNumberSecondFont(PROGRESS_VALUE_X, y, task->work.debugProgressEditor.values[row]);
        row = (u8)(row + 1);
    } while (row < DEBUG_PROGRESS_ROW_COUNT);

    DrawDebugString(0, (u32)(((u32)task->work.debugProgressEditor.cursor << 0x13) + 0x80000) >> 0x10,
                    &gDebugMenuCursorText);

    if (KEY_A & gKeyState->pressed)
    {
        task->updateFunction = 0;
        return;
    }
    if (KEY_B & gKeyState->pressed)
    {
        gScriptCancelRequested = 1;
        task->updateFunction = 0;
        return;
    }
    if (KEY_UP & gKeyState->repeated)
    {
        if (task->work.debugProgressEditor.cursor != 0)
            task->work.debugProgressEditor.cursor = task->work.debugProgressEditor.cursor - 1;
    }
    if (KEY_DOWN & gKeyState->repeated)
    {
        if (task->work.debugProgressEditor.cursor < DEBUG_PROGRESS_LAST_ROW)
            task->work.debugProgressEditor.cursor = task->work.debugProgressEditor.cursor + 1;
    }
    if (KEY_R & gKeyState->pressed)
    {
        row = 0;
        do
        {
            task->work.debugProgressEditor.values[row] = gDebugProgressEditorMaxValues[row];
            row = (u8)(row + 1);
        } while (row < DEBUG_PROGRESS_ROW_COUNT);
    }
    if (KEY_L & gKeyState->pressed)
    {
        row = 0;
        do
        {
            task->work.debugProgressEditor.values[row] = 0;
            row = (u8)(row + 1);
        } while (row < DEBUG_PROGRESS_ROW_COUNT);
        InitUnlockFlags();
        gPlayerProgress[0x24] = 0;
        *(u32 *)(gPlayerProgress + 0x24) &= PROGRESS_RESET_KEEP_MASK;
    }
    if (KEY_RIGHT & gKeyState->repeated)
    {
        cursor = task->work.debugProgressEditor.cursor;
        maxValue = gDebugProgressEditorMaxValues[cursor];
        step = gDebugProgressEditorSteps[cursor];
        if ((s32)(maxValue - step) < task->work.debugProgressEditor.values[cursor])
            task->work.debugProgressEditor.values[cursor] = maxValue;
        else
            task->work.debugProgressEditor.values[cursor] += step;
    }
    if (KEY_LEFT & gKeyState->repeated)
    {
        cursor = task->work.debugProgressEditor.cursor;
        if (gDebugProgressEditorSteps[cursor] > task->work.debugProgressEditor.values[cursor])
            task->work.debugProgressEditor.values[cursor] = 0;
        else
            task->work.debugProgressEditor.values[cursor] =
                task->work.debugProgressEditor.values[cursor] - gDebugProgressEditorSteps[cursor];
    }
}

/*
 * Writes the values of the debug EDIT screen back to the player's progress, unlocks all shop items
 * if asked, clears the flag bytes when the reset value is 0, and saves.
 */
void ApplyDebugProgressEdits(struct Task *task)
{
    u16 progressFlags;

    gPlayerProgress[0x1D] = task->work.debugProgressEditor.values[0];
    gPlayerProgress[0x1F] = task->work.debugProgressEditor.values[1];
    gPlayerProgress[0x20] = task->work.debugProgressEditor.values[2];
    *(u32 *)(gPlayerProgress + 0x10) = task->work.debugProgressEditor.values[3];
    if (task->work.debugProgressEditor.values[4] < task->work.debugProgressEditor.values[3])
        task->work.debugProgressEditor.values[4] = task->work.debugProgressEditor.values[3];
    *(u32 *)(gPlayerProgress + 0x14) = task->work.debugProgressEditor.values[4];
    SetNextCampaignMission(gPlayerProgress[0x20]);
    if (task->work.debugProgressEditor.values[5] != 0)
        UnlockAllShopItems();
    progressFlags = task->work.debugProgressEditor.values[6];
    if (progressFlags == 0)
    {
        gPlayerProgress[0x1C0] = progressFlags;
        gPlayerProgress[0x1C1] = progressFlags;
        gPlayerProgress[0x1C2] = progressFlags;
        gPlayerProgress[0x1C3] = progressFlags;
    }
    SaveProgress();
}

/* Starts the debug EDIT screen, where the player's progress values can be changed. */
void OpenDebugProgressEditor(void)
{
    CreateTask(gDebugProgressEditorScript, 0);
}

/* Clears the timer and selected line of the debug BACKUP UTL task. */
void InitDebugBackupUtility(struct Task *task)
{
    task->work.debugBackupUtility.timer = 0;
    task->work.debugBackupUtility.selection = 0;
}

/*
 * Backup utility command that writes the save image from RAM to flash, passing its two arguments
 * to the save routine.
 */
void WriteDebugBackupToFlash(void)
{
    WriteSaveImageToFlash();
}

/*
 * Backup utility command that reads the flash into the save image in RAM, passing its two arguments
 * to the save routine.
 */
void ReadDebugBackupFromFlash(void)
{
    ReadSaveImageFromFlash();
}

/* Backup utility command that erases all save data, then tries to load the progress again. */
void ClearDebugBackupFlash(void)
{
    ClearAllSaveData();
    LoadProgress();
}

/*
 * Runs the debug BACKUP UTL screen: A reads the flash to RAM on the first line, L+R+Select writes
 * the flash on the second or clears it and resets the game on the third, and B leaves.
 */
void UpdateDebugBackupUtility(struct Task *task)
{
    s16 selection;
    u8 labelOffset;
    s32 line;

    DebugScreenStub();
    DrawDebugString(0, 0, &gDebugBackupUtilityTitle);

    line = 0;
    do
    {
        if (task->work.debugBackupUtility.selection == line)
            labelOffset = GetIdleAnimationFrame();
        else
            labelOffset = 0;

        DrawDebugString(labelOffset, (u32)((line << 0x13) + 0x80000) >> 0x10,
                        gDebugBackupUtilityLabels[line]);

        line = (u8)(line + 1);
    } while ((u8)line <= BACKUP_LINE_COUNT - 1);

    DrawDebugString(0, (u32)(((u16)task->work.debugBackupUtility.selection << 0x13) + 0x80000) >> 0x10,
                    &gDebugMenuCursorText);

    selection = task->work.debugBackupUtility.selection;
    switch (selection)
    {
    case BACKUP_LINE_READ:
        if (gKeyState->pressed & KEY_A)
        {
            ReadDebugBackupFromFlash();
            return;
        }
        break;

    case BACKUP_LINE_WRITE:
        if (((gKeyState->held & (KEY_L | KEY_R)) == (KEY_L | KEY_R)) && (gKeyState->pressed & KEY_SELECT))
        {
            WriteDebugBackupToFlash();
            return;
        }
        break;

    case BACKUP_LINE_CLEAR:
        if (((gKeyState->held & (KEY_L | KEY_R)) == (KEY_L | KEY_R)) && (gKeyState->pressed & KEY_SELECT))
        {
            ClearDebugBackupFlash();
            ResetGame();
            return;
        }
        break;
    }

    if (gKeyState->pressed & KEY_B)
    {
        task->updateFunction = 0;
        return;
    }

    if ((gKeyState->repeated & KEY_UP) && task->work.debugBackupUtility.selection > 0)
        task->work.debugBackupUtility.selection = (s16)((u16)task->work.debugBackupUtility.selection - 1);

    if ((gKeyState->repeated & KEY_DOWN) && task->work.debugBackupUtility.selection <= 1)
        task->work.debugBackupUtility.selection = (s16)((u16)task->work.debugBackupUtility.selection + 1);
}

/* Starts the debug BACKUP UTL screen, which reads, writes or clears the whole flash save memory. */
void OpenDebugBackupUtility(void)
{
    CreateTask(gDebugBackupUtilityScript, 0);
}

/*
 * Loads the debug font and, if L is held, opens the debug EDIT screen and sets the task script
 * flag so that the shortcut script can branch.
 */
void CheckDebugProgressEditorShortcut(void)
{
    LoadDebugFont();
    if (gKeyState->held & KEY_L)
    {
        OpenDebugProgressEditor();
        gScriptCancelRequested = 1;
    }
}

/*
 * Opens the debug backup utility once Select has been held for more than 90 frames; ends the
 * shortcut task as soon as Select is released.
 */
void CheckDebugBackupUtilityShortcut(struct Task *task)
{
    s32 holdTime;

    if (gKeyState->held & KEY_SELECT)
    {
        holdTime = task->work.debugShortcut.selectHoldTime + 1;
        task->work.debugShortcut.selectHoldTime = holdTime;
        if ((s32)(s16)holdTime > BACKUP_SHORTCUT_HOLD_FRAMES)
        {
            OpenDebugBackupUtility();
            ClearTaskUpdateFunction(gCurrentTask);
        }
    }
    else
    {
        EndTaskByPointer(task);
    }
}

/* Ends the task that watches for the button shortcuts to the debug screens. */
void EndDebugShortcutTask(void)
{
    EndTaskByScript((void *)&gDebugShortcutScript);
}

/*
 * Returns 1 if the task that watches for the debug screen shortcuts is running, otherwise 0; asked
 * when the title logo is drawn.
 */
u32 IsDebugShortcutTaskRunning(void)
{
    s32 taskId;

    taskId = ~FindTaskByScript(&gDebugShortcutScript);
    return (u32)((0 - taskId) | taskId) >> 0x1F;
}
