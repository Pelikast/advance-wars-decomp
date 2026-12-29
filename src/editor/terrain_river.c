/*
 * River and river mouth tiles for the map editor: choosing the river tile that fits a cell from
 * the land or rivers around it, placing river mouths where rivers meet water, and cleaning them up.
 */

#include "map.h"
#include "editor.h"

#define TILE_PLAIN             1
#define TILE_SEA               0x2A
#define TILE_RIVER_HORIZONTAL  0x39
#define TILE_RIVER_VERTICAL    0x18
#define TILE_RIVER_MOUTH_WEST  0x11D
#define TILE_RIVER_MOUTH_EAST  0xFD
#define TILE_RIVER_MOUTH_NORTH 0xFC
#define TILE_RIVER_MOUTH_SOUTH 0x11C

/* Lookup tables of river tile numbers indexed by a mask of the land or river cells around a cell. */
extern s16 gRiverTileByNeighborMask[];
extern s16 gRiverFallbackByLandMask[];

/* Side of a cell and its flanks to count land on: left and right columns, up and down rows. */
enum
{
    SIDE_LEFT = 0,
    SIDE_RIGHT = 1,
    SIDE_UP = 2,
    SIDE_DOWN = 4
};

/*
 * If cell x, y holds a straight river tile (horizontal or vertical), turns the water cells at its
 * two ends into river mouths when no land is in the way, and re-places a shoal next to a new mouth
 * so that its tile fits.
 */
void AddRiverMouths(s32 x, s32 y)
{
    s32 tile = gMap->tiles[gMap->rowOffsets[y] + x];

    if (tile == TILE_RIVER_HORIZONTAL)
    {
        if (x > 0)
        {
            s32 nx = x - 1;

            if (IsLandOrRiverAt(nx, y) == 0 && gMap->tiles[gMap->rowOffsets[y] + x] == TILE_RIVER_HORIZONTAL
                && CountCoastalLandOnSide(nx, y, 0) == 0)
            {
                s32 idx;

                SetMapTerrain(nx, y, TERRAIN_RIVER);
                SetMapTile(nx, y, TILE_RIVER_MOUTH_WEST);
                idx = gMap->rowOffsets[y - 1] - 1;
                if (gMap->terrain[idx + x] == TERRAIN_SHOAL)
                    PlaceShoal(nx, y - 1);
            }
        }
        if (x < gMap->width - 1)
        {
            s32 nx = x + 1;

            if (IsLandOrRiverAt(nx, y) == 0 && gMap->tiles[gMap->rowOffsets[y] + x] == TILE_RIVER_HORIZONTAL
                && CountCoastalLandOnSide(nx, y, 1) == 0)
            {
                s32 idx;

                SetMapTerrain(nx, y, TERRAIN_RIVER);
                SetMapTile(nx, y, TILE_RIVER_MOUTH_EAST);
                idx = gMap->rowOffsets[y - 1] + 1;
                if (gMap->terrain[idx + x] == TERRAIN_SHOAL)
                    PlaceShoal(nx, y - 1);
            }
        }
    }
    if (tile == TILE_RIVER_VERTICAL)
    {
        if (y > 0)
        {
            s32 ny = y - 1;

            if (IsLandOrRiverAt(x, ny) == 0 && gMap->tiles[gMap->rowOffsets[y] + x] == TILE_RIVER_VERTICAL
                && CountCoastalLandOnSide(x, ny, 2) == 0)
            {
                s32 idx;

                SetMapTerrain(x, ny, TERRAIN_RIVER);
                SetMapTile(x, ny, TILE_RIVER_MOUTH_NORTH);
                idx = gMap->rowOffsets[ny] - 1;
                if (gMap->terrain[idx + x] == TERRAIN_SHOAL)
                    PlaceShoal(x - 1, ny);
            }
        }
        if (y < gMap->height - 1)
        {
            s32 ny = y + 1;

            if (IsLandOrRiverAt(x, ny) == 0 && gMap->tiles[gMap->rowOffsets[y] + x] == TILE_RIVER_VERTICAL
                && CountCoastalLandOnSide(x, ny, 4) == 0)
            {
                s32 idx;

                SetMapTerrain(x, ny, TERRAIN_RIVER);
                SetMapTile(x, ny, TILE_RIVER_MOUTH_SOUTH);
                idx = gMap->rowOffsets[ny] - 1;
                if (gMap->terrain[idx + x] == TERRAIN_SHOAL)
                    PlaceShoal(x - 1, ny);
            }
        }
    }
}

