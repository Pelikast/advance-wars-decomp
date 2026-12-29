#ifndef MAP_H
#define MAP_H

/* Battle map: the cells, the cursor, scrolling and what is drawn on the map. */

#include "constants.h"

struct Task;

/* Column and row of a map cell */
struct CellCoordinates
{
    /* 0x00 */ u16 x; /* map cell, column */
    /* 0x02 */ u16 y; /* map cell, row */
};

/* The same 4 bytes, read in two ways */
union CellPositionValue
{
    struct CellCoordinates cell; /* x and y separately */
    s32 packed; /* both at once, x + (y << 16); compared by the script conditions */
};

struct CellPosition
{
    /* 0x00 */ union CellPositionValue value; /* use value.cell.x and value.cell.y, or value.packed to compare both */
};

/*
 * Data of the random weather of a match (8 bytes): rain and snow chances, and weather turn count of each
 * player.
 */
struct WeatherState
{
    /* 0x00 */ s8 unk00; /* set to 0x1E or 0x32, sent over the link at the end of a turn */
    /* 0x01 */ u8 rainChance; /* percent, computed from the COs in play */
    /* 0x02 */ u8 snowChance; /* percent, computed from the COs in play */
    /* 0x03 */ u8 turnCounts[5]; /* turns played since the weather changed, by player number 1 to 4, entry 0 is not a player */
};

/*
 * Pair of x and y values changed by 4 in the direction of each cursor move and followed slowly by a second
 * pair; the result is not used.
 */
struct CursorDrift
{
    /* 0x00 */ u16 x; /* 4 more for each cell moved right, 4 less for each cell moved left */
    /* 0x02 */ u16 y; /* 4 more for each cell moved down, 4 less for each cell moved up */
};

/*
 * Movement in cells for one combination of the four direction keys (4 bytes, 16 entries, indexed by key
 * bits 4 to 7).
 */
struct DirectionOffset
{
    /* 0x00 */ s16 x; /* cells, negative = left, positive = right */
    /* 0x02 */ s16 y; /* cells, negative = up, positive = down */
};

/* One of the 32 raindrops shown over the map when it rains (0xC bytes): position, speed and sprite shape. */
struct Raindrop
{
    /* 0x00 */ u16 x; /* pixels, 8 fractional bits; the map scroll is subtracted when drawn */
    /* 0x02 */ u16 y; /* pixels, 8 fractional bits; the map scroll is subtracted when drawn */
    /* 0x04 */ u16 speedX; /* added to x each frame, 1/256 pixel */
    /* 0x06 */ u16 speedY; /* added to y each frame, 1/256 pixel */
    /* 0x08 */ u16 shape; /* index in gRaindropSprites */
    /* 0x0a */ u8 filler0A[2];
};

/*
 * Two parallel lists of 49 map tile numbers (0xC4 bytes): each plain tile and, at the same index, the
 * version used to the right of a mountain, wood or property.
 */
struct ShadowTileTable
{
    /* 0x00 */ s16 plainTiles[49]; /* map tile numbers without shadow */
    /* 0x62 */ s16 shadowTiles[49]; /* matching tiles, apparently with the shadow of the cell on the left */
};

/* One of the 32 snowflakes shown over the map when it snows (0xC bytes): position, speed and tile offset. */
struct Snowflake
{
    /* 0x00 */ u16 x; /* pixels, 8 fractional bits; the map scroll is subtracted when drawn */
    /* 0x02 */ u16 y; /* pixels, 8 fractional bits; the map scroll is subtracted when drawn */
    /* 0x04 */ u16 speedX; /* added to x each frame, 1/256 pixel */
    /* 0x06 */ u16 speedY; /* added to y each frame, 1/256 pixel */
    /* 0x08 */ u16 tileOffset; /* given with gSnowflakeSprite when the snowflake is drawn */
    /* 0x0a */ u8 filler0A[2];
};

