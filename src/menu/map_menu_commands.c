/*
 * Commands of the map menu and its submenus: their state (shown, hidden or greyed out), the
 * settings and map properties they depend on, and the actions taken when one is chosen.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "menu.h"
#include "campaign.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"

#define ARMY_UNIT_SLOTS 50
#define FIRST_HINT_MAP  0x82

/* Event script started by the hint command, by map number from FIRST_HINT_MAP. */
extern s32 gMapHintEvents[];

/* Script of the task that shows the rules, or another intel screen. */
extern u8 gRulesScreenTaskScript;

#define MAP_NUMBER_HIDE_SURRENDER_AND_EXIT 0x74

/* Cancel function of the entries of the main map menu: it only closes the menu. */
void CancelMapMenu(void)
{
    CloseMenu();
}

/*
 * Remembers the current row of the options menu, closes it and returns to the previous map menu.
 */
void CancelOptionsMenu(s32 unused, u8 row)
{
    gOptionsMenuRow = row;
    CloseMenu();
    ReopenPreviousMapMenu();
}

/*
 * Remembers the current row of the intel menu, closes it and returns to the previous map menu.
 */
void CancelIntelMenu(s32 unused, u8 row)
{
    gIntelMenuRow = row;
    CloseMenu();
    ReopenPreviousMapMenu();
}

/*
 * Returns the state of the fourth intel menu command, probably Rules: shown in Versus mode, hidden
 * otherwise.
 */
