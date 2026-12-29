/*
 * Versus player setup screen: choice of COs, controllers and teams, the cursors of the setup
 * screen, the transition between the CO step and the team step, and the confirmation marks.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "sound.h"

/* What one of the two items under the player setup cursor keeps: the arrow offsets around it. */
struct PlayerPanelArrowOffset
{
    u32 filler[2];
    s16 upX;
    s16 upY;
    s16 downX;
    s16 downY;
};

struct PlayerPanelArrowOffsets
{
    struct PlayerPanelArrowOffset entries[2];
};

extern struct PlayerPanelArrowOffsets gPlayerPanelArrowOffsets;
extern u8 gPlayerPanelExitDownScript;
extern u8 gPlayerPanelExitUpScript;
extern u8 gPlayerPanelReturnToCoStepScript;
extern u8 gPlayerSignExitScript;
extern u32 gReadyMarkScaledSprites[];
extern u8 gReadyMarkSprite;

/* Entry point of a task script function, with the Thumb bit set. */
#define THUMB_ENTRY(func) ((s32 (*)(s32 *))((u8 *)(func) + 1))

/* Sounds used by the player setup screen. */
#define SOUND_CURSOR_MOVE 0x64
#define SOUND_STEP_DONE   0x71

/* Sprite tile slots loaded for the CO of each player. */
#define CO_FACE_TILE_BASE   0x190
#define CO_FACE_TILE_STRIDE 0x10
#define CO_ICON_TILE_BASE   0x1D0
#define CO_ICON_TILE_STRIDE 4

/* Area around a player's team sign on the team step. */
#define TEAM_CURSOR_WIDTH        0x11
#define TEAM_CURSOR_HEIGHT       0x10
#define TEAM_ARROW_X_OFFSET      9
#define TEAM_UP_ARROW_DISTANCE   4
#define TEAM_DOWN_ARROW_DISTANCE 0x1C

/* State of hasConfirmed of a player while a confirmation mark is shown. */
#define READY_MARK_UNCONFIRMED 0
#define READY_MARK_CONFIRMED   1
#define READY_MARK_CONFIRMING  0xFF

/* Number of steps of the confirmation mark's scale animation, and the base of its denominator. */
#define READY_MARK_TIMER_STEPS 3
#define READY_MARK_SCALE_BASE  0x100

/* Sprite positions are stored as 9 bits for x and 8 bits for y; the added value makes negative
   coordinates wrap into that range. */
#define SPRITE_X_WRAP 0x200
#define SPRITE_X_MASK 0x1FF
#define SPRITE_Y_WRAP 0x100
#define SPRITE_Y_MASK 0xFF

/*
 * Moves the setup cursor with Left and Right among count positions, wrapping around only when the
 * direction is newly pressed, and plays a sound when it moves.
 */
void MoveSetupCursor(s32 count)
{
    u32 cursor;
    u16 leftRepeated;
    u16 rightRepeated;

    cursor = gScreenWork2->playerCursor;
    leftRepeated = gKeyState->repeated;
    if (KEY_LEFT & leftRepeated)
    {
        if (cursor == 0)
        {
            if ((leftRepeated != 0) && (gKeyState->pressed != 0))
                cursor = count - 1;
        }
        else
        {
            cursor -= 1;
        }
    }
    rightRepeated = gKeyState->repeated;
    if (KEY_RIGHT & rightRepeated)
    {
        if (cursor == (count - 1))
        {
            if ((rightRepeated != 0) && (gKeyState->pressed != 0))
                cursor = 0;
        }
        else
        {
            cursor += 1;
        }
    }
    if (gScreenWork2->playerCursor != cursor)
        PlaySoundEffect(SOUND_CURSOR_MOVE);
    gScreenWork2->playerCursor = cursor;
}

/*
 * On Up or Down, switches the selected player between human and computer controller, making sure
 * at least one player stays human, and plays a sound.
 */
