#ifndef CO_H
#define CO_H

/* Commanding Officers (COs), their bonuses and their powers. */

#include "constants.h"

struct EventCommand;
struct Task;
struct Unit;

/*
 * Work data of the CO selection screen (0x48 bytes): selected CO, row of small faces with its scroll and
 * opening, arrows, portrait slide and the selection being made.
 */
struct CoSelectWork
{
    /* 0x00 */ u8 filler00[0x22];
    /* 0x22 */ s16 selectedPosition; /* position of the selected CO in the list of selectable COs; the u8 read in its second byte is faceCos[i - 1] with i from 6 down to 1, not a field */
    /* 0x24 */ u8 faceCos[8]; /* CO numbers of the row of faces: 0 to 6 = faces shown, 3 = selected CO, 7 = face entering during a scroll */
    /* 0x2c */ u8 faceSlots[8]; /* graphics slot of each face, gives its tiles and palette; 7 = spare slot */
    /* 0x34 */ s16 leftArrowOffset; /* pixels to the left, set to 0x10 by a scroll to the left, then back to 0 */
    /* 0x36 */ s16 rightArrowOffset; /* pixels to the right, set to 0x10 by a scroll to the right, then back to 0 */
    /* 0x38 */ u16 scrollState; /* 0 = still, 1 = previous CO asked, 2 = next CO asked, 0xB = scroll to the previous CO, 0xC = scroll to the next CO; often read as s16 */
    /* 0x3a */ u16 scrollFrame; /* frame of the scroll, which lasts 12 frames */
    /* 0x3c */ s16 faceFlipDelay; /* frames before the selected face starts to flip, 0 = no wait */
    /* 0x3e */ s16 colorTimer; /* 0 to 59, moves the colors of the arrows and of the player marker */
    /* 0x40 */ u16 openingTimer; /* 0 to 9 = wait, 0xA to 0x19 = the faces spread out, 0xFF = opening finished */
    /* 0x42 */ u8 portraitSlide; /* slide of the large portrait during a scroll, 0 = in place */
    /* 0x43 */ u8 coCount; /* number of selectable COs */
    /* 0x44 */ u8 selectionIndex; /* entry of gChosenCos being chosen, copied from gCoSelectionIndex; 0 = no player marker */
};

/*
 * Pictures and texts of one CO (0x24 bytes, indexed by CO number): large portrait, name picture,
 * descriptions and victory dialogue.
 */
struct CoGraphics
{
    /* 0x00 */ u8 *portraitGraphics; /* large picture, compressed */
    /* 0x04 */ u8 *nameGraphics; /* name picture, compressed */
    /* 0x08 */ u16 portraitXOffset; /* pixels, added to the x position of the large picture */
    /* 0x0a */ u8 emblemTile; /* first of 4 tiles in the emblems shown beside the War Room records */
    /* 0x0b */ u8 missionDialogueIndex; /* place of the CO among the victory dialogues of a campaign mission */
    /* 0x0c */ u8 *selectionDescription; /* text of the CO selection screen */
    /* 0x10 */ struct EventCommand *victoryDialogue; /* event script started after a victory outside Field Training and Campaign */
    /* 0x14 */ u8 *firstPageText; /* CO screen, first description */
    /* 0x18 */ u8 *powerPageText; /* CO screen, description of the CO Power */
    /* 0x1c */ u8 *thirdPageText; /* CO screen, last description */
    /* 0x20 */ u8 labelRowOffset; /* CO screen: moves the labels of the third page down, in tiles */
    /* 0x21 */ u8 filler21[3];
};

/*
 * Task of the CO portrait that slides across the screen when a CO Power is used, seen as a whole: the
 * header of struct Task, then in its work area the end signal, position and speed.
 */
