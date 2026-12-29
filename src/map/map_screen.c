/*
 * Map screen: setup, map scrolling and cursor movement, drawing of the map layers and edges,
 * property tile ownership and saving or restoring the cursor position.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "menu.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"
#include "title.h"
#include "sound.h"

#define SOUND_CURSOR_MOVE 0x6A

/* Sizes in bytes of the graphics copied to video memory. */
#define PALETTE_BYTES    0x20
#define BG_TILEMAP_BYTES 0x800
#define VRAM_TILE_BYTES  0x20

/*
 * The background tilemap is 32 tiles wide and 32 tiles high, 2 bytes per tile. A map cell covers
 * two tiles each way, so a map cell row is two tilemap rows.
 */
#define BG_TILEMAP_STRIDE       32
#define MAP_CELL_TILEMAP_STRIDE (2 * BG_TILEMAP_STRIDE)
#define BG_TILEMAP_ROW_MASK     (BG_TILEMAP_STRIDE - 1)

/* Palette bank of a background tile; the cells hidden by fog are drawn darker. */
#define BG_TILE_PALETTE_HIDDEN 0x4000

/* Map cells drawn at once for the part of the screen that scrolling uncovers. */
#define MAP_DRAW_WIDTH_CELLS      16
#define MAP_DRAW_HEIGHT_CELLS     11
#define MAP_DRAW_WIDTH_LAST_CELL  (MAP_DRAW_WIDTH_CELLS - 1)
#define MAP_DRAW_HEIGHT_LAST_CELL (MAP_DRAW_HEIGHT_CELLS - 1)

/* Full map cells visible on the screen: 240 / 16 by 160 / 16. */
#define MAP_SCREEN_WIDTH_CELLS  15
#define MAP_SCREEN_HEIGHT_CELLS 10

#define MAP_CELL_PIXELS      16
#define MAP_CELL_SHIFT       4
#define MAP_CELL_PIXELS_MASK (MAP_CELL_PIXELS - 1)

/* Scroll positions are shifted to the high half of a 32-bit value to sign-extend them. */
#define SCROLL_FIXED_SHIFT 16
#define SCROLL_CELL_SHIFT  20

#define PACKED_COORDINATE_SHIFT 16

/* Palette slots of the map screen: armies from player 1, buildings from player 0. */
#define ARMY_PALETTE_SLOT(player)     (0x160 + (player) * PALETTE_BYTES)
#define BUILDING_PALETTE_SLOT(player) (0x300 + (player) * PALETTE_BYTES)
#define MAP_ICON_PALETTE_SLOT         0x140
#define UNIT_EXPLOSION_PALETTE_SLOT   0x2A0

/* The direction keys are bits 4 to 7 of the key mask; index 0 means no direction. */
#define DIRECTION_INDEX(keys) ((((u16)(keys)) >> 4) & 0xF)

enum
{
    SCROLL_RIGHT = 0x1,
    SCROLL_LEFT = 0x2,
    SCROLL_UP = 0x4,
    SCROLL_DOWN = 0x8,
    SCROLL_HORIZONTAL = SCROLL_RIGHT | SCROLL_LEFT,
    SCROLL_VERTICAL = SCROLL_UP | SCROLL_DOWN,
    SCROLL_ANY = SCROLL_HORIZONTAL | SCROLL_VERTICAL
};

/*
 * The property tile table holds one group of 10 tiles per kind of building: 5 owners, two halves
 * each; the groups are 10 apart and the list ends with PROPERTY_TILE_END.
 */
#define PROPERTY_TILE_END   0xFFFF
#define PROPERTY_TILE_GROUP 10
#define PROPERTY_GROUP_CITY 0
#define PROPERTY_GROUP_HQ   40
/* Owner bits of a terrain cell (0x20, 0x40...) turned into the offset of the owner's two halves. */
#define OWNER_TILE_OFFSET(owner) ((owner) >> 4)

extern u8 gMapScreenGraphics1;
extern u8 gMapTerrainGraphics;
extern u8 gUnitHpDigitTiles;
extern u8 gDigitTiles;
extern u8 gRangeOverlayTiles;
extern u8 gMapScreenGraphics2;
extern u16 gMapTileLayouts[][4];
extern u16 gPropertyTiles[];
extern struct CursorDrift gCursorDriftOffset;

/*
 * Sets up the map screen: backgrounds, scroll, tiles, army and building palettes, moving units,
 * weather, cursor and window graphics.
 */
