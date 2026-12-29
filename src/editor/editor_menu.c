/*
 * Map editor menus, map filling, property counts, map naming and the exit back to the map.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "editor.h"
#include "sound.h"

#define MAP_NAME_MAX_LENGTH 8

enum
{
    EDITOR_MODE_MAP = 1,
    EDITOR_MODE_MENU = 3,
    EDITOR_MODE_NAME_ENTRY = 4,
    EDITOR_MODE_PROPERTY_COUNTS = 6,
    EDITOR_MODE_FILL_MENU = 7,
    EDITOR_MODE_EXIT = 9
};

extern u8 gEditorMenuItems[];
extern u8 gEditorMenuLabelSprite;
extern u8 gEditorMenuLabelTiles[];
extern u8 gEditorPropertyCountTaskScript[];
extern u8 gEditorPropertyCountTiles[];
extern u8 gExitEditorEvent[];
extern u8 gExitEditorUnsavedEvent[];
extern u8 gFileMenuItems[];
extern u8 gFileMenuLabelTiles[];
extern const u8 gFillMenuItems[];
extern u8 gFillMenuLabelTiles[];
extern u8 gFillOption1Event[];
extern u8 gFillOption2Event[];
extern u8 gFillOption3Event[];
extern u8 gFillOption4Event[];
extern u8 gFillOption5Event[];
extern u8 gFillWithMountainTaskScript[];
extern u8 gFillWithPlainTaskScript[];
extern u8 gFillWithSeaTaskScript[];
extern u8 gMapNameEntryTaskScript[];
extern u8 gFillWithWoodTaskScript[];
extern u8 gFillRandomlyTaskScript[];
extern u8 gEditorState3LabelSprite;
extern u8 gEditorState4LabelSprite;
extern u8 gEditorState4SecondLabelSprite;
extern u8 gRefusedPlacementEvent;

#define MUSIC_EDITOR 0xD8

#define MAP_EDITOR_FLAG_MODIFIED 0x1000

#define EDITOR_SUBMENU_LABEL_TILES_VRAM  0x060155A0
#define EDITOR_MENU_LABEL_TILES_VRAM     0x06015D20
#define EDITOR_LABEL_TILES_SIZE          0x80
#define EDITOR_PROPERTY_COUNT_TILES_VRAM 0x06015620
#define EDITOR_PROPERTY_COUNT_TILES_SIZE 0x100

#define EDITOR_LABEL_X                0x15
#define EDITOR_LABEL_Y                0x10
#define EDITOR_FILE_LABEL_Y           0x18
#define EDITOR_PROPERTY_COUNT_LABEL_X 0x57

#define PROPERTY_COUNT_WINDOW_X      9
#define PROPERTY_COUNT_WINDOW_Y      2
#define PROPERTY_COUNT_WINDOW_WIDTH  0xB
#define PROPERTY_COUNT_WINDOW_HEIGHT 0x11
#define PROPERTY_COUNT_WINDOW_TILE   0x33F

/* Puts the map editor back in its placing mode; last step of the map filling scripts. */
void ReturnToMapEditing(void)
{
    SetEditorMode(EDITOR_MODE_MAP);
}

/*
 * Plays the cancel sound and puts the map editor back in its placing mode; used at the end of
 * scripts such as the map name entry.
 */
void CancelToMapEditing(void)
{
    PlaySoundEffect(SOUND_CANCEL);
    SetEditorMode(EDITOR_MODE_MAP);
}

/* State of four items of an editor menu: always 0. */
s32 GetEditorMenuItemState(void)
{
    return 0;
}

/* Closes the open editor menu and goes back to placing on the map. */
void CloseEditorMenu(void)
{
    CloseMenu();
    SetEditorMode(EDITOR_MODE_MAP);
}

/* Closes the open editor submenu and reopens the previous menu. */
void CancelEditorSubmenu(void)
{
    CloseMenu();
    ReturnToEditorMenu();
}

/*
 * Reopens the previous menu, plays the cancel sound and puts the map editor back in menu mode.
 */
