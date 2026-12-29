/*
 * Design maps: slot groups, names and summaries, previews, loading, saving, and the packed map
 * format shared by the save slots.
 */

#include "graphics.h"
#include "unit.h"
#include "menu.h"
#include "editor.h"
#include "save.h"
#include "lib.h"

#define DESIGN_MAP_FIRST_NUMBER     0xA4
#define DESIGN_MAP_COUNT            12
#define DESIGN_MAP_GROUP_SIZE       3
#define DESIGN_MAP_EMPTY            0xFF
#define DESIGN_MAP_SAVE_SLOT_OFFSET 5
#define DESIGN_MAP_SAVE_SIZE        0x728
#define DESIGN_MAP_UNIT_TYPE_MASK   0x3F /* unit type of a packed map unit byte */

/* Army bits of a packed map unit byte, and number of unit slots per army: 64. */
#define ARMY_INDEX_SHIFT 6

/* Size of a block of video memory a background control selects, in bytes. */
#define TILESET_BLOCK_SIZE 0x4000

/* Base of video memory, where tile data and tilemaps are. */
#define VIDEO_MEMORY_BASE 0x06000000

extern u8 gBlankMapName[];
extern u8 gDesignMapPlayerArmies[];
extern u8 gNoFileText[];

/* One unit entry of a packed design map: low 6 bits = unit type, high 2 bits = army. */
struct DesignMapUnitByte
{
    u8 raw;
} __attribute__((packed));

/* A packed design map seen as an array of unit entries starting at offset 0x4CD. */
struct DesignMapUnitBytes
{
    u8 pad[0x4CD];
    struct DesignMapUnitByte entries[1];
};

/* Owner bits of player 1 in a terrain byte. */
#define PLAYER_1_OWNER_BITS 0x20

/*
 * For designed maps (0xA4 to 0xAF) returns the number, from 1 to 4, of the group of three the map
 * belongs to; returns 1 for any other map.
 */
u8 GetDesignMapGroup(u16 mapNumber)
{
    u32 offset;

    offset = mapNumber - DESIGN_MAP_FIRST_NUMBER;
    if (!((u16)offset <= DESIGN_MAP_COUNT - 1))
        return 1;
    return (u8)(Div(offset, DESIGN_MAP_GROUP_SIZE) + 1);
}

/*
 * Returns 1 if map mapNumber has a valid player count, 0 if the count is 0 (map not fit for play)
 * or 0xFF (empty design slot).
 */
u8 IsMapPlayable(u16 mapNumber)
{
    u8 count;

    count = GetMapPlayerCount(mapNumber);
    if (count == DESIGN_MAP_EMPTY || count == 0)
        return 0;
    return 1;
}

/* Copies the zero-terminated string source to dest. */
void CopyString(u8 *dest, u8 *source)
{
    u8 i;

    for (i = 0; source[i] != 0; i++)
    {
        dest[i] = source[i];
        dest[i + 1] = source[i + 1]; /* needed to match */
    }
    dest[i] = 0;
}

/*
 * Copies a designed map's title to name and returns 1, or 0 if its slot is empty.
 */
u8 CopyDesignMapName(u8 slot, u8 *name)
{
    if (gDesignMapInfos[slot].playerCount == DESIGN_MAP_EMPTY)
        return 0;
    CopyString(name, gDesignMapInfos[slot].name);
    return 1;
}

/*
 * Returns a pointer to a designed map's title, or to the 'no file' text if its slot is empty.
 */
u8 *GetDesignMapName(u8 slot)
{
    if (gDesignMapInfos[slot].playerCount == DESIGN_MAP_EMPTY)
        return gNoFileText;
    return gDesignMapInfos[slot].name;
}

/*
 * Returns the number of players of the designed map in slot slot (0 = not playable, 0xFF = empty
 * slot).
 */
