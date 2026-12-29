/*
 * Map setup task helpers and the update functions of the debug map, pause and victory screens.
 */

#include "system.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "misc.h"
#include "lib.h"

enum
{
    DEBUG_MAP_ROW_MAP = 0,
    DEBUG_MAP_ROW_WEATHER = 1,
    DEBUG_MAP_ROW_FOG = 2
};

enum
{
    DEBUG_MAP_CURSOR_X = 8,
    DEBUG_MAP_TEXT_X = 10,
    DEBUG_MAP_NUMBER_Y = 0xE,
    DEBUG_MAP_WEATHER_Y = 0x10,
    DEBUG_MAP_FOG_Y = 0x12,
    DEBUG_MAP_CURSOR_SHIFT = 0x11,
    DEBUG_MAP_CURSOR_BASE = 0xE0000,
    DEBUG_MAP_CURSOR_SHIFT_BACK = 0x10
};

enum
{
    DEBUG_PAUSE_TEXT_X = 8,
    DEBUG_PAUSE_TITLE_X = 0xC,
    DEBUG_PAUSE_PLAYER1_X = 0xB,
    DEBUG_PAUSE_PLAYER2_X = 0x11,
    DEBUG_PAUSE_VERSUS_X = 0xE,
    DEBUG_PAUSE_PLAYER_X_STEP = 0x60000,
    DEBUG_PAUSE_PLAYER_X_BASE = 0xB0000,
    DEBUG_PAUSE_PLAYER_X_DIV = 16,
    DEBUG_PAUSE_TITLE_Y = 6,
    DEBUG_PAUSE_TEXT_Y = 0xA,
    DEBUG_PAUSE_UNDERLINE_Y = 0xB,
    DEBUG_PAUSE_FOG_Y = 0xD
};

#define DEBUG_VICTORY_TEXT_X      8
#define DEBUG_VICTORY_ARMY_NAME_Y 8
#define DEBUG_VICTORY_REASON_Y    10
#define DEBUG_VICTORY_BUFFER_SIZE 0x12

struct VictoryReasonTexts
{
    u32 text[4];
};

struct ArmyNamePair
{
    s32 name[2];
};

extern u32 gDebugArmyNames[];
extern u8 gDebugComputerText;
extern u8 gDebugCursorText;
extern u8 gDebugFogOffText;
extern u8 gDebugFogOnText;
extern u8 gDebugFogText;
extern u8 gDebugMapNumberText;
extern u16 gDebugMapSelectLimits[];
extern u32 gDebugOffOnTexts[];
extern u8 gDebugPauseText;
extern u8 gDebugPlayer1Text;
extern u8 gDebugPlayer2Text;
extern u8 gDebugSnowText;
extern u8 gDebugUnderlineText;
extern u8 gDebugVersusText;
extern u8 gDebugVictoryReasonIndexes[];
extern struct VictoryReasonTexts gDebugVictoryReasonTexts;

/* If the task has a unit list, creates the units from it. */
void CreateUnitsFromTaskList(struct Task *task)
{
    if (task->data != 0)
    {
        ((void (*)(void))CreateUnitsFromList)();
    }
}

/* Returns 1 if the map setup task script gMapSetupTaskScript is running, else 0. */
s32 IsMapTransitionRunning(void)
{
    if (!(FindTaskByScript(&gMapSetupTaskScript) != -1))
    {
        return 0;
    }
    return 1;
}

/* Starts the map setup task script without a unit list. */
void StartMapSetupTask(void)
{
    CreateTask(&gMapSetupTaskScript, 0);
}

/* Starts the map setup task script and keeps a unit list in the task; the first argument is unused. */
void StartMapTransition(s32 unused, void *unitList)
{
    CreateTask(&gMapSetupTaskScript, 0)->data = unitList;
}

/*
 * Debug screen for choosing the map number, snow and fog: up/down selects the line, left/right
 * changes the value, A or Start ends it.
 */