void ReturnToEditorMenu(void)
{
    ReopenPreviousMenu();
    PlaySoundEffect(SOUND_CANCEL);
    gMapEditor->editorMode = EDITOR_MODE_MENU;
    InitEditorMenu();
}

/*
 * Sets up the map screen, its callbacks, palettes and editor palettes again after the name
 * entry screen.
 */
void RestoreEditorMapScreen(void)
{
    InitMapScreen();
    SetMapScreenCallbacks();
    RedrawMap();
    LoadMapPalettes();
    LoadEditorItemPalettes();
}

/* Removes the frame callbacks and opens the name entry screen for the designed map's name. */
void StartMapNameEntry(void)
{
    ClearFrameCallbacks();
    StartCancellableNameEntry((s32)&gMapEditor->mapName, MAP_NAME_MAX_LENGTH);
}

/*
 * After the map has been named, restarts the editor music, goes back to placing on the map and
 * clears the map editor's unkAE field.
 */
void FinishMapNameEntry(void)
{
    PlayMusic(MUSIC_EDITOR);
    SetEditorMode(EDITOR_MODE_MAP);
    gMapEditor->unkAE = 0;
}

/* Puts the map editor in name entry mode; first step of the naming script. */
void SetEditorNameEntryMode(void)
{
    SetEditorMode(EDITOR_MODE_NAME_ENTRY);
}

/* Menu action: closes the menu and starts the script that lets the player name the map. */
void SelectMapNameEntry(void)
{
    CloseMenu();
    CreateTask(gMapNameEntryTaskScript, 0);
}

/*
 * Draws the property counts and, when A, B or Select is pressed, clears the window, reloads the
 * editor sprites and ends; sets gScriptCancelRequested unless B was pressed.
 */
void UpdateEditorPropertyCountWindow(void)
{
    DrawEditorPropertyCounts();
    if (gKeyState->pressed & (KEY_A | KEY_B | KEY_SELECT))
    {
        FillTilemapRect(gBg2TilemapBuffer, PROPERTY_COUNT_WINDOW_X, PROPERTY_COUNT_WINDOW_Y,
                        PROPERTY_COUNT_WINDOW_WIDTH, PROPERTY_COUNT_WINDOW_HEIGHT,
                        PROPERTY_COUNT_WINDOW_TILE);
        RequestBg2TilemapUpdate();
        LoadEditorSpriteTiles();
        ReloadEditorPanelTiles();
        ClearTaskUpdateFunction(gCurrentTask);
        if (!(gKeyState->pressed & KEY_B))
            gScriptCancelRequested = 1;
    }
}

/* Script step that opens the property count window. */
void BeginEditorPropertyCountWindow(void)
{
    OpenEditorPropertyCountWindow();
}

/*
 * Menu action: remembers and closes the menu, then starts the script showing the property counts
 * and loads the sprite tiles it needs.
 */
void SelectEditorPropertyCounts(void)
{
    struct MapEditor *editor;

    PushCurrentMenu();
    CloseMenu();
    SetEditorMode(EDITOR_MODE_PROPERTY_COUNTS);
    CreateTask(gEditorPropertyCountTaskScript, 0);
    QueueCopy(gEditorPropertyCountTiles, (void *)EDITOR_PROPERTY_COUNT_TILES_VRAM,
              EDITOR_PROPERTY_COUNT_TILES_SIZE);
    editor = gMapEditor;
    editor->submenuLabelX = EDITOR_PROPERTY_COUNT_LABEL_X;
    editor->submenuLabelY = EDITOR_LABEL_Y;
}

/*
 * Closes the open four-entry choice menu and reopens the previous editor menu; same action as
 * CancelEditorSubmenu.
 */
void CancelEditorChoiceMenu(void)
{
    CloseMenu();
    ReturnToEditorMenu();
}

/*
 * Closes the menu, fills the map with the terrain (or randomly if negative), reloads the item
 * panel, redraws the map and marks the map as modified.
 */
