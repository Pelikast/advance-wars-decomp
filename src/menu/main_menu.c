/*
 * Main menu of Advance Wars: the table of menu entries with their state callbacks, actions and
 * submenus, the actions that start each game mode, and the navigation between menus.
 */

#include "system.h"
#include "menu.h"
#include "editor.h"
#include "save.h"
#include "sound.h"

/* Byte offsets in the player progress record, declared elsewhere as a byte array. */
#define PROGRESS_SHOP_POINTS       0x14
#define PROGRESS_TOP_MENU_ENTRY    0x18
#define PROGRESS_STAGE             0x1d
#define PROGRESS_TRAINING_MAP      0x1f
#define PROGRESS_CAMPAIGN_MISSION  0x20
#define PROGRESS_ADVANCE_CAMPAIGN  0x21
#define PROGRESS_CAMPAIGN_COUNTERS 0x24

#define MENU_ID_MASK 0x7F

extern u8 gPlayerCOs[];
extern u8 gDefaultPlayerCOs[];
extern u8 gCampaignScript2;
extern struct MenuTreeEntry *gCurrentMainMenu;
extern struct MenuTreeEntry gMainMenuEntries[];

/* Layout of the player progress record, declared elsewhere as a byte array. */
struct PlayerProgress
{
    u8 filler00[0x14];
    s32 shopPoints;   /* 0x14 */
    u16 topMenuEntry; /* 0x18 */
    u8 filler1A[2];
    u8 campaignMission; /* 0x1c */
    u8 stage;           /* 0x1d */
    u8 filler1E;
    u8 trainingMap; /* 0x1f */
};

#define PROGRESS_SHOP_POINTS       0x14
#define PROGRESS_TOP_MENU_ENTRY    0x18
#define PROGRESS_STAGE             0x1d
#define PROGRESS_TRAINING_MAP      0x1f
#define PROGRESS_CAMPAIGN_MISSION  0x20
#define PROGRESS_ADVANCE_CAMPAIGN  0x21
#define PROGRESS_CAMPAIGN_COUNTERS 0x24

/* Size of one entry of a main menu table. */
#define MENU_ENTRY_SIZE 20
/* Id bit set on an entry that has a saved game to continue. */
#define MENU_ENTRY_SAVED_GAME 0x80

/* Byte offsets of controllers[] in struct GameState, player 1's controller being the second byte. */
#define GAME_STATE_CONTROLLERS        0x38
#define GAME_STATE_PLAYER1_CONTROLLER 0x39

/* Mask of the campaign counters at 0x24 that ResetCampaignProgress keeps. */
#define PROGRESS_CAMPAIGN_COUNTERS_MASK 0xFFF000FF
/* Highest campaign flag cleared by ResetCampaignProgress. */
#define LAST_CAMPAIGN_FLAG 18

/* gSavedGameFlags has one entry per mode plus the end marker; the modes are 0 to 3. */
#define SAVED_GAME_FLAGS_LAST 5
#define LAST_SAVED_GAME_MODE  3

/* Menu action of War Room: loads the saved War Room battle if there is one, otherwise starts a new one. */
void SelectWarRoom(void)
{
    if ((s8)gSavedGameFlags[2] != 0)
    {
        StartLoadBattleTask((s8)GetBattleSaveSlot(2));
        return;
    }
    StartWarRoom_MainMenu();
}

/*
 * Prepares a Versus match for playerCount players: stores the count, gives each player a default
 * CO, sets the controller of player 1 to 1 (human) and of the others to 2 (computer), then starts
 * Versus.
 */