void InitMapScreen(void)
{
    ClearFrameCallbacks();
    BlackOutScreen();
    SetupBackgrounds(&gDefaultBackgroundSetup);
    UpdateMapBackgroundScroll();
    CommitDisplayRegisters();
    Decompress(&gMapScreenGraphics1, (s32)&gSaveImage);
    Decompress(&gMapScreenGraphics2, (s32)(&gSaveImage + 0x8000));
    ((void (*)(s32))LoadMapCharactersStub)(0);
    CopyMemory((s32)&gRangeOverlayTiles, 0x06002E00, 5 * VRAM_TILE_BYTES);
    CopyMemory((s32)&gUnitIdleTiles1, 0x06003EC0, 96 * VRAM_TILE_BYTES);
    CopyMemory((s32)&gUnitHpDigitTiles, 0x06004BE0, 16 * VRAM_TILE_BYTES);
    Decompress(&gMapTerrainGraphics, 0x06008000);
    CopyMemory((s32)&gDigitTiles, 0x0600E440, 12 * VRAM_TILE_BYTES);
    CopyMemory((s32)&gRangeOverlayTiles + 5 * VRAM_TILE_BYTES, 0x0600E580, VRAM_TILE_BYTES);
    CopyMemory((s32)&gBg0TilemapBuffer, 0x06007000, BG_TILEMAP_BYTES);
    CopyMemory((s32)&gBg1TilemapBuffer, 0x0600F000, BG_TILEMAP_BYTES);
    CopyMemory((s32)&gBg2TilemapBuffer, 0x06007800, BG_TILEMAP_BYTES);

    LoadPalette((u16 *)(((gPlayers[1].army - 1) * PALETTE_BYTES) + (s32)&gArmyPalettes), ARMY_PALETTE_SLOT(1),
                PALETTE_BYTES);
    LoadPalette((u16 *)(((gPlayers[2].army - 1) * PALETTE_BYTES) + (s32)&gArmyPalettes), ARMY_PALETTE_SLOT(2),
                PALETTE_BYTES);
    LoadPalette((u16 *)(((gPlayers[3].army - 1) * PALETTE_BYTES) + (s32)&gArmyPalettes), ARMY_PALETTE_SLOT(3),
                PALETTE_BYTES);
    LoadPalette((u16 *)(((gPlayers[4].army - 1) * PALETTE_BYTES) + (s32)&gArmyPalettes), ARMY_PALETTE_SLOT(4),
                PALETTE_BYTES);

    LoadPalette((u16 *)((gPlayers[0].army * PALETTE_BYTES) + (s32)&gBuildingPalettes),
                BUILDING_PALETTE_SLOT(0), PALETTE_BYTES);
    LoadPalette((u16 *)((gPlayers[1].army * PALETTE_BYTES) + (s32)&gBuildingPalettes),
                BUILDING_PALETTE_SLOT(1), PALETTE_BYTES);
    LoadPalette((u16 *)((gPlayers[2].army * PALETTE_BYTES) + (s32)&gBuildingPalettes),
                BUILDING_PALETTE_SLOT(2), PALETTE_BYTES);
    LoadPalette((u16 *)((gPlayers[3].army * PALETTE_BYTES) + (s32)&gBuildingPalettes),
                BUILDING_PALETTE_SLOT(3), PALETTE_BYTES);
    LoadPalette((u16 *)((gPlayers[4].army * PALETTE_BYTES) + (s32)&gBuildingPalettes),
                BUILDING_PALETTE_SLOT(4), PALETTE_BYTES);
    LoadPalette((u16 *)((s32)&gBuildingPalettes + 6 * PALETTE_BYTES), BUILDING_PALETTE_SLOT(5),
                PALETTE_BYTES);

    LoadMenuIconTiles();
    LoadPalette((u16 *)&gMapIconPalette, MAP_ICON_PALETTE_SLOT, PALETTE_BYTES);
    CopyMemory((s32)&gDebugFontTiles, 0x06017800, 64 * VRAM_TILE_BYTES);
    CopyMemory((s32)&gNameLabelTiles2, 0x06012380, 11 * VRAM_TILE_BYTES);
    CopyMemory((s32)&gCoFaceGraphics, 0x06010000, 54 * VRAM_TILE_BYTES);
    LoadPalette((u16 *)&gMapSpritePalette2, 0x240, PALETTE_BYTES);
    LoadPalette((u16 *)&gUnitExplosionPalette, UNIT_EXPLOSION_PALETTE_SLOT, PALETTE_BYTES);
    LoadNumberSpriteTiles(0x127);
    RedrawMap();
    HideRangeOverlay();
    CopyMemory((s32)&gBg3TilemapBuffer, 0x0600F800, BG_TILEMAP_BYTES);
    InitMovingUnits();
    LoadDebugFont();
    InitWeatherParticles();
    LoadWeatherGraphics(gGameState.weather);
    LoadCursorGraphics();
    LoadWindowGraphics(gActivePlayer);
    LoadPlayerArmyPalette(gActivePlayer);
}

