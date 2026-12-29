#ifndef TITLE_H
#define TITLE_H

/* Title screen, opening and credits. */

#include "constants.h"

struct Task;

/*
 * State of the credits: scroll counter, number of mission results drawn, and rank shown in each of the two
 * result slots.
 */
struct CreditsState
{
    /* 0x00 */ u16 scrollCounter; /* plus 1 each frame; the background scrolls by 1 pixel every 4 counts */
    /* 0x02 */ u8 missionsDrawn; /* campaign missions drawn so far, index of the next mission result */
    /* 0x03 */ u8 slotsDrawn; /* result slots drawn so far, empty ones included; bit 0 = slot to use next */
    /* 0x04 */ u8 ranks[2]; /* rank of the emblem animated in each slot, 0 = none; entry 0 also used for the overall campaign rank */
};

/* ---- variables ---- */

extern s16 gOpeningScenePosition;
extern u8 gOpeningSceneIndex;
extern u16 gBlendBrightness;
extern u16 gBg3ScrollX;
extern u8 gWindow0Left;
extern u8 gWindow0Bottom;
extern u8 gWindow0Right;
extern u16 gIsScreenHidden;
extern u8 gWindow0Top;
extern u16 gWindowOutside;
extern u32 gFrameCounter;
extern u8 gSongMemoryArea;
extern u8 gBandBackgroundTiles;
extern u8 gBandBackgroundTilemap;
extern u8 gBandBackgroundPalettes;
extern u8 gOpeningSpriteTiles;
extern u8 gOpeningSpritePalettes;
extern u8 gBattleSoundTaskScript;
extern s32 gFlippingColumnSprites[];
extern u8 gCreditsTaskScript;

/* ---- functions ---- */

/* title/demo_battle.c */
void StartDemoBattle(u8 leftCo, u8 leftArmy, u8 leftTerrain, u8 leftUnit, u8 leftWeapon, u8 leftHp,
                     u8 leftFinalHp, u8 rightCo, u8 rightArmy, u8 rightTerrain, u8 rightUnit, u8 rightWeapon,
                     u8 rightHp, u8 rightFinalHp, u8 attackerSide, u8 weather, u16 timerStopTime);
void SetMenuCallbacksOutsideCredits(void);
u8 IsDemoBattleRunning(void);
void StopDemoBattle(void);

/* title/early_title.c */
s32 AdvanceRandomOnTitleScreen(void);
void WaitForStartWithBuildDate(void);
void SetTaskScriptFlagIfRHeld(void);
void SetTaskScriptFlagIfEarlyProgress(void);
void StartPlayerNameEntry(void);
void MarkPlayerNameEntered(void);
void SetTaskScriptFlagIfPlayerNameEntered(void);
void DrawEarlyTitleSprites(void);
void StartEarlyTitleSprites(void);
void EndEarlyTitleSprites(void);
void UpdateEarlyTitleSpinningSprite(void);
void CreateEarlyTitleSpinningSprite(void);
void EndEarlyTitleSpinningSprite(void);
void EarlyTitleStub(void);

/* title/opening_start.c */
void ResetAndStartOpening(void);

/* title/opening.c */
s32 HasSongReachedSceneCue(void);
s16 GetOpeningSceneDuration(s32 scene);
void InitFadeFromWhite(struct Task *task);
void UpdateFadeFromWhite(struct Task *task);
void InitBandWindowOpening(struct Task *task);
void UpdateBandWindowOpening(struct Task *task);
void UpdateCoNameLetterShadow(struct Task *task);
void UpdateCoNameLetterSwing(struct Task *task);
void UpdateCoNameLetterExit(struct Task *task);
void InitCoIntroStrip(struct Task *task);
void UpdateCoIntroStripEntry(struct Task *task);
void CreateCoNameLetters(struct Task *task);
void UpdateCoIntroStripSqueeze(struct Task *task);
void UpdateCoIntroStripExit(struct Task *task);
void InitFadeToBlack(struct Task *task);
void UpdateFadeToBlack(struct Task *task);
void UpdateCoIntroScene(struct Task *task);
void InitAndyIntroScene(struct Task *task);
void InitMaxIntroScene(struct Task *task);
void InitSamiIntroScene(struct Task *task);

