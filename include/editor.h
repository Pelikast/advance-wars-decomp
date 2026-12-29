#ifndef EDITOR_H
#define EDITOR_H

/* Map editor (Design Maps). */

#include "constants.h"

struct DesignMap;
struct DesignMapUnitBytes;
struct Task;

/*
 * The current map: size, scroll position, one layer of 0x508 cells for each kind of information (units,
 * tiles, terrain, properties, vision, AI work), row offsets, name and number of players; the u16 reads at
 * +0x467E and +0x4680 are rowOffsets[y - 2] and rowOffsets[y - 1] with the constant folded into
 */
struct MapData
{
    /* 0x00 */ u16 width; /* cells */
    /* 0x02 */ u16 height; /* cells */
    /* 0x04 */ u16 scrollX; /* pixels; unsigned like scrollY and the other scroll fields, read as s16 about half of the time */
    /* 0x06 */ u16 scrollY; /* pixels; also often read as s16 */
    /* 0x08 */ u16 previousScrollX; /* pixels, set to scrollX when the map is refreshed */
    /* 0x0a */ u16 previousScrollY; /* pixels, set to scrollY when the map is refreshed */
    /* 0x0c */ u16 scrollCellX; /* scrollX / 16, leftmost visible column */
    /* 0x0e */ u16 scrollCellY; /* scrollY / 16, top visible row */
    /* 0x10 */ u16 scrollState; /* direction and progress of the map scroll, 0 = not moving */
    /* 0x12 */ u8 units[0x508]; /* unit number, 0 = none; leaves out units hidden by fog or diving */
    /* 0x51a */ u8 drawnUnits[0x508]; /* unit number used for drawing, 0 = none; hidden units are filtered when drawn */
    /* 0xa22 */ u16 tiles[0x508]; /* map tile number */
    /* 0x1432 */ u8 terrain[0x508]; /* low 5 bits = terrain type, high 3 bits = owner */
    /* 0x193a */ s8 propertyNumbers[0x508]; /* number of the property in the cell */
    /* 0x1e42 */ u8 vision[0x508]; /* 0 = hidden by fog */
    /* 0x234a */ u8 drawnVision[0x508]; /* vision used for drawing, 0 = hidden by fog */
    /* 0x2852 */ s8 rangeMap[0x508]; /* buffer for movement range calculations, negative = out of reach */
    /* 0x2d5a */ s8 distanceMap[0x508]; /* AI: distance to the target, read by moves along the distance map */
    /* 0x3262 */ u8 threatMasks[0x508]; /* AI: bit mask of the unit classes threatened in the cell */
    /* 0x376a */ u8 captureOpportunities[0x508]; /* AI: number of properties to capture within 3 infantry movement points */
    /* 0x3c72 */ u8 markedCells[0x508]; /* AI: cells marked as possible destinations, such as landing sites */
    /* 0x417a */ u8 unk417A[0x508]; /* full layer; u16 reads in its last 4 bytes are rowOffsets[y - 2] and rowOffsets[y - 1] */
    /* 0x4682 */ u16 rowOffsets[0x50]; /* index in the layers of the first cell of each row */
    /* 0x4722 */ u8 name[0x19]; /* map name */
    /* 0x473b */ u8 playerCount;
};

/*
 * State of the map editor (0xB0 bytes): current mode, cursor cell, numbers of properties and units placed,
 * selected and saved terrain and unit, selection strip, then the positions and states of the panels,
 * labels, arrows and army icons.
 */