/*
 * While a direction is held, moves the cursor to that side of the screen and one cell further, so
 * that the map scrolls at once.
 */
void ScrollMapWithHeldKeys(void)
{
    s32 direction;
    s32 nextX;
    s32 nextY;

    if (gMap->scrollState & SCROLL_ANY)
        return;

    direction = DIRECTION_INDEX(gKeyState->held);

    if (gDirectionKeyOffsets[direction][0] < 0)
        gCursorPosition.value.cell.x = ((s16)gMap->scrollX >> 4) + 2;
    if (gDirectionKeyOffsets[direction][0] > 0)
        gCursorPosition.value.cell.x = ((s16)gMap->scrollX >> 4) + 0xC;
    if (gDirectionKeyOffsets[direction][1] < 0)
        gCursorPosition.value.cell.y = ((s16)gMap->scrollY >> 4) + 2;
    if (gDirectionKeyOffsets[direction][1] > 0)
        gCursorPosition.value.cell.y = ((s16)gMap->scrollY >> 4) + 7;

    nextX = gCursorPosition.value.cell.x + gDirectionKeyOffsets[direction][0];
    if (nextX >= 0 && nextX < gMap->width)
    {
        gCursorDriftTarget.x += gDirectionKeyOffsets[direction][0] * 4;
        gCursorPosition.value.cell.x = nextX;
    }

    nextY = gCursorPosition.value.cell.y + gDirectionKeyOffsets[direction][1];
    if (nextY >= 0 && nextY < gMap->height)
    {
        gCursorDriftTarget.y += gDirectionKeyOffsets[direction][1] * 4;
        gCursorPosition.value.cell.y = nextY;
    }
}

/*
 * Moves the cursor one cell in the direction pressed, within the map limits, with a sound; does
 * nothing while the map scrolls.
 */
void MoveCursorWithKeys(void)
{
    s32 direction;
    s32 position;

    if (gMap->scrollState & SCROLL_ANY)
        return;

    direction = DIRECTION_INDEX(gKeyState->repeated);

    position = gCursorPosition.value.cell.x + gDirectionKeyOffsets[direction][0];
    if (position >= 0 && position < gMap->width)
    {
        gCursorDriftTarget.x += gDirectionKeyOffsets[direction][0] * 4;
        gCursorPosition.value.cell.x = position;
        if (gDirectionKeyOffsets[direction][0] != 0)
            PlaySoundEffect(SOUND_CURSOR_MOVE);
    }

    position = gCursorPosition.value.cell.y + gDirectionKeyOffsets[direction][1];
    if (position >= 0 && position < gMap->height)
    {
        gCursorDriftTarget.y += gDirectionKeyOffsets[direction][1] * 4;
        gCursorPosition.value.cell.y = position;
        if (gDirectionKeyOffsets[direction][1] != 0)
            PlaySoundEffect(SOUND_CURSOR_MOVE);
    }
}

/*
 * Moves the cursor with the direction keys, but stops at the edge of the movement range until the
 * key is pressed again.
 */
void MoveCursorInMoveRange(void)
{
    u32 repeatedKeys;
    u32 nextXShifted;
    u32 nextYShifted;
    u32 nextPosition; /* next x in the low half, next y in the high half */
    s32 direction;
    s32 position;

    if (gMap->scrollState & SCROLL_ANY)
        return;

    repeatedKeys = gKeyState->repeated;
    direction = DIRECTION_INDEX(repeatedKeys);

    nextXShifted = (u16)(gCursorPosition.value.cell.x + gDirectionKeyOffsets[direction][0])
                   << PACKED_COORDINATE_SHIFT;
    nextYShifted = (u16)(gCursorPosition.value.cell.y + gDirectionKeyOffsets[direction][1])
                   << PACKED_COORDINATE_SHIFT;
    nextPosition = (nextXShifted >> PACKED_COORDINATE_SHIFT) | nextYShifted;

    if (gMap->rangeMap[gMap->rowOffsets[gCursorPosition.value.cell.y] + gCursorPosition.value.cell.x] > 0)
    {
        if (gMap->rangeMap[gMap->rowOffsets[nextPosition >> PACKED_COORDINATE_SHIFT] + (u16)nextPosition]
            > 0x78u)
        {
            if ((u16)repeatedKeys != gKeyState->pressed)
                return;
        }
    }

    position = gCursorPosition.value.cell.x + gDirectionKeyOffsets[direction][0];
    if (position >= 0 && position < gMap->width)
    {
        gCursorDriftTarget.x += gDirectionKeyOffsets[direction][0] * 4;
        gCursorPosition.value.cell.x = position;
        if (gDirectionKeyOffsets[direction][0] != 0)
            PlaySoundEffect(SOUND_CURSOR_MOVE);
    }

    position = gCursorPosition.value.cell.y + gDirectionKeyOffsets[direction][1];
    if (position >= 0 && position < gMap->height)
    {
        gCursorDriftTarget.y += gDirectionKeyOffsets[direction][1] * 4;
        gCursorPosition.value.cell.y = position;
        if (gDirectionKeyOffsets[direction][1] != 0)
            PlaySoundEffect(SOUND_CURSOR_MOVE);
    }
}

