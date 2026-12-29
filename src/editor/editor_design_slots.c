/*
 * Design map file slots: previews of the three saved maps, the Load and Save slot menus,
 * the save tasks that write a design to a slot and update its row, and the name handling.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "menu.h"
#include "campaign.h"
#include "editor.h"
#include "sound.h"
#include "lib.h"

/* Bits of the MapEditor flags used by the file slot menu. */
#define EDITOR_FLAG_DEFAULT_NAME 0x0100
#define EDITOR_FLAG_SLOT1_USED   0x0200
#define EDITOR_FLAG_SLOT2_USED   0x0400
#define EDITOR_FLAG_SLOT3_USED   0x0800
#define EDITOR_FLAG_MODIFIED     0x1000

/* Keep flag clearing at 16 bits, the width of the flags field. */
#define EDITOR_FLAGS_CLEAR(flag) ((u16) ~(flag))

#define BG_TILE_EMPTY      0x174
#define BG2_TILE_EMPTY     0x33F
#define SCREEN_TILE_WIDTH  30
#define SCREEN_TILE_HEIGHT 20

#define DESIGN_SLOT_ROW_0 7
#define DESIGN_SLOT_ROW_1 9
#define DESIGN_SLOT_ROW_2 11

#define PREVIEW_X      14
#define PREVIEW_Y      4
#define PREVIEW_WIDTH  15
#define PREVIEW_HEIGHT 10

#define SOUND_SAVE_START 0x85
#define SOUND_SAVE_DONE  0x86

extern u8 gCancelLoadSlotMenuTask;
extern u8 gCancelSaveSlotMenuTask;
extern u8 gDefaultDesignMapName1;
extern u8 gDefaultDesignMapName2;
extern u8 gDefaultDesignMapName3;
extern u8 gFinishDesignMapSaveTask;
extern u8 gLoadDesignMapTask;
extern u8 gNoDataText;
extern u8 gSaveNamedMapToEmptySlotEvent;
extern u8 gSaveNamedMapToUsedSlotEvent;
extern u8 gSaveUnnamedMapToEmptySlotEvent;
extern u8 gSaveUnnamedMapToUsedSlotEvent;
extern u8 gUsedDesignSlotIconText;

/* Shows the map preview of the currently selected design slot (0 to 2); used by the save events. */
void ShowSelectedDesignSlotPreview(void)
{
    switch (gMapEditor->selectedDesignSlot)
    {
    case 0:
        ShowDesignSlot1Preview(0, 0, 0);
        return;
    case 1:
        ShowDesignSlot2Preview(0, 0, 0);
        return;
    case 2:
        ShowDesignSlot3Preview(0, 0, 0);
        return;
    }
}

/*
 * Writes that a design slot is empty, on its row; layout 0 starts two rows higher.
 */
void DrawDesignSlotNoData(s32 layout, s32 slot)
{
    DrawDesignSlotText(layout, slot, &gNoDataText, 0);
}

/*
 * Writes the map name on the row of the given design slot, two columns further right than the
 * no-data text; layout 0 starts two rows higher.
 */
void DrawDesignSlotName(s32 layout, s32 slot, u8 *name)
{
    DrawDesignSlotText(layout, slot, name, 2);
}

/*
 * Clears the row of the given design slot and writes text there; layout 0 selects the first row
 * (5 instead of 7), and columnOffset shifts the text.
 */
void DrawDesignSlotText(s32 layout, s32 slot, u8 *text, s32 columnOffset)
{
    s32 y = 7;

    if (layout == 0)
        y = 5;
    y += slot * 2;
    ((s32 (*)(void *, u16, u16, s32, s32, s32))FillTilemapRect)(gBg0TilemapBuffer, columnOffset + 3, y, 9, 2,
                                                                BG_TILE_EMPTY);
    DrawTextImmediately(columnOffset + 3, y, gBg0TilemapBuffer, text, 0x8000, 0);
    RequestBg0TilemapUpdate();
}

/* Wrapper around CopyString_StringMemory for design map names. */
void CopyDesignMapNameString(u8 *dest, const u8 *src)
{
    CopyString_StringMemory(dest, src);
}

/*
 * Returns 0 if at least one of the three design slots holds a map, or 2 (unavailable) if all are
 * empty; used as the state of the first File menu item, Load.
 */
