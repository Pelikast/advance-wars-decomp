/*
 * Map drawing: terrain rows, animated terrain and idle units, unit tiles, supply warnings
 * and the movement and attack range overlay.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"
#include "title.h"
#include "lib.h"

/* Transfers are skipped while the transfer queue holds more than this. */
#define MAX_TRANSFER_QUEUE_SIZE 0x1000

/* A map is drawn from a 16x16 window of cells. */
#define VISIBLE_CELLS 16

#define TILEMAP_ROW_WIDTH      32
#define TILE_HFLIP             0x400
#define HP_DIGIT_TILE_BASE     0x68
#define UNIT_ICON_CARGO        0x72
#define UNIT_ICON_CAPTURE      0x73
#define UNIT_ICON_DIVED        0x74
#define UNIT_ICON_CARGO_HIDDEN 0x75
#define UNIT_ICON_NO_HP        0x76

#define UNIT_BASE_MASK     0xC0
#define UNIT_BASE_ACTED    0x100
#define UNIT_BASE_PLAYER_1 0x00
#define UNIT_BASE_PLAYER_3 0x80

/* Player number 1 to 4 from the first unit index of an army. */
#define UNIT_PLAYER(unitBase) (((unitBase) >> 6) + 1)

#define TERRAIN_ANIMATION_FRAME_SHIFT 12
#define TERRAIN_ANIMATION_FRAME_SIZE  0x1000
#define CYCLING_TERRAIN_FRAME_SIZE    0xC00
#define TILESET_BLOCK_SHIFT           14
#define SWAYING_TERRAIN_VRAM          0x06002000
#define CYCLING_TERRAIN_VRAM          0x06004000

#define CYCLING_ANIMATION_PERIOD   112U
#define CYCLING_FRAME_INTERVAL     14
#define SWAYING_ANIMATION_PERIOD   100U
#define SWAYING_POSE_0_TIME        0
#define SWAYING_POSE_1_TIME        22
#define SWAYING_POSE_2_TIME        36
#define SWAYING_POSE_3_TIME        50
#define SWAYING_POSE_2_RETURN_TIME 72
#define SWAYING_POSE_1_RETURN_TIME 86

#define UNIT_IDLE_ANIMATION_PERIOD   50U
#define UNIT_IDLE_POSE_0_TIME        0
#define UNIT_IDLE_POSE_1_TIME        17
#define UNIT_IDLE_POSE_2_TIME        25
#define UNIT_IDLE_POSE_1_RETURN_TIME 42
#define UNIT_IDLE_TILES_SIZE         0xD00
#define UNIT_IDLE_TILES_VRAM         0x06003EC0

#define BLANK_TILE               0x174
#define BLANK_SUPPLY_TILE        0x33F
#define SUPPLY_WARNING_TILE_BASE 0xA32C

#define RANGE_TILE_TOP_LEFT     0x8170
#define RANGE_TILE_TOP_RIGHT    0x8171
#define RANGE_TILE_BOTTOM_LEFT  0x8172
#define RANGE_TILE_BOTTOM_RIGHT 0x8173

#define TILE_AT(x, y, base) (*(u16 *)((u8 *)(base) + (u16)(x) * 2 + (u16)(y) * 64))

extern u8 gAttackRangeColors;
extern u8 gBg2TilemapBottomRight;
extern u8 gBg2TilemapTopRight;
extern u8 gCyclingTerrainTiles;
extern u8 gMoveRangeColors;
extern u8 gRangeOverlayFinalTiles;
extern u8 gRangeOverlayTiles2;
extern s16 gUnitHpDigits[];
extern u8 gUnitIdleTiles2;
extern u8 gUnitIdleTiles3;
extern u16 gUnitTilemapBases[];

