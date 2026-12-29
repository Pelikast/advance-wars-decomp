/*
 * Save screen shown after a battle: clears the battle save flag, sets up the display, starts the
 * event script that deletes the finished battle save, and runs the task of the save screen.
 */

#include "system.h"
#include "text.h"
#include "menu.h"
#include "save.h"
#include "title.h"
#include "sound.h"

#define TILEMAP_BUFFER_SIZE 0x800

/* Script data of the save screen event and task. */
extern u8 gSaveScreenEvent[];
extern u8 gSaveScreenTask[];

#define LOW_BYTE_SHIFT           24 /* shift left 24 tests the low byte of a 32-bit value */
#define BLEND_BRIGHTNESS_MAX     0x1F
#define BLEND_EFFECT_DARKEN_BITS 0xC0

#define MAP_ICON_PALETTE_OFFSET 0x140
#define MAP_ICON_PALETTE_SIZE   0x20

#define BG0_TILEMAP_ADDRESS 0x06007000
#define BG1_TILEMAP_ADDRESS 0x0600F000
#define BG2_TILEMAP_ADDRESS 0x06007800
#define BG3_TILEMAP_ADDRESS 0x0600F800

#define SOUND_EFFECT_SAVE_SCREEN 0x85

/* Sets the state byte of battle save slot to 0; does nothing if the slot is 0 (no slot). */
void ClearBattleSaveFlag(u8 slot)
{
    if (slot != 0)
        SetBattleSaveFlag((s8)slot, 0);
}

/*
 * Clears the state byte of battle save slot (if not 0), then starts the screen shown after a
 * finished battle, which deletes that battle save; endCallback is the function called at the end.
 */
void StartSaveScreen(s32 slot, s32 endCallback)
{
    u8 slotNumber;
    struct Task *task;

    slotNumber = slot;
    if (slotNumber != 0)
        SetBattleSaveFlag((s8)slotNumber, 0);
    task = CreateTask(gSaveScreenTask, 0);
    task->work.saveScreen.saveSlot = slotNumber;
    task->data = (void *)endCallback;
}

/* Returns 1 if the task of the save screen shown after a battle is running, 0 otherwise. */
u32 IsSaveScreenRunning(void)
{
    s32 taskIndex;

    taskIndex = FindTaskByScript(gSaveScreenTask);
    return taskIndex != NO_TASK;
}

/*
 * Sets up the display of the save screen shown after a battle (backgrounds, menu picture, cursors,
 * window, text) and sets the cancel flag in game mode 3 or if player 1's team has not won.
 */
void InitSaveScreen(void)
{
    ResetWindowRegisters();
    /* Set the blend effect bits of the control register to darken. */
    *(u8 *)&gBlendCnt |= BLEND_EFFECT_DARKEN_BITS;
    gBlendBrightness = BLEND_BRIGHTNESS_MAX;
    ClearFrameCallbacks();
    AddFrameCallback((s32)AnimateArrowTiles);
    SetMainCallback((s32)UpdateMenuFrame);
    SetVBlankCallback((s32)UpdateMenuVBlank);
    SetupBackgrounds(&gDefaultBackgroundSetup);
    SetVBlankIrqFlag();
    CommitDisplayRegisters();
    LoadMenuBackground_MenuBackground(0, 0, 0);
    CopyMemory(gBg0TilemapBuffer, BG0_TILEMAP_ADDRESS, TILEMAP_BUFFER_SIZE);
    CopyMemory(gBg1TilemapBuffer, BG1_TILEMAP_ADDRESS, TILEMAP_BUFFER_SIZE);
    CopyMemory(gBg2TilemapBuffer, BG2_TILEMAP_ADDRESS, TILEMAP_BUFFER_SIZE);
    CopyMemory(gBg3TilemapBuffer, BG3_TILEMAP_ADDRESS, TILEMAP_BUFFER_SIZE);
    LoadCursorGraphics();
    ResetStringCache(0);
    LoadWindowGraphics(0);
    LoadPalette(&gMapIconPalette, MAP_ICON_PALETTE_OFFSET, MAP_ICON_PALETTE_SIZE);
    gScriptCancelRequested = 0;
    if (gGameState.gameMode == GAME_MODE_VERSUS || (HasPlayerOneTeamWon() << LOW_BYTE_SHIFT) == 0)
        gScriptCancelRequested = 1;
}

/*
 * Starts the event script of the save screen and hands it the battle save slot number held by the
 * task.
 */
void StartSaveScreenEvent(struct Task *task)
{
    StartEvent(gSaveScreenEvent)->saveSlot = (s8)task->work.saveScreen.saveSlot;
}

/*
 * Step of the save screen task that removes all repeated frame callbacks. The two arguments are
 * not used.
 */
void ClearSaveScreenCallbacks(void)
{
    ClearFrameCallbacks();
}

/*
 * Calls the function stored in the data field of the task, the one given when the save screen was
 * started.
 */
void CallSaveScreenEndCallback(struct Task *task)
{
    void (*callback)(void);

    callback = (void (*)(void))task->data;
    callback();
}

/*
 * Step of the save screen event that deletes the battle save whose slot number is held by the
 * event.
 */
void DeleteFinishedBattleSave(struct Event *event)
{
    DeleteBattleSave((u8)event->saveSlot);
}

/* Plays the save screen sound effect; used as a step in the save screen event and in one other script. */
void PlaySaveScreenSound(void)
{
    PlaySoundEffect(SOUND_EFFECT_SAVE_SCREEN);
}