void SetupVersusPlayers(u8 playerCount)
{
    s16 offset;
    u8 i;
    u8 *state;
    u8 *controllers;
    u8 *controller;

    gMatchSetupState->playerCount = playerCount;
    i = 1;
    state = (u8 *)&gGameState;
    controllers = state + GAME_STATE_CONTROLLERS;
    do
    {
        controller = (u8 *)(((u32)i) + ((u32)controllers));
        *controller = 0;
        i++;
    } while (i < (4 + 1));

    for (i = 1; i <= playerCount; i++)
    {
        gPlayerCOs[i] = gDefaultPlayerCOs[i - 1];
        if (i == 1)
        {
            offset = GAME_STATE_PLAYER1_CONTROLLER;
            state[offset] = i;
        }
        else
        {
            do
            {
            } while (0); /* needed to match */
            /* needed to match: the controller byte of the same player */
            (gPlayerCOs - 5)[i] = 2;
        }
    }

    StartVersus_ModeSelect();
}

/* Menu action of the War Room map selection screen: the parameters are only forwarded. */
void OpenWarRoomMapSelect(void)
{
    StartWarRoomMapSelect();
}

/*
 * Action of the first entry of the submenu that is probably Stats: sets game mode 4 and runs the
 * War Room map selection screen, then returns to the mode menu.
 */
void ShowWarRoomStats(void)
{
    gGameState.gameMode = 4;
    StartScreenTask((s32 (*)())((u8 *)StartWarRoomMapSelect + 1), (s32)((u8 *)IsWarRoomMapSelectActive + 1),
                    (s32)((u8 *)ReopenModeSelectMenu + 1));
}

/*
 * Action of the second entry of the submenu that is probably Stats: sets game mode 4 and runs the
 * campaign score screen, then returns to the mode menu.
 */
void ShowCampaignStats(void)
{
    gGameState.gameMode = 4;
    StartScreenTask((s32 (*)())((u8 *)StartCampaignScoreScreen + 1),
                    (s32)((u8 *)IsCampaignScoreScreenActive + 1), (s32)((u8 *)ReopenModeSelectMenu + 1));
}

/* Menu action of Battle Maps: starts the shop screen. The parameters are only forwarded. */
void OpenBattleMapsShop(void)
{
    StartShopScreen();
}

/* Menu action of Design Maps: fades out the music and starts the map editor with a fresh design. */
void OpenDesignMaps(void)
{
    FadeOutMusic();
    StartMapEditor(0);
}

/* Sets the game mode to 2 (War Room) and starts the War Room task script. */
void StartWarRoom_MainMenu(void)
{
    gGameState.gameMode = 2;
    CreateTask(&gWarRoomScript, 0);
}

/*
 * Sets the game mode to 0 (Field Training), builds its map list, picks the training map at the
 * saved position and starts the Field Training task script.
 */
void StartFieldTraining_MainMenu(void)
{
    gGameState.gameMode = GAME_MODE_FIELD_TRAINING;
    BuildMapListForGameMode(GAME_MODE_FIELD_TRAINING);
    gGameState.mapNumber = gMapList.mapNumbers[gPlayerProgress[PROGRESS_TRAINING_MAP]];
    CreateTask(&gFieldTrainingScript, 0);
}

/*
 * Clears the current campaign: mission position, Advance Campaign marker, the counters at 0x24 and
 * campaign flags 0 to 18.
 */
void ResetCampaignProgress(void)
{
    u8 *progress = gPlayerProgress;
    s32 flag;

    progress[PROGRESS_ADVANCE_CAMPAIGN] = 0;
    progress[PROGRESS_CAMPAIGN_MISSION] = 0;
    *(s32 *)(progress + PROGRESS_CAMPAIGN_COUNTERS) =
        (s32)(*(s32 *)(progress + PROGRESS_CAMPAIGN_COUNTERS) & PROGRESS_CAMPAIGN_COUNTERS_MASK);
    progress[PROGRESS_CAMPAIGN_COUNTERS] = 0;
    flag = 0;
    do
    {
        SetCampaignFlag(flag, 0);
        flag += 1;
    } while (flag <= LAST_CAMPAIGN_FLAG);
}

/*
 * Returns 1 if unlock flag 0 is set and Select is held, which chooses the harder Advance Campaign;
 * otherwise 0.
 */
