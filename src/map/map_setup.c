/*
 * Map setup: loading maps and design maps, initializing row offsets and properties, and resetting
 * the match state before a battle starts.
 */

#include "graphics.h"
#include "text.h"
#include "map.h"
#include "unit.h"
#include "menu.h"
#include "editor.h"
#include "save.h"

/* Design maps have their own numbers and slots. */
#define DESIGN_MAP_NUMBER_FIRST 0xA4
#define DESIGN_MAP_NUMBER_COUNT 12
#define DESIGN_MAP_SLOT_ADJUST  0x5C

/* Number of map tiles known by the terrain type table. */
#define TILE_TERRAIN_TABLE_SIZE 0x400

/* Screen positions of the two numbers of the cursor coordinates display. */
#define CURSOR_X_NUMBER_X 0xD0
#define CURSOR_Y_NUMBER_X 0xE0

/* Property counts: index 0 is neutral, 1 to 4 the armies, and 5 the total. */
#define PROPERTY_OWNER_COUNT   5
#define TOTAL_PROPERTIES_INDEX 5

/* A cell with no property number, and the end marker of a property list. */
#define NO_PROPERTY 0xFF

/* Index of the owner of a map cell, from its terrain byte. */
#define TERRAIN_OWNER_INDEX(cell) ((cell) >> 5)

/* Table giving the terrain type of each map tile, stored in ROM. */
extern u8 gTileTerrainTypesRom[TILE_TERRAIN_TABLE_SIZE];

/* Last index of the table giving the terrain type of each map tile. */
#define TILE_TERRAIN_TABLE_LAST 0x3FF

/*
 * Shows the x and y map position of the cursor as numbers at the top right of the screen; it has
 * no known caller and is probably a leftover debug display.
 */
void DrawCursorCoordinates(void)
{
    DrawNumberSecondFont(CURSOR_X_NUMBER_X, 0, gCursorPosition.value.cell.x);
    DrawNumberSecondFont(CURSOR_Y_NUMBER_X, 0, gCursorPosition.value.cell.y);
}

/*
 * Resets the match variables before a map starts: cursor at (0, 0), day 1, no active player, menu
 * rows and movement state cleared, turn state 0xB, all units removed.
 */
void ResetMatchState(void)
{
    gCursorPosition.value.cell.x = 0;
    gCursorPosition.value.cell.y = 0;
    gCursorPixelPosition.pos.axis.x = 0;
    gCursorPixelPosition.pos.axis.y = 0;
    ResetMapPanelPositions();
    gIntelMenuRow = 0;
    gOptionsMenuRow = 0;
    ResetMapInputLock();
    gIsUnitMoving = 0;
    gAiTurnLockCount = 0;
    gRemoteTurnStep = 0;
    gIsTurnUpdateEnabled = 1;
    gTurnState = 0xB;
    gMapInputState = 0;
    PauseEvents();
    gActivePlayer = 0;
    gCurrentDay = 1;
    gKeyUnitLossPlayer = 0;
    ClearAllUnits();
}

/*
 * Clears the players, fills them from the game settings, makes the first player still in the game
 * active and prepares the weather.
 */
void InitMatchPlayersAndWeather(void)
{
    ClearPlayers();
    InitPlayersFromGameSettings();
    AdvanceToNextPlayer();
    InitWeather();
}

/*
 * Builds the property lists of the loaded map, recounts each player's properties and income, then
 * prepares the property kinds and property groups.
 */
void InitMapProperties(void)
{
    BuildPropertyLists();
    RecountPlayerProperties();
    DetectMapPropertyKinds();
    BuildAllPropertyGroups();
}

/* Copies the 0x400-byte table giving the terrain type of each map tile from ROM to RAM. */
void LoadTileTerrainTypes(void)
{
    u8 *romTypes = gTileTerrainTypesRom;
    u8 *ramTypes;
    u8 *to;
    u8 *from;
    s32 i;

    ramTypes = gTileTerrainTypes;
    i = 0;
    do
    {
        to = ramTypes + i;
        from = romTypes + i;
        *to = *from;
        i += 1;
    } while (i <= TILE_TERRAIN_TABLE_LAST);
}

/* Computes, for each map row, the index of its first cell (row number times map width). */
void InitMapRowOffsets(void)
{
    u8 i;

    for (i = 0; i < gMap->height; i++)
        gMap->rowOffsets[i] = gMap->width * i;
}

/*
 * Loads map number mapNumber as the current map: size, name (the string returned by GetMapName),
 * player count, tiles and terrain types; design maps are loaded from their slot instead.
 */
void LoadMap(s32 mapNumber)
{
    s32 i;
    s32 j;
    s32 offset;
    u16 tile;
    u16 mapNumber16;
    u8 *base;

    if ((u32)(mapNumber - DESIGN_MAP_NUMBER_FIRST) <= DESIGN_MAP_NUMBER_COUNT - 1)
    {
        LoadMapFromDesignSlot(mapNumber);
        return;
    }
    mapNumber16 = mapNumber;
    LoadPreviewMap(mapNumber16);
    gMap->width = gPreviewMap->contents.designMap.width;
    gMap->height = gPreviewMap->contents.designMap.height;
    gMap->scrollX = 0;
    gMap->scrollY = 0;
    gMap->previousScrollX = 0;
    gMap->previousScrollY = 0;
    gMap->scrollCellX = 0;
    gMap->scrollCellY = 0;
    gMap->scrollState = 0;
    CopyString(gMap->name, (u8 *)GetMapName(mapNumber16));
    gMap->playerCount = GetMapPlayerCount(mapNumber16);
    InitMapRowOffsets();
    for (i = 0; i < gMap->height; i++)
    {
        for (j = 0; j < gMap->width; j++)
        {
            base = (u8 *)gPreviewMap;
            offset = (gMap->rowOffsets[i] + j) * 2;
            tile = *(u16 *)(base + offset + 4);
            gMap->tiles[gMap->rowOffsets[i] + j] = tile;
            gMap->terrain[gMap->rowOffsets[i] + j] = gTileTerrainTypes[tile];
        }
    }
    FreePreviewMap();
}