/*
 * Moves a pair of x, y values one unit per frame toward the target that changes by 4 at each
 * cursor move; no other function uses the result.
 */
void UpdateCursorDriftOffset(void)
{
    if (gCursorDriftOffset.x < gCursorDriftTarget.x)
        gCursorDriftOffset.x++;
    if (gCursorDriftOffset.x > gCursorDriftTarget.x)
        gCursorDriftOffset.x--;
    if (gCursorDriftOffset.y < gCursorDriftTarget.y)
        gCursorDriftOffset.y++;
    if (gCursorDriftOffset.y > gCursorDriftTarget.y)
        gCursorDriftOffset.y--;
}

/*
 * Computes the scroll of backgrounds 1 to 3 from the map scroll position, and of background 0 too
 * while the range highlight is shown.
 */
void UpdateMapBackgroundScroll(void)
{
    if (FindTaskByScript(&gRangeOverlayTaskScript) != NO_TASK)
    {
        gBg0ScrollX = gMap->scrollX - gMap->scrollCellX * MAP_CELL_PIXELS;
        gBg0ScrollY = gMap->scrollY - gMap->scrollCellY * MAP_CELL_PIXELS;
    }
    gBg1ScrollX = gMap->scrollX - gMap->scrollCellX * MAP_CELL_PIXELS;
    gBg1ScrollY = gMap->scrollY - gMap->scrollCellY * MAP_CELL_PIXELS + 3;
    gBg2ScrollX = gMap->scrollX - gMap->scrollCellX * MAP_CELL_PIXELS;
    gBg2ScrollY = gMap->scrollY - gMap->scrollCellY * MAP_CELL_PIXELS;
    gBg3ScrollX = gMap->scrollX - gMap->scrollCellX * MAP_CELL_PIXELS;
    gBg3ScrollY = gMap->scrollY - gMap->scrollCellY * MAP_CELL_PIXELS;
}

/*
 * Starts and continues scrolling the map by 4 pixels per frame when the cursor gets near a screen
 * edge, stopping at the map limits.
 */
void ScrollMapToCursor(void)
{
    s16 cellOffset;

    if ((gMap->scrollState & SCROLL_HORIZONTAL) == 0)
    {
        u16 distance;
        cellOffset = gCursorPosition.value.cell.x - ((s16)gMap->scrollX >> 4);
        distance = cellOffset;
        if (distance >= 0 && distance <= 1)
            gMap->scrollState |= SCROLL_LEFT;
        if (distance > 0xC)
            gMap->scrollState |= SCROLL_RIGHT;
    }

    if ((gMap->scrollState & SCROLL_VERTICAL) == 0)
    {
        u16 distance;
        cellOffset = gCursorPosition.value.cell.y - ((s16)gMap->scrollY >> 4);
        distance = cellOffset;
        if (distance >= 0 && distance <= 1)
            gMap->scrollState |= SCROLL_UP;
        if (distance > 7)
            gMap->scrollState |= SCROLL_DOWN;
    }

    if (gMap->scrollState & SCROLL_RIGHT)
    {
        if (gMap->width - ((s16)gMap->scrollX >> 4) == MAP_SCREEN_WIDTH_CELLS)
            gMap->scrollState ^= SCROLL_RIGHT;
        else
        {
            gMap->scrollX += 4;
            if ((gMap->scrollX & MAP_CELL_PIXELS_MASK) == 0)
                gMap->scrollState ^= SCROLL_RIGHT;
        }
    }

    if (gMap->scrollState & SCROLL_LEFT)
    {
        if ((s16)gMap->scrollX == 0)
            gMap->scrollState ^= SCROLL_LEFT;
        else
        {
            gMap->scrollX -= 4;
            if ((gMap->scrollX & MAP_CELL_PIXELS_MASK) == 0)
                gMap->scrollState ^= SCROLL_LEFT;
        }
    }

    if (gMap->scrollState & SCROLL_UP)
    {
        if ((s16)gMap->scrollY == 0)
            gMap->scrollState ^= SCROLL_UP;
        else
        {
            gMap->scrollY -= 4;
            if ((gMap->scrollY & MAP_CELL_PIXELS_MASK) == 0)
                gMap->scrollState ^= SCROLL_UP;
        }
    }

    if (gMap->scrollState & SCROLL_DOWN)
    {
        if (gMap->height - ((s16)gMap->scrollY >> 4) == MAP_SCREEN_HEIGHT_CELLS)
            gMap->scrollState ^= SCROLL_DOWN;
        else
        {
            gMap->scrollY += 4;
            if ((gMap->scrollY & MAP_CELL_PIXELS_MASK) == 0)
                gMap->scrollState ^= SCROLL_DOWN;
        }
    }

    UpdateMapBackgroundScroll();
}

