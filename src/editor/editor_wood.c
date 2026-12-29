/*
 * Map editor: wood tiles and forests. Places wood, merges neighboring woods into larger forests
 * and refreshes the tiles around them.
 */

#include "map.h"
#include "editor.h"

/* Tiles of a wood: the two single wood tiles and the pieces of a large forest. */
enum
{
    TILE_WOOD_A = 0x86,
    TILE_WOOD_B = 0x87,
    TILE_FOREST_TOP_LEFT_A = 0x24,
    TILE_FOREST_TOP_LEFT_B = 0x25,
    TILE_FOREST_TOP_MIDDLE = 0x26,
    TILE_FOREST_TOP_RIGHT = 0x27,
    TILE_FOREST_MIDDLE_LEFT_A = 0x44,
    TILE_FOREST_MIDDLE_LEFT_B = 0x45,
    TILE_FOREST_MIDDLE_CENTER = 0x46,
    TILE_FOREST_MIDDLE_RIGHT = 0x47,
    TILE_FOREST_BOTTOM_LEFT_A = 0x64,
    TILE_FOREST_BOTTOM_LEFT_B = 0x65,
    TILE_FOREST_BOTTOM_MIDDLE = 0x66,
    TILE_FOREST_BOTTOM_RIGHT = 0x67
};

/* Bits of the column mask returned by GetWoodColumnMask: one bit per row of the column. */
enum
{
    WOOD_TWO_ABOVE = 1 << 4,
    WOOD_ONE_ABOVE = 1 << 3,
    WOOD_HERE = 1 << 2,
    WOOD_ONE_BELOW = 1 << 1,
    WOOD_TWO_BELOW = 1 << 0
};

#define MAP_WIDTH          (gMap->width)
#define MAP_HEIGHT         (gMap->height)
#define MAP_TILE(x, y)     (gMap->tiles[gMap->rowOffsets[y] + (x)])
#define IS_WOOD_TILE(x, y) (MAP_TILE(x, y) == TILE_WOOD_A || MAP_TILE(x, y) == TILE_WOOD_B)
#define IS_FOREST_TOP_LEFT(x, y) \
    (MAP_TILE(x, y) == TILE_FOREST_TOP_LEFT_A || MAP_TILE(x, y) == TILE_FOREST_TOP_LEFT_B)
#define IS_FOREST_BOTTOM_LEFT(x, y) \
    (MAP_TILE(x, y) == TILE_FOREST_BOTTOM_LEFT_A || MAP_TILE(x, y) == TILE_FOREST_BOTTOM_LEFT_B)

/*
 * If cell x, y is wood, gives it the second variant of the single wood tile; no direct caller.
 */
void ResetWoodTile(s32 x, s32 y)
{
    if (IsTerrainAt(x, y, TERRAIN_WOOD) != 0)
        SetMapTile(x, y, TILE_WOOD_B);
}

/*
 * Gives the cell to the right of x, y the version of its tile with or without shadow, as the
 * terrain on its left requires.
 */
void RefreshShadowRightOfCell(s32 x, s32 y)
{
    s32 nextX;

    if (x < (s32)(gMap->width - 1))
    {
        nextX = x + 1;
        SetMapTile(nextX, y, ((s32 (*)(s32))GetShadowVariantOfMapTile)(nextX));
    }
}

/*
 * Puts a wood on map cell x, y (removing any property there), then merges it with neighboring
 * woods into larger forests and refreshes the surrounding tiles.
 */
void PlaceWood(s32 x, s32 y)
{
    s32 idx;

    if (GetPropertyKindAt(x, y) != 0)
    {
        RemovePropertyAt(x, y);
        SetMapTerrain(x, y, TERRAIN_PLAIN);
    }
    idx = gMap->rowOffsets[y] + x;
    if ((u16)(gMap->tiles[idx] - TILE_WOOD_A) <= 1 || gMap->terrain[idx] != TERRAIN_WOOD)
    {
        RefreshShadowRightOfCell(x, y);
        SetMapTerrain(x, y, TERRAIN_WOOD);
        SetLandTileAndRefreshAround(x, y, TILE_WOOD_B);
        RefreshTileShadows(x, y);
    }
    MergeWoodTiles(x, y);
    RefreshAdjacentRivers(x, y);
    RemoveInvalidRiverMouthsAroundCell(x, y);
    RefreshNeighborTiles(x, y);
    RemoveInvalidReefsAroundCell(x, y);
}

/*
 * Looks at the single wood tiles and small forests around cell x, y and, where they fill a 2x2 or
 * 3x3 square, replaces them with one large forest drawing; always returns 0.
 */