/*
 * Loads design map number mapNumber (0xA4 to 0xAF) with its units as the current map, resets
 * scrolling and fills in the terrain types from the tiles.
 */
void LoadMapFromDesignSlot(s32 mapNumber)
{
    s32 i;
    s32 j;
    s32 index;
    u16 tile;

    ((void (*)(u8, void *))LoadDesignMapWithUnits)((u8)(mapNumber + DESIGN_MAP_SLOT_ADJUST), gMap->name);

    gMap->scrollX = 0;
    gMap->scrollY = 0;
    gMap->previousScrollX = 0;
    gMap->previousScrollY = 0;
    gMap->scrollCellX = 0;
    gMap->scrollCellY = 0;
    gMap->scrollState = 0;

    for (i = 0; i < gMap->height; i++)
    {
        for (j = 0; j < gMap->width; j++)
        {
            index = gMap->rowOffsets[i] + j;
            tile = gMap->tiles[index];
            gMap->terrain[index] = gTileTerrainTypes[tile];
        }
    }
}

/*
 * Counts the properties of the selected map: writes the largest number owned by one player plus 1
 * (the lowest capture limit) to lowestCaptureLimit and the total (the highest) to totalProperties.
 */
void GetCaptureLimitBounds(u8 *lowestCaptureLimit, u8 *totalProperties)
{
    u8 counts[PROPERTY_OWNER_COUNT + 1];
    u8 i;
    u8 y;

    if ((u8)(gGameState.mapNumber + DESIGN_MAP_SLOT_ADJUST) <= DESIGN_MAP_NUMBER_COUNT - 1)
    {
        *totalProperties = gDesignMapInfos[gGameState.mapNumber - DESIGN_MAP_NUMBER_FIRST].propertyCount;
        *lowestCaptureLimit =
            gDesignMapInfos[gGameState.mapNumber - DESIGN_MAP_NUMBER_FIRST].lowestCaptureLimit;
    }
    else
    {
        LoadMap(gGameState.mapNumber);
        for (i = 0; i < PROPERTY_OWNER_COUNT + 1; i++)
            counts[i] = 0;
        for (y = 0; y < gMap->height; y++)
        {
            for (i = 0; i < gMap->width; i++)
            {
                switch (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + i]))
                {
                case TERRAIN_CITY:
                case TERRAIN_HQ:
                case TERRAIN_AIRPORT:
                case TERRAIN_PORT:
                case TERRAIN_BASE:
                case 17: /* property kinds with no name here */
                case 18:
                    counts[TOTAL_PROPERTIES_INDEX]++;
                    counts[TERRAIN_OWNER_INDEX(gMap->terrain[gMap->rowOffsets[y] + i])]++;
                    break;
                }
            }
        }
        counts[0] = 0;
        for (i = 0; i < PROPERTY_OWNER_COUNT; i++)
        {
            if (counts[0] < counts[i])
                counts[0] = counts[i];
        }
        *totalProperties = counts[TOTAL_PROPERTIES_INDEX];
        *lowestCaptureLimit = counts[0] + 1;
    }
}

/*
 * Scans the map to count the properties of each player, fill the two property lists and the
 * property number layer, and note whether the map has no base, airport or port.
 */
void BuildPropertyLists(void)
{
    s32 count;
    s32 row;
    s32 col;
    struct Building *building;

    count = 0;
    SetRangeMapBuffer(gMap->propertyNumbers);
    FillRangeMap(NO_PROPERTY);

    for (col = 0; col < PROPERTY_OWNER_COUNT; col++)
        gPlayers[col].propertyCount = 0;

    for (row = 0; row < gMap->height; row++)
    {
        for (col = 0; col < gMap->width; col++)
        {
            switch (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[row] + col]))
            {
            case TERRAIN_CITY:
            case TERRAIN_HQ:
            case TERRAIN_AIRPORT:
            case TERRAIN_PORT:
            case TERRAIN_BASE:
            case 17: /* property kinds with no name here */
            case 18:
                gPlayers[TERRAIN_OWNER_INDEX(gMap->terrain[gMap->rowOffsets[row] + col])].propertyCount++;
                gMap->propertyNumbers[gMap->rowOffsets[row] + col] = count;
                gProperties[count].terrain = TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[row] + col]);
                gProperties[count].x = col;
                gProperties[count].y = row;
                gProperties[count].aiClaimCount = 0;
                count++;
                break;
            default:
                break;
            }
        }
    }

    gProperties[count].terrain = NO_PROPERTY;
    gGameState.noRepairProperty = 1;

    count = 0;
    for (row = gMap->height - 1; row >= 0; row--)
    {
        for (col = 0; col < gMap->width; col++)
        {
            switch (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[row] + col]))
            {
            case TERRAIN_AIRPORT:
            case TERRAIN_PORT:
            case TERRAIN_BASE:
                /* The map has a repair property. */
                gGameState.noRepairProperty = 0;
            case TERRAIN_CITY:
            case TERRAIN_HQ:
            case 17:
            case 18:
                building = &gBuildings[count];
                building->terrain = gMap->terrain[gMap->rowOffsets[row] + col];
                building->x = col;
                building->y = row;
                count++;
                break;
            default:
                break;
            }
        }
    }
    gBuildings[count].terrain = NO_PROPERTY;
}

/* Returns its argument unchanged; no caller is known. */
u16 ReturnArgument_MapSetup(u16 value)
{
    return value;
}
