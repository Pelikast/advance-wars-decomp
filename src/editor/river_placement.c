/*
 * Placement of rivers in the map editor: recognises river mouths and river-like cells, and checks
 * the land around a cell when choosing or opening a river.
 */

#include "map.h"
#include "editor.h"

/* The four river-mouth tiles, named after the direction the river opens to the sea. */
enum
{
    RIVER_MOUTH_NORTH = 0xFC,
    RIVER_MOUTH_EAST = 0xFD,
    RIVER_MOUTH_SOUTH = 0x11C,
    RIVER_MOUTH_WEST = 0x11D
};

/*
 * Bridge tiles. 0x16 and 0x36 carry a bridge over a river running left to right, so the water is
 * on the two sides of the cell; 0x13 and 0x14 are the two halves of a bridge over a river running
 * up and down.
 */
enum
{
    TILE_BRIDGE_LEFT_RIGHT_A = 0x16,
    TILE_BRIDGE_LEFT_RIGHT_B = 0x36,
    TILE_BRIDGE_TOP = 0x13,
    TILE_BRIDGE_BOTTOM = 0x14
};

#define TILE_PLAIN 1

/* The high bits of a tile given by GetRiverTileFromLand tell what kind of match it is. */
#define RIVER_TILE_KIND_MASK 0xFE00

/*
 * Returns 1 if the tile of cell x, y is one of the four river mouth tiles, one for each direction
 * in which a river opens onto the sea.
 */
s32 IsRiverMouthAt(s32 x, s32 y)
{
    s32 tile = gMap->tiles[gMap->rowOffsets[y] + x];
    s32 isRiverMouth = 0;

    if (tile == RIVER_MOUTH_NORTH || tile == RIVER_MOUTH_EAST || tile == RIVER_MOUTH_SOUTH
        || tile == RIVER_MOUTH_WEST)
        isRiverMouth = 1;
    return isRiverMouth;
}

/*
 * Returns 0 if the river mouth at x, y has coastal land in front of it, beside it or on the two
 * front diagonals (the side it opens to depends on its tile), otherwise 1; also returns 1 if the
 * cell is not a river mouth.
 */
s32 IsRiverMouthOpenToSea(s32 x, s32 y)
{
    s32 blocked = 0;
    s32 tile = gMap->tiles[gMap->rowOffsets[y] + x];

    switch (tile)
    {
    case RIVER_MOUTH_NORTH:
        if (y > 0)
        {
            if (IsCoastalLandAt(x, y - 1))
                blocked = 1;
            if (!blocked)
            {
                if (x > 0)
                {
                    if (IsCoastalLandAt(x - 1, y - 1))
                        blocked = 1;
                    else if (IsCoastalLandAt(x - 1, y))
                        blocked = 1;
                }
                if (!blocked)
                {
                    if (x < gMap->width - 1)
                    {
                        if (IsCoastalLandAt(x + 1, y - 1))
                            blocked = 1;
                        else if (IsCoastalLandAt(x + 1, y))
                            blocked = 1;
                    }
                }
            }
        }
        break;
    case RIVER_MOUTH_EAST:
        if (x < gMap->width - 1)
        {
            if (IsCoastalLandAt(x + 1, y))
                blocked = 1;
            if (!blocked)
            {
                if (y > 0)
                {
                    if (IsCoastalLandAt(x + 1, y - 1))
                        blocked = 1;
                    else if (IsCoastalLandAt(x, y - 1))
                        blocked = 1;
                }
                if (!blocked)
                {
                    if (y < gMap->height - 1)
                    {
                        if (IsCoastalLandAt(x + 1, y + 1))
                            blocked = 1;
                        else if (IsCoastalLandAt(x, y + 1))
                            blocked = 1;
                    }
                }
            }
        }
        break;
    case RIVER_MOUTH_SOUTH:
        if (y < gMap->height - 1)
        {
            if (IsCoastalLandAt(x, y + 1))
                blocked = 1;
            if (!blocked)
            {
                if (x > 0)
                {
                    if (IsCoastalLandAt(x - 1, y + 1))
                        blocked = 1;
                    else if (IsCoastalLandAt(x - 1, y))
                        blocked = 1;
                }
                if (!blocked)
                {
                    if (x < gMap->width - 1)
                    {
                        if (IsCoastalLandAt(x + 1, y + 1))
                            blocked = 1;
                        else if (IsCoastalLandAt(x + 1, y))
                            blocked = 1;
                    }
                }
            }
        }
        break;
    case RIVER_MOUTH_WEST:
        if (x > 0)
        {
            if (IsCoastalLandAt(x - 1, y))
                blocked = 1;
            if (!blocked)
            {
                if (y > 0)
                {
                    if (IsCoastalLandAt(x - 1, y - 1))
                        blocked = 1;
                    else if (IsCoastalLandAt(x, y - 1))
                        blocked = 1;
                }
                if (!blocked)
                {
                    if (y < gMap->height - 1)
                    {
                        if (IsCoastalLandAt(x - 1, y + 1))
                            blocked = 1;
                        else if (IsCoastalLandAt(x, y + 1))
                            blocked = 1;
                    }
                }
            }
        }
        break;
    }
    return blocked == 0;
}

