/*
 * Terrain editing for mountains: placing mountains, choosing and refreshing mountain tiles,
 * checking which terrain casts a shadow, and reading a mountain tile height.
 */

#include "map.h"
#include "editor.h"

/* Mountain tile numbers; the height of a mountain is read from these in GetMountainTileHeight. */
enum
{
    TILE_MOUNTAIN_LOW = 2,
    TILE_MOUNTAIN_LOW_ALT = 0x20,
    TILE_MOUNTAIN_TALL = 0x22,
    TILE_MOUNTAIN_TALL_ALT = 0x23
};

/* Recomputes the mountain tiles directly above and below cell x, y. */
void RefreshMountainsAboveAndBelow(s32 x, s32 y)
{
    s32 belowY;
    s32 aboveY;

    if (y > 0)
    {
        aboveY = y - 1;
        if (IsTerrainAt(x, aboveY, TERRAIN_MOUNTAIN) != 0)
        {
            UpdateMountainTiles(x, aboveY);
        }
    }
    if (y < (s32)(gMap->height - 1))
    {
        belowY = y + 1;
        if (IsTerrainAt(x, belowY, TERRAIN_MOUNTAIN) != 0)
        {
            UpdateMountainTiles(x, belowY);
        }
    }
}

/*
 * Puts a mountain on cell x, y, chooses its tile, and refreshes the rivers, river mouths,
 * coasts, reefs and forests around it.
 */
void PlaceMountain(s32 x, s32 y)
{
    if (IsDryLandAt(x, y) == 0)
    {
        SetMapTerrain(x, y, TERRAIN_PLAIN);
    }
    SetMapTerrain(x, y, TERRAIN_MOUNTAIN);
    UpdateMountainTiles(x, y);
    RefreshAdjacentRivers(x, y);
    RemoveInvalidRiverMouthsAroundCell(x, y);
    RefreshNeighborTiles(x, y);
    RemoveInvalidReefsAroundCell(x, y);
    SplitForestAroundCell(x, y);
}

/*
 * Returns 1 if the terrain of cell x, y is a mountain, wood or property, which shades the plain
 * to its right.
 */
s32 CastsShadowAt(s32 x, s32 y)
{
    switch (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]))
    {
    case TERRAIN_MOUNTAIN:
    case TERRAIN_WOOD:
    case TERRAIN_CITY:
    case TERRAIN_HQ:
    case TERRAIN_AIRPORT:
    case TERRAIN_PORT:
    case TERRAIN_BASE:
        return 1;
    }
    return 0;
}

/*
 * Chooses the tile of the mountain at x, y from the cells above and below, and updates the cells
 * it touches: peak on the plain above, joined mountains, shaded plain on the right.
 */
