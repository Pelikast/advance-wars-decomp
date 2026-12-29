/*
 * Map input: cursor movement, selection, movement destination, attack range display and the
 * translucent layer view of the battle map.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "menu.h"
#include "link.h"
#include "save.h"
#include "sound.h"

/* gMapInputState: the current step of the player's control of the map. */
enum
{
    MAP_INPUT_FREE_CURSOR = 0,
    MAP_INPUT_MOVE_DESTINATION = 1,
    MAP_INPUT_UNIT_DELETION = 2,
    MAP_INPUT_ACTION_MENU = 3,
    MAP_INPUT_CHECK_ACTION_RESULT = 4,
    MAP_INPUT_FINISH_BLOCKED_MOVE = 5,
    MAP_INPUT_ATTACK_RANGE = 6,
    MAP_INPUT_SCROLL_ONLY = 7,
    MAP_INPUT_TRANSLUCENT_LAYER_VIEW = 8
};

/* Action codes sent to the other player in link play. */
#define LINK_ACTION_CANCEL 0xF
#define LINK_ACTION_DELETE 0x10

/* Owner of the unit with this index in gUnits: each army has 64 places. */
#define UNIT_OWNER(unitNumber) (((unitNumber) >> 6) + 1)

/* Top two bits of a unit number: the army. */
#define UNIT_ARMY_MASK 0xC0

/* Low 4 bits of both 16-bit halves of the cursor pixel position. */
#define CURSOR_PIXEL_OFFSET_MASK 0xF000F

/* Last index of the 0x400 entries of a background tilemap. */
#define BG_TILEMAP_LAST 0x3FF

/* Map preview: one shown tile for 2 by 2 map cells, 16 tile columns (32 cells) wide. */
#define MAP_PREVIEW_MAX_WIDTH         0x20
#define MAP_PREVIEW_TILES_PER_ROW     0x10
#define MAP_PREVIEW_TILE_ROW_SHIFT    4 /* log2 of the tiles per row */
#define MAP_PREVIEW_BLANK_TILE        0x174
#define MAP_PREVIEW_TILE_PALETTE      0x5000
#define MAP_PREVIEW_RIGHT_TILE_OFFSET 0x100

/* End of a list of move directions, and the direction that stops a move at an enemy. */
#define MOVE_DIRECTION_END  4
#define MOVE_DIRECTION_STOP 10

/* Value of a range map cell that is out of reach. */
#define RANGE_MAP_OUT_OF_REACH 0xFF

/* Sounds played by the map input, beyond the shared ones. */
#define SOUND_UNIT_SELECTED 0x69
#define SOUND_MAP_OVERVIEW  0x76

/* Returns 1 when the cursor and the map are aligned on cell boundaries and nothing is sliding. */
s32 IsMapCursorSettled(void)
{
    if (!(gMap->scrollState & 0xF) && !(gCursorPixelPosition.pos.both & CURSOR_PIXEL_OFFSET_MASK))
    {
        return 1;
    }
    return 0;
}

/* Empty function, placed just before the map input functions. */
void Unused_MapInput(void)
{
}

/*
 * Runs the player's control of the battle map for one frame, calling the function for the current
 * input state.
 */
void UpdateMapInput(void)
{
    switch (*(u16 *)&gMapInputState)
    {
    case MAP_INPUT_FREE_CURSOR:
        UpdateFreeCursor();
        return;
    case MAP_INPUT_MOVE_DESTINATION:
        UpdateMoveDestinationChoice();
        return;
    case MAP_INPUT_UNIT_DELETION:
        UpdateUnitDeletionChoice();
        return;
    case MAP_INPUT_ACTION_MENU:
        OpenActionMenuAtDestination();
        return;
    case MAP_INPUT_CHECK_ACTION_RESULT:
        CheckUnitActionResult();
        return;
    case MAP_INPUT_FINISH_BLOCKED_MOVE:
        FinishBlockedMove();
        return;
    case MAP_INPUT_ATTACK_RANGE:
        UpdateAttackRangeDisplay();
        return;
    case MAP_INPUT_SCROLL_ONLY:
        UpdateMapScrollOnly();
        return;
    case MAP_INPUT_TRANSLUCENT_LAYER_VIEW:
        UpdateTranslucentLayerView();
    default:
        return;
    }
}

