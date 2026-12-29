/*
 * End of a battle: choose the outcome screen, compute and store the battle results and the
 * campaign and War Room records, then return to the menu of the current game mode.
 */

#include "system.h"
#include "turn.h"
#include "menu.h"
#include "link.h"
#include "save.h"
#include "lib.h"

#define MAX_RANK_LEVEL     96
#define BEST_RANK          5 /* ranks go from 0 to 5 */
#define FINAL_TRAINING_MAP 0x80

extern const u8 gBattleEndTaskScript[];
extern const u8 gBattleResultSlotOrder[];

/* One entry of the campaign mission list: mission number, days taken and score. */
struct CampaignSlot
{
    u32 mission : 8;
    u32 days : 12;
    u32 score : 12;
};

/* Player progress seen as a list of campaign mission slots starting at offset 0x24. */
struct CampaignProgressSlots
{
    u8 pad[0x24];
    struct CampaignSlot slots[0x22];
};

/* Player progress seen as the training progress bytes, then the best score of each campaign. */
struct CampaignProgressRecords
{
    u8 pad[0x1d];
    u8 trainingStage;
    u8 filler1E;
    u8 filler1F;
    u8 campaignMission;
    u8 campaignRun;
    u8 pad2[0x8A];
    u16 bestScores[0x100];
};

/* Player progress seen as the fields used by the battle results. */
struct BattleProgress
{
    u8 pad0[0x10];
    s32 totalCoins; /* coins before the battle */
    s32 score;      /* total score so far */
    u8 pad18[9];
    u8 campaignBonus; /* 1 = the score of the battle is doubled */
};

/* The winners or the losers of gBattleResults, seen as unsigned bytes. */
struct ResultPlayerList
{
    u8 players[4];
};

/* Resets the window and blend registers, then starts the victory screen for winning player arg0. */
void ShowVictoryScreen(u8 arg0)
{
    ResetWindowRegisters();
    ResetBlendRegisters();
    StartVictoryScreen((s8)arg0);
}

/*
 * Resets the window and blend registers, then starts the other end-of-battle screen, used when the
 * human players have lost or when several teams are still in the game.
 */
void ShowDefeatOrDrawScreen(void)
{
    ResetWindowRegisters();
    ResetBlendRegisters();
    StartBouncingResultScreen(1);
}

/*
 * First step of the end-of-battle script: computes the final scores, records a War Room win, then
 * shows the victory screen or the defeat or draw screen according to the game mode and the players
 * left.
 */
void ShowBattleOutcome(struct Task *task)
{
    s32 i;
    s32 j;
    s32 found;
    u8 human;
    u8 computer;
    u8 lastHuman;
    u8 lastComputer;

    for (i = 1; i <= 4; i++)
    {
        if (IsPlayerInGame(i))
            AddSpeedScore(i, gGameState.mapNumber);
    }
    UpdatePlayerScores();
    if (gGameState.gameMode == GAME_MODE_WAR_ROOM && gPlayers[1].controller == CONTROLLER_HUMAN
        && IsPlayerInGame(1))
    {
        ((void (*)(u8, u8, u16, u16, s32))RecordWarRoomScore)(gPlayers[1].co, gGameState.mapNumber,
                                                              gPlayers[1].totalScore, gCurrentDay, 0);
    }
    StopLinkErrorChecks();
    switch (gGameState.gameMode)
    {
    case GAME_MODE_FIELD_TRAINING:
    case GAME_MODE_CAMPAIGN:
    case GAME_MODE_WAR_ROOM:
        task->work.battleEnd.unk1E = 1;
        if (IsPlayerInGame(1))
            ShowVictoryScreen(1);
        else
            ShowDefeatOrDrawScreen();
        break;
    case GAME_MODE_VERSUS:
        lastComputer = 0;
        lastHuman = 0;
        computer = 0;
        human = 0;
        found = 0;
        for (i = 1; i <= 4; i++)
        {
            if (gPlayers[i].controller != CONTROLLER_NONE)
            {
                if (gPlayers[i].defeated == 0)
                {
                    for (j = 1; j <= 4; j++)
                    {
                        if (i != j && gPlayers[j].controller != CONTROLLER_NONE && gPlayers[j].defeated == 0
                            && gPlayers[i].team != gPlayers[j].team)
                        {
                            found = 1;
                            break;
                        }
                    }
                }
                if (found == 1)
                    break;
            }
        }
        if (found == 1)
        {
            ShowDefeatOrDrawScreen();
            break;
        }
        for (i = 1; i <= 4; i++)
        {
            switch (gPlayers[i].controller)
            {
            case CONTROLLER_NONE:
                break;
            case CONTROLLER_HUMAN:
                human = i;
                if (IsPlayerInGame(i))
                    lastHuman = i;
                break;
            case CONTROLLER_COMPUTER:
                computer = i;
                if (IsPlayerInGame(i))
                    lastComputer = i;
                break;
            default:
                if (IsPlayerInGame(i))
                    lastComputer = i;
                break;
            }
        }
        if (gGameState.linkPlay != 0)
        {
            if (human != 0)
            {
                if (lastHuman != 0)
                    ShowVictoryScreen(lastHuman);
                else
                    ShowDefeatOrDrawScreen();
            }
            else
            {
                if (lastComputer != 0)
                    ShowVictoryScreen(lastComputer);
                else
                    ShowDefeatOrDrawScreen();
            }
        }
        else
        {
            if (computer == 0)
                ShowVictoryScreen(lastHuman);
            else if (human == 0)
                ShowVictoryScreen(lastComputer);
            else if (lastHuman != 0)
                ShowVictoryScreen(lastHuman);
            else
                ShowDefeatOrDrawScreen();
        }
        break;
    }
}