void UpdateMountainTiles(s32 x, s32 y)
{
    s32 neighborY;

    do
    {
        do
        {
            do
            {
                neighborY = y - 1;
            } while (0);
        } while (0);
    } while (0);
    if (IsTerrainAt(x, neighborY, TERRAIN_PLAIN) == 0 && IsTerrainAt(x, neighborY, TERRAIN_MOUNTAIN) == 0)
    {
        do
        {
            do
            {
                do
                {
                    neighborY = y + 1;
                } while (0);
            } while (0);
        } while (0);
        if (IsTerrainAt(x, neighborY, TERRAIN_MOUNTAIN) != 0)
        {
            SetMapTile(x, y, TILE_MOUNTAIN_LOW);
            if (IsTerrainAt(x, y + 2, TERRAIN_MOUNTAIN) != 0)
                SetMapTile(x, neighborY, TILE_MOUNTAIN_TALL);
            else
                SetMapTile(x, neighborY, TILE_MOUNTAIN_TALL_ALT);
        }
        else
        {
            SetMapTile(x, y, TILE_MOUNTAIN_LOW_ALT);
        }
    }
    else
    {
        do
        {
            do
            {
                do
                {
                    neighborY = y - 1;
                } while (0);
            } while (0);
        } while (0);
        if (IsTerrainAt(x, neighborY, TERRAIN_PLAIN) != 0)
        {
            SetMapTile(x, neighborY, CastsShadowAt(x - 1, neighborY) ? 3 : 0x43);
            if (IsTerrainAt(x, neighborY, TERRAIN_MOUNTAIN) != 0)
            {
                if (IsTerrainAt(x, y - 2, TERRAIN_MOUNTAIN) == 0 && IsTerrainAt(x, y - 2, TERRAIN_PLAIN) == 0)
                    SetMapTile(x, neighborY, TILE_MOUNTAIN_LOW);
                else
                    SetMapTile(x, neighborY, TILE_MOUNTAIN_TALL);
            }
            do
            {
                do
                {
                    do
                    {
                        neighborY = y + 1;
                    } while (0);
                } while (0);
            } while (0);
            if (IsTerrainAt(x, neighborY, TERRAIN_MOUNTAIN) != 0)
            {
                SetMapTile(x, y, TILE_MOUNTAIN_TALL);
                if (IsTerrainAt(x, y + 2, TERRAIN_MOUNTAIN) != 0)
                    SetMapTile(x, neighborY, TILE_MOUNTAIN_TALL);
                else
                    SetMapTile(x, neighborY, TILE_MOUNTAIN_TALL_ALT);
            }
            else
            {
                SetMapTile(x, y, TILE_MOUNTAIN_TALL_ALT);
            }
        }
        else
        {
            if (IsTerrainAt(x, y - 2, TERRAIN_MOUNTAIN) == 0 && IsTerrainAt(x, y - 2, TERRAIN_PLAIN) == 0)
                SetMapTile(x, neighborY, TILE_MOUNTAIN_LOW);
            else
                SetMapTile(x, neighborY, TILE_MOUNTAIN_TALL);
            do
            {
                do
                {
                    do
                    {
                        neighborY = y + 1;
                    } while (0);
                } while (0);
            } while (0);
            if (IsTerrainAt(x, neighborY, TERRAIN_MOUNTAIN) != 0)
            {
                SetMapTile(x, y, TILE_MOUNTAIN_TALL);
                if (IsTerrainAt(x, y + 2, TERRAIN_MOUNTAIN) != 0)
                    SetMapTile(x, neighborY, TILE_MOUNTAIN_TALL);
                else
                    SetMapTile(x, neighborY, TILE_MOUNTAIN_TALL_ALT);
            }
            else
            {
                SetMapTile(x, y, TILE_MOUNTAIN_TALL_ALT);
            }
        }
    }

    if (x < gMap->width - 2)
    {
        x++;
        if (IsTerrainAt(x, y, TERRAIN_PLAIN) != 0)
        {
            if (y < gMap->height - 1)
            {
                if (IsTerrainAt(x, neighborY, TERRAIN_MOUNTAIN) != 0)
                    SetMapTile(x, y, 3);
                else
                    SetMapTile(x, y, 0x21);
            }
        }
    }
}

/*
 * Returns 0 if the tile of cell x, y is a low mountain (2 or 0x20), 1 if it is a tall one
 * reaching into the cell above (0x22 or 0x23), or -1 for any other tile.
 */
s32 GetMountainTileHeight(s32 x, s32 y)
{
    s32 tile;

    tile = gMap->tiles[gMap->rowOffsets[y] + x];
    if (tile == TILE_MOUNTAIN_LOW || tile == TILE_MOUNTAIN_LOW_ALT)
        return 0;
    else if (tile == TILE_MOUNTAIN_TALL || tile == TILE_MOUNTAIN_TALL_ALT)
        return 1;
    else
        return -1;
}

/*
 * Switches the mountain at x, y between its low and tall drawings and adjusts the tile above to
 * match.
 */