void TogglePlayerController(void)
{
    s32 player;
    s32 i;
    s32 cursor;

    cursor = gScreenWork2->playerCursor;
    player = cursor / 2;
    if (gKeyState->repeated & (KEY_UP | KEY_DOWN))
    {
        if (gScreenWork2->controllers[player] == CONTROLLER_HUMAN)
            gScreenWork2->controllers[player] = CONTROLLER_COMPUTER;
        else
            gScreenWork2->controllers[player] = CONTROLLER_HUMAN;
        for (i = 0; i < gScreenWork2->playerCount; i++)
        {
            if (gScreenWork2->controllers[i] == CONTROLLER_HUMAN)
                break;
        }
        if (i == gScreenWork2->playerCount)
        {
            if (player == 0)
                gScreenWork2->controllers[1] = CONTROLLER_HUMAN;
            else
                gScreenWork2->controllers[0] = CONTROLLER_HUMAN;
        }
        PlaySoundEffect(SOUND_CURSOR_MOVE);
    }
}

/*
 * Changes the CO of player to the previous or next available one according to the Up and Down
 * keys in keys, reloads its graphics, and plays a sound when playSound is set.
 */
void ChangePlayerCo(s32 player, u16 keys, u8 playSound)
{
    struct MatchSetup *setup;
    s32 choice;
    u8 *choiceSlot;
    u8 *choices;
    u8 co;
    int offset;

    setup = gScreenWork2;
    choices = setup->coChoices;
    choiceSlot = &choices[player];
    choice = *choiceSlot;
    if (keys & KEY_UP)
    {
        offset = setup->selectableCoCount - 1;
        choice = (choice + offset) % setup->selectableCoCount;
    }
    if (keys & KEY_DOWN)
    {
        offset = setup->selectableCoCount + 1;
        choice = (choice + offset) % setup->selectableCoCount;
    }
    if (choice != *choiceSlot)
    {
        if (playSound != 0)
            PlaySoundEffect(SOUND_CURSOR_MOVE);
        co = gScreenWork2->selectableCos[choice];
        LoadCoIconSpriteTiles(co, player * CO_ICON_TILE_STRIDE + CO_ICON_TILE_BASE);
        LoadCoFaceSpriteTiles(co, player * CO_FACE_TILE_STRIDE + CO_FACE_TILE_BASE);
        LoadCoSpritePalette_ScreenUtil(co, player);
        gScreenWork2->coChoices[player] = choice;
    }
}

/*
 * In link play, lets every player who has not confirmed change CO with their own keys; the sound
 * is played only for the local player.
 */
void UpdateLinkPlayersCo(void)
{
    s32 player;
    u16 repeatedKeys;
    s32 isLocalPlayer;

    for (player = 0; player < gScreenWork2->playerCount; player++)
    {
        if (gScreenWork2->hasConfirmed[player] == 0)
        {
            repeatedKeys = gKeyStates[player].repeated;
            isLocalPlayer = 0;
            if (player == (s8)gScreenWork2->localPlayer)
                isLocalPlayer = 1;
            ChangePlayerCo(player, repeatedKeys, isLocalPlayer);
        }
    }
}

/*
 * Applies Up and Down to the item under the cursor: the controller type if the cursor position is
 * odd, the CO if it is even.
 */
void UpdateSelectedPlayerPanel(void)
{
    if (1 & (u8)gScreenWork2->playerCursor)
    {
        TogglePlayerController();
        return;
    }
    ChangePlayerCo(gScreenWork2->playerCursor / 2, gKeyState->repeated, 1);
}

/*
 * Draws the cursor on the selected portrait or controller label, with an up and a down arrow
 * around it.
 */
void DrawPlayerPanelSelection(void)
{
    struct PlayerPanelArrowOffsets offsets;
    struct Task *panel;
    s32 cursor;
    s32 item;

    offsets = gPlayerPanelArrowOffsets;
    cursor = gScreenWork2->playerCursor;
    panel = gScreenWork2->playerPanels[cursor / 2];
    item = 1 & (u8)gScreenWork2->playerCursor;
    DrawPlayerPanelCursor(cursor);
    DrawUpArrow(panel->work.playerPanel.x + offsets.entries[item].upX,
                panel->work.playerPanel.y + offsets.entries[item].upY);
    DrawDownArrow(panel->work.playerPanel.x + offsets.entries[item].downX,
                  panel->work.playerPanel.y + offsets.entries[item].downY);
}

