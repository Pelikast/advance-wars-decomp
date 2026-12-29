/*
 * Turn state machine: match settings and setup, the state step run each frame, the turn handover
 * screen, daily phases, and the counters that hold up map input.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "link.h"
#include "ai.h"
#include "title.h"
#include "sound.h"
#include "lib.h"

/* States of gTurnState, in the order the turn goes through them. */
enum
{
    TURN_STATE_NONE = 0,
    TURN_STATE_CHECK_DAY_LIMIT = 1,
    TURN_STATE_START_HANDOVER = 2,
    TURN_STATE_UPDATE_HANDOVER = 3,
    TURN_STATE_WAIT_MUSIC_FADE = 4,
    TURN_STATE_PLAYER_INPUT = 5,
    TURN_STATE_AI_TURN = 6,
    TURN_STATE_DAILY_FUEL = 7,
    TURN_STATE_DAILY_SUPPLY = 8,
    TURN_STATE_GIVE_CONTROL = 10,
    TURN_STATE_TURN_PRESENTATION = 11,
    TURN_STATE_DAY_BANNER = 12,
    TURN_STATE_RESUME_SAVED = 13,
    TURN_STATE_MATCH_END = 14,
    TURN_STATE_BATTLE_END = 15,
    TURN_STATE_REMOTE_PLAYER = 16,
    TURN_STATE_MAP_SUBSCREEN = 17
};

/* Part of the saved player progress used here: the options word at 0x1a. */
struct PlayerProgress
{
    u8 filler[0x1a];
    u16 options;
};

extern u8 *gArmyNames[];
extern struct TargetListEntry *gCellListBuffer;
extern u8 gNextPhaseText[];
extern u8 gPressAButtonText[];
extern u16 gPressButtonBounceOffsets[];

#define DEFAULT_PROPERTY_FUNDS  1000
#define DEFEAT_REASON_DAY_LIMIT 0x40 /* given to SetPlayerDefeated when the day limit is reached */
#define TEXT_CHARACTER_WIDTH    8

#define TURN_HANDOVER_PHASE_TEXT_Y 56
#define TURN_HANDOVER_ARMY_NAME_Y  78
#define TURN_HANDOVER_PROMPT_Y     104
#define PROMPT_BOUNCE_FRAME_STEP   3
#define PROMPT_BOUNCE_OFFSET_COUNT 10

#define ARMY_ICON_SPRITE_PICTURE     0x14D  /* sprite picture of the army icon in the handover screen */
#define ARMY_ICON_SPRITE_ATTRIBUTES  0x314D /* tile and palette attributes of that icon */
#define ARMY_ICON_WIDTH              16
#define TURN_HANDOVER_PALETTE_OFFSET 0x260
#define TURN_HANDOVER_PALETTE_SIZE   32

#define DEFEAT_REASON_DAY_LIMIT 0x40 /* given to SetPlayerDefeated when the day limit is reached */

/*
 * Runs the step for the current turn state each frame, unless a menu, an effect or a moving unit
 * holds up the map, and shows the CO panel during a computer player's turn.
 */
void UpdateTurnState(void)
{
    if (*(s16 *)&gMapInputLockCount == 0 && gIsUnitMoving == 0)
    {
        switch (*(u16 *)&gTurnState)
        {
        case TURN_STATE_CHECK_DAY_LIMIT:
            CheckDayLimit();
            break;
        case TURN_STATE_START_HANDOVER:
            StartTurnHandover();
            break;
        case TURN_STATE_UPDATE_HANDOVER:
            UpdateTurnHandover();
            break;
        case TURN_STATE_WAIT_MUSIC_FADE:
            WaitForTurnMusicFadeOut();
            break;
        case TURN_STATE_TURN_PRESENTATION:
            StartTurnPresentation();
            break;
        case TURN_STATE_DAY_BANNER:
            StartDayBannerPhase();
            break;
        case TURN_STATE_DAILY_FUEL:
            StartDailyFuelPhase();
            break;
        case TURN_STATE_DAILY_SUPPLY:
            StartDailySupplyPhase();
            break;
        case TURN_STATE_GIVE_CONTROL:
            GiveControlToActivePlayer();
            break;
        case TURN_STATE_PLAYER_INPUT:
            UpdateMapInput();
            break;
        case TURN_STATE_AI_TURN:
            if (gAiTurnLockCount == 0)
            {
                UpdateAiTurn();
            }
            break;
        case TURN_STATE_REMOTE_PLAYER:
            UpdateRemotePlayerTurn();
            break;
        case TURN_STATE_RESUME_SAVED:
            ResumeSavedTurnState();
            break;
        case TURN_STATE_MATCH_END:
            SetTurnStateMatchEnd();
            break;
        case TURN_STATE_BATTLE_END:
            StartBattleEndWhenReady();
            break;
        case TURN_STATE_MAP_SUBSCREEN:
            ReturnFromMapSubscreen();
            return;
        case TURN_STATE_NONE:
            break;
        }
    }
    if (gTurnState == TURN_STATE_AI_TURN || gSavedTurnState == TURN_STATE_AI_TURN)
    {
        if (FindTaskByScript((s32)&gMapScrollTask) != -1 || *(s16 *)&gMapInputLockCount == 0)
        {
            QueueCoPanel(3);
        }
    }
}

