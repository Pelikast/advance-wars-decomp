/*
 * Campaign map events: campaign advance and post-battle hooks stored in the map table,
 * team victory declarations, the answer to a dialogue question, and the remembered map
 * number used when a campaign map is replaced.
 */

#include "turn.h"
#include "campaign.h"
#include "versus.h"

#define DEFEAT_REASON_VICTORY 0x10

/* Turn state of the match once the victory has been declared. */
#define TURN_STATE_MATCH_END 0xE
#define MAX_PLAYER_NUMBER    4U

/*
 * Remembers the current map number, then runs the current map's advance campaign function, if
 * any, which chooses the next campaign map.
 */
void AdvanceCampaignMap(void)
{
    void (*advance)() = gMapInfos[gGameState.mapNumber].advanceCampaign;

    RememberCurrentMap();
    if (advance != NULL)
        advance();
}

/*
 * Runs the current map's post-battle function, if any; called when a campaign battle is
 * finished.
 */
void RunMapPostBattleFunction(void)
{
    void (*postBattle)() = gMapInfos[gGameState.mapNumber].postBattleFunction;

    if (postBattle != NULL)
        postBattle();
}

/*
 * Makes the team of winningPlayer win: marks every player of another team who is still in the
 * game as defeated with reason defeatReason, then starts the end of the match and sets the turn
 * state to TURN_STATE_MATCH_END.
 */
void DeclareTeamVictory(u8 winningPlayer, u8 defeatReason)
{
    u8 player = 1;

    do
    {
        if (gPlayers[player].team != gPlayers[winningPlayer].team && IsPlayerInGame(player))
            SetPlayerDefeated(player, defeatReason);
        player++;
    } while ((u32)player <= MAX_PLAYER_NUMBER);
    StartMatchEnd();
    gTurnState = TURN_STATE_MATCH_END;
}

/*
 * Ends the match with player 1's team as winner, using the victory defeat reason; called from map
 * event data.
 */
void DeclarePlayer1Victory(void)
{
    DeclareTeamVictory(1, DEFEAT_REASON_VICTORY);
}

/*
 * Ends the match with player 2's team as winner, using the victory defeat reason; called from
 * map event data.
 */
void DeclarePlayer2Victory(void)
{
    DeclareTeamVictory(2, DEFEAT_REASON_VICTORY);
}

/* Resets the answer to the last dialogue question to 0, the value that also means Yes. */
void ClearDialogueAnswer(void)
{
    gDialogueAnswer = 0;
}

/* Sets the answer to the last dialogue question (0 for Yes, 1 for No). */
void SetDialogueAnswer(u8 answer)
{
    gDialogueAnswer = (s16)answer;
}

/* Copies the current map number to the remembered map number. */
void RememberCurrentMap(void)
{
    gGameState.savedMapNumber = gGameState.mapNumber;
}

/* Sets the current map number back to the remembered one. */
void RestoreRememberedMap(void)
{
    gGameState.mapNumber = gGameState.savedMapNumber;
}