u8 GetDesignMapPlayerCount(s32 slot)
{
    u32 offset;
    u8 *infos;

    offset = (u32)(slot << 24);
    infos = (u8 *)gDesignMapInfos;
    return *(u8 *)(infos + (offset >> 19) + 0x15);
}

/*
 * Shows the preview of the designed map in this slot on background 1 and restores the scroll
 * registers after drawing; returns 0 if the save is not valid, 1 otherwise.
 */
s32 ShowDesignMapPreviewOnBg1(s32 slot)
{
    u32 slotShifted;
    struct DesignMap *map;
    u32 saveSlot;
    u16 scrollY;
    u16 scrollX;

    slotShifted = slot << 24;
    map = &gSaveBuffer.contents.designMap;
    saveSlot = (slotShifted + (DESIGN_MAP_SAVE_SLOT_OFFSET << 24)) >> 24;
    if (CheckSaveFile(saveSlot) != 0)
        return 0;
    ((s32 (*)(u32, void *))LoadSaveFile)(saveSlot, map);
    SetPreviewMap((s32)map);
    SetArmyColorsFromDesignMap(map);
    scrollY = *(vu16 *)&gBg0ScrollY;
    scrollX = *(vu16 *)&gBg0ScrollX;
    DrawLoadedMapPreview(gBg1Cnt.tilesetBlock * TILESET_BLOCK_SIZE + VIDEO_MEMORY_BASE, 1, 0, 0, 5);
    gBg0ScrollY = scrollY;
    gBg0ScrollX = scrollX;
    return 1;
}

/*
 * Shows the preview of the designed map in this slot on background 0 at column x, row y;
 * returns 0 if the save is not valid, 1 otherwise.
 */
s32 ShowDesignMapPreview(s32 x, s32 y, s32 slot)
{
    u32 slotShifted;
    struct DesignMap *map;
    u32 saveSlot;

    slotShifted = slot << 24;
    map = &gSaveBuffer.contents.designMap;
    saveSlot = (slotShifted + (DESIGN_MAP_SAVE_SLOT_OFFSET << 24)) >> 24;
    if (CheckSaveFile(saveSlot) != 0)
        return 0;
    ((s32 (*)(u32, void *))LoadSaveFile)(saveSlot, map);
    SetPreviewMap((s32)map);
    SetArmyColorsFromDesignMap(map);
    DrawLoadedMapPreview(gBg0Cnt.tilesetBlock * TILESET_BLOCK_SIZE + VIDEO_MEMORY_BASE, 0, x, y, 5);
    return 1;
}

/*
 * Packs the map being edited into the save buffer and draws its preview on background 0 at
 * column x, row y.
 */
void ShowEditedMapPreview(s32 x, s32 y)
{
    struct DesignMap *map = &gSaveBuffer.contents.designMap;

    PackDesignMap(gBlankMapName, map, 1);
    SetPreviewMap((s32)map);
    SetArmyColorsFromPlayers();
    ShowCurrentMapPreview(gBg0Cnt.tilesetBlock * TILESET_BLOCK_SIZE + VIDEO_MEMORY_BASE, 0, x, y, 5);
}

/*
 * Draws the preview of the designed map in this slot at column 0, row 0; returns 0 if the save
 * is not valid.
 */
u8 ShowDesignMapPreviewAtOrigin(u8 slot)
{
    return ShowDesignMapPreview(0, 0, slot);
}

/* Draws the preview of the map currently in memory at column 0, row 0. */
void ShowEditedMapPreviewAtOrigin(void)
{
    ShowEditedMapPreview(0, 0);
}

/*
 * Wraps StopCurrentMapPreview, forwarding both arguments unchanged; stops the palette animation
 * and unit blinking of a map preview.
 */
void StopDesignMapPreview(char *extraArg1, const char *extraArg2)
{
    ((void *(*)(void *, void *))StopCurrentMapPreview)(extraArg1, extraArg2);
}