#define RANGE_OVERLAY_IMAGE_SIZE     0x80
#define RANGE_OVERLAY_VRAM           0x06002E00
#define RANGE_OVERLAY_IMAGE_COUNT    8
#define RANGE_COLOR_CYCLE_COUNT      15U
#define RANGE_COLOR_PAIR_SIZE        2
#define RANGE_OVERLAY_PALETTE_DEST   0x102
#define RANGE_OVERLAY_PALETTE_LENGTH 0x1E
#define RANGE_PALETTE_10_ADDRESS     0x05000140
#define RANGE_PALETTE_SIZE           0x20

/*
 * Draws the 16 rows of terrain visible from the current scroll position into the background 3
 * tilemap and requests its update.
 */
void DrawVisibleTerrain(void)
{
    s16 row;
    s32 scrollX;

    for (row = 0; row <= VISIBLE_CELLS - 1; row++)
    {
        scrollX = (s16)gMap->scrollX >> 4;
        DrawTerrainRow((u16)(scrollX - gMap->scrollCellX),
                       (u16)(row + (((s16)gMap->scrollY >> 4) - gMap->scrollCellY)), (u16)scrollX,
                       (u16)(row + ((s16)gMap->scrollY >> 4)));
    }
    RequestBg3TilemapUpdate();
}

/*
 * Copies block frame (0 to 7, 0x1000 bytes) of the back-and-forth terrain animation to video
 * memory; even and odd blocks are the two halves of a frame.
 */
void CopySwayingTerrainTiles(u8 frame)
{
    u32 dest; /* the assignment inside the call is needed to match */

    CopyMemory((frame << TERRAIN_ANIMATION_FRAME_SHIFT) + &gSaveImage,
               (gBg3Cnt.tilesetBlock << TILESET_BLOCK_SHIFT)
                   + (dest = ((frame & 1) << TERRAIN_ANIMATION_FRAME_SHIFT) + SWAYING_TERRAIN_VRAM),
               TERRAIN_ANIMATION_FRAME_SIZE);
}

/* Copies frame (0 to 7, 0xC00 bytes) of the looping terrain animation to video memory. */
void CopyCyclingTerrainTiles(u8 frame)
{
    CopyMemory((frame * CYCLING_TERRAIN_FRAME_SIZE) + &gCyclingTerrainTiles,
               (gBg3Cnt.tilesetBlock << TILESET_BLOCK_SHIFT) + CYCLING_TERRAIN_VRAM,
               CYCLING_TERRAIN_FRAME_SIZE);
}

/*
 * Advances the two terrain tile animations (8 frames in a loop, and 4 frames back and forth),
 * unless too much data is already waiting to be transferred.
 */
void UpdateTerrainAnimation(void)
{
    u32 swayingTimer;

    if ((s32)(GetTransferQueueTotalSize() << 16) > (MAX_TRANSFER_QUEUE_SIZE << 16))
        return;

    (*(volatile u32 *)&gCyclingTerrainTimer) += 1;
    switch ((*(volatile u32 *)&gCyclingTerrainTimer) % CYCLING_ANIMATION_PERIOD)
    {
    case 0:
        CopyCyclingTerrainTiles(0);
        return;

    case CYCLING_FRAME_INTERVAL * 1:
        CopyCyclingTerrainTiles(1);
        return;

    case CYCLING_FRAME_INTERVAL * 2:
        CopyCyclingTerrainTiles(2);
        return;

    case CYCLING_FRAME_INTERVAL * 3:
        CopyCyclingTerrainTiles(3);
        return;

    case CYCLING_FRAME_INTERVAL * 4:
        CopyCyclingTerrainTiles(4);
        return;

    case CYCLING_FRAME_INTERVAL * 5:
        CopyCyclingTerrainTiles(5);
        return;

    case CYCLING_FRAME_INTERVAL * 6:
        CopyCyclingTerrainTiles(6);
        return;

    case CYCLING_FRAME_INTERVAL * 7:
        CopyCyclingTerrainTiles(7);
        return;

    default:
        (*(volatile s32 *)&gSwayingTerrainTimer) += 1;
        swayingTimer = (u32)(*(volatile s32 *)&gSwayingTerrainTimer) % SWAYING_ANIMATION_PERIOD;
        switch (swayingTimer)
        {
        case SWAYING_POSE_0_TIME:
            CopySwayingTerrainTiles(0);
            return;

        case SWAYING_POSE_0_TIME + 1:
            CopySwayingTerrainTiles(1);
            return;

        case SWAYING_POSE_1_TIME + 1:
            CopySwayingTerrainTiles(3);
            return;

        case SWAYING_POSE_3_TIME:
            CopySwayingTerrainTiles(6);
            return;

        case SWAYING_POSE_3_TIME + 1:
            CopySwayingTerrainTiles(7);
            return;

        case SWAYING_POSE_2_TIME:
        case SWAYING_POSE_2_RETURN_TIME:
            CopySwayingTerrainTiles(4);
            return;

        case SWAYING_POSE_2_TIME + 1:
        case SWAYING_POSE_2_RETURN_TIME + 1:
            CopySwayingTerrainTiles(5);
            return;

        case SWAYING_POSE_1_TIME:
        case SWAYING_POSE_1_RETURN_TIME:
            CopySwayingTerrainTiles(2);
            return;

        case SWAYING_POSE_1_RETURN_TIME + 1:
            CopySwayingTerrainTiles(3);
            return;
        }
        break;
    }
}