/*
 * Restores the default match settings, then sets the animation option for the game mode and, in
 * modes 1 and 2, makes player 1 human and the others computer players.
 */
void SetUpMatchSettingsForGameMode(void)
{
    struct GameState *state;
    s32 mode;
    s32 signedMode;

    SetDefaultMatchSettings();
    state = &gGameState;
    mode = state->gameMode;
    if (mode == GAME_MODE_FIELD_TRAINING)
    {
        state->animationOption = 1;
    }
    else
    {
        signedMode = mode;
        if (signedMode >= 0 && mode <= GAME_MODE_WAR_ROOM)
        {
            state->animationOption = ((struct PlayerProgress *)gPlayerProgress)->options;
            state->controllers[1] = CONTROLLER_HUMAN;
            state->controllers[2] = CONTROLLER_COMPUTER;
            state->controllers[3] = CONTROLLER_COMPUTER;
            state->controllers[4] = CONTROLLER_COMPUTER;
        }
        else
        {
            gGameState.animationOption = ((struct PlayerProgress *)gPlayerProgress)->options;
        }
    }
}

/*
 * Sets the default rules of a match: controllers, armies, COs, teams, no day or capture limit,
 * 1000 funds per property, no fog, clear weather, and CO Powers allowed only in game modes 2 and
 * 3.
 */
void SetDefaultMatchSettings(void)
{
    gIntelMenuRow = 0;
    gOptionsMenuRow = 0;
    gGameState.controllers[1] = CONTROLLER_HUMAN;
    gGameState.controllers[2] = CONTROLLER_HUMAN;
    gGameState.controllers[3] = CONTROLLER_HUMAN;
    gGameState.controllers[4] = CONTROLLER_HUMAN;
    gGameState.armies[1] = 1;
    gGameState.armies[2] = 2;
    gGameState.armies[3] = 3;
    gGameState.armies[4] = 4;
    gGameState.cos[1] = 1;
    gGameState.cos[2] = 2;
    gGameState.cos[3] = 4;
    gGameState.cos[4] = 3;
    ResetPlayerTeams();
    gGameState.dayLimit = 0;
    gGameState.captureLimit = 0;
    gGameState.propertyFunds = DEFAULT_PROPERTY_FUNDS;
    gGameState.unk24 = 0;
    gGameState.startingFunds[1] = 0;
    gGameState.startingFunds[2] = 0;
    gGameState.startingFunds[3] = 0;
    gGameState.startingFunds[4] = 0;
    gGameState.fog = 0;
    gGameState.defaultWeather = 0;
    gGameState.weather = 0;
    gGameState.weatherMode = 0;
    gGameState.nextWeather = 0;
    gGameState.defeatConditions = 3;
    gGameState.showsMapInfoPanel = 1;
    gGameState.fixedLuck = 0;
    gGameState.coPowerRule = 1;
    gGameState.animationOption = ((struct PlayerProgress *)gPlayerProgress)->options;
    switch (gGameState.gameMode)
    {
    case GAME_MODE_WAR_ROOM:
    case GAME_MODE_VERSUS:
        gGameState.coPowersEnabled = 1;
        break;
    default:
        gGameState.coPowersEnabled = 0;
        break;
    }
}

/* Clears the link play flag of the match settings. */
void ClearLinkMatchFlag(void)
{
    gGameState.linkPlay = 0;
}

/*
 * Puts the game settings back to their starting values: music on, game mode 3 (Versus), map 1,
 * default match rules, no link match and animation option 1.
 */
