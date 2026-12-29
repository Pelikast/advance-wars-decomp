/*
 * Mode select menu of the main menu: the victory message and campaign ending screens, the link
 * screens, the setup of Versus players and the entry points to each game mode.
 */

#include "system.h"
#include "text.h"
#include "menu.h"
#include "link.h"
#include "save.h"

typedef void *(*StartTextFunc)(s32, s32, void *, void *, s32, s32);

extern const u8 gCampaignEndingScript[];
extern const u8 gOpenModeSelectMenuAfterSaveScript[];
extern const u8 gOpenModeSelectMenuScript[];
extern const u8 gReopenModeSelectMenuScript[];
extern const u8 gVictoryMessageScript[];
extern u8 gVictoryMessageText[];

#define TILEMAP_BUFFER_SIZE 0x800

/* VRAM addresses where the four background tilemaps are copied. */
#define BG0_TILEMAP_VRAM 0x06007000
#define BG1_TILEMAP_VRAM 0x0600F000
#define BG2_TILEMAP_VRAM 0x06007800
#define BG3_TILEMAP_VRAM 0x0600F800

#define PALETTE_SIZE 0x20 /* 16 colors of 2 bytes */

/*
 * Prepares the screen for the victory message: sets up the backgrounds, copies the four tilemaps
 * to video memory, loads the neutral window graphics and installs the menu frame and vertical
 * blank callbacks.
 */
void InitVictoryMessageScreen(void)
{
    SetupBackgrounds(&gDefaultBackgroundSetup);
    SetVBlankIrqFlag();
    CommitDisplayRegisters();
    CopyMemory(&gBg0TilemapBuffer, BG0_TILEMAP_VRAM, TILEMAP_BUFFER_SIZE);
    CopyMemory(&gBg1TilemapBuffer, BG1_TILEMAP_VRAM, TILEMAP_BUFFER_SIZE);
    CopyMemory(&gBg2TilemapBuffer, BG2_TILEMAP_VRAM, TILEMAP_BUFFER_SIZE);
    CopyMemory(&gBg3TilemapBuffer, BG3_TILEMAP_VRAM, TILEMAP_BUFFER_SIZE);
    LoadWindowGraphics(0);
    SetMainCallback((s32)UpdateMenuFrame);
    SetVBlankCallback((s32)UpdateMenuVBlank);
}

/* Loads the text palette and starts printing the victory message at column 6, row 2. */
void ShowVictoryMessage(void)
{
    LoadPalette(&gWindowTextPalette, 0x100, PALETTE_SIZE);
    ((s8 *)((StartTextFunc)StartText)(6, 2, &gBg0TilemapBuffer, &gVictoryMessageText, 0x8000, 0))[0x3A] = 9;
}

/* Opens the save screen for the current game mode, calling OpenModeSelectMenuAfterSave when it closes. */
void OpenSaveScreenForCurrentMode(void)
{
    StartSaveScreen((s8)GetBattleSaveSlot(gGameState.gameMode), &OpenModeSelectMenuAfterSave + 1);
}

/*
 * Starts the task that shows the victory message after a Field Training battle and then opens the
 * save screen.
 */
void StartVictoryMessageScreen(void)
{
    CreateTask(gVictoryMessageScript, 0);
}

/* Returns TRUE while the victory message screen task is active. */
u8 IsVictoryMessageScreenRunning(void)
{
    return IsTaskScriptRunning((s32)gVictoryMessageScript);
}

/* Starts the task that runs the Campaign ending screen and then opens the save screen. */
void StartCampaignEnding(void)
{
    CreateTask(gCampaignEndingScript, 0);
}

/* Returns TRUE while the task started by StartCampaignEnding is active. */
u8 IsCampaignEndingRunning(void)
{
    return IsTaskScriptRunning((s32)gCampaignEndingScript);
}

/*
 * If menu entry 0x15 has a visible submenu, enters that submenu and returns to its parent, probably
 * to update what the entry shows.
 */
void RefreshSubmenuEntry(void)
{
    if (HasVisibleSubmenu(0x15) != 0)
    {
        EnterSubmenu(0x15);
        ReturnToParentMenu();
    }
}

