/*
 * Debug menu for a player's data: controller, funds, CO power meter, team and CO, with the
 * fog and sort settings. Also holds a range-stepping helper and a function that unlocks everything.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "link.h"
#include "ai.h"
#include "sound.h"
#include "misc.h"

#define MAX_PLAYERS   4
#define MAX_FUNDS     999999
#define FUND_STEP     50000
#define CO_POWER_STEP 10000
#define MAX_CO_ID     11
#define MAX_TEAM      3

enum
{
    DEBUG_LINE_CONTROLLER = 1,
    DEBUG_LINE_FUNDS,
    DEBUG_LINE_CO_POWER,
    DEBUG_LINE_TEAM,
    DEBUG_LINE_CO,
    DEBUG_LINE_FOG,
    DEBUG_LINE_SORT
};

/* DrawDebugString as seen by this menu: the y coordinate is a 16-bit value. */
typedef void (*DebugStringDrawer)(s32, u16, void *);

extern u8 *gDebugOffOnTexts2[];
extern u8 *gDebugArmyColorTexts[];
extern u8 *gDebugControllerTexts[];
extern u8 *gDebugCoNames[];
extern u8 *gDebugSortTexts[];
extern u8 gDebugTextForce[];
extern u8 gDebugTextPlay[];
extern u8 gDebugTextMoney[];
extern u8 gDebugTextBreak[];
extern u8 gDebugTextTeam[];
extern u8 gDebugTextCo[];
extern u8 gDebugTextFog[];
extern u8 gDebugTextSort[];
extern u8 gDebugTextColor[];
extern u8 gDebugTextCursor[];
extern const u8 gDebugPlayerMenuScript[];

#define SOUND_SCRIPT_STEP 0x86

#define PLAYER_PROGRESS_STAGE 0x1D

#define DEBUG_LABEL_X    8
#define DEBUG_VALUE_X    0x40
#define DEBUG_CENTER_X   0x50
#define DEBUG_FUNDS_X    0x68
#define DEBUG_ROW_HEIGHT 8

/* Plays sound effect 0x86; used as a step in task scripts. */
void PlayScriptStepSound(void)
{
    PlaySoundEffect(SOUND_SCRIPT_STEP);
}

/*
 * Returns already plus the step, limited to the range minValue to maxValue; if wrap is nonzero,
 * stepping on from a limit wraps to the other one.
 */
s32 StepValueInRange(s32 currentValue, s32 step, s32 minValue, s32 maxValue, u8 wrap)
{
    s32 room;
    s32 distance;

    if (step == 0)
    {
        return currentValue;
    }
    if (wrap != 0)
    {
        if ((currentValue != minValue) || (step >= 0))
        {
            if ((currentValue != maxValue) || (step <= 0))
            {
                goto checkStep;
            }
            goto returnMin;
        }
        goto returnMax;
    }
checkStep:
    if (step < 0)
    {
        distance = 0 - step;
        room = currentValue - minValue;
        if (room >= 0)
        {
            if (room >= distance)
            {
                do
                {
                    goto checkUpper;
                } while (0);
            }
            goto returnMin;
        }
        if ((minValue - currentValue) >= distance)
        {
            goto checkUpper;
        }
returnMin:
        return minValue;
    }
checkUpper:
    if ((step > 0) && ((maxValue - currentValue) < step))
    {
returnMax:
        return maxValue;
    }
    return currentValue + step;
}

/*
 * Selects the active player and the first editable line of the debug player menu.
 */
void InitDebugPlayerMenu(struct Task *task)
{
    task->work.debugPlayerMenu.player = gActivePlayer;
    task->work.debugPlayerMenu.line = 1;
}

/*
 * Draws and runs the debug menu that edits a player's controller, funds, power meter, team and CO,
 * plus the fog and sort settings. L and R change player, A or B closes the menu.
 */
