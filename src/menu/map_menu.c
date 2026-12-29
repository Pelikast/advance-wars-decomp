/*
 * Map screen menus and options: commands of the map and unit action menus, the option help
 * window with its texts, and opening the menus beside the cursor.
 */

#include "system.h"
#include "text.h"
#include "unit.h"
#include "co.h"
#include "battle.h"
#include "fog.h"
#include "menu.h"
#include "link.h"
#include "save.h"
#include "sound.h"
#include "lib.h"

/* Table of help text functions shown for each battle animation option. */
struct AnimationOptionHelpFunctions
{
    void (*functions[4])(u8, u8, u8);
};

/* File-local scripts, menu item tables and help texts. */
extern struct AnimationOptionHelpFunctions gAnimationOptionHelpFunctions;
extern u8 gAttackTargetTaskScript;
extern u8 gBattleAndCaptureAnimationHelpText[];
extern u8 gBattleAnimationHelpText[];
extern u8 gFogAttackTargetTaskScript;
extern const u8 gIntelMenu[];
extern const u8 gMapMenu[];
extern u8 gMenuIconIds[];
extern u8 gNoAnimationHelpText[];
extern const u8 gOptionsMenu[];
extern u8 gPlayerBattleAnimationHelpText[];
extern const u8 gUnitActionMenu[];

/* View of the player progress that holds the battle animation option at offset 26. */
struct PlayerProgressAnimationOption
{
    u8 filler[26];
    u16 animationOption;
};

/* Link actions sent to the other consoles, codes of struct LinkActionMessage. */
enum
{
    LINK_ACTION_WAIT = 2,
    LINK_ACTION_CAPTURE = 3,
    LINK_ACTION_LOAD = 6,
    LINK_ACTION_JOIN = 9,
    LINK_ACTION_DIVE = 0xA,
    LINK_ACTION_SURFACE = 0xB,
    LINK_ACTION_USE_CO_POWER = 0xE
};

#define VICTORY_REASON_INSTANT_WIN 0x10 /* victory reason of the instant victory test command */

#define HP_PER_DISPLAYED_HP 10 /* internal HP for one displayed HP */
#define SELL_REFUND_DIVISOR 2  /* a sold unit gives back half of its price */

#define MENU_X_LEFT  1
#define MENU_X_RIGHT 20

#define CELL_SIZE_PIXELS      16 /* pixels of one map cell */
#define HELP_WINDOW_X_LEFT    1  /* tile column of the option help window */
#define HELP_WINDOW_X_RIGHT   16
#define MENU_ICON_LIST_END    0xFF       /* end of the list of icon pictures */
#define MENU_ICON_TILES_SIZE  0x80       /* 4 tiles of 32 bytes each */
#define MENU_ICON_VRAM_BASE   0x06002EA0 /* tile 0x175 of background 0 */
#define WINDOW_BLANK_TILE_BG0 0x174      /* tiles that erase the window area */
#define WINDOW_BLANK_TILE_BG2 0x33F

/*
 * Options menu command: advances the battle animation option to its next value (0 to 3), shows
 * the matching help text, refreshes the menu and saves the option in the player's progress.
 */
void CycleAnimationOption(u8 menuItem, u8 menuRow, u8 menuState)
{
    struct AnimationOptionHelpFunctions helpFunctions;
    u8 option;

    helpFunctions = gAnimationOptionHelpFunctions;
    option = (gGameState.animationOption = gGameState.animationOption + 1);
    if (option > 3)
    {
        gGameState.animationOption = 0;
    }
    helpFunctions.functions[gGameState.animationOption](menuItem, menuRow, menuState);
    RefreshMenu();
    ((struct PlayerProgressAnimationOption *)gPlayerProgress)->animationOption = gGameState.animationOption;
}

/*
 * Options menu command: switches the music on or off, fading it out or starting the active
 * player's CO theme, then refreshes the menu.
 */
void ToggleMusicOption(void)
{
    struct GameState *state = &gGameState;

    state->musicOption = 1 - state->musicOption;
    switch (state->musicOption)
    {
    case 0:
        FadeOutMusic();
        break;
    case 1:
        PlayPlayerCoMusic((u8)gActivePlayer);
        break;
    }
    RefreshMenu();
}

/*
 * Options menu command: remembers the menu row, closes the menu and starts the first of the two
 * surrender dialogues.
 */
