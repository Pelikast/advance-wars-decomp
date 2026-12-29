/*
 * Match setup from the selected built-in map: copies the player settings of the map into the
 * game state, starts the map's opening event, then prepares the match and the map screen.
 */

#include "system.h"
#include "map.h"
#include "turn.h"
#include "campaign.h"
#include "versus.h"

#define MAX_PLAYERS 4 /* players are numbered 1 to 4 */

/* Script played as the opening of a map that has none of its own. */
extern const u8 gDefaultMapIntroScript[];

/*
 * Starts the task script of the default map opening, used when the map has no opening event of
 * its own or when that event must not be played.
 */
void StartDefaultMapIntro(void)
{
    CreateTaskGetIndex(gDefaultMapIntroScript, 0);
}

/*
 * Resets the events, copies the COs, armies and teams of the selected map into the game state
 * for the current game mode, then starts the map's own opening event or the default one. In
 * Campaign and War Room the CO of player 1 is chosen by the player and is kept.
 */
void SetUpMapPlayersAndIntro(void)
{
    u8 player;
    u8 mapNumber;
    void *openingEvent;

    InitEvents();
    switch (gGameState.gameMode)
    {
    case GAME_MODE_CAMPAIGN:
    case GAME_MODE_WAR_ROOM:
        for (player = 1; player <= MAX_PLAYERS; player++)
        {
            gGameState.teams[player] = gMapInfos[gGameState.mapNumber].teams[player - 1];
            gGameState.armies[player] = gMapInfos[gGameState.mapNumber].armies[player - 1];
            if (player != 1)
                gGameState.cos[player] = gMapInfos[gGameState.mapNumber].cos[player - 1];
        }
        break;
    case GAME_MODE_FIELD_TRAINING:
        for (player = 1; player <= MAX_PLAYERS; player++)
        {
            gGameState.cos[player] = gMapInfos[gGameState.mapNumber].cos[player - 1];
        }
        break;
    }

    mapNumber = gGameState.mapNumber;
    openingEvent = gMapInfos[mapNumber].openingData;
    if (openingEvent != NULL && gMapInfos[mapNumber].category <= 2)
        StartEvent(openingEvent);
    else
        StartDefaultMapIntro();
}

/*
 * Prepares a new match on the selected map, then sets up the map screen; used as a step of the
 * task scripts that open a map.
 */
void SetUpMatchAndMapScreen(void)
{
    SetUpMatch();
    InitMapScreen();
}
