/*
 * Map editor: mode switching, opening, map editing, selection strip, preview and fill menu,
 * followed by the editor's initialisation.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "unit.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"
#include "title.h"
#include "sound.h"

#define EDITOR_OPENING_DELAY 30

/* Modes of the map editor. */
enum
{
    EDITOR_MODE_OPENING = 0,
    EDITOR_MODE_MAP = 1,
    EDITOR_MODE_SELECTION_STRIP = 2,
    EDITOR_MODE_MENU = 3,
    EDITOR_MODE_MAP_PREVIEW = 5,
    EDITOR_MODE_IDLE = 6,
    EDITOR_MODE_FILL_MENU = 7
};

/* Steps of the map preview mode. */
enum
{
    PREVIEW_STATE_COUNT_DOWN = 0,
    PREVIEW_STATE_SCROLL = 50,
    PREVIEW_STATE_WAIT_BRIGHTNESS = 60,
    PREVIEW_STATE_WAIT_START = 70,
    PREVIEW_STATE_UNDARKEN = 80,
    PREVIEW_STATE_WAIT_UNDARKENING = 90,
    PREVIEW_STATE_RESTORE = 100,
    PREVIEW_STATE_DONE = 40
};

extern u8 gEditorOpeningEvent;
extern u8 gEditorOpeningNoMapsEvent;
extern struct MapEditor gMapEditorData;
extern u8 gMapEditorScript;

/* Sound effect played while the map editor cursor moves. */
#define SOUND_CURSOR_MOVE 0x6A

/*
 * Switches the map editor to the given mode and marks that the mode has just been entered.
 */
void SetEditorMode(s16 mode)
{
    struct MapEditor *editor = gMapEditor;

    editor->editorMode = mode;
    editor->isModeStarting = 1;
}

/*
 * Runs the update function of the current editor mode; modes 4, 8 and 9 have none.
 */
void UpdateEditorMode(void)
{
    u16 mode = gMapEditor->editorMode;

    switch (mode)
    {
    case EDITOR_MODE_OPENING:
        UpdateEditorOpening();
        return;
    case EDITOR_MODE_MAP:
        UpdateMapEditing();
        return;
    case EDITOR_MODE_SELECTION_STRIP:
        UpdateEditorSelectionStrip();
        return;
    case EDITOR_MODE_MENU:
        UpdateEditorMenu();
        return;
    case 4:
    case 8:
    case 9:
        return;
    case EDITOR_MODE_MAP_PREVIEW:
        UpdateEditorMapPreview();
        return;
    case EDITOR_MODE_IDLE:
        UpdateEditorIdleMode();
        return;
    case EDITOR_MODE_FILL_MENU:
        UpdateFillMenuDisplay();
        /* fall through */
    default:
        return;
    }
}

/*
 * Switches to map editing, where terrain and units are placed on the map.
 */
void StartMapEditing(void)
{
    SetEditorMode(EDITOR_MODE_MAP);
}

/*
 * Editor opening: waits 30 frames, then starts the opening menu event or the event used when no
 * design slot holds a map.
 */
void UpdateEditorOpening(void)
{
    s32 timeLeft;
    s32 result;
    s32 *event;

    if (gMapEditor->isModeStarting != 0)
    {
        s32 zero = 0;

        gMapEditor->isModeStarting = zero;
        gMapEditor->modeState = zero;
        gMapEditor->stripTimer = EDITOR_OPENING_DELAY;
    }
    if (gMapEditor->modeState == 0)
    {
        timeLeft = gMapEditor->stripTimer - 1;
        gMapEditor->stripTimer = timeLeft;
        if (timeLeft == 0)
        {
            gMapEditor->modeState = 1;
            result = GetLoadMenuItemState();
            event = (s32 *)&gEditorOpeningNoMapsEvent;
            if (result == 0)
                event = (s32 *)&gEditorOpeningEvent;
            StartEvent(event);
        }
    }
}

/* Idle editor mode: updates nothing. */
void UpdateEditorIdleMode(void)
{
}

