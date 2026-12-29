/*
 * Map editor reef tools: checks sea and reef cells, keeps every reef surrounded by sea,
 * and refreshes the terrain around a reef.
 */

#include "map.h"
#include "editor.h"

/* Mask of the center cell and its eight neighbors, as set by IsSurroundedBySea. */
#define SURROUNDED_BY_SEA_MASK 0x1FF

#define IS_SEA_OR_REEF(terrain) ((terrain) == TERRAIN_REEF || (terrain) == TERRAIN_SEA)

/* Map tile numbers used around reefs. */
#define TILE_SEA  0x2A
#define TILE_REEF 0x168

/* Returns 1 if the terrain of cell x, y is sea (7) or reef (0x13), otherwise 0. */
s32 IsSeaOrReefAt(s32 x, s32 y)
{
    u8 terrain;

    terrain = gMap->terrain[gMap->rowOffsets[y] + x];
    if (IS_SEA_OR_REEF(terrain))
        return 1;
    return 0;
}

/* Returns 1 if the terrain of cell x, y is sea (7), otherwise 0. */
s32 IsSeaAt(s32 x, s32 y)
{
    if (gMap->terrain[gMap->rowOffsets[y] + x] != TERRAIN_SEA)
        return 0;
    return 1;
}

/*
 * Returns 1 if cell x, y and all eight cells around it are sea or reef; cells on the map edge
 * always give 0.
 */
s32 IsSurroundedBySea(s32 x, s32 y)
{
    s32 mask;
    u8 terrain;

    mask = 0;

    terrain = gMap->terrain[gMap->rowOffsets[y] + x];
    mask |= IS_SEA_OR_REEF(terrain) << 4;

    if (mask == 0)
        return 0;

    if (y > 0)
    {
        if (x > 0)
        {
            s32 index;

            index = gMap->rowOffsets[y - 1];
            index--;
            index += x;
            terrain = gMap->terrain[index];
            mask |= IS_SEA_OR_REEF(terrain) << 8;
        }

        terrain = gMap->terrain[gMap->rowOffsets[y - 1] + x];
        mask |= IS_SEA_OR_REEF(terrain) << 7;

        if (x < gMap->width - 1)
        {
            s32 index;

            index = gMap->rowOffsets[y - 1];
            index++;
            index += x;
            terrain = gMap->terrain[index];
            mask |= IS_SEA_OR_REEF(terrain) << 6;
        }
    }

    if (x > 0)
    {
        s32 index;

        index = gMap->rowOffsets[y];
        index--;
        index += x;
        terrain = gMap->terrain[index];
        mask |= IS_SEA_OR_REEF(terrain) << 5;
    }

    if (x < gMap->width - 1)
    {
        s32 index;

        index = gMap->rowOffsets[y];
        index++;
        index += x;
        terrain = gMap->terrain[index];
        mask |= IS_SEA_OR_REEF(terrain) << 3;
    }

    if (y < gMap->height - 1)
    {
        if (x > 0)
        {
            s32 index;

            index = gMap->rowOffsets[y + 1];
            index--;
            index += x;
            terrain = gMap->terrain[index];
            mask |= IS_SEA_OR_REEF(terrain) << 2;
        }

        terrain = gMap->terrain[gMap->rowOffsets[y + 1] + x];
        mask |= IS_SEA_OR_REEF(terrain) << 1;

        if (x < gMap->width - 1)
        {
            s32 index;

            index = gMap->rowOffsets[y + 1];
            index++;
            index += x;
            terrain = gMap->terrain[index];
            mask |= IS_SEA_OR_REEF(terrain);
        }
    }

    return mask == SURROUNDED_BY_SEA_MASK;
}

/*
 * Turns the reef at cell x, y back into sea terrain if the cells around it are not all sea or
 * reef.
 */
void RemoveReefIfNotSurroundedBySea(s32 x, s32 y)
{
    if (IsTerrainAt(x, y, TERRAIN_REEF) != 0 && IsSurroundedBySea(x, y) == 0)
        SetMapTerrain(x, y, TERRAIN_SEA);
}