s32 MergeWoodTiles(s32 x, s32 y)
{
    s32 leftMask;
    s32 columnMask;
    s32 rightMask;
    s32 merged;
    s32 corner;

    if (!IS_WOOD_TILE(x, y))
        return 0;
    merged = 0;
    leftMask = x > 0 ? GetWoodColumnMask(x - 1, y) : 0;
    columnMask = GetWoodColumnMask(x, y);
    rightMask = x < MAP_WIDTH - 1 ? GetWoodColumnMask(x + 1, y) : 0;
    leftMask &= columnMask;
    columnMask &= rightMask;

    switch (leftMask)
    {
    case WOOD_TWO_ABOVE | WOOD_ONE_ABOVE | WOOD_HERE:
    case WOOD_TWO_ABOVE | WOOD_ONE_ABOVE | WOOD_HERE | WOOD_TWO_BELOW:
    case WOOD_TWO_ABOVE | WOOD_ONE_ABOVE | WOOD_HERE | WOOD_ONE_BELOW:
    case WOOD_TWO_ABOVE | WOOD_ONE_ABOVE | WOOD_HERE | WOOD_ONE_BELOW | WOOD_TWO_BELOW:
        if (x > 0 && y > 0 && IS_WOOD_TILE(x - 1, y - 1) && IS_WOOD_TILE(x, y - 1) && IS_WOOD_TILE(x - 1, y))
        {
            SetForestTiles2x2(x - 1, y - 1);
            merged = 1;
        }
        break;
    case WOOD_HERE | WOOD_ONE_BELOW | WOOD_TWO_BELOW:
    case WOOD_TWO_ABOVE | WOOD_HERE | WOOD_ONE_BELOW | WOOD_TWO_BELOW:
        corner = GetCornerInSmallForest(x, y + 1);
        if (corner == 1)
        {
            if (x < MAP_WIDTH - 2 && y < MAP_HEIGHT - 2 && IS_WOOD_TILE(x + 1, y) && IS_WOOD_TILE(x + 2, y)
                && IS_WOOD_TILE(x + 2, y + 1) && IS_WOOD_TILE(x + 2, y + 2))
            {
                SetForestTiles3x3(x, y);
                merged = 1;
            }
        }
        else if (corner == 2)
        {
            if (x > 0 && x < MAP_WIDTH - 1 && y < MAP_HEIGHT - 2 && IS_WOOD_TILE(x - 1, y)
                && IS_WOOD_TILE(x + 1, y) && IS_WOOD_TILE(x + 1, y + 1) && IS_WOOD_TILE(x + 1, y + 2))
            {
                SetForestTiles3x3(x - 1, y);
                merged = 1;
            }
        }
        break;
    case WOOD_ONE_ABOVE | WOOD_HERE:
    case WOOD_ONE_ABOVE | WOOD_HERE | WOOD_TWO_BELOW:
        if (x > 0 && y > 0 && IS_WOOD_TILE(x - 1, y) && IS_WOOD_TILE(x, y) && IS_WOOD_TILE(x - 1, y - 1)
            && IS_WOOD_TILE(x, y - 1))
        {
            SetForestTiles2x2(x - 1, y - 1);
            merged = 1;
        }
        break;
    case WOOD_HERE | WOOD_ONE_BELOW:
    case WOOD_TWO_ABOVE | WOOD_HERE | WOOD_ONE_BELOW:
        if (x > 0 && y < MAP_HEIGHT - 1 && IS_WOOD_TILE(x, y) && IS_WOOD_TILE(x - 1, y)
            && IS_WOOD_TILE(x - 1, y + 1) && IS_WOOD_TILE(x, y + 1))
        {
            SetForestTiles2x2(x - 1, y);
            merged = 1;
        }
        break;
    }

    if (merged && leftMask == columnMask)
        return 0;

    switch (columnMask)
    {
    case WOOD_TWO_ABOVE | WOOD_ONE_ABOVE | WOOD_HERE:
    case WOOD_TWO_ABOVE | WOOD_ONE_ABOVE | WOOD_HERE | WOOD_TWO_BELOW:
        if (x < MAP_WIDTH - 2 && y > 1 && IS_WOOD_TILE(x, y)
            && MAP_TILE(x + 1, y) == TILE_FOREST_BOTTOM_LEFT_B
            && MAP_TILE(x + 1, y - 1) == TILE_FOREST_MIDDLE_LEFT_B
            && MAP_TILE(x + 2, y) == TILE_FOREST_BOTTOM_RIGHT && IS_WOOD_TILE(x, y - 1)
            && IS_WOOD_TILE(x, y - 2))
            SetForestTiles3x3(x, y - 2);
        else if (x < MAP_WIDTH - 1 && y > 0 && IS_WOOD_TILE(x, y) && IS_WOOD_TILE(x + 1, y - 1)
                 && IS_WOOD_TILE(x, y - 1) && IS_WOOD_TILE(x + 1, y))
            SetForestTiles2x2(x, y - 1);
        break;
    case WOOD_ONE_ABOVE | WOOD_HERE | WOOD_ONE_BELOW | WOOD_TWO_BELOW:
    case WOOD_TWO_ABOVE | WOOD_ONE_ABOVE | WOOD_HERE | WOOD_ONE_BELOW | WOOD_TWO_BELOW:
        if (x < MAP_WIDTH - 2 && y > 1 && IS_WOOD_TILE(x, y)
            && MAP_TILE(x + 2, y - 2) == TILE_FOREST_TOP_RIGHT
            && MAP_TILE(x + 2, y - 1) == TILE_FOREST_MIDDLE_RIGHT
            && MAP_TILE(x + 1, y - 2) == TILE_FOREST_TOP_LEFT_B && IS_WOOD_TILE(x, y - 2)
            && IS_WOOD_TILE(x, y - 1))
            SetForestTiles3x3(x, y - 2);
        else if (x < MAP_WIDTH - 1 && y > 0 && IS_WOOD_TILE(x, y) && IS_WOOD_TILE(x, y - 1)
                 && IS_WOOD_TILE(x + 1, y - 1) && IS_WOOD_TILE(x + 1, y))
            SetForestTiles2x2(x, y - 1);
        break;
    case WOOD_TWO_ABOVE | WOOD_ONE_ABOVE | WOOD_HERE | WOOD_ONE_BELOW:
        if (x < MAP_WIDTH - 1 && y < MAP_HEIGHT - 1 && IS_WOOD_TILE(x, y) && IS_WOOD_TILE(x + 1, y)
            && IS_WOOD_TILE(x, y + 1) && IS_WOOD_TILE(x + 1, y + 1))
            SetForestTiles2x2(x, y);
        break;
    case WOOD_HERE | WOOD_ONE_BELOW | WOOD_TWO_BELOW:
    case WOOD_TWO_ABOVE | WOOD_HERE | WOOD_ONE_BELOW | WOOD_TWO_BELOW:
        corner = GetCornerInSmallForest(x, y + 1);
        if (corner == 1)
        {
            if (x < MAP_WIDTH - 2 && y < MAP_HEIGHT - 2 && IS_WOOD_TILE(x, y) && IS_WOOD_TILE(x + 1, y)
                && IS_WOOD_TILE(x + 2, y) && IS_WOOD_TILE(x + 2, y + 1) && IS_WOOD_TILE(x + 2, y + 2))
                SetForestTiles3x3(x, y);
        }
        else if (corner == 2)
        {
            if (x > 0 && x < MAP_WIDTH - 1 && y < MAP_HEIGHT - 2 && IS_WOOD_TILE(x, y)
                && IS_WOOD_TILE(x - 1, y) && IS_WOOD_TILE(x + 1, y) && IS_WOOD_TILE(x + 1, y + 1)
                && IS_WOOD_TILE(x + 1, y + 2))
                SetForestTiles3x3(x - 1, y);
        }
        break;
    case WOOD_ONE_ABOVE | WOOD_HERE:
    case WOOD_ONE_ABOVE | WOOD_HERE | WOOD_TWO_BELOW:
        if (x < MAP_WIDTH - 1 && y > 0 && IS_WOOD_TILE(x, y) && IS_WOOD_TILE(x + 1, y)
            && IS_WOOD_TILE(x + 1, y - 1) && IS_WOOD_TILE(x, y - 1))
            SetForestTiles2x2(x, y - 1);
        break;
    case WOOD_HERE | WOOD_ONE_BELOW:
    case WOOD_TWO_ABOVE | WOOD_HERE | WOOD_ONE_BELOW:
        if (x < MAP_WIDTH - 1 && y < MAP_HEIGHT - 1 && IS_WOOD_TILE(x, y) && IS_WOOD_TILE(x + 1, y)
            && IS_WOOD_TILE(x + 1, y + 1) && IS_WOOD_TILE(x, y + 1))
            SetForestTiles2x2(x, y);
        break;
    }

    if (x > 0 && x < MAP_WIDTH - 1 && y > 0 && y < MAP_HEIGHT - 1 && IS_WOOD_TILE(x, y)
        && IS_WOOD_TILE(x - 1, y - 1) && IS_WOOD_TILE(x, y - 1) && IS_WOOD_TILE(x + 1, y - 1)
        && IS_WOOD_TILE(x - 1, y) && IS_WOOD_TILE(x + 1, y) && IS_WOOD_TILE(x - 1, y + 1)
        && IS_WOOD_TILE(x, y + 1) && IS_WOOD_TILE(x + 1, y + 1))
        SetForestTiles3x3(x - 1, y - 1);

    if (!IS_WOOD_TILE(x, y))
        return 0;

    switch (MAP_TILE(x, y - 1))
    {
    case TILE_FOREST_BOTTOM_RIGHT:
        if (x > 0 && x < MAP_WIDTH - 1 && y > 1 && IS_FOREST_TOP_LEFT(x - 1, y - 2)
            && IS_WOOD_TILE(x + 1, y - 2) && IS_WOOD_TILE(x + 1, y - 1) && IS_WOOD_TILE(x + 1, y)
            && IS_WOOD_TILE(x - 1, y))
            SetForestTiles3x3(x - 1, y - 2);
        break;
    case TILE_FOREST_BOTTOM_LEFT_A:
    case TILE_FOREST_BOTTOM_LEFT_B:
        if (x > 0 && x < MAP_WIDTH - 1 && y > 1 && MAP_TILE(x + 1, y - 2) == TILE_FOREST_TOP_RIGHT
            && IS_WOOD_TILE(x - 1, y - 2) && IS_WOOD_TILE(x - 1, y - 1) && IS_WOOD_TILE(x - 1, y)
            && IS_WOOD_TILE(x + 1, y))
            SetForestTiles3x3(x - 1, y - 2);
        break;
    }

    switch (MAP_TILE(x + 1, y - 1))
    {
    case TILE_FOREST_BOTTOM_RIGHT:
        if (x < MAP_WIDTH - 2 && y > 1 && IS_WOOD_TILE(x, y) && IS_FOREST_TOP_LEFT(x, y - 2)
            && IS_WOOD_TILE(x + 2, y - 2) && IS_WOOD_TILE(x + 2, y - 1) && IS_WOOD_TILE(x + 2, y)
            && IS_WOOD_TILE(x + 1, y))
            SetForestTiles3x3(x, y - 2);
        break;
    case TILE_FOREST_BOTTOM_LEFT_A:
    case TILE_FOREST_BOTTOM_LEFT_B:
        if (x < MAP_WIDTH - 2 && y > 1 && IS_WOOD_TILE(x, y)
            && MAP_TILE(x + 2, y - 2) == TILE_FOREST_TOP_RIGHT && IS_WOOD_TILE(x, y - 2)
            && IS_WOOD_TILE(x, y - 1) && IS_WOOD_TILE(x + 1, y) && IS_WOOD_TILE(x + 2, y))
            SetForestTiles3x3(x, y - 2);
        break;
    case TILE_FOREST_TOP_LEFT_A:
    case TILE_FOREST_TOP_LEFT_B:
        if (x < MAP_WIDTH - 2 && y > 1 && IS_WOOD_TILE(x, y) && MAP_TILE(x + 2, y) == TILE_FOREST_BOTTOM_RIGHT
            && IS_WOOD_TILE(x, y - 1) && IS_WOOD_TILE(x, y - 2) && IS_WOOD_TILE(x + 1, y - 2)
            && IS_WOOD_TILE(x + 2, y - 2))
            SetForestTiles3x3(x, y - 2);
        break;
    }

    switch (MAP_TILE(x + 1, y))
    {
    case TILE_FOREST_TOP_LEFT_A:
    case TILE_FOREST_TOP_LEFT_B:
        if (x < MAP_WIDTH - 2 && y > 0 && y < MAP_HEIGHT - 1 && IS_WOOD_TILE(x, y)
            && MAP_TILE(x + 2, y + 1) == TILE_FOREST_BOTTOM_RIGHT && IS_WOOD_TILE(x, y + 1)
            && IS_WOOD_TILE(x, y - 1) && IS_WOOD_TILE(x + 1, y - 1) && IS_WOOD_TILE(x + 2, y - 1))
            SetForestTiles3x3(x, y - 1);
        break;
    case TILE_FOREST_BOTTOM_LEFT_A:
    case TILE_FOREST_BOTTOM_LEFT_B:
        if (x < MAP_WIDTH - 2 && y > 0 && y < MAP_HEIGHT - 1 && IS_WOOD_TILE(x, y)
            && MAP_TILE(x + 2, y - 1) == TILE_FOREST_TOP_RIGHT && IS_WOOD_TILE(x, y - 1)
            && IS_WOOD_TILE(x, y + 1) && IS_WOOD_TILE(x + 1, y + 1) && IS_WOOD_TILE(x + 2, y + 1))
            SetForestTiles3x3(x, y - 1);
        break;
    }

    switch (MAP_TILE(x + 1, y + 1))
    {
    case TILE_FOREST_TOP_RIGHT:
        if (x < MAP_WIDTH - 2 && y < MAP_HEIGHT - 2 && IS_WOOD_TILE(x, y) && IS_FOREST_BOTTOM_LEFT(x, y + 2)
            && IS_WOOD_TILE(x + 1, y) && IS_WOOD_TILE(x + 2, y) && IS_WOOD_TILE(x + 2, y + 1)
            && IS_WOOD_TILE(x + 2, y + 2))
            SetForestTiles3x3(x, y);
        break;
    case TILE_FOREST_TOP_LEFT_A:
    case TILE_FOREST_TOP_LEFT_B:
        if (x < MAP_WIDTH - 2 && y < MAP_HEIGHT - 2 && IS_WOOD_TILE(x, y)
            && MAP_TILE(x + 2, y + 2) == TILE_FOREST_BOTTOM_RIGHT && IS_WOOD_TILE(x + 1, y)
            && IS_WOOD_TILE(x + 2, y) && IS_WOOD_TILE(x, y + 1) && IS_WOOD_TILE(x, y + 2))
            SetForestTiles3x3(x, y);
        break;
    case TILE_FOREST_BOTTOM_LEFT_A:
    case TILE_FOREST_BOTTOM_LEFT_B:
        if (x < MAP_WIDTH - 2 && y < MAP_HEIGHT - 2 && IS_WOOD_TILE(x, y)
            && MAP_TILE(x + 2, y) == TILE_FOREST_TOP_RIGHT && IS_WOOD_TILE(x, y + 1) && IS_WOOD_TILE(x, y + 2)
            && IS_WOOD_TILE(x + 1, y + 2) && IS_WOOD_TILE(x + 2, y + 2))
            SetForestTiles3x3(x, y);
        break;
    }

    switch (MAP_TILE(x, y + 1))
    {
    case TILE_FOREST_TOP_RIGHT:
        if (x > 0 && x < MAP_WIDTH - 1 && y < MAP_HEIGHT - 2 && IS_WOOD_TILE(x, y)
            && IS_FOREST_BOTTOM_LEFT(x - 1, y + 2) && IS_WOOD_TILE(x - 1, y) && IS_WOOD_TILE(x + 1, y)
            && IS_WOOD_TILE(x + 1, y + 1) && IS_WOOD_TILE(x + 1, y + 2))
            SetForestTiles3x3(x - 1, y);
        break;
    case TILE_FOREST_TOP_LEFT_A:
    case TILE_FOREST_TOP_LEFT_B:
        if (x > 0 && x < MAP_WIDTH - 1 && y < MAP_HEIGHT - 2 && IS_WOOD_TILE(x, y)
            && MAP_TILE(x + 1, y + 2) == TILE_FOREST_BOTTOM_RIGHT && IS_WOOD_TILE(x - 1, y)
            && IS_WOOD_TILE(x + 1, y) && IS_WOOD_TILE(x - 1, y + 1) && IS_WOOD_TILE(x - 1, y + 2))
            SetForestTiles3x3(x - 1, y);
        break;
    }

    switch (MAP_TILE(x - 1, y + 1))
    {
    case TILE_FOREST_TOP_RIGHT:
        if (x > 1 && y < MAP_HEIGHT - 2 && IS_WOOD_TILE(x, y) && IS_FOREST_BOTTOM_LEFT(x - 2, y + 2)
            && IS_WOOD_TILE(x - 2, y) && IS_WOOD_TILE(x - 1, y) && IS_WOOD_TILE(x, y + 1)
            && IS_WOOD_TILE(x, y + 2))
            SetForestTiles3x3(x - 2, y);
        break;
    case TILE_FOREST_BOTTOM_RIGHT:
        if (x > 1 && y < MAP_HEIGHT - 2 && IS_WOOD_TILE(x, y) && IS_FOREST_TOP_LEFT(x - 2, y)
            && IS_WOOD_TILE(x, y + 1) && IS_WOOD_TILE(x, y + 2) && IS_WOOD_TILE(x - 1, y + 2)
            && IS_WOOD_TILE(x - 2, y + 2))
            SetForestTiles3x3(x - 2, y);
        break;
    case TILE_FOREST_TOP_LEFT_A:
    case TILE_FOREST_TOP_LEFT_B:
        if (x > 1 && y < MAP_HEIGHT - 2 && IS_WOOD_TILE(x, y)
            && MAP_TILE(x, y + 2) == TILE_FOREST_BOTTOM_RIGHT && IS_WOOD_TILE(x - 2, y)
            && IS_WOOD_TILE(x - 1, y) && IS_WOOD_TILE(x - 2, y + 1) && IS_WOOD_TILE(x - 2, y + 2))
            SetForestTiles3x3(x - 2, y);
        break;
    }

    switch (MAP_TILE(x - 1, y))
    {
    case TILE_FOREST_TOP_RIGHT:
        if (x > 1 && y > 0 && y < MAP_HEIGHT - 1 && IS_WOOD_TILE(x, y) && IS_FOREST_BOTTOM_LEFT(x - 2, y + 1)
            && IS_WOOD_TILE(x - 2, y - 1) && IS_WOOD_TILE(x - 1, y - 1) && IS_WOOD_TILE(x, y - 1)
            && IS_WOOD_TILE(x, y + 1))
            SetForestTiles3x3(x - 2, y - 1);
        break;
    case TILE_FOREST_BOTTOM_RIGHT:
        if (x > 1 && y > 0 && y < MAP_HEIGHT - 1 && IS_WOOD_TILE(x, y) && IS_FOREST_TOP_LEFT(x - 2, y - 1)
            && IS_WOOD_TILE(x, y - 1) && IS_WOOD_TILE(x, y + 1) && IS_WOOD_TILE(x - 1, y + 1)
            && IS_WOOD_TILE(x - 2, y + 1))
            SetForestTiles3x3(x - 2, y - 1);
        break;
    }

    switch (MAP_TILE(x - 1, y - 1))
    {
    case TILE_FOREST_TOP_RIGHT:
        if (x > 1 && y > 1 && IS_WOOD_TILE(x, y) && IS_FOREST_BOTTOM_LEFT(x - 2, y)
            && IS_WOOD_TILE(x - 2, y - 2) && IS_WOOD_TILE(x - 1, y - 2) && IS_WOOD_TILE(x, y - 2)
            && IS_WOOD_TILE(x, y - 1))
            SetForestTiles3x3(x - 2, y - 2);
        break;
    case TILE_FOREST_BOTTOM_RIGHT:
        if (x > 1 && y > 1 && IS_WOOD_TILE(x, y) && IS_FOREST_TOP_LEFT(x - 2, y - 2) && IS_WOOD_TILE(x, y - 2)
            && IS_WOOD_TILE(x, y - 1) && IS_WOOD_TILE(x - 1, y) && IS_WOOD_TILE(x - 2, y))
            SetForestTiles3x3(x - 2, y - 2);
        break;
    case TILE_FOREST_BOTTOM_LEFT_A:
    case TILE_FOREST_BOTTOM_LEFT_B:
        if (x > 1 && y > 1 && IS_WOOD_TILE(x, y) && MAP_TILE(x, y - 2) == TILE_FOREST_TOP_RIGHT
            && IS_WOOD_TILE(x - 2, y - 2) && IS_WOOD_TILE(x - 2, y - 1) && IS_WOOD_TILE(x - 2, y)
            && IS_WOOD_TILE(x - 1, y))
            SetForestTiles3x3(x - 2, y - 2);
        break;
    }
    return 0;
}

