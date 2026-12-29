/*
 * Map preview: displays the current map or a selected map in the side panel, with its palette,
 * tilemap, unit markers and property counts.
 */

#include "system.h"
#include "map.h"
#include "menu.h"
#include "editor.h"
#include "save.h"
#include "title.h"

#define MAP_PREVIEW_BLINK_PERIOD 64

extern s32 gBgTilemapBuffers[];
extern u16 gCurrentMapPreviewColumnOffsets[];
extern u16 gCurrentMapPreviewRowOffsets[];
extern u16 gMapPreviewBlankPicture[];
extern u16 gMapPreviewBlinkColors[];
extern u16 gMapPreviewColumnOffsets[];
extern s32 gMapPreviewPaletteNumber;
extern u16 gMapPreviewPictureOffsets[];
extern u16 gMapPreviewRowOffsets[];
extern u16 gMapPreviewTerrainPictures[];
extern u8 gMapPreviewUnitBlinkTaskScript[];
extern u16 gMapPreviewUnitMask[];
extern u8 gSelectedMapPreviewTaskScript[];

/* Preview map header: size and tiles, as used by the map preview tasks. */
struct MapBuffer
{
    u16 width;
    u16 height;
    u16 tiles[1];
};

/* Frames of the 64-frame cycle in which the units of the preview blink. */
#define MAP_PREVIEW_SHOW_UNITS_FRAME 20
#define MAP_PREVIEW_HIDE_UNITS_FRAME 62

#define MAP_PREVIEW_MAX_CELLS          32    /* the preview shows at most 32 x 32 cells */
#define MAP_PREVIEW_PIXELS_PER_CELL    4     /* a map cell takes 4 x 4 pixels on the preview */
#define MAP_PREVIEW_TILES_PER_ROW      16    /* preview tiles that cover one row of up to 32 cells */
#define MAP_PREVIEW_BLANK_TILE         0x174 /* tile number of a cell outside the map */
#define MAP_PREVIEW_FIRST_TILE         0x175 /* first tile number of the preview picture */
#define MAP_PREVIEW_UNIT_MARKER_OFFSET 0x12  /* picture offsets of the unit markers, after the terrain */
#define MAP_PREVIEW_BUFFER_SIZE        (4 + 0x508 * 2)    /* width, height and one tile per cell of a map */
#define MAP_PREVIEW_TILES_VRAM         ((u8 *)0x06002EA0) /* where the preview tiles are drawn */

#define PALETTE_SIZE        0x20  /* bytes of one 16-colour palette */
#define COLOR_SIZE          2     /* bytes of one colour */
#define PALETTE_BLINK_COLOR 14    /* colour of the preview palette that blinks */
#define PALETTE_BLINK_MASK  0x3C  /* frame bits that choose the blinking colour */
#define TILE_PALETTE_SHIFT  12    /* bit position of the palette number in a tile number */
#define TILEMAP_SCREEN_SIZE 0x400 /* entries of one screen of the background tilemap */
#define TILEMAP_ROW_SIZE    0x40  /* bytes of one row of the background tilemap */

/* Window 0 rectangle of the panel on the right that shows the preview of a selected map, in pixels. */
#define MAP_PREVIEW_WINDOW_LEFT 0x5D

/* Background scroll offsets that centre the preview of a selected map in that panel. */
#define MAP_PREVIEW_SCROLL_X_OFFSET 0xA8
#define MAP_PREVIEW_SCROLL_Y_OFFSET 0x60

/*
 * First step of the selected map preview script: clears the background 1 tilemap, which holds the
 * preview, and requests its update.
 */
void ClearSelectedMapPreview(void)
{
    ClearBg1TilemapBuffer();
    RequestBg1TilemapUpdate();
}

/* Does nothing and has no known caller. */
void Unused_MapPreview(void)
{
}

/*
 * Task that makes the units on the preview of the current map blink: they are drawn at frame 20 of
 * a 64-frame cycle and hidden again at frames 62 and 63.
 */