/* Makes the panel task fall off the bottom of the screen. */
void StartPlayerPanelExitDown(struct Task *task)
{
    SetTaskScriptPosition_ScreenUtil(task, &gPlayerPanelExitDownScript);
}

/* Makes the panel task leave by the top of the screen. */
void StartPlayerPanelExitUp(struct Task *task)
{
    SetTaskScriptPosition_ScreenUtil(task, &gPlayerPanelExitUpScript);
}

/*
 * Runs the step where COs and controllers are chosen: B leaves the screen, A goes to the rules
 * with 2 players or to the team step with more.
 */
void UpdateCoStep(void)
{
    u32 bPressed;

    MoveSetupCursor(gScreenWork2->playerCount * 2);
    UpdateSelectedPlayerPanel();
    DrawPlayerPanelSelection();
    bPressed = gKeyState->pressed & KEY_B;
    if (bPressed != 0)
    {
        SetTaskScriptPosition_ScreenUtil(GetCurrentTask(), &gSetupScreenCancelScript);
        CallForEachTaskByScript(&gPlayerPanelScript, THUMB_ENTRY(StartPlayerPanelExitDown));
        CallForEachTaskByScript(&gPlayerPanelDropToTeamStepScript, THUMB_ENTRY(StartPlayerPanelExitDown));
        CallForEachTaskByScript(&gPlayerPanelDropToCoStepScript, THUMB_ENTRY(StartPlayerPanelExitDown));
        PlaySoundEffect(SOUND_CANCEL);
        return;
    }
    if (gKeyState->pressed & KEY_A)
    {
        PlaySoundEffect(SOUND_STEP_DONE);
        if (gScreenWork2->playerCount == 2)
        {
            gScreenWork2->page = (s8)bPressed;
            gScreenWork2->setupStep = 2;
            CallForEachTaskByScript(&gPlayerPanelScript, THUMB_ENTRY(StartPlayerPanelExitUp));
            RemovePlayerPanels();
            CreateRuleItems();
            return;
        }
        gScreenWork2->setupStep = 1;
        gScreenWork2->isBackFromRules = (s8)bPressed;
        gScreenWork2->playerCursor = gScreenWork2->playerCursor / 2;
        ClearTaskUpdateFunctionsByScript(&gPlayerPanelScript);
        ClearTaskUpdateFunctionsByScript(&gPlayerPanelDropToTeamStepScript);
        ClearTaskUpdateFunctionsByScript(&gPlayerPanelDropToCoStepScript);
    }
}

/*
 * Draws the cursor and its up and down arrows around the selected player's team sign, at a height
 * that depends on the team.
 */
void DrawTeamCursor(void)
{
    struct MatchSetup *setup;
    struct Task *sign;
    s32 player;
    s32 offset;
    s32 upOffset;

    setup = gScreenWork2;
    player = setup->playerCursor;
    sign = setup->teamPanelTasks[player];
    offset = setup->teams[player] * 4;
    DrawCursorCorners(sign->work.playerSign.x, sign->work.playerSign.y + offset, 0x11, 0x10);
    DrawUpArrow(sign->work.playerSign.x + 9, sign->work.playerSign.y + (upOffset = offset - 4));
    DrawDownArrow(sign->work.playerSign.x + 9, sign->work.playerSign.y + (offset += 0x1C));
}

/*
 * Changes the team of player according to the Up and Down keys in keys, skipping a choice that
 * would put everyone in the same team, and plays a sound when playSound is set.
 */
