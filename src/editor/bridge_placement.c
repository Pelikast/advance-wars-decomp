/*
 * Editor bridge placement: decides where bridges and roads over rivers go, using the terrain,
 * rivers and neighbouring bridges around a cell.
 */

#include "map.h"
#include "editor.h"

/* bridge tiles placed by the editor: horizontal or vertical, over a river or over the sea */
enum
{
    TILE_RIVER_BRIDGE_H = 0x13,
    TILE_RIVER_BRIDGE_V = 0x16,
    TILE_SEA_BRIDGE_H = 0x14,
    TILE_SEA_BRIDGE_V = 0x36
};

/* bits of the neighbour masks returned by GetRiverNeighborMask and GetCoastalLandNeighborMask */
enum
{
    NEIGHBOR_UP = 8,
    NEIGHBOR_LEFT = 4,
    NEIGHBOR_RIGHT = 2,
    NEIGHBOR_DOWN = 1,
    NEIGHBOR_NONE = 0
};

/*
 * Returns 0 if the tile at cell x, y is one of the two river bridge tiles, otherwise 1; it does not
 * check that the cell is a bridge, which is left to the caller.
 */
s32 IsSeaBridgeTileAt(s32 x, s32 y)
{
    u16 tile;

    tile = gMap->tiles[gMap->rowOffsets[y] + x];
    if (tile == TILE_RIVER_BRIDGE_H || tile == TILE_RIVER_BRIDGE_V)
        return 0;
    return 1;
}

/*
 * Returns a 4-bit mask of the neighbours of cell x, y that are river or a bridge continuing a
 * river: 8 = above, 4 = left, 2 = right, 1 = below.
 */
s32 GetRiverNeighborMask(s32 x, s32 y)
{
    s32 mask;

    mask = 0;
    if (y > 0)
    {
        mask = IsRiverOrRiverBridgeAt(x, y - 1) * NEIGHBOR_UP;
    }
    if (x > 0)
    {
        mask |= IsRiverOrRiverBridgeAt(x - 1, y) * NEIGHBOR_LEFT;
    }
    if (x < gMap->width - 1)
    {
        mask |= IsRiverOrRiverBridgeAt(x + 1, y) * NEIGHBOR_RIGHT;
    }
    if (y < gMap->height - 1)
    {
        mask |= IsRiverOrRiverBridgeAt(x, y + 1) * NEIGHBOR_DOWN;
    }
    return mask;
}

/*
 * Returns a 4-bit mask of the neighbours of cell x, y that count as land for coasts and bridges:
 * 8 = above, 4 = left, 2 = right, 1 = below.
 */
s32 GetCoastalLandNeighborMask(s32 x, s32 y)
{
    s32 mask;

    mask = 0;
    if (y > 0)
    {
        mask = IsCoastalLandAt(x, y - 1) * NEIGHBOR_UP;
    }
    if (x > 0)
    {
        mask |= IsCoastalLandAt(x - 1, y) * NEIGHBOR_LEFT;
    }
    if (x < gMap->width - 1)
    {
        mask |= IsCoastalLandAt(x + 1, y) * NEIGHBOR_RIGHT;
    }
    if (y < gMap->height - 1)
    {
        mask |= IsCoastalLandAt(x, y + 1) * NEIGHBOR_DOWN;
    }
    return mask;
}

/*
 * Returns the sea bridge tile that would extend a neighbouring bridge into cell x, y: the
 * vertical tile if a vertical one lies above or below, the horizontal tile if a horizontal one
 * lies left or right, or -1 if there is none.
 */
s32 GetAdjacentSeaBridgeTile(s32 x, s32 y)
{
    if (y < gMap->height - 1 && gMap->tiles[gMap->rowOffsets[y + 1] + x] == TILE_SEA_BRIDGE_V)
        return TILE_SEA_BRIDGE_V;
    if (y > 0 && gMap->tiles[gMap->rowOffsets[y - 1] + x] == TILE_SEA_BRIDGE_V)
        return TILE_SEA_BRIDGE_V;

    if (x < gMap->width - 1)
    {
        s32 rightOffset = gMap->rowOffsets[y] + 1;

        if (gMap->tiles[rightOffset + x] == TILE_SEA_BRIDGE_H)
            return TILE_SEA_BRIDGE_H;
    }
    if (x > 0)
    {
        s32 leftOffset = gMap->rowOffsets[y] - 1;

        if (gMap->tiles[leftOffset + x] == TILE_SEA_BRIDGE_H)
            return TILE_SEA_BRIDGE_H;
    }

    return -1;
}

