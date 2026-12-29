#ifndef TURN_H
#define TURN_H

/* Turns: start and end of a turn, days, end of a battle. */

#include "constants.h"

struct Task;

/*
 * One player of the battle (0x68 bytes, entry 0 = neutral): funds, properties, army, controller, CO and its
 * power, team, HQ and cursor positions, scores and units per type.
 */
struct Player
{
    /* 0x00 */ u32 funds;
    /* 0x04 */ u32 totalSpent; /* every payment, 999999 at most */
    /* 0x08 */ s32 income; /* funds received each turn from the properties */
    /* 0x0c */ u8 baseCount;
    /* 0x0d */ u8 cityCount;
    /* 0x0e */ u8 airportCount;
    /* 0x0f */ u8 portCount;
    /* 0x10 */ u8 propertyCount; /* properties owned */
    /* 0x11 */ u8 unk11; /* 0 at the start */
    /* 0x12 */ u8 defeatReason; /* 0 at the start */
    /* 0x13 */ u8 filler13[1];
    /* 0x14 */ u16 defeated; /* 0 = still in the game */
    /* 0x16 */ u16 unitsDestroyedThisTurn; /* back to 0 at the start of each turn of the player */
    /* 0x18 */ u16 maxUnitsDestroyedInTurn; /* best value reached by unitsDestroyedThisTurn */
    /* 0x1a */ u8 army; /* 1 = first army, 0 = none; selects the palettes */
    /* 0x1b */ u8 controller; /* 0 = none, 1 = human, 2 = computer */
    /* 0x1c */ u8 viewFlags; /* what is shown of this player, updated at each turn */
    /* 0x1d */ u8 co; /* CO number */
    /* 0x1e */ u8 coPowerState; /* 0 at the start */
    /* 0x1f */ u8 filler1F[1];
    /* 0x20 */ s32 coPowerMeter; /* probably the charge of the CO power meter, 0 at the start */
    /* 0x24 */ u8 coPowerReadyReported; /* 1 = the full CO Power meter was announced */
    /* 0x25 */ u8 coPowerUseCount; /* each use raises the cost of the next one by 20% */
    /* 0x26 */ u8 team; /* players with the same number are allies */
    /* 0x27 */ u8 playerBit; /* 1, 2, 4 or 8 for players 1 to 4 */
    /* 0x28 */ u8 enemyMask; /* playerBit of every enemy player */
    /* 0x29 */ u8 hqX; /* map cell, bit 7 = no HQ */
    /* 0x2a */ u8 hqY; /* map cell */
    /* 0x2b */ u8 cursorX; /* cursor position restored at the start of the turn, map cell */
    /* 0x2c */ u8 cursorY;
    /* 0x2d */ u8 surrendered; /* 1 = gave up */
    /* 0x2e */ u8 rank; /* rank obtained from totalScore */
    /* 0x2f */ u8 speedScore;
    /* 0x30 */ u8 powerScore;
    /* 0x31 */ u8 techniqueScore;
    /* 0x32 */ u16 totalScore; /* the score of each battle is added to it */
    /* 0x34 */ s16 unusedCounter; /* only added to, 0 at the start */
    /* 0x36 */ u8 unitCounts[0x19]; /* number of units on the map, by unit type */
    /* 0x4f */ u8 lostUnitCounts[0x19]; /* by unit type, 99 at most */
};

/*
 * Work memory of the battle results screens: bouncing letters, winner, property tally of each player and
 * total score.
 */
struct BattleResultsWork
{
    /* 0x00 */ u8 filler00[0x20];
    /* 0x20 */ u16 bounceBaseHeight; /* base height of the bouncing letters, 0x40 at the start */
    /* 0x22 */ u8 filler22[8];
    /* 0x2a */ u8 unk2A; /* 0 when a bouncing letter is created */
    /* 0x2b */ u8 filler2B[1];
    /* 0x2c */ u16 waitTimer; /* frames, 0 at the start */
    /* 0x2e */ u8 player; /* player number, the winner on the victory screen */
    /* 0x2f */ u8 unk2F;
    /* 0x30 */ s16 coFaceX[4]; /* x position of the CO face of each player, pixels */
    /* 0x38 */ s16 tallySlideOffsets[4]; /* slide offsets of the property tally, always used with constant indexes */
    /* 0x40 */ u8 exitFlag; /* not 0 = the letters of the defeat banner slide out to the left */
    /* 0x41 */ u8 tallyCounts[4]; /* running count of each player, apparently the properties owned */
    /* 0x45 */ u8 playerCount;
    /* 0x46 */ s8 unk46; /* 0 when the victory screen opens */
};