struct MapEditor
{
    /* 0x00 */ u16 flags; /* 1 = terrain selection saved, 2 = unit selection saved, 0x1000 = set at the start and when a unit is placed, 0x2000 = placing terrain is blocked */
    /* 0x02 */ u16 modeState; /* step inside the current editor mode, 0 on entry */
    /* 0x04 */ u16 editorMode; /* 1 = map editing, 2 = selection strip, 3 = menu, 5 = preview, 7 = fill menu */
    /* 0x06 */ s8 isModeStarting; /* not 0 = the mode has just been entered and must load its graphics */
    /* 0x07 */ s8 itemKind; /* what is being placed: 0 = terrain, otherwise units */
    /* 0x08 */ s16 cursorX; /* map cell */
    /* 0x0a */ s16 cursorY; /* map cell */
    /* 0x0c */ s32 stripTimer; /* frames left before the next step of the selection strip */
    /* 0x10 */ s8 selectedDesignSlot; /* 0 to 2, -1 = none */
    /* 0x11 */ s8 placementBlockTimer; /* frames left before flag 0x2000 is cleared */
    /* 0x12 */ s8 placedCounts[5]; /* 0 = properties (60 at most), 1 to 4 = units of each army (50 at most); one array read with a variable index, mostly as s8, though entry 1 alone is often read as u8 */
    /* 0x17 */ u8 hqXs[4]; /* HQ of each army, 0xFF = none */
    /* 0x1b */ u8 hqYs[4]; /* 0xFF at the start; probably one per army */
    /* 0x1f */ u8 filler1F[1];
    /* 0x20 */ u16 replacedTile; /* map tile replaced under the cursor */
    /* 0x22 */ u8 filler22[2];
    /* 0x24 */ u16 selectedUnit; /* low 6 bits = unit type, bits above = army; 0x19 = special entry that is not a unit type */
    /* 0x26 */ u16 savedUnit; /* copy of the unit in the middle of the selection strip */
    /* 0x28 */ s16 selectedStripItem; /* 0 at the start */
    /* 0x2a */ u16 selectedTerrain; /* low 5 bits = terrain type, bits above = owner */
    /* 0x2c */ u16 savedTerrain; /* copy of the terrain in the middle of the selection strip */
    /* 0x2e */ s8 propertyArmy; /* army given to the properties, 1 = first army */
    /* 0x2f */ s8 unitArmy; /* army given to the units, 1 = first army */
    /* 0x30 */ u8 savedPropertyArmy;
    /* 0x31 */ u8 savedUnitArmy;
    /* 0x32 */ s8 stripAnimation; /* kind of movement of the selection strip under way */
    /* 0x33 */ s8 stripAnimationFrame;
    /* 0x34 */ s8 isPanelPictureScaled;
    /* 0x35 */ u8 filler35[1];
    /* 0x36 */ s8 terrainListIndex; /* position in the list of terrains */
    /* 0x37 */ s8 savedTerrainListIndex;
    /* 0x38 */ s8 unitListIndex; /* position in the list of units */
    /* 0x39 */ s8 savedUnitListIndex;
    /* 0x3a */ s16 firstStripEntry; /* first entry of the selection strip, in a ring of 10 terrains or 8 units */
    /* 0x3c */ s16 spareStripEntry; /* entry of the strip outside the screen, about to slide in */
    /* 0x3e */ s16 panelSide; /* side of the screen used by the panel and labels, 0 = left, 1 = right */
    /* 0x40 */ u8 filler40[2];
    /* 0x42 */ s16 coordinatePanelY; /* -10 = hidden, -2 = shown */
    /* 0x44 */ u8 filler44[2];
    /* 0x46 */ s16 submenuLabelX; /* pixels */
    /* 0x48 */ s16 submenuLabelY; /* pixels */
    /* 0x4a */ u16 panelSideState; /* change of side of the item panel: 10 to 30 = to the left, 100 to 120 = to the right */
    /* 0x4c */ u16 panelHeightState; /* 0 = lowering, 1 = lowered, 10 = raising, 11 = raised */
    /* 0x4e */ s16 panelX; /* item panel, in sixteenths of a pixel */
    /* 0x50 */ s16 panelY; /* item panel, in pixels */
    /* 0x52 */ u8 filler52[2];
    /* 0x54 */ s16 panelSpeedY; /* 8 at most */
    /* 0x56 */ s16 stripScale; /* size of the selection strip while it opens and closes */
    /* 0x58 */ s8 refusedPlacementCount; /* attempts to place an item where it cannot go, back to 0 at 50 */
    /* 0x59 */ s8 refusedPlacementTimer; /* set to 12 at each refusal; refusedPlacementCount is cleared when it runs out */
    /* 0x5a */ u8 playableLabelState; /* slide state of the label shown while the map is playable */
    /* 0x5b */ u8 playableLabelFrame; /* animation of the shimmering label */
    /* 0x5c */ s16 playableLabelX; /* pixels, 4 fractional bits */
    /* 0x5e */ u8 filler5E[2];
    /* 0x60 */ s16 remainingLabelX; /* label of the number of items that can still be placed; pixels, 4 fractional bits */
    /* 0x62 */ u8 filler62[2];
    /* 0x64 */ u8 remainingLabelState; /* 0 to 30 = right side of the screen, 50 to 80 = left side */
    /* 0x65 */ bool8 isItemPickRequested; /* the item panel must select what is under the cursor */
    /* 0x66 */ u8 itemPickState; /* animation of the panel when it takes the item under the cursor */
    /* 0x67 */ s8 itemPickTimer; /* frames left in that animation */
    /* 0x68 */ s16 itemPickScale; /* size of the picture in that animation, 0x100 = full size */
    /* 0x6a */ u8 pendingSoundEffect; /* sound effect to play this frame, 0 = none */
    /* 0x6b */ s8 arrowsTaskNumber; /* task of the selection strip arrows, -1 = none */
    /* 0x6c */ u8 pageArrowState; /* animation state of the help page arrows; probably shared with another display */
    /* 0x6d */ s8 arrowPauseTimer; /* frames before the arrows move again */
    /* 0x6e */ s16 upArrowY; /* height of the up arrow of the help, 0x100 at the start; probably shared with another display, as a y position */
    /* 0x70 */ s16 downArrowY; /* height of the down arrow of the help, 0x800 at the start; probably shared with another display, as a scale */
    /* 0x72 */ u8 armyIconStates[4]; /* slide state of each army icon, 0 = slide in again; one array read as u8 with a variable index, the s8 accesses to single entries include the reset to 0 */
    /* 0x76 */ u8 armyIconAppearances[4]; /* by army: 0 = absent, 10 = growing, 20 = shown, 30 = shrinking */
    /* 0x7a */ s16 armyIconDelays[4]; /* frames before each army icon slides in */
    /* 0x82 */ s16 armyIconX[4]; /* in sixteenths of a pixel */
    /* 0x8a */ s16 armyIconScales[4]; /* 0x100 = full size */
    /* 0x92 */ s16 armyIconAngles[4]; /* in degrees */
    /* 0x9a */ u8 filler9A[2];
    /* 0x9c */ u8 mapName; /* 0 at the start, even when the current design is kept */
    /* 0x9d */ u8 filler9D[0x11];
    /* 0xae */ s8 unkAE;
    /* 0xaf */ u8 fillerAF[1];
};

