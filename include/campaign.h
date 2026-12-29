#ifndef CAMPAIGN_H
#define CAMPAIGN_H

/* Campaign and the scripted events of its maps. */

#include "constants.h"

struct Task;
struct UnitListEntry;

/*
 * One of the ten event scripts that can run at the same time (0x18 bytes): script, current command, waiting
 * function and delay, then the values that some commands wait for or print.
 */
struct Event
{
    /* 0x00 */ void *script; /* starting script, 0 = free entry */
    /* 0x04 */ void *command; /* current script command, 16 bytes each */
    /* 0x08 */ void (*waitFunction)(); /* called each frame while the event waits, 0 = none; receives the address of the event */
    /* 0x0c */ u16 delay; /* counts down before the next command runs, probably in frames */
    /* 0x0e */ s16 counter; /* set to 0 when the dialogue window starts sliding out */
    /* 0x10 */ s8 saveSlot; /* battle save slot number, given to the event of the save screen */
    /* 0x11 */ u8 awaitedPlayer; /* player whose turn is awaited */
    /* 0x12 */ s16 awaitedDay; /* day awaited, negative = any day */
    /* 0x14 */ u8 *text; /* text printed by PrintEventTextCommand */
};

/*
 * Working data of the campaign map screen (0x7C bytes): CO choices and selection cursor, scroll towards a
 * mission, dotted path, enemy CO panel and list of missions played.
 */
struct CampaignMap
{
    /* 0x00 */ u16 unk00;
    /* 0x02 */ u8 filler02[0x1C];
    /* 0x1e */ u16 selectedCoIndex; /* index in coChoices; also often read as s16 */
    /* 0x20 */ u8 filler20[4];
    /* 0x24 */ s16 crosshairStep; /* step of the drawing of the mission crosshair, ends after 14 */
    /* 0x26 */ u16 scrolledCoIndex; /* selectedCoIndex for which the scroll was started; a difference restarts it */
    /* 0x28 */ u16 unk28;
    /* 0x2a */ s16 enemyPanelOffset; /* slide of the enemy CO panel */
    /* 0x2c */ u16 cursorSlideDistance; /* set to 0x18 for a move of one row, 0x30 when the cursor wraps around; no new move until it is 0 */
    /* 0x2e */ u16 cursorSlidesDown; /* 0 = the cursor slides up, other = it slides down */
    /* 0x30 */ u8 markerAnimationTimer; /* 0 to 23, the mission markers change image every 6 frames */
    /* 0x31 */ u8 step; /* current step of the CO selection */
    /* 0x32 */ u8 scrollDirections; /* bits: 1 = Y decreases, 2 = Y increases, 4 = X decreases, 8 = X increases */
    /* 0x33 */ u8 scrollStep; /* progress of the scroll, complete at 120 */
    /* 0x34 */ u16 scrollDistanceX; /* pixels between the start and the target; read as s16 for the division */
    /* 0x36 */ u16 scrollDistanceY; /* pixels, same */
    /* 0x38 */ u16 targetScrollX; /* background 3 scroll that shows the mission, pixels; sometimes read as s16 */
    /* 0x3a */ u16 targetScrollY;
    /* 0x3c */ u8 filler3C[4];
    /* 0x40 */ u16 startScrollX; /* background 3 scroll when the movement began, pixels */
    /* 0x42 */ u16 startScrollY;
    /* 0x44 */ u8 unk44; /* used for the dots of the path between missions */
    /* 0x45 */ u8 unk45; /* used for the dots of the path between missions */
    /* 0x46 */ s8 pathState; /* dotted path to the mission, 2 = finished */
    /* 0x47 */ u8 unk47; /* set to 1 when the scroll to the mission of the selected CO starts */
    /* 0x48 */ u8 coChoiceCount; /* number of COs that can be chosen, 1 to 3 */
    /* 0x49 */ u8 unk49; /* 0 when the screen is loaded */
    /* 0x4a */ bool8 isSpeedUpHeld; /* A or B is held */
    /* 0x4b */ u8 enemyCo; /* CO number */
    /* 0x4c */ u8 unk4C;
    /* 0x4d */ u8 coChoices[3]; /* CO numbers; unused places repeat the previous CO */
    /* 0x50 */ u16 coPanelOffsets[3]; /* pixels, slide of each CO panel to the left */
    /* 0x56 */ s8 coFaceOffsets[3]; /* pixels, 0 to 0x24; the face of the selected CO slides to the right */
    /* 0x59 */ u8 coSelectionStarted; /* 0 until the player can choose a CO */
    /* 0x5a */ u8 missionPath[0x1E]; /* mission numbers in the order played, the next mission last */
    /* 0x78 */ u8 enemyRevealState; /* 0 when the screen is loaded */
    /* 0x79 */ u8 missionChoices[3]; /* mission played with each CO choice; 0xFF = does not depend on the CO */
};