void ResetGameSettings(void)
{
    struct GameState *state = &gGameState;

    state->musicOption = 1;
    state->gameMode = GAME_MODE_VERSUS;
    state->mapNumber = 1;
    SetDefaultMatchSettings();
    ClearLinkMatchFlag();
    state->animationOption = 1;
}

/*
 * Points the target list and the capturable property list to their shared buffer, resets the
 * action rules and loads the terrain type of each tile.
 */
void InitMapWorkData(void)
{
    gTargetList = gCellListBuffer;
    gAiTargetList = (s32)gCellListBuffer;
    ResetActionRules(0);
    LoadTileTerrainTypes();
}

/*
 * Prepares a new match on the selected map: resets the match state, loads the map, sets up
 * players, weather and properties, then prepares the first turn.
 */
void SetUpMatch(void)
{
    ResetMatchState();
    LoadMap(gGameState.mapNumber);
    InitMatchPlayersAndWeather();
    InitMapProperties();
    SetUpPlayerTurn();
}

/*
 * Tells whether the map must be hidden between turns: a Versus match with fog on one console, with
 * human players in different teams.
 */
u8 IsTurnHandoverScreenNeeded(void)
{
    u8 i;
    u8 humanTeam;
    s32 foundHumanPlayer;

    if (gGameState.linkPlay == 0 && gGameState.fog != 0 && gGameState.gameMode == GAME_MODE_VERSUS)
    {
        foundHumanPlayer = 0;
        for (i = 1; i <= 4; i++)
        {
            if (IsPlayerInGame(i))
            {
                if (foundHumanPlayer != 0)
                {
                    if (gPlayers[i].controller == CONTROLLER_HUMAN && humanTeam != gPlayers[i].team)
                    {
                        return 1;
                    }
                }
                else
                {
                    if (gPlayers[i].controller == CONTROLLER_HUMAN)
                    {
                        humanTeam = gPlayers[i].team;
                        foundHumanPlayer = 1;
                    }
                }
            }
        }
    }
    return 0;
}

/*
 * Turn state step: when the last player ends the final day allowed, defeats the players with a
 * lower property count than the best one and ends the match; otherwise goes to turn state 2.
 */
void CheckDayLimit(void)
{
    u32 bestPropertyCount;
    u8 propertyCount;
    u8 player;
    u8 otherPlayer;

    PauseEvents();
    if (gGameState.dayLimit == 0 || ((u8 (*)(void))IsLastPlayerOfDay)() == 0
        || gGameState.dayLimit != gCurrentDay)
    {
        gTurnState = TURN_STATE_START_HANDOVER;
    }
    else
    {
        ResumeEvents();
        bestPropertyCount = 0;
        player = 1;
        do
        {
            if (IsPlayerInGame(player))
            {
                propertyCount = gPlayers[player].propertyCount;
                if (bestPropertyCount < (u32)propertyCount)
                {
                    bestPropertyCount = (u32)propertyCount;
                }
            }
            player += 1;
        } while ((u32)player <= 4U);
        otherPlayer = 1;
        do
        {
            if (IsPlayerInGame(otherPlayer) && bestPropertyCount > (u32)gPlayers[otherPlayer].propertyCount)
            {
                SetPlayerDefeated(otherPlayer, DEFEAT_REASON_DAY_LIMIT);
            }
            otherPlayer += 1;
        } while ((u32)otherPlayer <= 4U);
        ClearDefeatOfSurvivingTeams();
        StartMatchEnd();
        gTurnState = TURN_STATE_MATCH_END;
    }
}

/*
 * Turn state step: closes the map view if the next player must not see it, restores the background
 * order and goes to turn state 3.
 */
void StartTurnHandover(void)
{
    if (IsTurnHandoverScreenNeeded())
    {
        StartMapClosingTransition();
    }
    SetDefaultLayers();
    PauseEvents();
    gTurnState = TURN_STATE_UPDATE_HANDOVER;
}

/* Returns the x position that centres the text on the screen, at 8 pixels per character. */
u32 GetCenteredTextX(u8 *text)
{
    return ((u32)(SCREEN_WIDTH - GetStringLength(text) * TEXT_CHARACTER_WIDTH)) >> 1;
}

/* Draws the text centred on the screen at height y. */
void DrawCenteredText(u32 y, u8 *text)
{
    ((s32 (*)(u16, u16, u8 *))DrawDebugString)(GetCenteredTextX(text), y, text);
}