/*
 * Sets the task script flag to 1 if the last Field Training map has just been won while the
 * progress stage is still 0 or 1, otherwise to 0.
 */
void CheckFinalTrainingWon(void)
{
    if (gGameState.gameMode == GAME_MODE_FIELD_TRAINING && gGameState.mapNumber == FINAL_TRAINING_MAP
        && (u32)gPlayerProgress[0x1D] <= 1U && (HasPlayerOneTeamWon() << 24) != 0)
    {
        gScriptCancelRequested = 1;
        return;
    }
    gScriptCancelRequested = 0;
}

/*
 * Sets the task script flag when the game mode is Field Training, so that the end-of-battle script
 * can branch.
 */
void CheckFieldTrainingMode(void)
{
    if (gGameState.gameMode == GAME_MODE_FIELD_TRAINING)
        gScriptCancelRequested = 1;
}

/*
 * Returns 1 if the results screen should follow the battle: always in link play, only after a win
 * outside Versus, and in Versus unless the only human player is marked as already finished.
 */
s32 ShouldShowBattleResults(void)
{
    u8 humans[8];
    u8 i;
    u8 humanCount;

    if (gGameState.linkPlay == 0)
    {
        if (gGameState.gameMode != GAME_MODE_VERSUS)
        {
            if ((HasPlayerOneTeamWon() << 24) != 0)
            {
                return 1;
            }
            return 0;
        }
        humanCount = 0;
        i = 1;
        do
        {
            if (gPlayers[i].controller == CONTROLLER_HUMAN)
            {
                humans[humanCount] = i;
                humanCount += 1;
            }
            i += 1;
        } while ((u32)i <= 4U);
        if (humanCount == 1 && gPlayers[humans[0]].surrendered == 1)
        {
            return 0;
        }
        return 1;
    }
    return 1;
}

/*
 * Fills the battle results with the winning and losing players, the coins earned from the score
 * (none in Versus) and the rank level before and after; sets the task script flag instead if no
 * results are to be shown.
 */
void PrepareBattleResults(void)
{
    u8 i;
    u8 winnerCount;
    u8 loserCount;
    u16 coins;

    SetVBlankCallback(UpdateMenuVBlank);
    SetMainCallback(UpdateMenuFrame);
    ClearFrameCallbacks();
    if (!(u8)ShouldShowBattleResults())
    {
        gScriptCancelRequested = 1;
        return;
    }

    /* every place starts at -1, no player */
    for (i = 0; i < 4; i++)
    {
        ((struct ResultPlayerList *)gBattleResults.winners)->players[i] |= 0xFF;
        ((struct ResultPlayerList *)gBattleResults.losers)->players[i] |= 0xFF;
    }

    winnerCount = 0;
    loserCount = 0;
    for (i = 1; i < 5; i++)
    {
        if (gPlayers[i].controller != CONTROLLER_NONE)
        {
            if (IsPlayerInGame(i))
            {
                if (winnerCount >= 4)
                    break;
                gBattleResults.winners[gBattleResultSlotOrder[winnerCount++]] = i;
            }
            else
            {
                if (loserCount >= 4)
                    break;
                gBattleResults.losers[gBattleResultSlotOrder[loserCount++]] = i;
            }
        }
    }

    coins = 0;
    if (gGameState.gameMode != GAME_MODE_VERSUS)
    {
        coins = Div(gPlayers[1].totalScore, 100);
        if (GetRankFromScore(gPlayers[1].totalScore) == BEST_RANK)
            coins += 3;
        if (gGameState.gameMode == GAME_MODE_CAMPAIGN
            && ((struct BattleProgress *)gPlayerProgress)->campaignBonus != 0)
            coins *= 2;
        gBattleResults.earnedCoins = coins;
    }
    else
    {
        gBattleResults.earnedCoins = coins;
    }
    gBattleResults.totalCoins = ((struct BattleProgress *)gPlayerProgress)->totalCoins;
    gBattleResults.previousRankLevel =
        Div(((struct BattleProgress *)gPlayerProgress)->score, 20) + 1 < MAX_RANK_LEVEL
            ? Div(((struct BattleProgress *)gPlayerProgress)->score, 20) + 1
            : MAX_RANK_LEVEL;
    AddPoints(coins);
    gBattleResults.rankLevel = Div(((struct BattleProgress *)gPlayerProgress)->score, 20) + 1 < MAX_RANK_LEVEL
                                   ? Div(((struct BattleProgress *)gPlayerProgress)->score, 20) + 1
                                   : MAX_RANK_LEVEL;
}