struct CoPowerPortraitTask
{
    /* 0x00 */ void *script; /* header of struct Task, down to data */
    /* 0x04 */ void *command;
    /* 0x08 */ void (*updateFunction)(); /* set to 0 when the slide is finished */
    /* 0x0c */ void (*endFunction)();
    /* 0x10 */ u16 delay;
    /* 0x12 */ u16 isWaitingToRun;
    /* 0x14 */ u8 priority;
    /* 0x15 */ u8 filler15[3];
    /* 0x18 */ void *data;
    /* 0x1c */ u8 filler1C[2];
    /* 0x1e */ s16 stopRequested; /* not 0 = end the slide out now, then back to 0 */
    /* 0x20 */ s16 x; /* pixels, stops at 0x82 on the way in and -0x80 on the way out; signed because it becomes negative, though often read as u16 */
    /* 0x22 */ u16 y; /* pixels */
    /* 0x24 */ u16 speedX; /* speed to the left when sliding out, 1/256 pixel per frame, 0x80 more each frame */
};

/*
 * Effect of one CO Power on the units of the active player (0xC bytes, indexed by CO number): graphics of
 * the effect, test that selects the units and function that changes them.
 */
struct CoPowerUnitEffect
{
    /* 0x00 */ u8 pictureNumber; /* effect picture shown on the unit */
    /* 0x01 */ u8 paletteNumber; /* palette of the effect picture */
    /* 0x02 */ u8 filler02[2];
    /* 0x04 */ s32 (*isUnitAffected)(); /* takes a struct Unit *, not 0 = the power applies to it; 0 = this CO has no unit effect */
    /* 0x08 */ void (*applyToUnit)(); /* takes a struct Unit * and applies the power to it */
};

/* ---- variables ---- */

extern u8 gSelectableCos[];
extern u8 gCoSelectionIndex;
extern volatile u16 gMeteorTargetY;
extern u16 gMeteorTargetX;
extern s16 gCoPanelSidePositions[2];
extern u8 gCoBandPalettes;
extern u8 gCoFaceGraphics;
extern u8 gCampaignCursorCycleColors;
extern u8 gButtonPulseColors;
extern s16 gPlayerUnitBase[];
extern u32 gCoPowerNames[];
extern struct CoGraphics gCoGraphics[];
extern u8 gCoPortraitSprite;
extern const u8 gCoScreenScript[];
extern u8 gMapImpactSprite;
extern u8 gMeteorShadowTaskScript;

/* ---- functions ---- */

/* co/co_data.c */
u8 GetPlayerCoArmy(s32 player);
u8 *GetSelectableCoList(void);
s32 BuildSelectableCoList(void);
void BuildCoSelectWheel(void);
void InitCoSelection(void);
void StoreCoSelection(void);
u8 GetCoGraphicsId(u8 co);
void *GetCoFaceSpriteTiles(u8 co);
void *GetCoSmallFaceTiles(u8 co);
u16 GetPlayerCoMusic(u8 player);
s32 PlayPlayerCoMusic(u16 player);
void *GetCoFaceTiles(u16 co);
void *GetCoPortraitTiles(u8 co, u8 expression);
void *GetCoPalette(u16 co);
void LoadCoFaceTiles(u16 co, u16 tileNumber);
void LoadCoSpritePalette(u16 co, u16 paletteNumber);