/* Turns off color blending and the hardware windows in the buffered display registers. */
void ResetBlendAndWindows(void)
{
    ResetBlendRegisters();
    ResetWindowRegisters();
}

/*
 * Input state 0: moves the cursor freely; Start opens the map overview, Select the map menu, R the
 * unit or terrain information, L jumps to the next ready unit, A selects the cell, B shows an
 * attack range.
 */
void UpdateFreeCursor(void)
{
    struct Unit *unit;

    UpdateCursorDriftOffset();
    MoveCursorWithKeys();
    ScrollMapToCursor();
    DrawMapCursor(0);
    if ((IsMapCursorSettled() << 24) == 0)
        goto queue_info_panels;
    if (gGameState.gameMode != GAME_MODE_FIELD_TRAINING)
    {
        if (gKeyState->pressed & KEY_START)
        {
            OpenMapOverview();
            return;
        }
        if (gKeyState->pressed & KEY_SELECT)
        {
            ResetStringCache(0);
            OpenMapMenu();
            return;
        }
        goto check_info_keys;
    }
check_info_keys:
    if (gKeyState->pressed & KEY_R)
    {
        if (gMap->units[gMap->rowOffsets[gCursorPosition.value.cell.y] + gCursorPosition.value.cell.x] != 0)
        {
            if (((s32 (*)(s32))ApplyActionRule)(0xD) == 2)
                return;
            ResetStringCache(0);
            OpenUnitInfoWindow(&gUnits[gMap->units[gMap->rowOffsets[gCursorPosition.value.cell.y]
                                                   + gCursorPosition.value.cell.x]]);
            return;
        }
        if (((s32 (*)(s32))ApplyActionRule)(0xC) != 2)
        {
            ResetStringCache(0);
            OpenTerrainInfoWindow(
                gMap->terrain[gMap->rowOffsets[gCursorPosition.value.cell.y] + gCursorPosition.value.cell.x]);
        }
    }
    else if (gKeyState->pressed & KEY_L)
    {
        if ((PeekNextReadyUnit() == 0) || (((s32 (*)(s32))ApplyActionRule)(0x10) != 2))
        {
            unit = SelectNextReadyUnit();
            if (unit != NULL)
            {
                ScrollMapToCell(unit->x, unit->y);
                if (FindTaskByScript((s32)&gMapScrollTask) != NO_TASK)
                {
                    ResetBlendAndWindows();
                    return;
                }
            }
            goto select_cell;
        }
    }
    else
    {
select_cell:
        if (gKeyState->pressed & KEY_A)
        {
            SelectMapCell((s16)gCursorPosition.value.cell.x, (s16)gCursorPosition.value.cell.y);
            return;
        }
        if (!(gKeyState->pressed & KEY_B)
            || ((ShowAttackRangeAt((s16)gCursorPosition.value.cell.x, (s16)gCursorPosition.value.cell.y)
                 << 24)
                == 0))
        {
queue_info_panels:
            QueueMapInfoPanel();
            QueueCoPanel(0);
        }
    }
}

/*
 * Input state 1: moves the cursor and the path arrow for the selected unit; A confirms the
 * destination, B cancels and returns the cursor to the unit.
 */
void UpdateMoveDestinationChoice(void)
{
    UpdateCursorDriftOffset();
    MoveCursorInMoveRange();
    ScrollMapToCursor();
    /* Both branches draw the same cursor; the test is kept to match. */
    if (gMap->rangeMap[gMap->rowOffsets[gCursorPosition.value.cell.y] + gCursorPosition.value.cell.x] < 0)
    {
        DrawMapCursor(1);
    }
    else
    {
        DrawMapCursor(1);
    }
    UpdateMovePathArrow();
    if ((IsMapCursorSettled() << 24) != 0)
    {
        if (gKeyState->pressed & KEY_A)
        {
            ConfirmMoveDestination(*(s16 *)&gCursorPosition.value.cell.x,
                                   *(s16 *)&gCursorPosition.value.cell.y);
        }
        else if (gKeyState->pressed & KEY_B)
        {
            if (gGameState.linkPlay != 0)
            {
                SendLinkUnitAction(LINK_ACTION_CANCEL, gSelectedUnitId, 0, 0);
            }
            ScrollMapToCell(gSelectedUnit->x, gSelectedUnit->y);
            RemoveFirstMovingUnit();
            RefreshMapUnits();
            HideRangeOverlay();
            gMapInputState = MAP_INPUT_FREE_CURSOR;
            PlaySoundEffect(SOUND_CANCEL);
        }
    }
}