/*
 * Animates the units standing on the map by copying one of three sets of unit tiles to video
 * memory in a 50-step back-and-forth cycle.
 */
void UpdateUnitIdleAnimation(void)
{
    if ((s32)(GetTransferQueueTotalSize() << 16) <= (MAX_TRANSFER_QUEUE_SIZE << 16))
    {
        (*(volatile s32 *)&gUnitIdleTimer) += 1;
        switch ((u32)(*(volatile s32 *)&gUnitIdleTimer) % UNIT_IDLE_ANIMATION_PERIOD)
        {
        case UNIT_IDLE_POSE_0_TIME:
            CopyMemory((s32 *)&gUnitIdleTiles1, UNIT_IDLE_TILES_VRAM, UNIT_IDLE_TILES_SIZE);
            break;
        case UNIT_IDLE_POSE_1_TIME:
            CopyMemory((s32 *)&gUnitIdleTiles2, UNIT_IDLE_TILES_VRAM, UNIT_IDLE_TILES_SIZE);
            break;
        case UNIT_IDLE_POSE_2_TIME:
            CopyMemory((s32 *)&gUnitIdleTiles3, UNIT_IDLE_TILES_VRAM, UNIT_IDLE_TILES_SIZE);
            break;
        case UNIT_IDLE_POSE_1_RETURN_TIME:
            CopyMemory((s32 *)&gUnitIdleTiles2, UNIT_IDLE_TILES_VRAM, UNIT_IDLE_TILES_SIZE);
            break;
        }
    }
}

/*
 * Writes the 2x2 tiles of a unit to a tilemap: type, base of its owner (UNIT_BASE_ACTED for a
 * unit that has acted), cargo icon, capture icon, displayed HP, dive icon, and nonzero to show
 * the HP even for an opponent.
 */