s32 GetLoadMenuItemState(void)
{
    if (CopyDesignMapName(0, &gDesignMapNameBuffer) != 1 && CopyDesignMapName(1, &gDesignMapNameBuffer) != 1
        && CopyDesignMapName(2, &gDesignMapNameBuffer) != 1)
        return MENU_ITEM_GREYED_OUT;
    return MENU_ITEM_ENABLED;
}

/*
 * Loads the map of the selected design slot into the editor, restores its armies, copies its name,
 * rebuilds the property lists and count, and clears the unsaved changes flag.
 */
void LoadSelectedDesignMap(void)
{
    LoadDesignMapForEditing((u8)gMapEditor->selectedDesignSlot, &gDesignMapNameBuffer);
    RemapMapArmies(1, GetArmyMaskFromColors());
    CopyDesignMapNameString(&gMapEditor->mapName, &gDesignMapNameBuffer);
    BuildPropertyLists();
    FindHqPositions();
    gMapEditor->placedCounts[0] = CountProperties();
    gMapEditor->flags = EDITOR_FLAGS_CLEAR(EDITOR_FLAG_MODIFIED) & gMapEditor->flags;
}

/*
 * Action of the first slot in the load menu: if the slot holds a map and the item state is not
 * greyed out (unavailable), closes the menu and starts loading it.
 */
void SelectLoadSlot1(s32 menuIndex, s32 itemIndex, u8 itemState)
{
    if ((gMapEditor->flags & EDITOR_FLAG_SLOT1_USED) && itemState != MENU_ITEM_GREYED_OUT)
    {
        CloseMenu();
        gMapEditor->selectedDesignSlot = 0;
        CreateTask(&gLoadDesignMapTask, 0);
        gMapEditor->modeState = 7;
    }
}

/*
 * Action of the second slot in the load menu: if the slot holds a map and the item state is not
 * greyed out (unavailable), closes the menu and starts loading it.
 */
void SelectLoadSlot2(s32 menuIndex, s32 itemIndex, u8 itemState)
{
    if ((gMapEditor->flags & EDITOR_FLAG_SLOT2_USED) && itemState != MENU_ITEM_GREYED_OUT)
    {
        CloseMenu();
        gMapEditor->selectedDesignSlot = 1;
        CreateTask(&gLoadDesignMapTask, 0);
        gMapEditor->modeState = 7;
    }
}

/*
 * Action of the third slot in the load menu: if the slot holds a map and the item state is not
 * greyed out (unavailable), closes the menu and starts loading it.
 */
void SelectLoadSlot3(s32 menuIndex, s32 itemIndex, u8 itemState)
{
    if ((gMapEditor->flags & EDITOR_FLAG_SLOT3_USED) && itemState != MENU_ITEM_GREYED_OUT)
    {
        CloseMenu();
        gMapEditor->selectedDesignSlot = 2;
        CreateTask(&gLoadDesignMapTask, 0);
        gMapEditor->modeState = 7;
    }
}

/*
 * Saves the edited map to the selected slot and draws both the icon and the name on the slot's
 * row; then removes a default name from the edited map and clears the unsaved changes flag.
 */
void SaveDesignMapToEmptySlot(void)
{
    s32 previous;
    s16 y;

    previous = RemapMapArmies(0, 0);
    SaveDesignMap(gMapEditor->selectedDesignSlot, &gMapEditor->mapName, IsDesignMapPlayable());
    RemapMapArmies(1, previous);
    y = DESIGN_SLOT_ROW_0;
    switch (gMapEditor->selectedDesignSlot)
    {
    case 0:
        break;
    case 1:
        y = DESIGN_SLOT_ROW_1;
        break;
    case 2:
        y = DESIGN_SLOT_ROW_2;
        break;
    }
    FillTilemapRect(gBg0TilemapBuffer, 5, y, 9, 2, BG_TILE_EMPTY);
    DrawTextImmediately(3, y, gBg0TilemapBuffer, &gUsedDesignSlotIconText, 0x8000, 0);
    DrawTextImmediately(5, y, gBg0TilemapBuffer, &gMapEditor->mapName, 0x8000, 0);
    RequestBg0TilemapUpdate();
    if (gMapEditor->flags & EDITOR_FLAG_DEFAULT_NAME)
    {
        gMapEditor->flags &= EDITOR_FLAGS_CLEAR(EDITOR_FLAG_DEFAULT_NAME);
        gMapEditor->mapName = 0;
    }
    gMapEditor->flags &= EDITOR_FLAGS_CLEAR(EDITOR_FLAG_MODIFIED);
}