/*
 * Map palettes and sound effect of one kind of weather (8 bytes, indexed by weather: 0 = clear, 1 = snow, 2
 * = rain).
 */
struct WeatherPalettesAndSound
{
    /* 0x00 */ u16 *palettes; /* map palettes, 0x100 bytes loaded */
    /* 0x04 */ s16 soundEffect; /* sound effect number played when the weather starts */
    /* 0x06 */ u8 filler06[2];
};

/* ---- variables ---- */

extern u8 gSaveImage;
extern u8 gRangeOverlayEnabled;
extern u8 gKeyUnitLossPlayer;
extern struct CellPosition gMoveDestination;
extern struct CursorDrift gCursorDriftTarget;
extern s32 gUnitIdleTimer;
extern s16 gMapInputState;
extern struct CellPosition gCursorPosition;
extern struct CellPosition gMoveOrigin;
extern s32 gIsTurnUpdateEnabled;
extern s16 gRemoteTurnStep;
extern s32 gSwayingTerrainTimer;
extern struct CellPosition gSavedCursorPosition;
extern u8 gPlayerArmyColors[5];
extern u32 gCyclingTerrainTimer;
extern struct WeatherState gWeatherState;
extern u8 gUnitIdleTiles1;
extern u8 gMapSpritePalette2;
extern u8 gMapIconPalette;
extern u8 gUnitExplosionPalette;
extern u8 gBuildingPalettes;
extern u8 *gTileTerrainTypes;
extern u8 gRangeOverlayTaskScript;
extern u8 gMapScrollTask;

/* ---- functions ---- */

/* map/editor_map_utils.c */
void ClearBytes(s8 *dest, s32 count);
void FillBytes(s8 *dest, s32 count, s32 fillValue);
void FillHalfwords(s16 *dest, s32 count, s32 fillValue);
void SetMapTile(s32 x, s32 y, s32 tile);
s32 IsTerrainAt(s32 x, s32 y, s32 terrain);
void SetMapTerrain(s32 x, s32 y, s32 terrain);
s32 GetBaseTerrainType(s32 terrain);
s32 GetPropertyTile(s32 terrain);
s32 IsCoastalLandAt(s32 x, s32 y);
u32 IsLandOrRiverAt(s32 x, s32 y);
u32 IsDryLandAt(s32 x, s32 y);
s32 GetShadowVariantOfMapTile(s32 x, s32 y);
s32 GetTileShadowVariant(s32 x, s32 y, s32 key);
s32 GetTileShadowVariantIgnoringBelow(s32 x, s32 y, s32 key);
s16 GetCurrentSelectableItem(void);
s32 GetTerrainPalette(s32 id);
s32 FindSelectableItemIndex(s32 item);

/* map/map_setup.c */
void DrawCursorCoordinates(void);
void ResetMatchState(void);
void InitMatchPlayersAndWeather(void);
void InitMapProperties(void);
void LoadTileTerrainTypes(void);
void InitMapRowOffsets(void);
void LoadMap(s32 mapNumber);
void LoadMapFromDesignSlot(s32 mapNumber);
void GetCaptureLimitBounds(u8 *lowestCaptureLimit, u8 *totalProperties);
void BuildPropertyLists(void);
u16 ReturnArgument_MapSetup(u16 value);

/* map/map_draw.c */
void DrawVisibleTerrain(void);
void CopySwayingTerrainTiles(u8 frame);
void CopyCyclingTerrainTiles(u8 frame);
void UpdateTerrainAnimation(void);
void UpdateUnitIdleAnimation(void);
void DrawUnitTiles(u16 *tiles, u8 unitType, u16 unitBase, u8 hasCargo, u8 hasCapture, u16 hp, u16 isDived,
                   u8 showHp);
