/*
 * Versus setup screen: choosing controllers, COs and teams, then the rules of the match, with
 * the confirmation marks, sliding panels and cursor handling.
 */

#include "system.h"
#include "text.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "link.h"
#include "title.h"
#include "sound.h"

extern u8 gTeamSelectionEndScript;
extern u8 gCoSelectionEndScript;
extern u8 *gRuleHelpTexts[];
extern u8 *gPlayerSetupHelpTexts[];
extern u8 *gBattleAnimationHelpTexts[];
extern u8 gTeamSelectionHelpText;

/* Number of frames the transition between two player setup steps counts down. */
#define STEP_TRANSITION_FRAMES 36

/* Sound played when a player confirms a choice and its mark appears. */
#define SOUND_READY_MARK 0x71

/* Offsets of the rule choice arrows from the position of their rule item. */
#define RULE_ARROW_X_OFFSET      9
#define RULE_UP_ARROW_Y_OFFSET   (-0x10)
#define RULE_DOWN_ARROW_Y_OFFSET 0x1F

/* Sound played when a rule choice changes. */
#define SOUND_RULE_MOVED 0x64

/* Number of rules shown on the rules screen. */
#define RULE_COUNT 7

/* Angle step of the pulse of the selected rule item, and the scale it pulses around. */
#define PULSE_ANGLE_STEP 0x10
#define PULSE_BASE_SCALE 0x100
#define FULL_CIRCLE      360

/* Sprite palette entries of the pulsing colour and of the two highlight colours. */
#define PALETTE_PULSE_COLOR       0x148
#define PALETTE_HIGHLIGHT_COLOR_1 0x1D9
#define PALETTE_HIGHLIGHT_COLOR_2 0x1DF

/* First entry of the highlight colours cycled by the setup screen. */
#define HIGHLIGHT_COLOR_SET 0x20

/* Position and size of the help text line at the bottom of the map. */
#define HELP_TEXT_X          3
#define HELP_TEXT_Y          0x11
#define HELP_TEXT_WIDTH      0x1A
#define HELP_TEXT_HEIGHT     2
#define HELP_TEXT_FIRST_TILE 0x174

/* Sound played when a player confirms a choice. */
#define SOUND_CHOICE_CONFIRMED 0x71

/* Byte offsets of the sprite palette entries animated by the setup screen. */
#define PALETTE_PULSE_BYTE_OFFSET       0x290
#define PALETTE_HIGHLIGHT_1_BYTE_OFFSET 0x3B2
#define PALETTE_HIGHLIGHT_2_BYTE_OFFSET 0x3BE

struct Task *task;

/* Removes the confirmation mark of a player by clearing the update function of its task. */
void CancelReadyMark(u32 player)
{
    gScreenWork2->readyMarkTasks[player]->updateFunction = 0;
}

/*
 * In the CO step, checks each player's keys: A confirms the choice and creates a mark on the
 * player's panel, B cancels a confirmed choice; only one player is handled per call.
 */
void HandleCoChoiceConfirmation(void)
{
    s32 i;

    for (i = 0; i < gScreenWork2->playerCount; i++)
    {
        if (gScreenWork2->hasConfirmed[i] == 0 && (gKeyStates[i].pressed & KEY_A))
        {
            struct Task *panel = gScreenWork2->playerPanels[i];
            s32 x, y;

            x = panel->work.panelPosition.x;
            y = panel->work.panelPosition.y;
            CreateReadyMark(i, x + 4, y + 8);
            PlaySoundEffect(SOUND_CHOICE_CONFIRMED);
            return;
        }
        if (gScreenWork2->hasConfirmed[i] == 1 && (gKeyStates[i].pressed & KEY_B))
        {
            CancelReadyMark(i);
            PlaySoundEffect(SOUND_CANCEL);
            return;
        }
    }
}

/*
 * In the team step, checks each player's keys: A confirms the team and creates a mark on the
 * player's sign, B cancels a confirmed choice; only one player is handled per call.
 */