void DrawUnitTiles(u16 *tiles, u8 unitType, u16 unitBase, u8 hasCargo, u8 hasCapture, u16 hp, u16 isDived,
                   u8 showHp)
{
    u16 baseTile;
    u16 unitTile;
    u16 *baseTiles;
    int player;

    if (unitBase == UNIT_BASE_ACTED)
    {
        unitBase = gActiveArmyUnitBase;
        baseTile = gUnitTilemapBases[0];
    }
    else
    {
        baseTiles = gUnitTilemapBases;
        player = UNIT_PLAYER(unitBase);
        baseTile = baseTiles[player];
    }
    if (hasCargo != 0)
        hasCargo = 1;
    unitTile = gArmyUnitTiles[GetPlayerCoArmy(UNIT_PLAYER(unitBase)) + 1][unitType] << 2;

    if (unitBase == UNIT_BASE_PLAYER_1 || unitBase == UNIT_BASE_PLAYER_3)
    {
        tiles[0] = baseTile + (unitTile + 1) + TILE_HFLIP;
        tiles[1] = unitTile + baseTile + TILE_HFLIP;
        if (ShouldHideTransportCargo(unitType, gActivePlayer, UNIT_PLAYER(unitBase)))
            tiles[TILEMAP_ROW_WIDTH] = baseTile + UNIT_ICON_CARGO_HIDDEN;
        else if (hasCargo)
            tiles[TILEMAP_ROW_WIDTH] = baseTile + UNIT_ICON_CARGO;
        else if (hasCapture)
            tiles[TILEMAP_ROW_WIDTH] = baseTile + UNIT_ICON_CAPTURE;
        else if (isDived)
            tiles[TILEMAP_ROW_WIDTH] = baseTile + UNIT_ICON_DIVED;
        else
            tiles[TILEMAP_ROW_WIDTH] = baseTile + (unitTile + 3) + TILE_HFLIP;
        if ((gPlayers[UNIT_PLAYER(unitBase)].viewFlags & 2) == 0 && showHp == 0)
            tiles[TILEMAP_ROW_WIDTH + 1] = baseTile + UNIT_ICON_NO_HP;
        else if (gUnitHpDigits[hp] < 0)
            tiles[TILEMAP_ROW_WIDTH + 1] = baseTile + (unitTile + 2) + TILE_HFLIP;
        else
            tiles[TILEMAP_ROW_WIDTH + 1] = baseTile + (hp + HP_DIGIT_TILE_BASE);
    }
    else
    {
        tiles[0] = unitTile + baseTile;
        tiles[1] = baseTile + (unitTile + 1);
        if (ShouldHideTransportCargo(unitType, gActivePlayer, UNIT_PLAYER(unitBase)))
            tiles[TILEMAP_ROW_WIDTH] = baseTile + UNIT_ICON_CARGO_HIDDEN;
        else if (hasCargo)
            tiles[TILEMAP_ROW_WIDTH] = baseTile + UNIT_ICON_CARGO;
        else if (hasCapture)
            tiles[TILEMAP_ROW_WIDTH] = baseTile + UNIT_ICON_CAPTURE;
        else if (isDived)
            tiles[TILEMAP_ROW_WIDTH] = baseTile + UNIT_ICON_DIVED;
        else
            tiles[TILEMAP_ROW_WIDTH] = baseTile + (unitTile + 2);
        if ((gPlayers[UNIT_PLAYER(unitBase)].viewFlags & 2) == 0 && showHp == 0)
            tiles[TILEMAP_ROW_WIDTH + 1] = baseTile + UNIT_ICON_NO_HP;
        else if (gUnitHpDigits[hp] < 0)
            tiles[TILEMAP_ROW_WIDTH + 1] = baseTile + (unitTile + 3);
        else
            tiles[TILEMAP_ROW_WIDTH + 1] = baseTile + (hp + HP_DIGIT_TILE_BASE);
    }
}

/*
 * Draws a unit at tile (x, y) of a tilemap without an HP digit, for menus and lists: type, base
 * of its owner, cargo icon and capture icon.
 */
void DrawUnitIcon(u16 *tiles, u16 x, u16 y, s32 unitType, s32 unitBase, s32 hasCargo, s32 hasCapture)
{
    u8 type = unitType;
    u16 base = unitBase;
    u8 cargo = hasCargo;
    u8 capture = hasCapture;

    tiles += x;
    tiles += y * TILEMAP_ROW_WIDTH;
    DrawUnitTiles(tiles, type, base, cargo, capture, 0, 0, 1);
}