/*
 * Checks the eight cells around x, y and turns into sea each reef that is no longer surrounded by
 * sea.
 */
void RemoveInvalidReefsAroundCell(s32 x, s32 y)
{
    s32 aboveRow;
    s32 belowRow;

    if (y > 0)
    {
        aboveRow = y - 1;
        if (x > 0)
            RemoveReefIfNotSurroundedBySea(x - 1, aboveRow);
        RemoveReefIfNotSurroundedBySea(x, aboveRow);
        if (x < gMap->width - 1)
            RemoveReefIfNotSurroundedBySea(x + 1, aboveRow);
    }
    if (x > 0)
        RemoveReefIfNotSurroundedBySea(x - 1, y);
    if (x < gMap->width - 1)
        RemoveReefIfNotSurroundedBySea(x + 1, y);
    if (y < gMap->height - 1)
    {
        belowRow = y + 1;
        if (x > 0)
            RemoveReefIfNotSurroundedBySea(x - 1, belowRow);
        RemoveReefIfNotSurroundedBySea(x, belowRow);
        if (x < gMap->width - 1)
            RemoveReefIfNotSurroundedBySea(x + 1, belowRow);
    }
}

/*
 * Places a reef on sea cell x, y, turns the cells around it into sea where needed and refreshes
 * the terrain around them; returns 1, or 0 if the cell is not sea.
 */
s32 PlaceReef(s32 x, s32 y)
{
    if (IsSeaAt(x, y) == 0)
        return 0;
    if (GetPropertyKindAt(x, y) != 0)
        RemovePropertyAt(x, y);
    gMapEditor->replacedTile = gMap->tiles[gMap->rowOffsets[y] + x];
    SetMapTerrain(x, y, TERRAIN_REEF);
    SetMapTile(x, y, TILE_REEF);
    SplitForestAroundCell(x, y);
    if (y > 0)
    {
        if (x > 0)
            ConvertCellToSea(x - 1, y - 1);
        ConvertCellToSea(x, y - 1);
        if (x < gMap->width - 1)
            ConvertCellToSea(x + 1, y - 1);
    }
    if (x > 0)
        ConvertCellToSea(x - 1, y);
    if (x < gMap->width - 1)
        ConvertCellToSea(x + 1, y);
    if (y < gMap->height - 1)
    {
        if (x > 0)
            ConvertCellToSea(x - 1, y + 1);
        ConvertCellToSea(x, y + 1);
        if (x < gMap->width - 1)
            ConvertCellToSea(x + 1, y + 1);
    }
    if (y > 0)
    {
        if (x > 0)
            RefreshTerrainAroundCell(x - 1, y - 1);
        RefreshTerrainAroundCell(x, y - 1);
        if (x < gMap->width - 1)
            RefreshTerrainAroundCell(x + 1, y - 1);
    }
    if (x > 0)
        RefreshTerrainAroundCell(x - 1, y);
    if (x < gMap->width - 1)
        RefreshTerrainAroundCell(x + 1, y);
    if (y < gMap->height - 1)
    {
        if (x > 0)
            RefreshTerrainAroundCell(x - 1, y + 1);
        RefreshTerrainAroundCell(x, y + 1);
        if (x < gMap->width - 1)
            RefreshTerrainAroundCell(x + 1, y + 1);
    }
    SetMapTerrain(x, y, TERRAIN_REEF);
    SetMapTile(x, y, TILE_REEF);
    return 1;
}

/*
 * Turns the land or river at cell x, y into sea to make room for a reef, removing any property and
 * splitting any forest; sea cells get the plain sea tile, sea bridges and shoals are left alone,
 * and a unit that can no longer stand there is removed.
 */
