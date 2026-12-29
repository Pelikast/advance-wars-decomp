/*
 * Map generation for the map editor: random sea and land maps, terrain filling, tile adjustment
 * around coasts and mountains, and loading the hidden fixed map.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "menu.h"
#include "editor.h"
#include "lib.h"

#define GENERATED_MAP_WIDTH  30
#define GENERATED_MAP_HEIGHT 20

/* Tile numbers of the generated map terrain. */
#define TILE_PLAIN    1
#define TILE_MOUNTAIN 0x20
#define TILE_WOOD     0x87
#define TILE_SEA      0x2A

extern u8 gHiddenEditorMapTiles[];
extern u8 gHiddenEditorMapLayout[];

#define TILE_REEF 0x168

/* Chance split between sea and land maps, out of 100. */
#define RANDOM_PERCENT 100
#define SEA_MAP_CUTOFF 29

/*
 * Returns a random number from the lower bound (included) up to the upper bound (excluded).
 */
s32 GetRandomInRange(s32 upper, s32 lower)
{
    return (DivRem(GetRandomNumber(), (upper - lower) << 5) >> 5) + lower;
}

/*
 * Removes all units and builds a 30x20 random map, mostly sea or mostly land at random.
 * Holding L forces a sea map, R forces a land map, and L+R loads the hidden fixed map.
 */
void GenerateRandomMap(void)
{
    s32 i;
    s32 heldKeys;

    ClearAllUnits();
    gMapEditor->placedCounts[1] = 0;
    gMap->width = GENERATED_MAP_WIDTH;
    gMap->height = GENERATED_MAP_HEIGHT;
    gMap->scrollState = 0;

    i = 0;
    do
    {
        gMap->rowOffsets[i] = gMap->width * i;
        i++;
    } while (i < gMap->height);

    heldKeys = (KEY_R | KEY_L) & gKeyState->held;

    if (heldKeys == (KEY_R | KEY_L))
    {
        LoadHiddenEditorMap();
        AdjustGeneratedMap();
    }
    else if (heldKeys == KEY_L)
    {
        GenerateRandomSeaMap();
        AdjustGeneratedMap();
    }
    else if (heldKeys == KEY_R)
    {
        GenerateRandomLandMap();
        AdjustGeneratedMap();
    }
    else if (DivRem(GetRandomNumber(), RANDOM_PERCENT) > SEA_MAP_CUTOFF)
    {
        GenerateRandomSeaMap();
        AdjustGeneratedMap();
    }
    else
    {
        GenerateRandomLandMap();
        AdjustGeneratedMap();
    }

    BuildPropertyLists();
    FindHqPositions();
    gMapEditor->placedCounts[0] = CountProperties();
}

/*
 * Removes all units and fills the whole map with the given terrain type: sea, plain, mountain or
 * wood. A negative terrain type generates a random map instead.
 */
void FillEditorMap(s32 terrainType)
{
    s32 row;
    s32 column;

    if (terrainType < 0)
    {
        GenerateRandomMap();
        return;
    }
    ClearAllUnits();
    gMapEditor->placedCounts[1] = 0;
    for (row = 0; row < gMap->height; row++)
    {
        gMap->rowOffsets[row] = row * gMap->width;
    }
    for (column = 0; column < gMap->height; column++)
    {
        for (row = 0; row < gMap->width; row++)
        {
            switch (terrainType)
            {
            case TERRAIN_SEA:
                gMap->tiles[gMap->rowOffsets[column] + row] = TILE_SEA;
                gMap->terrain[gMap->rowOffsets[column] + row] = terrainType;
                break;
            case TERRAIN_PLAIN:
                gMap->tiles[gMap->rowOffsets[column] + row] = terrainType;
                gMap->terrain[gMap->rowOffsets[column] + row] = TERRAIN_PLAIN;
                break;
            case TERRAIN_MOUNTAIN:
                SetMapTerrain(row, column, TERRAIN_MOUNTAIN);
                UpdateMountainTiles(row, column);
                break;
            case TERRAIN_WOOD:
                gMap->tiles[gMap->rowOffsets[column] + row] = TILE_WOOD;
                gMap->terrain[gMap->rowOffsets[column] + row] = terrainType;
                break;
            }
        }
    }
    BuildPropertyLists();
    FindHqPositions();
    gMapEditor->placedCounts[0] = CountProperties();
}

