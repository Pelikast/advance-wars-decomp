/*
 * Map information: loading the preview map, map palettes, and the name and player count of maps.
 */

#include "system.h"
#include "map.h"
#include "menu.h"
#include "editor.h"
#include "save.h"
#include "lib.h"

/* Designed maps are numbered 0xA4 to 0xAF; the range check is shaped to match. */
#define IS_DESIGN_MAP(mapNumber) (((u32)(((mapNumber) << 16) + 0xFF5C0000) >> 16) <= 0xB)

/* Designed maps are stored in design map slots 0 to 0xB. */
#define DESIGN_MAP_SLOT(mapNumber) ((u8)((mapNumber) + 0x5C))

#define PREVIEW_MAP_DESIGN_SIZE  0x728
#define PREVIEW_MAP_BUILTIN_SIZE 0xA14

#define PALETTE_SIZE                    0x20
#define PALETTE_OFFSET_ARMY_PLAYER1     0x180
#define PALETTE_OFFSET_ARMY_PLAYER2     0x1A0
#define PALETTE_OFFSET_ARMY_PLAYER3     0x1C0
#define PALETTE_OFFSET_ARMY_PLAYER4     0x1E0
#define PALETTE_OFFSET_BUILDING_NEUTRAL 0x300
#define PALETTE_OFFSET_BUILDING_PLAYER1 0x320
#define PALETTE_OFFSET_BUILDING_PLAYER2 0x340
#define PALETTE_OFFSET_BUILDING_PLAYER3 0x360
#define PALETTE_OFFSET_BUILDING_PLAYER4 0x380
#define PALETTE_OFFSET_BUILDING_EXTRA   0x3A0
#define PALETTE_OFFSET_MAP_ICON         0x140
#define BUILDING_PALETTE_EXTRA_OFFSET   0xC0

/*
 * Allocates the preview map and fills it with the original layout of map number mapNumber: from
 * save memory for designed maps (0xA4 to 0xAF), otherwise by decompressing the built-in map.
 */
void LoadPreviewMap(u16 mapNumber)
{
    if (IS_DESIGN_MAP(mapNumber))
    {
        AllocateMemory(PREVIEW_MAP_DESIGN_SIZE);
        ((s32 (*)())SetPreviewMap)();
        ((s32 (*)(s32, s32))LoadSaveFile)(8, (s32)gPreviewMap);
        return;
    }

    AllocateMemory(PREVIEW_MAP_BUILTIN_SIZE);
    ((s32 (*)())SetPreviewMap)();
    LZ77UnCompWram(gMapInfos[mapNumber].data, (s32)gPreviewMap);
}

/* Frees the memory of the preview map. */
void FreePreviewMap(void)
{
    FreeMemory((s32)gPreviewMap);
}

/*
 * Loads the palettes of the map screen: army and building palettes according to each player's
 * army, common palettes, then the weather, cursor and window graphics.
 */
void LoadMapPalettes(void)
{
    LoadPalette(((gPlayers[1].army - 1) << 5) + &gArmyPalettes, PALETTE_OFFSET_ARMY_PLAYER1, PALETTE_SIZE);
    LoadPalette(((gPlayers[2].army - 1) << 5) + &gArmyPalettes, PALETTE_OFFSET_ARMY_PLAYER2, PALETTE_SIZE);
    LoadPalette(((gPlayers[3].army - 1) << 5) + &gArmyPalettes, PALETTE_OFFSET_ARMY_PLAYER3, PALETTE_SIZE);
    LoadPalette(((gPlayers[4].army - 1) << 5) + &gArmyPalettes, PALETTE_OFFSET_ARMY_PLAYER4, PALETTE_SIZE);
    LoadPalette((gPlayers[0].army << 5) + &gBuildingPalettes, PALETTE_OFFSET_BUILDING_NEUTRAL, PALETTE_SIZE);
    LoadPalette((gPlayers[1].army << 5) + &gBuildingPalettes, PALETTE_OFFSET_BUILDING_PLAYER1, PALETTE_SIZE);
    LoadPalette((gPlayers[2].army << 5) + &gBuildingPalettes, PALETTE_OFFSET_BUILDING_PLAYER2, PALETTE_SIZE);
    LoadPalette((gPlayers[3].army << 5) + &gBuildingPalettes, PALETTE_OFFSET_BUILDING_PLAYER3, PALETTE_SIZE);
    LoadPalette((gPlayers[4].army << 5) + &gBuildingPalettes, PALETTE_OFFSET_BUILDING_PLAYER4, PALETTE_SIZE);
    LoadPalette(&gBuildingPalettes + BUILDING_PALETTE_EXTRA_OFFSET, PALETTE_OFFSET_BUILDING_EXTRA,
                PALETTE_SIZE);
    LoadPalette(&gMapIconPalette, PALETTE_OFFSET_MAP_ICON, PALETTE_SIZE);
    LoadPalette(&gMapSpritePalette2, 0x240, PALETTE_SIZE);
    LoadWeatherGraphics(gGameState.weather);
    LoadCursorGraphics();
    LoadWindowGraphics(gActivePlayer);
    LoadPlayerArmyPalette(gActivePlayer);
}

/* Returns the address of the name of the map being played. */
s32 GetCurrentMapName(void)
{
    return (s32)gMap->name;
}

/* Returns the number of players of the map being played. */
u8 GetCurrentMapPlayerCount(void)
{
    return gMap->playerCount;
}

/*
 * Returns the number of players of map number mapNumber, from the map table or, for designed maps (0xA4
 * to 0xAF), from the design map slot.
 */
u8 GetMapPlayerCount(u16 mapNumber)
{
    u16 mapIndex = mapNumber;

    if (IS_DESIGN_MAP(mapNumber))
    {
        return (u8)GetDesignMapPlayerCount(DESIGN_MAP_SLOT(mapIndex));
    }

    return gMapInfos[mapIndex].playerCount;
}

/*
 * Returns a pointer to the name of map number mapNumber, from the map table or, for designed maps (0xA4
 * to 0xAF), from the design map slot.
 */
void *GetMapName(u16 mapNumber)
{
    u16 mapIndex = mapNumber;

    if (IS_DESIGN_MAP(mapNumber))
    {
        return GetDesignMapName(DESIGN_MAP_SLOT(mapIndex));
    }

    return gMapInfos[mapIndex].name;
}