/*
 * Returns 5 bits telling which cells of column x hold wood, from two cells above y (bit 4) to two
 * cells below (bit 0).
 */
s32 GetWoodColumnMask(s32 x, s32 y)
{
    s32 mask = 0;

    if (y > 2)
    {
        if (gMap->terrain[gMap->rowOffsets[y - 2] + x] == TERRAIN_WOOD)
            mask = IsTerrainAt(x, y - 2, TERRAIN_WOOD) << 4;
    }
    if (y > 1)
    {
        if (gMap->terrain[gMap->rowOffsets[y - 1] + x] == TERRAIN_WOOD)
            mask |= IsTerrainAt(x, y - 1, TERRAIN_WOOD) << 3;
    }
    if (gMap->terrain[gMap->rowOffsets[y] + x] == TERRAIN_WOOD)
        mask |= IsTerrainAt(x, y, TERRAIN_WOOD) << 2;
    if (y < gMap->height - 1)
    {
        if (gMap->terrain[gMap->rowOffsets[y + 1] + x] == TERRAIN_WOOD)
            mask |= IsTerrainAt(x, y + 1, TERRAIN_WOOD) << 1;
    }
    if (y < gMap->height - 2)
    {
        if (gMap->terrain[gMap->rowOffsets[y + 2] + x] == TERRAIN_WOOD)
            mask |= IsTerrainAt(x, y + 2, TERRAIN_WOOD);
    }
    return mask;
}