/*
 * Corrects the tiles around one cellIndex of a generated map: refreshes sea coasts and shores, and
 * places mountains again so their tiles fit. The terrain type of the cellIndex is passed in.
 */
void AdjustGeneratedMapCell(s32 x, s32 y, s32 terrainType)
{
    u8 adjacentTerrain;

    switch (terrainType)
    {
    case TERRAIN_SEA:
        if (x < gMap->width - 1)
        {
            s32 cellIndex;

            cellIndex = gMap->rowOffsets[y];
            cellIndex++;
            cellIndex += x;
            adjacentTerrain = gMap->terrain[cellIndex];
            if (adjacentTerrain == TERRAIN_PLAIN || adjacentTerrain == TERRAIN_SHOAL)
                RefreshNeighborTiles(x + 1, y);
        }
        if (x > 0)
        {
            s32 cellIndex;

            cellIndex = gMap->rowOffsets[y];
            cellIndex--;
            cellIndex += x;
            adjacentTerrain = gMap->terrain[cellIndex];
            if (adjacentTerrain == TERRAIN_PLAIN || adjacentTerrain == TERRAIN_SHOAL)
                RefreshNeighborTiles(x - 1, y);
        }
        break;
    case TERRAIN_PLAIN:
        if (terrainType & x)
        {
            if (y > 0)
            {
                adjacentTerrain = gMap->terrain[gMap->rowOffsets[y - 1] + x];
                if (adjacentTerrain == TERRAIN_SEA || adjacentTerrain == TERRAIN_SHOAL)
                    RefreshNeighborTiles(x, y);
            }
            if (y < gMap->height - 1)
            {
                adjacentTerrain = gMap->terrain[gMap->rowOffsets[y + 1] + x];
                if (adjacentTerrain == TERRAIN_SEA || adjacentTerrain == TERRAIN_SHOAL)
                    RefreshNeighborTiles(x, y);
            }
        }
        break;
    case TERRAIN_MOUNTAIN:
        PlaceMountain(x, y);
        break;
    }
}

/* Goes through every cell of a freshly generated map and adjusts its tiles to fit its neighbours. */
void AdjustGeneratedMap(void)
{
    s32 x;
    s32 y;

    y = 0;
    while (y < gMap->height)
    {
        x = 0;
        {
            u16 mapWidth = gMap->width;
            if (x < mapWidth)
            {
                do
                {
                    AdjustGeneratedMapCell(x, y, gMap->terrain[gMap->rowOffsets[y] + x]);
                    x++;
                } while (x < gMap->width);
            }
        }
        y++;
    }
}

/*
 * Puts a map tile at cell x, y and sets the matching terrain type (tile 1 plain, 0x20 mountain,
 * 0x87 wood, 0x2A sea).
 */
void PlaceGeneratedTerrain(s32 x, s32 y, s32 tile)
{
    gMap->tiles[gMap->rowOffsets[y] + x] = tile;
    switch (tile)
    {
    case TILE_PLAIN:
        gMap->terrain[gMap->rowOffsets[y] + x] = TERRAIN_PLAIN;
        break;
    case TILE_MOUNTAIN:
        gMap->terrain[gMap->rowOffsets[y] + x] = TERRAIN_MOUNTAIN;
        break;
    case TILE_WOOD:
        if (gMap->terrain[gMap->rowOffsets[y] + x] != TERRAIN_WOOD)
        {
            gMap->terrain[gMap->rowOffsets[y] + x] = TERRAIN_WOOD;
            gMap->tiles[gMap->rowOffsets[y] + x] = tile;
            PlaceWood(x, y);
        }
        break;
    case TILE_SEA:
        PlaceSea(x, y);
        break;
    }
}

/*
 * Places a rectangle of one terrain with its corners cut off, clipped to the map; parameters are
 * centre x, centre y, width, height and tile.
 */