/*
 * Input state 2: the player picks one of their own units that has not acted yet; A destroys it and
 * B cancels.
 */
void UpdateUnitDeletionChoice(void)
{
    u16 row;
    s32 index;
    u32 unitNumber;
    struct Unit *unit;

    UpdateCursorDriftOffset();
    MoveCursorWithKeys();
    ScrollMapToCursor();
    DrawMapCursor(5);
    if ((IsMapCursorSettled() << 24) != 0)
    {
        if (gKeyState->pressed & KEY_B)
        {
            PlaySoundEffect(SOUND_CANCEL);
            gMapInputState = MAP_INPUT_FREE_CURSOR;
            return;
        }
        row = gMap->rowOffsets[gCursorPosition.value.cell.y];
        index = row + gCursorPosition.value.cell.x;
        unitNumber = gMap->units[index];
        if (unitNumber != 0 && UNIT_OWNER(unitNumber) == gActivePlayer)
        {
            unit = &gUnits[unitNumber];
            if ((unit->flags & UNIT_FLAG_ACTED) == 0 && (gKeyState->pressed & KEY_A))
            {
                if (gGameState.linkPlay != 0)
                {
                    SendLinkUnitAction(LINK_ACTION_DELETE, unitNumber, 0, 0);
                }
                StartUnitDestruction(unit);
                gMapInputState = MAP_INPUT_FREE_CURSOR;
            }
        }
    }
}

/*
 * Input state 6: keeps a unit's attack range on screen while B is held, and removes it when B is
 * released.
 */
void UpdateAttackRangeDisplay(void)
{
    u16 bHeld;

    UpdateCursorDriftOffset();
    MoveCursorInMoveRange();
    ScrollMapToCursor();
    DrawMapCursor(1);
    bHeld = gKeyState->held & KEY_B;
    if (bHeld == 0)
    {
        RemoveFirstMovingUnit();
        RefreshMapUnits();
        HideRangeOverlay();
        gMapInputState = bHeld;
    }
}

/*
 * Fills the background 1 tilemap with the picture of the whole map, one shown tile for 2 by 2 map
 * cells, and asks for its copy to video memory.
 */
void FillBg1WithMapPreview(void)
{
    u16 width;
    int half;
    u16 column;
    u16 rowTile;
    int index;

    width = gPreviewMap->contents.designMap.width;
    if (width > MAP_PREVIEW_MAX_WIDTH)
    {
        width = MAP_PREVIEW_MAX_WIDTH;
    }
    for (column = 0, half = width >> 1; column <= BG_TILEMAP_LAST; column++)
    {
        index = (u16)(column + 0);
        index = (u16)index;
        index = (u16)index;
        gBg1TilemapBuffer[index] = MAP_PREVIEW_BLANK_TILE;
    }
    for (column = 0; column < (u16)half; column++)
    {
        for (rowTile = 0;
             rowTile < ((gPreviewMap->contents.designMap.height >> 1) << MAP_PREVIEW_TILE_ROW_SHIFT);
             rowTile += MAP_PREVIEW_TILES_PER_ROW)
        {
            gBg1TilemapBuffer[(rowTile * 2) + column] = (rowTile + column) + MAP_PREVIEW_TILE_PALETTE;
        }
    }
    if (gPreviewMap->contents.designMap.width > MAP_PREVIEW_MAX_WIDTH - 1)
    {
        for (column = 0, half = gPreviewMap->contents.designMap.width - width;
             column < ((gPreviewMap->contents.designMap.width - width) >> (half = 1)); column++)
        {
            for (rowTile = 0;
                 rowTile < ((gPreviewMap->contents.designMap.height >> 1) << MAP_PREVIEW_TILE_ROW_SHIFT);
                 rowTile += MAP_PREVIEW_TILES_PER_ROW)
            {
                u16 *p = gBg1TilemapBuffer + (rowTile * 2 + (index = column + MAP_PREVIEW_TILES_PER_ROW));
                *p = (column + (rowTile + MAP_PREVIEW_RIGHT_TILE_OFFSET)) + MAP_PREVIEW_TILE_PALETTE;
            }
        }
    }
    RequestBg1TilemapUpdate();
}