/*
 * Writes 11 cells of a terrain column to the background 3 tilemap, from map cell mapX, mapY to
 * tilemap cell tilemapX, tilemapY, with another palette for cells hidden by fog.
 */
void DrawTerrainColumn(s32 tilemapX, s32 tilemapY, u16 mapX, u16 mapY)
{
    u16 i;
    u16 off;
    u16 *base;

    off = (tilemapY & 0xF) * MAP_CELL_TILEMAP_STRIDE;
    base = gBg3TilemapBuffer + (tilemapX & 0xF) * 2;
    for (i = 0; i < MAP_DRAW_HEIGHT_CELLS; i++)
    {
        if (gMap->drawnVision[gMap->rowOffsets[mapY + i] + mapX] == 0)
        {
            base[off] =
                gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY + i] + mapX]][0] + BG_TILE_PALETTE_HIDDEN;
            base[off + 1] =
                gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY + i] + mapX]][2] + BG_TILE_PALETTE_HIDDEN;
            base[off + BG_TILEMAP_STRIDE] =
                gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY + i] + mapX]][1] + BG_TILE_PALETTE_HIDDEN;
            base[off + BG_TILEMAP_STRIDE + 1] =
                gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY + i] + mapX]][3] + BG_TILE_PALETTE_HIDDEN;
        }
        else
        {
            base[off] = gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY + i] + mapX]][0];
            base[off + 1] = gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY + i] + mapX]][2];
            base[off + BG_TILEMAP_STRIDE] =
                gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY + i] + mapX]][1];
            base[off + BG_TILEMAP_STRIDE + 1] =
                gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY + i] + mapX]][3];
        }
        off = (u32)((off + MAP_CELL_TILEMAP_STRIDE) << 22) >> 22;
    }
}

/*
 * Writes 16 cells of a terrain row to the background 3 tilemap, from map cell mapX, mapY to
 * tilemap cell tilemapX, tilemapY, with another palette for cells hidden by fog.
 */
void DrawTerrainRow(s32 tilemapX, s32 tilemapY, u16 mapX, u16 mapY)
{
    u16 i;
    u16 off;
    u16 *tilemapRow;

    off = (tilemapX & 0xF) * 2;
    tilemapRow = &gBg3TilemapBuffer[(tilemapY & 0xF) << 6];
    for (i = 0; i < MAP_DRAW_WIDTH_CELLS; i++)
    {
        if (gMap->drawnVision[gMap->rowOffsets[mapY] + (mapX + i)] == 0)
        {
            tilemapRow[off] =
                gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY] + (mapX + i)]][0] + BG_TILE_PALETTE_HIDDEN;
            tilemapRow[off + 1] =
                gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY] + (mapX + i)]][2] + BG_TILE_PALETTE_HIDDEN;
            tilemapRow[off + BG_TILEMAP_STRIDE] =
                gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY] + (mapX + i)]][1] + BG_TILE_PALETTE_HIDDEN;
            tilemapRow[off + BG_TILEMAP_STRIDE + 1] =
                gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY] + (mapX + i)]][3] + BG_TILE_PALETTE_HIDDEN;
        }
        else
        {
            tilemapRow[off] = gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY] + (mapX + i)]][0];
            tilemapRow[off + 1] = gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY] + (mapX + i)]][2];
            tilemapRow[off + BG_TILEMAP_STRIDE] =
                gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY] + (mapX + i)]][1];
            tilemapRow[off + BG_TILEMAP_STRIDE + 1] =
                gMapTileLayouts[gMap->tiles[gMap->rowOffsets[mapY] + (mapX + i)]][3];
        }
        off += 2;
        off &= BG_TILEMAP_ROW_MASK;
    }
}

