/*
 * Editor roads: checks for road and bridge cells, chooses the road tile matching the
 * neighboring connections, and places roads while refreshing the surrounding terrain.
 */

#include "map.h"
#include "editor.h"

/* Horizontal bridge tiles are 0x13 and 0x14; vertical bridge tiles are 0x16 and 0x36. */
#define ROAD_BRIDGE_HORIZONTAL_BASE 0x13
#define ROAD_BRIDGE_VERTICAL_A      0x16
#define ROAD_BRIDGE_VERTICAL_B      0x36

extern s16 gRoadTilesByNeighbors[];

/* Bit positions in the road connection masks, by direction relative to the cell. */
#define ROAD_ABOVE_BIT       7
#define ROAD_UPPER_RIGHT_BIT 6
#define ROAD_LEFT_BIT        5
#define ROAD_HERE_BIT        4
#define ROAD_RIGHT_BIT       3
#define ROAD_LOWER_LEFT_BIT  2
#define ROAD_BELOW_BIT       1

/* Returns 1 if the cell at x, y is a road or a bridge. */
s32 IsRoadOrBridgeAt(s32 x, s32 y)
{
    s32 isRoad;
    u8 terrain;

    terrain = gMap->terrain[gMap->rowOffsets[y] + x];
    isRoad = 0;
    if (terrain == TERRAIN_ROAD || terrain == TERRAIN_BRIDGE)
        isRoad = 1;
    return isRoad;
}

/*
 * Returns 1 if the cell at x, y is a road or a bridge tile that connects to roads on its
 * left and right.
 */
s32 IsRoadOrHorizontalBridgeAt(s32 x, s32 y)
{
    s32 isRoad;
    u8 terrain;
    u16 tile;

    x += gMap->rowOffsets[y];
    terrain = gMap->terrain[x];
    tile = gMap->tiles[x];
    isRoad = 0;
    if (terrain == TERRAIN_ROAD
        || (terrain == TERRAIN_BRIDGE && (u32)(tile - ROAD_BRIDGE_HORIZONTAL_BASE) <= 1u))
        isRoad = 1;
    return isRoad;
}

/* Returns 1 if the cell at x, y is a road or a bridge tile that connects to roads above and below. */
s32 IsRoadOrVerticalBridgeAt(s32 x, s32 y)
{
    s32 isRoad;
    u8 terrain;
    u16 tile;

    terrain = gMap->terrain[gMap->rowOffsets[y] + x];
    tile = gMap->tiles[gMap->rowOffsets[y] + x];
    isRoad = 0;
    if (terrain == TERRAIN_ROAD
        || (terrain == TERRAIN_BRIDGE && (tile == ROAD_BRIDGE_VERTICAL_A || tile == ROAD_BRIDGE_VERTICAL_B)))
        isRoad = 1;
    return isRoad;
}

/*
 * Returns the bits telling on which sides the cell at x, y connects to a road or a bridge:
 * above bit 7, left bit 5, right bit 3, below bit 1.
 */
s32 GetRoadConnectionMask(s32 x, s32 y)
{
    s32 mask;

    mask = 0;
    if (y > 0)
    {
        mask = IsRoadOrVerticalBridgeAt(x, y - 1) << ROAD_ABOVE_BIT;
    }
    if (x > 0)
    {
        mask |= IsRoadOrHorizontalBridgeAt(x - 1, y) << ROAD_LEFT_BIT;
    }
    if (x < gMap->width - 1)
    {
        mask |= IsRoadOrHorizontalBridgeAt(x + 1, y) << ROAD_RIGHT_BIT;
    }
    if (y < gMap->height - 1)
    {
        mask |= IsRoadOrVerticalBridgeAt(x, y + 1) << ROAD_BELOW_BIT;
    }
    return mask;
}

/*
 * Returns the road tile that suits the cell at x, y, chosen from a table according to the
 * roads and bridges on it and around it.
 */
s32 GetRoadTileForCell(s32 x, s32 y)
{
    s32 mask = 0;

    if (y > 0)
    {
        mask |= IsRoadOrVerticalBridgeAt(x, y - 1) << ROAD_ABOVE_BIT;
        if (x < gMap->width - 1)
            mask |= IsRoadOrBridgeAt(x + 1, y - 1) << ROAD_UPPER_RIGHT_BIT;
    }
    if (x > 0)
        mask |= IsRoadOrHorizontalBridgeAt(x - 1, y) << ROAD_LEFT_BIT;
    mask |= IsRoadOrBridgeAt(x, y) << ROAD_HERE_BIT;
    if (x < gMap->width - 1)
        mask |= IsRoadOrHorizontalBridgeAt(x + 1, y) << ROAD_RIGHT_BIT;
    if (y < gMap->height - 1)
    {
        if (x > 0)
            mask |= IsRoadOrBridgeAt(x - 1, y + 1) << ROAD_LOWER_LEFT_BIT;
        mask |= IsRoadOrVerticalBridgeAt(x, y + 1) << ROAD_BELOW_BIT;
        if (x < gMap->width - 1)
            mask |= IsRoadOrBridgeAt(x + 1, y + 1);
    }
    return gRoadTilesByNeighbors[mask];
}

/*
 * Puts a road on the map cell at x, y and refreshes the surrounding tiles. On a river or
 * bridge cell it tries to place a bridge over the river instead.
 */
void PlaceRoad(s32 x, s32 y)
{
    if (IsTerrainAt(x, y, TERRAIN_RIVER) || IsTerrainAt(x, y, TERRAIN_BRIDGE))
    {
        PlaceRoadBridgeOverRiver(x, y);
    }
    else
    {
        SetMapTerrain(x, y, TERRAIN_ROAD);
        SetMapTile(x, y, GetRoadTileForCell(x, y));
        SetMapTile(x, y, GetShadowVariantOfMapTile(x, y));
        RefreshAdjacentRivers(x, y);
        RemoveInvalidRiverMouthsAroundCell(x, y);
        RefreshNeighborTiles(x, y);
        RemoveInvalidReefsAroundCell(x, y);
        SplitForestAroundCell(x, y);
    }
}