/* Returns 1 if cell x, y is sea, shoal, reef or a river mouth, else 0. */
s32 IsSeaOrRiverMouthAt(s32 x, s32 y)
{
    s32 isWater = 0;

    switch (gMap->terrain[gMap->rowOffsets[y] + x])
    {
    case TERRAIN_SEA:
    case TERRAIN_SHOAL:
    case TERRAIN_REEF:
        isWater = 1;
        break;
    case TERRAIN_RIVER:
        isWater = IsRiverMouthAt(x, y);
        break;
    }
    return isWater;
}

/*
 * Returns 1 if cell x, y is a river, or a bridge next to a river whose two water sides are neither
 * sea nor both bridges.
 */
s32 IsRiverOrRiverBridgeAt(s32 x, s32 y)
{
    s32 connected = 0;
    u8 terrain = gMap->terrain[gMap->rowOffsets[y] + x];

    if (terrain == TERRAIN_BRIDGE)
    {
        if (CountAdjacentRivers(x, y))
            connected = 1;
        if (gMap->tiles[gMap->rowOffsets[y] + x] == TILE_BRIDGE_LEFT_RIGHT_A
            || gMap->tiles[gMap->rowOffsets[y] + x] == TILE_BRIDGE_LEFT_RIGHT_B)
        {
            if (x > 0 && IsSeaOrRiverMouthAt(x - 1, y))
                connected = 0;
            if (x < gMap->width - 1 && IsSeaOrRiverMouthAt(x + 1, y))
                connected = 0;
            if (connected)
            {
                s32 count = 0;

                if (x > 0)
                {
                    s32 idx = gMap->rowOffsets[y];
                    idx--;
                    idx += x;
                    if (gMap->terrain[idx] == TERRAIN_BRIDGE)
                        count = 1;
                }
                if (x < gMap->width - 1)
                {
                    s32 idx = gMap->rowOffsets[y];
                    idx++;
                    idx += x;
                    if (gMap->terrain[idx] == TERRAIN_BRIDGE)
                        count++;
                }
                if (count > 1)
                    connected = 0;
            }
        }
        else
        {
            if (y > 0 && IsSeaOrRiverMouthAt(x, y - 1))
                connected = 0;
            if (y < gMap->height - 1 && IsSeaOrRiverMouthAt(x, y + 1))
                connected = 0;
            if (connected)
            {
                s32 count = 0;

                if (y > 0 && gMap->terrain[gMap->rowOffsets[y - 1] + x] == TERRAIN_BRIDGE)
                    count = 1;
                if (y < gMap->height - 1 && gMap->terrain[gMap->rowOffsets[y + 1] + x] == TERRAIN_BRIDGE)
                    count++;
                if (count > 1)
                    connected = 0;
            }
        }
    }
    return terrain == TERRAIN_RIVER || connected;
}

/*
 * Looser version of IsRiverOrRiverBridgeAt: returns 1 if cell x, y is a river, or a bridge next to
 * a river or another bridge, without sea on its water sides or parallel bridges on both of them.
 */
