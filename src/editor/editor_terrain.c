/*
 * Map editor terrain placement: open sea, coast, shoals, rivers, bridges, forests, mountains,
 * roads, reefs and properties, with the tile refreshes that keep their edges and shadows valid.
 */

#include "map.h"
#include "editor.h"

#define TILE_PLAIN 1
#define TILE_SEA   0x2A

extern s16 gCoastTiles[];

/* Set in the editor flags when the terrain under the cursor has just been replaced. */
#define MAP_EDITOR_FLAG_PLACED 0x1000

/* Placement sounds, by the group of terrain placed. */
#define SOUND_PLACE_RIVER    0x2d
#define SOUND_PLACE_LAND     0x4b
#define SOUND_PLACE_PROPERTY 0x87
#define SOUND_PLACE_HQ       0x88
#define SOUND_PLACE_ROAD     0x89
#define SOUND_PLACE_WATER    0x8a

/* Sets cell x, y to open sea, unless it is a reef or a bridge over sea; the neighbors are not refreshed. */
void SetCellToOpenSea(s32 x, s32 y)
{
    s32 idx;

    if (!IsSeaBridgeAt(x, y))
    {
        idx = gMap->rowOffsets[y] + x;
        if (gMap->terrain[idx] != TERRAIN_REEF)
        {
            SetMapTile(x, y, TILE_SEA);
            SetMapTerrain(x, y, TERRAIN_SEA);
        }
    }
}

/*
 * Puts the coast or sea tile for cell x, y; a sea cell with no coast gets open sea, and land cells
 * are left alone.
 */
void RefreshSeaTile(s32 x, s32 y)
{
    s32 tile;
    s32 idx;

    tile = GetCoastTileForCell(x, y);
    if (tile == 0)
        tile = TILE_SEA;
    else if (tile < 0)
    {
        idx = gMap->rowOffsets[y] + x;
        if (gMap->terrain[idx] == TERRAIN_SEA)
            tile = TILE_SEA;
    }
    SetMapTile(x, y, tile);
    if (tile == TILE_SEA)
        SetMapTerrain(x, y, TERRAIN_SEA);
}

/* Recomputes the sea and coast tiles of cell x, y and its eight neighbors, inside the map bounds. */
void RefreshSeaTilesAround(s32 x, s32 y)
{
    s32 below;
    s32 above;

    if (y > 0)
    {
        above = y - 1;
        if (x > 0)
            RefreshSeaTile(x - 1, above);
        RefreshSeaTile(x, above);
        if (x < gMap->width - 1)
            RefreshSeaTile(x + 1, above);
    }
    if (x > 0)
        RefreshSeaTile(x - 1, y);
    RefreshSeaTile(x, y);
    if (x < gMap->width - 1)
        RefreshSeaTile(x + 1, y);
    if (y < gMap->height - 1)
    {
        below = y + 1;
        if (x > 0)
            RefreshSeaTile(x - 1, below);
        RefreshSeaTile(x, below);
        if (x < gMap->width - 1)
            RefreshSeaTile(x + 1, below);
    }
}

/*
 * Turns cell x, y into sea, removing a property or river there, then refreshes the coasts, rivers,
 * forests and other tiles around it.
 */
void PlaceSea(s32 x, s32 y)
{
    if (IsTerrainAt(x, y, TERRAIN_SEA) == 0)
    {
        if (GetPropertyKindAt(x, y) != 0)
            RemovePropertyAt(x, y);
        if (IsRiverOrRiverBridgeAt(x, y) != 0)
        {
            if (IsRiverMouthAt(x, y) != 0)
                SetMapTile(x, y, TILE_SEA);
            else
                SetLandTileAndRefreshAround(x, y, TILE_PLAIN);
        }
        if (IsTerrainAt(x, y, TERRAIN_REEF) != 0)
        {
            SetMapTerrain(x, y, TERRAIN_SEA);
            SetMapTile(x, y, TILE_SEA);
            return;
        }
        if (IsSeaBridgeAt(x, y) != 0)
        {
            SetMapTerrain(x, y, TERRAIN_SEA);
            RefreshSeaTile(x, y);
            return;
        }
        SetMapTerrain(x, y, TERRAIN_SEA);
        RefreshSeaTilesAround(x, y);
        RefreshAdjacentRivers(x, y);
        RemoveInvalidRiverMouthsAroundCell(x, y);
        RefreshNeighborTiles(x, y);
        SplitForestAroundCell(x, y);
    }
}