void ChooseSurrenderCommand(s32 menuItem, u8 menuRow)
{
    gOptionsMenuRow = menuRow;
    CloseMenu();
    StartSurrenderDialogue();
}

/*
 * Menu command with no visible user, probably for testing: remembers the row, closes the menu
 * and makes the active player's team win at once.
 */
void ChooseInstantVictoryCommand(s32 menuItem, u8 menuRow)
{
    gOptionsMenuRow = menuRow;
    CloseMenu();
    DeclareTeamVictory((u8)gActivePlayer, VICTORY_REASON_INSTANT_WIN);
}

/*
 * Options menu command: remembers the menu row, closes the menu and starts the second of the
 * two surrender dialogues.
 */
void ChooseAlternateSurrenderCommand(s32 menuItem, u8 menuRow)
{
    gOptionsMenuRow = menuRow;
    CloseMenu();
    StartAlternateSurrenderDialogue();
}

/*
 * Map menu command: closes the menu, records the random state, sends the CO Power action to the
 * other consoles if link play is on, and uses the active player's CO Power.
 */
void ChooseCoPowerCommand(void)
{
    CloseMenu();
    gLinkActionMessage.randomState = gRandomState;
    if (gGameState.linkPlay != 0)
    {
        SendLinkUnitAction(LINK_ACTION_USE_CO_POWER, 0, (u8)gActivePlayer, 0);
    }
    UseCoPower((u8)gActivePlayer);
    RedrawMap();
}

/*
 * Map menu command: unless the item is greyed out, remembers and closes the menu, then opens the
 * unit list screen.
 */
void ChooseUnitListCommand(s32 menuItem, s32 menuRow, u8 state)
{
    if (!(state & MENU_ITEM_GREYED_OUT))
    {
        PushCurrentMenu();
        CloseMenu();
        SetTurnStateMapSubscreen();
        OpenUnitListScreen();
    }
}

/*
 * Last map menu command: closes the menu, ends the active player's turn and sends the end of turn
 * message to the other consoles if link play is on.
 */
void ChooseEndTurnCommand(void)
{
    struct GameState *state;
    u16 linkPlay;
    s32 zero;

    CloseMenu();
    EndTurn();
    state = &gGameState;
    zero = 0;
    linkPlay = (s8)state->linkPlay;
    if (linkPlay != zero)
    {
        SendLinkEndTurnAction(state->nextWeather);
    }
}

/*
 * Changes the weather to the next of clear, snow and rain, and loads its graphics; no visible
 * user, probably for testing.
 */
void CycleWeather(void)
{
    struct GameState *state;
    u8 *weather;
    struct GameState *stateCopy;
    u8 currentWeather;

    state = &gGameState;
    weather = &state->weather;
    currentWeather = *weather;
    stateCopy = state;
    if (currentWeather > 1)
    {
        *weather = 0;
    }
    else
    {
        *weather = currentWeather + 1;
    }
    LoadWeatherGraphics(stateCopy->weather);
}

/*
 * Map menu command, probably Save: unless the item is greyed out, closes the menu and starts a
 * dialogue script.
 */
void ChooseSaveCommand(s32 menuItem, s32 menuRow, u8 state)
{
    if (!(state & MENU_ITEM_GREYED_OUT))
    {
        CloseMenu();
        StartSaveEvent();
    }
}

/*
 * Menu command with no visible user: closes the menu and loads the saved battle of the current
 * game mode.
 */
void ChooseLoadBattleCommand(void)
{
    s32 slot;

    CloseMenu();
    slot = GetBattleSaveSlot(gGameState.gameMode);
    LoadBattle((u16)(s8)slot);
}

/*
 * Unit menu command: ends the selected unit's move without another action; if link play is on,
 * sends it to the other consoles as a wait, or as an unload if cargo was dropped.
 */
void ChooseWaitCommand(void)
{
    struct GameState *state;
    s32 zero;

    gUnitActionDone = 1;
    zero = 0;
    CloseMenu();
    SaveMoveOrigin();
    FinishUnitMove();
    RestoreMoveOrigin();
    state = &gGameState;
    if (state->linkPlay != 0)
    {
        if (gUnloadResults[0] == 0 && gUnloadResults[1] == 0)
        {
            SendLinkUnitAction(LINK_ACTION_WAIT, gSelectedUnitId, zero, 0);
            return;
        }
        SendLinkUnloadAction(gSelectedUnitId, gUnloadResults[0], gUnloadResults[1]);
    }
}