/*
 * One entry of the short list of the properties on the map (4 bytes, 92 entries): terrain type with its
 * owner, and map cell.
 */
struct Building
{
    /* 0x00 */ u8 terrain; /* low 5 bits = terrain type, high 3 bits = owner; 0 = removed, 0xFF = end of the list */
    /* 0x01 */ u8 x; /* map cell */
    /* 0x02 */ u8 y; /* map cell */
    /* 0x03 */ u8 filler03[1];
};

/*
 * One entry of the ring shown in the terrain or unit selection strip of the map editor (0x1C bytes, 10
 * entries): flags, item, sprite slot, target and current position, speed.
 */
struct EditorSelectionEntry
{
    /* 0x00 */ s32 flags; /* bit 0 = cleared when the strip is filled, 8 = set when the entry is filled */
    /* 0x04 */ s16 item; /* terrain type (low 5 bits) with its owner (high 3 bits), or unit type with its army bits */
    /* 0x06 */ s16 spriteSlot; /* place of the entry in the strip when it was filled */
    /* 0x08 */ s16 targetX; /* pixels, where the entry slides to */
    /* 0x0a */ u8 filler0A[2];
    /* 0x0c */ s32 x; /* pixels, 8 fractional bits */
    /* 0x10 */ s32 y; /* pixels, 8 fractional bits */
    /* 0x14 */ s32 speedX; /* horizontal speed, 0 when the strip is filled */
    /* 0x18 */ u8 filler18[4];
};