/* Turns each of the four cells next to x, y into plain if it is an inland river. */
void ReplaceAdjacentRiversWithPlain(s32 x, s32 y)
{
    s32 upRow;
    s32 downRow;
    s32 leftColumn;
    s32 rightColumn;

    if (y > 0)
    {
        upRow = y - 1;
        if (IsInlandRiverAt(x, upRow) != 0)
        {
            SetMapTerrain(x, upRow, TERRAIN_PLAIN);
            SetMapTile(x, upRow, TILE_PLAIN);
        }
    }
    if (y < gMap->height - 1)
    {
        downRow = y + 1;
        if (IsInlandRiverAt(x, downRow) != 0)
        {
            SetMapTerrain(x, downRow, TERRAIN_PLAIN);
            SetMapTile(x, downRow, TILE_PLAIN);
        }
    }
    if (x > 0)
    {
        leftColumn = x - 1;
        if (IsInlandRiverAt(leftColumn, y) != 0)
        {
            SetMapTerrain(leftColumn, y, TERRAIN_PLAIN);
            SetMapTile(leftColumn, y, TILE_PLAIN);
        }
    }
    if (x < gMap->width - 1)
    {
        rightColumn = x + 1;
        if (IsInlandRiverAt(rightColumn, y) != 0)
        {
            SetMapTerrain(rightColumn, y, TERRAIN_PLAIN);
            SetMapTile(rightColumn, y, TILE_PLAIN);
        }
    }
}

/*
 * Makes cell x, y a river with the tile chosen by ChooseRiverTile, or does nothing if that tile is
 * not positive.
 */
void SetRiverIfTileValid(s32 x, s32 y)
{
    s32 tile;

    tile = ChooseRiverTile(x, y);
    if (tile > 0)
    {
        SetMapTerrain(x, y, TERRAIN_RIVER);
        SetMapTile(x, y, tile);
    }
}

/*
 * For the four cells next to x, y, recomputes the tile of rivers and turns back into sea the river
 * mouths that the surrounding land no longer allows.
 */
void RefreshAdjacentRiversAndMouths(s32 x, s32 y)
{
    s32 tile;

    if (y > 0)
    {
        s32 ny = y - 1;

        if (IsInlandRiverAt(x, ny))
        {
            tile = ChooseRiverTile(x, ny);
            if (tile > 0)
            {
                SetMapTerrain(x, ny, TERRAIN_RIVER);
                SetMapTile(x, ny, tile);
            }
        }
        else if (IsRiverMouthAt(x, ny) && !GetRiverMouthTileFromLand(x, ny))
        {
            SetMapTerrain(x, ny, TERRAIN_SEA);
            SetMapTile(x, ny, TILE_SEA);
        }
    }
    if (y < gMap->height - 1)
    {
        s32 ny = y + 1;

        if (IsInlandRiverAt(x, ny))
        {
            tile = ChooseRiverTile(x, ny);
            if (tile > 0)
            {
                SetMapTerrain(x, ny, TERRAIN_RIVER);
                SetMapTile(x, ny, tile);
            }
        }
        else if (IsRiverMouthAt(x, ny) && !GetRiverMouthTileFromLand(x, ny))
        {
            SetMapTerrain(x, ny, TERRAIN_SEA);
            SetMapTile(x, ny, TILE_SEA);
        }
    }
    if (x > 0)
    {
        s32 nx = x - 1;

        if (IsInlandRiverAt(nx, y))
        {
            tile = ChooseRiverTile(nx, y);
            if (tile > 0)
            {
                SetMapTerrain(nx, y, TERRAIN_RIVER);
                SetMapTile(nx, y, tile);
            }
        }
        else if (IsRiverMouthAt(nx, y) && !GetRiverMouthTileFromLand(nx, y))
        {
            SetMapTerrain(nx, y, TERRAIN_SEA);
            SetMapTile(nx, y, TILE_SEA);
        }
    }
    if (x < gMap->width - 1)
    {
        s32 nx = x + 1;

        if (IsInlandRiverAt(nx, y))
        {
            tile = ChooseRiverTile(nx, y);
            if (tile > 0)
            {
                SetMapTerrain(nx, y, TERRAIN_RIVER);
                SetMapTile(nx, y, tile);
            }
        }
        else if (IsRiverMouthAt(nx, y) && !GetRiverMouthTileFromLand(nx, y))
        {
            SetMapTerrain(nx, y, TERRAIN_SEA);
            SetMapTile(nx, y, TILE_SEA);
        }
    }
}

