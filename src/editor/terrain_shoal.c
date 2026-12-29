/*
 * Map editor shoal placement: checks shoal cells, looks at the coastal land around a cell, chooses
 * the shoal tile that fits the neighboring land and shoals, then places it on the map.
 */

#include "map.h"
#include "editor.h"

/* Shoal tile to use for each mask of coastal land around a cell, or negative when none fits. */
extern const s16 gShoalTileByLandMask[];

/* Bits of the mask of coastal land around a cell, used to look up a shoal tile. */
#define LAND_MASK_UP_LEFT    0x100
#define LAND_MASK_UP         0x80
#define LAND_MASK_UP_RIGHT   0x40
#define LAND_MASK_LEFT       0x20
#define LAND_MASK_CENTER     0x10
#define LAND_MASK_RIGHT      0x8
#define LAND_MASK_DOWN_LEFT  0x4
#define LAND_MASK_DOWN       0x2
#define LAND_MASK_DOWN_RIGHT 0x1

/* Bits of the mask of shoals next to a cell. */
#define ADJACENT_SHOAL_NORTH 8
#define ADJACENT_SHOAL_WEST  4
#define ADJACENT_SHOAL_EAST  2
#define ADJACENT_SHOAL_SOUTH 1

/* Returns 1 if the cell at x, y is shoal terrain, otherwise 0; does not check the map limits. */
s32 IsShoalAt(s32 x, s32 y)
{
    s32 isShoal;

    isShoal = 0;
    if (gMap->terrain[gMap->rowOffsets[y] + x] == TERRAIN_SHOAL)
        isShoal = 1;
    return isShoal;
}

/*
 * Counts the coastal land cells next to x, y to judge whether a shoal can go there; returns -1 if
 * land is on all four sides, or if the cell is a river mouth or reef.
 */
s32 CountLandNeighborsForShoal(s32 x, s32 y)
{
    s32 idx;
    s32 count;

    idx = gMap->rowOffsets[y] + x;
    if (gMap->terrain[idx] == TERRAIN_REEF || IsRiverMouthAt(x, y))
        return -1;

    count = 0;
    if (y > 1)
        count = IsCoastalLandAt(x, y - 1);
    if (y < gMap->height - 1)
        count += IsCoastalLandAt(x, y + 1);
    if (x > 0)
        count += IsCoastalLandAt(x - 1, y);
    if (x < gMap->width - 1)
        count += IsCoastalLandAt(x + 1, y);
    if (count == 4)
        count = -1;
    return count;
}

/* Returns a bit mask of the shoals next to cell x, y: 8 above, 4 left, 2 right, 1 below. */
s32 GetAdjacentShoalMask(s32 x, s32 y)
{
    s32 mask;

    mask = 0;
    if (y > 0)
    {
        mask = IsShoalAt(x, y - 1) * ADJACENT_SHOAL_NORTH;
    }
    if (x > 0)
    {
        mask |= IsShoalAt(x - 1, y) * ADJACENT_SHOAL_WEST;
    }
    if (x < (s32)(gMap->width - 1))
    {
        mask |= IsShoalAt(x + 1, y) * ADJACENT_SHOAL_EAST;
    }
    if (y < (s32)(gMap->height - 1))
    {
        mask |= IsShoalAt(x, y + 1) * ADJACENT_SHOAL_SOUTH;
    }
    return mask;
}

/*
 * Returns the shoal tile that suits cell x, y according to the land around it and the shoals next
 * to it, or a negative value if no shoal fits there.
 */
