/*
 * Map editor menus for loading and saving a designed map: the names of the three slots, the
 * slot selection lists and the task that starts the save menu.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "menu.h"
#include "campaign.h"
#include "editor.h"

#define LOAD_LABEL_TILES_VRAM ((void *)0x06013E20)
#define SAVE_LABEL_TILES_VRAM ((void *)0x06013EA0)
#define NAME_LABEL_TILES_VRAM ((void *)0x06013F20)
#define LABEL_TILES_SIZE      0x80

/* Tile graphics, menu items and scripts of the load and save menus. */
extern u8 gLoadLabelTiles[];
extern u8 gLoadMapMenuItems[];
extern u8 gNameLabelTiles[];
extern u8 gSaveLabelTiles[];
extern u8 gSaveMapMenuItems[];
extern u8 gSaveMapMenuTaskScript[];
extern u8 gLoadMapEventScript[];

#define SUBMENU_LABEL_X 21 /* pixels */
#define LOAD_LABEL_Y    32 /* pixels */
#define SAVE_LABEL_Y    48 /* pixels */

/*
 * Writes the name of each of the three design map slots, or that it is empty, for the Load menu,
 * then loads the Load label tiles and sets the label position.
 */
void DrawLoadMapSlots(void)
{
    struct MapEditor *editor;

    if (CopyDesignMapName(0, &gDesignMapNameBuffer) != 1)
    {
        DrawDesignSlotNoData(0, 0);
    }
    else
    {
        DrawDesignSlotName(0, 0, &gDesignMapNameBuffer);
    }
    if (CopyDesignMapName(1, &gDesignMapNameBuffer) != 1)
    {
        DrawDesignSlotNoData(0, 1);
    }
    else
    {
        DrawDesignSlotName(0, 1, &gDesignMapNameBuffer);
    }
    if (CopyDesignMapName(2, &gDesignMapNameBuffer) != 1)
    {
        DrawDesignSlotNoData(0, 2);
    }
    else
    {
        DrawDesignSlotName(0, 2, &gDesignMapNameBuffer);
    }
    QueueCopy(gLoadLabelTiles, LOAD_LABEL_TILES_VRAM, LABEL_TILES_SIZE);
    editor = gMapEditor;
    editor->submenuLabelX = SUBMENU_LABEL_X;
    editor->submenuLabelY = LOAD_LABEL_Y;
}

/*
 * Menu handler of the map editor that opens the list of three slots to load a designed map from,
 * with the cursor on the current slot; if menuOption is 2 it only starts an event script instead.
 */
void OpenLoadMapMenu(s32 unused0, s32 unused1, u8 menuOption)
{
    struct MapEditor *editor;
    u8 *menuItems;
    s8 currentSlot;
    u16 row;

    if (menuOption == 2)
    {
        StartEvent((s32)gLoadMapEventScript);
        return;
    }
    gMapEditor->modeState = 3;
    PushCurrentMenu();
    CloseMenu();
    RedrawMap();
    menuItems = gLoadMapMenuItems;
    editor = gMapEditor;
    currentSlot = editor->selectedDesignSlot;
    if (currentSlot >= 0)
    {
        if (editor) /* needed to match */
        {
            row = (u16)currentSlot;
        }
        else
        {
            row = (u16)currentSlot;
        }
    }
    else
    {
        row = 0;
    }
    OpenSubmenuAtRow(menuItems, 2, 4, 0, (s32)row);
    DrawLoadMapSlots();
}

/*
 * Writes the name of each of the three design map slots, or that it is empty, for the Save menu,
 * and shows the current map name in a small window above.
 */
void DrawSaveMapSlots(void)
{
    struct MapEditor *editor;
    s32 zero;
    s16 *labelX;

    if (CopyDesignMapName(0, &gDesignMapNameBuffer) != 1)
    {
        DrawDesignSlotNoData(1, 0);
    }
    else
    {
        DrawDesignSlotName(1, 0, &gDesignMapNameBuffer);
    }
    if (CopyDesignMapName(1, &gDesignMapNameBuffer) != 1)
    {
        DrawDesignSlotNoData(1, 1);
    }
    else
    {
        DrawDesignSlotName(1, 1, &gDesignMapNameBuffer);
    }
    if (CopyDesignMapName(2, &gDesignMapNameBuffer) != 1)
    {
        DrawDesignSlotNoData(1, 2);
    }
    else
    {
        DrawDesignSlotName(1, 2, &gDesignMapNameBuffer);
    }
    QueueCopy(gSaveLabelTiles, SAVE_LABEL_TILES_VRAM, LABEL_TILES_SIZE);
    editor = gMapEditor;
    labelX = &editor->submenuLabelX;
    zero = 0;
    *labelX = SUBMENU_LABEL_X;
    editor->submenuLabelY = SAVE_LABEL_Y;
    QueueCopy(gNameLabelTiles, NAME_LABEL_TILES_VRAM, LABEL_TILES_SIZE);
    DrawWindow(3, 2, 0xA, 4);
    DrawTextImmediately(4, 3, gBg0TilemapBuffer, &gMapEditor->mapName, 0x8000, zero);
    RequestBg0TilemapUpdate();
}

/*
 * Script step that opens the list of three slots to save the designed map in, with the cursor on
 * the current slot, and sets the editor menu state to 4.
 */
void OpenSaveMapMenu(void)
{
    ResetStringCache(0x70);
    OpenSubmenuAtRow(gSaveMapMenuItems, 2, 6, 0,
                     gMapEditor->selectedDesignSlot >= 0 ? gMapEditor->selectedDesignSlot : 0);
    DrawSaveMapSlots();
    gMapEditor->modeState = 4;
}

/*
 * Menu handler of the map editor that closes the current menu and starts the task script that
 * opens the Save menu; does nothing if menuOption is 2.
 */
void StartSaveMapMenu(s32 unused0, s32 unused1, u8 menuOption)
{
    if (menuOption != 2)
    {
        gMapEditor->modeState = 0;
        PushCurrentMenu();
        CloseMenu();
        CreateTaskGetIndex((s32)gSaveMapMenuTaskScript, 0);
    }
}
