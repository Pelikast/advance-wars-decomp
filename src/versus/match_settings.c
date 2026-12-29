/*
 * Match settings: the default player setup, the table of rule settings and their
 * values, the rule settings screen, and applying the chosen rules to the game.
 */

#include "system.h"
#include "text.h"
#include "turn.h"
#include "menu.h"
#include "versus.h"

enum
{
    RULE_VALUE_BYTE = 1,
    RULE_VALUE_WORD = 4
};

extern struct RuleSetting gRuleSettings[];
extern const u8 gRuleSettingsTaskScript[];

#define RULE_LABEL_X        8
#define RULE_VALUE_TEXT_X   16
#define RULE_VALUE_NUMBER_X 20
#define RULE_LIST_TOP_Y     2
#define RULE_CURSOR_X       64

/*
 * Sets default values for the four players: armies 1 to 4, COs 1, 3, 9 and 6, and,
 * outside Versus, player 1 human and the others computer players with separate teams.
 */
void SetDefaultPlayerSetup(void)
{
    s16 i;

    gPlayers->army = 0;
    for (i = 1; i <= 4; i++)
        gGameState.armies[i] = i;
    gGameState.cos[1] = 1;
    gGameState.cos[2] = 3;
    gGameState.cos[3] = 9;
    gGameState.cos[4] = 6;
    if (gGameState.gameMode != GAME_MODE_VERSUS)
    {
        gGameState.controllers[1] = CONTROLLER_HUMAN;
        gGameState.controllers[2] = CONTROLLER_COMPUTER;
        gGameState.controllers[3] = CONTROLLER_COMPUTER;
        gGameState.controllers[4] = CONTROLLER_COMPUTER;
        ResetPlayerTeams();
    }
}

/* Empty function, called as a step of the same task script as the default player setup. */
void nullsub_803A2B4(void)
{
}

/* Empty function with no known caller. */
void nullsub_803A2B8(void)
{
}

/* Returns the number of entries in the table of rule settings, which ends with an empty label. */
u8 CountRuleSettings(void)
{
    u8 index;
    u8 count;
    struct RuleSetting *settings;

    settings = gRuleSettings;
    count = 1;
    if (settings->label != 0)
    {
        do
        {
            index = count;
            count = index + 1;
        } while (gRuleSettings[index].label != 0);
    }
    return (u8)(count - 1);
}

/* Returns the current value of a rule setting, read as 1 or 4 bytes according to the table. */
s32 GetRuleSettingValue(u8 settingIndex)
{
    s32 result = 0;
    u32 index = settingIndex;

    switch (gRuleSettings[index].valueSize)
    {
    case RULE_VALUE_BYTE:
        result = *(u8 *)gRuleSettings[index].value;
        break;

    case RULE_VALUE_WORD:
        result = *(s32 *)gRuleSettings[index].value;
        break;
    }
    return result;
}

/* Stores a value in a rule setting, as 1 or 4 bytes according to the table. */
void SetRuleSettingValue(u8 settingIndex, s32 arg1)
{
    u32 index = settingIndex;

    switch (gRuleSettings[index].valueSize)
    {
    case RULE_VALUE_BYTE:
        *(u8 *)gRuleSettings[index].value = arg1;
        return;

    case RULE_VALUE_WORD:
        *(s32 *)gRuleSettings[index].value = arg1;
        return;
    }
}

/*
 * Draws all rule settings with their label and current value (text or number); the text style
 * depends on a per-setting flag for the current animation option.
 */
void DrawRuleSettings(void)
{
    u8 i = 0;
    u8 style;
    s32 flag;
    s32 y;
    u32 settingValue;

    FillTilemapEntries((u16 *)&gBg0TilemapBuffer, 0x800, 0x174);
    while (gRuleSettings[i].label != 0)
    {
        style = gRuleSettings[i].textStyleFlags[gGameState.animationOption];
        flag = 1;
        if (style != 0)
            flag = 0;
        y = (s16)((i << 1) + RULE_LIST_TOP_Y);
        ((s32 (*)(s32, s32, void *, s32, s32, s32))DrawTextImmediately)(
            RULE_LABEL_X, y, &gBg0TilemapBuffer, (s32)gRuleSettings[i].label, 0x8000, flag);
        settingValue = GetRuleSettingValue(i);
        if (gRuleSettings[i].valueTexts != 0)
        {
            ((s32 (*)(s32, s32, void *, s32, s32, s32))DrawTextImmediately)(
                RULE_VALUE_TEXT_X, y, &gBg0TilemapBuffer, (s32)gRuleSettings[i].valueTexts[settingValue],
                0x8000, flag);
        }
        else
        {
            ((s32 (*)(s32, s32, void *, s32, s32, s32))DrawNumber)(RULE_VALUE_NUMBER_X, y, &gBg0TilemapBuffer,
                                                                   settingValue, 0x8000, flag);
        }
        i++;
    }
    RequestBgTilemapUpdate(0);
}