void HandleTeamChoiceConfirmation(void)
{
    s32 i;
    s32 y;
    s32 x;
    struct Task *panel;

    for (i = 0; i < gScreenWork2->playerCount; i++)
    {
        if (gScreenWork2->hasConfirmed[i] == 0 && (gKeyStates[i].pressed & KEY_A))
        {
            panel = (struct Task *)gScreenWork2->teamPanelTasks[i];
            x = panel->work.panelPosition.x;
            y = panel->work.panelPosition.y + gScreenWork2->teams[i] * 4;
            CreateReadyMark(i, x + 1, y + 8);
            PlaySoundEffect(SOUND_CHOICE_CONFIRMED);
            return;
        }
        if (gScreenWork2->hasConfirmed[i] == 1 && (gKeyStates[i].pressed & KEY_B))
        {
            CancelReadyMark(i);
            PlaySoundEffect(SOUND_CANCEL);
            return;
        }
    }
}

/*
 * Clears every player's confirmation and the flag for coming back from the rules, starts the
 * transition countdown and counts one more running animation, before the next step of the versus
 * setup.
 */
void StartSetupStepTransition(struct Task *task)
{
    s32 i;

    for (i = 0; i < gScreenWork2->playerCount; i++)
    {
        gScreenWork2->hasConfirmed[i] = 0;
    }
    task->work.setupStepTransition.countdown = STEP_TRANSITION_FRAMES;
    gScreenWork2->isBackFromRules = 0;
    gScreenWork2->runningAnimationCount++;
}

/*
 * Counts down after the CO step, removes the confirmation marks, then opens the rules screen for
 * two players or the team step for more players.
 */
void UpdateCoSelectionEndTransition(struct Task *task)
{
    s32 countdown;
    u8 playerCount;

    countdown = task->work.setupStepTransition.countdown - 1;
    task->work.setupStepTransition.countdown = countdown;
    if ((s16)countdown == 6)
    {
        ClearTaskUpdateFunctionsByScript(&gReadyMarkScript);
    }
    if (task->work.setupStepTransition.countdown == 3)
    {
        playerCount = gScreenWork2->playerCount;
        if (playerCount == 2)
        {
            gScreenWork2->page = 0;
            gScreenWork2->setupStep = playerCount;
            CallForEachTaskByScript(&gPlayerPanelScript, (s32 (*)(s32 *))StartPlayerPanelExitUp);
            RemovePlayerPanels();
            CreateRuleItems();
            return;
        }
        gScreenWork2->setupStep = 1;
        ClearTaskUpdateFunctionsByScript(&gPlayerPanelScript);
        ClearTaskUpdateFunctionsByScript(&gPlayerPanelDropToTeamStepScript);
        ClearTaskUpdateFunctionsByScript(&gPlayerPanelDropToCoStepScript);
    }
    if ((s32)(s16)task->work.setupStepTransition.countdown < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
        gScreenWork2->runningAnimationCount--;
        ResyncLinkKeys();
    }
}

/*
 * Counts down after the team step, removes the confirmation marks and player panels, then creates
 * the items of the rules screen.
 */
void UpdateTeamSelectionEndTransition(struct Task *task)
{
    u32 countdown;

    countdown = task->work.setupStepTransition.countdown - 1;
    task->work.setupStepTransition.countdown = countdown;
    if ((s16)countdown == 6)
    {
        ClearTaskUpdateFunctionsByScript(&gReadyMarkScript);
    }
    if (task->work.setupStepTransition.countdown == 3)
    {
        PlaySoundEffect(SOUND_CURSOR);
        RemovePlayerPanels();
        CreateRuleItems();
        gScreenWork2->page = 0;
    }
    if ((s32)(s16)task->work.setupStepTransition.countdown < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
        gScreenWork2->runningAnimationCount--;
        ResyncLinkKeys();
    }
}

/*
 * Runs the team step: B returns to the CO step, each player's keys change the team, and the rules
 * screen follows once everyone has confirmed; with two players the step is skipped in both
 * directions.
 */