/*
 * Starts the task that opens the game mode menu afresh, with the remembered map selections reset.
 */
void OpenModeSelectMenu(void)
{
    CreateTask(gOpenModeSelectMenuScript, 0);
}

/*
 * Starts the task that shows the game mode menu again without resetting it; used as the end
 * function of screens opened from the menu.
 */
void ReopenModeSelectMenu(void)
{
    CreateTask(gReopenModeSelectMenuScript, 0);
}

/*
 * Menu action: backs up the progress flags, sets the default Versus rules, resets the map
 * selections and runs the multi-pak link screen, then returns to the mode menu.
 */
void OpenMultiPakLink_ModeSelect(void)
{
    BackupProgressFlags();
    SetDefaultVersusRules();
    ResetSavedMapSelections();
    StartScreenTask((s32 (*)())StartMultiPakLinkScreen, (s32)IsMultiPakLinkScreenActive,
                    (s32)ReopenModeSelectMenu);
}

/* Runs the single-pak link screen and then returns to the mode menu. */
void OpenSinglePakLink_ModeSelect(void)
{
    StartScreenTask((s32 (*)())StartSinglePakLinkScreen, (s32)IsSinglePakLinkScreenActive,
                    (s32)ReopenModeSelectMenu);
}

/*
 * Menu action that backs up the progress flags and runs the map trade screen, then returns to the
 * mode menu.
 */
void OpenMapTrade_ModeSelect(void)
{
    BackupProgressFlags();
    StartScreenTask((s32 (*)())StartMapTradeScreen, (s32)IsMapTradeScreenActive, (s32)ReopenModeSelectMenu);
}

/*
 * Called when the save screen closes; starts a task script whose first command leads to the script
 * that opens the mode menu.
 */
void OpenModeSelectMenuAfterSave(void)
{
    CreateTask(gOpenModeSelectMenuAfterSaveScript, 0);
}

/* Prepares a Versus match with a player count of 1; no known caller. */
void SetupOnePlayerVersus(void)
{
    SetupVersusPlayers(1);
}

/* Prepares a Versus match for 2 players; no known caller. */
void SetupTwoPlayerVersus(void)
{
    SetupVersusPlayers(2);
}

/* Prepares a Versus match for 3 players; no known caller. */
void SetupThreePlayerVersus(void)
{
    SetupVersusPlayers(3);
}

/* Menu action that prepares a Versus match for 4 players. */
void SetupFourPlayerVersus(void)
{
    SetupVersusPlayers(4);
}

/*
 * Sets the game mode to Versus and runs the match setup, returning to the mode menu when it ends.
 */
void StartVersus_ModeSelect(void)
{
    gGameState.gameMode = GAME_MODE_VERSUS;
    StartScreenTask((s32 (*)())StartMatchSetup, (s32)IsMatchSetupRunning, (s32)ReopenModeSelectMenu);
}

/*
 * Menu action for Versus: if there is a saved Versus game, starts loading the battle in save slot
 * 4, otherwise starts the match setup.
 */
void SelectVersus(void)
{
    if ((s8)gSavedGameFlags[3] != 0)
    {
        StartLoadBattleTask(4);
        return;
    }
    StartVersus_ModeSelect();
}

/*
 * Menu action for Field Training: if there is a saved game, starts loading the battle in its save
 * slot, otherwise starts Field Training.
 */
void SelectFieldTraining(void)
{
    if ((s8)gSavedGameFlags[0] != 0)
    {
        StartLoadBattleTask((u32)((s32)(GetBattleSaveSlot(0) << 0x18) >> 8) >> 0x10);
        return;
    }
    StartFieldTraining_MainMenu();
}

/*
 * Menu action for Campaign: backs up the campaign progress, then starts loading the saved battle
 * if its slot holds a valid one, otherwise starts the Campaign.
 */
void SelectCampaign(void)
{
    u8 saveSlot;

    saveSlot = GetBattleSaveSlot(1);
    BackupCampaignProgress();
    if ((GetBattleSaveFlag((s8)saveSlot) << 0x18) != 0 && (IsBattleSaveValid(saveSlot) << 0x18) != 0)
    {
        StartLoadBattleTask(saveSlot);
        return;
    }
    StartCampaign_MainMenu();
}