s32 IsRiverOrLinkedBridgeAt(s32 x, s32 y)
{
    s32 terrain;
    u8 isLinked;
    s32 count;
    s32 tile;

    do
    {
        isLinked = 0;
        terrain = gMap->terrain[gMap->rowOffsets[y] + x];
        if (terrain == TERRAIN_BRIDGE)
        {
            isLinked = CountAdjacentRiversAndBridges(x, y) != 0;
            tile = gMap->tiles[gMap->rowOffsets[y] + x];
            if (tile == TILE_BRIDGE_LEFT_RIGHT_A || tile == TILE_BRIDGE_LEFT_RIGHT_B)
            {
                if (x > 0 && IsSeaOrRiverMouthAt(x - 1, y))
                    isLinked = 0;
                if (x < gMap->width - 1 && IsSeaOrRiverMouthAt(x + 1, y))
                    isLinked = 0;
                if (isLinked)
                {
                    count = 0;
                    if (x > 0)
                    {
                        s32 idx = gMap->rowOffsets[y];
                        idx--;
                        if (gMap->terrain[idx + x] == TERRAIN_BRIDGE)
                        {
                            tile = gMap->tiles[idx + x];
                            if (tile == TILE_BRIDGE_LEFT_RIGHT_A || tile == TILE_BRIDGE_LEFT_RIGHT_B)
                                count = 1;
                        }
                    }
                    if (x < gMap->width - 1)
                    {
                        s32 idx = gMap->rowOffsets[y];
                        idx++;
                        if (gMap->terrain[idx + x] == TERRAIN_BRIDGE)
                        {
                            tile = gMap->tiles[idx + x];
                            if (tile == TILE_BRIDGE_LEFT_RIGHT_A || tile == TILE_BRIDGE_LEFT_RIGHT_B)
                                count++;
                        }
                    }
                    if (count > 1)
                        isLinked = 0;
                }
            }
            else
            {
                if (y > 0 && IsSeaOrRiverMouthAt(x, y - 1))
                    isLinked = 0;
                if (y < gMap->height - 1 && IsSeaOrRiverMouthAt(x, y + 1))
                    isLinked = 0;
                if (isLinked)
                {
                    count = 0;
                    if (y > 0)
                    {
                        s32 idx = gMap->rowOffsets[y - 1] + x;
                        if (gMap->terrain[idx] == TERRAIN_BRIDGE
                            && (gMap->tiles[idx] == TILE_BRIDGE_TOP
                                || gMap->tiles[gMap->rowOffsets[y + 1] + x] == TILE_BRIDGE_BOTTOM))
                            count = 1;
                    }
                    if (y < gMap->height - 1)
                    {
                        s32 idx = gMap->rowOffsets[y + 1] + x;
                        if (gMap->terrain[idx] == TERRAIN_BRIDGE
                            && (gMap->tiles[gMap->rowOffsets[y - 1] + x] == TILE_BRIDGE_TOP
                                || gMap->tiles[idx] == TILE_BRIDGE_BOTTOM))
                            count++;
                    }
                    if (count > 1)
                        isLinked = 0;
                }
            }
        }
    } while (0); /* needed to match */
    return terrain == TERRAIN_RIVER || isLinked;
}

/* Returns 1 if cell x, y is a river but not one of the river mouth tiles, else 0. */
s32 IsInlandRiverAt(s32 x, s32 y)
{
    s32 idx;

    idx = gMap->rowOffsets[y] + x;
    if (gMap->terrain[idx] == TERRAIN_RIVER)
        return IsRiverMouthAt(x, y) == 0;
    return 0;
}

/*
 * Works out which river tile suits cell x, y from the land and the rivers around it, without
 * changing the map. The high bits of the tile tell what kind of match it is; the result is 0 or
 * negative when no tile fits.
 */