void ChangePlayerTeam(u16 keys, s32 player, u8 playSound)
{
    s32 playerCount;
    s32 oldTeam;
    s32 i;
    s32 same;
    s32 idx = player;

    playerCount = gScreenWork2->playerCount;
    oldTeam = gScreenWork2->teams[idx];
    if (keys & KEY_UP)
    {
        s32 offset;
        s32 step;

        gScreenWork2->teams[idx] = (gScreenWork2->teams[idx] + (offset = playerCount - 1)) % playerCount;
        for (i = 0, same = 0, step = offset; i < playerCount; i++)
        {
            if (gScreenWork2->teams[0] == gScreenWork2->teams[i])
                same++;
        }
        if (same == playerCount)
            gScreenWork2->teams[idx] = (gScreenWork2->teams[idx] + step) % playerCount;
        if (playSound != 0)
        {
            if (oldTeam != gScreenWork2->teams[idx])
                PlaySoundEffect(0x64);
            else
                PlaySoundEffect(SOUND_ERROR);
        }
    }
    if (keys & KEY_DOWN)
    {
        s32 offset;
        s32 step;

        gScreenWork2->teams[idx] = (gScreenWork2->teams[idx] + (offset = playerCount + 1)) % playerCount;
        for (i = 0, same = 0, step = offset; i < playerCount; i++)
        {
            if (gScreenWork2->teams[0] == gScreenWork2->teams[i])
                same++;
        }
        if (same == playerCount)
            gScreenWork2->teams[idx] = (gScreenWork2->teams[idx] + step) % playerCount;
        if (playSound != 0)
        {
            if (oldTeam != gScreenWork2->teams[idx])
                PlaySoundEffect(0x64);
            else
                PlaySoundEffect(SOUND_ERROR);
        }
    }
}

/* Gives the panel task the script used when going back from the team step to the CO step. */
void StartPlayerPanelReturnToCoStep(struct Task *task)
{
    SetTaskScriptPosition_ScreenUtil(task, &gPlayerPanelReturnToCoStepScript);
}

/*
 * Gives the player sign task the script used when the team step is cancelled, which very likely
 * makes it leave the screen.
 */
void StartPlayerSignExit(struct Task *task)
{
    SetTaskScriptPosition_ScreenUtil(task, &gPlayerSignExitScript);
}

/*
 * Runs the step where teams are chosen: B returns to the CO step, A goes to the rules; with 2
 * players it is passed automatically.
 */
void UpdateTeamStep(void)
{
    u32 bPressed;
    u8 playerCount;

    MoveSetupCursor(gScreenWork2->playerCount);
    ChangePlayerTeam(gKeyState->repeated, gScreenWork2->playerCursor, 1);
    DrawTeamCursor();
    playerCount = gScreenWork2->playerCount;
    if (playerCount == 2)
    {
        if (gScreenWork2->isBackFromRules == 1)
            gKeyState->pressed = playerCount;
        else
            gKeyState->pressed = KEY_A;
    }
    bPressed = gKeyState->pressed & KEY_B;
    if (bPressed != 0)
    {
        gScreenWork2->setupStep = 0;
        gScreenWork2->playerCursor = (s8)((u8)gScreenWork2->playerCursor * 2);
        CallForEachTaskByScript(&gPlayerPanelScript, THUMB_ENTRY(StartPlayerPanelReturnToCoStep));
        CallForEachTaskByScript(&gPlayerPanelDropToTeamStepScript,
                                THUMB_ENTRY(StartPlayerPanelReturnToCoStep));
        CallForEachTaskByScript(&gPlayerPanelDropToCoStepScript, THUMB_ENTRY(StartPlayerPanelReturnToCoStep));
        CallForEachTaskByScript(&gRisingTeamSignScript, THUMB_ENTRY(StartPlayerSignExit));
        CallForEachTaskByScript(&gDroppingPlayerSignScript, THUMB_ENTRY(StartPlayerSignExit));
        PlaySoundEffect(SOUND_CANCEL);
        return;
    }
    if (gKeyState->pressed & KEY_A)
    {
        RemovePlayerPanels();
        CreateRuleItems();
        gScreenWork2->page = (s8)bPressed;
        PlaySoundEffect(SOUND_STEP_DONE);
    }
}

/* Runs the current player setup step: 0 for COs and controllers, 1 for teams. */
void UpdatePlayerSetupStep(void)
{
    s8 step;

    step = gScreenWork2->setupStep;
    switch (step)
    {
    case 0:
        UpdateCoStep();
        return;
    case 1:
        UpdateTeamStep();
        return;
    }
}

/* Sets the confirmation mark's animation counter to its starting value. */
void InitReadyMark(struct Task *task)
{
    task->work.readyMark.timer = READY_MARK_TIMER_STEPS;
}