/*
 * One command of an event script (16 bytes): command number, a pointer and up to three arguments whose
 * meaning depends on the command; a script is an array of these commands.
 */
struct EventCommand
{
    /* 0x00 */ u8 commandNumber; /* probably selects the function that runs the command */
    /* 0x01 */ u8 filler01[3];
    /* 0x04 */ void *data; /* depends on the command: text to print, script to continue, function to call or compressed map */
    /* 0x08 */ u16 argument1; /* depends on the command: CO, player number, cursor x or x offset (signed), keys to press */
    /* 0x0a */ u16 argument2; /* depends on the command: portrait picture, day (negative = any), controller, cursor y or y offset (signed) */
    /* 0x0c */ u32 argument3; /* depends on the command: wait counter after a key press, probably in frames; one command reads a pointer */
};

/*
 * Description of one built-in map (0x3C bytes, indexed by map number): data, opening, campaign functions,
 * name, number of players, computer player parameters, then CO, army and team of each player.
 */
struct MapInfo
{
    /* 0x00 */ void *fieldTrainingName; /* text; its first byte is also read once as a number of sets of starting units to skip */
    /* 0x04 */ void *data; /* identifies the map when its number is searched from its data */
    /* 0x08 */ void *openingData; /* opening event script when category is 2 or less, 0 = default opening; probably the positions of the starting units of the COs in the other case */
    /* 0x0c */ u8 filler0C[4];
    /* 0x10 */ void (*advanceCampaign)(); /* appears to choose the next campaign map, 0 = none */
    /* 0x14 */ void (*postBattleFunction)(); /* called when a campaign battle is finished, 0 = none */
    /* 0x18 */ u8 *name; /* probably the map name returned for built-in maps */
    /* 0x1c */ u8 playerCount;
    /* 0x1d */ u8 filler1D[1];
    /* 0x1e */ u16 category; /* 0 = Field Training, 1 = Campaign, others = map lists of the other modes; probably */
    /* 0x20 */ u16 targetDays; /* days expected for the best speed score */
    /* 0x22 */ u8 aiParameterCombination; /* combination of computer player parameters, 0xFF = use only the set found with aiParameterRow */
    /* 0x23 */ u8 aiParameterRow; /* row of the table of parameter sets, 12 entries per row, one per CO */
    /* 0x24 */ u8 filler24[0xC];
    /* 0x30 */ u8 cos[4]; /* CO number of players 1 to 4; the entry of player 1 is not used in Campaign and War Room */
    /* 0x34 */ u8 armies[4]; /* army of players 1 to 4 */
    /* 0x38 */ u8 teams[4]; /* team of players 1 to 4 */
};

/* Settings of the dialogue window: background palette, then CO and picture of the portrait. */
struct DialogueSettings
{
    /* 0x00 */ u8 paletteNumber; /* background palette of the window: 8 by default, 15 = colours of the active player */
    /* 0x01 */ u8 portraitCo; /* CO number of the portrait, 0 by default */
    /* 0x02 */ u8 portraitPicture; /* which picture of that CO is shown, 0 by default */
};

/*
 * State of the campaign score display of the stats screen (4 bytes): rank icons created, selected score and
 * number of scores available.
 */
struct CampaignScoreScreen
{
    /* 0x00 */ u16 iconCount; /* rank icons created so far, gives the next free slot */
    /* 0x02 */ u8 selectedScore; /* 0 or 1, index in the two campaign scores of the player progress */
    /* 0x03 */ u8 scoreCount; /* campaign scores available, 0 to 2; 0 = no score display */
};

/*
 * CO choices of one campaign mission (4 bytes, indexed by mission): up to three playable COs, then flags
 * for the CO panels and the enemy CO.
 */