s32 ChooseRiverTile(s32 x, s32 y)
{
    s32 tile;
    s32 neighborTile;
    s32 kind;

    tile = GetRiverTileFromLand(x, y);
    if (tile == 0)
    {
        tile = GetRiverFallbackFromLand(x, y);
        if (tile != 0)
        {
            neighborTile = GetRiverTileFromNeighbors(x, y);
            if (neighborTile != 0)
                tile = neighborTile;
        }
    }
    else
    {
        neighborTile = GetRiverTileFromNeighbors(x, y);
        if (neighborTile != 0)
        {
            kind = tile & RIVER_TILE_KIND_MASK;
            if (kind == 0x4000)
                tile = neighborTile;
            if (kind == 0x2000 && (tile & RIVER_TILE_KIND_MASK) == kind)
                tile = neighborTile;
            if (kind == 0)
                tile = neighborTile;
        }
    }
    return tile;
}

/* Returns how many of the four neighbours of cell x, y are rivers, not counting river mouths. */
s32 CountAdjacentRivers(s32 x, s32 y)
{
    s32 count = 0;

    if (y > 0)
    {
        s32 rowAbove = y - 1;
        if (!IsRiverMouthAt(x, rowAbove) && gMap->terrain[gMap->rowOffsets[rowAbove] + x] == TERRAIN_RIVER)
            count = 1;
    }
    if (y < gMap->height - 1)
    {
        s32 rowBelow = y + 1;
        if (!IsRiverMouthAt(x, rowBelow) && gMap->terrain[gMap->rowOffsets[rowBelow] + x] == TERRAIN_RIVER)
            count++;
    }
    if (x > 0)
    {
        if (!IsRiverMouthAt(x - 1, y))
        {
            s32 idx = gMap->rowOffsets[y];
            idx--;
            if (gMap->terrain[idx + x] == TERRAIN_RIVER)
                count++;
        }
    }
    if (x < gMap->width - 1)
    {
        if (!IsRiverMouthAt(x + 1, y))
        {
            s32 idx = gMap->rowOffsets[y];
            idx++;
            if (gMap->terrain[idx + x] == TERRAIN_RIVER)
                count++;
        }
    }
    return count;
}

/*
 * Returns how many of the four neighbours of cell x, y are rivers or bridges, not counting river
 * mouths.
 */
s32 CountAdjacentRiversAndBridges(s32 x, s32 y)
{
    s32 count = 0;
    u8 terrain;

    if (y > 0)
    {
        terrain = gMap->terrain[gMap->rowOffsets[y - 1] + x];
        if (!IsRiverMouthAt(x, y - 1) && (terrain == TERRAIN_RIVER || terrain == TERRAIN_BRIDGE))
            count = 1;
    }

    if (y < gMap->height - 1)
    {
        terrain = gMap->terrain[gMap->rowOffsets[y + 1] + x];
        if (!IsRiverMouthAt(x, y + 1) && (terrain == TERRAIN_RIVER || terrain == TERRAIN_BRIDGE))
            count++;
    }

    if (x > 0)
    {
        s32 idx;

        idx = gMap->rowOffsets[y];
        idx--;
        idx += x;
        terrain = gMap->terrain[idx];
        if (!IsRiverMouthAt(x - 1, y) && (terrain == TERRAIN_RIVER || terrain == TERRAIN_BRIDGE))
            count++;
    }

    if (x < gMap->width - 1)
    {
        s32 idx;

        idx = gMap->rowOffsets[y];
        idx++;
        idx += x;
        terrain = gMap->terrain[idx];
        if (!IsRiverMouthAt(x + 1, y) && (terrain == TERRAIN_RIVER || terrain == TERRAIN_BRIDGE))
            count++;
    }

    return count;
}

/*
 * Returns how many of the four neighbours of cell x, y are sea, shoal or river, or -1 if the cell
 * itself is one of these or is surrounded on all four sides; no direct caller is known.
 */