/*
 * Saves the edited map over the selected slot and redraws only the name on the slot's row, the
 * icon being already there; then removes a default name from the edited map and clears the
 * unsaved changes flag.
 */
void SaveDesignMapToUsedSlot(void)
{
    s32 previous;
    s32 y;

    previous = RemapMapArmies(0, 0);
    SaveDesignMap(gMapEditor->selectedDesignSlot, &gMapEditor->mapName, IsDesignMapPlayable());
    RemapMapArmies(1, previous);
    y = DESIGN_SLOT_ROW_0;
    switch (gMapEditor->selectedDesignSlot)
    {
    case 0:
        break;
    case 1:
        y = DESIGN_SLOT_ROW_1;
        break;
    case 2:
        y = DESIGN_SLOT_ROW_2;
        break;
    }
    FillTilemapRect(gBg0TilemapBuffer, 5, y, 9, 2, BG_TILE_EMPTY);
    DrawTextImmediately(5, y, gBg0TilemapBuffer, &gMapEditor->mapName, 0x8000, 0);
    RequestBg0TilemapUpdate();
    if (gMapEditor->flags & EDITOR_FLAG_DEFAULT_NAME)
    {
        gMapEditor->flags &= EDITOR_FLAGS_CLEAR(EDITOR_FLAG_DEFAULT_NAME);
        gMapEditor->mapName = 0;
    }
    gMapEditor->flags &= EDITOR_FLAGS_CLEAR(EDITOR_FLAG_MODIFIED);
}

/*
 * Last step of both save scripts: closes the menu, starts the short closing task, sets the editor
 * menu state and redraws the map.
 */
void FinishDesignMapSave(void)
{
    CloseMenu();
    CreateTask(&gFinishDesignMapSaveTask, 0);
    gMapEditor->modeState = 7;
    RedrawMap();
}

/* Empties the name of the edited map; used by the save events that had given it a default name. */
void ClearDesignMapName(void)
{
    gMapEditor->mapName = 0;
}

/*
 * Clears backgrounds 0 and 2 from row 14 down, where the message window seems to be, during the
 * save scripts.
 */
void ClearSaveMessageArea(void)
{
    FillTilemapRect(gBg0TilemapBuffer, 0, 0xE, SCREEN_TILE_WIDTH, SCREEN_TILE_HEIGHT, BG_TILE_EMPTY);
    FillTilemapRect(gBg2TilemapBuffer, 0, 0xE, SCREEN_TILE_WIDTH, SCREEN_TILE_HEIGHT, BG2_TILE_EMPTY);
    RequestBg0TilemapUpdate();
    RequestBg2TilemapUpdate();
}

/* Plays the save start sound effect; used before the map is written. */
void PlaySaveStartSound(void)
{
    PlaySoundEffect(SOUND_SAVE_START);
}

/* Plays the save done sound effect; used after the map is written. */
void PlaySaveDoneSound(void)
{
    PlaySoundEffect(SOUND_SAVE_DONE);
}

/*
 * Action of the first slot in the save menu: selects it, gives an unnamed map the name "Design Map
 * 1", and starts the save event for an empty or used slot.
 */
void SelectSaveSlot1(void)
{
    gMapEditor->flags &= EDITOR_FLAGS_CLEAR(EDITOR_FLAG_DEFAULT_NAME);
    gMapEditor->selectedDesignSlot = 0;
    if (CopyDesignMapName(gMapEditor->selectedDesignSlot, &gDesignMapNameBuffer) != 1)
    {
        if (gMapEditor->mapName == 0)
        {
            CopyDesignMapNameString(&gMapEditor->mapName, &gDefaultDesignMapName1);
            gMapEditor->flags |= EDITOR_FLAG_DEFAULT_NAME;
            StartEvent(&gSaveUnnamedMapToEmptySlotEvent);
        }
        else
        {
            StartEvent(&gSaveNamedMapToEmptySlotEvent);
        }
    }
    else
    {
        if (gMapEditor->mapName == 0)
        {
            CopyDesignMapNameString(&gMapEditor->mapName, &gDefaultDesignMapName1);
            gMapEditor->flags |= EDITOR_FLAG_DEFAULT_NAME;
            StartEvent(&gSaveUnnamedMapToUsedSlotEvent);
        }
        else
        {
            StartEvent(&gSaveNamedMapToUsedSlotEvent);
        }
    }
}

/*
 * Action of the second slot in the save menu: selects it, gives an unnamed map the name "Design Map
 * 2", and starts the save event for an empty or used slot.
 */