struct MissionCoChoices
{
    /* 0x00 */ s8 playableCos[3]; /* CO numbers, -1 = none; the first one is always set */
    /* 0x03 */ u8 showCoPanelsBeforeBriefing:1; /* 1 = the playable CO panels are shown before the briefing */
    /* 0x03 */ u8 holdBackLastCo:1; /* 1 = the panel of the last CO is held back */
    /* 0x03 */ u8 enemyCoPlayer:3; /* player number of the enemy CO, 1 to 4 */
    /* 0x03 */ u8 isEnemyCoHidden:3; /* 0 = enemy CO shown, other values = hidden at first */
};

/*
 * Work memory of the screen shown before a Field Training or Campaign mission: slide of the CO portrait and
 * banner, timer and flip of the mission title.
 */
struct MissionIntroWork
{
    /* 0x00 */ u8 filler00[0x1E];
    /* 0x1e */ u16 portraitOffsetX; /* pixels left before the CO portrait is in place, 0x50 at the start, 4 less each frame */
    /* 0x20 */ s16 bannerScrollX; /* pixels, negative while the mission number banner slides in, 0 = in place */
    /* 0x22 */ s16 timer; /* frames left before the screen ends, counted once the banner is in place */
    /* 0x24 */ s16 titleFlipSpeed; /* 40 times the change of the title's vertical scale per frame; 2000 at the start, 1 less each frame */
    /* 0x26 */ u16 titleHalfTurns; /* half turns done by the title, the flip stops at 10 */
    /* 0x28 */ u16 missionIndex;
};

/*
 * Rule for one player action (8 bytes, list ended by rule 0xFF): whether the action is forbidden or runs an
 * event script.
 */
struct ActionRule
{
    /* 0x00 */ u8 rule; /* 1 = forbidden, 2 = runs the script, 0xFF = end of the list */
    /* 0x01 */ u8 action; /* action number, such as a key or a menu item */
    /* 0x02 */ u8 filler02[2];
    /* 0x04 */ struct EventCommand *script; /* script started when the rule is 2, 0 = none */
};

/*
 * Position of one mission on the campaign map (4 bytes), used for the markers, the path dots and the
 * scrolling.
 */
struct MissionMapPosition
{
    /* 0x00 */ u16 x; /* pixels on the campaign map picture; the scroll that centres the mission is x - 0x7A */
    /* 0x02 */ u16 y; /* pixels on the campaign map picture; the scroll that centres the mission is y - 0x47 */
};

/*
 * Task of the Yes/No question of the dialogue window, seen as a whole: the header of struct Task, whose
 * data field is the tilemap, then in its work area the selected answer and the screen refresh function.
 */
struct YesNoChoiceTask
{
    /* 0x00 */ void *script; /* header of struct Task, down to tilemap */
    /* 0x04 */ void *command;
    /* 0x08 */ void (*updateFunction)();
    /* 0x0c */ void (*endFunction)();
    /* 0x10 */ u16 delay;
    /* 0x12 */ u16 isWaitingToRun;
    /* 0x14 */ u8 priority;
    /* 0x15 */ u8 filler15[3];
    /* 0x18 */ void *tilemap; /* data field of struct Task: u16 tilemap cells where the answers and the cursor are drawn */
    /* 0x1c */ u8 filler1C[2]; /* start of the work area */
    /* 0x1e */ s16 selectedAnswer; /* 0 = Yes, 1 = No; copied to gDialogueAnswer when A is pressed */
    /* 0x20 */ u8 filler20[8];
    /* 0x28 */ s32 unk28; /* given to ClearDialogueTextArea when the answer is chosen */
    /* 0x2c */ void (*updateTilemap)(); /* refreshes the screen after the tilemap has changed */
};

/* ---- variables ---- */

extern u16 gDialogueWindowTilemapBuffer[];
extern u8 gClearedMissionCount;
extern struct CampaignScoreScreen gCampaignScoreScreen;
extern s16 gEventKeyOverride;
extern u16 gDialogueBlendWeightA;
extern s32 gUnitMoveEndFunction;
extern struct Event gActiveEvents[];
extern u16 gDialogueAnswer;
extern u16 gEventKeys;
extern struct DialogueSettings gDialogueSettings;
extern s32 gDialogueWindowDrawFunction;
extern s32 gEventTriggered[10];
extern u16 gDialogueBlendWeightB;
extern s16 gTurnState;
extern struct ActionRule gActionRules[];
extern u8 gArmyWindowPalettes;
extern u8 gCoIconPalette;
extern u8 gCoIconTiles;
extern struct MapInfo gMapInfos[];
extern u8 *gOneTimeEventFlagsPtr;
extern u8 *gOneTimeEventFlagsPtr2;
extern u8 gMissionBriefingDialogues[];