/* Draws the army name centred at height y, with the same 16x16 icon on both sides. */
void DrawCenteredArmyName(s32 y, u8 *armyName)
{
    s32 x;

    x = GetCenteredTextX(armyName);
    DrawCenteredText(y, armyName);
    DrawSprite((s16)(x - ARMY_ICON_WIDTH), y - 4, &gSprite16x16, ARMY_ICON_SPRITE_ATTRIBUTES);
    DrawSprite((s16)(x + GetStringLength(armyName) * TEXT_CHARACTER_WIDTH), y - 4, &gSprite16x16,
               ARMY_ICON_SPRITE_ATTRIBUTES);
}

/*
 * Turn state step: if needed, shows the NEXT PHASE screen with the next army until A is pressed,
 * then makes the next player active, begins the turn, ends that player's CO Power, redraws the map
 * and fades out the music.
 */
void UpdateTurnHandover(void)
{
    s32 army;
    u16 nextPlayer;
    u8 *playerBase;
    struct Player *player;

    if (IsTurnHandoverScreenNeeded())
    {
        nextPlayer = GetNextPlayer(gActivePlayer);
        playerBase = (u8 *)gPlayers;
        player = (struct Player *)(nextPlayer * sizeof(struct Player));
        player = (struct Player *)((s32)player + (s32)playerBase);
        LoadSpritePicture(ARMY_ICON_SPRITE_PICTURE, army = player->army - 1);
        LoadPalette(&gSpritePalettes
                        + gSpriteGraphicsInfo[army].data.picture.palette * TURN_HANDOVER_PALETTE_SIZE,
                    TURN_HANDOVER_PALETTE_OFFSET, TURN_HANDOVER_PALETTE_SIZE);
        DrawCenteredText(TURN_HANDOVER_PHASE_TEXT_Y, (s32)gNextPhaseText);
        DrawCenteredArmyName(TURN_HANDOVER_ARMY_NAME_Y,
                             (s32)gArmyNames[gPlayers[GetNextPlayer(gActivePlayer)].army]);
        DrawCenteredText(
            gPressButtonBounceOffsets[gFrameCounter / PROMPT_BOUNCE_FRAME_STEP % PROMPT_BOUNCE_OFFSET_COUNT]
                + TURN_HANDOVER_PROMPT_Y,
            (s32)gPressAButtonText);
        if (!(gKeyState->pressed & KEY_A))
        {
            return;
        }
    }
    AdvanceToNextPlayer();
    BeginPlayerTurn();
    ClearCoPowerActive(gActivePlayer);
    RedrawMap();
    BuildAllPropertyGroups();
    if (IsTurnHandoverScreenNeeded())
    {
        StartMapOpeningTransition();
    }
    DoNothingOnTurnChange();
    FadeOutMusic();
    gTurnState = TURN_STATE_WAIT_MUSIC_FADE;
}

/* Empty function called when the turn passes to the next player. */
void DoNothingOnTurnChange(void)
{
}

/*
 * Turn state step skipped on day 1: starts the daily fuel consumption of the active army, then
 * goes to turn state 8.
 */
void StartDailyFuelPhase(void)
{
    StartDailyFuelConsumption();
    gTurnState = TURN_STATE_DAILY_SUPPLY;
}

/*
 * Turn state step at the start of every turn: starts the daily supply of the active army's units,
 * then goes to turn state 0xA.
 */
void StartDailySupplyPhase(void)
{
    StartDailySupply();
    gTurnState = TURN_STATE_GIVE_CONTROL;
}

/*
 * Turn state step: picks the next state from the controller of the active player: map input for a
 * local human, the AI for the computer, the turn of another console for the other controllers.
 */
void GiveControlToActivePlayer(void)
{
    QueueCoPanel(0);
    switch (gPlayers[gActivePlayer].controller)
    {
    case CONTROLLER_HUMAN:
        gTurnState = TURN_STATE_PLAYER_INPUT;
        break;
    case CONTROLLER_COMPUTER:
        if (gGameState.linkPlay != 0 && GetLocalLinkPlayer() != 0)
        {
            gTurnState = TURN_STATE_REMOTE_PLAYER;
        }
        else
        {
            gAiState = 0;
            gTurnState = TURN_STATE_AI_TURN;
        }
        break;
    case 3:
        gTurnState = TURN_STATE_REMOTE_PLAYER;
        break;
    case 4:
        gTurnState = TURN_STATE_REMOTE_PLAYER;
        break;
    case 5:
        gTurnState = TURN_STATE_REMOTE_PLAYER;
        break;
    case 6:
        gTurnState = TURN_STATE_REMOTE_PLAYER;
        break;
    }
}