void DrawUnitIcon(u16 *tiles, u16 x, u16 y, s32 unitType, s32 unitBase, s32 hasCargo, s32 hasCapture);
void ClearUnitTilesAtCell(u16 x, u16 y);
void DrawUnitAtCell(u16 x, u16 y);
void DrawVisibleUnits(void);
void ClearSupplyWarningAtCell(u16 x, u16 y);
void DrawSupplyWarningAtCell(u16 x, u16 y);
void DrawVisibleSupplyWarnings(void);
void DrawRangeOverlayCell(u16 x, u16 y);
void FlickerRangeOverlayTiles(void);
void InitRangeOverlayAnimation(struct Task *task);
void UpdateRangeOverlayAnimation(struct Task *task);
void RestorePalettesAfterRangeOverlay(void);
void ShowRangeOverlay(s32 unusedX, s32 unusedY, u16 color);
void HideRangeOverlay(void);

/* map/map_screen.c */
void InitMapScreen(void);
void ScrollMapWithHeldKeys(void);
void MoveCursorWithKeys(void);
void MoveCursorInMoveRange(void);
void UpdateCursorDriftOffset(void);
void UpdateMapBackgroundScroll(void);
void ScrollMapToCursor(void);
void DrawTerrainColumn(s32 tilemapX, s32 tilemapY, u16 mapX, u16 mapY);
void DrawTerrainRow(s32 tilemapX, s32 tilemapY, u16 mapX, u16 mapY);
void DrawUnitRow(s32 tilemapX, s32 tilemapY, u16 mapX, u16 mapY);
void DrawUnitColumn(s32 tilemapX, s32 tilemapY, u16 mapX, u16 mapY);
void DrawRangeOverlayRow(s32 tilemapX, s32 tilemapY, u16 mapX, u16 mapY);
void DrawRangeOverlayColumn(s32 tilemapX, s32 tilemapY, u16 mapX, u16 mapY);
void DrawMapLeftColumn(u16 tilemapX, u16 tilemapY, u16 mapX, u16 mapY);
void DrawMapRightColumn(u16 tilemapX, u16 tilemapY, u16 mapX, u16 mapY);
void DrawMapTopRow(u16 tilemapX, u16 tilemapY, u16 mapX, u16 mapY);
void DrawMapBottomRow(u16 tilemapX, u16 tilemapY, u16 mapX, u16 mapY);
void DrawScrolledMapEdges(void);
void GivePropertyToActivePlayer(s16 x, s16 y);
s16 SetPropertyTileOwner(s16 x, s16 y, u8 flags);
s16 ReplaceCityTile(s16 x, s16 y, u8 variant);
s16 ReplaceHqTileWithCity(s16 x, s16 y, u8 variant);
void RedrawMap(void);
void SaveCursorPosition(void);
void RestoreCursorPosition(void);
u8 CanActivePlayerBuildAt(s16 x, s16 y);

/* map/building_sprites.c */
void DrawBuildingSprite(u16 x, u16 y, void *sprite);
void DrawBuildingSprites(void);
void Unused_BuildingSprites1(void);
void QueueBuildingSprites(void);
void Unused_BuildingSprites2(void);
void AnimateBuildingSprites(void);
void PulseCoPowerArmyPalettes(void);

/* map/map_info.c */
void LoadPreviewMap(u16 mapNumber);
void FreePreviewMap(void);
void LoadMapPalettes(void);
s32 GetCurrentMapName(void);
u8 GetCurrentMapPlayerCount(void);
u8 GetMapPlayerCount(u16 mapNumber);
void *GetMapName(u16 mapNumber);

/* map/map_bubble.c */
void ShrinkMapBubble(void);
void CloseMapBubble(void);
void ShrinkTimedMapBubble(void);
void SetUpMapBubble(u8 x, u8 y, u16 spriteTask, s32 animation);
void ShowMapBubble(u8 x, u8 y);
void ShowTimedMapBubble(u8 x, u8 y);
u8 IsTimedMapBubbleActive(void);

/* map/map_scroll.c */
void InitMapScroll(struct Task *task);
void UpdateMapScroll(struct Task *task);
void ScrollMapToCell(s16 column, s16 row);