/*
 * When the river bridge at x, y has no river neighbour and lies side by side with a parallel
 * bridge, turns both so that they form one continuous bridge.
 */
void AlignAdjacentRiverBridges(s32 x, s32 y)
{
    s32 tile;

    if (GetRiverNeighborMask(x, y))
        return;
    tile = gMap->tiles[gMap->rowOffsets[y] + x];
    if (tile == TILE_RIVER_BRIDGE_H)
    {
        if (y > 0)
        {
            if (gMap->tiles[gMap->rowOffsets[y - 1] + x] == TILE_RIVER_BRIDGE_H)
            {
                SetMapTile(x, y, TILE_RIVER_BRIDGE_V);
                SetMapTile(x, y - 1, TILE_RIVER_BRIDGE_V);
            }
        }
        if (y < gMap->height - 1)
        {
            if (gMap->tiles[gMap->rowOffsets[y + 1] + x] == TILE_RIVER_BRIDGE_H)
            {
                SetMapTile(x, y, TILE_RIVER_BRIDGE_V);
                SetMapTile(x, y + 1, TILE_RIVER_BRIDGE_V);
            }
        }
    }
    else if (tile == TILE_RIVER_BRIDGE_V)
    {
        if (x > 0)
        {
            s32 leftOffset = gMap->rowOffsets[y] - 1;

            if (gMap->tiles[leftOffset + x] == TILE_RIVER_BRIDGE_V)
            {
                SetMapTile(x, y, TILE_RIVER_BRIDGE_H);
                SetMapTile(x - 1, y, TILE_RIVER_BRIDGE_H);
            }
        }
        if (x < gMap->width - 1)
        {
            s32 rightOffset = gMap->rowOffsets[y] + 1;

            if (gMap->tiles[rightOffset + x] == TILE_RIVER_BRIDGE_V)
            {
                SetMapTile(x, y, TILE_RIVER_BRIDGE_H);
                SetMapTile(x + 1, y, TILE_RIVER_BRIDGE_H);
            }
        }
    }
}

/*
 * Puts a bridge on cell x, y if it is sea, shoal, reef or river and the surroundings allow it,
 * choosing the horizontal or vertical tile from nearby land, rivers and bridges.
 */