void UpdateMapPreviewUnitBlink(struct Task *task)
{
    u16 frame = task->work.mapPreviewUnitBlink.frameCounter;

    task->work.mapPreviewUnitBlink.frameCounter = frame + 1;
    switch (frame & (MAP_PREVIEW_BLINK_PERIOD - 1))
    {
    case MAP_PREVIEW_SHOW_UNITS_FRAME:
        DrawMapPreviewUnits(task->data);
        return;
    case MAP_PREVIEW_HIDE_UNITS_FRAME:
        DrawMapPreviewPass1(task->data);
        return;
    case MAP_PREVIEW_HIDE_UNITS_FRAME + 1:
        DrawMapPreviewPass2(task->data);
        return;
    }
}

/*
 * Starts the task that makes units blink on the map preview; the argument is the address of the
 * preview tiles.
 */
void StartMapPreviewUnitBlink(s32 tileBuffer)
{
    struct Task *task = CreateTask(gMapPreviewUnitBlinkTaskScript, 0);

    task->data = (void *)tileBuffer;
}

/* Stops the task that makes units blink on the map preview. */
void StopMapPreviewUnitBlink(void)
{
    EndTaskByScript((s32)gMapPreviewUnitBlinkTaskScript);
}

/*
 * Draws the preview of the current map and starts its palette and unit animations; arguments are
 * tile address, background, column, row and palette number.
 */
void ShowCurrentMapPreview(s32 tileBuffer, s32 bg, s32 arg2, s32 arg3, s32 arg4)
{
    AddFrameCallback((s32)AnimateMapPreviewPalette);
    StartMapPreviewUnitBlink(tileBuffer);
    DrawCurrentMapPreview(tileBuffer, bg, arg2, arg3, arg4);
}

/* Stops the palette animation and the unit blinking of the current map preview. */
void StopCurrentMapPreview(void)
{
    RemoveFrameCallback((s32)AnimateMapPreviewPalette);
    StopMapPreviewUnitBlink();
}

/*
 * Draws the preview of the current map: loads the palette in the given palette bank, builds the
 * preview tiles and writes them into the tilemap of the background at the given cell.
 */
void DrawCurrentMapPreview(s32 tiles, u32 bg, s32 column, s32 row, u32 palette)
{
    gMapPreviewPaletteNumber = palette;
    LoadPalette(&gMapPreviewPalette, (u16)(palette * PALETTE_SIZE), PALETTE_SIZE);
    DrawCurrentMapPreviewTiles((void *)tiles);
    FillMapPreviewTilemap((u16 *)((gBgTilemapBuffers[bg] + (row * TILEMAP_ROW_SIZE)) + (column * 2)),
                          palette << TILE_PALETTE_SHIFT);
    RequestBgTilemapUpdate(bg);
}

/*
 * Draws the preview of the map already set as preview map: loads the palette in the given palette
 * bank, copies its tiles and writes them into the tilemap of the background at the given cell.
 */
void DrawLoadedMapPreview(s32 tiles, u32 bg, s32 column, s32 row, u32 palette)
{
    gMapPreviewPaletteNumber = palette;
    LoadPalette(&gMapPreviewPalette, (u16)(palette * PALETTE_SIZE), PALETTE_SIZE);
    DrawMapPreviewPass1((void *)tiles);
    DrawMapPreviewPass2((void *)tiles);
    FillMapPreviewTilemap((u16 *)((gBgTilemapBuffers[bg] + (row * TILEMAP_ROW_SIZE)) + (column * 2)),
                          palette << TILE_PALETTE_SHIFT);
    RequestBgTilemapUpdate(bg);
}

/*
 * Loads the preview palette in the given palette bank, starts its colour animation and gives each
 * player its default army colour.
 */
void StartMapPreviewPaletteAnimation(s32 palette)
{
    gMapPreviewPaletteNumber = palette;
    LoadPalette(&gMapPreviewPalette, (u16)(palette * PALETTE_SIZE), PALETTE_SIZE);
    AddFrameCallback((s32)AnimateMapPreviewPalette);
    ResetPlayerArmyColors();
}