/*
 * Loads the designed map in this slot with its tiles, units and terrain, copies the name,
 * assigns the units to the armies stored in the map and redraws the view.
 */
void LoadDesignMapForEditing(s32 slot, u8 *name)
{
    ((s32 (*)(u32, void *))LoadSaveFile)((u32)((slot << 24) + (DESIGN_MAP_SAVE_SLOT_OFFSET << 24)) >> 24,
                                         &gSaveBuffer);
    UnpackDesignMap(name, &gSaveBuffer.contents.designMap);
    ReassignArmyUnits(gGameState.armies[1], gGameState.armies[2], gGameState.armies[3], gGameState.armies[4]);
    RedrawMap();
}

/*
 * Installs the designed map in this slot as the current one (size and tiles) and copies its
 * name. With link play on, the packed data is taken as already present in the save buffer.
 */
void LoadDesignMapTiles(u8 slot, u8 *name)
{
    if (gGameState.linkPlay == 0)
    {
        ((s32 (*)(u8, void *))LoadSaveFile)((u8)(slot + DESIGN_MAP_SAVE_SLOT_OFFSET), &gSaveBuffer);
    }
    UnpackDesignMapTiles(name, &gSaveBuffer.contents.designMap);
}

/*
 * Loads the designed map in this slot as the current one and creates the units placed on it.
 */
void LoadDesignMapWithUnits(u8 slot)
{
    ((s32 (*)(u8))LoadDesignMapTiles)(slot);
    CreateDesignMapUnits((struct DesignMapUnitBytes *)&gSaveBuffer.contents.designMap);
}

/*
 * Packs the current map under name, writes it into this design slot and refreshes the summary
 * list; countPlayers is 1 when it is playable, its HQs then count as players.
 */
void SaveDesignMap(u8 slot, u8 *name, u8 countPlayers)
{
    PackDesignMap(name, &gSaveBuffer.contents.designMap, countPlayers);
    if (gIsMapEditorOpen == 0)
    {
        gSaveBuffer.contents.designMap.playerCount = GetCurrentMapPlayerCount();
    }
    WriteSaveFile((u8)(slot + DESIGN_MAP_SAVE_SLOT_OFFSET), (s32)&gSaveBuffer, DESIGN_MAP_SAVE_SIZE);
    RefreshDesignMapList();
}

/*
 * Fills a packed design map: size, tiles, units, name, player armies and property counts;
 * countPlayers is 1 when HQs shall count as players.
 */
void PackDesignMap(u8 *name, struct DesignMap *map, u8 countPlayers)
{
    u8 pad[8]; /* unused, needed to match */
    u8 propertyCounts[6];
    u8 armyPlayerBits[5];
    u16 i, x, y, hqCount;
    u8 unit, terrain;
    struct DesignMap *out = map;

    CopyString(out->name, name);
    out->unk4C4 = 0;
    out->width = gMap->width;
    out->height = gMap->height;
    for (i = 0; i < 5; i++)
        out->playerArmies[i] = 0;
    for (i = 0; i < 6; i++)
        propertyCounts[i] = 0;
    for (i = 0; i < 5; i++)
        armyPlayerBits[gDesignMapPlayerArmies[i]] = (i - 1) << ARMY_INDEX_SHIFT;
    i = 0;
    hqCount = 0;
    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            unit = gMap->units[gMap->rowOffsets[y] + x];
            if (unit != 0)
            {
                struct Unit *unitInfo = &gUnits[unit];

                out->units[i] = armyPlayerBits[(unit >> ARMY_INDEX_SHIFT) + 1] | unitInfo->type;
            }
            else
                out->units[i] = 0;
            out->tiles[i++] = gMap->tiles[gMap->rowOffsets[y] + x];
            terrain = gMap->terrain[gMap->rowOffsets[y] + x];
            switch (TERRAIN_TYPE(terrain))
            {
            case TERRAIN_CITY:
            case TERRAIN_HQ:
            case TERRAIN_AIRPORT:
            case TERRAIN_PORT:
            case TERRAIN_BASE:
            case 17: /* property terrain types not identified */
            case 18:
                propertyCounts[5]++;
                propertyCounts[terrain >> 5]++;
                break;
            }
            if (TERRAIN_TYPE(terrain) == TERRAIN_HQ)
                hqCount++;
        }
    }
    for (i = 0; i < 5; i++)
        if (propertyCounts[0] < propertyCounts[i])
            propertyCounts[0] = propertyCounts[i];
    out->propertyCount = propertyCounts[5];
    out->largestPropertyCount = propertyCounts[0] + 1;
    if (countPlayers == 1)
        out->playerCount = hqCount;
    else
        out->playerCount = 0;
    for (i = 0; i < 5; i++)
        out->playerArmies[i] = gDesignMapPlayerArmies[i];
}