/* ---- variables ---- */

extern s16 gResultsPanelXOffset;
extern u16 gMapInputLockCount;
extern u16 gCurrentDay;
extern u16 gSavedTurnState;
extern u8 gVictoryBannerPalette;
extern struct Player *gPlayers;
extern u8 gLargeSpriteAnimations;
extern u8 gDefeatedUnitDestructionScript;

/* ---- functions ---- */

/* turn/player.c */
u8 IsPlayerInGame(u8 player);
u16 GetNextPlayer(u16 player);
s32 IsLastPlayerOfDay(void);
void AdvanceToNextPlayer(void);
void RestoreTurnStateAfterLoad(void);
void SetUpPlayerTurn(void);
void BeginPlayerTurn(void);
void ResetPlayerTeams(void);
void InitPlayersFromGameSettings(void);
void BuildPlayerEnemyMasks(void);
void ClearPlayers(void);
s32 GetTerrainIncome(u8 terrain);
s32 HasPlayerHq(u8 player);
void RecountPlayerProperties(void);
void CollectTurnIncome(void);
u8 ArePlayersAllied(u16 player, u16 otherPlayer);
u8 IsUnitAlliedWithActivePlayer(s16 unitNumber);
u8 AreUnitsAllied(u16 unitNumber, s32 otherUnitNumber);
u8 IsPropertyAlliedWithUnit(s16 unitNumber, u8 terrain);
u8 ShouldHideTransportCargo(u8 unitType, u16 unused, u16 player);
s32 HasPlayerLostByProperties(void);
u8 GetFirstHumanPlayer(void);
void ClearDefeatOfSurvivingTeams(void);
void ClearPlayerUnitTypeCounters(s32 player);

/* turn/day_banner.c */
void FadeInDayBanner(void);
void FadeOutDayBanner(void);
void DayBannerStub(void);
void SpinInDayLetter(void);
void ShrinkOutDayLetter(void);
void CreateDayLetterSprite(u16 x, u16 y, u16 tileOffset);
void UpdateDayBanner(struct Task *task);
void LoadDayLetterTiles(s32 characterNumber, s32 slotNumber);
void InitDayBanner(struct Task *task);
void ClearDayBanner(void);
void LoadActivePlayerWindowGraphics(void);
void StartDayBanner(void);

/* turn/victory_conditions.c */
void StartMatchEnd(void);
void TransferDefeatedPlayerProperties(struct Task *task);
void DestroyDefeatedPlayerUnits(struct Task *task);
void StartPlayerDefeatSequence(u16 player, u16 defeatReason);
s32 SetPlayerDefeated(u16 playerNumber, u8 reason);
void DefeatPlayer(u16 player, s16 reason);
u8 HasPlayerKeptKeyUnits(u16 player);
u8 HasPlayerNotSurrendered(u16 player);
u8 HasPlayerKeptHq(u16 player);
u8 HasPlayerUnitsLeft(u16 player);
void DefeatEliminatedPlayers(void);
void MarkEliminatedPlayers(void);
s32 CheckPropertyCountVictory(void);
u8 IsOnlyOneTeamLeft(void);
void PauseTurn(void);
void CheckVictoryConditions(void);
s32 GetPlayerDefeatReason(u16 player);

/* turn/turn_state.c */
void UpdateTurnState(void);
void SetUpMatchSettingsForGameMode(void);
void SetDefaultMatchSettings(void);
void ClearLinkMatchFlag(void);
void ResetGameSettings(void);
void InitMapWorkData(void);
void SetUpMatch(void);
u8 IsTurnHandoverScreenNeeded(void);
void CheckDayLimit(void);
void StartTurnHandover(void);
u32 GetCenteredTextX(u8 *text);
void DrawCenteredText(u32 y, u8 *text);
void DrawCenteredArmyName(s32 y, u8 *armyName);
void UpdateTurnHandover(void);
void DoNothingOnTurnChange(void);
void StartDailyFuelPhase(void);
void StartDailySupplyPhase(void);
void GiveControlToActivePlayer(void);
void WaitForTurnMusicFadeOut(void);
void StartTurnPresentation(void);
void StartDayBannerPhase(void);
void ResumeSavedTurnState(void);
void SetTurnStateMatchEnd(void);
void StartBattleEndWhenReady(void);
void SetTurnStateMapSubscreen(void);
void ReturnFromMapSubscreen(void);
void LockMapInput(void);
void UnlockMapInput(void);
void ResetMapInputLock(void);
void LockAiTurn(void);
void UnlockAiTurn(void);