void PlaceGeneratedTerrainPatch(s32 centerX, s32 centerY, s32 width, s32 height, s32 tile)
{
    s32 nextY;
    s32 columnsLeft;
    s32 x;
    s32 y;
    s32 rowsLeft;

    y = centerY - (height >> 1);
    if (y < 0)
    {
        y = 0;
    }
    rowsLeft = height;
    if (rowsLeft > 0)
    {
loop_rows:
        x = centerX - (width >> 1);
        if (x < 0)
        {
            x = 0;
        }
        columnsLeft = width;
        nextY = y + 1;
        if (columnsLeft > 0)
        {
            do
            {
loop_columns:
                if ((width <= 3) && (height <= 3))
                {
                    if (width == 3)
                    {
                        PlaceGeneratedTerrain(x, y, tile);
                    }
                }
                else if (((rowsLeft != height) && (rowsLeft != 1))
                         || ((columnsLeft != width) && (columnsLeft != 1)))
                {
                    PlaceGeneratedTerrain(x, y, tile);
                }
                x += 1;
                if (x < gMap->width)
                {
                    columnsLeft -= 1;
                    if (columnsLeft > 0)
                    {
                        goto loop_columns;
                    }
                }
            } while (0);
        }
        y = nextY;
        if (y < gMap->height)
        {
            rowsLeft -= 1;
            if (rowsLeft > 0)
            {
                goto loop_rows;
            }
        }
    }
}

/*
 * Builds a random map of islands: fills it with sea, covers it with patches of plain, then
 * scatters mountains and woods, and finally tries to put shoals along the coasts.
 */