/*
 * Prepares the rule settings screen: backgrounds, fog and CO Powers turned on by default,
 * characters, window, first drawing of the list, and the last row number stored in the task.
 */
void InitRuleSettingsScreen(struct Task *task)
{
    SetupBackgrounds(&gDefaultBackgroundSetup);
    gGameState.fog = 1;
    gGameState.coPowersEnabled = 1;
    ShowMenuBackground();
    CreateTaskGetIndex(&gMenuBackgroundScrollTaskScript, 0);
    LoadRuleCharacters(0);
    LoadWindowGraphics(0);
    DrawWindow(7, 1, 0xF, 0x10);
    ((s32 (*)(void *))DrawRuleSettings)(task);
    task->work.ruleSettings.lastRow = (s16)(CountRuleSettings() - 1);
}

/*
 * Reads the keys on the rule settings screen: up and down choose a row, left and right change
 * its value, A or Start confirms, B cancels; also draws the cursor.
 */
void UpdateRuleSettingsScreen(struct Task *task)
{
    s32 redraw;
    u32 settingValue;

    redraw = 0;
    if (gKeyState->pressed & (KEY_A | KEY_START))
    {
        task->updateFunction = 0;
        return;
    }
    if (gKeyState->pressed & KEY_B)
    {
        gScriptCancelRequested = 1;
        task->updateFunction = 0;
        return;
    }
    if (gKeyState->repeated & KEY_UP)
    {
        if (task->work.ruleSettings.selectedRow == 0)
        {
            if (gKeyState->pressed & KEY_UP)
            {
                task->work.ruleSettings.selectedRow = task->work.ruleSettings.lastRow;
                redraw = 1;
            }
        }
        else
        {
            task->work.ruleSettings.selectedRow = (s16)(task->work.ruleSettings.selectedRow - 1);
        }
    }
    if (gKeyState->repeated & KEY_DOWN)
    {
        if (task->work.ruleSettings.selectedRow == task->work.ruleSettings.lastRow)
        {
            if (gKeyState->pressed & KEY_DOWN)
            {
                task->work.ruleSettings.selectedRow = 0;
                redraw = 1;
            }
        }
        else
        {
            task->work.ruleSettings.selectedRow = (s16)(task->work.ruleSettings.selectedRow + 1);
        }
    }
    if (gKeyState->repeated & KEY_RIGHT)
    {
        settingValue = GetRuleSettingValue((u8)task->work.ruleSettings.selectedRow);
        if (settingValue < gRuleSettings[task->work.ruleSettings.selectedRow].maximum)
        {
            settingValue += gRuleSettings[task->work.ruleSettings.selectedRow].step;
            redraw = 1;
        }
        SetRuleSettingValue((u8)task->work.ruleSettings.selectedRow, settingValue);
    }
    if (gKeyState->repeated & KEY_LEFT)
    {
        settingValue = GetRuleSettingValue((u8)task->work.ruleSettings.selectedRow);
        if (settingValue > gRuleSettings[task->work.ruleSettings.selectedRow].minimum)
        {
            settingValue -= gRuleSettings[task->work.ruleSettings.selectedRow].step;
            redraw = 1;
        }
        SetRuleSettingValue((u8)task->work.ruleSettings.selectedRow, settingValue);
    }
    if (redraw != 0)
    {
        ((s32 (*)(void *))DrawRuleSettings)(task);
    }
    DrawMenuCursor(RULE_CURSOR_X,
                   (s32)(((u16)task->work.ruleSettings.selectedRow << 0x14) + 0x100000) >> 0x10, 3);
}

/*
 * On leaving the rule settings screen, copies player 1's starting funds to the other players,
 * converts weather choice 3 into clear weather with random weather mode, and stops the
 * background scrolling.
 */
void ApplyRuleSettings(void)
{
    struct GameState *state = &gGameState;

    state->startingFunds[2] = state->startingFunds[1];
    state->startingFunds[3] = state->startingFunds[1];
    state->startingFunds[4] = state->startingFunds[1];
    if (state->weather == 3)
    {
        state->weather = 0;
        state->weatherMode = 1;
    }
    EndTaskByScript(&gMenuBackgroundScrollTaskScript);
}

/* Starts the task script of the rule settings screen. */
void StartRuleSettingsScreen(void)
{
    CreateTask(gRuleSettingsTaskScript, 0);
}

/*
 * Returns 1 if at least one player still in the game is in the same team as player 1, otherwise 0;
 * used once the battle is over.
 */
s32 HasPlayerOneTeamWon(void)
{
    u8 count;
    u8 player;

    count = 0;
    player = 1;
    do
    {
        if (IsPlayerInGame(player) != 0 && gPlayers[1].team == gPlayers[player].team)
            count++;
        player++;
    } while (player <= 4);
    if (count != 0)
        return 1;
    return 0;
}

/* Empty function called before the closing function of each game mode at the end of a battle. */
void BattleEndStub(void)
{
}