void PlaceBridge(s32 x, s32 y)
{
    s32 terrain;
    s32 tile;
    s32 neighborMask;

    terrain = gMap->terrain[gMap->rowOffsets[y] + x];
    if (terrain == TERRAIN_SEA || terrain == TERRAIN_SHOAL || terrain == TERRAIN_REEF)
    {
        switch (GetCoastalLandNeighborMask(x, y))
        {
        case NEIGHBOR_DOWN:
        case NEIGHBOR_UP:
            switch (GetRiverNeighborMask(x, y))
            {
            case NEIGHBOR_RIGHT:
            case NEIGHBOR_LEFT:
            case NEIGHBOR_LEFT | NEIGHBOR_RIGHT:
                goto placeHorizontalBridge;
            }
            /* fall through: no river across, so the bridge goes the other way */
        case NEIGHBOR_UP | NEIGHBOR_DOWN:
            RemovePropertyAt(x, y);
            if (terrain == TERRAIN_SHOAL)
                PlaceSea(x, y);
            SetMapTerrain(x, y, TERRAIN_BRIDGE);
            SetMapTile(x, y, TILE_SEA_BRIDGE_V);
            RefreshNeighborTiles(x, y);
            break;
        case NEIGHBOR_RIGHT:
        case NEIGHBOR_LEFT:
            switch (GetRiverNeighborMask(x, y))
            {
            case NEIGHBOR_DOWN:
            case NEIGHBOR_UP:
            case NEIGHBOR_UP | NEIGHBOR_DOWN:
                RemovePropertyAt(x, y);
                if (terrain == TERRAIN_SHOAL)
                    PlaceSea(x, y);
                SetMapTerrain(x, y, TERRAIN_BRIDGE);
                SetMapTile(x, y, TILE_SEA_BRIDGE_V);
                RefreshNeighborTiles(x, y);
                break;
            default:
                goto placeHorizontalBridge;
            }
            break;
        case NEIGHBOR_UP | NEIGHBOR_RIGHT | NEIGHBOR_DOWN:
        case NEIGHBOR_UP | NEIGHBOR_LEFT | NEIGHBOR_DOWN:
            RemovePropertyAt(x, y);
            if (terrain == TERRAIN_SHOAL)
                PlaceSea(x, y);
            SetMapTerrain(x, y, TERRAIN_BRIDGE);
            SetMapTile(x, y, TILE_SEA_BRIDGE_V);
            RefreshNeighborTiles(x, y);
            break;
        case NEIGHBOR_LEFT | NEIGHBOR_RIGHT:
        case NEIGHBOR_LEFT | NEIGHBOR_RIGHT | NEIGHBOR_DOWN:
        case NEIGHBOR_UP | NEIGHBOR_LEFT | NEIGHBOR_RIGHT:
placeHorizontalBridge: /* shared by every direction that gives a horizontal bridge */
            RemovePropertyAt(x, y);
            if (terrain == TERRAIN_SHOAL)
                PlaceSea(x, y);
            SetMapTerrain(x, y, TERRAIN_BRIDGE);
            SetMapTile(x, y, TILE_SEA_BRIDGE_H);
            RefreshNeighborTiles(x, y);
            break;
        case NEIGHBOR_DOWN | NEIGHBOR_RIGHT:
        case NEIGHBOR_DOWN | NEIGHBOR_LEFT:
        case NEIGHBOR_UP | NEIGHBOR_RIGHT:
        case NEIGHBOR_UP | NEIGHBOR_LEFT:
            break;
        default:
            /* open water or land on all sides: only extend a bridge that is already there */
            if (terrain == TERRAIN_SHOAL)
            {
                RemovePropertyAt(x, y);
                PlaceSea(x, y);
            }
            tile = GetAdjacentSeaBridgeTile(x, y);
            if (tile > 0)
            {
                RemovePropertyAt(x, y);
                SetMapTerrain(x, y, TERRAIN_BRIDGE);
                SetMapTile(x, y, tile);
            }
            break;
        }
    }
    else if (IsInlandRiverAt(x, y))
    {
        tile = 0;
        switch (GetRiverNeighborMask(x, y))
        {
        case NEIGHBOR_NONE:
        case NEIGHBOR_UP:
        case NEIGHBOR_UP | NEIGHBOR_DOWN:
            neighborMask = GetCoastalLandNeighborMask(x, y);
            if (neighborMask & (NEIGHBOR_LEFT | NEIGHBOR_RIGHT))
            {
                tile = TILE_RIVER_BRIDGE_H;
                break;
            }
            if (x > 0)
            {
                s32 leftOffset = gMap->rowOffsets[y] - 1;

                if (gMap->terrain[leftOffset + x] == TERRAIN_BRIDGE)
                {
                    tile = TILE_RIVER_BRIDGE_H;
                    break;
                }
            }
            if (x < gMap->width - 1)
            {
                s32 rightOffset = gMap->rowOffsets[y] + 1;

                if (gMap->terrain[rightOffset + x] == TERRAIN_BRIDGE)
                    tile = TILE_RIVER_BRIDGE_H;
            }
            break;
        case NEIGHBOR_RIGHT:
        case NEIGHBOR_LEFT:
        case NEIGHBOR_LEFT | NEIGHBOR_RIGHT:
            neighborMask = GetCoastalLandNeighborMask(x, y);
            if (neighborMask & (NEIGHBOR_UP | NEIGHBOR_DOWN))
                tile = TILE_RIVER_BRIDGE_V;
            else if ((y > 0 && gMap->terrain[gMap->rowOffsets[y - 1] + x] == TERRAIN_BRIDGE)
                     || (y < gMap->height - 1
                         && gMap->terrain[gMap->rowOffsets[y + 1] + x] == TERRAIN_BRIDGE))
                tile = TILE_RIVER_BRIDGE_V;
            break;
        case NEIGHBOR_DOWN:
        case NEIGHBOR_DOWN | NEIGHBOR_RIGHT:
        case NEIGHBOR_DOWN | NEIGHBOR_LEFT:
        case NEIGHBOR_DOWN | NEIGHBOR_LEFT | NEIGHBOR_RIGHT:
            break;
        }
        if (tile > 0)
        {
            RemovePropertyAt(x, y);
            SetMapTerrain(x, y, TERRAIN_BRIDGE);
            SetMapTile(x, y, tile);
        }
    }
}

/*
 * Used when placing a road: if cell x, y is a river (not a river mouth) with land on a suitable
 * side, puts a bridge there in the direction that crosses the river.
 */