/*
 * Tells which corner of a complete 2x2 forest cell x, y is: 1 top left, 2 top right, 3 bottom
 * left, 0 for anything else (the bottom right corner is not recognized).
 */
s32 GetCornerInSmallForest(s32 x, s32 y)
{
    s32 result = 0;
    struct MapData *map = gMap;
    s32 rowOffset = map->rowOffsets[y];
    s32 rightTileOfTopLeft, belowRowOfTopLeft, belowRightTileOfTopLeft, leftTileOfTopRight,
        belowRowOfTopRight, belowLeftTileOfTopRight, aboveRowOfBottomLeft, aboveRightTileOfBottomLeft,
        rightTileOfBottomLeft;

    /* roots 0x24/0x25, trunks 0x64/0x65, leaves 0x27/0x67, interior 0x45/0x47 */
    switch (map->tiles[rowOffset + x])
    {
    case 0x24:
    case 0x25:
        rightTileOfTopLeft = rowOffset + 1;
        if (map->tiles[rightTileOfTopLeft + x] == 0x27)
        {
            belowRowOfTopLeft = map->rowOffsets[y + 1];
            if ((u16)(map->tiles[belowRowOfTopLeft + x] - 0x64) <= 1)
            {
                belowRightTileOfTopLeft = belowRowOfTopLeft + 1;
                if (map->tiles[belowRightTileOfTopLeft + x] == 0x67)
                    result = 1;
            }
        }
        break;

    case 0x27:
        leftTileOfTopRight = rowOffset - 1;
        if ((u16)(map->tiles[leftTileOfTopRight + x] - 0x24) <= 1)
        {
            belowRowOfTopRight = map->rowOffsets[y + 1];
            belowLeftTileOfTopRight = belowRowOfTopRight - 1;
            if ((u16)(map->tiles[belowLeftTileOfTopRight + x] - 0x64) <= 1)
            {
                if (map->tiles[belowRowOfTopRight + x] == 0x67)
                    result = 2;
            }
        }
        break;

    case 0x64:
    case 0x65:
        aboveRowOfBottomLeft = map->rowOffsets[y - 1];
        if ((u16)(map->tiles[aboveRowOfBottomLeft + x] - 0x24) <= 1)
        {
            aboveRightTileOfBottomLeft = aboveRowOfBottomLeft + 1;
            if (map->tiles[aboveRightTileOfBottomLeft + x] == 0x27)
            {
                rightTileOfBottomLeft = rowOffset + 1;
                if (map->tiles[rightTileOfBottomLeft + x] == 0x67)
                    result = 3;
            }
        }
        break;
    }

    return result;
}