/* Unit menu command: the selected unit captures the property at its destination and ends its move. */
void ChooseCaptureCommand(void)
{
    gUnitActionDone = 1;
    CloseMenu();
    SaveMoveOrigin();
    CaptureProperty();
    FinishUnitMove();
    RestoreMoveOrigin();
    if (gGameState.linkPlay != 0)
    {
        SendLinkUnitAction(LINK_ACTION_CAPTURE, gSelectedUnitId, 0, 0);
    }
}

/*
 * Unit menu command: loads the selected unit into the transport at its destination and ends its
 * move.
 */
void ChooseLoadCommand(void)
{
    gUnitActionDone = 1;
    CloseMenu();
    SaveMoveOrigin();
    LoadUnitIntoTransport();
    FinishUnitMove();
    RestoreMoveOrigin();
    if (gGameState.linkPlay != 0)
    {
        SendLinkUnitAction(LINK_ACTION_LOAD, gSelectedUnitId, 0, 0);
    }
}

/* Unit menu command: merges the selected unit with the one at its destination and ends its move. */
void ChooseJoinCommand(void)
{
    struct GameState *state;
    u8 fog;

    gUnitActionDone = 1;
    CloseMenu();
    state = &gGameState;
    if (state->linkPlay != 0)
    {
        fog = state->fog;
        if (fog == 0)
        {
            ConsumeUnitFuel(gSelectedUnit, gMovementPathCost);
            gMovementPathCost = fog;
        }
        if (state->linkPlay != 0)
        {
            SendLinkUnitAction(LINK_ACTION_JOIN, gSelectedUnitId, 0, 0);
        }
    }
    SaveMoveOrigin();
    JoinUnits();
    FinishUnitMove();
    RestoreMoveOrigin();
}

/*
 * Unit menu command: starts the supply task and closes the menu; Supply is the only unit action
 * not handled by the other commands of the menu.
 */
void ChooseSupplyCommand(void)
{
    StartSupplyTask();
    CloseMenu();
}

/*
 * Unit menu command: starts the choice of where to unload cargo 0, storing the result in the first
 * free result slot, then closes the menu and locks map input.
 */
void ChooseUnloadFirstCargoCommand(void)
{
    if (gUnloadResults[0] != 0)
        gUnloadSlot = 1;
    else
        gUnloadSlot = gUnloadResults[0];
    StartUnloadDirectionSelection(0);
    CloseMenu();
    LockMapInput();
}

/*
 * Unit menu command: starts the choice of where to unload cargo 1, storing the result in slot 1,
 * then closes the menu and locks map input.
 */
void ChooseUnloadSecondCargoCommand(void)
{
    gUnloadSlot = 1;
    StartUnloadDirectionSelection(1);
    CloseMenu();
    LockMapInput();
}

/*
 * Unit menu command: makes the selected submarine dive, ends its move and sends the dive action
 * to the other consoles if needed.
 */
void ChooseDiveCommand(void)
{
    gUnitActionDone = 1;
    CloseMenu();
    DiveSelectedUnit();
    FinishUnitMove();
    if (gGameState.linkPlay != 0)
    {
        SendLinkUnitAction(LINK_ACTION_DIVE, gSelectedUnitId, 0, 0);
    }
}

/*
 * Unit menu command: makes the selected submarine surface, ends its move and sends the surface
 * action to the other consoles if needed.
 */
void ChooseSurfaceCommand(void)
{
    gUnitActionDone = 1;
    CloseMenu();
    SurfaceSelectedUnit();
    FinishUnitMove();
    if (gGameState.linkPlay != 0)
    {
        SendLinkUnitAction(LINK_ACTION_SURFACE, gSelectedUnitId, 0, 0);
    }
}

/*
 * Unit menu command with no visible user: gives the active player half the unit's price in
 * proportion to its displayed HP, then removes the unit and its cargo.
 */
void ChooseSellUnitCommand(void)
{
    s32 refund;

    gUnitActionDone = 1;
    CloseMenu();
    if (gSelectedUnit->hp != 0)
    {
        refund = (Div(gSelectedUnit->hp - 1, HP_PER_DISPLAYED_HP) + 1) * gUnitStats[gSelectedUnit->type].cost
                 / SELL_REFUND_DIVISOR;
    }
    else
    {
        refund = 0;
    }
    AddFunds(gActivePlayer, refund);
    FinishUnitMoveWithoutFuel();
    RemoveUnitAndCargo(gSelectedUnitId);
    RefreshMapUnits();
}