/*
 * Draws the units and their low fuel or ammo warnings on 16 cells of a row starting at map cell
 * mapX, mapY; the first two parameters are unused.
 */
void DrawUnitRow(s32 tilemapX, s32 tilemapY, u16 mapX, u16 mapY)
{
    u16 cellX;
    u16 y;
    u16 i;

    y = mapY;
    i = 0;
    do
    {
        cellX = mapX + i;
        DrawUnitAtCell(cellX, y);
        DrawSupplyWarningAtCell(cellX, y);
        i += 1;
    } while ((u32)i <= MAP_DRAW_WIDTH_LAST_CELL);
}

/*
 * Draws the units and their low fuel or ammo warnings on 11 cells of a column starting at map
 * cell mapX, mapY; the first two parameters are unused.
 */
void DrawUnitColumn(s32 tilemapX, s32 tilemapY, u16 mapX, u16 mapY)
{
    u16 cellY;
    u16 i;

    i = 0;
    do
    {
        cellY = mapY + i;
        DrawUnitAtCell(mapX, cellY);
        DrawSupplyWarningAtCell(mapX, cellY);
        i += 1;
    } while ((u32)i <= MAP_DRAW_HEIGHT_LAST_CELL);
}

/*
 * Draws the range highlight on 16 cells of a row starting at map cell mapX, mapY; the first two
 * parameters are unused.
 */
void DrawRangeOverlayRow(s32 tilemapX, s32 tilemapY, u16 mapX, u16 mapY)
{
    u16 i;

    i = 0;
    do
    {
        DrawRangeOverlayCell((u16)(mapX + i), mapY);
        i += 1;
    } while ((u32)i <= MAP_DRAW_WIDTH_LAST_CELL);
}

/*
 * Draws the range highlight on 11 cells of a column starting at map cell mapX, mapY; the first two
 * parameters are unused.
 */
void DrawRangeOverlayColumn(s32 tilemapX, s32 tilemapY, u16 mapX, u16 mapY)
{
    u16 i;

    i = 0;
    do
    {
        DrawRangeOverlayCell(mapX, (u16)(mapY + i));
        i += 1;
    } while ((u32)i <= MAP_DRAW_HEIGHT_LAST_CELL);
}

/*
 * Draws all layers of the map column that appears at the left when the map scrolls left;
 * parameters are tilemap cell then map cell.
 */
void DrawMapLeftColumn(u16 tilemapX, u16 tilemapY, u16 mapX, u16 mapY)
{
    DrawTerrainColumn(tilemapX, tilemapY, mapX, mapY);
    DrawUnitColumn(tilemapX, tilemapY, mapX, mapY);
    if (gRangeOverlayEnabled == 1)
        DrawRangeOverlayColumn(tilemapX, tilemapY, mapX, mapY);
}

/*
 * Draws all layers of the map column that appears at the right when the map scrolls right;
 * parameters are tilemap cell then map cell.
 */
void DrawMapRightColumn(u16 tilemapX, u16 tilemapY, u16 mapX, u16 mapY)
{
    DrawTerrainColumn(tilemapX, tilemapY, mapX, mapY);
    DrawUnitColumn(tilemapX, tilemapY, mapX, mapY);
    if (gRangeOverlayEnabled == 1)
        DrawRangeOverlayColumn(tilemapX, tilemapY, mapX, mapY);
}

/*
 * Draws all layers of the map row that appears at the top when the map scrolls up; parameters are
 * tilemap cell then map cell.
 */
void DrawMapTopRow(u16 tilemapX, u16 tilemapY, u16 mapX, u16 mapY)
{
    DrawTerrainRow(tilemapX, tilemapY, mapX, mapY);
    DrawUnitRow(tilemapX, tilemapY, mapX, mapY);
    if (gRangeOverlayEnabled == 1)
        DrawRangeOverlayRow(tilemapX, tilemapY, mapX, mapY);
}

/*
 * Draws all layers of the map row that appears at the bottom when the map scrolls down; parameters
 * are tilemap cell then map cell.
 */
void DrawMapBottomRow(u16 tilemapX, u16 tilemapY, u16 mapX, u16 mapY)
{
    DrawTerrainRow(tilemapX, tilemapY, mapX, mapY);
    DrawUnitRow(tilemapX, tilemapY, mapX, mapY);
    if (gRangeOverlayEnabled == 1)
        DrawRangeOverlayRow(tilemapX, tilemapY, mapX, mapY);
}