/* Draws a 2x2 forest whose top left corner is cell x, y, if that cell is a single wood tile. */
void SetForestTiles2x2(s32 x, s32 y)
{
    s32 idx;
    s32 yBelow;
    s32 xRight;

    idx = gMap->rowOffsets[y] + x;
    if ((u16)(gMap->tiles[idx] - TILE_WOOD_A) <= 1)
    {
        SetMapTileWithShadow(x, y, TILE_FOREST_TOP_LEFT_B);
        yBelow = y + 1;
        SetMapTileWithShadow(x, yBelow, TILE_FOREST_BOTTOM_LEFT_B);
        xRight = x + 1;
        SetMapTile(xRight, y, TILE_FOREST_TOP_RIGHT);
        SetMapTile(xRight, yBelow, TILE_FOREST_BOTTOM_RIGHT);
    }
}

/*
 * Draws a forest 2 cells wide and 3 cells high whose top left corner is cell x, y, if that cell is
 * wood; no direct caller.
 */
void SetForestTiles2x3(s32 x, s32 y)
{
    s32 idx;
    s32 yMiddle;
    s32 yBelow;
    s32 xRight;

    idx = gMap->rowOffsets[y] + x;
    if (gMap->terrain[idx] == TERRAIN_WOOD)
    {
        SetMapTileWithShadow(x, y, TILE_FOREST_TOP_LEFT_B);
        yMiddle = y + 1;
        SetMapTileWithShadow(x, yMiddle, TILE_FOREST_MIDDLE_LEFT_B);
        yBelow = y + 2;
        SetMapTileWithShadow(x, yBelow, TILE_FOREST_BOTTOM_LEFT_B);
        xRight = x + 1;
        SetMapTile(xRight, y, TILE_FOREST_TOP_RIGHT);
        SetMapTile(xRight, yMiddle, TILE_FOREST_MIDDLE_RIGHT);
        SetMapTile(xRight, yBelow, TILE_FOREST_BOTTOM_RIGHT);
    }
}

