/*
 * Startup and main loop of the game: hardware and memory setup, save system, interrupt handlers,
 * normal and debug screen callbacks, and the soft reset key combination.
 */

#include "system.h"
#include "unit.h"
#include "menu.h"
#include "link.h"
#include "save.h"
#include "title.h"
#include "sound.h"
#include "lib.h"

#define ALL_KEYS        0x3FF
#define SOFT_RESET_KEYS 0x000F /* A, B, Select and Start held together */
#define ERASE_SAVE_KEYS 0x0214 /* L, Right and Select held together */

#define WAITCNT_SETTING    0x45B4 /* wait states of the game pak and its prefetch buffer */
#define HEAP_SIZE          0x8000
#define ENABLED_IRQ_FLAGS  0x12001
#define RANDOM_SEED        0x0A6B99CD
#define SOFT_RESET_COMMAND 0xFE

/* Work RAM areas cleared by DMA at startup. */
#define EWRAM_START 0x02000000
#define IWRAM_START 0x03000000

/* Count and control of the two DMA3 fills written as one word: source fixed, memory set to 0. */
#define CLEAR_IWRAM_DMA 0x85001FE0 /* 32-bit fills, 0x1FE0 words */
#define CLEAR_EWRAM_DMA 0x81016800 /* 16-bit fills, 0x6800 halfwords */

#define DMA_FILL(type, value, dest, control) \
    { \
        vu32 *dma; \
        v##type fillValue = (value); \
        dma = REG_DMA3; \
        dma[0] = (u32) & fillValue; \
        dma[1] = (u32)(dest); \
        dma[2] = (control); \
        dma[2]; \
    }

extern u8 gHeap[];
extern u8 gFlashTimerHandler[];

/* Endless loop that stops the game, used when the heap cannot be set up at startup. */
void HangForever_Main(void)
{
    while (1)
        ;
}

/*
 * Blacks out the screen, resets callbacks, timers, settings, sprites, transfer queue, events,
 * tasks, keys, display, sound and link, and loads the routines that run from RAM.
 */
void InitGameSystems(void)
{
    gIsMapEditorOpen = 0;
    BlackOutScreen();
    SetMainCallback(0);
    SetVBlankCallback(0);
    gIsFrameReady = 0;
    gFrameCounter = 0;
    gUnitIdleTimer = 0;
    gSwayingTerrainTimer = 0;
    gCyclingTerrainTimer = 0;
    gFundsAndDayDrawn = 0;
    ResetFrameSkip();
    LoadRamCode();
    InitMapWorkData();
    ResetGameSettings();
    InitSprites();
    ResetSprites();
    ClearTransferQueue();
    ClearFrameCallbacks();
    ClearDeferredCallbacks();
    InitEvents();
    ResetTasks();
    InitMovingUnits();
    MarkScreenHidden();
    InitKeyStates();
    InitMovementRangeFunction();
    SetVBlankIrqFlag();
    CommitDisplayRegisters();
    InitSound();
    SetSoundSampleRate(3);
    InitLinkState();
    ResetSavedMapSelections();
}

/* Installs the main and vertical blank callbacks of the combat animation and sets its frame skip. */
void SetBattleScreenCallbacks(void)
{
    SetVBlankCallback((s32)UpdateBattleVBlank);
    SetMainCallback((s32)UpdateBattleFrame);
    SetBattleFrameSkip();
}

/* Initialises the game and starts directly in the combat animation test; nothing calls it. */
void StartBattleDebug(void)
{
    InitGameSystems();
    SetBattleScreenCallbacks();
    CreateTaskGetIndex((s32)&gBattleDebugTaskScript, 0);
    ResetFrameSkip();
}

/*
 * Normal start of the game: initialises everything, installs the ordinary screen callbacks and
 * starts the opening sequence.
 */
void StartOpening(void)
{
    InitGameSystems();
    SetVBlankCallback((s32)UpdateMenuVBlank);
    SetMainCallback((s32)UpdateMenuFrame);
    ResetAndStartOpening();
}

/* Restarts the game with the BIOS soft reset. */
void ResetGame(void)
{
    SoftReset(SOFT_RESET_COMMAND);
}

/*
 * Main function: clears RAM, sets up interrupts, heap and save data, starts the opening (or the
 * special erase screen if L, Right and Select are held), then runs the main loop forever.
 */
void RunGame(void)
{
    vu16 keys;
    s32 eraseSave;

    DMA_FILL(u32, 0, IWRAM_START, CLEAR_IWRAM_DMA)
    DMA_FILL(u16, 0, EWRAM_START, CLEAR_EWRAM_DMA)
    REG_WAITCNT = WAITCNT_SETTING;
    keys = ALL_KEYS & ~REG_KEYINPUT;
    InitInterrupts();
    if (((s32 (*)(void *, s32))InitHeap)(gHeap, HEAP_SIZE) == -1)
        HangForever_Main();
    InitSaveSystem((s32)PackProgressData, (s32)InitProgressData, (s32)&gSaveBuffer, 2,
                   (s32)gFlashTimerHandler);
    LoadProgress();
    RefreshDesignMapList();
    SeedRandom(RANDOM_SEED);
    InitDisplayRegisters();
    CommitDisplayRegisters();
    SetInterruptHandler_Interrupt(0, (void *)RunVBlankCallback);
    gPlayers[1].co = 0;
    gPlayers[2].co = 3;
    gPlayers[3].co = 8;
    gPlayers[4].co = 6;
    eraseSave = 0;
    if ((keys & SOFT_RESET_KEYS) != SOFT_RESET_KEYS && keys == ERASE_SAVE_KEYS)
        eraseSave = 1;
    if (eraseSave)
        StartEraseSaveScreen();
    else
        StartOpening();
    SetEnabledInterrupts(2, ENABLED_IRQ_FLAGS);
    while (1)
    {
        if (gMainCallback)
            ((void (*)(void))gMainCallback)();
        CheckSoftResetKeys();
    }
}

/* Resets the game when A, B, Select and Start are held together. */
void CheckSoftResetKeys(void)
{
    u16 keys;

    keys = ALL_KEYS & (~REG_KEYINPUT);
    if ((keys & SOFT_RESET_KEYS) == SOFT_RESET_KEYS)
    {
        ResetGame();
    }
}