/*
 * Fills the background 0 tilemap with the picture of the whole map, one shown tile for 2 by 2 map
 * cells, and asks for its copy to video memory.
 */
void FillBg0WithMapPreview(void)
{
    u16 width;
    int half;
    u16 column;
    u16 rowTile;
    int index;

    width = gPreviewMap->contents.designMap.width;
    if (width > MAP_PREVIEW_MAX_WIDTH)
    {
        width = MAP_PREVIEW_MAX_WIDTH;
    }
    for (column = 0, half = width >> 1; column <= BG_TILEMAP_LAST; column++)
    {
        index = (u16)(column + 0);
        index = (u16)index;
        index = (u16)index;
        gBg0TilemapBuffer[index] = MAP_PREVIEW_BLANK_TILE;
    }
    for (column = 0; column < (u16)half; column++)
    {
        for (rowTile = 0;
             rowTile < ((gPreviewMap->contents.designMap.height >> 1) << MAP_PREVIEW_TILE_ROW_SHIFT);
             rowTile += MAP_PREVIEW_TILES_PER_ROW)
        {
            gBg0TilemapBuffer[(rowTile * 2) + column] = (rowTile + column) + MAP_PREVIEW_TILE_PALETTE;
        }
    }
    if (gPreviewMap->contents.designMap.width > MAP_PREVIEW_MAX_WIDTH - 1)
    {
        for (column = 0, half = gPreviewMap->contents.designMap.width - width;
             column < ((gPreviewMap->contents.designMap.width - width) >> (half = 1)); column++)
        {
            for (rowTile = 0;
                 rowTile < ((gPreviewMap->contents.designMap.height >> 1) << MAP_PREVIEW_TILE_ROW_SHIFT);
                 rowTile += MAP_PREVIEW_TILES_PER_ROW)
            {
                u16 *p = gBg0TilemapBuffer + (rowTile * 2 + (index = column + MAP_PREVIEW_TILES_PER_ROW));
                *p = (column + (rowTile + MAP_PREVIEW_RIGHT_TILE_OFFSET)) + MAP_PREVIEW_TILE_PALETTE;
            }
        }
    }
    RequestBg0TilemapUpdate();
}

/* Plays a sound and starts the small overview of the whole map. */
void OpenMapOverview(void)
{
    PlaySoundEffect(SOUND_MAP_OVERVIEW);
    StartMapOverview();
}

/*
 * Input state 7: only scrolls the map with the held direction keys, without drawing the cursor or
 * reading other keys.
 */
void UpdateMapScrollOnly(void)
{
    UpdateCursorDriftOffset();
    ScrollMapWithHeldKeys();
    ScrollMapToCursor();
    IsMapCursorSettled();
}

/*
 * Input state 8: lets the cursor move while B is held with background 1 translucent, and turns
 * blending off when B is released.
 */
void UpdateTranslucentLayerView(void)
{
    u16 bHeld;

    UpdateCursorDriftOffset();
    MoveCursorWithKeys();
    ScrollMapToCursor();
    DrawMapCursor(1);
    if ((IsMapCursorSettled() << 24) != 0)
    {
        bHeld = gKeyState->held & KEY_B;
        if (bHeld == 0)
        {
            ResetBlendRegisters();
            gMapInputState = bHeld;
        }
    }
}

/*
 * Makes background 1 translucent and switches to input state 8, when B is pressed on a cell
 * without a unit.
 */
void StartTranslucentLayerView(void)
{
    SetLayersForBg1Overlay();
    gMapInputState = MAP_INPUT_TRANSLUCENT_LAYER_VIEW;
}

/*
 * Shows the cells that the unit at x, y can attack, by direct or ranged fire; on an empty cell
 * starts the translucent view instead. Returns 0 if the unit cannot attack.
 */