void ConvertCellToSea(s32 x, s32 y)
{
    if (IsLandOrRiverAt(x, y) != 0)
    {
        if (IsSeaBridgeAt(x, y) != 0)
            return;
        if (GetPropertyKindAt(x, y) != 0)
            RemovePropertyAt(x, y);
        gMapEditor->replacedTile = gMap->tiles[gMap->rowOffsets[y] + x];
        SplitForestAroundCell(x, y);
        SetMapTile(x, y, TILE_SEA);
        SetMapTerrain(x, y, TERRAIN_SEA);
        RefreshNeighborTiles(x, y);
    }
    else
    {
        switch (gMap->terrain[gMap->rowOffsets[y] + x])
        {
        case TERRAIN_SHOAL:
        case 15: /* another shoal-like terrain, left as it is */
            break;
        case TERRAIN_SEA:
            PlaceSea(x, y);
            if (gMap->tiles[gMap->rowOffsets[y] + x] != TILE_SEA)
            {
                SetMapTile(x, y, TILE_SEA);
                SetMapTerrain(x, y, TERRAIN_SEA);
            }
            break;
        }
    }
    RemoveUnitIfTerrainImpassable(x, y);
}

/*
 * Refreshes the tiles of the eight cells around x, y; the four direct neighbors also refresh the
 * rivers next to them.
 */
void RefreshTerrainAroundCell(s32 x, s32 y)
{
    s32 aboveRow;
    s32 belowRow;

    if (y > 0)
    {
        aboveRow = y - 1;
        if (x > 0)
            RefreshTerrainTile_EditorReef(x - 1, aboveRow, 0);
        RefreshTerrainTile_EditorReef(x, aboveRow, 1);
        if (x < gMap->width - 1)
            RefreshTerrainTile_EditorReef(x + 1, aboveRow, 0);
    }
    if (x > 0)
        RefreshTerrainTile_EditorReef(x - 1, y, 1);
    if (x < gMap->width - 1)
        RefreshTerrainTile_EditorReef(x + 1, y, 1);
    if (y < gMap->height - 1)
    {
        belowRow = y + 1;
        if (x > 0)
            RefreshTerrainTile_EditorReef(x - 1, belowRow, 0);
        RefreshTerrainTile_EditorReef(x, belowRow, 1);
        if (x < gMap->width - 1)
            RefreshTerrainTile_EditorReef(x + 1, belowRow, 0);
    }
}

/*
 * Chooses again the tile of cell x, y from its terrain and surroundings (coast, plain, road,
 * mountain, wood); if updateNeighbors is set, also refreshes adjacent rivers.
 */
void RefreshTerrainTile_EditorReef(s32 x, s32 y, s32 updateNeighbors)
{
    u8 terrain;
    s32 tile;
    s32 index;

    terrain = gMap->terrain[gMap->rowOffsets[y] + x];
    tile = GetCoastTileForCell(x, y);
    if (tile < 0 && terrain == TERRAIN_SEA)
        tile = TILE_SEA;
    if (terrain != TERRAIN_RIVER)
    {
        if (tile == TILE_SEA)
            SetMapTerrain(x, y, TERRAIN_SEA);
        SetMapTile(x, y, tile);
    }
    if (updateNeighbors)
    {
        if (gMap->terrain[gMap->rowOffsets[y - 1] + x] == TERRAIN_RIVER)
            PlaceRiver(x, y - 1);
        if (gMap->terrain[gMap->rowOffsets[y + 1] + x] == TERRAIN_RIVER)
            PlaceRiver(x, y + 1);
        index = gMap->rowOffsets[y] - 1;
        if (gMap->terrain[index + x] == TERRAIN_RIVER)
            PlaceRiver(x - 1, y);
        index = gMap->rowOffsets[y] + 1;
        if (gMap->terrain[index + x] == TERRAIN_RIVER)
            PlaceRiver(x + 1, y);
    }
    RemoveInvalidRiverMouthsAroundCell(x, y);
    if (terrain == TERRAIN_PLAIN)
    {
        SetLandTileAndRefreshAround(x, y, 1);
    }
    else if (terrain == TERRAIN_ROAD)
    {
        tile = GetRoadTileForCell(x, y);
        SetMapTile(x, y, tile);
        tile = GetShadowVariantOfMapTile(x, y);
        SetMapTile(x, y, tile);
    }
    else if (terrain == TERRAIN_MOUNTAIN)
    {
        UpdateMountainTiles(x, y);
    }
    else if (terrain == TERRAIN_WOOD)
    {
        tile = GetShadowVariantOfMapTile(x, y);
        SetMapTile(x, y, tile);
    }
}