void UpdateDebugMapSelect(void)
{
    s16 leftRow;
    s16 rightRow;

    if (gKeyState->pressed & (KEY_A | KEY_START))
    {
        EndTask(gCurrentTask);
        return;
    }

    if (gKeyState->pressed & KEY_UP)
    {
        if ((s32)gTasks[gCurrentTask].work.mapSetup.selection > 0)
        {
            gTasks[gCurrentTask].work.mapSetup.selection =
                (s16)((u16)gTasks[gCurrentTask].work.mapSetup.selection - 1);
        }
    }

    if (gKeyState->pressed & KEY_DOWN)
    {
        if ((s32)gTasks[gCurrentTask].work.mapSetup.selection <= 1)
        {
            gTasks[gCurrentTask].work.mapSetup.selection =
                (s16)((u16)gTasks[gCurrentTask].work.mapSetup.selection + 1);
        }
    }

    if (gKeyState->repeated & KEY_LEFT)
    {
        leftRow = gTasks[gCurrentTask].work.mapSetup.selection;
        switch (leftRow)
        {
        case DEBUG_MAP_ROW_MAP:
            if ((u32)gDebugMapSelectLimits[0] < (u32)gGameState.mapNumber)
                gGameState.mapNumber--;
            break;
        case DEBUG_MAP_ROW_WEATHER:
            if ((u32)gDebugMapSelectLimits[2] < (u32)gGameState.weather)
                gGameState.weather--;
            break;
        case DEBUG_MAP_ROW_FOG:
            if ((u32)gDebugMapSelectLimits[4] < (u32)gGameState.fog)
                gGameState.fog--;
            break;
        }
    }

    if (gKeyState->repeated & KEY_RIGHT)
    {
        rightRow = gTasks[gCurrentTask].work.mapSetup.selection;
        switch (rightRow)
        {
        case DEBUG_MAP_ROW_MAP:
            if ((u32)gDebugMapSelectLimits[1] > (u32)gGameState.mapNumber)
                gGameState.mapNumber++;
            break;
        case DEBUG_MAP_ROW_WEATHER:
            if ((u32)gDebugMapSelectLimits[3] > (u32)gGameState.weather)
                gGameState.weather++;
            break;
        case DEBUG_MAP_ROW_FOG:
            if ((u32)gDebugMapSelectLimits[5] > (u32)gGameState.fog)
                gGameState.fog++;
            break;
        }
    }

    DebugPrint(DEBUG_MAP_CURSOR_X,
               ((s32)(((u16)gTasks[gCurrentTask].work.mapSetup.selection << DEBUG_MAP_CURSOR_SHIFT)
                      + DEBUG_MAP_CURSOR_BASE))
                   >> DEBUG_MAP_CURSOR_SHIFT_BACK,
               (s32 *)&gDebugCursorText, (s32)&gKeyState);
    DebugPrint(DEBUG_MAP_TEXT_X, DEBUG_MAP_NUMBER_Y, (s32 *)&gDebugMapNumberText, gGameState.mapNumber);
    DebugPrint(DEBUG_MAP_TEXT_X, DEBUG_MAP_WEATHER_Y, (s32 *)&gDebugSnowText,
               gDebugOffOnTexts[gGameState.weather]);
    DebugPrint(DEBUG_MAP_TEXT_X, DEBUG_MAP_FOG_Y, (s32 *)&gDebugFogText, gDebugOffOnTexts[gGameState.fog]);
}

/*
 * Debug pause screen: R switches fog, left/right selects player 1 or 2, up/down switches that
 * player between human and computer, A or Start applies the choice.
 */
