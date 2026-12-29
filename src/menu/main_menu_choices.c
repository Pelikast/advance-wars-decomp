/*
 * Main menu choices: start each game mode, resume a saved battle, open the shop, map select and
 * link screens, and load the graphics of the main menu.
 */

#include "system.h"
#include "text.h"
#include "menu.h"
#include "link.h"
#include "save.h"
#include "misc.h"

#define GAME_MODE_DESIGN_MAPS 5

/* Scripts started by the menu choices that are not shared with other files. */
extern u8 gCampaignScript;
extern u8 gVersusScript;

/*
 * Menu choice: sets the game mode to Field Training, closes the menu, shows the scrolling menu
 * background and starts the Field Training script.
 */
void StartFieldTraining(void)
{
    gGameState.gameMode = GAME_MODE_FIELD_TRAINING;
    CloseMenu();
    ShowScrollingMenuBackground();
    CreateTask(&gFieldTrainingScript, 0);
}

/*
 * Menu choice: sets the game mode to Campaign, closes the menu, shows the scrolling menu
 * background and starts the Campaign script.
 */
void StartCampaign(void)
{
    gGameState.gameMode = GAME_MODE_CAMPAIGN;
    CloseMenu();
    ShowScrollingMenuBackground();
    CreateTask(&gCampaignScript, 0);
}

/*
 * Menu choice: sets the game mode to War Room, closes the menu, shows the scrolling menu
 * background and starts the War Room script.
 */
void StartWarRoom(void)
{
    gGameState.gameMode = GAME_MODE_WAR_ROOM;
    CloseMenu();
    ShowScrollingMenuBackground();
    CreateTask(&gWarRoomScript, 0);
}

/*
 * Menu choice: sets the game mode to Versus, closes the menu, shows the scrolling menu background
 * and starts the Versus script.
 */
void StartVersus(void)
{
    gGameState.gameMode = GAME_MODE_VERSUS;
    CloseMenu();
    ShowScrollingMenuBackground();
    CreateTask(&gVersusScript, 0);
}

/*
 * Menu choice: closes the menu and starts loading the saved battle of the current game mode.
 */
void ResumeSavedBattle(void)
{
    s32 saveSlot;

    CloseMenu();
    saveSlot = GetBattleSaveSlot(gGameState.gameMode);
    StartLoadBattleTask((s8)saveSlot);
}

/* Menu choice that only closes the menu, without starting anything. */
void CloseMenuWithoutAction(void)
{
    CloseMenu();
}

/* Menu choice: closes the menu and starts the shop screen. */
void OpenShop(void)
{
    CloseMenu();
    StartShopScreen();
}

/* Menu choice: closes the menu and starts the map selection screen. */
void OpenMapSelect(void)
{
    CloseMenu();
    StartMapSelect();
}

/*
 * Menu choice: sets the game mode to Design Maps, closes the menu and starts the script that
 * opens the map editor.
 */
void StartDesignMaps(void)
{
    gGameState.gameMode = GAME_MODE_DESIGN_MAPS;
    CloseMenu();
    CreateTask(&gMapEditorSetupScript, 0);
}

/* Menu choice: closes the menu and starts the multi-pak link screen. */
void OpenMultiPakLink(void)
{
    CloseMenu();
    ReopenMultiPakLinkScreen();
}

/* Menu choice: closes the menu and starts the map setup task script. */
void ChooseMapSetup(void)
{
    CloseMenu();
    ((s32 (*)(s32))StartMapSetupTask)(1);
}

/*
 * Shows backgrounds 0 and 2 and loads the cursor, main menu character and neutral window
 * graphics.
 */
void LoadMainMenuGraphics(void)
{
    gDispCnt.showBg0 = 1;
    gDispCnt.showBg2 = 1;
    LoadCursorGraphics();
    LoadMainMenuCharacters(0);
    LoadWindowGraphics(0);
}