/* Stops the colour animation of the map preview palette. */
void StopMapPreviewPaletteAnimation(void)
{
    RemoveFrameCallback((s32)AnimateMapPreviewPalette);
}

/*
 * Frame callback that writes one of 16 colours into colour 14 of the preview palette, changing
 * colour every 4 frames.
 */
void AnimateMapPreviewPalette(void)
{
    LoadPaletteImmediately(
        (s32)(((u32)(gFrameCounter & PALETTE_BLINK_MASK) >> 1) + (u8 *)gMapPreviewBlinkColors),
        (u16)((gMapPreviewPaletteNumber * PALETTE_SIZE) + (PALETTE_BLINK_COLOR * COLOR_SIZE)), COLOR_SIZE);
}

/*
 * Copies the size and tiles of the current map to a temporary preview map, draws the preview tiles
 * at tileBuffer, centres background 0 on the preview and frees the buffer.
 */
void DrawCurrentMapPreviewTiles(void *tileBuffer)
{
    s32 i;
    s32 j;

    SetPreviewMap((s32)AllocateMemory(0xA14));

    ((struct MapBuffer *)gPreviewMap)->width = gMap->width;
    ((struct MapBuffer *)gPreviewMap)->height = gMap->height;

    for (i = 0; i < gMap->height; i++)
    {
        for (j = 0; j < gMap->width; j++)
        {
            ((struct MapBuffer *)gPreviewMap)->tiles[gMap->rowOffsets[i] + j] =
                gMap->tiles[gMap->rowOffsets[i] + j];
        }
    }

    DrawMapPreviewPass1(tileBuffer);
    DrawMapPreviewPass2(tileBuffer);

    gBg0ScrollX = (((struct MapBuffer *)gPreviewMap)->width * 4 - 0xF0) >> 1;
    gBg0ScrollY = (((struct MapBuffer *)gPreviewMap)->height * 4 - 0xA0) >> 1;

    FreeMemory((s32)gPreviewMap);
}

/*
 * Draws the preview map at tileBuffer with 4 by 4 pixels per cell, at most 32 by 32 cells, and
 * counts its properties of four kinds in the map list data.
 */
void DrawSelectedMapPreviewTiles(u8 *tileBuffer)
{
    u32 rowOffset;
    u32 columns;
    u32 rows;
    u16 x;
    u16 y;
    u8 terrainCell;
    u8 owner;
    u32 tileByteOffset;
    u16 *source;
    u16 *destination;

    rowOffset = 0;
    gMapList.propertyCounts[3] = 0;
    gMapList.propertyCounts[2] = 0;
    gMapList.propertyCounts[0] = 0;
    gMapList.propertyCounts[1] = 0;

    columns = gPreviewMap->contents.designMap.width;
    rows = gPreviewMap->contents.designMap.height;
    if (columns > MAP_PREVIEW_MAX_CELLS)
    {
        columns = MAP_PREVIEW_MAX_CELLS;
    }
    if ((u16)rows > MAP_PREVIEW_MAX_CELLS)
    {
        rows = MAP_PREVIEW_MAX_CELLS;
    }
    rowOffset = (gPreviewMap->contents.designMap.width - columns) >> 1;
    if (columns & 1)
    {
        columns++;
    }
    if (rows & 1)
    {
        rows++;
    }

    for (y = 0; y < rows; y++)
    {
        for (x = 0; x < columns; x++)
        {
            if (!(x < gPreviewMap->contents.designMap.width && y < gPreviewMap->contents.designMap.height))
            {
                source = gMapPreviewBlankPicture;
            }
            else
            {
                tileByteOffset = (rowOffset + x) * 2;
                terrainCell = gTileTerrainTypes[*(u16 *)((u8 *)gPreviewMap + tileByteOffset + 4)];
                owner = terrainCell >> 5;
                switch ((u32)(terrainCell & 0x1f))
                {
                case TERRAIN_BASE:
                    gMapList.propertyCounts[1]++;
                    break;
                case TERRAIN_CITY:
                    gMapList.propertyCounts[0]++;
                    break;
                case TERRAIN_AIRPORT:
                    gMapList.propertyCounts[2]++;
                    break;
                case TERRAIN_PORT:
                    gMapList.propertyCounts[3]++;
                    break;
                }
                source =
                    &gMapPreviewTiles[gMapPreviewColumnOffsets[gMapPreviewTerrainPictures[terrainCell & 0x1f]
                                                               + owner]];
            }
            destination =
                (u16 *)(tileBuffer + gMapPreviewColumnOffsets[x] * 2 + gMapPreviewRowOffsets[y] * 2);
            destination[0] = source[0];
            destination[2] = source[2];
            destination[4] = source[4];
            destination[6] = source[6];
        }
        rowOffset += gPreviewMap->contents.designMap.width;
    }
}