/*
 * Recomputes the tile of the rivers in the four cells next to x, y and adds river mouths where
 * they meet water; if no river tile fits, the cell gets the plain tile.
 */
void RefreshAdjacentRivers(s32 x, s32 y)
{
    s32 adjacent;
    s32 tile;

    if (y > 0)
    {
        adjacent = y - 1;
        if (IsInlandRiverAt(x, adjacent) != 0)
        {
            tile = GetRiverTileFromNeighbors(x, adjacent);
            if (tile < 0)
            {
                SetTileAndRefreshShadows(x, adjacent, TILE_PLAIN);
            }
            else if (tile > 0)
            {
                SetMapTile(x, adjacent, tile);
                AddRiverMouths(x, adjacent);
            }
        }
    }
    if (y < gMap->height - 1)
    {
        adjacent = y + 1;
        if (IsInlandRiverAt(x, adjacent) != 0)
        {
            tile = GetRiverTileFromNeighbors(x, adjacent);
            if (tile < 0)
            {
                SetTileAndRefreshShadows(x, adjacent, TILE_PLAIN);
            }
            else if (tile > 0)
            {
                SetMapTile(x, adjacent, tile);
                AddRiverMouths(x, adjacent);
            }
        }
    }
    if (x > 0)
    {
        adjacent = x - 1;
        if (IsInlandRiverAt(adjacent, y) != 0)
        {
            tile = GetRiverTileFromNeighbors(adjacent, y);
            if (tile < 0)
            {
                SetTileAndRefreshShadows(adjacent, y, TILE_PLAIN);
            }
            else if (tile > 0)
            {
                SetMapTile(adjacent, y, tile);
                AddRiverMouths(adjacent, y);
            }
        }
    }
    if (x < gMap->width - 1)
    {
        adjacent = x + 1;
        if (IsInlandRiverAt(adjacent, y) != 0)
        {
            tile = GetRiverTileFromNeighbors(adjacent, y);
            if (tile < 0)
            {
                SetTileAndRefreshShadows(adjacent, y, TILE_PLAIN);
            }
            else if (tile > 0)
            {
                SetMapTile(adjacent, y, tile);
                AddRiverMouths(adjacent, y);
            }
        }
    }
}

/*
 * Looks up the river tile entry of cell x, y from which of the eight cells around it are land;
 * returns -1 if the cell is a river mouth or is not land.
 */
s32 GetRiverTileFromLand(s32 x, s32 y)
{
    s32 mask;

    if (IsRiverMouthAt(x, y) || !IsCoastalLandAt(x, y))
        return -1;

    mask = 0;
    if (y > 0)
    {
        if (x > 0)
            mask |= IsCoastalLandAt(x - 1, y - 1) << 8;
        mask |= IsCoastalLandAt(x, y - 1) << 7;
        if (x < gMap->width - 1)
            mask |= IsCoastalLandAt(x + 1, y - 1) << 6;
    }
    if (x > 0)
        mask |= IsCoastalLandAt(x - 1, y) << 5;
    mask |= 1 << 4;
    if (x < gMap->width - 1)
        mask |= IsCoastalLandAt(x + 1, y) << 3;
    if (y < gMap->height - 1)
    {
        if (x > 0)
            mask |= IsCoastalLandAt(x - 1, y + 1) << 2;
        mask |= IsCoastalLandAt(x, y + 1) << 1;
        if (x < gMap->width - 1)
            mask |= IsCoastalLandAt(x + 1, y + 1);
    }
    return gRiverTileByNeighborMask[mask];
}