/*
 * Ends the display of the fill menu, which stops drawing its label and pictures.
 */
void EndFillMenuDisplay(void)
{
    gMapEditor->modeState = 1;
}

/*
 * Fill menu: loads its pictures on entry, then draws the submenu label and the pictures while the
 * state is 0.
 */
void UpdateFillMenuDisplay(void)
{
    s8 zero;

    if (gMapEditor->isModeStarting != 0)
    {
        zero = 0;
        gMapEditor->isModeStarting = zero;
        gMapEditor->modeState = zero;
        LoadFillMenuPictures();
    }
    if (gMapEditor->modeState == 0)
    {
        DrawSprite(gMapEditor->submenuLabelX, gMapEditor->submenuLabelY, &gEditorSubmenuLabelSprite, 0xD000);
        DrawFillMenuPictures();
    }
}

/*
 * Editor mode 5: darkens the screen and shows a preview of the edited map while Start is held,
 * then restores the screen and returns to map editing.
 */
void UpdateEditorMapPreview(void)
{
    s32 brightness;

    if (gMapEditor->isModeStarting)
    {
        gMapEditor->isModeStarting = 0;
        gMapEditor->modeState = 0;
        HideEditorItemPanel();
        HideEditorCoordinatePanel();
        gMapEditor->stripTimer = 2;
        StartEditorScreenDarkening();
        PlaySoundEffect(0x76);
    }

    switch (gMapEditor->modeState)
    {
    case PREVIEW_STATE_COUNT_DOWN:
        if (--gMapEditor->stripTimer <= 0)
        {
            gMapEditor->modeState = PREVIEW_STATE_SCROLL;
        }
        break;
    case PREVIEW_STATE_SCROLL:
        *(u16 *)&gBg0ScrollY = 0xFFD8; /* -40 pixels */
        gBg0ScrollX = -60;
        gMapEditor->modeState = PREVIEW_STATE_WAIT_BRIGHTNESS;
        /* fall through */
    case PREVIEW_STATE_WAIT_BRIGHTNESS:
        brightness = gBlendBrightness;
        if (brightness > 5)
        {
            gMapEditor->modeState = PREVIEW_STATE_WAIT_START;
            ShowEditedMapPreview(0, 0);
        }
        break;
    case PREVIEW_STATE_WAIT_START:
        if (!(gKeyState->held & KEY_START))
        {
            gMapEditor->modeState = PREVIEW_STATE_UNDARKEN;
            gMapEditor->stripTimer = 10;
        }
        break;
    case PREVIEW_STATE_UNDARKEN:
        if (--gMapEditor->stripTimer < 0)
        {
            gMapEditor->modeState = PREVIEW_STATE_WAIT_UNDARKENING;
            ((s32 (*)())StopDesignMapPreview)();
            FillTilemapRect(&gBg0TilemapBuffer, 0, 0, 15, 10, 0x174);
            RequestBg0TilemapUpdate();
            StartEditorScreenUndarkening();
            PlaySoundEffect(SOUND_CANCEL);
        }
        break;
    case PREVIEW_STATE_WAIT_UNDARKENING:
        if (gBlendBrightness == 0)
        {
            gWindow0Top = SCREEN_HEIGHT;
            gMapEditor->modeState = PREVIEW_STATE_RESTORE;
            gBg1Cnt.mosaic = 0;
            gBg3Cnt.mosaic = 0;
            *(u8 *)&gMosaic = 0;
            RedrawMap();
        }
        break;
    case PREVIEW_STATE_RESTORE:
        gMapEditor->modeState = PREVIEW_STATE_DONE;
        ShowEditorItemPanel();
        ShowEditorCoordinatePanel();
        SetEditorMode(EDITOR_MODE_MAP);
        break;
    }
}

/*
 * Editor mode 1: moves the cursor, shows whether the chosen terrain or unit can go there, places
 * it with A, picks up what is under the cursor with B, and opens the preview (Start), the menu
 * (Select), the terrain strip (R) or the unit strip (L).
 */