/*
 * Summary of one design map slot (0x20 bytes, 12 entries): name, number of players, armies and property
 * counts.
 */
struct DesignMapInfo
{
    /* 0x00 */ u8 filler00[4];
    /* 0x04 */ u8 name[0x11]; /* map name */
    /* 0x15 */ u8 playerCount; /* 0xFF = empty slot */
    /* 0x16 */ u8 armies[5]; /* army of each player, probably by player number 1 to 4 as in struct GameState */
    /* 0x1b */ u8 propertyCount; /* all the properties of the map; probably the highest capture limit */
    /* 0x1c */ u8 lowestCaptureLimit; /* largest number of properties of one owner, plus 1; probably the lowest capture limit */
    /* 0x1d */ u8 filler1D[3];
};

/*
 * One terrain or unit that can be chosen in the selection strip of the map editor (4 bytes, 14 terrains or
 * 19 units).
 */
struct EditorSelectableItem
{
    /* 0x00 */ u16 item; /* terrain (low 5 bits = type) or unit (low 6 bits = type), the bits above give the army */
    /* 0x02 */ u16 tile; /* map tile number for a terrain, same value as item for a unit */
};

/* ---- variables ---- */

extern struct MapEditor *gMapEditor;
extern struct EditorSelectionEntry gEditorSelectionEntries[];
extern u8 gDesignMapNameBuffer;
extern struct EditorSelectableItem gEditorSelectableItems[];
extern struct DesignMapInfo gDesignMapInfos[];
extern s16 gBg0ScrollY;
extern s16 gMosaic;
extern struct Building gBuildings[];
extern s32 gIsMapEditorOpen;
extern s16 gAiTurnLockCount;
extern u8 gEditorItemPanelTiles;
extern u8 gNameLabelTiles2;
extern u8 gTerrainPicturePalettes;
extern u8 gPropertyPictureTiles;
extern u8 gSpriteTiles;
extern u8 gMapEditorSetupScript;
extern u8 gEditorSubmenuLabelSprite;
extern struct MapData *gMap;
extern u16 gArmyUnitTiles[6][25];
extern u8 gMovementCosts[];
extern s16 gDirectionKeyOffsets[][2];
extern u16 gUnitNameTileOffsets[][2];

/* ---- functions ---- */

/* editor/map_editor.c */
void SetEditorMode(s16 mode);
void UpdateEditorMode(void);
void StartMapEditing(void);
void UpdateEditorOpening(void);
void UpdateEditorIdleMode(void);
void EndFillMenuDisplay(void);
void UpdateFillMenuDisplay(void);
void UpdateEditorMapPreview(void);
void UpdateMapEditing(void);
void RequestEditorItemPick(void);
void PickEditorItemAtCursor(void);
void SelectEditorItem(s32 item);
void BlockEditorPlacement(void);
void UpdateMapEditor(void);
void InitEditorMap(s32 keepScroll);
void InitMapEditor(struct Task *task);
void StartMapEditor(s32 keepMap);
s32 MoveEditorCursor(void);

/* editor/editor_item_panel.c */
void ShowEditorItemPanel(void);
void HideEditorItemPanel(void);