s32 IsAdvanceCampaignRequested(void)
{
    if ((GetUnlockFlag(0) << 0x18) == 0 || !(gKeyState->held & KEY_SELECT))
        return 0;
    return 1;
}

/*
 * Menu action that resets the campaign, records whether the Advance Campaign was requested, backs
 * up the campaign progress and starts the campaign.
 */
void StartNewCampaign(void)
{
    u8 advanceRequested;

    ResetCampaignProgress();
    advanceRequested = IsAdvanceCampaignRequested();
    if (advanceRequested != 0)
    {
        u8 *progress = gPlayerProgress;
        progress += PROGRESS_ADVANCE_CAMPAIGN;
        *progress = 1;
    }
    else
    {
        u8 *progress = gPlayerProgress;
        progress += PROGRESS_ADVANCE_CAMPAIGN;
        *progress = advanceRequested;
    }
    BackupCampaignProgress();
    StartCampaign_MainMenu();
}

/*
 * Sets the game mode to 1 (Campaign), builds its map list, picks the map at the current mission
 * position and starts the campaign task script.
 */
void StartCampaign_MainMenu(void)
{
    gGameState.gameMode = GAME_MODE_CAMPAIGN;
    BuildMapListForGameMode(GAME_MODE_CAMPAIGN);
    gGameState.mapNumber = gMapList.mapNumbers[gPlayerProgress[PROGRESS_CAMPAIGN_MISSION]];
    CreateTask(&gCampaignScript2, 0);
}

/* Menu entry state callback that always returns 1, so the entry is always shown. */
s32 GetAlwaysVisibleEntryState(void)
{
    return 1;
}

/* State callback of the Versus continue entry: returns 1 only if a saved Versus battle exists. */
s32 CanContinueVersus(void)
{
    if (!(((u8 (*)(void))GetVersusEntryState)() != 2))
        return 1;
    return 0;
}

/*
 * State callback of the Field Training continue entry: returns 1 only if a saved Field Training
 * battle exists.
 */
s32 CanContinueFieldTraining(void)
{
    if (!(((u8 (*)(void))GetFieldTrainingEntryState)() != 2))
        return 1;
    return 0;
}

/*
 * State callback of the Campaign continue entry: returns 1 only if the Campaign is available and
 * has a game to continue.
 */
s32 CanContinueCampaign(void)
{
    if (!(((u8 (*)(void))GetCampaignEntryState)() != 2))
        return 1;
    return 0;
}

/*
 * State callback of the War Room continue entry: returns 1 only if the War Room is available and
 * has a saved battle.
 */
s32 CanContinueWarRoom(void)
{
    if (!(((u8 (*)(void))GetWarRoomEntryState)() != 2))
        return 1;
    return 0;
}

/* State of the Field Training menu entry: 1 for shown, 2 for shown with a saved game. */
s32 GetFieldTrainingEntryState(void)
{
    if (!((s8)gSavedGameFlags[0] == 0))
        return 2;
    return 1;
}

/*
 * State of the Campaign menu entry: 0 for hidden while the progress stage is 1 or less, 1 for
 * shown, 2 for shown with a game to continue.
 */
s32 GetCampaignEntryState(void)
{
    u8 *ptr = gPlayerProgress;

    if ((u32)ptr[PROGRESS_STAGE] <= 1U)
        return 0;
    if (!((s8)gSavedGameFlags[1] == 0))
        return 2;
    return 1;
}

/*
 * State of the War Room menu entry: 0 for hidden while the progress stage is 1 or less, 1 for
 * shown, 2 for shown with a saved battle.
 */
s32 GetWarRoomEntryState(void)
{
    u8 *ptr = gPlayerProgress;

    if ((u32)ptr[PROGRESS_STAGE] <= 1U)
        return 0;
    if (!((s8)gSavedGameFlags[2] == 0))
        return 2;
    return 1;
}

/* State of the Versus menu entry: 1 for shown, 2 for shown with a saved battle. */
s32 GetVersusEntryState(void)
{
    if (!((s8)gSavedGameFlags[3] == 0))
        return 2;
    return 1;
}