/* ---- functions ---- */

/* campaign/event_commands.c */
s32 WaitFramesCommand(s16 eventIndex);
s32 CallFunctionCommand(s16 eventIndex);
void WaitForMapTransition(struct Event *event);
s32 SetMapNumberCommand(s16 eventIndex);
s32 StartMapTransitionCommand(s16 eventIndex);
void EndEventCommand(s16 eventIndex);
s32 HoldEventCommand(void);
s32 SetByteCommand(s16 eventIndex);
s32 SetHalfwordCommand(s16 eventIndex);
s32 SetWordCommand(s16 eventIndex);
s32 CopyByteCommand(s16 eventIndex);
s32 CopyHalfwordCommand(s16 eventIndex);
s32 CopyWordCommand(s16 eventIndex);
void WaitForMapScroll(struct Event *event);
s32 ScrollMapCommand(s16 eventIndex);
s32 CreateUnitCommand(s16 eventIndex);
bool8 PressKeysCommand(s16 eventIndex);
void EnableEventKeyOverride(void);
void DisableEventKeyOverride(void);
s32 DisableEventKeyOverrideCommand(u16 eventIndex);
s32 EnableEventKeyOverrideCommand(u16 eventIndex);
void CommitDialogueSlideOffset(void);
s32 StopOtherEventsCommand(s16 eventIndex);
bool8 ChangeDialoguePortraitCommand(s16 eventIndex);
void DrawShiftedDialoguePortrait(u8 shift);
void SlideDialoguePortraitIn(struct Event *event);
void SlideDialoguePortraitOut(struct Event *event);
bool8 SetDialoguePortraitCommand(s16 eventIndex);
void LoadDialoguePortrait(u8 co, u8 picture);
void DrawDialoguePortrait(u8 co, u8 picture);
void SlideDialogueWindowIn(struct Event *event);
s32 OpenDialogueWindowCommand(s16 eventIndex);
void ResumeDialogueWindowDisplay(void);
void SuspendDialogueWindowDisplay(void);
void SlideDialogueWindowOut(struct Event *event);
s32 CloseDialogueWindowCommand(s16 eventIndex);
void QueueDialogueTilemapCopy(void);
void WaitForTextEnd(struct Event *event);
s32 PrintDialogueTextCommand(s16 eventIndex);
s32 PrintBg0DialogueTextCommand(s16 eventIndex);
s32 PrintEventTextCommand(s16 eventIndex);
s32 ShowMapInfoPanelCommand(u16 eventIndex);
s32 HideMapInfoPanelCommand(u16 eventIndex);
s32 UseActivePlayerDialoguePaletteCommand(u16 eventIndex);
s32 UseDefaultDialoguePaletteCommand(u16 eventIndex);
s32 LoadPlayerDialoguePaletteCommand(s16 eventId);
s32 LoadActivePlayerWindowPaletteCommand(u16 eventId);
s32 WaitForTurnPlayStartCommand(u16 eventId);
s32 WaitForTurnPlayEndCommand(u16 eventId);
s32 CallFunctionCommand_EventCommands(s16 eventId);
void WaitForPlayerDay(void *event);
s32 WaitForPlayerDayCommand(s16 eventId);
void WaitForCoPower(struct Event *event);
s32 WaitForCoPowerCommand(s16 eventId);
s32 SetDialogueWindowDrawFunctionCommand(s16 eventId);
s32 SetWaitFunctionCommand(s16 eventId);
s32 WaitForKeysCommand(s16 eventId);
s16 JumpCommand(s16 eventId);
s16 JumpIfCommand(s16 eventId);
u8 SetPlayerControllerCommand(s16 eventId);
s32 SetDefeatConditionsCommand(s16 eventId);
s32 SetPlayerCoCommand(s16 eventId);
s32 SetDialogueCoCommand(s16 eventId);
s32 ResetActionRulesTo0Command(u16 eventId);
s32 ResetActionRulesTo1Command(u16 eventId);
s32 SetActionRulesTo0Command(s16 eventId);
s32 SetActionRulesTo1Command(s16 eventId);
void nullsub_8018064(void);
void nullsub_8018068(void);
s32 SetActionScriptsByEvent(s16 eventId);
s32 SetCursorPositionByEvent(s16 eventId);
s32 MoveCursorByEvent(s16 eventId);
void DrawEventCursor(struct Event *event);
bool8 ShowCursorByEvent(s16 eventId);
s32 HideCursorByEvent(u16 eventId);
s32 WaitForBattleEndByEvent(s16 eventId);
s32 SkipCommandByEvent(s16 eventId);
s32 EndTurnByEvent(u16 eventId);