/* Puts blank tiles at map cell (x, y) in the background 1 tilemap, where units are drawn. */
void ClearUnitTilesAtCell(u16 x, u16 y)
{
    struct MapData *map;
    u16 *tile;
    s32 px;
    s32 py;
    s32 offset;

    map = gMap;
    px = x - map->scrollCellX;
    px &= 0xF;
    py = y - map->scrollCellY;
    py &= 0xF;
    offset = (px << 2) + (py << 7);
    tile = (u16 *)((u8 *)&gBg1TilemapBuffer + offset);
    *tile = BLANK_TILE;
    *((u16 *)((u8 *)&gBg1TilemapBuffer + offset + 2)) = BLANK_TILE;
    *((u16 *)((u8 *)&gBg1TilemapBuffer + offset + 0x40)) = BLANK_TILE;
    *((u16 *)((u8 *)&gBg1TilemapBuffer + offset + 0x42)) = BLANK_TILE;
}

/*
 * Draws the unit at map cell (x, y) with its HP and status icon in the background 1 tilemap, or
 * clears the cell if there is no unit to show.
 */
void DrawUnitAtCell(u16 x, u16 y)
{
    u8 id;
    u16 pal;
    s32 px;
    s32 py;
    struct Unit *unit;

    if (y >= gMap->height || (id = gMap->drawnUnits[gMap->rowOffsets[y] + x]) == 0
        || gMap->drawnVision[gMap->rowOffsets[y] + x] == 0 || !IsUnitDetected(id) || (gUnits[id].flags & 4))
    {
        ClearUnitTilesAtCell(x, y);
        return;
    }
    if (gUnits[id].flags & UNIT_FLAG_ACTED)
        pal = 0x100;
    else
        pal = id & 0xC0;
    px = ((x - gMap->scrollCellX) & 0xF) * 2;
    py = ((y - gMap->scrollCellY) & 0xF) * 2;
    unit = &gUnits[id];
    if (unit->hp != 0)
        x = Div(unit->hp - 1, 10) + 1;
    else
        x = 0;
    DrawUnitTiles(gBg1TilemapBuffer + px + py * 32, gUnits[id].type, pal, unit->cargo[0] | unit->cargo[1],
                  unit->capturePoints, x, unit->flags & UNIT_FLAG_DIVED,
                  CO_EFFECTS((id >> 6) + 1).hidesUnitHp);
}

/*
 * Draws the units of the 16x16 cells from the current scroll position and requests the background
 * 1 update.
 */
void DrawVisibleUnits(void)
{
    u16 x;
    u16 y;

    for (y = 0; (u32)y <= VISIBLE_CELLS - 1; y++)
    {
        for (x = 0; (u32)x <= VISIBLE_CELLS - 1; x++)
        {
            DrawUnitAtCell((u16)(x + ((s16)gMap->scrollX >> 4)), (u16)(y + ((s16)gMap->scrollY >> 4)));
        }
    }
    RequestBg1TilemapUpdate();
}

/*
 * Puts blank tiles at map cell (x, y) in the background 2 tilemap, where the low ammo and fuel
 * icons are drawn.
 */
void ClearSupplyWarningAtCell(u16 x, u16 y)
{
    struct MapData *map;
    u16 *tile;
    s32 px;
    s32 py;
    s32 offset;

    map = gMap;
    px = x - map->scrollCellX;
    px &= 0xF;
    py = y - map->scrollCellY;
    py &= 0xF;
    offset = (px << 2) + (py << 7);
    tile = (u16 *)((u8 *)&gBg2TilemapBuffer + offset);
    *tile = BLANK_SUPPLY_TILE;
    *((u16 *)((u8 *)&gBg2TilemapBuffer + offset + 2)) = BLANK_SUPPLY_TILE;
    *((u16 *)((u8 *)&gBg2TilemapBuffer + offset + 0x40)) = BLANK_SUPPLY_TILE;
    *((u16 *)((u8 *)&gBg2TilemapBuffer + offset + 0x42)) = BLANK_SUPPLY_TILE;
}

/*
 * Draws the low ammo and/or low fuel icon of the unit at map cell (x, y) when it has a third or
 * less left, or clears the cell.
 */