/*
 * Compares the map scroll with that of the previous frame and draws the column and the row that
 * the scroll has just uncovered, then remembers the scroll for the next frame.
 */
void DrawScrolledMapEdges(void)
{
    s32 shiftedScrollX;
    s32 shiftedScrollY;
    s32 cellX;

    if (((s16)gMap->scrollX < (s16)gMap->previousScrollX
         && ((s16)gMap->scrollX >> MAP_CELL_SHIFT) != ((s16)gMap->previousScrollX >> MAP_CELL_SHIFT))
        || ((s16)gMap->scrollX > (s16)gMap->previousScrollX
            && ((s16)gMap->scrollX >> MAP_CELL_SHIFT)
                   != (((s16)gMap->previousScrollX - 1) >> MAP_CELL_SHIFT)))
    {
        shiftedScrollX = (s32)gMap->scrollX << SCROLL_FIXED_SHIFT;
        if (shiftedScrollX < (s32)gMap->previousScrollX << SCROLL_FIXED_SHIFT)
        {
            DrawMapLeftColumn((u16)((shiftedScrollX >> SCROLL_CELL_SHIFT) - gMap->scrollCellX),
                              (u16)(((s16)gMap->scrollY >> MAP_CELL_SHIFT) - gMap->scrollCellY),
                              (u16)(shiftedScrollX >> SCROLL_CELL_SHIFT),
                              (u16)((s16)gMap->scrollY >> MAP_CELL_SHIFT));
        }
        else
        {
            DrawMapRightColumn(
                (u16)(((shiftedScrollX >> SCROLL_CELL_SHIFT) + MAP_SCREEN_WIDTH_CELLS) - gMap->scrollCellX),
                (u16)(((s16)gMap->scrollY >> MAP_CELL_SHIFT) - gMap->scrollCellY),
                (u16)((shiftedScrollX >> SCROLL_CELL_SHIFT) + MAP_SCREEN_WIDTH_CELLS),
                (u16)((s16)gMap->scrollY >> MAP_CELL_SHIFT));
        }
        RequestBg1TilemapUpdate();
        RequestBg2TilemapUpdate();
        RequestBg3TilemapUpdate();
        if (gRangeOverlayEnabled == 1)
            RequestBg0TilemapUpdate();
    }

    if (((s16)gMap->scrollY < (s16)gMap->previousScrollY
         && ((s16)gMap->scrollY >> MAP_CELL_SHIFT) != ((s16)gMap->previousScrollY >> MAP_CELL_SHIFT))
        || ((s16)gMap->scrollY > (s16)gMap->previousScrollY
            && ((s16)gMap->scrollY >> MAP_CELL_SHIFT)
                   != (((s16)gMap->previousScrollY - 1) >> MAP_CELL_SHIFT)))
    {
        shiftedScrollY = (s32)gMap->scrollY << SCROLL_FIXED_SHIFT;
        if (shiftedScrollY < (s32)gMap->previousScrollY << SCROLL_FIXED_SHIFT)
        {
            cellX = (s32)gMap->scrollX << SCROLL_FIXED_SHIFT;
            cellX >>= SCROLL_CELL_SHIFT;
            DrawMapTopRow((u16)(cellX - gMap->scrollCellX),
                          (u16)((shiftedScrollY >> SCROLL_CELL_SHIFT) - gMap->scrollCellY), (u16)cellX,
                          (u16)(shiftedScrollY >> SCROLL_CELL_SHIFT));
        }
        else
        {
            cellX = (s32)gMap->scrollX << SCROLL_FIXED_SHIFT;
            cellX >>= SCROLL_CELL_SHIFT;
            DrawMapBottomRow(
                (u16)(cellX - gMap->scrollCellX),
                (u16)(((shiftedScrollY >> SCROLL_CELL_SHIFT) + MAP_SCREEN_HEIGHT_CELLS) - gMap->scrollCellY),
                (u16)cellX, (u16)((shiftedScrollY >> SCROLL_CELL_SHIFT) + MAP_SCREEN_HEIGHT_CELLS));
        }
        RequestBg1TilemapUpdate();
        RequestBg2TilemapUpdate();
        RequestBg3TilemapUpdate();
        if (gRangeOverlayEnabled == 1)
            RequestBg0TilemapUpdate();
    }

    gMap->previousScrollX = gMap->scrollX;
    gMap->previousScrollY = gMap->scrollY;
}

/*
 * Makes the active player the owner of the property at map cell x, y, changes its tile, redraws
 * the map and recounts the properties.
 */