void UpdateDebugPlayerMenu(struct Task *task)
{
    s8 dir;
    u8 id = task->work.debugPlayerMenu.player;

    ((DebugStringDrawer)DrawDebugString)(DEBUG_LABEL_X, 0, gDebugTextForce);
    ((DebugStringDrawer)DrawDebugString)(DEBUG_LABEL_X, DEBUG_ROW_HEIGHT, gDebugTextPlay);
    ((DebugStringDrawer)DrawDebugString)(DEBUG_LABEL_X, DEBUG_ROW_HEIGHT * 2, gDebugTextMoney);
    ((DebugStringDrawer)DrawDebugString)(DEBUG_LABEL_X, DEBUG_ROW_HEIGHT * 3, gDebugTextBreak);
    ((DebugStringDrawer)DrawDebugString)(DEBUG_LABEL_X, DEBUG_ROW_HEIGHT * 4, gDebugTextTeam);
    ((DebugStringDrawer)DrawDebugString)(DEBUG_LABEL_X, DEBUG_ROW_HEIGHT * 5, gDebugTextCo);
    ((DebugStringDrawer)DrawDebugString)(DEBUG_LABEL_X, DEBUG_ROW_HEIGHT * 6, gDebugTextFog);
    ((DebugStringDrawer)DrawDebugString)(DEBUG_LABEL_X, DEBUG_ROW_HEIGHT * 7, gDebugTextSort);
    ((DebugStringDrawer)DrawDebugString)(DEBUG_LABEL_X, DEBUG_ROW_HEIGHT * 8, gDebugTextColor);
    DrawNumberSecondFont(DEBUG_CENTER_X, 0, GetMapPlayerCount(gGameState.mapNumber));
    DrawNumberSecondFont(DEBUG_VALUE_X, 0, task->work.debugPlayerMenu.player);
    ((DebugStringDrawer)DrawDebugString)(DEBUG_VALUE_X, DEBUG_ROW_HEIGHT,
                                         gDebugControllerTexts[gPlayers[id].controller]);
    DrawNumberSecondFont(DEBUG_FUNDS_X, DEBUG_ROW_HEIGHT * 2, gPlayers[id].funds);
    DrawNumberSecondFont(DEBUG_FUNDS_X, DEBUG_ROW_HEIGHT * 3, gPlayers[id].coPowerMeter);
    DrawNumberSecondFont(DEBUG_FUNDS_X, DEBUG_ROW_HEIGHT * 4, gPlayers[id].team);
    ((DebugStringDrawer)DrawDebugString)(DEBUG_VALUE_X, DEBUG_ROW_HEIGHT * 5, gDebugCoNames[gPlayers[id].co]);
    ((DebugStringDrawer)DrawDebugString)(DEBUG_CENTER_X, DEBUG_ROW_HEIGHT * 6,
                                         gDebugOffOnTexts2[gGameState.fog]);
    ((DebugStringDrawer)DrawDebugString)(DEBUG_VALUE_X, DEBUG_ROW_HEIGHT * 7, gDebugSortTexts[gReverseSort]);
    ((DebugStringDrawer)DrawDebugString)(DEBUG_VALUE_X, DEBUG_ROW_HEIGHT * 8,
                                         gDebugArmyColorTexts[gPlayers[id].army]);
    ((DebugStringDrawer)DrawDebugString)(0, task->work.debugPlayerMenu.line * DEBUG_ROW_HEIGHT,
                                         gDebugTextCursor);

    if (gKeyState->pressed & KEY_R)
    {
        do
        {
            task->work.debugPlayerMenu.player++;
            if (task->work.debugPlayerMenu.player > MAX_PLAYERS)
            {
                task->work.debugPlayerMenu.player = 1;
            }
        } while (gPlayers[task->work.debugPlayerMenu.player].controller == CONTROLLER_NONE);
    }
    if (gKeyState->pressed & KEY_L)
    {
        do
        {
            task->work.debugPlayerMenu.player--;
            if (task->work.debugPlayerMenu.player <= 0)
            {
                task->work.debugPlayerMenu.player = MAX_PLAYERS;
            }
        } while (gPlayers[task->work.debugPlayerMenu.player].controller == CONTROLLER_NONE);
    }
    if ((gKeyState->repeated & KEY_UP) && task->work.debugPlayerMenu.line > DEBUG_LINE_CONTROLLER)
    {
        task->work.debugPlayerMenu.line--;
    }
    if ((gKeyState->repeated & KEY_DOWN) && task->work.debugPlayerMenu.line < DEBUG_LINE_SORT)
    {
        task->work.debugPlayerMenu.line++;
    }

    if (gKeyState->repeated & KEY_LEFT)
    {
        dir = -1;
    }
    if (gKeyState->repeated & KEY_RIGHT)
    {
        dir = 1;
    }
    if (gKeyState->repeated & (KEY_LEFT | KEY_RIGHT))
    {
        switch ((s16)(task->work.debugPlayerMenu.line - 1))
        {
        case DEBUG_LINE_CONTROLLER - 1:
            gPlayers[id].controller =
                StepValueInRange(gPlayers[id].controller, dir, CONTROLLER_HUMAN, CONTROLLER_COMPUTER, 1);
            break;
        case DEBUG_LINE_FUNDS - 1:
            gPlayers[id].funds = StepValueInRange(gPlayers[id].funds, dir * FUND_STEP, 0, MAX_FUNDS, 0);
            break;
        case DEBUG_LINE_CO_POWER - 1:
            gPlayers[id].coPowerMeter =
                StepValueInRange(gPlayers[id].coPowerMeter, dir * CO_POWER_STEP, 0, GetCoPowerCost(id), 0);
            break;
        case DEBUG_LINE_TEAM - 1:
            gPlayers[id].team = StepValueInRange(gPlayers[id].team, dir, 0, MAX_TEAM, 0);
            break;
        case DEBUG_LINE_CO - 1:
            gPlayers[id].co = StepValueInRange(gPlayers[id].co, dir, 0, MAX_CO_ID, 1);
            break;
        case DEBUG_LINE_FOG - 1:
            gGameState.fog = StepValueInRange(gGameState.fog, dir, 0, 1, 1);
            break;
        case DEBUG_LINE_SORT - 1:
            gReverseSort = StepValueInRange(gReverseSort, dir, 0, 1, 1);
            break;
        }
    }
    if (gKeyState->pressed & (KEY_A | KEY_B))
    {
        BuildPlayerEnemyMasks();
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Starts the task script of the debug menu that edits player data; no caller is known.
 */
void OpenDebugPlayerMenu(void)
{
    CreateTask(gDebugPlayerMenuScript, 0);
}

/*
 * Sets the progress stage that opens main menu entries to 3 and unlocks all shop items; no caller
 * is known, so it is probably a debug function.
 */
void DebugUnlockAll(void)
{
    u8 *progress = gPlayerProgress;

    progress[PLAYER_PROGRESS_STAGE] = 3;
    UnlockAllShopItems();
}