void PlaceRoadBridgeOverRiver(s32 x, s32 y)
{
    s32 tile;
    s32 neighborMask;

    if (IsInlandRiverAt(x, y))
    {
        tile = 0;
        switch (GetRiverNeighborMask(x, y))
        {
        case NEIGHBOR_NONE:
        case NEIGHBOR_UP:
        case NEIGHBOR_UP | NEIGHBOR_DOWN:
            neighborMask = GetCoastalLandNeighborMask(x, y);
            if (neighborMask & (NEIGHBOR_LEFT | NEIGHBOR_RIGHT))
                tile = TILE_RIVER_BRIDGE_H;
            break;
        case NEIGHBOR_RIGHT:
        case NEIGHBOR_LEFT:
        case NEIGHBOR_LEFT | NEIGHBOR_RIGHT:
            neighborMask = GetCoastalLandNeighborMask(x, y);
            if (neighborMask & (NEIGHBOR_UP | NEIGHBOR_DOWN))
                tile = TILE_RIVER_BRIDGE_V;
            break;
        }
        if (tile > 0)
        {
            RemovePropertyAt(x, y);
            SetMapTerrain(x, y, TERRAIN_BRIDGE);
            SetMapTile(x, y, tile);
            RefreshNeighborTiles(x, y);
        }
    }
}

/*
 * Returns 1 if a bridge can be placed on cell x, y or is already there, else 0; follows the same
 * rules as PlaceBridge.
 */
s32 CanPlaceBridgeAt(s32 x, s32 y)
{
    u8 terrain;
    s32 tile;
    s32 neighborMask;

    terrain = gMap->terrain[gMap->rowOffsets[y] + x];
    if (terrain == TERRAIN_BRIDGE)
        goto canPlace; /* one shared success exit: needed to match */
    if (terrain == TERRAIN_SEA || terrain == TERRAIN_SHOAL || terrain == TERRAIN_REEF)
    {
        switch (GetCoastalLandNeighborMask(x, y))
        {
        case NEIGHBOR_DOWN:
        case NEIGHBOR_RIGHT:
        case NEIGHBOR_LEFT:
        case NEIGHBOR_UP:
            /* rivers only change the direction of the bridge: the result is not used */
            GetRiverNeighborMask(x, y);
            goto canPlace;
        case NEIGHBOR_DOWN | NEIGHBOR_RIGHT:
        case NEIGHBOR_DOWN | NEIGHBOR_LEFT:
        case NEIGHBOR_UP | NEIGHBOR_RIGHT:
        case NEIGHBOR_UP | NEIGHBOR_LEFT:
            break;
        case NEIGHBOR_LEFT | NEIGHBOR_RIGHT:
        case NEIGHBOR_LEFT | NEIGHBOR_RIGHT | NEIGHBOR_DOWN:
        case NEIGHBOR_UP | NEIGHBOR_DOWN:
        case NEIGHBOR_UP | NEIGHBOR_RIGHT | NEIGHBOR_DOWN:
        case NEIGHBOR_UP | NEIGHBOR_LEFT | NEIGHBOR_DOWN:
        case NEIGHBOR_UP | NEIGHBOR_LEFT | NEIGHBOR_RIGHT:
            goto canPlace;
        default:
            tile = GetAdjacentSeaBridgeTile(x, y);
            if (tile > 0)
                goto canPlace;
            break;
        }
    }
    else if (IsInlandRiverAt(x, y))
    {
        tile = 0;
        switch (GetRiverNeighborMask(x, y))
        {
        case NEIGHBOR_NONE:
        case NEIGHBOR_UP:
        case NEIGHBOR_UP | NEIGHBOR_DOWN:
            neighborMask = GetCoastalLandNeighborMask(x, y);
            if (neighborMask & (NEIGHBOR_LEFT | NEIGHBOR_RIGHT))
                goto canPlace;
            if (x > 0)
            {
                s32 leftOffset = gMap->rowOffsets[y] - 1;

                if (gMap->terrain[leftOffset + x] == TERRAIN_BRIDGE)
                    goto canPlace;
            }
            if (x < gMap->width - 1)
            {
                s32 rightOffset = gMap->rowOffsets[y] + 1;

                if (gMap->terrain[rightOffset + x] != TERRAIN_BRIDGE)
                    break;
                goto canPlace;
            }
            break;
        case NEIGHBOR_RIGHT:
        case NEIGHBOR_LEFT:
        case NEIGHBOR_LEFT | NEIGHBOR_RIGHT:
            neighborMask = GetCoastalLandNeighborMask(x, y);
            if (neighborMask & (NEIGHBOR_UP | NEIGHBOR_DOWN))
                goto canPlace;
            if ((y > 0 && gMap->terrain[gMap->rowOffsets[y - 1] + x] == TERRAIN_BRIDGE)
                || (y < gMap->height - 1 && gMap->terrain[gMap->rowOffsets[y + 1] + x] == TERRAIN_BRIDGE))
                tile = TILE_RIVER_BRIDGE_V;
            break;
        }
        if (tile > 0)
        {
canPlace:
            return 1;
        }
    }
    return 0;
}