s32 CountAdjacentWater(s32 x, s32 y)
{
    s32 count;
    u8 terrain;

    terrain = gMap->terrain[gMap->rowOffsets[y] + x];
    if (terrain == TERRAIN_SEA || terrain == TERRAIN_SHOAL || terrain == TERRAIN_RIVER)
        return -1;

    count = 0;

    if (y > 0)
    {
        terrain = gMap->terrain[gMap->rowOffsets[y - 1] + x];
        if (terrain == TERRAIN_SEA || terrain == TERRAIN_SHOAL || terrain == TERRAIN_RIVER)
            count++;
    }

    if (y < gMap->height - 1)
    {
        terrain = gMap->terrain[gMap->rowOffsets[y + 1] + x];
        if (terrain == TERRAIN_SEA || terrain == TERRAIN_SHOAL || terrain == TERRAIN_RIVER)
            count++;
    }

    if (x > 0)
    {
        s32 idx;

        idx = gMap->rowOffsets[y];
        idx--;
        idx += x;
        terrain = gMap->terrain[idx];
        if (terrain == TERRAIN_SEA || terrain == TERRAIN_SHOAL || terrain == TERRAIN_RIVER)
            count++;
    }

    if (x < gMap->width - 1)
    {
        s32 idx;

        idx = gMap->rowOffsets[y];
        idx++;
        idx += x;
        terrain = gMap->terrain[idx];
        if (terrain == TERRAIN_SEA || terrain == TERRAIN_SHOAL || terrain == TERRAIN_RIVER)
            count++;
    }

    if (count == 4 && IsRiverMouthAt(x, y) == 0)
        count = -1;

    return count;
}

/*
 * Puts a river on cell x, y with the tile that suits its surroundings, adds river mouths if needed
 * and refreshes the tiles around it; returns 1 on success, or 0 if no river tile fits.
 */
s32 PlaceRiver(s32 x, s32 y)
{
    s32 tile;
    s32 neighborTile;
    s32 kind;

    tile = GetRiverTileFromLand(x, y);
    if (tile < 0)
    {
noTileFits: /* shared exit, needed to match */
        return 0;
    }

    if (tile != 0)
    {
        neighborTile = GetRiverTileFromNeighbors(x, y);
        if (neighborTile == 0)
            goto placeTile; /* needed to match */
        if (neighborTile <= 0)
            goto noTileFits;

        kind = tile & RIVER_TILE_KIND_MASK;
        if (kind == 0x4000)
        {
            SetMapTerrain(x, y, TERRAIN_RIVER);
            SetMapTile(x, y, neighborTile);
        }
        if (kind == 0x2000)
        {
            SetMapTerrain(x, y, TERRAIN_RIVER);
            SetMapTile(x, y, neighborTile);
        }
        if (kind == 0)
        {
            SetMapTerrain(x, y, TERRAIN_RIVER);
            SetMapTile(x, y, neighborTile);
        }
    }
    else
    {
        if (GetRiverTileFromLand(x, y) < 0)
            goto noTileFits;
        tile = GetRiverFallbackFromLand(x, y);
        if (tile == 0)
            goto noTileFits;
        neighborTile = GetRiverTileFromNeighbors(x, y);
        if (neighborTile != 0)
            tile = neighborTile;
        if (tile <= 0)
            goto noTileFits;
placeTile:
        SetMapTerrain(x, y, TERRAIN_RIVER);
        SetMapTile(x, y, tile);
    }

    RefreshAdjacentRivers(x, y);
    if (CountAdjacentRivers(x, y) != 0)
        AddRiverMouths(x, y);
    if (y > 0)
    {
        s32 rowAbove = y - 1;
        if (IsTerrainAt(x, rowAbove, TERRAIN_PLAIN))
        {
            SetMapTile(x, rowAbove, TILE_PLAIN);
            RefreshTileShadows(x, rowAbove);
            if (gMap->terrain[gMap->rowOffsets[y] + x] == TERRAIN_MOUNTAIN)
                PlaceMountain(x, y);
        }
    }
    if (y < gMap->height - 1)
    {
        s32 rowBelow = y + 1;
        if (IsTerrainAt(x, rowBelow, TERRAIN_PLAIN))
            SetLandTileAndRefreshAround(x, rowBelow, TILE_PLAIN);
    }
    RefreshNeighborTiles(x, y);
    SplitForestAroundCell(x, y);
    return 1;
}