/*
 * Same lookup from the land around cell x, y, but also accepts a river mouth, whose own cell is
 * then counted as river; callers only check whether the result is positive.
 */
s32 GetRiverMouthTileFromLand(s32 x, s32 y)
{
    s32 mask;

    if (IsLandOrRiverAt(x, y) == 0)
        return -1;
    mask = 0;
    if (y > 0)
    {
        if (x > 0)
            mask |= IsCoastalLandAt(x - 1, y - 1) << 8;
        mask |= IsCoastalLandAt(x, y - 1) << 7;
        if (x < gMap->width - 1)
            mask |= IsCoastalLandAt(x + 1, y - 1) << 6;
    }
    if (x > 0)
        mask |= IsCoastalLandAt(x - 1, y) << 5;
    if (!IsRiverMouthAt(x, y))
        mask |= 1 << 4;
    if (x < gMap->width - 1)
        mask |= IsCoastalLandAt(x + 1, y) << 3;
    if (y < gMap->height - 1)
    {
        if (x > 0)
            mask |= IsCoastalLandAt(x - 1, y + 1) << 2;
        mask |= IsCoastalLandAt(x, y + 1) << 1;
        if (x < gMap->width - 1)
            mask |= IsCoastalLandAt(x + 1, y + 1);
    }
    return gRiverTileByNeighborMask[mask];
}

/*
 * Looks up a second table from which of the eight cells around x, y are land; used to choose or
 * allow a river when the main river table gives 0.
 */
s32 GetRiverFallbackFromLand(s32 x, s32 y)
{
    s32 mask = 0;

    if (y > 0)
    {
        if (x > 0)
            mask |= IsCoastalLandAt(x - 1, y - 1) << 8;
        mask |= IsCoastalLandAt(x, y - 1) << 7;
        if (x < gMap->width - 1)
            mask |= IsCoastalLandAt(x + 1, y - 1) << 6;
    }
    if (x > 0)
        mask |= IsCoastalLandAt(x - 1, y) << 5;
    mask |= 1 << 4;
    if (x < gMap->width - 1)
        mask |= IsCoastalLandAt(x + 1, y) << 3;
    if (y < gMap->height - 1)
    {
        if (x > 0)
            mask |= IsCoastalLandAt(x - 1, y + 1) << 2;
        mask |= IsCoastalLandAt(x, y + 1) << 1;
        if (x < gMap->width - 1)
            mask |= IsCoastalLandAt(x + 1, y + 1);
    }
    return gRiverFallbackByLandMask[mask];
}

/*
 * Returns the river tile that suits cell x, y according to which of the eight cells around it are
 * rivers or bridges linked to a river; 0 means no particular tile and a negative value means none
 * fits.
 */
s32 GetRiverTileFromNeighbors(s32 x, s32 y)
{
    s32 mask = 0;

    if (y > 0)
    {
        if (x > 0)
            mask |= IsRiverOrLinkedBridgeAt(x - 1, y - 1) << 8;
        mask |= IsRiverOrLinkedBridgeAt(x, y - 1) << 7;
        if (x < gMap->width - 1)
            mask |= IsRiverOrLinkedBridgeAt(x + 1, y - 1) << 6;
    }
    if (x > 0)
        mask |= IsRiverOrLinkedBridgeAt(x - 1, y) << 5;
    if (x < gMap->width - 1)
        mask |= IsRiverOrLinkedBridgeAt(x + 1, y) << 3;
    if (y < gMap->height - 1)
    {
        if (x > 0)
            mask |= IsRiverOrLinkedBridgeAt(x - 1, y + 1) << 2;
        mask |= IsRiverOrLinkedBridgeAt(x, y + 1) << 1;
        if (x < gMap->width - 1)
            mask |= IsRiverOrLinkedBridgeAt(x + 1, y + 1);
    }
    return gRiverTileByNeighborMask[mask];
}

/*
 * Counts the land cells among the neighbors of x, y on one side of it and its flanks; side is
 * SIDE_LEFT, SIDE_RIGHT, SIDE_UP or SIDE_DOWN.
 */