/* editor/editor_display.c */
void UpdateEditorItemPanel(void);
void UpdateEditorRemainingCount(s32 unused, s32 y);
void UpdateEditorMapPlayableLabel(s32 unused, s32 y);
void DrawEditorTerrainPicture(s32 slot, s32 posX, s32 posY, s32 terrain, s32 scale, s32 flip, s32 reload);
void DrawEditorUnitPicture(s32 slot, s32 posX, s32 posY, s32 unit, s32 scale, s32 flip, s32 reload);
void DrawEditorTerrainName(s32 slot, s32 posX, s32 posY, s32 terrain, s32 scale, s32 reload);
void DrawEditorUnitName(s32 slot, s32 posX, s32 posY, s32 unit, s32 scale, s32 reload);
void DrawEditorTerrainSelection(void);
void DrawEditorUnitSelection(void);
void LoadEditorArmyIcons(void);
void LoadEditorItemPalettes(void);
void ReloadEditorPanelTiles(void);
void LoadEditorSpriteTiles(void);
void LoadEditorGraphics(void);
void UpdateEditorDisplay(void);
void DrawEditorPropertyCounts(void);
void OpenEditorPropertyCountWindow(void);
void ResetEditorArmyIconSlides(void);
void StartEditorArmyIconSlidesFromLeft(void);
void UpdateEditorArmyIcons(s32 panelX, s32 panelY);
void UpdateEditorArmyIconSlide(s32 icon);
void DrawEditorArmyIcon(s32 icon, s32 posX, s32 posY);
void DrawFillMenuPictures(void);
void LoadFillMenuPictures(void);
void DrawEditorMenuIcons(void);
void LoadEditorMenuIcons(void);
void DrawFileMenuIcons(void);
void LoadFileMenuIcons(void);
void DrawEditorCursorCoordinates(void);
void UpdateEditorCoordinatePanel(void);
void StartEditorCoordinatePanelTask(void);
void ShowEditorCoordinatePanel(void);
void HideEditorCoordinatePanel(void);
void BeginEditorScreenDarkening(void);
void UpdateEditorScreenDarkening(void);
void UpdateEditorScreenUndarkening(void);
void StartEditorScreenUndarkening(void);
void StartEditorScreenDarkening(void);
void InitEditorScreenDarkening(void);
void InitEditorWindowDarkening(s32 left, s32 right, s32 top, s32 bottom);

/* editor/editor_map_generator.c */
s32 GetRandomInRange(s32 upper, s32 lower);
void GenerateRandomMap(void);
void FillEditorMap(s32 terrainType);
void AdjustGeneratedMapCell(s32 x, s32 y, s32 terrainType);
void AdjustGeneratedMap(void);
void PlaceGeneratedTerrain(s32 x, s32 y, s32 tile);
void PlaceGeneratedTerrainPatch(s32 centerX, s32 centerY, s32 width, s32 height, s32 tile);
void GenerateRandomSeaMap(void);
void GenerateRandomLandMap(void);
void LoadHiddenEditorMap(void);

/* editor/editor_menu.c */
void ReturnToMapEditing(void);
void CancelToMapEditing(void);
s32 GetEditorMenuItemState(void);
void CloseEditorMenu(void);
void CancelEditorSubmenu(void);
void ReturnToEditorMenu(void);
void RestoreEditorMapScreen(void);
void StartMapNameEntry(void);
void FinishMapNameEntry(void);
void SetEditorNameEntryMode(void);
void SelectMapNameEntry(void);
void UpdateEditorPropertyCountWindow(void);
void BeginEditorPropertyCountWindow(void);
void SelectEditorPropertyCounts(void);
void CancelEditorChoiceMenu(void);
void ApplyEditorMapFill(s32 terrain);
void FillEditorMapWithSea(void);
void FillEditorMapWithPlain(void);
void FillEditorMapWithMountain(void);
void FillEditorMapWithWood(void);
void FillEditorMapRandomly(void);
void SelectFillWithSea(void);
void SelectFillWithPlain(void);
void SelectFillWithMountain(void);
void SelectFillWithWood(void);
void SelectFillRandomly(void);
void StartFillOption1Event(void);
void StartFillOption2Event(void);
void StartFillOption3Event(void);
void StartFillOption4Event(void);
void StartFillOption5Event(void);
void OpenFillMenu(void);
void RequestEditorExit(void);
void StartExitEditorEvent(void);
void InitFileMenuDisplay(void);
void OpenFileMenu(void);
void InitEditorMenu(void);
void UpdateEditorMenu(void);
void StartRefusedPlacementEvent(void);