/* Draws a 3x3 forest whose top left corner is cell x, y, if that cell is wood. */
void SetForestTiles3x3(s32 x, s32 y)
{
    s32 idx;
    s32 yMiddle;
    s32 yBelow;
    s32 xMiddle;
    s32 xRight;

    idx = gMap->rowOffsets[y] + x;
    if (gMap->terrain[idx] == TERRAIN_WOOD)
    {
        SetMapTileWithShadow(x, y, TILE_FOREST_TOP_LEFT_B);
        yMiddle = y + 1;
        SetMapTileWithShadow(x, yMiddle, TILE_FOREST_MIDDLE_LEFT_B);
        yBelow = y + 2;
        SetMapTileWithShadow(x, yBelow, TILE_FOREST_BOTTOM_LEFT_B);
        xMiddle = x + 1;
        SetMapTile(xMiddle, y, TILE_FOREST_TOP_MIDDLE);
        xRight = x + 2;
        SetMapTile(xRight, y, TILE_FOREST_TOP_RIGHT);
        SetMapTile(xMiddle, yMiddle, TILE_FOREST_MIDDLE_CENTER);
        SetMapTile(xRight, yMiddle, TILE_FOREST_MIDDLE_RIGHT);
        SetMapTile(xMiddle, yBelow, TILE_FOREST_BOTTOM_MIDDLE);
        SetMapTile(xRight, yBelow, TILE_FOREST_BOTTOM_RIGHT);
    }
}

/*
 * Sets the tile of map cell x, y to tileNumber, then switches it to the version with or without
 * shadow that suits the terrain on its left.
 */
void SetMapTileWithShadow(s32 x, s32 y, s32 tileNumber)
{
    SetMapTile(x, y, tileNumber);
    SetMapTile(x, y, GetShadowVariantOfMapTile(x, y));
}

/*
 * When cell x, y was part of a large forest, the tile replaced under the cursor says which piece
 * of the forest it was: the remaining cells are redrawn as smaller forests or single woods.
 */