/* Always returns 1; probably a menu entry state callback that is no longer used. */
s32 ReturnOne_MainMenu(void)
{
    return 1;
}

/*
 * State of the menu entry that is probably Stats: 1 for shown once the progress stage exceeds 1,
 * otherwise 0 for hidden.
 */
s32 GetStatsEntryState(void)
{
    u8 *ptr = gPlayerProgress;

    if (!((u32)ptr[PROGRESS_STAGE] > 1U))
        return 0;
    return 1;
}

/*
 * State of the Battle Maps (shop) menu entry: 1 for shown if unlock flag 6 is set or the points
 * total is not zero, otherwise 0 for hidden.
 */
s32 GetBattleMapsEntryState(void)
{
    if ((GetUnlockFlag(6) << 0x18) == 0 && ((struct PlayerProgress *)gPlayerProgress)->shopPoints == 0)
        return 0;
    return 1;
}

/*
 * State of the Design Maps menu entry: 1 for shown once the progress stage exceeds 1, otherwise 0
 * for hidden.
 */
s32 GetDesignMapsEntryState(void)
{
    u8 *ptr = gPlayerProgress;

    if (!((u32)ptr[PROGRESS_STAGE] > 1U))
        return 0;
    return 1;
}

/* Finds the selected entry in the current main menu table and calls its action function. */
void RunSelectedMainMenuAction(void)
{
    u8 index;

    index = 0;
    if (gCurrentMainMenu[0].id != MENU_ITEMS_END)
    {
        do
        {
            if (gCurrentMainMenu[index].id == (gSelectedMenuEntry & MENU_ID_MASK))
                gCurrentMainMenu[index].action();
            index += 1;
        } while (gCurrentMainMenu[index].id != MENU_ITEMS_END);
    }
}

/*
 * Restores the selected top menu entry from the progress data, then records for each of the four
 * game modes whether there is a game to continue; the Campaign also counts if its mission position
 * is not zero.
 */
void UpdateSavedGameFlags(void)
{
    u8 i;
    u8 saveSlot;

    SetTopMenuEntry(((struct PlayerProgress *)gPlayerProgress)->topMenuEntry);

    for (i = 0; i <= SAVED_GAME_FLAGS_LAST; i++)
        gSavedGameFlags[i] = 0;

    for (i = 0; i <= LAST_SAVED_GAME_MODE; i++)
    {
        saveSlot = GetBattleSaveSlot(i);
        if (i == GAME_MODE_CAMPAIGN)
        {
            if ((((u8)GetBattleSaveFlag((s8)saveSlot) != 0) && ((u8)IsBattleSaveValid(saveSlot) != 0))
                || (gPlayerProgress[PROGRESS_CAMPAIGN_MISSION] != 0))
                gSavedGameFlags[i] = 1;
            else
                gSavedGameFlags[GAME_MODE_CAMPAIGN] = gPlayerProgress[PROGRESS_CAMPAIGN_MISSION];
        }
        else
        {
            saveSlot = GetBattleSaveSlot(i);
            if (((u8)GetBattleSaveFlag((s8)saveSlot) != 0) && ((u8)IsBattleSaveValid(saveSlot) != 0))
                gSavedGameFlags[i] = 1;
            else
                gSavedGameFlags[i] = 0;
        }
    }
}

/*
 * Fills the list with the ids of the visible entries of the menu table, setting bit 7 on those
 * with a saved game; a list of 1 to 4 entries is written twice, and 0xFF ends it.
 */
void BuildVisibleMenuEntries(struct MenuTreeEntry *entries, u8 *list)
{
    u8 i;
    u8 count;
    u8 state;
    struct MenuTreeEntry *entry;

    count = 0;
    i = 0;
    if (entries[0].id != MENU_ITEMS_END)
    {
        do
        {
            entry = (struct MenuTreeEntry *)(i * MENU_ENTRY_SIZE + (s32)entries);
            state = entry->getState();
            switch (state)
            {
            case 0:
            default:
                break;
            case 1:
                list[count++] = entry->id;
                break;
            case 2:
                list[count++] = entry->id | MENU_ENTRY_SAVED_GAME;
                break;
            }
            i++;
        } while (entries[i].id != MENU_ITEMS_END);
    }
    if ((u8)(count - 1) <= 3U)
    {
        for (i = 0; i < count; i++)
            list[count + i] = list[i];
        count += i;
    }
    list[count] = MENU_ITEMS_END;
}