s32 GetRulesCommandState(void)
{
    if (gGameState.gameMode == GAME_MODE_VERSUS)
        return MENU_ITEM_ENABLED;
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns the state of the options menu command that lets the player pick a unit, probably to
 * delete it: shown if the category of the map is above 1, hidden otherwise.
 */
s32 GetDeleteCommandState(void)
{
    if (gMapInfos[gGameState.mapNumber].category <= 1)
        return MENU_ITEM_HIDDEN;
    return MENU_ITEM_ENABLED;
}

/*
 * Returns 1 if the link play flag of the game state is set; this flag hides the save command,
 * the animation options and the exit command.
 */
u8 IsSavingDisabled(void)
{
    if (gGameState.linkPlay == 0)
        return 0;
    return 1;
}

/*
 * Returns the state of the fourth map menu command, probably Save: shown if the link play flag
 * is clear, hidden otherwise.
 */
s32 GetSaveCommandState(void)
{
    if (gGameState.linkPlay == 0)
        return MENU_ITEM_ENABLED;
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns the state of the eighth options menu command, probably Surrender: hidden on the map
 * that also hides the exit command, shown otherwise.
 */
s32 GetSurrenderCommandState(void)
{
    if (gGameState.mapNumber == MAP_NUMBER_HIDE_SURRENDER_AND_EXIT)
        return MENU_ITEM_HIDDEN;
    return MENU_ITEM_ENABLED;
}

/*
 * Returns the state of the Intel command: hidden if the category of the map is 0, shown
 * otherwise; the same test also hides the animation options.
 */
u8 GetIntelCommandState(void)
{
    if (gMapInfos[gGameState.mapNumber].category == 0)
        return MENU_ITEM_HIDDEN;
    return MENU_ITEM_ENABLED;
}

/*
 * Returns the state of the ninth options menu command, probably Exit Map: hidden on the map
 * that hides surrender or when saving is disabled, shown otherwise.
 */
s32 GetExitMapCommandState(void)
{
    if (gGameState.mapNumber == MAP_NUMBER_HIDE_SURRENDER_AND_EXIT || IsSavingDisabled())
        return MENU_ITEM_HIDDEN;
    return MENU_ITEM_ENABLED;
}

/*
 * Returns the state of the generic command for a nonzero animation option: shown if the option
 * is not 0 and may be changed, hidden otherwise; no use of it is seen.
 */
s32 GetNonzeroAnimationModeCommandState(void)
{
    if (IsSavingDisabled() != TRUE && !GetIntelCommandState() && gGameState.animationOption != 0)
        return MENU_ITEM_ENABLED;
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns the state of the options menu line for animation option 0: shown if it is the current
 * setting and may be changed, hidden otherwise.
 */
s32 GetAnimationMode0CommandState(void)
{
    if (IsSavingDisabled() != TRUE && !GetIntelCommandState() && gGameState.animationOption == 0)
        return MENU_ITEM_ENABLED;
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns the state of the options menu line for animation option 1: shown if it is the current
 * setting and may be changed, hidden otherwise.
 */
s32 GetAnimationMode1CommandState(void)
{
    if (IsSavingDisabled() != TRUE && !GetIntelCommandState() && gGameState.animationOption == 1)
        return MENU_ITEM_ENABLED;
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns the state of the options menu line for animation option 2: shown if it is the current
 * setting and may be changed, hidden otherwise.
 */
s32 GetAnimationMode2CommandState(void)
{
    if (IsSavingDisabled() != TRUE && !GetIntelCommandState() && gGameState.animationOption == 2)
        return MENU_ITEM_ENABLED;
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns the state of the options menu line for animation option 3: shown if it is the current
 * setting and may be changed, hidden otherwise.
 */
s32 GetAnimationMode3CommandState(void)
{
    if (IsSavingDisabled() != TRUE && !GetIntelCommandState() && gGameState.animationOption == 3)
        return MENU_ITEM_ENABLED;
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns the state of the options menu line for music on: shown if music is on, hidden
 * otherwise.
 */
s32 GetMusicOnCommandState(void)
{
    if (gGameState.musicOption == 1)
        return MENU_ITEM_ENABLED;
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns the state of the options menu line for music off: shown if music is off, hidden
 * otherwise.
 */
s32 GetMusicOffCommandState(void)
{
    if (gGameState.musicOption == 0)
        return MENU_ITEM_ENABLED;
    return MENU_ITEM_HIDDEN;
}

/*
 * Closes the intel menu and starts the event of the current map, taken from a table that begins
 * at map FIRST_HINT_MAP; probably the advice given in Field Training.
 */
void ChooseHintCommand(void)
{
    CloseMenu();
    StartEvent(gMapHintEvents[gGameState.mapNumber - FIRST_HINT_MAP]);
}

/*
 * Remembers the options menu row, closes the menu and lets the player pick a ready unit on the
 * map, probably to delete it.
 */
void ChooseDeleteCommand(s32 unused, u8 row)
{
    gOptionsMenuRow = row;
    CloseMenu();
    gMapInputState = 2;
}

/*
 * Returns the state of the first intel menu command, which starts an event of the map: shown if
 * the category of the map is 1, hidden otherwise.
 */
s32 GetHintCommandState(void)
{
    if (gMapInfos[gGameState.mapNumber].category == 1)
        return MENU_ITEM_ENABLED;
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns the state of the CO Power command: shown if the active player's power meter is full
 * and CO Powers are allowed, hidden otherwise.
 */
s32 GetCoPowerCommandState(void)
{
    if (IsCoPowerReady(gActivePlayer) & gGameState.coPowersEnabled)
        return MENU_ITEM_ENABLED;
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns the state of the first map menu command, probably the unit list: greyed out if the
 * active army has no unit in its 50 places, shown otherwise.
 */
s32 GetUnitListCommandState(void)
{
    s16 i;
    struct Unit *unit;

    for (i = 1; i <= ARMY_UNIT_SLOTS; i++)
    {
        unit = &gUnits[gActiveArmyUnitBase + i];
        if (unit->type != 0)
            break;
    }
    if (i == ARMY_UNIT_SLOTS + 1)
        return MENU_ITEM_GREYED_OUT;
    return MENU_ITEM_ENABLED;
}

/*
 * Returns the state of the Wait command: hidden if another unit stands on the destination cell,
 * shown otherwise.
 */
u8 GetWaitCommandState(void)
{
    s32 idx;
    u16 rowOffset;
    s32 found; /* needed to match */

    rowOffset = gMap->rowOffsets[gMoveDestination.value.cell.y];
    idx = rowOffset + gMoveDestination.value.cell.x;
    found = 1;
    if (gMap->units[idx] != 0)
    {
        if (found)
            return MENU_ITEM_HIDDEN;
    }
    return MENU_ITEM_ENABLED;
}

/*
 * Returns the state of the Join command: shown if the selected unit can join the unit on the
 * destination cell, hidden otherwise.
 */
u8 GetJoinCommandState(void *menu)
{
    struct MapData *map;
    s32 idx;
    struct Unit *unit;

    map = gMap;
    idx = map->rowOffsets[gMoveDestination.value.cell.y] + gMoveDestination.value.cell.x;
    if (map->units[idx] != 0)
    {
        unit = &gUnits[map->units[idx]];
        if (CanJoinUnits(gSelectedUnit, unit))
            return MENU_ITEM_ENABLED;
    }
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns shown if the selected unit can capture the property on its destination cell and is
 * neither joining nor loading there, hidden otherwise; shared by the two capture commands.
 */
s32 GetCaptureAvailability(void)
{
    if (((((s32 (*)(void))GetJoinCommandState)() << 0x18) == 0) || (GetLoadCommandState() << 0x18) == 0
        || (FillRangeMap(0xFF), gRangeMap[gMoveDestination.value.cell.y][gMoveDestination.value.cell.x] = 0,
            ListCapturablePropertiesInRange() == 0))
    {
        return MENU_ITEM_HIDDEN;
    }
    return MENU_ITEM_ENABLED;
}

/*
 * Returns the state of a second version of the Capture command: shown if capture is possible,
 * the CO Power rule is on and the active player's CO is 4, hidden otherwise.
 */
s32 GetAlternateCaptureCommandState(void)
{
    if (gGameState.coPowerRule != 0 && (GetCaptureAvailability() << 0x18) == 0
        && gPlayers[gActivePlayer].co == 4)
        return MENU_ITEM_ENABLED;
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns the state of the normal Capture command: shown if capture is possible and the
 * alternate version does not apply, hidden otherwise.
 */
s32 GetCaptureCommandState(void)
{
    if ((GetCaptureAvailability() << 0x18) == 0
        && (gGameState.coPowerRule == 0 || gPlayers[gActivePlayer].co != 4))
        return MENU_ITEM_ENABLED;
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns the state of the Fire command: shown if the selected unit has a target from its
 * destination, has not moved if it is an indirect unit, and has unloaded nothing; hidden
 * otherwise.
 */
s32 GetFireCommandState(void)
{
    s32 idx;
    u16 rowOffset;
    u32 packed;

    if (gUnloadResults[0] + gUnloadResults[1] != 0)
        return MENU_ITEM_HIDDEN;

    rowOffset = gMap->rowOffsets[gMoveDestination.value.cell.y];
    idx = rowOffset + gMoveDestination.value.cell.x;

    if (gMap->units[idx] != 0)
        return MENU_ITEM_HIDDEN;

    packed = gMoveDestination.value.packed;
    if (packed != gMoveOrigin.value.packed)
    {
        if (gUnitStats[gSelectedUnit->type].minRange != 1)
            return MENU_ITEM_HIDDEN;
    }

    if (gUnitStats[gSelectedUnit->type].minRange == 0)
        return MENU_ITEM_HIDDEN;

    FillRangeMap(0xFF);
    CalculateUnitAttackRange(gMoveDestination.value.cell.x, gMoveDestination.value.cell.y, gSelectedUnit);

    if (ListAttackTargetsInRange() == 0)
        return MENU_ITEM_HIDDEN;
    return MENU_ITEM_ENABLED;
}

/*
 * Returns greyed out for a stationary indirect unit that has no target in range, and hidden for
 * anything else.
 */
s32 GetDisabledFireCommandState(void *menu)
{
    s32 minRange;
    s32 idx;
    u16 rowOffset;
    u32 packed;

    minRange = gUnitStats[gSelectedUnit->type].minRange;
    if (minRange == 1)
        return MENU_ITEM_HIDDEN;

    rowOffset = gMap->rowOffsets[gMoveDestination.value.cell.y];
    idx = rowOffset + gMoveDestination.value.cell.x;

    if (gMap->units[idx] != 0)
        return MENU_ITEM_HIDDEN;

    packed = gMoveDestination.value.packed;
    if (packed != gMoveOrigin.value.packed)
        return MENU_ITEM_HIDDEN;
    if (minRange == 0)
        return MENU_ITEM_HIDDEN;

    FillRangeMap(0xFF);
    CalculateUnitAttackRange(gMoveDestination.value.cell.x, gMoveDestination.value.cell.y, gSelectedUnit);

    if (ListAttackTargetsInRange() == 0)
        return MENU_ITEM_GREYED_OUT;
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns 0 if the selected unit has not moved, is not a direct-fire unit and has a cell without a
 * unit in its firing range, 1 otherwise; no caller is known. The goto is needed to match.
 */
s32 IsIndirectFireImpossible(void)
{
    s32 idx;
    u16 rowOffset;
    u32 packed;

    rowOffset = gMap->rowOffsets[gMoveDestination.value.cell.y];
    idx = rowOffset + gMoveDestination.value.cell.x;
    if (gMap->units[idx] != 0)
        goto one;
    packed = gMoveDestination.value.packed;
    if (packed != gMoveOrigin.value.packed)
    {
        if (gUnitStats[gSelectedUnit->type].minRange == 1)
            return 1;
one:
        return 1;
    }
    if (gUnitStats[gSelectedUnit->type].minRange == 1)
        goto one;
    FillRangeMap(0xFF);
    CalculateUnitAttackRange(gMoveDestination.value.cell.x, gMoveDestination.value.cell.y, gSelectedUnit);
    if (ListFreeCellsInRange() == 0)
        goto one;
    return 0;
}

/*
 * Returns the state of the Load command: shown if a transport on the destination cell can take the
 * selected unit, hidden otherwise.
 */
s32 GetLoadCommandState(void)
{
    if (CanSelectedUnitLoadAt(((s16 *)&gMoveDestination)[0], ((s16 *)&gMoveDestination)[1]) == 1)
        return MENU_ITEM_ENABLED;
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns the state of the command that unloads the first carried unit: shown if it can be
 * dropped from the destination cell, hidden otherwise.
 */
s32 GetUnloadFirstUnitCommandState(void)
{
    if ((GetLoadCommandState() << 0x18) == 0
        || CanUnloadFirstUnitAt(gSelectedUnit, ((s16 *)&gMoveDestination)[0], ((s16 *)&gMoveDestination)[1])
               != 1)
        return MENU_ITEM_HIDDEN;
    return MENU_ITEM_ENABLED;
}

/*
 * Returns the state of the command that unloads the second carried unit: shown if it can be
 * dropped from the destination cell, hidden otherwise.
 */
s32 GetUnloadSecondUnitCommandState(void)
{
    if ((GetLoadCommandState() << 0x18) == 0
        || CanUnloadSecondUnitAt(gSelectedUnit, ((s16 *)&gMoveDestination)[0], ((s16 *)&gMoveDestination)[1])
               != 1)
        return MENU_ITEM_HIDDEN;
    return MENU_ITEM_ENABLED;
}

/*
 * Returns the state of the Supply command: shown if the selected unit can supply others and a
 * unit next to the destination needs it, hidden otherwise.
 */
s32 GetSupplyCommandState(void)
{
    if ((((s32 (*)(void))GetJoinCommandState)() << 0x18) == 0 || (GetLoadCommandState() << 0x18) == 0
        || (CanUnitSupply(gSelectedUnit) << 0x18) == 0
        || (FillRangeMap(0xFF),
            MarkAdjacentCells(gMoveDestination.value.cell.x, gMoveDestination.value.cell.y),
            ListUnitsToSupplyInRange() == 0))
        return MENU_ITEM_HIDDEN;
    return MENU_ITEM_ENABLED;
}

/*
 * Returns the state of the Dive command: shown if the selected unit is a surfaced submarine that
 * is neither joining nor loading, hidden otherwise.
 */
s32 GetDiveCommandState(void)
{
    u8 *unit = gSelectedUnit; /* byte 0 is the type, byte 1 the flags */

    if (unit[0] == UNIT_SUBMARINE && !(UNIT_FLAG_DIVED & unit[1])
        && (((s32 (*)(void))GetJoinCommandState)() << 0x18) != 0 && (GetLoadCommandState() << 0x18) != 0)
        return MENU_ITEM_ENABLED;
    return MENU_ITEM_HIDDEN;
}

/*
 * Returns the state of the command to surface: shown if the selected unit is submerged and is
 * neither joining nor loading, hidden otherwise.
 */
s32 GetSurfaceCommandState(void)
{
    if ((((s32 (*)(void))GetJoinCommandState)() << 0x18) == 0 || (GetLoadCommandState() << 0x18) == 0
        || !(gSelectedUnit->flags & UNIT_FLAG_DIVED))
        return MENU_ITEM_HIDDEN;
    return MENU_ITEM_ENABLED;
}

/* Remembers and closes the map menu, then opens the options menu. */
void ChooseOptionsCommand(void)
{
    PushCurrentMenu();
    CloseMenu();
    OpenOptionsMenu();
}

/* Remembers and closes the map menu, then opens the intel menu. */
void ChooseIntelCommand(void)
{
    PushCurrentMenu();
    CloseMenu();
    OpenIntelMenu();
}

/*
 * Remembers the intel menu row, closes the menu, changes the turn state to 0x11 and opens the CO
 * screen.
 */
void ChooseCoCommand(s32 unused, u8 row)
{
    gIntelMenuRow = row;
    PushCurrentMenu();
    CloseMenu();
    SetTurnStateMapSubscreen();
    OpenCoScreen();
}

/*
 * Remembers the intel menu row, closes the menu, changes the turn state to 0x11 and opens the
 * status screen, or the CO screen if L is held.
 */
void ChooseStatusCommand(s32 unused, u8 row)
{
    gIntelMenuRow = row;
    PushCurrentMenu();
    CloseMenu();
    SetTurnStateMapSubscreen();
    OpenStatusOrCoScreen();
}

/*
 * Remembers the intel menu row, closes the menu and starts the task script of a screen over the
 * map, probably the one that shows the rules.
 */
void ChooseRulesCommand(s32 unused, u8 row)
{
    gIntelMenuRow = row;
    PushCurrentMenu();
    CloseMenu();
    SetTurnStateMapSubscreen();
    CreateTask(&gRulesScreenTaskScript, 0);
}