/* campaign/events.c */
void InitEvents(void);
u8 IsAnyEventActive(void);
s16 FindEventByScript(void *script);
void ClearEvent(struct Event *event);
void EndEvent(s16 eventIndex);
s32 EndEventByScript(u32 script);
struct Event *StartEvent(s32 script);
void RunEventCommands(s16 eventIndex);
void RemoveForbiddenKeys(void);
void UpdateEvents(void);
void WaitDialogueButton(struct YesNoChoiceTask *task);
void EndTextIfSkipped(void);
void DrawYesNoCursor(struct YesNoChoiceTask *task);
void DrawYesNoChoice(struct YesNoChoiceTask *task);
void UpdateYesNoChoice(struct YesNoChoiceTask *task);
u8 *SkipLists(u8 *list, u32 terminator, s8 listCount, s32 stride);
void CreateCoStartingUnits(void);
void CreateUnitsFromList(struct UnitListEntry *entries);
void ResetActionRules(s8 defaultRule);
void SetActionRule(u8 rule, u8 action, s32 script);
void SetActionRules(u8 rule, u8 *actions);
u8 GetActionRule(u8 action);
u8 ApplyActionRule(u8 action);
void StartCoDialogue(s32 text, s32 portraitCo, s32 portraitPicture);
u32 IsCoDialogueActive(void);
void DisableFixedLuck(void);
void EnableFixedLuck(void);
void AllowCoPowers(void);
void ForbidCoPowers(void);
void SetDialogueWindowDrawFunction(s32 function);
void ClearDialogueWindowDrawFunction(void);
void SetUnitMoveEndFunction(s32 function);
void ClearUnitMoveEndFunction(void);
void CallUnitMoveEndFunction(void);
s32 IsMovePathStoppedByEnemy(void);

/* campaign/map_events.c */
void AdvanceCampaignMap(void);
void RunMapPostBattleFunction(void);
void DeclareTeamVictory(u8 winningPlayer, u8 defeatReason);
void DeclarePlayer1Victory(void);
void DeclarePlayer2Victory(void);
void ClearDialogueAnswer(void);
void SetDialogueAnswer(u8 answer);
void RememberCurrentMap(void);
void RestoreRememberedMap(void);

/* campaign/campaign_branching.c */
void AdvanceToNextMission(void);
void SelectMissionVariantForSecondCo(void);
void SelectNextMissionByFlag1(void);
void AdvanceFiveMissions(void);
void SelectMissionVariantForCo(void);
void LeaveMissionVariantForCo(void);
void SelectNextMissionByFlags2To4(void);
void SelectNextMissionByFlag18(void);
void UpdateCampaignUnlocks(void);

/* campaign/cursor_event_conditions.c */
s32 TriggerEventIfCursorAtX3Y5(void);
s32 TriggerEventIfCursorAtX6Y5(void);
s32 TriggerEventIfCursorAtX5Y3(void);
s32 TriggerEventIfCursorAtX8Y3OrX7Y4(void);
s32 TriggerEventIfCursorAtX6Y5B(void);
s32 TriggerEventIfCursorAtX9Y5(void);
void TriggerEventAlways(void);
void TriggerEventAlwaysB(void);
s32 TriggerEventIfCursorAtX10Y4(void);
s32 TriggerEventIfCursorAtX11Y6OrX10Y7(void);
s32 TriggerEventIfCursorAtX9Y5B(void);
void TriggerEventAlwaysC(void);
void TriggerEventAlwaysD(void);
s32 TriggerEventIfCursorAtX3Y3(void);
s32 TriggerEventIfCursorAtX6Y3(void);

