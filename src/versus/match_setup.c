/*
 * Versus match setup: backs up the progress flags, sets the default rules and players, handles
 * the choice of COs, and loads and applies the chosen match settings.
 */

#include "system.h"
#include "text.h"
#include "co.h"
#include "menu.h"
#include "versus.h"
#include "link.h"
#include "save.h"

#define MAX_PLAYERS            4
#define DEFAULT_PROPERTY_FUNDS 1000
#define DEFAULT_STARTING_FUNDS 100000

/* View of the player progress: the animation option is stored as a halfword far inside it. */
struct PlayerProgressView
{
    u8 pad1A[0x1a];
    u16 animationOption;
};

extern u8 gDesignMapInfo[];
extern u8 gMapInfo2[];
extern const u8 gMatchSetupScript[];
extern struct ProgressFlags gProgressFlagsBackup;

#define END_OF_CO_LIST 0xFF /* closes the list of selectable CO numbers */

#define DESIGNED_MAP_FIRST       0xA4 /* maps 0xA4 to 0xAF are designed maps */
#define DESIGNED_MAP_BIAS        0x5C /* 256 - DESIGNED_MAP_FIRST: wraps the range to 0 to 11 */
#define DESIGNED_MAP_LAST_BIASED 0xB
#define DESIGN_MAP_ARMIES_STRIDE 32   /* bytes per map in gDesignMapInfo */
#define DESIGN_MAP_ARMIES_OFFSET 1    /* first army byte in a gDesignMapInfo entry */
#define MAP_INFO_ARMIES_STRIDE   60   /* bytes per map in gMapInfo2 */
#define OPEN_CAPTURE_LIMIT_BOUND 0x80 /* upper capture limit bound when the rules cannot be changed */

#define WEATHER_CLEAR 0
#define WEATHER_1     1
#define WEATHER_2     2

#define WEATHER_RULE_RANDOM    0 /* weather rules of struct MatchSetup */
#define WEATHER_RULE_CLEAR     1
#define WEATHER_RULE_WEATHER_2 2
#define WEATHER_RULE_WEATHER_1 3

#define WEATHER_MODE_CLEAR  0 /* weather modes of struct GameState */
#define WEATHER_MODE_RANDOM 1
#define WEATHER_MODE_CHOSEN 3

/* Backs up the player progress flags before a Versus battle. */
void BackupProgressFlags(void)
{
    gProgressFlagsBackup = gProgressFlags;
}

/* Puts the backed up progress flags back, for example after a Versus battle. */
void RestoreProgressFlags(void)
{
    gProgressFlags = gProgressFlagsBackup;
}

/*
 * Sets the game mode to Versus and the default rules: 1000 funds per property, no day or
 * capture limit, and default fog, weather and CO Power settings.
 */
void SetDefaultVersusRules(void)
{
    gGameState.gameMode = GAME_MODE_VERSUS;
    gGameState.fog = 1;
    gGameState.coPowersEnabled = 1;
    gGameState.coPowerRule = 1;
    gGameState.weatherMode = 1;
    gGameState.weather = 0;
    gGameState.nextWeather = 0;
    gGameState.defaultWeather = 0;
    gGameState.dayLimit = 0;
    gGameState.propertyFunds = DEFAULT_PROPERTY_FUNDS;
    gGameState.captureLimit = 0;
    if (gGameState.linkPlay)
        gGameState.animationOption = 1;
}

/*
 * Resets the game settings while keeping the music option, clears who controls each of the four
 * players and sets default fog, weather and CO Power options.
 */
void ResetMatchSettings(void)
{
    u8 musicOption;

    musicOption = gGameState.musicOption;
    ResetGameSettings();
    gGameState.musicOption = musicOption;
    gGameState.controllers[1] = CONTROLLER_NONE;
    gGameState.controllers[2] = CONTROLLER_NONE;
    gGameState.controllers[3] = CONTROLLER_NONE;
    gGameState.controllers[4] = CONTROLLER_NONE;
    gGameState.fog = 1;
    gGameState.coPowersEnabled = 1;
    gGameState.coPowerRule = 1;
    gGameState.weather = 0;
    gGameState.weatherMode = 1;
    gGameState.unk00 = 1;
}

/* Closes the menu and sets the number of players in the match setup to 2. */
void ChooseTwoPlayers(void)
{
    CloseMenu();
    gMatchSetupState->playerCount = 2;
}

/* Closes the menu and sets the number of players in the match setup to 3. */
void ChooseThreePlayers(void)
{
    CloseMenu();
    gMatchSetupState->playerCount = 3;
}

/* Closes the menu and sets the number of players in the match setup to 4. */
void ChooseFourPlayers(void)
{
    CloseMenu();
    gMatchSetupState->playerCount = 4;
}

/*
 * Cancel action of the player count menu: closes the menu, reopens the multi-pak link screen and
 * sets the flag tested by the task script.
 */
void CancelPlayerCountChoice(void)
{
    CloseMenu();
    ReopenMultiPakLinkScreen();
    gScriptCancelRequested = 1;
}

/* Empty function that follows the player count menu actions. */
void Unused_MatchSetup1(void)
{
}