void ApplyEditorMapFill(s32 terrain)
{
    CloseMenu();
    FillEditorMap(terrain);
    ReloadEditorPanelTiles();
    RedrawMap();
    gMapEditor->flags |= MAP_EDITOR_FLAG_MODIFIED;
}

/* Fills the whole designed map with sea. */
void FillEditorMapWithSea(void)
{
    ApplyEditorMapFill(TERRAIN_SEA);
}

/* Fills the whole designed map with plain. */
void FillEditorMapWithPlain(void)
{
    ApplyEditorMapFill(TERRAIN_PLAIN);
}

/* Fills the whole designed map with mountain. */
void FillEditorMapWithMountain(void)
{
    ApplyEditorMapFill(TERRAIN_MOUNTAIN);
}

/* Fills the whole designed map with wood. */
void FillEditorMapWithWood(void)
{
    ApplyEditorMapFill(TERRAIN_WOOD);
}

/* Replaces the whole designed map with a randomly generated one. */
void FillEditorMapRandomly(void)
{
    ApplyEditorMapFill(-1);
}

/* Menu action: closes the menu and starts the script that fills the map with sea. */
void SelectFillWithSea(void)
{
    CloseMenu();
    CreateTask(gFillWithSeaTaskScript, 0);
    EndFillMenuDisplay();
}

/* Menu action: closes the menu and starts the script that fills the map with plain. */
void SelectFillWithPlain(void)
{
    CloseMenu();
    CreateTask(gFillWithPlainTaskScript, 0);
    EndFillMenuDisplay();
}

/* Menu action: closes the menu and starts the script that fills the map with mountain. */
void SelectFillWithMountain(void)
{
    CloseMenu();
    CreateTask(gFillWithMountainTaskScript, 0);
    EndFillMenuDisplay();
}

/* Menu action: closes the menu and starts the script that fills the map with wood. */
void SelectFillWithWood(void)
{
    CloseMenu();
    CreateTask(gFillWithWoodTaskScript, 0);
    EndFillMenuDisplay();
}

/* Menu action: closes the menu and starts the script that replaces the map with a random one. */
void SelectFillRandomly(void)
{
    CloseMenu();
    CreateTask(gFillRandomlyTaskScript, 0);
    EndFillMenuDisplay();
}

/* Action of the first item of the map editor's Fill menu: starts its event script. */
void StartFillOption1Event(void)
{
    StartEvent(gFillOption1Event);
}

/* Action of the second item of the map editor's Fill menu: starts its event script. */
void StartFillOption2Event(void)
{
    StartEvent(gFillOption2Event);
}

/* Action of the third item of the map editor's Fill menu: starts its event script. */
void StartFillOption3Event(void)
{
    StartEvent(gFillOption3Event);
}

/* Action of the fourth item of the map editor's Fill menu: starts its event script. */
void StartFillOption4Event(void)
{
    StartEvent(gFillOption4Event);
}

/*
 * Action of the fifth item of the map editor's Fill menu: starts its event script, which is
 * longer than the other four.
 */
void StartFillOption5Event(void)
{
    StartEvent(gFillOption5Event);
}

/*
 * Remembers and closes the editor's main menu, opens the five-item Fill submenu, switches the
 * editor to Fill menu mode, and loads and places the Fill label.
 */
void OpenFillMenu(void)
{
    struct MapEditor *editor;

    PushCurrentMenu();
    CloseMenu();
    ResetStringCache(0x70);
    OpenSubmenu(gFillMenuItems, 2, 2, 0);
    SetEditorMode(EDITOR_MODE_FILL_MENU);
    QueueCopy(gFillMenuLabelTiles, (void *)EDITOR_SUBMENU_LABEL_TILES_VRAM, EDITOR_LABEL_TILES_SIZE);
    LoadEditorItemPalettes();
    editor = gMapEditor;
    editor->submenuLabelX = EDITOR_LABEL_X;
    editor->submenuLabelY = EDITOR_LABEL_Y;
}

/* Asks the map editor to close at the next update; called from an event script. */
void RequestEditorExit(void)
{
    gMapEditor->flags |= 0x4000;
}

