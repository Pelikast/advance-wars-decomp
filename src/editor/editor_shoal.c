/*
 * Map editor: refreshes the shoals in the four cells next to an edited cell.
 */

#include "map.h"
#include "editor.h"

#define TILE_SEA 0x2a /* map tile of a sea cell, used when a shoal no longer fits */

/*
 * For each of the four neighbors of cell x, y that is a shoal, sets the shoal tile that now fits,
 * or turns the cell into sea if none fits.
 */
void RefreshAdjacentShoals(s32 x, s32 y)
{
    s32 seaTile = TILE_SEA;

    if (y > 0)
    {
        s32 neighborY = y - 1;

        if (IsShoalAt(x, neighborY))
        {
            s32 shoalTile = GetShoalTile(x, neighborY);

            if (shoalTile < 0)
            {
                SetMapTerrain(x, neighborY, TERRAIN_SEA);
                SetMapTile(x, neighborY, seaTile);
            }
            else
            {
                SetMapTile(x, neighborY, shoalTile);
            }
        }
    }
    if (x > 0)
    {
        s32 neighborX = x - 1;

        if (IsShoalAt(neighborX, y))
        {
            s32 shoalTile = GetShoalTile(neighborX, y);

            if (shoalTile < 0)
            {
                SetMapTerrain(neighborX, y, TERRAIN_SEA);
                SetMapTile(neighborX, y, seaTile);
            }
            else
            {
                SetMapTile(neighborX, y, shoalTile);
            }
        }
    }
    if (x < gMap->width - 1)
    {
        s32 neighborX = x + 1;

        if (IsShoalAt(neighborX, y))
        {
            s32 shoalTile = GetShoalTile(neighborX, y);

            if (shoalTile < 0)
            {
                SetMapTerrain(neighborX, y, TERRAIN_SEA);
                SetMapTile(neighborX, y, seaTile);
            }
            else
            {
                SetMapTile(neighborX, y, shoalTile);
            }
        }
    }
    if (y < gMap->height - 1)
    {
        s32 neighborY = y + 1;

        if (IsShoalAt(x, neighborY))
        {
            s32 shoalTile = GetShoalTile(x, neighborY);

            if (shoalTile < 0)
            {
                SetMapTerrain(x, neighborY, TERRAIN_SEA);
                SetMapTile(x, neighborY, seaTile);
            }
            else
            {
                SetMapTile(x, neighborY, shoalTile);
            }
        }
    }
}