/* editor/editor_design_slots.c */
void ShowSelectedDesignSlotPreview(void);
void DrawDesignSlotNoData(s32 layout, s32 slot);
void DrawDesignSlotName(s32 layout, s32 slot, u8 *name);
void DrawDesignSlotText(s32 layout, s32 slot, u8 *text, s32 columnOffset);
void CopyDesignMapNameString(u8 *dest, const u8 *src);
s32 GetLoadMenuItemState(void);
void LoadSelectedDesignMap(void);
void SelectLoadSlot1(s32 menuIndex, s32 itemIndex, u8 itemState);
void SelectLoadSlot2(s32 menuIndex, s32 itemIndex, u8 itemState);
void SelectLoadSlot3(s32 menuIndex, s32 itemIndex, u8 itemState);
void SaveDesignMapToEmptySlot(void);
void SaveDesignMapToUsedSlot(void);
void FinishDesignMapSave(void);
void ClearDesignMapName(void);
void ClearSaveMessageArea(void);
void PlaySaveStartSound(void);
void PlaySaveDoneSound(void);
void SelectSaveSlot1(void);
void SelectSaveSlot2(void);
void SelectSaveSlot3(void);
s32 UpdateDesignSlotUsedFlag(s32 slot);
s32 UpdateDesignSlot1UsedFlag(void);
s32 UpdateDesignSlot2UsedFlag(void);
s32 UpdateDesignSlot3UsedFlag(void);
void CancelLoadSlotMenu(void);
void ReopenFileMenu(void);
void CancelSaveSlotMenu(void);
void ShowDesignSlot1Preview(s32 unused1, s32 unused2, s32 unused3);
void ShowDesignSlot2Preview(s32 unused1, s32 unused2, s32 unused3);
void ShowDesignSlot3Preview(s32 unused1, s32 unused2, s32 unused3);

/* editor/editor_menu_2.c */
void DrawLoadMapSlots(void);
void OpenLoadMapMenu(s32 unused0, s32 unused1, u8 menuOption);
void DrawSaveMapSlots(void);
void OpenSaveMapMenu(void);
void StartSaveMapMenu(s32 unused0, s32 unused1, u8 menuOption);

/* editor/editor_help.c */
void LoadEditorButtonIconTiles(void);
void DrawMapConditionsHelpPage(void);
void DrawEditorControlsHelpPage(void);
void UpdateEditorHelp(void);
void OpenEditorHelp(void);
void InitHelpPageArrows(void);
void UpdateHelpUpArrow(void);
void UpdateHelpDownArrow(void);
void StartHelpPageArrow(s32 isDownArrow);
void EndHelpPageArrow(void);

/* editor/editor_selection.c */
void UpdateEditorSelectionStrip(void);
s32 UpdateSpareSelectionEntry(void);
void SaveEditorSelection(void);
void InitEditorSelectionStrip(s32 kind, s32 item);
void SetEditorPropertyArmy(s32 terrain, s32 army);
void SetEditorUnitArmy(s8 army);
void BuildEditorSelectableItems(s32 kind, s32 army);
void SetEditorSelectionCenterItem(s32 itemId);
void InitEditorSelectionArrows(void);
void UpdateEditorSelectionArrows(void);
void StartEditorSelectionArrows(void);
void StopEditorSelectionArrows(void);

/* editor/editor_terrain.c */
void SetCellToOpenSea(s32 x, s32 y);
void RefreshSeaTile(s32 x, s32 y);
void RefreshSeaTilesAround(s32 x, s32 y);
void PlaceSea(s32 x, s32 y);
void RefreshTileShadows(s32 x, s32 y);
void RefreshCoastTile(s32 x, s32 y);
s16 GetCoastTileForCell(s32 x, s32 y);
void SetLandTileAndRefreshAround(s32 x, s32 y, s32 v);
void SetTileAndRefreshShadows(s32 x, s32 y, s32 tile);
void RefreshNeighborTiles(s32 x, s32 y);
void RefreshTerrainTile(s32 x, s32 y);
void ReapplyNeighborLandTiles(s32 x, s32 y);
void ReapplyNeighborLandTilesCopy(s32 x, s32 y);
void PlaceSelectedTerrain(void);