/* title/opening_text_scene.c */
void StartOpeningFadeOut(struct Task *task);
void UpdateOpeningFadeOut(struct Task *task);
void InitOpeningPictureZoom(struct Task *task);
void UpdateOpeningPictureZoom(struct Task *task);
void StartOpeningFadeIn(struct Task *task);
void UpdateOpeningFadeIn(struct Task *task);
void Unused_OpeningTextScene(void);
void PlayOpeningMusicAfterDelay(struct Task *task);
void InitShrinkingLetter(struct Task *task);
void UpdateShrinkingLetter(struct Task *task);
void CreateShrinkingLetter(s32 x, s32 y, s32 tile);
void InitFlyingLetter(struct Task *task);
void UpdateFlyingLetterAppear(struct Task *task);
void UpdateFlyingLetterGather(struct Task *task);
void UpdateFlyingLetterScatter(struct Task *task);
void CreateFlyingLetter(s32 x, s32 y, s32 tile, s32 angle);
void CreateFlyingLetters(void);
void UpdateOpeningFallingSprite(struct Task *task);
void InitOpeningTranslucentSprites(struct Task *task);
void UpdateOpeningTranslucentSprites(struct Task *task);
void InitOpeningTextScene(struct Task *task);
void UpdateOpeningTextScene(struct Task *task);

/* title/opening_bands_scene.c */
void InitBandFlash(struct Task *task);
void UpdateBandFlashWipe(struct Task *task);
void UpdateBandFlashFade(struct Task *task);
void SetTopBandScroll(void);
void SetMiddleBandScroll(void);
void SetBottomBandScroll(void);
void InitBandsRevealScene(struct Task *task);
void UpdateBandsRevealScene(struct Task *task);
void SetBandLineScroll(void);
void InitBandsSquash(struct Task *task);
void UpdateBandsSquash(struct Task *task);
void InitBandLines(struct Task *task);
void UpdateBandLinesFadeIn(struct Task *task);
void UpdateBandLinesMerge(struct Task *task);
void ClearBandScrollHandlers(void);
void UpdateMergedBandLine(struct Task *task);
void InitBandsMergeScene(struct Task *task);
void UpdateBandsMergeScene(struct Task *task);

/* title/opening_columns_scene.c */
void UpdateFlippingColumn(struct Task *task);
void DrawStretchingColumn(struct Task *task);
void InitFlippingColumnsScene(struct Task *task);
void UpdateFlippingColumnsScene(struct Task *task);
void DrawFlippingColumn(struct Task *task);

/* title/opening_2.c */
void CreateFlippingColumnsFromLeft(struct Task *task);
void UpdateFlippingColumnsFromLeft(struct Task *task);
void CreateFlippingColumnsFromRight(struct Task *task);
void UpdateFlippingColumnsFromRight(struct Task *task);
void InitBlackFade(struct Task *task, s32 start, s32 end, s32 step);
void UpdateBlackFade(struct Task *task);
void StartOpeningFirstBattleScene(struct Task *task);
void StartOpeningSecondBattleScene(struct Task *task);
void UpdateOpeningBattleScene(struct Task *task);
void StartOpeningFlippingColumnsScene(struct Task *task);
void UpdateOpeningFlippingColumnsScene(struct Task *task);
void DelayOpeningCoBand(void);
void InitOpeningCoBand(struct Task *task);
void OpenOpeningCoBandWindow(struct Task *task);
void FinishOpeningCoBandReveal(struct Task *task);
void DarkenOpeningCoBand(struct Task *task);
void UpdateOpeningCoSceneFlash(void);
void StartOpeningCoScene(struct Task *task);
void UpdateOpeningCoScene(struct Task *task);
void UpdateOpeningZoomPicture(struct Task *task);
void ShowOpeningZoomPicture(struct Task *task, s32 picture);
void LoadOpeningZoomBackdrop(struct Task *task);
void UpdateOpeningZoomBackdrop(struct Task *task);
void StartOpeningWhiteFade(struct Task *task);
void UpdateOpeningWhiteFade(struct Task *task);
void StartOpeningZoomScene(struct Task *task);
void UpdateOpeningZoomScene(struct Task *task);
void EndOpeningSkipTask(void);
void InitOpeningSkipTask(struct Task *task);
void WaitOpeningSkipInput(void);
void SkipOpening(struct Task *task);
void StartTitleScreenAfterOpeningSkip(void);
void EnableOpeningSkipBg1Clear(void);
void DisableOpeningSkipBg1Clear(void);
void StartOpening_Opening(void);
bool8 IsOpeningRunning(void);