/* Sets the new rank level in the battle results to 1; no caller is known. */
void ResetResultRankLevel(void)
{
    gBattleResults.rankLevel = 1;
}

/*
 * Starts the task script that runs everything after a battle: outcome screen, results and return
 * to the right mode.
 */
void StartBattleEndSequence(void)
{
    CreateTask(gBattleEndTaskScript, 0);
}

/*
 * Last step of the end-of-battle script: calls the closing function of the current game mode
 * (Field Training, Campaign, War Room or Versus).
 */
void FinishBattle_BattleEnd(s32 arg0)
{
    switch (gGameState.gameMode)
    {
    case GAME_MODE_FIELD_TRAINING:
        BattleEndStub();
        ((s32 (*)(s32))FinishFieldTrainingBattle)(arg0);
        return;
    case GAME_MODE_CAMPAIGN:
        BattleEndStub();
        ((s32 (*)(s32))FinishCampaignBattle)(arg0);
        return;
    case GAME_MODE_WAR_ROOM:
        BattleEndStub();
        ((s32 (*)(s32))FinishWarRoomBattle)(arg0);
        return;
    case GAME_MODE_VERSUS:
        BattleEndStub();
        ((s32 (*)(s32))FinishVersusBattle)(arg0);
        return;
    }
}

/*
 * After a Field Training battle, records a win, advances the training progress and opens the save
 * screen, or the victory message when the last map is completed for the first time.
 */
void FinishFieldTrainingBattle(void)
{
    s32 lastMapWon;

    lastMapWon = 0;
    if ((HasPlayerOneTeamWon() << 24) != 0)
        RecordBestFieldTrainingResult(gGameState.mapNumber, gPlayers[1].rank);
    if ((HasPlayerOneTeamWon() << 24) != 0 && (u32)gPlayerProgress[0x1D] <= 1U)
    {
        if (gGameState.mapNumber == FINAL_TRAINING_MAP)
        {
            gPlayerProgress[0x1D] = 2;
            lastMapWon = 1;
            gPlayerProgress[0x1F] = 0xD;
        }
        else if ((u32)gGameState.mapNumber <= FINAL_TRAINING_MAP)
        {
            gPlayerProgress[0x1F] = gGameState.mapNumber - 0x73;
            gGameState.mapNumber = gGameState.mapNumber + 1;
        }
    }
    else
    {
        gPlayerProgress[0x1F] = gGameState.mapNumber - 0x74;
    }
    if ((u32)gPlayerProgress[0x1F] > 0xCU)
        gPlayerProgress[0x1E] = gPlayerProgress[0x1F];
    SetUpMatchSettingsForGameMode();
    if (lastMapWon != 0)
    {
        StartVictoryMessageScreen();
    }
    else
    {
        StartSaveScreen((s8)GetBattleSaveSlot(gGameState.gameMode), &StartFieldTraining_MainMenu + 1);
    }
}

/*
 * Adds an entry to the list of completed campaign missions: mission 0 restarts the list.
 */
void RecordCampaignMissionResult(u8 mission, u16 days, u16 score)
{
    u8 i;

    if (mission == 0)
        ((struct CampaignProgressSlots *)gPlayerProgress)->slots[0].days = 0;

    i = 0;
    if (((struct CampaignProgressSlots *)gPlayerProgress)->slots[0].days != 0)
    {
        do
        {
            i++;
        } while (i <= 0x20 && ((struct CampaignProgressSlots *)gPlayerProgress)->slots[i].days != 0);
    }

    if (i <= 0x20)
    {
        ((struct CampaignProgressSlots *)gPlayerProgress)->slots[i].mission = mission;
        ((struct CampaignProgressSlots *)gPlayerProgress)->slots[i].days = days;
        ((struct CampaignProgressSlots *)gPlayerProgress)->slots[i].score = score;
        ((struct CampaignProgressSlots *)gPlayerProgress)->slots[i + 1].mission = 0;
        ((struct CampaignProgressSlots *)gPlayerProgress)->slots[i + 1].days = 0;
    }
}