void UpdateMapEditing(void)
{
    s32 soundEffect;
    s32 cursorKind;
    s32 result;
    u16 keys;
    s16 cursorX;
    struct CellPosition *position;
    struct MapEditor *editor;

    if (gMapEditor->isModeStarting != 0)
    {
        gMapEditor->isModeStarting = 0;
        gMapEditor->modeState = 0;
        gMapEditor->cursorX = *(s16 *)&gCursorPosition.value.cell.x;
        gMapEditor->cursorY = *(s16 *)&gCursorPosition.value.cell.y;
        ReloadEditorPanelTiles();
        LoadEditorSpriteTiles();
        LoadEditorArmyIcons();
        LoadEditorButtonIconTiles();
        ShowEditorItemPanel();
        ShowEditorCoordinatePanel();
        UpdateEditorUnitCounts();
    }
    if (gMapEditor->modeState == 0)
    {
        gMapEditor->modeState = 1;
        return;
    }
    gMapEditor->pendingSoundEffect = 0;
    UpdateCursorDriftOffset();
    soundEffect = MoveEditorCursor();
    ScrollMapToCursor();
    position = &gCursorPosition;
    editor = gMapEditor;
    cursorX = *(s16 *)&position->value.cell.x;
    if (cursorX != editor->cursorX || *(s16 *)&position->value.cell.y != editor->cursorY)
    {
        keys = gKeyState->held;
        gMapEditor->cursorX = cursorX;
        gMapEditor->cursorY = *(s16 *)&gCursorPosition.value.cell.y;
    }
    else
    {
        keys = gKeyState->pressed;
    }
    if (gMapEditor->itemKind == 0)
    {
        cursorKind = 1;
        if (gMapEditor->selectedTerrain == TERRAIN_SHOAL)
        {
            if (CountLandNeighborsForShoal(gMapEditor->cursorX, gMapEditor->cursorY) < 0
                || GetShoalTile(gMapEditor->cursorX, gMapEditor->cursorY) < 0)
                cursorKind = 6;
        }
        else if (gMapEditor->selectedTerrain == TERRAIN_RIVER)
        {
            if (CanPlaceRiverAt(gMapEditor->cursorX, gMapEditor->cursorY) == 0)
                cursorKind = 6;
        }
        else if (gMapEditor->selectedTerrain == TERRAIN_REEF)
        {
            if (IsSeaOrReefAt(gMapEditor->cursorX, gMapEditor->cursorY) == 0)
                cursorKind = 6;
        }
        else if (gMapEditor->selectedTerrain == TERRAIN_BRIDGE)
        {
            if (CanPlaceBridgeAt(gMapEditor->cursorX, gMapEditor->cursorY) == 0)
                cursorKind = 6;
        }
        else if (gMapEditor->selectedTerrain == TERRAIN_ROAD)
        {
            if (gMap->terrain[gMap->rowOffsets[gMapEditor->cursorY] + gMapEditor->cursorX] == TERRAIN_RIVER
                && CanPlaceBridgeAt(gMapEditor->cursorX, gMapEditor->cursorY) == 0)
                cursorKind = 6;
        }
        else if (gMapEditor->flags & 0x2000)
        {
            cursorKind = 6;
        }
    }
    else
    {
        if (gMapEditor->selectedUnit == 0x19)
        {
            cursorKind = 5;
        }
        else
        {
            cursorKind =
                gMovementCosts[(gMap->terrain[gMap->rowOffsets[gMapEditor->cursorY] + gMapEditor->cursorX]
                                & 0x1F)
                               + gUnitStats[gMapEditor->selectedUnit & 0x3F].movementType * 20]
                        != 0xFF
                    ? 1
                    : 6;
        }
    }
    DrawMapCursor(cursorKind);
    if (keys & KEY_A)
    {
        if (gMapEditor->itemKind == 0)
        {
            if (cursorKind != 6)
            {
                PlaceSelectedTerrain();
                DrawVisibleTerrain();
                RedrawMap();
            }
        }
        else
        {
            result = PlaceSelectedUnit();
            if (result == 1)
            {
                gMapEditor->pendingSoundEffect = 0;
                soundEffect = 0;
                PlayUnitMoveSoundAt(gMapEditor->cursorX, gMapEditor->cursorY,
                                    gMapEditor->selectedUnit & 0x3F);
            }
            if (result > 0)
                gMapEditor->flags |= 0x1000;
        }
        if (cursorKind == 6)
        {
            if (gKeyState->pressed & KEY_A)
                PlaySoundEffect(SOUND_ERROR);
            gMapEditor->refusedPlacementCount++;
            gMapEditor->refusedPlacementTimer = 12;
            if (gMapEditor->refusedPlacementCount >= 50)
            {
                gMapEditor->refusedPlacementCount = 0;
                StartRefusedPlacementEvent();
            }
        }
    }
    else if (gKeyState->pressed & KEY_B)
    {
        UpdateEditorUnitCounts();
        RequestEditorItemPick();
    }
    else if (gMapEditor->refusedPlacementTimer-- <= 0)
    {
        gMapEditor->refusedPlacementTimer = 0;
        gMapEditor->refusedPlacementCount = 0;
    }
    if (keys & KEY_START)
        SetEditorMode(EDITOR_MODE_MAP_PREVIEW);
    if (gMapEditor->pendingSoundEffect != 0)
        PlaySoundEffect(gMapEditor->pendingSoundEffect);
    else if (soundEffect != 0)
        PlaySoundEffect(soundEffect);
    if (gMapEditor->placementBlockTimer > 0)
    {
        gMapEditor->placementBlockTimer--;
        if (gMapEditor->placementBlockTimer == 0)
            gMapEditor->flags &= 0xDFFF;
    }
    if (!(gMap->scrollState & 0xF) && !(gCursorPixelPosition.pos.both & 0xF000F))
    {
        if (gKeyState->pressed & KEY_SELECT)
        {
            SetEditorMode(EDITOR_MODE_MENU);
        }
        else if ((gKeyState->pressed & (KEY_R | KEY_L | KEY_A | KEY_B)) == KEY_R)
        {
            gMapEditor->itemKind = 0;
            SetEditorMode(EDITOR_MODE_SELECTION_STRIP);
        }
        else if ((gKeyState->pressed & (KEY_R | KEY_L | KEY_A | KEY_B)) == KEY_L)
        {
            gMapEditor->itemKind = 1;
            SetEditorMode(EDITOR_MODE_SELECTION_STRIP);
        }
        else
        {
            gMapEditor->cursorX = *(s16 *)&gCursorPosition.value.cell.x;
            gMapEditor->cursorY = *(s16 *)&gCursorPosition.value.cell.y;
        }
    }
}