/* Turn state step: goes to turn state 0xB once the music has faded out. */
void WaitForTurnMusicFadeOut(void)
{
    if (((u8 (*)(void))IsMusicFadingOut)() == 0)
    {
        gTurnState = TURN_STATE_TURN_PRESENTATION;
    }
}

/*
 * Turn state step: scrolls the map to the active player's saved cursor position, then plays the CO
 * music, starts any weather change and goes to turn state 0xC.
 */
void StartTurnPresentation(void)
{
    if (FindTaskByScript((s32)&gMapScrollTask) == -1)
    {
        ResetStringCache(0);
        if (gGameState.linkPlay == 0 || gPlayers[gActivePlayer].controller == CONTROLLER_HUMAN)
        {
            ScrollMapToCell(gPlayers[gActivePlayer].cursorX, gPlayers[gActivePlayer].cursorY);
        }
        if (FindTaskByScript((s32)&gMapScrollTask) == -1)
        {
            PlayPlayerCoMusic((u8)gActivePlayer);
            ResetMapPanelPositions();
            StartNextWeather();
            gTurnState = TURN_STATE_DAY_BANNER;
        }
    }
}

/*
 * Turn state step: starts the DAY banner, then goes to turn state 8 on day 1 or 7 on later days.
 */
void StartDayBannerPhase(void)
{
    StartDayBanner();
    if (gCurrentDay == 1)
    {
        gTurnState = TURN_STATE_DAILY_SUPPLY;
    }
    else
    {
        gTurnState = TURN_STATE_DAILY_FUEL;
    }
}

/*
 * Turn state step: restores the turn state saved before the wait, clears the saved value and
 * checks the victory conditions.
 */
void ResumeSavedTurnState(void)
{
    gTurnState = gSavedTurnState;
    gSavedTurnState = 0;
    CheckVictoryConditions();
}

/* Turn state step: goes to turn state 15, which starts the end of the battle. */
void SetTurnStateMatchEnd(void)
{
    gTurnState = TURN_STATE_BATTLE_END;
}

/*
 * Turn state step: once no event script is running, starts the end-of-battle sequence and sets the
 * turn state to 0.
 */
void StartBattleEndWhenReady(void)
{
    u8 isEventActive;

    isEventActive = IsAnyEventActive();
    if (isEventActive == 0)
    {
        StartBattleEndSequence();
        gTurnState = (s16)isEventActive;
    }
}

/*
 * Sets the turn state to 0x11, used when a map menu command (CO, status, unit list) opens a
 * separate screen.
 */
void SetTurnStateMapSubscreen(void)
{
    gTurnState = TURN_STATE_MAP_SUBSCREEN;
}

/*
 * Turn state step: if the last screen was cancelled, reopens the previous menu and locks map input
 * again; then sets the turn state to 5.
 */
void ReturnFromMapSubscreen(void)
{
    if (*(u16 *)&gScriptCancelRequested != 0)
    {
        ReopenPreviousMenu();
        LockMapInput();
        gScriptCancelRequested = 0;
    }
    gTurnState = TURN_STATE_PLAYER_INPUT;
}

/*
 * Adds 1 to the counter of open menus, dialogues and effects that appear to hold up normal play on
 * the map.
 */
void LockMapInput(void)
{
    gMapInputLockCount += 1;
}

/*
 * Subtracts 1 from the counter of open menus, dialogues and effects that appear to hold up normal
 * play on the map.
 */
void UnlockMapInput(void)
{
    gMapInputLockCount -= 1;
}

/* Sets the counter of open menus, dialogues and effects back to 0. */
void ResetMapInputLock(void)
{
    gMapInputLockCount = 0;
}

/*
 * Holds the turn of the computer player until UnlockAiTurn is called as many times; used by
 * scripts.
 */
void LockAiTurn(void)
{
    gAiTurnLockCount += 1;
}

/* Undoes one call of LockAiTurn, so that the turn of the computer player can go on. */
void UnlockAiTurn(void)
{
    if (gAiTurnLockCount != 0)
    {
        gAiTurnLockCount--;
    }
}