/* Gives cell x, y and the cell on its right the tile version with or without shadow that suits them. */
void RefreshTileShadows(s32 x, s32 y)
{
    s32 nextX;

    SetMapTile(x, y, GetShadowVariantOfMapTile(x, y));
    if (x < gMap->width - 2)
    {
        nextX = x + 1;
        SetMapTile(nextX, y, GetShadowVariantOfMapTile(nextX, y));
    }
}

/* Sets cell x, y to its coast tile when there is one; a negative result leaves it unchanged. */
void RefreshCoastTile(s32 x, s32 y)
{
    s32 tile = GetCoastTileForCell(x, y);

    if (tile >= 0)
        SetMapTile(x, y, tile);
}

/*
 * Returns the coast or sea tile for cell x, y from the land among its eight neighbors; shoals are
 * handled separately, and a negative value means no change.
 */
s16 GetCoastTileForCell(s32 x, s32 y)
{
    s32 mask = 0;
    s32 terrain;
    s32 tile;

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
    mask |= IsCoastalLandAt(x, y) << 4;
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

    terrain = gMap->terrain[gMap->rowOffsets[y] + x];
    if (terrain == TERRAIN_SHOAL)
        tile = GetShoalTile(x, y);
    else if (terrain == TERRAIN_RIVER)
        tile = -1;
    else if (terrain == TERRAIN_BRIDGE)
    {
        if (IsSeaBridgeAt(x, y) == 0)
            tile = gCoastTiles[mask];
        else
            tile = -1;
    }
    else
        tile = gCoastTiles[mask];
    return tile;
}

/*
 * Sets cell x, y to tile v; unless v is open sea, refreshes the shadows, neighboring tiles and
 * rivers around it.
 */
void SetLandTileAndRefreshAround(s32 x, s32 y, s32 v)
{
    s32 above;

    SetMapTile(x, y, v);
    if (v == TILE_SEA)
        return;
    if (v == TILE_PLAIN)
    {
        above = y - 1;
        if (IsTerrainAt(x, above, TERRAIN_PLAIN))
            SetMapTile(x, above, TILE_PLAIN);
        RemoveInvalidRiverMouthsAroundCell(x, y);
    }
    RefreshTileShadows(x, y);
    RefreshNeighborTiles(x, y);
    RefreshAdjacentRivers(x, y);
}

/*
 * Sets cell x, y to tile, resets a plain above it to plain, then refreshes the shadows of the cell
 * and the one on its right.
 */
void SetTileAndRefreshShadows(s32 x, s32 y, s32 tile)
{
    s32 above;

    SetMapTile(x, y, tile);
    above = y - 1;
    if (IsTerrainAt(x, above, TERRAIN_PLAIN))
        SetMapTile(x, above, TILE_PLAIN);
    RefreshTileShadows(x, y);
}

/*
 * Recomputes the coast tile and then the terrain tile of each of the eight cells around x, y.
 */