/*
 * Destroys every unit, creates those stored in the packed designed map (army in the top two
 * bits of each entry, type in the low six), then restores the active player.
 */
void CreateDesignMapUnits(struct DesignMapUnitBytes *map)
{
    u16 activePlayer = gActivePlayer;
    u16 activeUnitBase = gActiveArmyUnitBase;
    s32 x, y, i;
    struct DesignMapUnitByte unit;

    ClearAllUnits();
    i = 0;
    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; i++, x++)
        {
            unit = map->entries[i];
            if (unit.raw != 0)
            {
                gActivePlayer = (unit.raw >> ARMY_INDEX_SHIFT) + 1;
                gActiveArmyUnitBase = (unit.raw >> ARMY_INDEX_SHIFT) << ARMY_INDEX_SHIFT;
                CreateReadyUnit(x, y, unit.raw & DESIGN_MAP_UNIT_TYPE_MASK);
            }
        }
    }
    gActivePlayer = activePlayer;
    gActiveArmyUnitBase = activeUnitBase;
}

/*
 * Installs the player count and armies, the size and tiles of a packed map, and copies its name.
 */
void UnpackDesignMapTiles(u8 *name, struct DesignMap *map)
{
    u16 i;
    u16 j;
    u16 k;

    CopyString(name, map->name);
    gMap->playerCount = map->playerCount;
    for (j = 0; j < 5; j++)
        gDesignMapPlayerArmies[j] = map->playerArmies[j];
    gMap->width = map->width;
    gMap->height = map->height;
    InitMapRowOffsets();
    i = 0;
    k = 0;
    for (; i < gMap->height; i++)
    {
        for (j = 0; j < gMap->width; j++)
        {
            gMap->tiles[gMap->rowOffsets[i] + j] = map->tiles[k++];
        }
    }
}

/*
 * Installs the packed map as the current one: tiles, units and terrain, plus a copy of the name.
 */
void UnpackDesignMap(u8 *name, struct DesignMap *map)
{
    UnpackDesignMapTiles(name, map);
    CreateDesignMapUnits((struct DesignMapUnitBytes *)map);
    RebuildMapTerrain();
}

/*
 * Recomputes the terrain layer of the whole map from its tiles, then rebuilds the property lists
 * and redraws the map.
 */
void RebuildMapTerrain(void)
{
    u16 y;
    u16 x;

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            gMap->terrain[gMap->rowOffsets[y] + x] = gTileTerrainTypes[gMap->tiles[gMap->rowOffsets[y] + x]];
        }
    }
    BuildPropertyLists();
    RedrawMap();
}

/*
 * Reads again the summary (name, player count, armies, property counts) of the 12 design map
 * slots.
 */
void RefreshDesignMapList(void)
{
    u8 slot;

    slot = 0;
    do
    {
        ReadDesignMapInfo(slot);
        slot += 1;
    } while ((u32)slot <= DESIGN_MAP_COUNT - 1);
}

/*
 * Fills the summary of design map slot slot from its save file and returns 1; marks it empty
 * (0xFF) and returns 0 if slot is above 3 or the file is not valid.
 */