void SplitForestAroundCell(s32 x, s32 y)
{
    s32 neighborOffset;
    s32 neighborTile;

    switch (gMapEditor->replacedTile)
    {
    case TILE_FOREST_MIDDLE_CENTER:
        SetMapTileWithShadow(x - 1, y - 1, TILE_WOOD_B);
        SetMapTileWithShadow(x, y - 1, TILE_WOOD_B);
        SetMapTileWithShadow(x + 1, y - 1, TILE_WOOD_B);
        SetMapTileWithShadow(x - 1, y, TILE_WOOD_B);
        SetMapTileWithShadow(x + 1, y, TILE_WOOD_B);
        SetMapTileWithShadow(x - 1, y + 1, TILE_WOOD_B);
        SetMapTileWithShadow(x, y + 1, TILE_WOOD_B);
        SetMapTileWithShadow(x + 1, y + 1, TILE_WOOD_B);
        break;
    case TILE_FOREST_BOTTOM_RIGHT:
        neighborOffset = gMap->rowOffsets[y - 1] - 1;
        neighborTile = gMap->tiles[neighborOffset + x];
        if (neighborTile == TILE_FOREST_MIDDLE_CENTER)
        {
            SetMapTileWithShadow(x - 2, y - 2, TILE_FOREST_TOP_LEFT_B);
            SetMapTile(x - 1, y - 2, TILE_FOREST_TOP_RIGHT);
            SetMapTileWithShadow(x, y - 2, TILE_WOOD_B);
            SetMapTileWithShadow(x - 2, y - 1, TILE_FOREST_BOTTOM_LEFT_B);
            SetMapTile(x - 1, y - 1, TILE_FOREST_BOTTOM_RIGHT);
            SetMapTileWithShadow(x, y - 1, TILE_WOOD_B);
            SetMapTileWithShadow(x - 2, y, TILE_WOOD_B);
            SetMapTileWithShadow(x - 1, y, TILE_WOOD_B);
        }
        else if (neighborTile == TILE_FOREST_MIDDLE_LEFT_A || neighborTile == TILE_FOREST_MIDDLE_LEFT_B)
        {
            SetMapTileWithShadow(x - 1, y - 2, TILE_FOREST_TOP_LEFT_B);
            SetMapTile(x, y - 2, TILE_FOREST_TOP_RIGHT);
            SetMapTileWithShadow(x - 1, y - 1, TILE_FOREST_BOTTOM_LEFT_B);
            SetMapTile(x, y - 1, TILE_FOREST_BOTTOM_RIGHT);
            SetMapTileWithShadow(x - 1, y, TILE_WOOD_B);
        }
        else if (neighborTile == TILE_FOREST_TOP_LEFT_A || neighborTile == TILE_FOREST_TOP_LEFT_B)
        {
            SetMapTileWithShadow(x - 1, y - 1, TILE_WOOD_B);
            SetMapTileWithShadow(x, y - 1, TILE_WOOD_B);
            SetMapTileWithShadow(x - 1, y, TILE_WOOD_B);
        }
        break;
    case TILE_FOREST_BOTTOM_LEFT_A:
    case TILE_FOREST_BOTTOM_LEFT_B:
        neighborOffset = gMap->rowOffsets[y - 1] + 1;
        neighborTile = gMap->tiles[neighborOffset + x];
        if (neighborTile == TILE_FOREST_MIDDLE_CENTER)
        {
            SetMapTileWithShadow(x, y - 2, TILE_WOOD_B);
            SetMapTileWithShadow(x + 1, y - 2, TILE_FOREST_TOP_LEFT_B);
            SetMapTile(x + 2, y - 2, TILE_FOREST_TOP_RIGHT);
            SetMapTileWithShadow(x, y - 1, TILE_WOOD_B);
            SetMapTileWithShadow(x + 1, y - 1, TILE_FOREST_BOTTOM_LEFT_B);
            SetMapTile(x + 2, y - 1, TILE_FOREST_BOTTOM_RIGHT);
            SetMapTileWithShadow(x + 1, y, TILE_WOOD_B);
            SetMapTileWithShadow(x + 2, y, TILE_WOOD_B);
        }
        else if (neighborTile == TILE_FOREST_MIDDLE_RIGHT)
        {
            SetMapTileWithShadow(x, y - 2, TILE_FOREST_TOP_LEFT_B);
            SetMapTile(x + 1, y - 2, TILE_FOREST_TOP_RIGHT);
            SetMapTileWithShadow(x, y - 1, TILE_FOREST_BOTTOM_LEFT_B);
            SetMapTile(x + 1, y - 1, TILE_FOREST_BOTTOM_RIGHT);
            SetMapTileWithShadow(x + 1, y, TILE_WOOD_B);
        }
        else if (neighborTile == TILE_FOREST_TOP_RIGHT)
        {
            SetMapTileWithShadow(x, y - 1, TILE_WOOD_B);
            SetMapTileWithShadow(x + 1, y - 1, TILE_WOOD_B);
            SetMapTileWithShadow(x + 1, y, TILE_WOOD_B);
        }
        break;
    case TILE_FOREST_TOP_RIGHT:
        neighborOffset = gMap->rowOffsets[y + 1] - 1;
        neighborTile = gMap->tiles[neighborOffset + x];
        if (neighborTile == TILE_FOREST_MIDDLE_CENTER)
        {
            SetMapTile(x - 1, y, TILE_FOREST_TOP_RIGHT);
            SetMapTile(x - 1, y + 1, TILE_FOREST_BOTTOM_RIGHT);
            SetMapTileWithShadow(x - 2, y + 1, TILE_FOREST_BOTTOM_LEFT_B);
            SetMapTileWithShadow(x, y + 1, TILE_WOOD_B);
            SetMapTileWithShadow(x, y + 2, TILE_WOOD_B);
            SetMapTileWithShadow(x - 2, y + 2, TILE_WOOD_B);
            SetMapTileWithShadow(x - 1, y + 2, TILE_WOOD_B);
        }
        else if (neighborTile == TILE_FOREST_BOTTOM_LEFT_A || neighborTile == TILE_FOREST_BOTTOM_LEFT_B)
        {
            SetMapTileWithShadow(x - 1, y, TILE_WOOD_B);
            SetMapTileWithShadow(x - 1, y + 1, TILE_WOOD_B);
            SetMapTileWithShadow(x, y + 1, TILE_WOOD_B);
        }
        break;
    case TILE_FOREST_TOP_LEFT_A:
    case TILE_FOREST_TOP_LEFT_B:
        neighborOffset = gMap->rowOffsets[y + 1] + 1;
        neighborTile = gMap->tiles[neighborOffset + x];
        if (neighborTile == TILE_FOREST_BOTTOM_RIGHT)
        {
            SetMapTileWithShadow(x + 1, y, TILE_WOOD_B);
            SetMapTileWithShadow(x, y + 1, TILE_WOOD_B);
            SetMapTileWithShadow(x + 1, y + 1, TILE_WOOD_B);
        }
        else if (neighborTile == TILE_FOREST_MIDDLE_RIGHT)
        {
            SetMapTileWithShadow(x + 1, y, TILE_WOOD_B);
            SetMapTileWithShadow(x, y + 1, TILE_FOREST_TOP_LEFT_B);
            SetMapTile(x + 1, y + 1, TILE_FOREST_TOP_RIGHT);
        }
        else if (neighborTile == TILE_FOREST_MIDDLE_CENTER)
        {
            SetMapTileWithShadow(x, y + 1, TILE_WOOD_B);
            SetMapTileWithShadow(x, y + 2, TILE_WOOD_B);
            SetMapTileWithShadow(x + 1, y, TILE_FOREST_TOP_LEFT_B);
            SetMapTileWithShadow(x + 1, y + 1, TILE_FOREST_BOTTOM_LEFT_B);
            SetMapTileWithShadow(x + 1, y + 2, TILE_WOOD_B);
            SetMapTile(x + 2, y + 1, TILE_FOREST_BOTTOM_RIGHT);
            SetMapTileWithShadow(x + 2, y + 2, TILE_WOOD_B);
        }
        break;
    case TILE_FOREST_MIDDLE_LEFT_A:
    case TILE_FOREST_MIDDLE_LEFT_B:
        neighborOffset = gMap->rowOffsets[y] + 1;
        neighborTile = gMap->tiles[neighborOffset + x];
        if (neighborTile == TILE_FOREST_MIDDLE_CENTER)
        {
            SetMapTileWithShadow(x + 1, y - 1, TILE_FOREST_TOP_LEFT_B);
            SetMapTileWithShadow(x + 1, y, TILE_FOREST_BOTTOM_LEFT_B);
            SetMapTile(x + 2, y, TILE_FOREST_BOTTOM_RIGHT);
            SetMapTileWithShadow(x, y - 1, TILE_WOOD_B);
            SetMapTileWithShadow(x, y + 1, TILE_WOOD_B);
            SetMapTileWithShadow(x + 1, y + 1, TILE_WOOD_B);
            SetMapTileWithShadow(x + 2, y + 1, TILE_WOOD_B);
        }
        break;
    case TILE_FOREST_MIDDLE_RIGHT:
        neighborOffset = gMap->rowOffsets[y] - 1;
        neighborTile = gMap->tiles[neighborOffset + x];
        if (neighborTile == TILE_FOREST_MIDDLE_CENTER)
        {
            SetMapTile(x - 1, y - 1, TILE_FOREST_TOP_RIGHT);
            SetMapTile(x - 1, y, TILE_FOREST_BOTTOM_RIGHT);
            SetMapTileWithShadow(x - 2, y, TILE_FOREST_BOTTOM_LEFT_B);
            SetMapTileWithShadow(x, y - 1, TILE_WOOD_B);
            SetMapTileWithShadow(x, y + 1, TILE_WOOD_B);
            SetMapTileWithShadow(x - 1, y + 1, TILE_WOOD_B);
            SetMapTileWithShadow(x - 2, y + 1, TILE_WOOD_B);
        }
        break;
    case TILE_FOREST_BOTTOM_MIDDLE:
        neighborTile = gMap->tiles[gMap->rowOffsets[y - 1] + x];
        if (neighborTile == TILE_FOREST_MIDDLE_CENTER)
        {
            SetMapTile(x, y - 2, TILE_FOREST_TOP_RIGHT);
            SetMapTile(x, y - 1, TILE_FOREST_BOTTOM_RIGHT);
            SetMapTileWithShadow(x - 1, y - 1, TILE_FOREST_BOTTOM_LEFT_B);
            SetMapTileWithShadow(x - 1, y, TILE_WOOD_B);
            SetMapTileWithShadow(x + 1, y, TILE_WOOD_B);
            SetMapTileWithShadow(x + 1, y - 1, TILE_WOOD_B);
            SetMapTileWithShadow(x + 1, y - 2, TILE_WOOD_B);
        }
        break;
    case TILE_FOREST_TOP_MIDDLE:
        neighborTile = gMap->tiles[gMap->rowOffsets[y + 1] + x];
        if (neighborTile == TILE_FOREST_MIDDLE_CENTER)
        {
            SetMapTileWithShadow(x - 1, y + 1, TILE_FOREST_TOP_LEFT_B);
            SetMapTile(x, y + 1, TILE_FOREST_TOP_RIGHT);
            SetMapTile(x, y + 2, TILE_FOREST_BOTTOM_RIGHT);
            SetMapTileWithShadow(x - 1, y, TILE_WOOD_B);
            SetMapTileWithShadow(x + 1, y, TILE_WOOD_B);
            SetMapTileWithShadow(x + 1, y + 1, TILE_WOOD_B);
            SetMapTileWithShadow(x + 1, y + 2, TILE_WOOD_B);
        }
        break;
    }
    RefreshShadowRightOfCell(x, y);
}