/*
 * Sets the item pick request flag if the terrain or unit under the cursor differs from the selected
 * one, so that the item panel picks it up as the new selection.
 */
void RequestEditorItemPick(void)
{
    if (gMapEditor->itemKind == 0)
    {
        if (gMapEditor->selectedTerrain
            != gMap->terrain[gMap->rowOffsets[gMapEditor->cursorY] + gMapEditor->cursorX])
            gMapEditor->isItemPickRequested = TRUE;
    }
    else
    {
        if (gMapEditor->selectedUnit != GetEditorUnitItemAt(gMapEditor->cursorX, gMapEditor->cursorY))
            gMapEditor->isItemPickRequested = TRUE;
    }
}

/*
 * Plays a confirmation sound and selects the terrain or unit under the cursor for placing.
 */
void PickEditorItemAtCursor(void)
{
    PlaySoundEffect(SOUND_CONFIRM);
    if (gMapEditor->itemKind == 0)
    {
        SelectEditorItem(gMap->terrain[gMap->rowOffsets[gMapEditor->cursorY] + gMapEditor->cursorX]);
    }
    else
    {
        SelectEditorItem(GetEditorUnitItemAt(gMapEditor->cursorX, gMapEditor->cursorY));
    }
}

/*
 * Makes a terrain or unit the selected item, lines the selection strip up on it and copies the
 * item panel tiles.
 */