/* map/map_overview.c */
void StartMapOverview(void);
void InitMapOverview(struct Task *task);
void DarkenMapForOverview(struct Task *task);
void UpdateMapOverview(void);
void CloseMapOverview(struct Task *task);
void BrightenMapAfterOverview(struct Task *task);
void FinishMapOverview(struct Task *task);

/* map/map_input.c */
s32 IsMapCursorSettled(void);
void Unused_MapInput(void);
void UpdateMapInput(void);
void ResetBlendAndWindows(void);
void UpdateFreeCursor(void);
void UpdateMoveDestinationChoice(void);
void UpdateUnitDeletionChoice(void);
void UpdateAttackRangeDisplay(void);
void FillBg1WithMapPreview(void);
void FillBg0WithMapPreview(void);
void OpenMapOverview(void);
void UpdateMapScrollOnly(void);
void UpdateTranslucentLayerView(void);
void StartTranslucentLayerView(void);
s32 ShowAttackRangeAt(s16 x, s16 y);
void SelectMapCell(s16 x, s16 y);
void ConfirmMoveDestination(s16 x, s16 y);
void OpenActionMenuAtDestination(void);
void CheckUnitActionResult(void);
void FinishBlockedMove(void);
bool8 CanSelectedUnitMoveTo(s16 x, s16 y);
u8 StopMovePathAtEnemy(s32 x, s32 y, s8 *directions, s8 endDirection);

/* map/weather.c */
void LoadWeatherGraphics(s32 weatherArg);
void ApplyWeatherFromTask(struct Task *task);
void PlayWeatherSoundFromTask(struct Task *task);
bool8 AdvanceWeatherTurnCount(void);
void ResetWeatherTurnCounts(void);
void ResetWeatherTurnCountsIfChanged(u8 weather);
void StartWeatherChange(u8 weather);
s32 ChooseNextWeather(void);
void StartNextWeather(void);
void InitSnowflakes(void);
void UpdateSnowflakes(void);
void InitRaindrops(void);
void UpdateRaindrops(void);
void InitWeather(void);
void InitWeatherParticles(void);
void UpdateWeatherParticles(void);
void SetWeatherModeRandom(void);
void SetWeatherModeFixed(void);
void SetWeatherModeNone(void);

/* map/map_start.c */
void StartDefaultMapIntro(void);
void SetUpMapPlayersAndIntro(void);
void SetUpMatchAndMapScreen(void);

/* map/map_preview.c */
void ClearSelectedMapPreview(void);
void Unused_MapPreview(void);
void UpdateMapPreviewUnitBlink(struct Task *task);
void StartMapPreviewUnitBlink(s32 tileBuffer);
void StopMapPreviewUnitBlink(void);
void ShowCurrentMapPreview(s32 tileBuffer, s32 bg, s32 arg2, s32 arg3, s32 arg4);
void StopCurrentMapPreview(void);
void DrawCurrentMapPreview(s32 tiles, u32 bg, s32 column, s32 row, u32 palette);
void DrawLoadedMapPreview(s32 tiles, u32 bg, s32 column, s32 row, u32 palette);
void StartMapPreviewPaletteAnimation(s32 palette);
void StopMapPreviewPaletteAnimation(void);
void AnimateMapPreviewPalette(void);
void DrawCurrentMapPreviewTiles(void *tileBuffer);
void DrawSelectedMapPreviewTiles(u8 *tileBuffer);
void FillMapPreviewTilemap(u16 *tilemap, s32 tileNumber);
void DrawMapPreviewUnits(u16 *tileBuffer);
void SetPreviewMap(s32 address);
void DrawSelectedMapPreviewTilemap(void);
void CountPreviewMapProperties(void);
void DrawSelectedMapPreview(struct Task *task);
void StartSelectedMapPreview(u16 mapNumber);

#endif /* MAP_H */