s32 ReadDesignMapInfo(u8 slot)
{
    struct DesignMap *map = &gSaveBuffer.contents.designMap;
    u8 saveSlot;
    u8 player;

    if (slot > 3 || (saveSlot = slot + DESIGN_MAP_SAVE_SLOT_OFFSET, CheckSaveFile(saveSlot) != 0))
    {
        gDesignMapInfos[slot].playerCount = DESIGN_MAP_EMPTY;
        return 0;
    }
    ((s32 (*)(u8, void *))LoadSaveFile)(saveSlot, map);
    CopyString(gDesignMapInfos[slot].name, map->name);
    gDesignMapInfos[slot].playerCount = map->playerCount;
    gDesignMapInfos[slot].propertyCount = map->propertyCount;
    gDesignMapInfos[slot].lowestCaptureLimit = map->largestPropertyCount;
    for (player = 0; player < 5; player++)
        gDesignMapInfos[slot].armies[player] = map->playerArmies[player];
    return 1;
}

/* Sets the current map number to 0xA4, the first designed map. */
void SelectFirstDesignMap(void)
{
    gGameState.mapNumber = DESIGN_MAP_FIRST_NUMBER;
}

/*
 * If the map has fewer than 4 HQs, lists the armies that own one, rewrites the property owners
 * (every kept army is given owner 1, the others become neutral) and stores the army of each
 * player.
 */
void AssignArmiesFromHqs(void)
{
    s16 i;
    s16 j;
    u8 flags[8];
    u8 colors[8];
    u8 count;
    u8 playerIndex;
    u32 terrain;

    for (i = 0; i <= 4; i++)
    {
        flags[i] = 0;
        colors[i] = 0;
    }

    count = 0;
    for (i = 0; i < gMap->width; i++)
    {
        for (j = 0; j < gMap->height; j++)
        {
            terrain = gMap->terrain[gMap->rowOffsets[j] + i];
            if (TERRAIN_TYPE(terrain) == TERRAIN_HQ)
            {
                flags[terrain >> 5] = 1;
                count++;
                if (count == 4)
                {
                    return;
                }
            }
        }
    }

    playerIndex = 1;
    for (i = 0; i <= 4; i++)
    {
        if (flags[i] != 0)
        {
            flags[i] = 0;
            flags[playerIndex++] = i;
        }
    }

    do
    {
        for (i = 0; i <= 4; i++)
        {
            if (flags[i] != 0)
            {
                colors[flags[i]] = 0x20;
            }
        }
    } while (0);

    for (i = 0; i < gMap->width; i++)
    {
        for (j = 0; j < gMap->height; j++)
        {
            terrain = gMap->terrain[gMap->rowOffsets[j] + i];
            gMap->terrain[gMap->rowOffsets[j] + i] = TERRAIN_TYPE(terrain) + colors[terrain >> 5];
        }
    }

    for (i = 0; i <= 4; i++)
    {
        gPlayers[i].army = flags[i];
    }
}

/* Gives player index i the army colour number i in the map preview palette table. */
void ResetPlayerArmyColors(void)
{
    u8 *colors = gPlayerArmyColors;
    s8 *entry;
    u32 i;

    i = 4;
    entry = colors + 4;
    do
    {
        *entry = i;
        entry -= 1;
        i -= 1;
    } while ((s32)i >= 0);
}

/* Fills the player army colour table from the army number of each of the 5 player structures. */
void SetArmyColorsFromPlayers(void)
{
    s32 player;

    for (player = 0; player <= 4; player++)
        gPlayerArmyColors[player] = gPlayers[player].army;
}

/* Fills the player army colour table from the 5 army numbers of a packed design map. */
void SetArmyColorsFromDesignMap(struct DesignMap *map)
{
    s32 player;

    for (player = 0; player <= 4; player++)
        gPlayerArmyColors[player] = map->playerArmies[player];
}