/*
 * Match setup step: marks the players up to the player count as local humans and the others as
 * absent, then sets 100000 funds for each player and 1000 funds per property.
 */
void SetDefaultPlayerSettings(void)
{
    u8 playerCount;
    u8 i;
    u8 j;
    u8 k;

    playerCount = gMatchSetupState->playerCount;
    for (i = 1; i <= playerCount; i++)
        gPlayerControllers[i] = CONTROLLER_HUMAN;
    for (j = playerCount + 1; j <= MAX_PLAYERS; j++)
        gPlayerControllers[j] = CONTROLLER_NONE;
    for (k = 1; k <= MAX_PLAYERS; k++)
    {
        gGameState.startingFunds[k] = DEFAULT_STARTING_FUNDS;
        gGameState.propertyFunds = DEFAULT_PROPERTY_FUNDS;
    }
}

/*
 * Match setup step: sets up the backgrounds, loads the cursor, window and player count graphics,
 * and shows the shared menu picture.
 */
void InitMatchSetupScreen(void)
{
    SetupBackgrounds(&gDefaultBackgroundSetup);
    LoadCursorGraphics();
    LoadWindowGraphics(0);
    ShowMenuBackground();
    LoadPlayerCountCharacters(0);
}

/* Empty function referenced by the match setup script. */
void MatchSetupStub(void)
{
}

/* Sets the player currently choosing a CO back to the first one (0). */
void ResetCoSelectionPlayer(void)
{
    gMatchSetupState->coSelectionPlayer = 0;
}

/* Clears the update function of a task; no known caller. */
void StopTaskUpdate_MatchSetup1(struct Task *task)
{
    task->updateFunction = 0;
}

/*
 * After a CO choice, stores the CO of the current player and moves to the next one, or goes back
 * one player if the choice was cancelled; leaves the script flag set while another choice must be
 * made.
 */
void StoreCoChoiceAndAdvance(void)
{
    if (*(volatile s16 *)&gScriptCancelRequested != 0)
    {
        if (gMatchSetupState->coSelectionPlayer != 0)
            gMatchSetupState->coSelectionPlayer--;
        else
            *(volatile s16 *)&gScriptCancelRequested = 0;
    }
    else
    {
        gGameState.cos[gMatchSetupState->coSelectionPlayer + 1] = gCoSelectionIndex;
        gMatchSetupState->coSelectionPlayer++;
        if (gMatchSetupState->coSelectionPlayer != gMatchSetupState->playerCount)
            *(volatile s16 *)&gScriptCancelRequested = 1;
    }
}

/*
 * Sets the script flag to 1 if the current player index has not reached the number of players,
 * which after the CO choices probably means the first player cancelled.
 */
void CheckCoSelectionCancelled(void)
{
    if (gMatchSetupState->coSelectionPlayer != gMatchSetupState->playerCount)
        gScriptCancelRequested = 1;
}

/* Empty function with no known caller. */
void Unused_MatchSetup2(void)
{
}

/* Clears the update function of a task; no known caller. */
void StopTaskUpdate_MatchSetup2(struct Task *task)
{
    task->updateFunction = 0;
}

/*
 * Match setup step, listed after the one that applies the settings: gives the players without a
 * controller to the computer, passing the two arguments on to FillEmptyPlayersWithComputer.
 */
void FillMatchWithComputerPlayers(void *arg0, void *arg1)
{
    ((void *(*)(void *, void *))FillEmptyPlayersWithComputer)(arg0, arg1);
}

/* Clears the update function of a task; no known caller. */
void StopTaskUpdate_MatchSetup3(struct Task *task)
{
    task->updateFunction = 0;
}

/*
 * Before the CO selection screen, tells it which player is choosing: the current player index plus
 * 1.
 */
void SetCoSelectionPlayerNumber(void)
{
    gCoSelectionIndex = gMatchSetupState->coSelectionPlayer + 1;
}

/*
 * Fills the match setup structure from the game state and the map: fog, CO Powers, animation
 * option, day limit, funds, weather, capture limit and its bounds, controllers, teams, armies,
 * COs and player count.
 */