/* editor/editor_units.c */
void UpdateEditorUnitCounts(void);
s32 PlaceSelectedUnit(void);
s32 RemoveUnitAt(s32 withExplosion, s32 x, s32 y);
s32 GetEditorUnitItemAt(s32 x, s32 y);
void RemoveUnitIfTerrainImpassable(s32 x, s32 y);

/* editor/editor_bridge.c */
s32 IsSeaBridgeAt(s32 x, s32 y);

/* editor/bridge_placement.c */
s32 IsSeaBridgeTileAt(s32 x, s32 y);
s32 GetRiverNeighborMask(s32 x, s32 y);
s32 GetCoastalLandNeighborMask(s32 x, s32 y);
s32 GetAdjacentSeaBridgeTile(s32 x, s32 y);
void AlignAdjacentRiverBridges(s32 x, s32 y);
void PlaceBridge(s32 x, s32 y);
void PlaceRoadBridgeOverRiver(s32 x, s32 y);
s32 CanPlaceBridgeAt(s32 x, s32 y);

/* editor/river_placement.c */
s32 IsRiverMouthAt(s32 x, s32 y);
s32 IsRiverMouthOpenToSea(s32 x, s32 y);
s32 IsSeaOrRiverMouthAt(s32 x, s32 y);
s32 IsRiverOrRiverBridgeAt(s32 x, s32 y);
s32 IsRiverOrLinkedBridgeAt(s32 x, s32 y);
s32 IsInlandRiverAt(s32 x, s32 y);
s32 ChooseRiverTile(s32 x, s32 y);
s32 CountAdjacentRivers(s32 x, s32 y);
s32 CountAdjacentRiversAndBridges(s32 x, s32 y);
s32 CountAdjacentWater(s32 x, s32 y);
s32 PlaceRiver(s32 x, s32 y);

/* editor/terrain_river.c */
void AddRiverMouths(s32 x, s32 y);
void ReplaceAdjacentRiversWithPlain(s32 x, s32 y);
void SetRiverIfTileValid(s32 x, s32 y);
void RefreshAdjacentRiversAndMouths(s32 x, s32 y);
void RefreshAdjacentRivers(s32 x, s32 y);
s32 GetRiverTileFromLand(s32 x, s32 y);
s32 GetRiverMouthTileFromLand(s32 x, s32 y);
s32 GetRiverFallbackFromLand(s32 x, s32 y);
s32 GetRiverTileFromNeighbors(s32 x, s32 y);
s32 CountCoastalLandOnSide(s32 x, s32 y, s32 side);
void RemoveInvalidRiverMouthsAroundCell(s32 x, s32 y);
s32 CanPlaceRiverAt(s32 x, s32 y);

/* editor/terrain_mountain.c */
void RefreshMountainsAboveAndBelow(s32 x, s32 y);
void PlaceMountain(s32 x, s32 y);
s32 CastsShadowAt(s32 x, s32 y);
void UpdateMountainTiles(s32 x, s32 y);
s32 GetMountainTileHeight(s32 x, s32 y);
void ToggleMountainHeight(s32 x, s32 y);

/* editor/terrain_shoal.c */
s32 IsShoalAt(s32 x, s32 y);
s32 CountLandNeighborsForShoal(s32 x, s32 y);
s32 GetAdjacentShoalMask(s32 x, s32 y);
s16 GetShoalTile(s32 x, s32 y);
s32 PlaceShoal(s32 x, s32 y);

/* editor/editor_shoal.c */
void RefreshAdjacentShoals(s32 x, s32 y);

/* editor/editor_reef.c */
s32 IsSeaOrReefAt(s32 x, s32 y);
s32 IsSeaAt(s32 x, s32 y);
s32 IsSurroundedBySea(s32 x, s32 y);
void RemoveReefIfNotSurroundedBySea(s32 x, s32 y);
void RemoveInvalidReefsAroundCell(s32 x, s32 y);
s32 PlaceReef(s32 x, s32 y);
void ConvertCellToSea(s32 x, s32 y);
void RefreshTerrainAroundCell(s32 x, s32 y);
void RefreshTerrainTile_EditorReef(s32 x, s32 y, s32 updateNeighbors);