/*
 * Writes consecutive tile numbers into the tilemap at tilemap, starting at tileNumber (palette
 * bits included), over the preview map rounded up to whole tiles.
 */
void FillMapPreviewTilemap(u16 *tilemap, s32 tileNumber)
{
    s32 i;
    s32 j;
    s32 tileIndex;
    s32 columns;
    s32 rows;

    columns = (gPreviewMap->contents.designMap.width + 1) & ~1;
    rows = (gPreviewMap->contents.designMap.height + 1) & ~1;
    tileIndex = 0;
    /* a map row of cells is half a tile row high, so two map rows make one tilemap row */
    for (i = 0; i < rows * 8; i += MAP_PREVIEW_TILES_PER_ROW)
    {
        for (j = 0; j < (columns >> 1); j++)
        {
            tilemap[i * 2 + j] = tileNumber + tileIndex;
            tileIndex++;
        }
    }
}

/*
 * Draws a small marker in the army colour of its owner over each unit of the current map, on the
 * preview tiles at tileBuffer.
 */
void DrawMapPreviewUnits(u16 *tileBuffer)
{
    s32 y;
    s32 x;
    u8 unit;
    s32 player;
    s32 picture;
    u16 *destination;
    u16 *source;
    u16 maskedTile0;
    u16 maskedTile1;
    u16 maskedTile2;
    u16 maskedTile3;

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            unit = gMap->units[gMap->rowOffsets[y] + x];
            if (unit != 0)
            {
                player = (unit >> 6) + 1;
                picture = gPlayerArmyColors[player] + MAP_PREVIEW_UNIT_MARKER_OFFSET;
                source = &gMapPreviewTiles[gMapPreviewPictureOffsets[picture]];
                destination =
                    tileBuffer + gCurrentMapPreviewColumnOffsets[x] + gCurrentMapPreviewRowOffsets[y];
                maskedTile0 = gMapPreviewUnitMask[0] & destination[0];
                destination[0] = maskedTile0;
                maskedTile1 = gMapPreviewUnitMask[1] & destination[2];
                destination[2] = maskedTile1;
                maskedTile2 = gMapPreviewUnitMask[2] & destination[4];
                destination[4] = maskedTile2;
                maskedTile3 = gMapPreviewUnitMask[3] & destination[6];
                destination[6] = maskedTile3;
                destination[0] = maskedTile0 | source[0];
                destination[2] = maskedTile1 | source[2];
                destination[4] = maskedTile2 | source[4];
                destination[6] = maskedTile3 | source[6];
            }
        }
    }
}

/* Sets the pointer to the map data (width, height, tiles) used for the map preview. */
void SetPreviewMap(s32 address)
{
    gPreviewMap = (struct SaveBuffer *)address;
}

/*
 * Fills the background 1 tilemap with the blank tile, then places the preview tiles of the selected
 * map in it, at most 32 by 32 cells, and requests its update.
 */