void LoadMatchSettings(struct MatchSetup *setup)
{
    u8 i, j;
    s32 weatherRule;

    setup->fog = gGameState.fog;
    setup->coPowerRule = gGameState.coPowerRule;
    setup->dayLimit = gGameState.dayLimit;
    setup->propertyFunds = gGameState.propertyFunds;
    setup->captureLimit = gGameState.captureLimit;
    if (gGameState.linkPlay != 0)
        setup->animationOption = 1;
    else
        setup->animationOption = ((struct PlayerProgressView *)gPlayerProgress)->animationOption;
    if (gGameState.weatherMode == WEATHER_MODE_RANDOM)
    {
        weatherRule = WEATHER_RULE_RANDOM;
    }
    else
    {
        weatherRule = gGameState.defaultWeather;
        switch (weatherRule)
        {
        case WEATHER_2:
            break;
        case WEATHER_CLEAR:
        default:
            weatherRule = WEATHER_RULE_CLEAR;
            break;
        case WEATHER_1:
            weatherRule = WEATHER_RULE_WEATHER_1;
            break;
        }
    }
    setup->weatherRule = weatherRule;
    setup->selectableCoCount = BuildSelectableCoList();
    setup->selectableCos = (u8 *)GetSelectableCoList();

    for (i = 0; i < 4; i++)
    {
        setup->controllers[i] = gGameState.controllers[i + 1];
        setup->teams[i] = gGameState.teams[i + 1];
    }

    if (setup->isViewOnly == 1)
    {
        setup->animationOption = gGameState.animationOption;
        for (i = 0; i < 4; i++)
            setup->cos[i] = gPlayers[i + 1].co;
        for (i = 0; i < 4; i++)
            setup->armies[i] = gPlayers[i + 1].army;
        setup->playerCount = GetCurrentMapPlayerCount();
        setup->minCaptureLimit = 0;
        setup->maxCaptureLimit = OPEN_CAPTURE_LIMIT_BOUND;
    }
    else
    {
        for (i = 0; i < 4; i++)
        {
            for (j = 0; gSelectableCos[j] != END_OF_CO_LIST; j++)
            {
                if (gSelectableCos[j] == gGameState.cos[i + 1])
                {
                    setup->coChoices[i] = j;
                    break;
                }
            }
        }
        if ((u8)(gGameState.mapNumber + DESIGNED_MAP_BIAS) <= DESIGNED_MAP_LAST_BIASED)
        {
            for (i = 0; i < 4; i++)
            {
                u8 *armies = setup->armies;
                s32 offset = (gGameState.mapNumber - DESIGNED_MAP_FIRST) * DESIGN_MAP_ARMIES_STRIDE
                             + DESIGN_MAP_ARMIES_OFFSET;
                armies[i] = gDesignMapInfo[i + offset];
            }
        }
        else
        {
            for (i = 0; i < 4; i++)
            {
                u8 *armies = setup->armies;
                s32 offset = gGameState.mapNumber * MAP_INFO_ARMIES_STRIDE;
                armies[i] = gMapInfo2[i + offset];
            }
        }
        setup->playerCount = GetMapPlayerCount(gGameState.mapNumber);
        GetCaptureLimitBounds(&setup->minCaptureLimit, &setup->maxCaptureLimit);
    }
}

/*
 * Copies the rules, animation option, COs, controllers, armies, teams and weather chosen on the
 * setup screens from the work area into the game state.
 */
void ApplyMatchSettings(void)
{
    u8 i;
    u8 weatherRule;

    gGameState.animationOption = gScreenWork2->animationOption;
    ((struct PlayerProgressView *)gPlayerProgress)->animationOption = gScreenWork2->animationOption;
    gGameState.fog = gScreenWork2->fog;
    gGameState.dayLimit = gScreenWork2->dayLimit;
    gGameState.propertyFunds = gScreenWork2->propertyFunds;
    gGameState.captureLimit = gScreenWork2->captureLimit;
    gGameState.coPowerRule = gScreenWork2->coPowerRule;

    for (i = 0; i <= 3; i++)
    {
        gGameState.cos[i + 1] = gScreenWork2->cos[i];
        gGameState.controllers[i + 1] = gScreenWork2->controllers[i];
        gGameState.armies[i + 1] = gScreenWork2->armies[i];
        gGameState.teams[i + 1] = gScreenWork2->teams[i];
    }

    weatherRule = gScreenWork2->weatherRule;
    switch (weatherRule)
    {
    case WEATHER_RULE_RANDOM:
        gGameState.weatherMode = WEATHER_MODE_RANDOM;
        gGameState.weather = weatherRule;
        gGameState.nextWeather = weatherRule;
        gGameState.defaultWeather = weatherRule;
        break;
    case WEATHER_RULE_WEATHER_2:
        gGameState.weatherMode = WEATHER_MODE_CHOSEN;
        gGameState.weather = weatherRule;
        gGameState.nextWeather = weatherRule;
        gGameState.defaultWeather = weatherRule;
        break;
    case WEATHER_RULE_WEATHER_1:
        gGameState.weatherMode = weatherRule;
        gGameState.weather = WEATHER_1;
        gGameState.nextWeather = WEATHER_1;
        gGameState.defaultWeather = WEATHER_1;
        break;
    case WEATHER_RULE_CLEAR:
    default:
        gGameState.weatherMode = WEATHER_MODE_CLEAR;
        gGameState.weather = WEATHER_CLEAR;
        gGameState.nextWeather = WEATHER_CLEAR;
        gGameState.defaultWeather = WEATHER_CLEAR;
        break;
    }
}

/*
 * Starts the task that runs the match setup script (player settings, CO choices, applying the
 * settings).
 */
void StartMatchSetup(void)
{
    CreateTask(gMatchSetupScript, 0);
}

/* Returns 1 while a task started with the match setup script exists, otherwise 0. */
u32 IsMatchSetupRunning(void)
{
    s32 invertedTask;

    invertedTask = ~FindTaskByScript(&gMatchSetupScript);
    return (u32)((0 - invertedTask) | invertedTask) >> 0x1F;
}