/* editor/editor_property.c */
void PlaceProperty(s32 x, s32 y, s32 property);
void AddPropertyToLists(s32 x, s32 y, s32 property);
void RemovePropertyAt(s32 x, s32 y);
s32 CountHqs(void);
s32 GetHqPosition(s32 hqType, s32 *x, s32 *y);
void SetHqPosition(s32 hqType, s32 x, s32 y);
void ClearHqPosition(s32 hqType);
s32 GetPropertyKind(s32 terrain);
s32 GetPropertyKindAt(s32 x, s32 y);
s32 CountProperties(void);
s32 CountPropertiesOfType(s32 property);
s32 FindHqPositions(void);
s32 CountArmyProductionProperties(s32 hqType);
s32 IsDesignMapPlayable(void);
s32 GetArmyMaskFromColors(void);
s32 RemapMapArmies(s32 mode, s32 mask);

/* editor/editor_wood.c */
void ResetWoodTile(s32 x, s32 y);
void RefreshShadowRightOfCell(s32 x, s32 y);
void PlaceWood(s32 x, s32 y);
s32 MergeWoodTiles(s32 x, s32 y);
s32 GetWoodColumnMask(s32 x, s32 y);
s32 GetCornerInSmallForest(s32 x, s32 y);
void SetForestTiles2x2(s32 x, s32 y);
void SetForestTiles2x3(s32 x, s32 y);
void SetForestTiles3x3(s32 x, s32 y);
void SetMapTileWithShadow(s32 x, s32 y, s32 tileNumber);
void SplitForestAroundCell(s32 x, s32 y);

/* editor/editor_road.c */
s32 IsRoadOrBridgeAt(s32 x, s32 y);
s32 IsRoadOrHorizontalBridgeAt(s32 x, s32 y);
s32 IsRoadOrVerticalBridgeAt(s32 x, s32 y);
s32 GetRoadConnectionMask(s32 x, s32 y);
s32 GetRoadTileForCell(s32 x, s32 y);
void PlaceRoad(s32 x, s32 y);

/* editor/design_map.c */
u8 GetDesignMapGroup(u16 mapNumber);
u8 IsMapPlayable(u16 mapNumber);
void CopyString(u8 *dest, u8 *source);
u8 CopyDesignMapName(u8 slot, u8 *name);
u8 *GetDesignMapName(u8 slot);
u8 GetDesignMapPlayerCount(s32 slot);
s32 ShowDesignMapPreviewOnBg1(s32 slot);
s32 ShowDesignMapPreview(s32 x, s32 y, s32 slot);
void ShowEditedMapPreview(s32 x, s32 y);
u8 ShowDesignMapPreviewAtOrigin(u8 slot);
void ShowEditedMapPreviewAtOrigin(void);
void StopDesignMapPreview(char *extraArg1, const char *extraArg2);
void LoadDesignMapForEditing(s32 slot, u8 *name);
void LoadDesignMapTiles(u8 slot, u8 *name);
void LoadDesignMapWithUnits(u8 slot);
void SaveDesignMap(u8 slot, u8 *name, u8 countPlayers);
void PackDesignMap(u8 *name, struct DesignMap *map, u8 countPlayers);
void CreateDesignMapUnits(struct DesignMapUnitBytes *map);
void UnpackDesignMapTiles(u8 *name, struct DesignMap *map);
void UnpackDesignMap(u8 *name, struct DesignMap *map);
void RebuildMapTerrain(void);
void RefreshDesignMapList(void);
s32 ReadDesignMapInfo(u8 slot);
void SelectFirstDesignMap(void);
void AssignArmiesFromHqs(void);
void ResetPlayerArmyColors(void);
void SetArmyColorsFromPlayers(void);
void SetArmyColorsFromDesignMap(struct DesignMap *map);

#endif /* EDITOR_H */