void SelectEditorItem(s32 item)
{
    s32 index;
    s32 neighbor;
    s16 ringIndex;
    s32 army;
    u16 selection;
    u32 armyBits;

    if (gMapEditor->itemKind == 0)
    {
        index = FindSelectableItemIndex(item);
        index -= 4;
        if (index < 0)
            index += 0xE;
        gMapEditor->terrainListIndex = index;
        InitEditorSelectionStrip(gMapEditor->itemKind, item);
        ringIndex = gMapEditor->firstStripEntry;
        neighbor = ringIndex + 4;
        if (neighbor > 9)
            neighbor = ringIndex - 6;
        neighbor = (u16)gEditorSelectionEntries[neighbor].item;
        gMapEditor->selectedTerrain = neighbor;
    }
    else
    {
        if (item != 0x19)
        {
            army = (item >> 6) + 1;
            gMapEditor->unitArmy = army;
        }
        index = FindSelectableItemIndex(item);
        index -= 3;
        if (index < 0)
            index += 0x13;
        gMapEditor->unitListIndex = index;
        InitEditorSelectionStrip(gMapEditor->itemKind, item);
        ringIndex = gMapEditor->firstStripEntry;
        neighbor = ringIndex + 3;
        if (neighbor > 7)
            neighbor = ringIndex - 5;
        selection = gEditorSelectionEntries[neighbor].item;
        armyBits = item & 0xC0;
        gMapEditor->selectedUnit = (u16)((selection & 0x3F) | armyBits);
    }
    QueueCopy((s32 *)&gEditorItemPanelTiles, (void *)0x06015120, 0x460);
}

/*
 * If no delay is running, starts a 20-frame delay and sets flag 0x2000, which makes the cursor
 * show that terrain cannot be placed.
 */
void BlockEditorPlacement(void)
{
    if (gMapEditor->placementBlockTimer == 0)
    {
        gMapEditor->placementBlockTimer = 0x14;
        gMapEditor->flags = (u16)(0x2000 | gMapEditor->flags);
    }
}

/*
 * Task function of the map editor: runs the current mode and updates the display each frame, and
 * ends the editor when flag 0x4000 is set.
 */
void UpdateMapEditor(void)
{
    UpdateEditorMode();
    UpdateEditorDisplay();
    if (gMapEditor->flags & 0x4000)
    {
        ClearTaskUpdateFunction(gCurrentTask);
        gIsMapEditorOpen = 0;
    }
}

/*
 * Loads the tile terrain types, returns the cursor to cell 0, 0 and resets the map panels; if
 * keepScroll is 0 it also resets the scroll and generates a random map, otherwise the current map
 * is kept.
 */
void InitEditorMap(s32 keepScroll)
{
    gTurnState = 0;
    LoadTileTerrainTypes();
    if (keepScroll == 0)
    {
        gMap->scrollX = 0;
        gMap->scrollY = 0;
        gMap->previousScrollX = 0;
        gMap->previousScrollY = 0;
        gMap->scrollCellX = 0;
        gMap->scrollCellY = 0;
        GenerateRandomMap();
    }
    gCursorPosition.value.cell.x = 0;
    gCursorPosition.value.cell.y = 0;
    gCursorPixelPosition.pos.axis.x = 0;
    gCursorPixelPosition.pos.axis.y = 0;
    ResetMapPanelPositions();
}

/*
 * Sets up the map editor: state, default match settings, players, map, screen, callbacks, default
 * selection, task and music; if the kept-design flag of the task is not 0, the current design is
 * kept.
 */