/* co/co_power.c */
void SetCoPowerMeter(u8 player, s32 value);
void AddToCoPowerMeter(u8 player, s32 amount);
s32 IsCoPowerActive(u8 player);
void ClearCoPowerActive(u8 player);
s32 GetCoPowerMeter(u8 player);
s32 GetCoPowerCost(u8 player);
s32 IsCoPowerReady(u8 player);
u8 CheckCoPowerNewlyReady(u8 player);
void IncrementCoPowerUseCount(u8 player);
u8 GetCoPowerUseCount(u8 player);
void UseCoPower(u8 player);
void SetCoPowerActive(void);
void StartCoPowerUnitEffects(void);
void StartOlafPower(void);
void StartNellPower(void);
s32 IsUnitAffectedByArmyWidePower(void);
s32 IsUnitAffectedByAndyPower(void);
s32 IsUnitAffectedByMaxPower(struct Unit *unit);
s32 IsUnitAffectedByGritPower(struct Unit *unit);
s32 IsUnitAffectedBySamiPower(struct Unit *unit);
s32 IsUnitAffectedByEaglePower(struct Unit *unit);
void RepairUnitForFree(struct Unit *unit);
void ClearUnitActedFlag(struct Unit *unit);
void ApplyNoUnitEffect(void);
void InitCoPowerUnitEffects(struct Task *task);
void UpdateCoPowerUnitEffects(struct Task *task);
void StartEaglePower(char *dst, const char *src);
void StartAndyPower(char *dst, const char *src);
void LoadTsunamiGraphics(void);
void ScrollTsunamiBackground(void);
void ScrollToTsunamiHitUnit(struct Task *task);
void StartTsunamiHitEffect(struct Task *task);
void InitTsunamiDamage(struct Task *task);
void UpdateTsunamiDamage(struct Task *task);
void ApplyTsunamiDamageAtOnce(void);
void InitTsunamiBlend(void);
void FadeInTsunami(struct Task *task);
void FadeOutTsunami(struct Task *task);
void EndTsunamiScreenEffect(void);
void StartCo9Power(void);
void StartCo7Power(void);
void DamageUnitAt(s32 x, s32 y, s32 val);
void ChooseMeteorTarget(struct Task *task);
void StopMapPaletteAnimations(void);
void RestoreMapPalettes(void);
void StartMeteorImpact(struct Task *task);
void ApplyMeteorDamage(struct Task *task);
void StartStrongMeteorPower(void);
void StartWeakMeteorPower(void);
void LoadCoPowerMapEffectGraphicsDefault(u8 pictureNumber, u8 paletteNumber);
void StartCoPowerMapEffectDefault(u8 x, u8 y);

/* co/co_panel.c */
void DrawActiveCoPortrait(void);
void AnimateCoPowerMeterColor(void);
void LoadCoPowerMeterTiles(s32 player);
void DrawActivePlayerCoPanel(s16 arg0);
void DrawCoPanel(s16 x, s16 y, u16 playerNumber);
void SlideCoPanelToRight(void);
void SlideCoPanelToLeft(void);
void DrawSlidingCoPanel(void);
void DrawCoPanelOnLeft(void);
void DrawCoPanelOnRight(void);
void DrawCoPanelAwayFromCursor(void);
void QueueCoPanel(u32 mode);

/* co/co_power_meter.c */
void ResetCoPowerMeter(u8 player);

/* co/co_power_sequence.c */
void DrawCoPowerPortrait(void);
void QueueCoPowerPortrait(struct CoPowerPortraitTask *task);
void InitCoPowerPortraitPosition(struct CoPowerPortraitTask *task);
void HoldCoPowerPortrait(struct CoPowerPortraitTask *task);
void SlideCoPowerPortraitIn(struct CoPowerPortraitTask *task);
void SlideCoPowerPortraitOut(struct CoPowerPortraitTask *task);
void AnimatePowerNameLetterIn(void);
void PreparePowerNameLetterOut(void);
void AnimatePowerNameLetterOut(void);
void CreatePowerNameLetter(s32 x, s32 letter);
void UpdatePowerNameLetters(struct Task *task);
void StartPowerNameAnimation(u8 *text);
void LoadPowerNameLetterTiles(u8 *text);
void ScrollCoPowerBackground(struct Task *task);
void SetUpCoPowerScreen(struct Task *task);
void FadeInCoPowerScreen(struct Task *task);
void SignalCoPowerPortrait(struct Task *task);
void FadeOutCoPowerScreen(struct Task *task);
void ApplyCoPower(struct Task *task);
void PlayActivePlayerCoMusic(void);
void ReloadActivePlayerWindowGraphics(void);
void ShowActiveCoDialogue(s32 text);
void StartCoPowerDialogue(struct Task *task);
void WaitForCoPowerDialogue(struct Task *task);
void StartCoPowerSequence(u8 player);