void UpdateTeamSelection(void)
{
    s32 i;
    s32 cancelRequested;
    s32 isLocalPlayer;
    u16 newKeys;

    cancelRequested = 0;
    gScreenWork2->playerCursor = gScreenWork2->localPlayer;
    for (i = 0; i < gScreenWork2->playerCount; i++)
    {
        if (gKeyStates[i].pressed & KEY_B)
            cancelRequested++;
        if (gScreenWork2->hasConfirmed[i] == -1)
        {
            cancelRequested = 0;
            break;
        }
    }
    if (gScreenWork2->playerCount == 2)
    {
        if (gScreenWork2->isBackFromRules == 1)
        {
            cancelRequested = 1;
        }
        else
        {
            CreateTask(&gTeamSelectionEndScript, 4);
            return;
        }
    }
    if (cancelRequested != 0)
    {
        ClearTaskUpdateFunctionsByScript(&gReadyMarkScript);
        gScreenWork2->setupStep = 0;
        CallForEachTaskByScript(&gPlayerPanelScript, (s32 (*)(s32 *))StartPlayerPanelReturnToCoStep);
        CallForEachTaskByScript(&gPlayerPanelDropToTeamStepScript,
                                (s32 (*)(s32 *))StartPlayerPanelReturnToCoStep);
        CallForEachTaskByScript(&gPlayerPanelDropToCoStepScript,
                                (s32 (*)(s32 *))StartPlayerPanelReturnToCoStep);
        CallForEachTaskByScript(&gRisingTeamSignScript, (s32 (*)(s32 *))StartPlayerSignExit);
        CallForEachTaskByScript(&gDroppingPlayerSignScript, (s32 (*)(s32 *))StartPlayerSignExit);
        return;
    }
    for (i = 0; i < gScreenWork2->playerCount; i++)
    {
        if (gScreenWork2->hasConfirmed[i] == 0)
        {
            newKeys = gKeyStates[i].repeated;
            isLocalPlayer = 0;
            if (i == (s8)gScreenWork2->localPlayer)
                isLocalPlayer = 1;
            ChangePlayerTeam(newKeys, i, isLocalPlayer);
        }
    }
    HandleTeamChoiceConfirmation();
    if (gScreenWork2->hasConfirmed[(s8)gScreenWork2->localPlayer] == 0)
        DrawTeamCursor();
    for (i = 0; i < gScreenWork2->playerCount; i++)
    {
        if (gScreenWork2->hasConfirmed[i] == 0)
            break;
    }
    if (i == gScreenWork2->playerCount)
        CreateTask(&gTeamSelectionEndScript, 4);
}

/*
 * Runs the CO step: handles each player's choice and confirmation, leaves the versus setup when B
 * is pressed, and starts the next step once everyone has confirmed.
 */
void UpdateCoSelection(void)
{
    s32 i;
    s32 cancelRequested;

    cancelRequested = 0;
    gScreenWork2->playerCursor = gScreenWork2->localPlayer * 2;
    for (i = 0; i < gScreenWork2->playerCount; i++)
    {
        if (gKeyStates[i].pressed & KEY_B)
            cancelRequested++;
        if (gScreenWork2->hasConfirmed[i] == -1)
            goto after;
    }
    if (cancelRequested != 0) /* needed to match: the loop leaves to the label */
    {
        SetTaskScriptPosition_ScreenUtil(GetCurrentTask(), &gSetupScreenCancelScript);
        CallForEachTaskByScript(&gPlayerPanelScript, (s32 (*)(s32 *))StartPlayerPanelExitDown);
        CallForEachTaskByScript(&gPlayerPanelDropToTeamStepScript, (s32 (*)(s32 *))StartPlayerPanelExitDown);
        CallForEachTaskByScript(&gPlayerPanelDropToCoStepScript, (s32 (*)(s32 *))StartPlayerPanelExitDown);
        ClearTaskUpdateFunctionsByScript(&gReadyMarkScript);
        return;
    }
after:
    UpdateLinkPlayersCo();
    HandleCoChoiceConfirmation();
    if (gScreenWork2->hasConfirmed[(s8)gScreenWork2->localPlayer] == 0)
        DrawPlayerPanelSelection();
    for (i = 0; i < gScreenWork2->playerCount; i++)
    {
        if (gScreenWork2->hasConfirmed[i] == 0)
            break;
    }
    if (i == gScreenWork2->playerCount)
        CreateTask(&gCoSelectionEndScript, 4);
}