void DrawSupplyWarningAtCell(u16 x, u16 y)
{
    s16 tileColumn;
    s16 tileRow;
    s16 id;
    struct Unit *unit;

    if (y >= gMap->height)
        return;
    tileColumn = ((x - gMap->scrollCellX) & 0xF) * 2;
    tileRow = ((y - gMap->scrollCellY) & 0xF) * 2;
    if ((id = gMap->drawnUnits[gMap->rowOffsets[y] + x]) == 0
        || gMap->drawnVision[gMap->rowOffsets[y] + x] == 0 || !IsUnitDetected(id) || (gUnits[id].flags & 4))
    {
        ClearSupplyWarningAtCell(x, y);
        return;
    }
    unit = &gUnits[id];
    TILE_AT(tileColumn, tileRow, &gBg2TilemapBuffer) = BLANK_SUPPLY_TILE;
    id = 0;
    if (gUnitStats[unit->type].maxAmmo != 0 && unit->ammo <= Div(gUnitStats[unit->type].maxAmmo, 3))
        id = 1;
    if (gUnitStats[unit->type].maxFuel != 0 && unit->fuel <= Div(gUnitStats[unit->type].maxFuel, 3))
        id += 2;
    if (id != 0)
        TILE_AT(tileColumn, tileRow, &gBg2TilemapTopRight) = id + SUPPLY_WARNING_TILE_BASE;
    else
        TILE_AT(tileColumn, tileRow, &gBg2TilemapTopRight) = BLANK_SUPPLY_TILE;
    TILE_AT(tileColumn, tileRow, &gBg2TilemapBottomRight) = BLANK_SUPPLY_TILE;
    TILE_AT(tileColumn, tileRow, &gBg2TilemapBottomRight - 2) = BLANK_SUPPLY_TILE;
}

/*
 * Draws the low ammo and fuel icons of the 16x16 cells from the current scroll position and
 * requests the background 2 update.
 */
void DrawVisibleSupplyWarnings(void)
{
    u16 x;
    u16 y;

    for (y = 0; (u32)y <= VISIBLE_CELLS - 1; y++)
    {
        for (x = 0; (u32)x <= VISIBLE_CELLS - 1; x++)
        {
            DrawSupplyWarningAtCell((u16)(x + ((s16)gMap->scrollX >> 4)),
                                    (u16)(y + ((s16)gMap->scrollY >> 4)));
        }
    }
    RequestBg2TilemapUpdate();
}

/*
 * Draws the range highlight at map cell (x, y) in the background 0 tilemap if the range map marks
 * it, otherwise blank tiles.
 */
void DrawRangeOverlayCell(u16 x, u16 y)
{
    s32 tileOffsetX;
    s32 tileOffsetY;
    u8 *rowStart;
    u16 *tiles;
    s8 *rangeCell;

    tileOffsetX = ((x - gMap->scrollCellX) & 0xF) << 2;
    tileOffsetY = ((y - gMap->scrollCellY) & 0xF) << 7;
    rowStart = (u8 *)&gBg0TilemapBuffer + tileOffsetY;
    tiles = (u16 *)(tileOffsetX + (s32)rowStart);
    rangeCell = gRangeMap[y] + x;
    if (*rangeCell < 0)
    {
        tiles[0] = BLANK_TILE;
        tiles[1] = BLANK_TILE;
        tiles[TILEMAP_ROW_WIDTH] = BLANK_TILE;
        tiles[TILEMAP_ROW_WIDTH + 1] = BLANK_TILE;
    }
    else
    {
        tiles[0] = RANGE_TILE_TOP_LEFT;
        tiles[1] = RANGE_TILE_TOP_RIGHT;
        tiles[TILEMAP_ROW_WIDTH] = RANGE_TILE_BOTTOM_LEFT;
        tiles[TILEMAP_ROW_WIDTH + 1] = RANGE_TILE_BOTTOM_RIGHT;
    }
}

/*
 * Switches the tiles of the range highlight between its first and last images on even and odd
 * frames; no caller is known.
 */