/* campaign/event_conditions.c */
void TriggerEventAlwaysA(void);
s32 TriggerEventIfCursorAtX3Y6A(void);
s32 TriggerEventIfCursorAtX5Y6A(void);
void TriggerEventAlwaysB_EventConditions(void);
void TriggerEventIfSecondPlayerHasNoInfantry(void);
s32 TriggerEventIfCursorAtX1Y3A(void);
s32 TriggerEventIfCursorAtX4Y3A(void);
s32 TriggerEventIfCursorAtX1Y6(void);
s32 TriggerEventIfCursorAtX3Y6B(void);
s32 TriggerEventIfCursorAtX4Y3B(void);
s32 TriggerEventIfCursorAtX3Y6C(void);
s32 TriggerEventIfCursorAtX5Y6OrX4Y6(void);
s32 TriggerEventIfCursorAtX5Y6B(void);
s32 TriggerEventIfCursorAtX7Y4(void);
s32 TriggerEventIfCursorAtX3Y3A(void);
s32 TriggerEventIfCursorAtX10Y4_EventConditions(void);
s32 TriggerEventIfCursorAtX5Y4A(void);
s32 TriggerEventIfCursorAtX4Y4(void);
s32 TriggerEventIfCursorAtX6Y4(void);
s32 TriggerEventIfCursorAtX5Y4B(void);
s32 TriggerEventIfCursorAtX3Y3B(void);
s32 TriggerEventIfCursorAtX2Y2(void);
s32 TriggerEventIfCursorAtX5Y2A(void);
s32 TriggerEventIfCursorAtX5Y3_EventConditions(void);
void TriggerEventAlwaysC_EventConditions(void);
s32 TriggerEventIfCursorAtX2Y1(void);
s32 TriggerEventIfCursorAtX8Y1(void);
s32 TriggerEventIfCursorAtX1Y2(void);
s32 TriggerEventIfCursorAtX3Y2A(void);
s32 TriggerEventIfCursorAtX3Y2B(void);
s32 TriggerEventIfCursorAtX5Y2B(void);
s32 TriggerEventIfCursorAtX5Y2C(void);
s32 TriggerEventIfCursorAtX11Y2(void);
s32 TriggerEventIfCursorAtX12Y2(void);
s32 TriggerEventIfCursorAtX12Y8(void);
s32 TriggerEventIfCursorAtX1Y4(void);
s32 TriggerEventIfCursorAtX1Y3B(void);
s32 TriggerEventIfCursorAtX1Y3C(void);
s32 TriggerEventIfCursorAtX1Y9(void);
void TriggerEventAlwaysD_EventConditions(void);
s32 TriggerEventIfCursorAtX2Y3(void);
s32 TriggerEventIfCursorAtX6Y5OrX5Y6(void);
void TriggerEventAlwaysE(void);
void TriggerEventIfPlayer2HasNoUnits(void);
void ClearFirstPlayerUnitTypeCounters(void);
s32 TriggerEventWhenCursorAtX3Y6(void);
s32 TriggerEventWhenCursorAtX3Y2(void);
void TriggerEventAlways_EventConditions(void);
void TriggerEventWhenArmy2LacksTypes16And17(void);
void TriggerEventWhenArmy2LacksType19(void);
s32 TriggerEventWhenCursorAtX4Y4(void);
void TriggerEventAlwaysB2(void);
s32 TriggerEventWhenCursorAtX5Y4(void);
void TriggerEventAlwaysC2(void);
s32 TriggerEventUpToDay4(void);
s32 TriggerEventUpToDay10(void);
s32 TriggerEventFromDay10(void);
void TriggerEventOnDay2(void);
void TriggerEventOnDay3(void);
void TriggerEventUpToDay10B(void);
void TriggerEventFromDay10B(void);
s32 TriggerEventWhenCursorAtX11Y2(void);
s32 TriggerEventWhenCursorAtX6Y1(void);
s32 TriggerEventWhenCursorAtX6Y1B(void);
s32 TriggerEventWhenCursorAtX9Y1(void);
void TriggerEventAlwaysD2(void);
s32 TriggerEventWhenCursorAtX1Y4(void);
void TriggerEventAlwaysE_EventConditions(void);
s32 TriggerEventWhenCursorAtX6Y8(void);
s32 TriggerEventWhenCursorAtX10Y8(void);
void TriggerEventAlwaysF(void);
s32 TriggerEventWhenCursorAtX3Y7(void);
s32 TriggerEventWhenCursorAtX5Y7(void);
s32 TriggerEventWhenCursorAtX2Y7(void);
s32 TriggerEventWhenCursorAtX5Y7B(void);
s32 TriggerEventWhenCursorAtX5Y7C(void);
s32 TriggerEventWhenCursorAtX6Y4(void);
s32 TriggerEventWhenCursorAtX6Y3(void);
s32 TriggerEventWhenCursorAtX6Y5(void);
void TriggerEventAlwaysG(void);
s32 TriggerEventWhenCursorAtX10Y8B(void);
void TriggerEventAlwaysH(void);
s32 TriggerEventWhenCursorAtX4Y7(void);
s32 TriggerEventWhenCursorAtX7Y7(void);
s32 TriggerEventWhenCursorAtX3Y2B(void);
s32 TriggerEventWhenCursorAtX5Y2(void);
s32 TriggerEventWhenCursorAtX2Y0(void);
s32 TriggerEventWhenCursorAtX7Y2OrX8Y1(void);
s32 TriggerEventOnce(void);
s32 TriggerEventOnceB(void);