s16 GetShoalTile(s32 x, s32 y)
{
    s32 landMask = 0;
    s32 tile;
    s32 adjacentShoalMask;
    if (y > 0)
    {
        s32 neighborRow = y - 1;
        if (x > 0)
            landMask = IsCoastalLandAt(x - 1, neighborRow) * LAND_MASK_UP_LEFT;
        landMask |= IsCoastalLandAt(x, neighborRow) * LAND_MASK_UP;
        if (x < gMap->width - 1)
            landMask |= IsCoastalLandAt(x + 1, neighborRow) * LAND_MASK_UP_RIGHT;
    }
    if (x > 0)
        landMask |= IsCoastalLandAt(x - 1, y) * LAND_MASK_LEFT;
    landMask |= IsCoastalLandAt(x, y) * LAND_MASK_CENTER;
    if (x < gMap->width - 1)
        landMask |= IsCoastalLandAt(x + 1, y) * LAND_MASK_RIGHT;
    if (y < gMap->height - 1)
    {
        s32 neighborRow = y + 1;
        if (x > 0)
            landMask |= IsCoastalLandAt(x - 1, neighborRow) * LAND_MASK_DOWN_LEFT;
        landMask |= IsCoastalLandAt(x, neighborRow) * LAND_MASK_DOWN;
        if (x < gMap->width - 1)
            landMask |= IsCoastalLandAt(x + 1, neighborRow) * LAND_MASK_DOWN_RIGHT;
    }
    tile = gShoalTileByLandMask[landMask &= ~LAND_MASK_CENTER];
    if (tile < 0)
        return tile;
    switch (tile & 0x7E00)
    {
    case 0x400:
        if (x > 0)
        {
            if (IsShoalAt(x - 1, y))
                tile = 0xF3;
            else
                tile = 0xB6;
        }
        else
            tile = 0xB6;
        break;
    case 0x200:
        if (x < gMap->width - 1)
        {
            if (IsShoalAt(x + 1, y))
                tile = 0xF2;
            else
                tile = 0xB7;
        }
        else
            tile = 0xB7;
        break;
    case 0x800:
        if (x > 0)
        {
            if (IsShoalAt(x, y - 1))
                tile = 0xD2;
            else
                tile = 0xB6;
        }
        else
            tile = 0xB6;
        break;
    case 0x4A00:
        if (x < gMap->width - 1)
        {
            if (IsShoalAt(x + 1, y))
                tile = 0x6D;
            else
                tile = 0x8F;
        }
        else
            tile = 0x8F;
        break;
    case 0x4C00:
        if (x > 0)
        {
            if (IsShoalAt(x - 1, y))
                tile = 0x6E;
            else
                tile = 0x8F;
        }
        else
            tile = 0x8F;
        break;
    case 0x5200:
        if (x < gMap->width - 1)
        {
            if (IsShoalAt(x + 1, y))
                tile = 0xCD;
            else
                tile = 0xEF;
        }
        else
            tile = 0xEF;
        break;
    case 0x5400:
        if (x > 0)
        {
            if (IsShoalAt(x - 1, y))
                tile = 0xCE;
            else
                tile = 0xEF;
        }
        else
            tile = 0xEF;
        break;
    case 0x2C00:
        if (y > 0)
        {
            if (IsShoalAt(x, y - 1))
                tile = 0xCF;
            else
                tile = 0x92;
        }
        else
            tile = 0x92;
        break;
    case 0x3400:
        if (y < gMap->height - 1)
        {
            if (IsShoalAt(x, y + 1))
                tile = 0xAF;
            else
                tile = 0x92;
        }
        else
            tile = 0x92;
        break;
    case 0x2A00:
        if (y > 0)
        {
            if (IsShoalAt(x, y - 1))
                tile = 0xD0;
            else
                tile = 0x93;
        }
        else
            tile = 0x93;
        break;
    case 0x3200:
        if (y < gMap->height - 1)
        {
            if (IsShoalAt(x, y + 1))
                tile = 0xB0;
            else
                tile = 0x93;
        }
        else
            tile = 0x93;
        break;
    case 0x4800:
        adjacentShoalMask =
            GetAdjacentShoalMask(x, y) & (ADJACENT_SHOAL_WEST | ADJACENT_SHOAL_EAST | ADJACENT_SHOAL_SOUTH);
        if (adjacentShoalMask == (ADJACENT_SHOAL_WEST | ADJACENT_SHOAL_EAST))
            tile = 0x10;
        else if (adjacentShoalMask == ADJACENT_SHOAL_WEST)
            tile = 0x6E;
        else if (adjacentShoalMask == ADJACENT_SHOAL_EAST)
            tile = 0x6D;
        else
            tile = 0x8F;
        break;
    case 0x5000:
        adjacentShoalMask =
            GetAdjacentShoalMask(x, y) & (ADJACENT_SHOAL_NORTH | ADJACENT_SHOAL_WEST | ADJACENT_SHOAL_EAST);
        if (adjacentShoalMask == (ADJACENT_SHOAL_WEST | ADJACENT_SHOAL_EAST))
            tile = 0x50;
        else if (adjacentShoalMask == ADJACENT_SHOAL_EAST)
            tile = 0xCD;
        else if (adjacentShoalMask == ADJACENT_SHOAL_WEST)
            tile = 0xCE;
        else
            tile = 0xEF;
        break;
    case 0x2400:
        adjacentShoalMask = GetAdjacentShoalMask(x, y) & (ADJACENT_SHOAL_NORTH | ADJACENT_SHOAL_SOUTH);
        if (adjacentShoalMask == (ADJACENT_SHOAL_NORTH | ADJACENT_SHOAL_SOUTH))
            tile = 0x2E;
        else if (adjacentShoalMask == ADJACENT_SHOAL_NORTH)
            tile = 0xCF;
        else if (adjacentShoalMask == ADJACENT_SHOAL_SOUTH)
            tile = 0xAF;
        else
            tile = 0x92;
        break;
    case 0x2200:
        adjacentShoalMask = GetAdjacentShoalMask(x, y) & (ADJACENT_SHOAL_NORTH | ADJACENT_SHOAL_SOUTH);
        if (adjacentShoalMask == (ADJACENT_SHOAL_NORTH | ADJACENT_SHOAL_SOUTH))
            tile = 0x32;
        else if (adjacentShoalMask == ADJACENT_SHOAL_NORTH)
            tile = 0xD0;
        else if (adjacentShoalMask == ADJACENT_SHOAL_SOUTH)
            tile = 0xB0;
        else
            tile = 0x93;
        break;
    case 0xC00:
        adjacentShoalMask = GetAdjacentShoalMask(x, y);
        if (adjacentShoalMask == ADJACENT_SHOAL_WEST)
            tile = 0xF3;
        else if (adjacentShoalMask == ADJACENT_SHOAL_NORTH)
            tile = 0xD2;
        else if (adjacentShoalMask == (ADJACENT_SHOAL_NORTH | ADJACENT_SHOAL_WEST))
            tile = 0x2F;
        else
            tile = 0xB6;
        break;
    case 0xA00:
        adjacentShoalMask = GetAdjacentShoalMask(x, y);
        if (adjacentShoalMask == ADJACENT_SHOAL_EAST)
            tile = 0xF2;
        else if (adjacentShoalMask != ADJACENT_SHOAL_NORTH)
        {
            if (adjacentShoalMask == (ADJACENT_SHOAL_NORTH | ADJACENT_SHOAL_EAST))
            {
                if (x <= 0 || y <= 0)
                    tile = 0xF2;
                else if (IsCoastalLandAt(x - 1, y - 1) == 0)
                    tile = 0xF2;
                else
                    tile = 0x31;
            }
            else
                tile = 0xB7;
        }
        else
        {
            if (x <= 0 || y <= 0)
                tile = 0xB7;
            else if (IsCoastalLandAt(x - 1, y - 1) == 0)
                tile = 0xB7;
            else
                tile = 0xD3;
        }
        break;
    case 0x1400:
        adjacentShoalMask = GetAdjacentShoalMask(x, y);
        if (adjacentShoalMask == ADJACENT_SHOAL_WEST)
            tile = 0x113;
        else if (adjacentShoalMask == ADJACENT_SHOAL_SOUTH)
            tile = 0xB2;
        else if (adjacentShoalMask == (ADJACENT_SHOAL_WEST | ADJACENT_SHOAL_SOUTH))
            tile = 0x4F;
        else
            tile = 0xD6;
        break;
    case 0x1200:
        adjacentShoalMask = GetAdjacentShoalMask(x, y);
        if (adjacentShoalMask == ADJACENT_SHOAL_EAST)
            tile = 0x112;
        else if (adjacentShoalMask == ADJACENT_SHOAL_SOUTH)
            tile = 0xB3;
        else if (adjacentShoalMask == (ADJACENT_SHOAL_EAST | ADJACENT_SHOAL_SOUTH))
            tile = 0x51;
        else
            tile = 0xD7;
        break;
    }
    if (tile > 0)
        tile &= 0x1FF;
    return tile;
}

/*
 * Tries to put a shoal on map cell x, y, clearing it to sea first; returns 1 if it was placed, or
 * 0 if the surroundings do not allow it.
 */
s32 PlaceShoal(s32 x, s32 y)
{
    u8 terrain;
    s16 tile;

    if (CountLandNeighborsForShoal(x, y) < 0)
        return 0;
    PlaceSea(x, y);
    terrain = gMap->terrain[gMap->rowOffsets[y] + x];
    SetMapTerrain(x, y, TERRAIN_SHOAL);
    tile = GetShoalTile(x, y);
    if (tile < 0)
    {
        SetMapTerrain(x, y, terrain);
        return 0;
    }
    SetMapTile(x, y, tile);
    if (IsTerrainAt(x, y, TERRAIN_SEA) == 0)
        RefreshAdjacentShoals(x, y);
    return 1;
}