s32 CountCoastalLandOnSide(s32 x, s32 y, s32 side)
{
    s32 sum = 0;

    switch (side)
    {
    case SIDE_LEFT:
        if (x > 0)
        {
            s32 nx = x - 1;

            if (y > 0)
                sum = IsCoastalLandAt(nx, y - 1);
            sum += IsCoastalLandAt(nx, y);
            if (y < gMap->height - 1)
                sum += IsCoastalLandAt(nx, y + 1);
        }
        if (y > 0)
            sum += IsCoastalLandAt(x, y - 1);
        if (y < gMap->height - 1)
            sum += IsCoastalLandAt(x, y + 1);
        break;
    case SIDE_RIGHT:
        if (x < gMap->width - 1)
        {
            s32 nx = x + 1;

            if (y > 0)
                sum = IsCoastalLandAt(nx, y - 1);
            sum += IsCoastalLandAt(nx, y);
            if (y < gMap->height - 1)
                sum += IsCoastalLandAt(nx, y + 1);
        }
        if (y > 0)
            sum += IsCoastalLandAt(x, y - 1);
        if (y < gMap->height - 1)
            sum += IsCoastalLandAt(x, y + 1);
        break;
    case SIDE_UP:
        if (y > 0)
        {
            s32 ny = y - 1;

            if (x > 0)
                sum = IsCoastalLandAt(x - 1, ny);
            sum += IsCoastalLandAt(x, ny);
            if (x < gMap->width - 1)
                sum += IsCoastalLandAt(x + 1, ny);
        }
        if (x > 0)
            sum += IsCoastalLandAt(x - 1, y);
        if (x < gMap->width - 1)
            sum += IsCoastalLandAt(x + 1, y);
        break;
    case SIDE_DOWN:
        if (y < gMap->height - 1)
        {
            s32 ny = y + 1;

            if (x > 0)
                sum = IsCoastalLandAt(x - 1, ny);
            sum += IsCoastalLandAt(x, ny);
            if (x < gMap->width - 1)
                sum += IsCoastalLandAt(x + 1, ny);
        }
        if (x > 0)
            sum += IsCoastalLandAt(x - 1, y);
        if (x < gMap->width - 1)
            sum += IsCoastalLandAt(x + 1, y);
        break;
    }
    return sum;
}

/*
 * Checks the eight cells around x, y and turns back into sea each river mouth that no longer fits
 * the land or has no river next to it, then refreshes the rivers beside it.
 */