/* title/credits.c */
void UpdateCreditsResultsScroll(void);
u16 GetSepiaColor(u16 red, u16 green, u16 blue);
void ApplyCreditsBattleSepia(void);
void AnimateRankEmblem(s32 slot, s32 vramOffset);
void DrawCreditsLargeDigit(s32 x, s32 y, u8 digit);
void DrawCreditsSmallDigit(s32 x, s32 y, u8 digit);
void DrawCreditsRankLetter(s32 x, s32 y, s32 rank);
void DrawCreditsMissionResult(u32 *missionResult);
void InitCreditsBattleFade(struct Task *task);
void UpdateCreditsBattleFade(struct Task *task);
void WaitCreditsBattleDelay(struct Task *task);
void InitCreditsScreen(struct Task *task);
void UpdateCreditsFadeIn(struct Task *task);
void UpdateCreditsBattles(struct Task *task);
void StartCreditsFadeOut(struct Task *task);
void UpdateCreditsFadeOut(struct Task *task);
void EndCreditsBattles(void);
void ShowCreditsFinalPage(struct Task *task);
void UpdateCreditsFinalPageFadeIn(struct Task *task);
void InitCampaignRankScreen(struct Task *task);
void UpdateCampaignRankFadeIn(struct Task *task);
void UpdateTitleLetterZoom(struct Task *task);
void InitTitleLetterBounce(struct Task *task);
void UpdateTitleLetterBounce(struct Task *task);
void CreateCampaignRankTitle(void);
void StartCampaignRankTitleBounce(void);
void InitCampaignRankPanel(struct Task *task);
void UpdateCampaignRankPanel(struct Task *task);
void LoadCampaignRankText(void);
void UpdateCampaignRankInput(struct Task *task);
void UpdateCampaignRankFadeOut(struct Task *task);
void CreateCampaignScoreDigits(void);
void StartCredits(void);
u8 IsCreditsActive(void);
void LoadStaffCreditsGraphics(void);
void InitStaffCredits(struct Task *task);
void UpdateStaffCredits(struct Task *task);
void StartCreditsBattle(s32 battleIndex);

/* title/title_screen.c */
void WaitForTitleScreenInput(struct Task *task);
void StartTitleScreenFadeOut(struct Task *task);
void FadeOutTitleScreenToOpening(struct Task *task);
void InitTitleScreen(struct Task *task);
void UpdateTitleScreen(struct Task *task);
void StartTitleScreen(void);
u8 IsTitleScreenActive(void);
void DrawTitleLogo(void);
void DrawTitleCopyright(void);
void LoadTitleSpriteTiles(u32 unused);
void InitPressStartPrompt(struct Task *task);
void UpdatePressStartPrompt(struct Task *task);
void InitTitleLogoLeftPart(struct Task *task);
void SlideInTitleLogoLeftPart(struct Task *task);
void RaiseTitleLogoLeftPart(struct Task *task);
void InitTitleLogoRightPart(struct Task *task);
void SlideInTitleLogoRightPart(struct Task *task);
void RaiseTitleLogoRightPart(struct Task *task);
void StartTitleLogoFlash(struct Task *task);
void UpdateTitleLogoFlash(struct Task *task);

#endif /* TITLE_H */