void SelectSaveSlot2(void)
{
    gMapEditor->flags &= EDITOR_FLAGS_CLEAR(EDITOR_FLAG_DEFAULT_NAME);
    gMapEditor->selectedDesignSlot = 1;
    if (CopyDesignMapName(gMapEditor->selectedDesignSlot, &gDesignMapNameBuffer) != 1)
    {
        if (gMapEditor->mapName == 0)
        {
            CopyDesignMapNameString(&gMapEditor->mapName, &gDefaultDesignMapName2);
            gMapEditor->flags |= EDITOR_FLAG_DEFAULT_NAME;
            StartEvent(&gSaveUnnamedMapToEmptySlotEvent);
            return;
        }
        StartEvent(&gSaveNamedMapToEmptySlotEvent);
        return;
    }
    if (gMapEditor->mapName == 0)
    {
        CopyDesignMapNameString(&gMapEditor->mapName, &gDefaultDesignMapName2);
        gMapEditor->flags |= EDITOR_FLAG_DEFAULT_NAME;
        StartEvent(&gSaveUnnamedMapToUsedSlotEvent);
        return;
    }
    StartEvent(&gSaveNamedMapToUsedSlotEvent);
}

/*
 * Action of the third slot in the save menu: selects it, gives an unnamed map the name "Design Map
 * 3", and starts the save event for an empty or used slot.
 */
void SelectSaveSlot3(void)
{
    gMapEditor->flags &= EDITOR_FLAGS_CLEAR(EDITOR_FLAG_DEFAULT_NAME);
    gMapEditor->selectedDesignSlot = 2;
    if (CopyDesignMapName(gMapEditor->selectedDesignSlot, &gDesignMapNameBuffer) != 1)
    {
        if (gMapEditor->mapName == 0)
        {
            CopyDesignMapNameString(&gMapEditor->mapName, &gDefaultDesignMapName3);
            gMapEditor->flags |= EDITOR_FLAG_DEFAULT_NAME;
            StartEvent(&gSaveUnnamedMapToEmptySlotEvent);
            return;
        }
        StartEvent(&gSaveNamedMapToEmptySlotEvent);
        return;
    }
    if (gMapEditor->mapName == 0)
    {
        CopyDesignMapNameString(&gMapEditor->mapName, &gDefaultDesignMapName3);
        gMapEditor->flags |= EDITOR_FLAG_DEFAULT_NAME;
        StartEvent(&gSaveUnnamedMapToUsedSlotEvent);
        return;
    }
    StartEvent(&gSaveNamedMapToUsedSlotEvent);
}

/*
 * Sets or clears the editor flag that tells whether the given design slot holds a map; always
 * returns 0.
 */
s32 UpdateDesignSlotUsedFlag(s32 slot)
{
    s32 menuItemState;

    if (CopyDesignMapName(slot, &gDesignMapNameBuffer) == 1)
    {
        menuItemState = 0;
        switch (slot)
        {
        case 0:
            gMapEditor->flags = EDITOR_FLAG_SLOT1_USED | gMapEditor->flags;
            break;
        case 1:
            gMapEditor->flags = EDITOR_FLAG_SLOT2_USED | gMapEditor->flags;
            break;
        case 2:
            gMapEditor->flags = EDITOR_FLAG_SLOT3_USED | gMapEditor->flags;
            break;
        }
    }
    else
    {
        menuItemState = 0;
        switch (slot)
        {
        case 0:
            gMapEditor->flags = EDITOR_FLAGS_CLEAR(EDITOR_FLAG_SLOT1_USED) & gMapEditor->flags;
            break;
        case 1:
            gMapEditor->flags = EDITOR_FLAGS_CLEAR(EDITOR_FLAG_SLOT2_USED) & gMapEditor->flags;
            break;
        case 2:
            gMapEditor->flags = EDITOR_FLAGS_CLEAR(EDITOR_FLAG_SLOT3_USED) & gMapEditor->flags;
            break;
        }
    }
    return menuItemState;
}

/*
 * Updates the flag telling whether the first design slot holds a map; returns 0 as the menu item
 * state.
 */
s32 UpdateDesignSlot1UsedFlag(void)
{
    return UpdateDesignSlotUsedFlag(0);
}

/*
 * Updates the flag telling whether the second design slot holds a map; returns 0 as the menu item
 * state.
 */