void RemoveInvalidRiverMouthsAroundCell(s32 x, s32 y)
{
    if (y > 0)
    {
        if (IsRiverMouthAt(x, y - 1))
        {
            if (GetRiverMouthTileFromLand(x, y - 1) < 0 || CountAdjacentRivers(x, y - 1) == 0
                || IsRiverMouthOpenToSea(x, y - 1) == 0)
            {
                SetMapTerrain(x, y - 1, TERRAIN_SEA);
                SetMapTile(x, y - 1, TILE_SEA);
                RefreshAdjacentRiversAndMouths(x, y - 1);
            }
        }
        if (x > 0)
        {
            if (IsRiverMouthAt(x - 1, y - 1))
            {
                if (GetRiverMouthTileFromLand(x - 1, y - 1) <= 0 || CountAdjacentRivers(x - 1, y - 1) == 0
                    || IsRiverMouthOpenToSea(x - 1, y - 1) == 0)
                {
                    SetMapTerrain(x - 1, y - 1, TERRAIN_SEA);
                    SetMapTile(x - 1, y - 1, TILE_SEA);
                    RefreshAdjacentRiversAndMouths(x - 1, y - 1);
                }
            }
        }
        if (x < gMap->width - 1)
        {
            if (IsRiverMouthAt(x + 1, y - 1))
            {
                if (GetRiverMouthTileFromLand(x + 1, y - 1) <= 0 || CountAdjacentRivers(x + 1, y - 1) == 0
                    || IsRiverMouthOpenToSea(x + 1, y - 1) == 0)
                {
                    SetMapTerrain(x + 1, y - 1, TERRAIN_SEA);
                    SetMapTile(x + 1, y - 1, TILE_SEA);
                    RefreshAdjacentRiversAndMouths(x + 1, y - 1);
                }
            }
        }
    }
    if (y < gMap->height - 1)
    {
        if (IsRiverMouthAt(x, y + 1))
        {
            if (GetRiverMouthTileFromLand(x, y + 1) < 0 || CountAdjacentRivers(x, y + 1) == 0
                || IsRiverMouthOpenToSea(x, y + 1) == 0)
            {
                SetMapTerrain(x, y + 1, TERRAIN_SEA);
                SetMapTile(x, y + 1, TILE_SEA);
                RefreshAdjacentRiversAndMouths(x, y + 1);
            }
        }
        if (x > 0)
        {
            if (IsRiverMouthAt(x - 1, y + 1))
            {
                if (GetRiverMouthTileFromLand(x - 1, y + 1) <= 0 || CountAdjacentRivers(x - 1, y + 1) == 0
                    || IsRiverMouthOpenToSea(x - 1, y + 1) == 0)
                {
                    SetMapTerrain(x - 1, y + 1, TERRAIN_SEA);
                    SetMapTile(x - 1, y + 1, TILE_SEA);
                    RefreshAdjacentRiversAndMouths(x - 1, y + 1);
                }
            }
        }
        if (x < gMap->width - 1)
        {
            if (IsRiverMouthAt(x + 1, y + 1))
            {
                if (GetRiverMouthTileFromLand(x + 1, y + 1) <= 0 || CountAdjacentRivers(x + 1, y + 1) == 0
                    || IsRiverMouthOpenToSea(x + 1, y + 1) == 0)
                {
                    SetMapTerrain(x + 1, y + 1, TERRAIN_SEA);
                    SetMapTile(x + 1, y + 1, TILE_SEA);
                    RefreshAdjacentRiversAndMouths(x + 1, y + 1);
                }
            }
        }
    }
    if (x > 0)
    {
        if (IsRiverMouthAt(x - 1, y))
        {
            if (GetRiverMouthTileFromLand(x - 1, y) < 0 || CountAdjacentRivers(x - 1, y) == 0
                || IsRiverMouthOpenToSea(x - 1, y) == 0)
            {
                SetMapTerrain(x - 1, y, TERRAIN_SEA);
                SetMapTile(x - 1, y, TILE_SEA);
                RefreshAdjacentRiversAndMouths(x - 1, y);
            }
        }
    }
    if (x < gMap->width - 1)
    {
        if (IsRiverMouthAt(x + 1, y))
        {
            if (GetRiverMouthTileFromLand(x + 1, y) < 0 || CountAdjacentRivers(x + 1, y) == 0
                || IsRiverMouthOpenToSea(x + 1, y) == 0)
            {
                SetMapTerrain(x + 1, y, TERRAIN_SEA);
                SetMapTile(x + 1, y, TILE_SEA);
                RefreshAdjacentRiversAndMouths(x + 1, y);
            }
        }
    }
}

/*
 * Returns 1 if the land and rivers around cell x, y allow a river there, otherwise 0; used by the
 * map editor. The branches share the return 1, so the labels stay (needed to match).
 */
s32 CanPlaceRiverAt(s32 x, s32 y)
{
    s32 landTile;
    s32 neighborTile;
    s32 highBits;

    landTile = GetRiverTileFromLand(x, y);
    if (landTile >= 0)
    {
        if (landTile != 0)
        {
            neighborTile = GetRiverTileFromNeighbors(x, y);
            if (neighborTile == 0)
                goto yes;
            if (neighborTile > 0)
            {
                highBits = landTile & 0xFE00;
                if (highBits == 0x4000 || highBits == 0x2000 || highBits == 0)
                {
yes:
                    return 1;
                }
            }
        }
        else if (GetRiverTileFromLand(x, y) >= 0)
        {
            landTile = GetRiverFallbackFromLand(x, y);
            if (landTile != 0)
            {
                neighborTile = GetRiverTileFromNeighbors(x, y);
                if (neighborTile != 0)
                    landTile = neighborTile;
                if (landTile > 0)
                    goto yes;
            }
        }
    }
    return 0;
}