/*
 * Command with no visible user: marks the cells hidden by fog that the selected unit can fire at
 * from its destination, then starts a target selection script.
 */
void ChooseFireIntoFogCommand(void)
{
    FillRangeMap(0xFF);
    MarkFoggedCellsInAttackRange(*(s16 *)&gMoveDestination.value.cell.x,
                                 *(s16 *)&gMoveDestination.value.cell.y, gSelectedUnit);
    CreateTaskGetIndex((s32)&gFogAttackTargetTaskScript, 0);
    CloseMenu();
    SetTargetSelectionLayers();
    LockMapInput();
}

/*
 * Unit menu command: unless the item is greyed out, marks the units that can be attacked from the
 * destination and starts the target selection script.
 */
void ChooseFireCommand(s32 menuItem, s32 menuRow, u8 state)
{
    if (!(state & MENU_ITEM_GREYED_OUT))
    {
        FillRangeMap(0xFF);
        MarkAttackableUnitsInRange(*(s16 *)&gMoveDestination.value.cell.x,
                                   *(s16 *)&gMoveDestination.value.cell.y, gSelectedUnit);
        CreateTaskGetIndex((s32)&gAttackTargetTaskScript, 1);
        CloseMenu();
        SetTargetSelectionLayers();
        LockMapInput();
    }
}

/*
 * Copies the four tiles of each picture in a fixed list to background 0 video memory, one after
 * another from tile 0x175; they are probably the icons of the menus.
 */
void LoadMenuIconTiles(void)
{
    u8 i;
    u8 *tileSource;
    s32 charBlockBase;
    s32 destination;

    i = 0;
    if (gMenuIconIds[0] != MENU_ICON_LIST_END)
    {
        struct SpriteGraphicsInfo *graphicsInfo = gSpriteGraphicsInfo;

        do
        {
            tileSource = (u8 *)((graphicsInfo[gMenuIconIds[i]].data.picture.firstTile << 5) + &gSpriteTiles);
            charBlockBase = (s32)((((u32)(*(u32 *)&gBg0Cnt << 0x1C) >> 0x1E) << 0xE));
            destination = (i << 7) + MENU_ICON_VRAM_BASE;
            CopyMemory((s32)tileSource, charBlockBase + destination, MENU_ICON_TILES_SIZE);
            i += 1;
        } while (gMenuIconIds[i] != MENU_ICON_LIST_END);
    }
}

/*
 * Returns the left tile column of the option help window: 16 if the open menu is in the right half
 * of the screen, otherwise 1.
 */
s32 GetOptionHelpWindowX(void)
{
    struct Task *task;

    task = FindTaskPointerByScript((s32)&gMenuTaskScript);
    if (!((u32)(*(u16 *)&task->work.bytes[0x2C]) <= 0xFU))
        return HELP_WINDOW_X_RIGHT;
    return HELP_WINDOW_X_LEFT;
}

/*
 * Draws the option help window at the bottom of the screen, on the side of the open menu, and
 * prints helpText in it.
 */
void ShowOptionHelpText(s32 helpText)
{
    u32 x;

    x = GetOptionHelpWindowX();
    DrawWindow(x, 0xE, 0xD, 6);
    EndTaskByScript((s32)&gInstantTextNextFrameTaskScript);
    StartInstantTextNextFrame((s16)(x + 1), 0xF, (s32)&gBg0TilemapBuffer, helpText, 0x8000, 0x100);
}

/* Stops the help text and erases its window from backgrounds 0 and 2. */
void ClearOptionHelpWindow(void)
{
    s32 x;

    x = GetOptionHelpWindowX();
    EndTaskByScript((s32)&gInstantTextNextFrameTaskScript);
    ((s32 (*)(void *, u16, s32, s32, s32, s32))FillTilemapRect)(gBg0TilemapBuffer, x, 0xE, 0xD, 6,
                                                                WINDOW_BLANK_TILE_BG0);
    ((s32 (*)(void *, u16, s32, s32, s32, s32))FillTilemapRect)(gBg2TilemapBuffer, x, 0xE, 0xD, 6,
                                                                WINDOW_BLANK_TILE_BG2);
    RequestBg0TilemapUpdate();
    RequestBg2TilemapUpdate();
}