s32 UpdateDesignSlot2UsedFlag(void)
{
    return UpdateDesignSlotUsedFlag(1);
}

/*
 * Updates the flag telling whether the third design slot holds a map; returns 0 as the menu item
 * state.
 */
s32 UpdateDesignSlot3UsedFlag(void)
{
    return UpdateDesignSlotUsedFlag(2);
}

/*
 * Cancel action of the load slot menu: puts the editor menu in state 0 and starts the task that
 * goes back to the File menu.
 */
void CancelLoadSlotMenu(void)
{
    gMapEditor->modeState = 0;
    CreateTask(&gCancelLoadSlotMenuTask, 0);
}

/* Empties the string cache, reopens the previous menu (the File menu) and plays the cancel sound. */
void ReopenFileMenu(void)
{
    ResetStringCache(0x70);
    ReopenPreviousMenu();
    PlaySoundEffect(SOUND_CANCEL);
}

/*
 * Cancel action of the save slot menu: puts the editor menu in state 0 and starts the task that
 * goes back to the File menu.
 */
void CancelSaveSlotMenu(void)
{
    gMapEditor->modeState = 0;
    CreateTask(&gCancelSaveSlotMenuTask, 0);
}

/*
 * Clears the preview area and, if the first design slot holds a map, draws its preview and resets
 * the background 0 scroll.
 */
void ShowDesignSlot1Preview(s32 unused1, s32 unused2, s32 unused3)
{
    if (CopyDesignMapName(0, &gDesignMapNameBuffer) != 1)
    {
        ((s32 (*)())StopDesignMapPreview)();
        FillTilemapRect(gBg0TilemapBuffer, PREVIEW_X, PREVIEW_Y, PREVIEW_WIDTH, PREVIEW_HEIGHT,
                        BG_TILE_EMPTY);
        RequestBg0TilemapUpdate();
        return;
    }
    ((s32 (*)())StopDesignMapPreview)();
    FillTilemapRect(gBg0TilemapBuffer, PREVIEW_X, PREVIEW_Y, PREVIEW_WIDTH, PREVIEW_HEIGHT, BG_TILE_EMPTY);
    ShowDesignMapPreview(PREVIEW_X, PREVIEW_Y, 0);
    gBg0ScrollY = 0;
    gBg0ScrollX = 0;
}

/*
 * Clears the preview area and, if the second design slot holds a map, draws its preview and resets
 * the background 0 scroll.
 */
void ShowDesignSlot2Preview(s32 unused1, s32 unused2, s32 unused3)
{
    if (CopyDesignMapName(1, &gDesignMapNameBuffer) != 1)
    {
        ((s32 (*)())StopDesignMapPreview)();
        FillTilemapRect(gBg0TilemapBuffer, PREVIEW_X, PREVIEW_Y, PREVIEW_WIDTH, PREVIEW_HEIGHT,
                        BG_TILE_EMPTY);
        RequestBg0TilemapUpdate();
        return;
    }
    ((s32 (*)())StopDesignMapPreview)();
    FillTilemapRect(gBg0TilemapBuffer, PREVIEW_X, PREVIEW_Y, PREVIEW_WIDTH, PREVIEW_HEIGHT, BG_TILE_EMPTY);
    ShowDesignMapPreview(PREVIEW_X, PREVIEW_Y, 1);
    gBg0ScrollY = 0;
    gBg0ScrollX = 0;
}

/*
 * Clears the preview area and, if the third design slot holds a map, draws its preview and resets
 * the background 0 scroll.
 */
void ShowDesignSlot3Preview(s32 unused1, s32 unused2, s32 unused3)
{
    if (CopyDesignMapName(2, &gDesignMapNameBuffer) != 1)
    {
        ((s32 (*)())StopDesignMapPreview)();
        FillTilemapRect(gBg0TilemapBuffer, PREVIEW_X, PREVIEW_Y, PREVIEW_WIDTH, PREVIEW_HEIGHT,
                        BG_TILE_EMPTY);
        RequestBg0TilemapUpdate();
        return;
    }
    ((s32 (*)())StopDesignMapPreview)();
    FillTilemapRect(gBg0TilemapBuffer, PREVIEW_X, PREVIEW_Y, PREVIEW_WIDTH, PREVIEW_HEIGHT, BG_TILE_EMPTY);
    ShowDesignMapPreview(PREVIEW_X, PREVIEW_Y, 2);
    gBg0ScrollY = 0;
    gBg0ScrollX = 0;
}