/*
 * Writes the mission number in the first unfinished entry of the campaign mission list, without
 * days or score.
 */
void SetNextCampaignMission(u8 mission)
{
    u8 i;

    i = 0;
    if (((struct CampaignProgressSlots *)gPlayerProgress)->slots[0].days != 0)
    {
        do
        {
            i++;
        } while (i <= 0x20 && ((struct CampaignProgressSlots *)gPlayerProgress)->slots[i].days != 0);
    }

    if (i <= 0x20)
        ((struct CampaignProgressSlots *)gPlayerProgress)->slots[i].mission = mission;
}

/* Returns the average score of all missions recorded in the current campaign. */
s32 GetCampaignAverageScore(void)
{
    u8 *p;
    u8 *end;
    s32 sum;
    s32 cnt;
    u32 slotWord;

    sum = 0;
    cnt = 0;
    p = gPlayerProgress;
    if (((*(u32 *)(p + 0x24) << 0xC) >> 0x14) != 0)
    {
        end = p + 0x80;
        while (TRUE)
        {
            cnt++;
            slotWord = *(u16 *)(p + 0x26);
            sum += slotWord >> 4;
            p += 4;
            if ((s32)p > (s32)end)
                break;
            slotWord = *(u32 *)(p + 0x24);
            if (((slotWord << 0xC) >> 0x14) == 0)
                break;
        }
    }
    return Div(sum, cnt);
}

/* Returns the campaign rank (0 to 5) that matches the average mission score. */
s16 GetCampaignRank(void)
{
    return GetRankFromScore(GetCampaignAverageScore());
}

/*
 * After a campaign battle, records the rank, days and score of a win and moves to the next
 * mission, updating unlocks and the best average score after the last one; then opens the save
 * screen or the campaign ending.
 */
void FinishCampaignBattle(void)
{
    s32 lastMission;
    u32 averageScore;

    lastMission = 0;
    if ((HasPlayerOneTeamWon() << 24) != 0)
    {
        SetCampaignMissionRank(gGameState.mapNumber - 0x82, gPlayers[1].co, gPlayers[1].rank,
                               ((struct CampaignProgressRecords *)gPlayerProgress)->campaignRun);
        RecordCampaignMissionResult((u8)(gGameState.mapNumber + 0x7E), gCurrentDay, gPlayers[1].totalScore);
        RunMapPostBattleFunction();
        ((struct CampaignProgressRecords *)gPlayerProgress)->campaignMission = gGameState.mapNumber + 0x7E;
        SetNextCampaignMission(((struct CampaignProgressRecords *)gPlayerProgress)->campaignMission);
        if (((struct CampaignProgressRecords *)gPlayerProgress)->campaignMission == 0x22)
        {
            UpdateCampaignUnlocks();
            lastMission = 1;
            averageScore = GetCampaignAverageScore();
            if (averageScore
                >= (u32)((struct CampaignProgressRecords *)gPlayerProgress)
                       ->bestScores[((struct CampaignProgressRecords *)gPlayerProgress)->campaignRun])
                ((struct CampaignProgressRecords *)gPlayerProgress)
                    ->bestScores[((struct CampaignProgressRecords *)gPlayerProgress)->campaignRun] =
                    averageScore;
            if (((struct CampaignProgressRecords *)gPlayerProgress)->campaignRun != 0)
                ((struct CampaignProgressRecords *)gPlayerProgress)->trainingStage = 4;
            else if ((u32)((struct CampaignProgressRecords *)gPlayerProgress)->trainingStage <= 2U)
                ((struct CampaignProgressRecords *)gPlayerProgress)->trainingStage = 3;
        }
    }
    else
    {
        RestoreRememberedMap();
    }
    SetUpMatchSettingsForGameMode();
    if (lastMission != 0)
    {
        StartCampaignEnding();
    }
    else
    {
        StartSaveScreen((s8)GetBattleSaveSlot(gGameState.gameMode), &StartCampaign_MainMenu + 1);
    }
}

/* After a War Room battle, opens the save screen, which then returns to the War Room. */
void FinishWarRoomBattle(void)
{
    StartSaveScreen((s8)GetBattleSaveSlot(gGameState.gameMode), &StartWarRoom_MainMenu + 1);
}

/*
 * After a Versus battle, returns to the mode menu; in link play it also restores the progress
 * flags and closes the link.
 */
void FinishVersusBattle(void)
{
    SetUpMatchSettingsForGameMode();
    if (gGameState.linkPlay == 0)
    {
        OpenModeSelectMenu();
        return;
    }
    RestoreProgressFlags();
    OpenModeSelectMenu();
    CloseLink();
}