s32 ShowAttackRangeAt(s16 x, s16 y)
{
    u8 canDirect;
    u8 canIndirect;

    gSelectedUnitId = gMap->units[gMap->rowOffsets[y] + x];
    gSelectedUnit = &gUnits[gSelectedUnitId];
    if (gMap->units[gMap->rowOffsets[y] + x] == 0)
    {
        StartTranslucentLayerView();
        return 1;
    }

    canDirect = CanUnitAttackDirectly(gSelectedUnit);
    canIndirect = CanUnitAttackIndirectly(gSelectedUnit);
    if (canDirect == 0 && canIndirect == 0)
    {
        PlaySoundEffect(SOUND_ERROR);
        return 0;
    }

    SetRangeMapBuffer((s32)gMap->rangeMap);
    CreateMovingUnitFromUnit(gSelectedUnit);
    SetAttackRangeLayers();
    RefreshMapUnits();

    if (canDirect != 0)
    {
        gMovementPlayer = UNIT_OWNER(gSelectedUnitId);
        CalculateUnitMovementRange(gSelectedUnit);
        gMovementPlayer = gActivePlayer;
        gRangeMap[y][x] = 0;
        ((void (*)(s32))MarkDirectAttackRange)(0x40);
        gRangeMap[y][x] = -1;
    }

    if (canIndirect != 0)
    {
        if (canDirect == 0)
            FillRangeMap(RANGE_MAP_OUT_OF_REACH);
        MarkUnitAttackRange(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit);
        if (canDirect != 0)
        {
            gRangeMap[y][x - 1] = 0;
            gRangeMap[y][x + 1] = 0;
            gRangeMap[y - 1][x] = 0;
            gRangeMap[y + 1][x] = 0;
        }
    }

    ShowRangeOverlay((u16)x, (u16)y, 1);
    gMapInputState = MAP_INPUT_ATTACK_RANGE;
    PlaySoundEffect(SOUND_UNIT_SELECTED);
    return 1;
}

/*
 * Acts on the choice of map cell x, y: opens the production menu on a free property that can
 * build, the map menu on an empty cell or a unit that has acted, otherwise selects the unit and
 * shows its movement range.
 */
void SelectMapCell(s16 x, s16 y)
{
    ResetStringCache(0);
    gIsLinkMoveStored = 0;
    gUnloadResults[0] = 0;
    gUnloadResults[1] = 0;
    gUnloadSlot = 0;
    gSelectedUnitId = gMap->units[gMap->rowOffsets[y] + x];
    gSelectedUnit = &gUnits[gSelectedUnitId];
    if (CanActivePlayerBuildAt(x, y))
    {
        if (((s32 (*)(s32))ApplyActionRule)(0xE) != 2)
            OpenProductionMenu(x, y);
    }
    else if (gMap->units[gMap->rowOffsets[y] + x] == 0 || (gSelectedUnit->flags & UNIT_FLAG_ACTED))
    {
        OpenMapMenu();
    }
    else if (((s32 (*)(s32))ApplyActionRule)(0x2C) != 2)
    {
        gMoveDirections[0] = MOVE_DIRECTION_END;
        CreateMovingUnitFromUnit(gSelectedUnit);
        SetMoveRangeLayers();
        RefreshMapUnits();
        gMovementPlayer = UNIT_OWNER(gSelectedUnitId);
        SetRangeMapBuffer((s32)gMap->rangeMap);
        CalculateUnitMovementRange(gSelectedUnit);
        gMovementPlayer = gActivePlayer;
        ShowRangeOverlay((u16)x, (u16)y, 0);
        gMapInputState = MAP_INPUT_MOVE_DESTINATION;
        InitMovePath();
        PlaySoundEffect(SOUND_UNIT_SELECTED);
    }
}

/*
 * Checks cell x, y as destination of the selected unit, records origin and destination, cuts the
 * path short if an enemy is in the way and starts the movement.
 */
void ConfirmMoveDestination(s16 x, s16 y)
{
    if ((CanSelectedUnitMoveTo(x, y) << 24) == 0)
    {
        PlaySoundEffect(SOUND_ERROR);
        return;
    }

    HideRangeOverlay();
    gMoveOrigin.value.cell.x = gSelectedUnit->x;
    gMoveOrigin.value.cell.y = gSelectedUnit->y;
    gMoveDestination.value.cell.x = x;
    gMoveDestination.value.cell.y = y;
    gUnitActionDone = 0;
    gMapInputState = MAP_INPUT_ACTION_MENU;

    if (gMoveOrigin.value.packed != gMoveDestination.value.packed)
    {
        ConvertMovePathToDirections();
        if (StopMovePathAtEnemy((s16)gMoveOrigin.value.cell.x, (s16)gMoveOrigin.value.cell.y, gMoveDirections,
                                MOVE_DIRECTION_END)
            == 1)
        {
            gMapInputState = MAP_INPUT_FINISH_BLOCKED_MOVE;
        }
        ((s32 (*)(void *))StartSelectedUnitMove)(gMoveDirections);
    }
}