void InitMapEditor(struct Task *task)
{
    s32 i;
    s32 t;
    s16 zero;
    u8 zero2;

    t = task->work.mapEditorSetup.keepMap;
    gMapEditor = &gMapEditorData;
    ((u8 *)&gMapEditorData)[0x9C] = (zero = 0); /* needed to match */
    if (t == 0)
    {
        ClearBytes((s8 *)&gMapEditorData, 0xB0);
        ClearBytes((s8 *)gEditorSelectionEntries, 0x134);
        BuildEditorSelectableItems(0, 1);
    }
    ResetMapInputLock();
    zero2 = 0;
    gIsUnitMoving = zero;
    gAiTurnLockCount = zero;
    gMap->playerCount = 4;
    ClearPlayers();
    SetDefaultMatchSettings();
    InitPlayersFromGameSettings();
    gGameState.defeatConditions = zero2;
    gActivePlayer = 0;
    gCurrentDay = 1;
    AdvanceToNextPlayer();
    InitEditorMap(t);
    ClearAllUnits();
    BeginPlayerTurn();
    RefreshMapUnits();
    InitMapScreen();
    if (t == 0)
    {
        gMapEditor->flags |= 0x1000;
        gMapEditor->selectedStripItem = t;
        gMapEditor->placedCounts[0] = zero2;
        for (i = 0; i < 4; i++)
        {
            gMapEditor->hqXs[i] |= 0xFF;
            gMapEditor->hqYs[i] |= 0xFF;
        }
        gMapEditor->arrowsTaskNumber = -1;
        gMapEditor->remainingLabelX = 0xFC00;
        gMapEditor->playableLabelX = 0x1220;
        gMapEditor->panelSide = 1;
    }
    SetMapScreenCallbacks();
    SetVBlankCallback((s32)((u8 *)UpdateMapVBlank + 1));
    SetMainCallback((s32)((u8 *)UpdateMapFrame + 1));
    ResetStringCache(0);
    LoadEditorGraphics();
    SetCursorPosition(7, 4);
    *(u8 *)&gMapEditor->selectedDesignSlot = 0xFF;
    gMapEditor->panelX = 0xFD80;
    gMapEditor->panelY = 0xB8;
    gMapEditor->panelSideState = 0x64;
    gMapEditor->selectedTerrain = 1;
    gMapEditor->propertyArmy = 1;
    gMapEditor->unitArmy = 1;
    UpdateSpareSelectionEntry();
    SetEditorMode(0);
    CreateTaskGetIndex(&gMapEditorScript, 0);
    SelectEditorItem(0x28);
    StartEditorCoordinatePanelTask();
    PlayMusic(0xD8);
}

/*
 * Marks the map editor as open and starts its setup task; keepMap is 0 for a fresh start, or not 0
 * to keep the current design.
 */
void StartMapEditor(s32 keepMap)
{
    struct Task *task;

    gIsMapEditorOpen = 1;
    task = CreateTask(&gMapEditorSetupScript, 0);
    task->work.mapEditorSetup.keepMap = keepMap;
}

/*
 * Moves the map cursor by one cell according to the direction keys, within the map limits, and
 * returns the sound effect to play, or 0.
 */
s32 MoveEditorCursor(void)
{
    s32 result = 0;
    s32 index;
    s32 x;
    s32 y;

    if (gMap->scrollState & 0xF)
        return 0;

    index = (gKeyState->repeated >> 4) & 0xF;

    x = gCursorPosition.value.cell.x + gDirectionKeyOffsets[index][0];
    if (x >= 0 && x < gMap->width)
    {
        gCursorDriftTarget.x += gDirectionKeyOffsets[index][0] * 4;
        gCursorPosition.value.cell.x = x;
        if (gDirectionKeyOffsets[index][0] != 0)
            result = SOUND_CURSOR_MOVE;
    }

    y = gCursorPosition.value.cell.y + gDirectionKeyOffsets[index][1];
    if (y >= 0 && y < gMap->height)
    {
        gCursorDriftTarget.y += gDirectionKeyOffsets[index][1] * 4;
        gCursorPosition.value.cell.y = y;
        if (gDirectionKeyOffsets[index][1] != 0)
            result = SOUND_CURSOR_MOVE;
    }

    return result;
}