/* Runs the current player setup step: 0 is CO selection, 1 is team selection. */
void UpdatePlayerSetupStep_VersusSetup(void)
{
    s8 step;

    step = (s8)gScreenWork2->setupStep;
    switch (step)
    {
    case 0:
        UpdateCoSelection();
        return;
    case 1:
        UpdateTeamSelection();
        return;
    }
}

/*
 * Runs the player setup part of the versus setup, choosing the step dispatcher used for link
 * play or the usual one.
 */
void UpdatePlayerSetup(void)
{
    if (gScreenWork2->linkPlay == 0)
    {
        UpdatePlayerSetupStep();
        return;
    }
    UpdatePlayerSetupStep_VersusSetup();
}

/*
 * Draws the up and down arrows around a rule item when its choice can still move that way, or
 * always if the choices wrap around.
 */
void DrawRuleChoiceArrows(s32 rule)
{
    struct Task *task;

    task = gScreenWork2->ruleItems[rule];
    if (task->work.ruleItemCursor.wrapsAround == 1 || task->work.ruleItemCursor.choice != 0)
    {
        DrawUpArrow(task->work.ruleItemCursor.x + RULE_ARROW_X_OFFSET,
                    task->work.ruleItemCursor.y + RULE_UP_ARROW_Y_OFFSET);
    }
    if (task->work.ruleItemCursor.wrapsAround == 1
        || task->work.ruleItemCursor.choice < task->work.ruleItemCursor.choiceCount - 1)
    {
        DrawDownArrow(task->work.ruleItemCursor.x + RULE_ARROW_X_OFFSET,
                      task->work.ruleItemCursor.y + RULE_DOWN_ARROW_Y_OFFSET);
    }
}

/*
 * Moves the cursor among the rules with Left and Right, wrapping around only when the key is just
 * pressed, and plays the cursor sound.
 */
void MoveRuleCursor(void)
{
    s32 cursor;
    u16 leftKeys;
    u16 rightKeys;

    cursor = gScreenWork2->ruleCursor;
    leftKeys = gKeyState->repeated;
    if (leftKeys & KEY_LEFT)
    {
        if (cursor == 0)
        {
            if (leftKeys == gKeyState->pressed)
                cursor = RULE_COUNT - 1;
        }
        else
        {
            cursor--;
        }
    }
    rightKeys = gKeyState->repeated;
    if (rightKeys & KEY_RIGHT)
    {
        if (cursor == RULE_COUNT - 1)
        {
            if (rightKeys == gKeyState->pressed)
                cursor = 0;
        }
        else
        {
            cursor++;
        }
    }
    if (cursor != gScreenWork2->ruleCursor)
    {
        gScreenWork2->pulseTimer = 0;
        PlaySoundEffect(SOUND_RULE_MOVED);
    }
    gScreenWork2->ruleCursor = cursor;
}

/*
 * Changes the choice of a rule item with Up and Down, stopping at either end or wrapping around
 * depending on the item, and plays the cursor sound on a change.
 */
void ChangeRuleChoice(struct Task *task)
{
    u8 *choice = &task->work.ruleItemCursor.choice;
    u8 wrapped;

    task->work.ruleItemCursor.previousChoice = *choice;
    if (task->work.ruleItemCursor.wrapsAround == 0)
    {
        if (gKeyState->repeated & KEY_UP)
        {
            if (*choice != 0)
                (*choice)--;
        }
        if (gKeyState->repeated & KEY_DOWN)
        {
            if (task->work.ruleItemCursor.choice < task->work.ruleItemCursor.choiceCount - 1)
                task->work.ruleItemCursor.choice++;
        }
    }
    else
    {
        if (gKeyState->repeated & KEY_UP)
        {
            wrapped = *choice;
            if (wrapped == 0)
                wrapped = task->work.ruleItemCursor.choiceCount;
            *choice = wrapped - 1;
        }
        if (gKeyState->repeated & KEY_DOWN)
        {
            if (task->work.ruleItemCursor.choice == task->work.ruleItemCursor.choiceCount - 1)
                task->work.ruleItemCursor.choice = 0;
            else
                task->work.ruleItemCursor.choice++;
        }
    }
    if (task->work.ruleItemCursor.previousChoice != task->work.ruleItemCursor.choice)
        PlaySoundEffect(SOUND_RULE_MOVED);
}