/* turn/battle_end.c */
void ShowVictoryScreen(u8 arg0);
void ShowDefeatOrDrawScreen(void);
void ShowBattleOutcome(struct Task *task);
void CheckFinalTrainingWon(void);
void CheckFieldTrainingMode(void);
s32 ShouldShowBattleResults(void);
void PrepareBattleResults(void);
void ResetResultRankLevel(void);
void StartBattleEndSequence(void);
void FinishBattle_BattleEnd(s32 arg0);
void FinishFieldTrainingBattle(void);
void RecordCampaignMissionResult(u8 mission, u16 days, u16 score);
void SetNextCampaignMission(u8 mission);
s32 GetCampaignAverageScore(void);
s16 GetCampaignRank(void);
void FinishCampaignBattle(void);
void FinishWarRoomBattle(void);
void FinishVersusBattle(void);

/* turn/victory_screen.c */
void UpdateSpriteZoomToNormalSize(void);
void SaveResultsSpritePosition(void);
void UpdateVictoryBannerPieceMove(void);
void UpdateResultsSpriteScroll(void);
void UpdateDefeatLetterMove(void);
void CreateVictoryBannerPiece(u16 x, u16 y, u16 tileOffset);
void PlayDefeatLetterSound(void);
void CreateDefeatLetterSprite(u16 x, u16 y, u16 tileOffset);
void UpdateVictoryBannerIntro(struct Task *task);
void CreateZoomingResultsTextSprite(u16 x, u16 y, u16 tile, u16 palette, s32 animations);
void CreateResultsTextSprite(u16 x, u16 y, u16 tile, u16 palette, s32 animations);
void UpdateTotalScoreCounter(struct Task *task);
void CreateTotalScoreSprite(u16 x, u16 y, u16 tile, u16 palette, s32 animations);
void LoadRankTextTiles(u16 tile, s32 rank);
void UpdateResultsRankDisplay(struct Task *task);
void EndRankTextSprites(void);
void SetVictoryResultsDone(void);
void CheckTrainingRankAward(void);
void StartRankAwardDialogue(void);
void WaitForRankAwardDialogue(void);
void StartRankAwardEndDialogue(void);
void UpdateResultsPanelSlideOut(void);
void ShowRankAwardPanel(void);
void UpdateDefeatBannerIntro(void);
void StartDefeatBanner(void);
void LoadVictoryResultsGraphics(void);
void DrawVictoryHeading(void);
void StartVictoryHeading(void);
void LoadResultsPanelPalettes(void);
void UpdateScorePanelIntro(struct Task *task);
void LoadScoreBarGraphics(void);
void UpdateScoreBars(struct Task *task);
void LoadTotalScoreGraphics(void);
void UpdateTotalScorePanel(struct Task *task);
void ResultsPanelStub(void);
void WaitForResultsConfirm(void);
void FadeOutVictoryMusic(void);
void StartResultsRankDisplay(void);
void StartVictoryCoDialogue(struct Task *task);
void UpdateVictoryCoPortrait(struct Task *task);
void InitVictoryScreen(void);
void WaitForVictoryScreenEnd(void);
void ResetVictoryBackgrounds(void);
void StartVictoryCoPortrait(void);
void LoadDefeatScreenGraphics(void);
void DrawPropertyTallyIcons(void);
void UpdatePropertyTally(struct Task *task);
void PlayVictoryResultsSound(void);
void StartVictoryResultsPanel(void);
void StartVictoryResultsSequence(void);
void EndVictoryScreenTasks(void);
void InitBouncingResultLetter(void *task);
void UpdateBouncingResultLetter(struct Task *task);
void LoadBouncingResultLetterGraphics(void);
void CreateBouncingResultLetters(struct Task *task);
void InitBouncingResultScreen(void);
void WaitForBouncingResultEnd(void);
void StartBouncingResultBanner(void);
void EndBouncingResultTasks(void);
void StartVictoryScreen(s8 winner);
void StartBouncingResultScreen(s8 player);

#endif /* TURN_H */