void GivePropertyToActivePlayer(s16 x, s16 y)
{
    s32 index;
    u8 *terrain;
    u8 cell;

    index = gMap->rowOffsets[y] + x;
    terrain = gMap->terrain;
    cell = TERRAIN_TYPE(terrain[index]) + gActivePlayerOwnerBits;
    terrain[index] = cell;
    SetPropertyTileOwner(x, y, TERRAIN_OWNER(cell));
    RedrawMap();
    BuildPropertyLists();
    RecountPlayerProperties();
}

/*
 * Replaces the tile of the property at x, y by the same building in the colours of the owner given
 * by flags (terrain owner bits); returns the start of its group in the property tile table.
 */
s16 SetPropertyTileOwner(s16 x, s16 y, u8 flags)
{
    s16 i;
    s16 column;
    s16 group;

    for (i = 0; gPropertyTiles[i] != PROPERTY_TILE_END; i++)
    {
        if (gPropertyTiles[i] == gMap->tiles[gMap->rowOffsets[y] + x])
            break;
    }
    column = i & 1;
    group = i / PROPERTY_TILE_GROUP;
    group *= PROPERTY_TILE_GROUP;
    gMap->tiles[gMap->rowOffsets[y] + x] = gPropertyTiles[group + OWNER_TILE_OFFSET(flags) + column];
    return group;
}

/*
 * If the tile at x, y is a city, replaces it by the building of the second group of the property
 * tile table for the owner given by variant (player number times 32); no direct caller.
 */
s16 ReplaceCityTile(s16 x, s16 y, u8 variant)
{
    s16 i;
    s16 group;
    int odd;
    int column;

    for (i = 0; gPropertyTiles[i] != 0xFFFF; i++)
    {
        if (gPropertyTiles[i] == gMap->tiles[gMap->rowOffsets[y] + x])
            break;
    }
    odd = i & 1;
    group = i / 10 * 10;
    if (group < 10)
        gMap->tiles[gMap->rowOffsets[y] + x] = gPropertyTiles[group + (column = (variant >> 4) + 10) + odd];
    return group;
}

/*
 * If the tile at x, y is an HQ (last property group), replaces it by a city (first group) of the
 * owner given by variant (player number times 32).
 */
s16 ReplaceHqTileWithCity(s16 x, s16 y, u8 variant)
{
    s16 i;
    s16 group;
    int odd;
    int column;

    for (i = 0; gPropertyTiles[i] != 0xFFFF; i++)
    {
        if (gPropertyTiles[i] == gMap->tiles[gMap->rowOffsets[y] + x])
            break;
    }
    odd = i & 1;
    group = i / 10 * 10;
    if (group > 0x27)
        gMap->tiles[gMap->rowOffsets[y] + x] = gPropertyTiles[group + (column = (variant >> 4) - 0x28) + odd];
    return group;
}

/*
 * Rebuilds the vision and unit layers and redraws the visible map, by simply calling
 * RefreshMapUnits.
 */
void RedrawMap(void)
{
    RefreshMapUnits();
}

/* Remembers the current map cell of the cursor. */
void SaveCursorPosition(void)
{
    gSavedCursorPosition.value.cell.x = gCursorPosition.value.cell.x;
    gSavedCursorPosition.value.cell.y = gCursorPosition.value.cell.y;
}

/* Puts the cursor back on the remembered map cell, including its pixel position. */
void RestoreCursorPosition(void)
{
    u16 x;
    u16 y;

    gCursorPosition.value.cell.x = x = gSavedCursorPosition.value.cell.x;
    gCursorPosition.value.cell.y = y = gSavedCursorPosition.value.cell.y;
    gCursorPixelPosition.pos.axis.x = x * MAP_CELL_PIXELS;
    gCursorPixelPosition.pos.axis.y = y * MAP_CELL_PIXELS;
}

/*
 * Returns 1 if map cell x, y has no unit and is a base, airport or port of the active player.
 */
u8 CanActivePlayerBuildAt(s16 x, s16 y)
{
    int idx;
    u8 terrain;
    int owner;
    int type;

    idx = gMap->rowOffsets[y] + x;
    terrain = gMap->terrain[idx];
    owner = TERRAIN_OWNER(terrain);
    type = TERRAIN_TYPE(terrain);
    if (gMap->units[idx] != 0)
        return 0;
    if (owner != gActivePlayerOwnerBits)
        return 0;
    if (type == TERRAIN_BASE || type == TERRAIN_AIRPORT || type == TERRAIN_PORT)
        return 1;
    return 0;
}