void DrawSelectedMapPreviewTilemap(void)
{
    u16 i;
    u16 j;
    u8 columns;
    u8 rows;

    for (i = 0; i < TILEMAP_SCREEN_SIZE; i++)
    {
        gBg1TilemapBuffer[i] = MAP_PREVIEW_BLANK_TILE;
    }

    columns = *(u8 *)gPreviewMap;
    rows = (u8) * (u16 *)((u8 *)gPreviewMap + 2);
    if ((u32)(u16) * (s32 *)gPreviewMap > MAP_PREVIEW_MAX_CELLS)
    {
        columns = MAP_PREVIEW_MAX_CELLS;
    }
    if ((u32) * (u16 *)((u8 *)gPreviewMap + 2) > MAP_PREVIEW_MAX_CELLS)
    {
        rows = MAP_PREVIEW_MAX_CELLS;
    }

    for (i = 0; i < ((columns + 1) >> 1); i++)
    {
        for (j = 0; j < (((rows + 1) >> 1) * MAP_PREVIEW_TILES_PER_ROW); j += MAP_PREVIEW_TILES_PER_ROW)
        {
            gBg1TilemapBuffer[j * 2 + i] = i + (j + MAP_PREVIEW_FIRST_TILE) + (1 << TILE_PALETTE_SHIFT);
        }
    }
    RequestBg1TilemapUpdate();
}

/*
 * Unused: counts the cells of terrain types 6, 14, 10 and 11 on the preview map, probably the four
 * kinds of properties, and stores the totals in the map list data.
 */
void CountPreviewMapProperties(void)
{
    u16 rowStart;
    s32 tileOffset;
    u8 y;
    u8 x;

    rowStart = 0;
    gMapList.propertyCounts[1] = 0;
    gMapList.propertyCounts[0] = 0;
    gMapList.propertyCounts[2] = 0;
    gMapList.propertyCounts[3] = 0;
    for (y = 0; y < gPreviewMap->contents.designMap.height; y++)
    {
        for (x = 0; x < gPreviewMap->contents.designMap.width; x++)
        {
            tileOffset = (rowStart + x) * 2;
            switch (TERRAIN_TYPE(gTileTerrainTypes[*(u16 *)((u8 *)gPreviewMap + tileOffset + 4)]))
            {
            case TERRAIN_BASE:
                gMapList.propertyCounts[1]++;
                break;
            case TERRAIN_CITY:
                gMapList.propertyCounts[0]++;
                break;
            case TERRAIN_AIRPORT:
                gMapList.propertyCounts[2]++;
                break;
            case TERRAIN_PORT:
                gMapList.propertyCounts[3]++;
                break;
            }
        }
        rowStart += gPreviewMap->contents.designMap.width;
    }
}

/*
 * Task step that loads the map numbered in the task, draws its preview on background 1, centres it
 * in the panel and sets window 0 around the panel.
 */
void DrawSelectedMapPreview(struct Task *task)
{
    LoadPreviewMap(task->work.selectedMapPreview.mapNumber);
    DrawSelectedMapPreviewTiles(MAP_PREVIEW_TILES_VRAM);
    DrawSelectedMapPreviewTilemap();
    gBg1ScrollX = gPreviewMap->contents.designMap.width * 2 - MAP_PREVIEW_SCROLL_X_OFFSET;
    gBg1ScrollY = gPreviewMap->contents.designMap.height * 2 - MAP_PREVIEW_SCROLL_Y_OFFSET;
    gWindow0Left = MAP_PREVIEW_WINDOW_LEFT;
    gWindow0Right = SCREEN_WIDTH;
    gWindow0Top = 0;
    gWindow0Bottom = SCREEN_HEIGHT;
    FreePreviewMap();
}

/* Starts the task script that clears the old preview and draws the preview of map number mapNumber. */
void StartSelectedMapPreview(u16 mapNumber)
{
    struct Task *task = CreateTask(gSelectedMapPreviewTaskScript, 0);

    task->work.selectedMapPreview.mapNumber = mapNumber;
}