void RefreshNeighborTiles(s32 x, s32 y)
{
    s32 tile;

    if (y > 0)
    {
        s32 above = y - 1;
        if (x > 0)
        {
            tile = GetCoastTileForCell(x - 1, above);
            SetMapTile(x - 1, above, tile);
            RefreshTerrainTile(x - 1, above);
        }
        tile = GetCoastTileForCell(x, above);
        SetMapTile(x, above, tile);
        RefreshTerrainTile(x, above);
        if (x < gMap->width - 1)
        {
            tile = GetCoastTileForCell(x + 1, above);
            SetMapTile(x + 1, above, tile);
            RefreshTerrainTile(x + 1, above);
        }
    }
    if (x > 0)
    {
        tile = GetCoastTileForCell(x - 1, y);
        SetMapTile(x - 1, y, tile);
        RefreshTerrainTile(x - 1, y);
    }
    if (x < gMap->width - 1)
    {
        tile = GetCoastTileForCell(x + 1, y);
        SetMapTile(x + 1, y, tile);
        RefreshTerrainTile(x + 1, y);
    }
    if (y < gMap->height - 1)
    {
        s32 below = y + 1;
        if (x > 0)
        {
            tile = GetCoastTileForCell(x - 1, below);
            SetMapTile(x - 1, below, tile);
            RefreshTerrainTile(x - 1, below);
        }
        tile = GetCoastTileForCell(x, below);
        SetMapTile(x, below, tile);
        RefreshTerrainTile(x, below);
        if (x < gMap->width - 1)
        {
            tile = GetCoastTileForCell(x + 1, below);
            SetMapTile(x + 1, below, tile);
            RefreshTerrainTile(x + 1, below);
        }
    }
}

/*
 * Recomputes the tile of cell x, y for a plain, mountain, road or shoal; a shoal that no longer
 * fits becomes sea.
 */
void RefreshTerrainTile(s32 x, s32 y)
{
    s32 tile;

    if (IsTerrainAt(x, y, TERRAIN_PLAIN) != 0)
    {
        tile = gMap->tiles[gMap->rowOffsets[y] + x];
        if (tile == 0x43 || tile == 3)
        {
            if (IsTerrainAt(x, y + 1, TERRAIN_MOUNTAIN) == 0)
                SetMapTile(x, y, TILE_PLAIN);
        }
        SetMapTile(x, y, GetShadowVariantOfMapTile(x, y));
    }
    if (IsTerrainAt(x, y, TERRAIN_MOUNTAIN) != 0)
        UpdateMountainTiles(x, y);
    if (IsTerrainAt(x, y, TERRAIN_ROAD) != 0)
    {
        SetMapTile(x, y, GetRoadTileForCell(x, y));
        SetMapTile(x, y, GetShadowVariantOfMapTile(x, y));
    }
    if (IsTerrainAt(x, y, TERRAIN_SHOAL) != 0)
    {
        tile = GetShoalTile(x, y);
        if (tile < 0)
            PlaceSea(x, y);
        else
            SetMapTile(x, y, tile);
    }
}

/*
 * Reapplies the current tile of each land cell around x, y, so that its surroundings are
 * refreshed.
 */
void ReapplyNeighborLandTiles(s32 x, s32 y)
{
    s32 index;

    if (y > 0)
    {
        s32 above = y - 1;

        if (x > 0 && IsCoastalLandAt(x - 1, above))
        {
            index = gMap->rowOffsets[above] - 1;
            SetLandTileAndRefreshAround(x - 1, above, gMap->tiles[index + x]);
        }
        if (IsCoastalLandAt(x, above))
        {
            index = gMap->rowOffsets[above];
            SetLandTileAndRefreshAround(x, above, gMap->tiles[index + x]);
        }
        if (x < gMap->width - 1 && IsCoastalLandAt(x + 1, above))
        {
            index = gMap->rowOffsets[above] + 1;
            SetLandTileAndRefreshAround(x + 1, above, gMap->tiles[index + x]);
        }
    }
    if (x > 0 && IsCoastalLandAt(x - 1, y))
    {
        index = gMap->rowOffsets[y] - 1;
        SetLandTileAndRefreshAround(x - 1, y, gMap->tiles[index + x]);
    }
    if (x < gMap->width - 1 && IsCoastalLandAt(x + 1, y))
    {
        index = gMap->rowOffsets[y] + 1;
        SetLandTileAndRefreshAround(x + 1, y, gMap->tiles[index + x]);
    }
    if (y < gMap->height - 1)
    {
        s32 below = y + 1;

        if (x > 0 && IsCoastalLandAt(x - 1, below))
        {
            index = gMap->rowOffsets[below] - 1;
            SetLandTileAndRefreshAround(x - 1, below, gMap->tiles[index + x]);
        }
        if (IsCoastalLandAt(x, below))
        {
            index = gMap->rowOffsets[below];
            SetLandTileAndRefreshAround(x, below, gMap->tiles[index + x]);
        }
        if (x < gMap->width - 1 && IsCoastalLandAt(x + 1, below))
        {
            index = gMap->rowOffsets[below] + 1;
            SetLandTileAndRefreshAround(x + 1, below, gMap->tiles[index + x]);
        }
    }
}