void FlickerRangeOverlayTiles(void)
{
    if (gFrameCounter & 1)
    {
        CopyMemory(&gRangeOverlayFinalTiles, RANGE_OVERLAY_VRAM, RANGE_OVERLAY_IMAGE_SIZE);
        return;
    }
    CopyMemory(&gRangeOverlayTiles2, RANGE_OVERLAY_VRAM, RANGE_OVERLAY_IMAGE_SIZE);
}

/* Task step that loads the first image of the range highlight and resets its image counter. */
void InitRangeOverlayAnimation(struct Task *task)
{
    QueueCopy(&gRangeOverlayTiles2, RANGE_OVERLAY_VRAM, RANGE_OVERLAY_IMAGE_SIZE);
    task->work.rangeOverlay.frame = 0;
}

/*
 * Task step that plays the 8 opening images of the range highlight and cycles its colours, in
 * green-blue or in red depending on the task's colour choice.
 */
void UpdateRangeOverlayAnimation(struct Task *task)
{
    s16 frame = task->work.rangeOverlay.frame;

    if (frame < RANGE_OVERLAY_IMAGE_COUNT)
    {
        QueueCopy((frame << 7) + (&gRangeOverlayTiles2), RANGE_OVERLAY_VRAM, RANGE_OVERLAY_IMAGE_SIZE);
        task->work.rangeOverlay.frame = task->work.rangeOverlay.frame + 1;
    }
    if (gTasks[gCurrentTask].work.rangeOverlay.color == 0)
    {
        LoadPaletteAlt(
            ((((u32)(((u32)gFrameCounter) >> 2)) % RANGE_COLOR_CYCLE_COUNT) * RANGE_COLOR_PAIR_SIZE)
                + (&gMoveRangeColors),
            RANGE_OVERLAY_PALETTE_DEST, RANGE_OVERLAY_PALETTE_LENGTH);
        return;
    }
    LoadPaletteAlt(((((u32)(((u32)gFrameCounter) >> 2)) % RANGE_COLOR_CYCLE_COUNT) * RANGE_COLOR_PAIR_SIZE)
                       + (&gAttackRangeColors),
                   RANGE_OVERLAY_PALETTE_DEST, RANGE_OVERLAY_PALETTE_LENGTH);
}

/*
 * End function of the range highlight task: reloads background palette 10 and the active player's
 * window colours, whose palette 8 the highlight had used.
 */
void RestorePalettesAfterRangeOverlay(void)
{
    QueueCopy(&gMapIconPalette, RANGE_PALETTE_10_ADDRESS, RANGE_PALETTE_SIZE);
    LoadWindowPalette(gActivePlayer);
}

/*
 * Draws the range map as highlighted cells on background 0 and starts its animation; the colour
 * choice is 0 for green-blue and anything else for red, and the first two arguments are not used.
 */
void ShowRangeOverlay(s32 unusedX, s32 unusedY, u16 color)
{
    u16 x;
    u16 y;

    ClearBg0TilemapBuffer();
    for (y = 0; (u32)y <= 0xAU; y++)
    {
        for (x = 0; (u32)x <= 0xFU; x++)
        {
            DrawRangeOverlayCell((u16)(x + ((s16)gMap->scrollX >> 4)), (u16)(y + ((s16)gMap->scrollY >> 4)));
        }
    }
    RequestBg0TilemapUpdate();
    gRangeOverlayEnabled = 1;
    CreateTask(&gRangeOverlayTaskScript, 0xFF)->work.rangeOverlay.color = color;
}

/*
 * Removes the range highlight from background 0, ends its animation task, and restores the supply
 * icons and the usual background order.
 */
void HideRangeOverlay(void)
{
    ClearBg0TilemapBuffer();
    RequestBg0TilemapUpdate();
    DrawVisibleSupplyWarnings();
    SetDefaultLayers();
    gRangeOverlayEnabled = 0;
    EndTaskByScript(&gRangeOverlayTaskScript);
}