void UpdateDebugPauseMenu(void)
{
    s16 selectedPlayer;
    struct Player *secondPlayer;

    if (gKeyState->pressed & (KEY_A | KEY_START))
    {
        gPlayers[1].controller = gGameState.controllers[1];
        secondPlayer = &gPlayers[2];
        secondPlayer->controller = gGameState.controllers[2];
        ClearTaskUpdateFunction((u8)gCurrentTask);
    }
    if (gKeyState->pressed & KEY_R)
    {
        gGameState.fog = 1 - gGameState.fog;
    }
    if (gKeyState->pressed & (KEY_LEFT | KEY_RIGHT))
    {
        gTasks[gCurrentTask].work.mapSetup.selectedPlayer =
            1 - gTasks[gCurrentTask].work.mapSetup.selectedPlayer;
    }
    if (gKeyState->pressed & (KEY_UP | KEY_DOWN))
    {
        selectedPlayer = gTasks[gCurrentTask].work.mapSetup.selectedPlayer;
        if (gGameState.controllers[selectedPlayer + 1] == CONTROLLER_HUMAN)
        {
            gGameState.controllers[selectedPlayer + 1] = CONTROLLER_COMPUTER;
        }
        else
        {
            gGameState.controllers[selectedPlayer + 1] = CONTROLLER_HUMAN;
        }
    }
    if (gGameState.fog == 1)
    {
        DebugPrint(DEBUG_PAUSE_TEXT_X, DEBUG_PAUSE_FOG_Y, &gDebugFogOnText);
    }
    else
    {
        DebugPrint(DEBUG_PAUSE_TEXT_X, DEBUG_PAUSE_FOG_Y, &gDebugFogOffText);
    }
    if (gGameState.controllers[1] == CONTROLLER_HUMAN)
    {
        DebugPrint(DEBUG_PAUSE_PLAYER1_X, DEBUG_PAUSE_TEXT_Y, &gDebugPlayer1Text);
    }
    else
    {
        DebugPrint(DEBUG_PAUSE_PLAYER1_X, DEBUG_PAUSE_TEXT_Y, &gDebugComputerText);
    }
    if (gGameState.controllers[2] == CONTROLLER_HUMAN)
    {
        DebugPrint(DEBUG_PAUSE_PLAYER2_X, DEBUG_PAUSE_TEXT_Y, &gDebugPlayer2Text);
    }
    else
    {
        DebugPrint(DEBUG_PAUSE_PLAYER2_X, DEBUG_PAUSE_TEXT_Y, &gDebugComputerText);
    }
    DebugPrint(DEBUG_PAUSE_VERSUS_X, DEBUG_PAUSE_TEXT_Y, &gDebugVersusText);
    DebugPrint(((s16)gTasks[gCurrentTask].work.mapSetup.selectedPlayer * DEBUG_PAUSE_PLAYER_X_STEP
                + DEBUG_PAUSE_PLAYER_X_BASE)
                   >> DEBUG_PAUSE_PLAYER_X_DIV,
               DEBUG_PAUSE_UNDERLINE_Y, &gDebugUnderlineText);
    DebugPrint(DEBUG_PAUSE_TITLE_X, DEBUG_PAUSE_TITLE_Y, &gDebugPauseText);
}

/*
 * Debug screen that prints the name of an army, probably the winner, and the victory reason until
 * A or Start is pressed.
 */
void UpdateDebugVictoryScreen(void)
{
    u8 reasonIndexes[DEBUG_VICTORY_BUFFER_SIZE];
    struct VictoryReasonTexts reasonTexts;
    struct ArmyNamePair armyNames;
    struct Task *tasks;
    struct Task *task;
    s32 armyIndex;

    CopyMemory_StringMemory(reasonIndexes, gDebugVictoryReasonIndexes, DEBUG_VICTORY_BUFFER_SIZE);
    armyNames = *(struct ArmyNamePair *)gDebugArmyNames;
    reasonTexts = gDebugVictoryReasonTexts;
    tasks = gTasks;
    task = tasks + gCurrentTask;
    armyIndex = task->work.mapSetup.selection - 1;
    DebugPrint(DEBUG_VICTORY_TEXT_X, DEBUG_VICTORY_ARMY_NAME_Y, ((s32 *)&armyNames)[armyIndex]);
    task = tasks + gCurrentTask;
    DebugPrint(DEBUG_VICTORY_TEXT_X, DEBUG_VICTORY_REASON_Y,
               reasonTexts.text[((s16 *)reasonIndexes)[task->work.mapSetup.victoryReason]]);
    if (gKeyState->pressed & (KEY_A | KEY_START))
        ClearTaskUpdateFunction((u8)gCurrentTask);
}