/*
 * Reapplies the current tile of each land cell around x, y, so that its surroundings are
 * refreshed; same as ReapplyNeighborLandTiles.
 */
void ReapplyNeighborLandTilesCopy(s32 x, s32 y)
{
    s32 index;

    if (y > 0)
    {
        s32 above = y - 1;

        if (x > 0 && IsCoastalLandAt(x - 1, above))
        {
            index = gMap->rowOffsets[above] - 1;
            SetLandTileAndRefreshAround(x - 1, above, gMap->tiles[index + x]);
        }
        if (IsCoastalLandAt(x, above))
        {
            index = gMap->rowOffsets[above];
            SetLandTileAndRefreshAround(x, above, gMap->tiles[index + x]);
        }
        if (x < gMap->width - 1 && IsCoastalLandAt(x + 1, above))
        {
            index = gMap->rowOffsets[above] + 1;
            SetLandTileAndRefreshAround(x + 1, above, gMap->tiles[index + x]);
        }
    }
    if (x > 0 && IsCoastalLandAt(x - 1, y))
    {
        index = gMap->rowOffsets[y] - 1;
        SetLandTileAndRefreshAround(x - 1, y, gMap->tiles[index + x]);
    }
    if (x < gMap->width - 1 && IsCoastalLandAt(x + 1, y))
    {
        index = gMap->rowOffsets[y] + 1;
        SetLandTileAndRefreshAround(x + 1, y, gMap->tiles[index + x]);
    }
    if (y < gMap->height - 1)
    {
        s32 below = y + 1;

        if (x > 0 && IsCoastalLandAt(x - 1, below))
        {
            index = gMap->rowOffsets[below] - 1;
            SetLandTileAndRefreshAround(x - 1, below, gMap->tiles[index + x]);
        }
        if (IsCoastalLandAt(x, below))
        {
            index = gMap->rowOffsets[below];
            SetLandTileAndRefreshAround(x, below, gMap->tiles[index + x]);
        }
        if (x < gMap->width - 1 && IsCoastalLandAt(x + 1, below))
        {
            index = gMap->rowOffsets[below] + 1;
            SetLandTileAndRefreshAround(x + 1, below, gMap->tiles[index + x]);
        }
    }
}

/*
 * Puts the terrain selected in the editor on the cell under the cursor, using the placement
 * routine of that terrain, removes a unit that cannot stand there, and queues the sound to play.
 */