/* Shows the help text of animation option 1, 'View battle and capture...'. */
void ShowBattleAndCaptureAnimationHelp(void)
{
    ShowOptionHelpText((s32)gBattleAndCaptureAnimationHelpText);
}

/* Shows the help text of animation option 2, 'View battle animation on...'. */
void ShowBattleAnimationHelp(void)
{
    ShowOptionHelpText((s32)gBattleAnimationHelpText);
}

/* Shows the help text of animation option 3, 'View player battle anima...'. */
void ShowPlayerBattleAnimationHelp(void)
{
    ShowOptionHelpText((s32)gPlayerBattleAnimationHelpText);
}

/* Shows the help text of animation option 0, 'No animation.'. */
void ShowNoAnimationHelp(void)
{
    ShowOptionHelpText((s32)gNoAnimationHelpText);
}

/* Highlight function of the options menu items without help text: erases the help window. */
void HideOptionHelp(void)
{
    ClearOptionHelpWindow();
}

/*
 * Opens the main map menu (unit list, intel, CO Power, options, end turn and others) on the side
 * of the screen away from the cursor and locks map input, unless the rule of action 0x11 is 2.
 */
void OpenMapMenu(void)
{
    u16 x;

    x = MENU_X_LEFT;
    if (((s32 (*)(s32))ApplyActionRule)(0x11) == 2)
    {
        return;
    }
    x = MENU_X_LEFT;
    if (gCursorPosition.value.cell.x - (s16)gMap->scrollX / CELL_SIZE_PIXELS <= 6)
    {
        x = MENU_X_RIGHT;
    }
    RedrawMap();
    OpenMenu((s32)gMapMenu, x, 1, 1);
    LockMapInput();
}

/*
 * Reopens the last remembered menu when a submenu of the map menu is cancelled and locks map
 * input, unless the rule of action 0x11 is 2.
 */
void ReopenPreviousMapMenu(void)
{
    if (((s32 (*)(s32))ApplyActionRule)(0x11) != 2)
    {
        ReopenPreviousMenu();
        LockMapInput();
    }
}

/*
 * Opens the options menu (music, animation, surrender) at its last remembered row, on the side
 * away from the cursor, and locks map input.
 */
void OpenOptionsMenu(void)
{
    u16 x;

    x = MENU_X_LEFT;
    if (gCursorPosition.value.cell.x - (s16)gMap->scrollX / CELL_SIZE_PIXELS <= 6)
    {
        x = MENU_X_RIGHT;
    }
    RedrawMap();
    OpenSubmenuAtRow((u8 *)gOptionsMenu, x, 1, 1, (u16)gOptionsMenuRow);
    LockMapInput();
}

/*
 * Opens the intel menu at its last remembered row, on the side away from the cursor, and locks
 * map input.
 */
void OpenIntelMenu(void)
{
    u16 x;

    x = MENU_X_LEFT;
    if (gCursorPosition.value.cell.x - (s16)gMap->scrollX / CELL_SIZE_PIXELS <= 6)
    {
        x = MENU_X_RIGHT;
    }
    RedrawMap();
    OpenSubmenuAtRow((u8 *)gIntelMenu, x, 1, 1, (u16)gIntelMenuRow);
    LockMapInput();
}

/*
 * Sets up the map screen again, probably after another screen: graphics, repeated callbacks, then
 * a redraw of the map.
 */
void RestoreMapScreen(void)
{
    InitMapScreen();
    SetMapScreenCallbacks();
    RedrawMap();
}

/*
 * Clears the flag that task scripts test to jump to another part of the script, often set when a
 * screen is cancelled.
 */
void ClearTaskScriptFlag(void)
{
    gScriptCancelRequested = 0;
}

/*
 * Opens the menu of actions for the selected unit (fire, capture, load, join, wait and others) on
 * the side away from the cursor, and locks map input.
 */
void OpenUnitActionMenu(void)
{
    u16 x;

    x = MENU_X_LEFT;
    if (gCursorPosition.value.cell.x - (s16)gMap->scrollX / CELL_SIZE_PIXELS <= 6)
    {
        x = MENU_X_RIGHT;
    }
    RedrawMap();
    OpenMenu((s32)gUnitActionMenu, x, 1, 1);
    LockMapInput();
}