void ToggleMountainHeight(s32 x, s32 y)
{
    s32 tile;

    tile = gMap->tiles[gMap->rowOffsets[y] + x];
    if (GetMountainTileHeight(x, y) == 0)
    {
        if (y <= 0)
            return;
        if (IsTerrainAt(x, y - 1, TERRAIN_PLAIN) != 0)
        {
            switch (GetMountainTileHeight(x, y - 1))
            {
            case 0:
                tile = TILE_MOUNTAIN_LOW;
                break;
            case 1:
                tile = TILE_MOUNTAIN_TALL;
                break;
            case -1:
                tile = 3;
                break;
            default:
                goto skipAboveUpdate1;
            }
            SetMapTile(x, y - 1, tile);
            tile = GetTileShadowVariant(x, y - 1, tile);
            SetMapTile(x, y - 1, tile);
skipAboveUpdate1:
            switch (GetMountainTileHeight(x, y + 1))
            {
            case 1:
                tile = TILE_MOUNTAIN_TALL;
                break;
            case 0:
                tile = TILE_MOUNTAIN_TALL_ALT;
                break;
            case -1:
                tile = TILE_MOUNTAIN_TALL_ALT;
                break;
            default:
                tile = -1;
                break;
            }
            SetMapTile(x, y, tile);
        }
        else if (IsTerrainAt(x, y - 1, TERRAIN_MOUNTAIN) != 0)
        {
            switch (GetMountainTileHeight(x, y - 1))
            {
            case 0:
                tile = TILE_MOUNTAIN_LOW;
                break;
            case 1:
                tile = TILE_MOUNTAIN_TALL;
                break;
            case -1:
                tile = 3;
                break;
            default:
                goto skipAboveUpdate2;
            }
            SetMapTile(x, y - 1, tile);
            tile = GetTileShadowVariant(x, y - 1, tile);
            SetMapTile(x, y - 1, tile);
skipAboveUpdate2:
            switch (GetMountainTileHeight(x, y + 1))
            {
            case 1:
                tile = TILE_MOUNTAIN_TALL;
                break;
            case 0:
                tile = TILE_MOUNTAIN_TALL_ALT;
                break;
            case -1:
                tile = TILE_MOUNTAIN_TALL_ALT;
                break;
            default:
                tile = -1;
                break;
            }
            SetMapTile(x, y, tile);
        }
    }
    else if (tile == TILE_MOUNTAIN_TALL_ALT)
    {
        if (IsTerrainAt(x, y - 1, TERRAIN_MOUNTAIN) == 0)
        {
            SetMapTile(x, y - 1, 1);
            if (x > 0 && CastsShadowAt(x - 1, y - 1) != 0)
                SetMapTile(x, y - 1, 0x21);
            SetMapTile(x, y, TILE_MOUNTAIN_LOW_ALT);
            tile = GetTileShadowVariantIgnoringBelow(x, y - 1, 1);
            SetMapTile(x, y - 1, tile);
        }
        else
        {
            u16 above = gMap->tiles[gMap->rowOffsets[y - 1] + x];

            if (above == TILE_MOUNTAIN_LOW_ALT || above == TILE_MOUNTAIN_LOW)
                SetMapTile(x, y - 1, TILE_MOUNTAIN_LOW_ALT);
            else
                SetMapTile(x, y - 1, TILE_MOUNTAIN_TALL_ALT);
            SetMapTile(x, y, TILE_MOUNTAIN_LOW_ALT);
        }
    }
    else if (tile == TILE_MOUNTAIN_TALL)
    {
        if (IsTerrainAt(x, y - 1, TERRAIN_PLAIN) != 0)
        {
            if (x > 0 && CastsShadowAt(x - 1, y - 1) != 0)
                tile = 0x21;
            else
                tile = 1;
            SetMapTile(x, y - 1, tile);
            tile = GetTileShadowVariantIgnoringBelow(x, y - 1, 1);
            SetMapTile(x, y - 1, tile);
        }
        else if (IsTerrainAt(x, y - 1, TERRAIN_MOUNTAIN) != 0)
        {
            SetMapTile(x, y - 1,
                       GetMountainTileHeight(x, y - 1) == 0 ? TILE_MOUNTAIN_LOW_ALT : TILE_MOUNTAIN_TALL_ALT);
        }
        switch (GetMountainTileHeight(x, y + 1))
        {
        case 0:
        default:
            tile = TILE_MOUNTAIN_LOW_ALT;
            break;
        case 1:
            tile = TILE_MOUNTAIN_LOW;
            break;
        }
        SetMapTile(x, y, tile);
    }
}