/* Makes the top level of the main menu the current menu table. */
void SetRootMainMenu(void)
{
    gCurrentMainMenu = &gMainMenuEntries[0];
}

/* Makes the top level of the main menu current and builds its list of visible entries. */
void InitMainMenuEntries(void)
{
    gCurrentMainMenu = &gMainMenuEntries[0];
    BuildVisibleMenuEntries(&gMainMenuEntries[0], &gVisibleMenuEntries[0]);
}

/* Returns 1 if menu entry entryId has a submenu with at least one visible entry, otherwise 0. */
u8 HasVisibleSubmenu(u8 entryId)
{
    s32 buf[4];
    struct MenuTreeEntry *submenu;

    submenu =
        ((struct MenuTreeEntry *)(FindMenuEntryIndex(entryId) * MENU_ENTRY_SIZE + (s32)gCurrentMainMenu))
            ->submenu;
    if (submenu == NULL || (BuildVisibleMenuEntries(submenu, (u8 *)buf), ((u8 *)buf)[0] == MENU_ITEMS_END))
        return 0;
    return 1;
}

/*
 * Makes the submenu of entry entryId current, going straight through submenus with a single entry;
 * returns 1 if there is a choice to show, 0 if only one final entry remains.
 */
u8 EnterSubmenu(u8 entryId)
{
    struct MenuTreeEntry *submenu;

    submenu =
        ((struct MenuTreeEntry *)(FindMenuEntryIndex(entryId) * MENU_ENTRY_SIZE + (s32)gCurrentMainMenu))
            ->submenu;
    gCurrentMainMenu = submenu;
    BuildVisibleMenuEntries(submenu, gVisibleMenuEntries);
    if (gVisibleMenuEntries[0] == gVisibleMenuEntries[1])
    {
        if (((u8)HasVisibleSubmenu(gVisibleMenuEntries[0])) != 0)
            return EnterSubmenu(gVisibleMenuEntries[0]);
        return 0;
    }
    return 1;
}

/* Returns 1 if the current main menu table has a parent menu to go back to, otherwise 0. */
s32 HasParentMenu(void)
{
    if (!(gCurrentMainMenu->parentMenu != NULL))
        return 0;
    return 1;
}

/*
 * Makes the parent menu current and rebuilds its visible entries, skipping levels with a single
 * entry; returns 0 if there is no parent, otherwise 1.
 */
s32 ReturnToParentMenu(void)
{
    struct MenuTreeEntry *parent;

    parent = gCurrentMainMenu->parentMenu;
    if (parent == NULL)
        return 0;
    gCurrentMainMenu = parent;
    BuildVisibleMenuEntries(parent, gVisibleMenuEntries);
    if (gVisibleMenuEntries[0] == gVisibleMenuEntries[1]
        && ((u8)HasVisibleSubmenu(gVisibleMenuEntries[0])) != 0)
        ReturnToParentMenu();
    return 1;
}

/*
 * Returns the position of the entry with the given id (bit 7 ignored) in the current main menu
 * table, or 0 if it is not found.
 */
s32 FindMenuEntryIndex(u8 id)
{
    u8 index;
    u8 mask;

    index = 0;
    if (gCurrentMainMenu[0].id != MENU_ITEMS_END)
    {
        mask = id & MENU_ID_MASK;
        for (;;)
        {
            if (gCurrentMainMenu[index].id == mask)
                return index;
            index += 1;
            if (gCurrentMainMenu[index].id == MENU_ITEMS_END)
                return 0;
        }
    }
    return 0;
}