/* Clears the selected flag of all rule items, then sets it on the one under the cursor. */
void MarkSelectedRule(void)
{
    s32 i;

    for (i = 0; i < RULE_COUNT; i++)
    {
        gScreenWork2->ruleItems[i]->work.ruleItemCursor.isSelected = 0;
    }
    gScreenWork2->ruleItems[gScreenWork2->ruleCursor]->work.ruleItemCursor.isSelected = 1;
}

/*
 * Runs the rules screen: moves the cursor, changes the choices, makes the selected item pulse,
 * ends the setup with A, and goes back to the CO or team step with B.
 */
void UpdateRulesScreen(void)
{
    s32 scale;
    s32 m00;
    s32 m01;
    s32 m10;
    s32 keyPressed;

    gScreenWork2->pulseTimer++;
    MoveRuleCursor();
    ChangeRuleChoice(gScreenWork2->ruleItems[gScreenWork2->ruleCursor]);
    DrawRuleChoiceArrows(gScreenWork2->ruleCursor);
    MarkSelectedRule();

    /* Rotation matrix of the selected item, divided by a scale that pulses with time. */
    scale =
        ((s32)(GetSin((s32)((s32)gScreenWork2->pulseTimer * PULSE_ANGLE_STEP) % FULL_CIRCLE) << 0x10) >> 0x19)
        + PULSE_BASE_SCALE;
    m00 = (s16)(((s32)(GetCos(0) << 0x10) >> 0xE) / scale);
    m01 = (s16)((0 - ((s32)(GetSin(0) << 0x10) >> 0xE)) / scale);
    m10 = (s16)(((s32)(GetSin(0) << 0x10) >> 0xE) / scale);
    /* Called with word arguments to match the original call. */
    ((void (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(
        0, m00, m01, m10, (s16)(((s32)(GetCos(0) << 0x10) >> 0xE) / scale));

    keyPressed = gKeyState->pressed & KEY_A;
    if (keyPressed)
    {
        ClearTaskUpdateFunctionsByScript(&gVersusSetupScript);
    }
    else
    {
        keyPressed = gKeyState->pressed & KEY_B;
        if (keyPressed)
        {
            gScreenWork2->isBackFromRules = 1;
            EndScreenTitle();
            RemoveRuleItems(2);
            gScreenWork2->page = 1;
            PlaySoundEffect(SOUND_CANCEL);
            if (gScreenWork2->playerCount == 2)
            {
                gScreenWork2->setupStep = 0;
                CreatePlayerPanelsForCoStep();
            }
            else
            {
                CreatePlayerPanelsForTeamStep();
                gScreenWork2->setupStep = 1;
            }
        }
    }
}

/*
 * Animates three sprite palette colours of the versus setup screen: one pulses in brightness over
 * a period of 32 frames and two cycle through highlight colours every other frame.
 */
void UpdateVersusSetupColors(void)
{
    u32 frame;
    s32 pulse;
    s32 color;
    s32 level;
    u8 highlightIndex;
    u16 highlightColor;
    u8 *palette;

    frame = gFrameCounter;
    pulse = frame & 0x1F;
    if (pulse > 0xF)
    {
        pulse = 0x1F - pulse;
    }

    palette = &gPaletteBuffer;
    level = pulse + 0xA;
    color = level << 10;
    level = level << 5;
    color = color + level;
    color = color + 0xA;
    color = color + pulse;
    *(s16 *)(palette + PALETTE_PULSE_BYTE_OFFSET) = (s16)color;

    highlightIndex = 0xF;
    highlightIndex &= frame >> 1;
    highlightColor = gRankingHighlightColors[highlightIndex + HIGHLIGHT_COLOR_SET];
    *(u16 *)(palette + PALETTE_HIGHLIGHT_1_BYTE_OFFSET) = highlightColor;
    highlightColor = gRankingHighlightColors[highlightIndex + HIGHLIGHT_COLOR_SET];
    *(u16 *)(palette + PALETTE_HIGHLIGHT_2_BYTE_OFFSET) = highlightColor;

    RequestPaletteUpdate();
}

/*
 * Chooses the help sentence for the current rule or setup step and redraws it at the bottom of
 * the screen when it changes.
 */
void UpdateVersusSetupHelpText(void)
{
    u8 *cursorPtr;
    struct Task *task;
    u8 **textTable;
    s32 index;
    u8 *helpText;

    if (gScreenWork2->page == 0)
    {
        cursorPtr = (u8 *)&gScreenWork2->ruleCursor;
        if (*cursorPtr != 6)
        {
            textTable = gRuleHelpTexts;
            goto readIndex;
        }
        task = gScreenWork2->ruleItems[6];
        textTable = gBattleAnimationHelpTexts;
        index = task->work.ruleItemCursor.choice;
        goto loadText;
    }
    if ((s8)gScreenWork2->setupStep == 0)
    {
        textTable = gPlayerSetupHelpTexts;
        cursorPtr = (u8 *)&gScreenWork2->playerCursor;
readIndex:
        index = (s8)*cursorPtr;
loadText:
        helpText = textTable[index];
    }
    else
    {
        helpText = &gTeamSelectionHelpText;
    }
    if (helpText != gScreenWork2->description)
    {
        EndTextTasks();
        FillTilemapRect(&gBg0TilemapBuffer, 3, 0x11, 0x1A, 2, 0x174);
        ((struct Task *)StartText(3, 0x11, &gBg0TilemapBuffer, helpText, 0x3000, 0x100))->work.bytes[0x1E] =
            2;
        gScreenWork2->description = helpText;
    }
}

/*
 * Runs the versus setup each frame: animates colours and, when no animation is running and the
 * setup is not cancelled, updates the player setup or the rules screen and the help text.
 */
void UpdateVersusSetup(void)
{
    UpdateVersusSetupColors();
    if ((gScreenWork2->runningAnimationCount == 0) && (gVersusSetupCancelled != 1))
    {
        if (gScreenWork2->page == 1)
        {
            UpdatePlayerSetup();
        }
        else
        {
            UpdateRulesScreen();
        }
        UpdateVersusSetupHelpText();
    }
}

/*
 * Plays the cancel or confirm sound, saves the rule choices and makes the rule items leave the
 * screen, and erases the help text.
 */
void CloseVersusSetup(void)
{
    if (*(u8 *)&gVersusSetupCancelled != 0) /* read as unsigned to match */
    {
        PlaySoundEffect(SOUND_CANCEL);
    }
    else
    {
        PlaySoundEffect(SOUND_CHOICE_CONFIRMED);
    }
    RemoveRuleItems(-2);
    EndSetupSlidingSign();
    EndTextTasks();
    FillTilemapRect(&gBg0TilemapBuffer, HELP_TEXT_X, HELP_TEXT_Y, HELP_TEXT_WIDTH, HELP_TEXT_HEIGHT,
                    HELP_TEXT_FIRST_TILE);
}

/*
 * Removes the screen title and, if the setup was not cancelled, converts the choices to real rule
 * values and ends the versus setup task.
 */
void FinishVersusSetup(void)
{
    EndScreenTitle();
    if (*(u8 *)&gVersusSetupCancelled == 0)
    {
        ConvertChoicesToRules();
        EndTaskByScript(&gVersusSetupScript);
    }
}

/* Clears the cancelled flag and creates the versus setup task. */
void StartVersusSetup(void)
{
    gVersusSetupCancelled = 0;
    CreateTask(&gVersusSetupScript, 2);
}

/*
 * Creates the versus setup task with the cancelled flag already set, so that it takes no input; no
 * caller is known.
 */
void StartCancelledVersusSetup(void)
{
    gVersusSetupCancelled = 1;
    CreateTask(&gVersusSetupScript, 2);
}

/* Returns true while the versus setup task exists. */
bool8 IsVersusSetupActive(void)
{
    return FindTaskByScript((s32)&gVersusSetupScript) != -1;
}