/*
 * Input state 3: places the cursor at the end of the move, opens the unit action menu and goes to
 * state 4.
 */
void OpenActionMenuAtDestination(void)
{
    SetCursorPosition((s16)gMoveDestination.value.cell.x, (s16)gMoveDestination.value.cell.y);
    OpenUnitActionMenu();
    gMapInputState = MAP_INPUT_CHECK_ACTION_RESULT;
}

/*
 * Input state 4: after the action menu, returns to the free cursor if an action was done,
 * otherwise cancels the move and selects the unit again.
 */
void CheckUnitActionResult(void)
{
    if (*(u8 *)&gUnitActionDone == 0)
    {
        RemoveFirstMovingUnit();
        RefreshMapUnits();
        SelectMapCell(gSelectedUnit->x, gSelectedUnit->y);
        return;
    }
    gMapInputState = MAP_INPUT_FREE_CURSOR;
}

/*
 * Input state 5: ends the move of a unit stopped by an enemy on its path, without offering any
 * action.
 */
void FinishBlockedMove(void)
{
    SetCursorPosition((s16)gMoveDestination.value.cell.x, (s16)gMoveDestination.value.cell.y);
    gUnitActionDone = 1;
    FinishUnitMove();
    gMapInputState = MAP_INPUT_FREE_CURSOR;
}

/*
 * Returns 1 if the selected unit belongs to the player in turn and can end its move on x, y: the
 * cell is in range and is free, or holds a unit of the same army that it can join or be loaded
 * into.
 */
bool8 CanSelectedUnitMoveTo(s16 x, s16 y)
{
    struct Unit *targetUnit;
    int armyBase;

    targetUnit = &gUnits[gMap->units[gMap->rowOffsets[y] + x]];
    armyBase = gSelectedUnitId & UNIT_ARMY_MASK;
    if (armyBase != gActiveArmyUnitBase)
        return 0;
    if ((u8)gRangeMap[y][x] > 0x78)
        return 0;
    if (gMap->units[gMap->rowOffsets[y] + x] != 0)
    {
        if ((gMap->units[gMap->rowOffsets[y] + x] & UNIT_ARMY_MASK) != armyBase)
            return 0;
        if (CanJoinUnits(gSelectedUnit, targetUnit) == 1)
            return 1;
        if (CanSelectedUnitLoadAt(x, y) == 1)
            return 1;
        return 0;
    }
    return 1;
}

/*
 * Follows the direction list p from cell x, y; at the first visible enemy unit in the way, ends
 * the list with a stop marker and endDirection, moves the destination back to the cell before it
 * and returns 1, otherwise returns 0.
 */
u8 StopMovePathAtEnemy(s32 x, s32 y, s8 *directions, s8 endDirection)
{
    s16 startX = x;
    s16 startY = y;
    s16 currentX = startX;
    s16 currentY = startY;
    u8 unitNumber;

    while (*directions != MOVE_DIRECTION_END && *directions != -1)
    {
        switch (*directions)
        {
        case 0:
            currentX--;
            break;
        case 1:
            currentX++;
            break;
        case 2:
            currentY++;
            break;
        case 3:
            currentY--;
            break;
        }
        unitNumber = gMap->drawnUnits[gMap->rowOffsets[currentY] + currentX];
        if (unitNumber != 0 && gPlayers[(unitNumber >> 6) + 1].team != gPlayers[gActivePlayer].team)
        {
            directions[0] = MOVE_DIRECTION_STOP;
            directions[1] = endDirection;
            gMoveDestination.value.cell.x = startX;
            gMoveDestination.value.cell.y = startY;
            gMovementPathCost = gRangeMap[startY][startX];
            return 1;
        }
        startX = currentX;
        startY = currentY;
        directions++;
    }
    return 0;
}