void GenerateRandomSeaMap(void)
{
    s32 x;
    s32 y;
    s32 px;
    s32 py;
    s32 width;
    s32 height;
    s32 i;
    s32 count;
    s32 placed;
    s32 fillTerrain;
    s32 rowStart;
    s32 fillTile;

    fillTile = TILE_SEA;
    fillTerrain = TERRAIN_SEA;
    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            gMap->tiles[gMap->rowOffsets[y] + x] = fillTile;
            gMap->terrain[gMap->rowOffsets[y] + x] = fillTerrain;
        }
    }

    /* Small islands. */
    count = GetRandomInRange(12, 8);
    for (i = count; i > 0; i--)
    {
        px = GetRandomInRange(GENERATED_MAP_WIDTH - 2, 2);
        py = GetRandomInRange(GENERATED_MAP_HEIGHT - 2, 2);
        width = GetRandomInRange(10, 2);
        height = GetRandomInRange(12 - width, 2);
        PlaceGeneratedTerrainPatch(px, py, width, height, TILE_PLAIN);
    }

    /* Larger islands. */
    count = GetRandomInRange(12, 8);
    for (i = count; i > 0; i--)
    {
        px = GetRandomInRange(GENERATED_MAP_WIDTH - 2, 2);
        py = GetRandomInRange(GENERATED_MAP_HEIGHT - 2, 2);
        width = GetRandomInRange(10, 4);
        height = GetRandomInRange(14 - width, 4);
        PlaceGeneratedTerrainPatch(px, py, width, height, TILE_PLAIN);
    }

    /* Mountains on the plains, up to a wanted count. */
    count = GetRandomInRange(50, 40);
    placed = 0;
    for (i = 100; i > 0; i--)
    {
        px = GetRandomInRange(GENERATED_MAP_WIDTH - 4, 4);
        py = GetRandomInRange(GENERATED_MAP_HEIGHT - 4, 4);
        if (gMap->terrain[gMap->rowOffsets[py] + px] == TERRAIN_PLAIN)
        {
            SetMapTerrain(px, py, TERRAIN_MOUNTAIN);
            SetLandTileAndRefreshAround(px, py, TILE_MOUNTAIN);
            placed++;
        }
        if (placed > count)
            break;
    }

    /* Mountain clusters: a few small ones, then the rest as larger ones. */
    count = GetRandomInRange(6, 3);
    for (i = count; i > 0; i--)
    {
        px = GetRandomInRange(GENERATED_MAP_WIDTH - 2, 2);
        py = GetRandomInRange(GENERATED_MAP_HEIGHT - 2, 2);
        width = GetRandomInRange(4, 1);
        height = GetRandomInRange(5 - width, 1);
        PlaceGeneratedTerrainPatch(px, py, width, height, TILE_MOUNTAIN);
    }

    count = 7 - count;
    for (i = count; i > 0; i--)
    {
        px = GetRandomInRange(GENERATED_MAP_WIDTH - 2, 2);
        py = GetRandomInRange(GENERATED_MAP_HEIGHT - 2, 2);
        width = GetRandomInRange(4, 2);
        height = GetRandomInRange(6 - width, 2);
        PlaceGeneratedTerrainPatch(px, py, width, height, TILE_MOUNTAIN);
    }

    /* Woods on the plains, up to a wanted count. */
    count = GetRandomInRange(50, 40);
    placed = 0;
    for (i = 50; i > 0; i--)
    {
        px = GetRandomInRange(GENERATED_MAP_WIDTH - 4, 4);
        py = GetRandomInRange(GENERATED_MAP_HEIGHT - 4, 4);
        if (gMap->terrain[gMap->rowOffsets[py] + px] == TERRAIN_PLAIN)
        {
            SetMapTerrain(px, py, TERRAIN_WOOD);
            SetLandTileAndRefreshAround(px, py, TILE_WOOD);
            placed++;
        }
        if (placed > count)
            break;
    }

    /* Reefs at random cells surrounded by sea. */
    count = GetRandomInRange(50, 40);
    placed = 0;
    for (i = 100; i > 0; i--)
    {
        px = GetRandomInRange(GENERATED_MAP_WIDTH - 2, 2);
        py = GetRandomInRange(GENERATED_MAP_HEIGHT - 2, 2);
        if (IsSurroundedBySea(px, py))
        {
            SetMapTerrain(px, py, TERRAIN_REEF);
            SetLandTileAndRefreshAround(px, py, TILE_REEF);
            placed++;
        }
        if (placed > count)
            break;
    }

    /* Shoals on the sea next to the plains. */
    for (y = 1; y < gMap->height - 1; y++)
    {
        for (x = 1; x < gMap->width - 1; x++)
        {
            if (GetRandomInRange(200, 100) >= 150 && gMap->terrain[gMap->rowOffsets[y] + x] == TERRAIN_PLAIN)
            {
                if (gMap->terrain[gMap->rowOffsets[y - 1] + x] == TERRAIN_SEA)
                    PlaceShoal(x, y - 1);
                if (gMap->terrain[gMap->rowOffsets[y + 1] + x] == TERRAIN_SEA)
                    PlaceShoal(x, y + 1);
                rowStart = gMap->rowOffsets[y] - 1;
                if (gMap->terrain[rowStart + x] == TERRAIN_SEA)
                    PlaceShoal(x - 1, y);
                rowStart = gMap->rowOffsets[y] + 1;
                if (gMap->terrain[rowStart + x] == TERRAIN_SEA)
                    PlaceShoal(x + 1, y);
            }
        }
    }
}

/*
 * Builds a random map made mostly of land: fills it with sea, covers it with many large patches of
 * plain, then scatters mountains and woods.
 */