/* Draws a player's confirmation mark at normal size at its position. */
void DrawReadyMark(struct Task *task)
{
    DrawSprite((task->work.readyMark.x + SPRITE_X_WRAP) & SPRITE_X_MASK,
               (task->work.readyMark.y + SPRITE_Y_WRAP) & SPRITE_Y_MASK, &gReadyMarkSprite, 0);
}

/*
 * Shrinks a player's confirmation mark from enlarged to normal size, then marks the player as
 * confirmed.
 */
void UpdateReadyMarkAppearing(struct Task *task)
{
    s32 denominator;
    s32 m00;
    s32 m01;
    s32 m10;
    s32 timer;

    denominator = ((s32)task->work.readyMark.timer << 6) + READY_MARK_SCALE_BASE;
    m00 = (s16)((GetCos(0) * 4) / denominator);
    m01 = (s16)((-(GetSin(0) * 4)) / denominator);
    m10 = (s16)((GetSin(0) * 4) / denominator);
    ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(task->work.readyMark.spriteIndex, m00, m01,
                                                                 m10, (s16)((GetCos(0) * 4) / denominator));
    DrawSprite((task->work.readyMark.x + SPRITE_X_WRAP) & SPRITE_X_MASK,
               (task->work.readyMark.y + SPRITE_Y_WRAP) & SPRITE_Y_MASK,
               gReadyMarkScaledSprites[task->work.readyMark.spriteIndex], 0);
    timer = (u16)task->work.readyMark.timer - 1;
    task->work.readyMark.timer = timer;
    if ((s16)timer < 0)
    {
        task->work.readyMark.timer = READY_MARK_TIMER_STEPS;
        ClearTaskUpdateFunction(gCurrentTask);
        gScreenWork2->hasConfirmed[task->work.readyMark.spriteIndex] = READY_MARK_CONFIRMED;
    }
}

/*
 * Makes a player's confirmation mark narrower and taller until it vanishes, then marks the player
 * as not confirmed.
 */
void UpdateReadyMarkDisappearing(struct Task *task)
{
    s16 timerValue;
    s32 denominatorX;
    s32 denominatorY;
    s32 m00;
    s32 m01;
    s32 m10;
    s32 m11;
    s32 timer;

    timerValue = task->work.readyMark.timer;
    denominatorX = (s32)timerValue << 6;
    denominatorY = ((READY_MARK_TIMER_STEPS - (s32)timerValue) << 6) + READY_MARK_SCALE_BASE;
    m00 = (s16)((GetCos(0) * 4) / denominatorX);
    m01 = (s16)((-(GetSin(0) * 4)) / denominatorY);
    m10 = (s16)((GetSin(0) * 4) / denominatorX);
    m11 = (s16)((GetCos(0) * 4) / denominatorY);
    ((void (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(task->work.readyMark.spriteIndex, m00, m01,
                                                                  m10, m11);
    DrawSprite((task->work.readyMark.x + SPRITE_X_WRAP) & SPRITE_X_MASK,
               (task->work.readyMark.y + SPRITE_Y_WRAP) & SPRITE_Y_MASK,
               gReadyMarkScaledSprites[task->work.readyMark.spriteIndex], 0);
    gScreenWork2->hasConfirmed[task->work.readyMark.spriteIndex] = READY_MARK_CONFIRMING;
    timer = (u16)task->work.readyMark.timer - 1;
    task->work.readyMark.timer = timer;
    if ((u16)timer == 0)
    {
        gScreenWork2->hasConfirmed[task->work.readyMark.spriteIndex] = READY_MARK_UNCONFIRMED;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Creates the confirmation mark of a player at a position and starts its animation.
 */
void CreateReadyMark(s32 player, s32 x, s32 y)
{
    struct Task *task;

    task = CreateTask(&gReadyMarkScript, 1);
    task->work.readyMark.x = x;
    task->work.readyMark.y = y;
    task->work.readyMark.spriteIndex = player;
    gScreenWork2->readyMarkTasks[player] = task;
    gScreenWork2->hasConfirmed[player] = READY_MARK_CONFIRMING;
}