/* co/co_power_map_effect.c */
void LoadCoPowerMapEffectGraphics(u8 effectIndex, u8 paletteIndex, u16 firstTile, u16 paletteSlot);
void StartCoPowerMapEffect(u16 x, u16 y, u16 firstTile, u16 paletteSlot);
u32 IsCoPowerMapEffectActive(void);
void InitCoPowerMapEffect(struct Task *task);
void GrowCoPowerMapEffect(struct Task *task);
void AnimateCoPowerMapEffect(struct Task *task);

/* co/co_screen.c */
void UpdateCoScreenArmyIcon(void);
void CreateCoScreenArmyIcon(u16 x, u16 y, u16 tileOffset, u16 palette);
void LoadCoPortraitGraphics(s8 co, u16 tile);
u16 GetCoPortraitXOffset(u16 co);
void UpdateCoScreenPlayerAndSprites(void);
void DrawCoScreenPageText(void);
void RedrawCoScreenPage(s8 co);
void ShowCoOnCoScreen(u16 co);
void InitCoScreen(void);
void ChangeCoScreenPage(void);
void UpdateCoScreen(void);
void EndCoScreenArmyIcons(void);
void CleanUpCoScreen(void);
void OpenCoScreen(void);

/* co/co_select.c */
void LoadCoCursorGraphics(u16 tile, s32 palette);
void DrawCoCursorOpeningFrame(s16 x, s16 y, u16 tile, u16 palette, u16 frame);
void DrawCoCursor(s16 x, s16 y, s32 tile, u32 palette);
void UpdateCoCursorOpening(struct Task *task);
void ShowCoCursor(void);
void ClearCoDescription(void);
void PrintCoDescription(void);
void FlipCoFaceClosed(void);
void FlipCoFaceOpen(void);
void StartCoFaceFlip(u16 x, u16 y, u16 tileOffset);
void LoadCoNameGraphics(u16 co, u16 tile, s32 useCommonPicture);
void DrawCoName(s16 x, s16 y, s16 co, u16 tile, u16 palette);
void LoadCoPortrait(u16 co, s16 tile, u16 palette);
void LoadSelectedCoFace(void);
void StartSelectedCoFaceFlip(void);
void InitCoCarousel(void);
void LoadEnteringCoFace(void);
void RotateCoCarouselSlots(void);
void DrawCoCarousel(void);
void DrawSelectedCoPortrait(void);
void UpdateCoCarousel(void);
void InitCoSelectScreen(void);
void HandleCoSelectExit(struct Task *task);
void SetCoSelectBlending(void);
void ResetCoCarouselIntro(void);
void UpdateCoSelectScreen(void);
void StartCoSelectUpdate(void);
void EndCoSelectTasks(void);
void StartMenuBackgroundScroll(void);
void OpenCoSelectScreen(void);

/* co/meteor_strike.c */
void InitMeteorShadowBlend(void);
void DrawMeteorShadow(void);
void UpdateMeteorShadow(struct Task *task);
void UpdateRedPaletteFades(void);
void StartMeteorFlash(struct Task *task);
void UpdateMeteorRedFlash(struct Task *task);
void UpdateMeteorWhiteFlash(struct Task *task);
void InitMeteorFall(struct Task *task, s32 x, s32 y);
void UpdateMeteorFall(struct Task *task);

/* co/map_impact.c */
void UpdateMapImpactShake(struct Task *task);
void EndMapImpactSprites(void);
void StartMapImpactEffect(s32 x, s32 y);
u8 IsMapImpactEffectActive(void);

#endif /* CO_H */
