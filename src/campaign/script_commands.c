/*
 * Campaign script commands: event flags, dialogue answer test, player turn and funds changes,
 * fog of war, weather, CO Powers, music and sound effects.
 */

#include "map.h"
#include "co.h"
#include "turn.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "ai.h"
#include "sound.h"

/* Offset in gPlayerProgress of the second campaign flag. */
#define PLAYER_PROGRESS_SECOND_CAMPAIGN_FLAG 0x21

/* Funds given to the active player by a script. */
#define SCRIPT_FUNDS 20000

/* Music tracks started by campaign scripts. */
#define MUSIC_TRACK_215 215
#define MUSIC_TRACK_220 220
#define MUSIC_TRACK_221 221
#define MUSIC_TRACK_222 222

/* CO power meter value that fills the meter. */
#define CO_POWER_METER_FULL 30000

/* Returns the event trigger flag set by the script condition functions. */
u8 IsEventTriggered(void)
{
    return ((u8 *)gEventTriggered)[0];
}

/* Returns the second event flag byte, stored in the next word after the event trigger flag. */
u8 GetSecondEventFlag(void)
{
    u8 *eventFlags = (u8 *)gEventTriggered;

    return eventFlags[4];
}

/* Returns 1 if the answer to the last dialogue question is Yes (0), otherwise 0. */
s32 IsDialogueAnswerYes(void)
{
    if (gDialogueAnswer != 0)
        return 0;
    return 1;
}

/* Triggers the event when the second campaign flag of the player progress is not zero. */
void CheckSecondCampaignFlag(void)
{
    if (gPlayerProgress[PLAYER_PROGRESS_SECOND_CAMPAIGN_FLAG] != 0)
        gEventTriggered[0] = 1;
}

/*
 * Makes the next player still in the game the active player and begins that player's turn.
 */
void StartNextPlayerTurn(void)
{
    AdvanceToNextPlayer();
    BeginPlayerTurn();
}

/* Sets the funds of the player in turn to 20000. */
void SetActivePlayerFundsTo20000(void)
{
    gPlayers[gActivePlayer].funds = SCRIPT_FUNDS;
}

/* Clears the event trigger flag and the event flag word that follows it. */
void ClearEventTrigger(void)
{
    gEventTriggered[0] = 0;
    gEventTriggered[1] = 0;
}

/* Clears the ten words of event flags, starting with the event trigger flag. */
void ClearAllEventFlags(void)
{
    gEventTriggered[0] = 0;
    gEventTriggered[1] = 0;
    gEventTriggered[2] = 0;
    gEventTriggered[3] = 0;
    gEventTriggered[4] = 0;
    gEventTriggered[5] = 0;
    gEventTriggered[6] = 0;
    gEventTriggered[7] = 0;
    gEventTriggered[8] = 0;
    gEventTriggered[9] = 0;
}

/* Turns fog of war on in the game state. */
void EnableFog(void)
{
    gGameState.fog = 1;
}

/* Starts the change to weather number 1; identical to StartWeather1ChangeCopy. */
void StartWeather1Change(void)
{
    StartWeatherChange(1);
}

/*
 * Sets the weather mode in which snow or rain can start at random; its two parameters are only
 * passed along.
 */
void EnableRandomWeather(void)
{
    SetWeatherModeRandom();
}

/* Starts the change to weather number 0, probably clear weather. */
void StartWeather0Change(void)
{
    StartWeatherChange(0);
}

/* Starts the change to weather number 1; a second copy of StartWeather1Change. */
void StartWeather1ChangeCopy(void)
{
    StartWeatherChange(1);
}

/* Starts the change to weather number 2. */
void StartWeather2Change(void)
{
    StartWeatherChange(2);
}

/*
 * Sets the weather mode to fixed: the current snow or rain never ends. Same as SetWeatherModeFixed,
 * for a script.
 */
void FixWeather(void)
{
    gGameState.weatherMode = 2;
}

/* Allows CO Powers in the game state. */
void EnableCoPowers(void)
{
    gGameState.coPowersEnabled = 1;
}

/* Forbids CO Powers in the game state. */
void DisableCoPowers(void)
{
    gGameState.coPowersEnabled = 0;
}

/* Plays sound effect 104, the error sound. */
void PlaySoundEffect104(void)
{
    PlaySoundEffect(SOUND_ERROR);
}

/* Starts music track 215. */
void PlayMusic215(void)
{
    PlayMusic(MUSIC_TRACK_215);
}

/* Starts music track 220. */
void PlayMusic220(void)
{
    PlayMusic(MUSIC_TRACK_220);
}

/* Starts music track 221. */
void PlayMusic221(void)
{
    PlayMusic(MUSIC_TRACK_221);
}

/* Starts music track 222. */
void PlayMusic222(void)
{
    PlayMusic(MUSIC_TRACK_222);
}

/* Sets the CO power meter of a player to its full value. */
void SetCoPowerMeterTo30000(u8 player)
{
    SetCoPowerMeter(player, CO_POWER_METER_FULL);
}

/* Sets the CO power meter of a player to -1, a special value that probably disables it. */
void DisableCoPowerMeter(u8 player)
{
    SetCoPowerMeter(player, -1);
}