void GenerateRandomLandMap(void)
{
    s32 x;
    s32 y;
    s32 i;
    s32 width;
    s32 height;
    s32 count;
    s32 placed;
    s32 fillTerrain;
    s32 row;
    s32 col;
    s32 fillTile;

    fillTile = TILE_SEA;
    fillTerrain = TERRAIN_SEA;
    for (row = 0; row < gMap->height; row++)
    {
        for (col = 0; col < gMap->width; col++)
        {
            gMap->tiles[gMap->rowOffsets[row] + col] = fillTile;
            gMap->terrain[gMap->rowOffsets[row] + col] = fillTerrain;
        }
    }

    /* Two layers of large land patches covering the map; their centres may lie outside it. */
    for (i = GetRandomInRange(GENERATED_MAP_WIDTH, 25); i > 0; i--)
    {
        x = GetRandomInRange(GENERATED_MAP_WIDTH, 0);
        y = GetRandomInRange(GENERATED_MAP_WIDTH, 0);
        width = GetRandomInRange(10, 6);
        height = GetRandomInRange(16 - width, 6);
        PlaceGeneratedTerrainPatch(x, y, width, height, TILE_PLAIN);
    }

    for (i = GetRandomInRange(GENERATED_MAP_WIDTH, 25); i > 0; i--)
    {
        x = GetRandomInRange(GENERATED_MAP_WIDTH, 0);
        y = GetRandomInRange(GENERATED_MAP_WIDTH, 0);
        width = GetRandomInRange(12, 4);
        height = GetRandomInRange(16 - width, 4);
        PlaceGeneratedTerrainPatch(x, y, width, height, TILE_PLAIN);
    }

    /* Mountains on the plains, up to a wanted count. */
    count = GetRandomInRange(100, 90);
    placed = 0;
    for (i = 100; i > 0; i--)
    {
        x = GetRandomInRange(GENERATED_MAP_WIDTH - 1, 0);
        y = GetRandomInRange(GENERATED_MAP_HEIGHT - 1, 0);
        if (gMap->terrain[gMap->rowOffsets[y] + x] == TERRAIN_PLAIN)
        {
            SetMapTerrain(x, y, TERRAIN_MOUNTAIN);
            SetLandTileAndRefreshAround(x, y, TILE_MOUNTAIN);
            placed++;
        }
        if (placed > count)
            break;
    }

    /* Mountain clusters: a few small ones, then the rest as larger ones. */
    i = GetRandomInRange(10, 7);
    count = i;
    for (; i > 0; i--)
    {
        x = GetRandomInRange(GENERATED_MAP_WIDTH - 2, 2);
        y = GetRandomInRange(GENERATED_MAP_HEIGHT - 2, 2);
        width = GetRandomInRange(4, 2);
        height = GetRandomInRange(6 - width, 2);
        PlaceGeneratedTerrainPatch(x, y, width, height, TILE_MOUNTAIN);
    }

    for (i = 12 - count; i > 0; i--)
    {
        x = GetRandomInRange(GENERATED_MAP_WIDTH - 2, 2);
        y = GetRandomInRange(GENERATED_MAP_HEIGHT - 2, 2);
        width = GetRandomInRange(4, 2);
        height = GetRandomInRange(6 - width, 2);
        PlaceGeneratedTerrainPatch(x, y, width, height, TILE_MOUNTAIN);
    }

    /* Woods on the plains, up to a wanted count. */
    count = GetRandomInRange(100, 80);
    placed = 0;
    for (i = 100; i > 0; i--)
    {
        x = GetRandomInRange(GENERATED_MAP_WIDTH - 4, 4);
        y = GetRandomInRange(GENERATED_MAP_HEIGHT - 4, 4);
        if (gMap->terrain[gMap->rowOffsets[y] + x] == TERRAIN_PLAIN)
        {
            SetMapTerrain(x, y, TERRAIN_WOOD);
            SetLandTileAndRefreshAround(x, y, TILE_WOOD);
            placed++;
        }
        if (placed > count)
            break;
    }
}

/*
 * Builds the fixed 30x20 map stored in the game, obtained by holding L and R when a random map is
 * generated.
 */
void LoadHiddenEditorMap(void)
{
    u16 hiddenTiles[4];
    u8 *hiddenLayout;
    s32 x;
    s32 y;

    CopyMemory_StringMemory((u8 *)hiddenTiles, gHiddenEditorMapTiles, 8);
    hiddenLayout = gHiddenEditorMapLayout;

    /* Start from all sea, then place the stored terrain of every cell in turn. */
    for (y = 0; y < gMap->height; y++)
    {
        s32 tile = TILE_SEA;

        for (x = 0; x < gMap->width; x++)
        {
            gMap->tiles[gMap->rowOffsets[y] + x] = tile;
            gMap->terrain[gMap->rowOffsets[y] + x] = TERRAIN_SEA;
        }
    }

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            PlaceGeneratedTerrain(x, y, hiddenTiles[*hiddenLayout++]);
        }
    }
}