/*
 * Action of the last item of the editor's main menu: closes the menu and starts one of two exit
 * events, depending on whether the map has been modified.
 */
void StartExitEditorEvent(void)
{
    s32 isModified;
    u8 *script;

    CloseMenu();
    SetEditorMode(EDITOR_MODE_EXIT);
    isModified = gMapEditor->flags & MAP_EDITOR_FLAG_MODIFIED;
    script = gExitEditorEvent;
    if (isModified)
        script = gExitEditorUnsavedEvent;
    StartEvent(script);
}

/*
 * Puts the editor menu in state 2 (File menu), loads the File menu icons and label tiles, and
 * sets the label's position.
 */
void InitFileMenuDisplay(void)
{
    LoadFileMenuIcons();
    gMapEditor->modeState = 2;
    QueueCopy(gFileMenuLabelTiles, (void *)EDITOR_SUBMENU_LABEL_TILES_VRAM, EDITOR_LABEL_TILES_SIZE);
    gMapEditor->submenuLabelX = EDITOR_LABEL_X;
    gMapEditor->submenuLabelY = EDITOR_FILE_LABEL_Y;
}

/*
 * Remembers and closes the editor's main menu, redraws the map and opens the File submenu with its
 * icons and label.
 */
void OpenFileMenu(void)
{
    PushCurrentMenu();
    CloseMenu();
    RedrawMap();
    OpenSubmenu(gFileMenuItems, 2, 3, 0);
    InitFileMenuDisplay();
}

/*
 * Prepares the editor's main menu: puts it in state 1, loads its icons and label, empties the
 * string cache, places the cursor and hides the item panel and coordinate label.
 */
void InitEditorMenu(void)
{
    gMapEditor->isModeStarting = 0;
    gMapEditor->modeState = 1;
    LoadEditorMenuIcons();
    QueueCopy(gEditorMenuLabelTiles, (void *)EDITOR_MENU_LABEL_TILES_VRAM, EDITOR_LABEL_TILES_SIZE);
    gMapEditor->submenuLabelX = EDITOR_LABEL_X;
    gMapEditor->submenuLabelY = EDITOR_LABEL_Y;
    ResetStringCache(0x70);
    SetCursorPixelPosition(0x10, 0x10);
    HideEditorItemPanel();
    HideEditorCoordinatePanel();
}

/*
 * Opens the editor's main menu if the mode has just changed, then draws the label and icons that
 * match the current menu state.
 */
void UpdateEditorMenu(void)
{
    if (gMapEditor->isModeStarting != 0)
    {
        InitEditorMenu();
        RedrawMap();
        OpenMenu(gEditorMenuItems, 2, 2, 0);
    }

    switch (gMapEditor->modeState)
    {
    case 1:
        DrawSprite(gMapEditor->submenuLabelX, gMapEditor->submenuLabelY, &gEditorMenuLabelSprite, 0xD000);
        DrawEditorMenuIcons();
        return;
    case 2:
        DrawSprite(gMapEditor->submenuLabelX, gMapEditor->submenuLabelY, &gEditorSubmenuLabelSprite, 0xD000);
        DrawFileMenuIcons();
        return;
    case 3:
        DrawSprite(gMapEditor->submenuLabelX, gMapEditor->submenuLabelY, &gEditorState3LabelSprite, 0xD000);
        return;
    case 4:
        DrawSprite(gMapEditor->submenuLabelX, gMapEditor->submenuLabelY, &gEditorState4LabelSprite, 0xD000);
        DrawSprite(0x1D, EDITOR_LABEL_Y, &gEditorState4SecondLabelSprite, 0xD000);
        return;
    case 5:
    case 6:
    case 7:
    default:
        return;
    }
}

/*
 * Starts the event shown when the player has tried 50 times to place something where it is not
 * allowed.
 */
void StartRefusedPlacementEvent(void)
{
    HideEditorItemPanel();
    ResetEditorArmyIconSlides();
    StartEvent(&gRefusedPlacementEvent);
}