/* campaign/field_training_events.c */
s32 TriggerOneTimeEventSet2Bit2(void);
s32 TriggerOneTimeEventSet2Bit3(void);
s32 TriggerIfCursorAtX3Y7(void);
s32 TriggerIfCursorAtX4Y7(void);
s32 TriggerIfCursorAtX2Y7(void);
s32 TriggerOneTimeEventSet3Bit0(void);
s32 TriggerOneTimeEventSet3Bit1(void);
s32 TriggerOneTimeEventSet3Bit2(void);
s32 TriggerOneTimeEventSet2Bit0(void);
s32 TriggerIfCursorAtX9Y6(void);
s32 TriggerOneTimeEventSet1Bit1(void);
s32 TriggerOneTimeEventSet1Bit2(void);
s32 TriggerOneTimeEventSet1Bit3(void);
u16 StartCoPowerReadyAfterMoveEvent(void);
s32 SetCoPowerReadyMoveEndCheck(void);
s32 TriggerIfCoPowerReadyAfterMove(void);
u16 StartCoPowerReadyEvent(void);
s32 TriggerIfCoPowerReady(void);
u16 EndFieldTrainingEvent(void);

/* campaign/campaign_events.c */
void TriggerAndSetFlagIfPlayer2HasNoUnits(void);
void SetCampaignFlag0(void);
void SetCaptureLimitTo12(void);
void TriggerIfPlayer2LostByProperties(void);
void TriggerIfPlayer1IsCo4(void);
void TriggerIfPlayer1IsCo2(void);
void TriggerIfPlayer1IsCo1(void);
void TriggerIfPlayer1IsCo2B(void);
void TriggerIfWithinDay8(void);
u32 SetCampaignFlag2(void);
void TriggerIfPlayer1IsCo1B(void);
void TriggerIfPlayer1IsCo2C(void);
s32 TriggerIfWithinDay10Or14(void);
u16 SetCampaignFlag3(void);
void SetCaptureLimitTo15(void);
void TriggerIfPlayer2LostByPropertiesB(void);
s32 TriggerIfWithinDay12Or16(void);
u16 SetCampaignFlag4(void);
s32 TriggerUnlessCampaignFlags2To4Set(void);
u32 SetCampaignFlag5(void);
void SetCaptureLimitTo16(void);
void TriggerIfPlayer2LostByPropertiesC(void);
void SetCaptureLimitTo12B(void);
s32 SetCampaignFlag6(void);
void TriggerIfPlayer2LostByPropertiesD(void);
s32 SetCampaignFlag7(void);
u16 SetCampaignFlag8(void);
s32 SetCampaignFlag9(void);
u16 SetCampaignFlag10(void);
s16 SetCampaignFlag11(void);
s32 SetCampaignFlag12(void);
s32 SetCampaignFlag13(void);
void SetDayLimitTo15(void);
u32 SetCampaignFlag14(void);
void TriggerIfPlayer2LostByPropertiesE(void);
s8 SetCampaignFlag15(void);
u32 SetCampaignFlag16(void);
s32 SetCampaignFlag17(void);
void CheckPlayer1CoIs2(void);
void CheckPlayer1CoIs4(void);
void CheckPlayer2CoIs5(void);
void CheckPlayer2CoIs3(void);
void CheckPlayer3CoIs8(void);
void CheckPlayer3CoIs6(void);
void CheckPlayer3CoIs9(void);
u8 ChooseAllyCosFromCampaignFlags(void);
void CreateAllyCoUnits(void);