void PlaceSelectedTerrain(void)
{
    s32 x;
    s32 y;
    s32 terrainKind;

    x = gMapEditor->cursorX;
    y = gMapEditor->cursorY;
    gMapEditor->replacedTile = gMap->tiles[gMap->rowOffsets[y] + x];
    gMapEditor->flags |= MAP_EDITOR_FLAG_PLACED;
    terrainKind = TERRAIN_TYPE(gMapEditor->selectedTerrain) - 1;
    switch (terrainKind)
    {
    case TERRAIN_SEA - 1:
        PlaceSea(x, y);
        RemoveUnitIfTerrainImpassable(x, y);
        gMapEditor->pendingSoundEffect = SOUND_PLACE_WATER;
        break;
    case TERRAIN_SHOAL - 1:
        if (CountLandNeighborsForShoal(x, y) >= 0 && GetPropertyKindAt(x, y) != 0)
        {
            RemovePropertyAt(x, y);
            SetMapTerrain(x, y, TERRAIN_PLAIN);
            SetLandTileAndRefreshAround(x, y, TILE_PLAIN);
        }
        PlaceShoal(x, y);
        RemoveUnitIfTerrainImpassable(x, y);
        gMapEditor->pendingSoundEffect = SOUND_PLACE_LAND;
        break;
    case TERRAIN_ROAD - 1:
        if (GetPropertyKindAt(x, y) != 0)
        {
            RemovePropertyAt(x, y);
            SetMapTerrain(x, y, TERRAIN_PLAIN);
            SetLandTileAndRefreshAround(x, y, TILE_PLAIN);
        }
        PlaceRoad(x, y);
        RemoveUnitIfTerrainImpassable(x, y);
        gMapEditor->pendingSoundEffect = SOUND_PLACE_ROAD;
        break;
    case TERRAIN_RIVER - 1:
        if (GetPropertyKindAt(x, y) != 0)
        {
            RemovePropertyAt(x, y);
            SetMapTerrain(x, y, TERRAIN_PLAIN);
            SetLandTileAndRefreshAround(x, y, TILE_PLAIN);
        }
        if (PlaceRiver(x, y) != 0)
        {
            RemoveUnitIfTerrainImpassable(x, y);
            gMapEditor->pendingSoundEffect = SOUND_PLACE_RIVER;
        }
        break;
    case TERRAIN_BRIDGE - 1:
        PlaceBridge(x, y);
        RemoveUnitIfTerrainImpassable(x, y);
        gMapEditor->pendingSoundEffect = SOUND_PLACE_ROAD;
        break;
    case TERRAIN_MOUNTAIN - 1:
        if (GetPropertyKindAt(x, y) != 0)
        {
            RemovePropertyAt(x, y);
            SetMapTerrain(x, y, TERRAIN_PLAIN);
            SetLandTileAndRefreshAround(x, y, TILE_PLAIN);
        }
        PlaceMountain(x, y);
        RemoveUnitIfTerrainImpassable(x, y);
        gMapEditor->pendingSoundEffect = SOUND_PLACE_LAND;
        break;
    case TERRAIN_REEF - 1:
        if (PlaceReef(x, y) != 0)
            gMapEditor->pendingSoundEffect = SOUND_PLACE_WATER;
        break;
    case TERRAIN_WOOD - 1:
        PlaceWood(x, y);
        RemoveUnitIfTerrainImpassable(x, y);
        gMapEditor->pendingSoundEffect = SOUND_PLACE_LAND;
        break;
    case TERRAIN_HQ - 1:
        PlaceProperty(x, y, gMapEditor->selectedTerrain);
        RemoveUnitIfTerrainImpassable(x, y);
        gMapEditor->pendingSoundEffect = SOUND_PLACE_HQ;
        break;
    case TERRAIN_CITY - 1:
    case TERRAIN_AIRPORT - 1:
    case TERRAIN_PORT - 1:
    case TERRAIN_BASE - 1:
        PlaceProperty(x, y, gMapEditor->selectedTerrain);
        RemoveUnitIfTerrainImpassable(x, y);
        gMapEditor->pendingSoundEffect = SOUND_PLACE_PROPERTY;
        break;
    case TERRAIN_PLAIN - 1:
        if (GetPropertyKindAt(x, y) != 0)
            RemovePropertyAt(x, y);
        SetMapTerrain(x, y, TERRAIN_PLAIN);
        SetLandTileAndRefreshAround(x, y, TILE_PLAIN);
        SplitForestAroundCell(x, y);
        RemoveInvalidReefsAroundCell(x, y);
        RemoveUnitIfTerrainImpassable(x, y);
        gMapEditor->pendingSoundEffect = SOUND_PLACE_LAND;
        break;
    }
}
