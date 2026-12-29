/*
 * Link cable error screen: resets the game, shows the link error picture on background 0,
 * and waits for A or Start to be pressed.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "link.h"

#define LINK_ERROR_TILES_VRAM   0x06000000
#define LINK_ERROR_TILEMAP_VRAM 0x06007000

extern u8 gLinkErrorTiles[];
extern u8 gLinkErrorTilemap[];
extern u8 gLinkErrorPalette[];

/* Palette entries of the link error picture: 16 colors, each one halfword. */
#define LINK_ERROR_PALETTE_COUNT 0x20

/* Interrupts left disabled when the error screen is shown: vblank, timer 3 and serial. */
#define LINK_ERROR_DISABLED_IRQS 0xC1

/* Written into the local player of the link state: -1, no console connected. */
#define LINK_PLAYER_NONE 0xFF

/*
 * First step of the link error task: resets settings, sprites, callbacks, events, display and
 * backgrounds, and deletes all other tasks.
 */
void ResetGameForLinkError(void)
{
    LoadRamCode();
    InitMapWorkData();
    ResetGameSettings();
    InitSprites();
    ResetSprites();
    ClearFrameCallbacks();
    ClearDeferredCallbacks();
    InitEvents();
    InitMovingUnits();
    MarkScreenHidden();
    InitMovementRangeFunction();
    SetVBlankIrqFlag();
    DisableHBlankInterrupt();
    ResetWindowRegisters();
    ResetBlendRegisters();
    CommitDisplayRegisters();
    ResetSavedMapSelections();
    SetupBackgrounds(&gDefaultBackgroundSetup);
    EndOtherTasks(&gLinkErrorTask);
    ClearTransferQueue();
    ClearDeferredCallbacks();
    ClearTilemapUpdateRequests();
    gIsTurnUpdateEnabled = 0;
}

/*
 * Loads and shows the link error picture on background 0, then shuts the serial port and its
 * interrupt down and records that no console is connected anymore.
 */
void ShowLinkErrorScreen(void)
{
    gDispCnt.showBg0 = 1;
    gDispCnt.showBg1 = 0;
    gDispCnt.showBg2 = 0;
    gDispCnt.showBg3 = 0;
    gDispCnt.showSprites = 0;
    Decompress((s32 *)&gLinkErrorTiles, LINK_ERROR_TILES_VRAM);
    Decompress((s32 *)&gLinkErrorTilemap, LINK_ERROR_TILEMAP_VRAM);
    LoadPalette((s32 *)&gLinkErrorPalette, 0, LINK_ERROR_PALETTE_COUNT);
    gBg0ScrollX = 0;
    gBg0ScrollY = 0;
    REG_RCNT = 0;
    REG_SIOCNT = 0;
    SetInterruptHandler_Interrupt(7, 0); /* serial interrupt */
    SetInterruptHandler_Interrupt(6, 0); /* timer 3 interrupt */
    SetEnabledInterrupts(1, -0xC1);      /* vblank, timer 3 and serial off */
    *(vu8 *)&gLinkState->localPlayer |= LINK_PLAYER_NONE;
    gGameState.linkPlay = 0;
}

/*
 * Keeps the link error screen in place until A or Start is pressed, reading the keys directly from
 * the hardware.
 */
void WaitForLinkErrorKey(void)
{
    gBg0ScrollX = 0;
    gBg0ScrollY = 0;
    if ((KEY_A | KEY_START) & ~REG_KEYINPUT)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}