/* campaign/script_commands.c */
u8 IsEventTriggered(void);
u8 GetSecondEventFlag(void);
s32 IsDialogueAnswerYes(void);
void CheckSecondCampaignFlag(void);
void StartNextPlayerTurn(void);
void SetActivePlayerFundsTo20000(void);
void ClearEventTrigger(void);
void ClearAllEventFlags(void);
void EnableFog(void);
void StartWeather1Change(void);
void EnableRandomWeather(void);
void StartWeather0Change(void);
void StartWeather1ChangeCopy(void);
void StartWeather2Change(void);
void FixWeather(void);
void EnableCoPowers(void);
void DisableCoPowers(void);
void PlaySoundEffect104(void);
void PlayMusic215(void);
void PlayMusic220(void);
void PlayMusic221(void);
void PlayMusic222(void);
void SetCoPowerMeterTo30000(u8 player);
void DisableCoPowerMeter(u8 player);

/* campaign/campaign_map.c */
void *GetCoIconTiles(s32 co);
u8 GetMissionEnemyCo(void);
void LoadCampaignMapCommonTiles(void);
void FindMissionForEachCoChoice(void);
void LoadCampaignMapBackground(void);
void StartSelectedCoDialogue(void);
void StopSelectedCoDialogue(void);
void SetupCampaignMapBlend(void);
void LoadCampaignMapScreen(void);
void StartScrollToSelectedMission(void);
void UpdateCampaignCoSelection(void);
void ShowMissionBriefing(void);
void DrawCoSelectionCursor(void);
void UpdateCoSelectionCursor(void);
void StartEnemyCoReveal(void);
void UpdateEnemyCoPanel(void);
void SetupTranslucentDialogueWindow(void);
void StartCoPanelSlide(struct Task *task);
void UpdateCoPanelSlide(struct Task *task);
u8 ShowCoPanelsInSequence(void);
void OpenEnemyCoPanel(void);
void UpdateMissionBriefing(void);
void DrawCoPanelBackgrounds(void);
void ResetCoPanelOffsets(void);
void UpdateCampaignMapSprites(void);
void WaitCampaignMapDelay(void);
void ComputeCampaignMapScroll(void);
void StepCampaignMapScroll(void);
void StartScrollToNextMission(void);
void UpdateScrollToNextMission(void);
void StartScrollToSelectedMission_CampaignMap(void);
void UpdateScrollToSelectedMission(void);
void DrawMissionPathDots(void);
void StopMissionPathDots(void);
void ResetMissionPathDots(void);
void UpdateMissionPathDots(void);
void DrawMissionCrosshair(void);
void ResetMissionCrosshairTimer(void);
void EraseMissionCrosshair(void);
void FinishMissionCrosshair(void);
void StartMissionCrosshair(void);
void WaitMissionCrosshair(void);
void CycleMissionCrosshairColors(void);
void StopMissionCrosshairColors(void);
void StopEnemyCoPanel(void);
void StopCoSelectionCursor(void);
void StartCampaignMapSprites(void);
void StopCampaignMapSprites(void);
void StartCampaignMap(void);
void FreeCampaignMap(void);

/* campaign/mission_intro.c */
void InitMissionTitleFlip(void);
void UpdateMissionTitleFlip(void);
void CreateMissionTitleSprite(u16 x, u16 y);
s32 GetCampaignMissionTitleGraphics(u16 missionNumber);
void LoadMissionIntroScreen(void);
void UpdateMissionIntroBanner(void);
void InitMissionIntroPortrait(void);
void UpdateMissionIntroPortrait(void);
void SetupMissionIntroBlend(void);
void StartMissionIntroPortrait(void);
void EndMissionIntroTasks(void);
void StartMissionIntro(void);

/* campaign/campaign_score_screen.c */
void DrawCampaignScoreUpArrow(s32 x, s32 y);
void DrawCampaignScoreDownArrow(s32 x, s32 y);
void UpdateCampaignScoreSelection(void);
void UpdateCampaignScoreScreen(void);
void CloseCampaignScoreScreen(void);
void StartCampaignScoreScreen(void);
bool8 IsCampaignScoreScreenActive(void);
void ShowSelectedCampaignRank(void);
void DrawSelectedCampaignScore(void);

#endif /* CAMPAIGN_H */
