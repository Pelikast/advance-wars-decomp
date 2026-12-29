/*
 * Map editor property and HQ handling: placing and removing properties, recording and finding
 * army HQs, counting production properties, checking whether a design map is playable, and
 * remapping the armies of a map.
 */

#include "map.h"
#include "unit.h"
#include "turn.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"

#define MAX_EDITOR_PROPERTIES       60
#define MAX_MAP_PROPERTIES          92
#define MAX_EDITOR_PROPERTIES_INDEX (MAX_EDITOR_PROPERTIES - 1)
#define MAX_MAP_PROPERTIES_INDEX    (MAX_MAP_PROPERTIES - 1)

#define PROPERTY_KIND_NONE   0
#define PROPERTY_KIND_NORMAL 1
#define PROPERTY_KIND_HQ     2

#define PROPERTY_LIST_END 0xFF
#define NO_HQ_POSITION    0xFF

/* Terrain value of each army's HQ, with its owner bits. */
#define HQ_ARMY1 (TERRAIN_HQ | 0x20)
#define HQ_ARMY2 (TERRAIN_HQ | 0x40)
#define HQ_ARMY3 (TERRAIN_HQ | 0x60)
#define HQ_ARMY4 (TERRAIN_HQ | 0x80)

/* Tables used by the map editor and the army remapping functions. */
extern const u8 gArmy1PackedSlots[];
extern const u8 gArmy2PackedSlots[];
extern const u8 gArmy3PackedSlots[];
extern const u8 gArmy4PackedSlots[];
extern const u8 gArmyColors[];
extern const u16 gHqTiles[];
extern const u16 gCityTiles[];
extern const u16 gBaseTiles[];
extern const u16 gAirportTiles[];
extern const u16 gPortTiles[];
extern u8 gSlot1OriginalArmies[];
extern u8 gSlot2OriginalArmies[];
extern u8 gSlot3OriginalArmies[];
extern u8 gSlot4OriginalArmies[];

/* Packed army color slots of the map editor: two rows of 16 entries; row1 is the color row. */
struct PackedArmySlots
{
    u8 row0[16];
    u8 row1[16];
};

#define OWNER_BITS_ARMY1 0x20
#define OWNER_BITS_ARMY2 0x40
#define OWNER_BITS_ARMY3 0x60
#define OWNER_BITS_ARMY4 0x80

#define ARMY_MASK_TABLE_SIZE        16
#define PACKED_SLOT_ROW_SIZE        0x10
#define ARMY_SLOT_NUMBER(entry)     ((entry) >> 1)
#define ARMY_SLOT_INDEX(entry)      (((entry) >> 1) - 1)
#define ARMY_SLOT_TILE_INDEX(entry) (((entry) - 2) >> 1)
#define PACKED_SLOT_OWNER(entry)    ((entry) << 4)
#define ARMY_MASK_BIT_ARMY1         8
#define ARMY_MASK_BIT_ARMY2         4
#define ARMY_MASK_BIT_ARMY3         2
#define ARMY_MASK_BIT_ARMY4         1

/*
 * Places the property terrain value at cell x, y, up to 60 properties. If it is an HQ, the army's
 * previous HQ becomes plain; then updates both property lists and the terrain around.
 */
void PlaceProperty(s32 x, s32 y, s32 property)
{
    s32 hqX;
    s32 hqY;
    u16 propertyTile;

    if (gMapEditor->placedCounts[0] > MAX_EDITOR_PROPERTIES_INDEX
        && GetPropertyKindAt(x, y) == PROPERTY_KIND_NONE)
        return;

    if (GetHqPosition(property, &hqX, &hqY) != 0)
    {
        ClearHqPosition(property);
        RemovePropertyAt(hqX, hqY);
        SetMapTerrain(hqX, hqY, TERRAIN_PLAIN);
        SetLandTileAndRefreshAround(hqX, hqY, 1);
    }

    if (GetPropertyKindAt(x, y) == PROPERTY_KIND_HQ)
    {
        ClearHqPosition(gMap->terrain[gMap->rowOffsets[y] + x]);
    }

    propertyTile = GetPropertyTile(property);

    if (GetPropertyKindAt(x, y) != PROPERTY_KIND_NONE)
    {
        if (gMap->terrain[gMap->rowOffsets[y] + x] == property)
            return;

        RemovePropertyAt(x, y);
    }

    SetMapTerrain(x, y, property);
    SetLandTileAndRefreshAround(x, y, propertyTile);
    AddPropertyToLists(x, y, property);
    BuildPropertyLists();
    SetHqPosition(property, x, y);
    RefreshAdjacentRivers(x, y);
    RemoveInvalidRiverMouthsAroundCell(x, y);
    RefreshNeighborTiles(x, y);
    RemoveInvalidReefsAroundCell(x, y);
    SplitForestAroundCell(x, y);
}

/*
 * Adds property at cell x, y to the end of both property lists, writes its number in the map's
 * property layer and raises the editor's property count.
 */
void AddPropertyToLists(s32 x, s32 y, s32 property)
{
    if (gMapEditor->placedCounts[0] <= MAX_MAP_PROPERTIES_INDEX)
    {
        s32 idx = gMapEditor->placedCounts[0];

        gMap->propertyNumbers[gMap->rowOffsets[y] + x] = idx;

        gProperties[idx].terrain = property;
        gProperties[idx].x = x;
        gProperties[idx].y = y;
        gProperties[idx].aiClaimCount = 0;
        gProperties[idx + 1].terrain |= PROPERTY_LIST_END;

        gBuildings[idx].terrain = property;
        gBuildings[idx].x = x;
        gBuildings[idx].y = y;

        idx++;
        gBuildings[idx].terrain |= PROPERTY_LIST_END;

        gMapEditor->placedCounts[0] = idx;
    }
}

/*
 * Removes the property at cell x, y from both property lists, lowers the editor's property count,
 * and forgets the HQ position if it was an HQ; the terrain itself is not changed.
 */
void RemovePropertyAt(s32 x, s32 y)
{
    s32 terrain;
    s32 i;
    struct Building *building;

    terrain = gMap->terrain[gMap->rowOffsets[y] + x];
    if (GetPropertyKind(terrain) == PROPERTY_KIND_HQ)
        ClearHqPosition(terrain);
    for (i = 0, building = gBuildings; i < MAX_MAP_PROPERTIES && building[i].terrain != PROPERTY_LIST_END;
         i++)
    {
        if (building[i].terrain != 0 && building[i].x == x && building[i].y == y)
        {
            gProperties[i].terrain = 0;
            building[i].terrain = 0;
            gMapEditor->placedCounts[0]--;
            if (gMapEditor->placedCounts[0] < 0)
                gMapEditor->placedCounts[0] = 0;
        }
    }
}

/* Returns how many of the four armies have an HQ on the edited map. */
s32 CountHqs(void)
{
    s32 hqX;
    s32 hqY;
    s32 count;

    count = GetHqPosition(HQ_ARMY1, &hqX, &hqY);
    count += GetHqPosition(HQ_ARMY3, &hqX, &hqY);
    count += GetHqPosition(HQ_ARMY2, &hqX, &hqY);
    return count + GetHqPosition(HQ_ARMY4, &hqX, &hqY);
}

/*
 * Writes to x and y the position of the HQ of the given army type; returns 1 if it is on the map,
 * otherwise 0.
 */
s32 GetHqPosition(s32 hqType, s32 *x, s32 *y)
{
    s32 armyIndex;
    s32 found = 0;

    switch (hqType)
    {
    case HQ_ARMY1:
        armyIndex = 0;
        break;
    case HQ_ARMY2:
        armyIndex = 1;
        break;
    case HQ_ARMY3:
        armyIndex = 2;
        break;
    case HQ_ARMY4:
        armyIndex = 3;
        break;
    default:
        return found;
    }

    if ((s8)gMapEditor->hqXs[armyIndex] >= 0)
    {
        if ((s8)gMapEditor->hqYs[armyIndex] >= 0)
        {
            *x = (s8)gMapEditor->hqXs[armyIndex];
            *y = (s8)gMapEditor->hqYs[armyIndex];
            found = 1;
        }
    }
    return found;
}

/*
 * Records in the editor state the position x, y of the HQ of the given army type; other terrain
 * types are ignored.
 */
void SetHqPosition(s32 hqType, s32 x, s32 y)
{
    s32 armyIndex;

    switch (hqType)
    {
    case HQ_ARMY1:
        armyIndex = 0;
        break;
    case HQ_ARMY2:
        armyIndex = 1;
        break;
    case HQ_ARMY3:
        armyIndex = 2;
        break;
    case HQ_ARMY4:
        armyIndex = 3;
        break;
    default:
        return;
    }

    gMapEditor->hqXs[armyIndex] = x;
    gMapEditor->hqYs[armyIndex] = y;
}

/*
 * Sets the recorded position of the HQ of the given army type to no position, meaning that the
 * army has no HQ; other terrain types are ignored.
 */
void ClearHqPosition(s32 hqType)
{
    s32 armyIndex;

    switch (hqType)
    {
    case HQ_ARMY1:
        armyIndex = 0;
        break;
    case HQ_ARMY2:
        armyIndex = 1;
        break;
    case HQ_ARMY3:
        armyIndex = 2;
        break;
    case HQ_ARMY4:
        armyIndex = 3;
        break;
    default:
        return;
    }

    gMapEditor->hqXs[armyIndex] |= NO_HQ_POSITION;
    gMapEditor->hqYs[armyIndex] |= NO_HQ_POSITION;
}

/* Returns 2 if the terrain type is an HQ, 1 if it is a city, base, airport or port, and 0 if it
 * is not a property; owner bits are ignored. */
s32 GetPropertyKind(s32 terrain)
{
    s32 kind;

    kind = PROPERTY_KIND_NONE;
    switch (TERRAIN_TYPE(terrain))
    {
    case TERRAIN_HQ:
        kind = PROPERTY_KIND_HQ;
        break;
    case TERRAIN_CITY:
    case TERRAIN_AIRPORT:
    case TERRAIN_PORT:
    case TERRAIN_BASE:
        kind = PROPERTY_KIND_NORMAL;
        break;
    }
    return kind;
}

/* Returns the property kind of cell x, y: 2 for an HQ, 1 for another property, 0 for none. */
s32 GetPropertyKindAt(s32 x, s32 y)
{
    return GetPropertyKind(TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]));
}

/* Returns the number of properties in the building list, skipping removed entries. */
s32 CountProperties(void)
{
    s32 count;
    struct Building *building;
    u8 terrain;

    count = 0;
    building = gBuildings;
    if (building->terrain != PROPERTY_LIST_END)
    {
        do
        {
            terrain = building->terrain;
            if (terrain != 0)
                count++;
            building++;
        } while ((s32)building <= (s32)(gBuildings + MAX_MAP_PROPERTIES_INDEX)
                 && building->terrain != PROPERTY_LIST_END);
    }
    return count;
}

/*
 * Returns how many properties in the building list have exactly terrain type property, owner
 * bits included.
 */
s32 CountPropertiesOfType(s32 property)
{
    s32 count;
    struct Building *building;
    u8 terrain;

    count = 0;
    building = gBuildings;
    if (building->terrain != PROPERTY_LIST_END)
    {
        do
        {
            terrain = building->terrain;
            if (terrain != 0 && terrain == property)
                count++;
            building++;
        } while ((s32)building <= (s32)(gBuildings + MAX_MAP_PROPERTIES_INDEX)
                 && building->terrain != PROPERTY_LIST_END);
    }
    return count;
}

/*
 * Clears the four recorded HQ positions, fills them again from the building list and returns the
 * number of HQs found.
 */
s32 FindHqPositions(void)
{
    s32 i;
    s32 byteOffset;
    s32 count;
    u8 *entry;

    count = 0;
    i = 0;
    do
    {
        gMapEditor->hqXs[i] |= NO_HQ_POSITION;
        gMapEditor->hqYs[i] |= NO_HQ_POSITION;
        i += 1;
    } while (i <= 3);

    i = 0;
    if (((u8 *)gBuildings)[0] != PROPERTY_LIST_END)
    {
        byteOffset = 0;
        while (1)
        {
            if (((u8 *)gBuildings)[byteOffset] != 0)
            {
                switch (((u8 *)gBuildings)[byteOffset])
                {
                case HQ_ARMY1:
                case HQ_ARMY2:
                case HQ_ARMY3:
                case HQ_ARMY4:
                    entry = (u8 *)gBuildings + byteOffset;
                    SetHqPosition(entry[0], entry[1], entry[2]);
                    count += 1;
                    break;
                }
            }
            byteOffset += 4;
            i += 1;
            if (i > MAX_MAP_PROPERTIES_INDEX)
                break;
            if (((u8 *)gBuildings)[byteOffset] == PROPERTY_LIST_END)
                break;
        }
    }
    return count;
}

/*
 * Returns how many bases, airports and ports belong to the army whose HQ terrain is hqType, or -1
 * if that army has no HQ.
 */
s32 CountArmyProductionProperties(s32 hqType)
{
    s32 x;
    s32 y;
    s32 total;

    if (GetHqPosition(hqType, &x, &y) == 0)
        return -1;

    total = 0;
    switch (hqType)
    {
    case HQ_ARMY1:
        total = CountPropertiesOfType(TERRAIN_BASE | OWNER_BITS_ARMY1);
        total += CountPropertiesOfType(TERRAIN_AIRPORT | OWNER_BITS_ARMY1);
        total += CountPropertiesOfType(TERRAIN_PORT | OWNER_BITS_ARMY1);
        break;
    case HQ_ARMY2:
        total = CountPropertiesOfType(TERRAIN_BASE | OWNER_BITS_ARMY2);
        total += CountPropertiesOfType(TERRAIN_AIRPORT | OWNER_BITS_ARMY2);
        total += CountPropertiesOfType(TERRAIN_PORT | OWNER_BITS_ARMY2);
        break;
    case HQ_ARMY3:
        total = CountPropertiesOfType(TERRAIN_BASE | OWNER_BITS_ARMY3);
        total += CountPropertiesOfType(TERRAIN_AIRPORT | OWNER_BITS_ARMY3);
        total += CountPropertiesOfType(TERRAIN_PORT | OWNER_BITS_ARMY3);
        break;
    case HQ_ARMY4:
        total = CountPropertiesOfType(TERRAIN_BASE | OWNER_BITS_ARMY4);
        total += CountPropertiesOfType(TERRAIN_AIRPORT | OWNER_BITS_ARMY4);
        total += CountPropertiesOfType(TERRAIN_PORT | OWNER_BITS_ARMY4);
        break;
    }
    return total;
}

/*
 * Returns 1 if at least two armies have an HQ and every army with an HQ also has a base, airport,
 * port or unit.
 */
s32 IsDesignMapPlayable(void)
{
    s32 army1Production;
    s32 isPlayable;
    s32 army4Present;
    s32 armiesPresent;
    s32 army3Present;
    s32 army2Present;
    s32 army1Present;

    armiesPresent = 0;
    army1Production = CountArmyProductionProperties(HQ_ARMY1);
    army1Present = army1Production;
    if (army1Production == 0)
    {
        if (CountPlayerUnits(1) > 0)
        {
            armiesPresent = 1;
            army1Present = 1;
        }
    }
    else if (army1Present > 0)
    {
        armiesPresent = 1;
    }

    army2Present = CountArmyProductionProperties(HQ_ARMY2);
    if (army2Present == 0)
    {
        if (CountPlayerUnits(2) > 0)
        {
            armiesPresent += 1;
            army2Present = 1;
        }
    }
    else if (army2Present > 0)
    {
        armiesPresent += 1;
    }

    army3Present = CountArmyProductionProperties(HQ_ARMY3);
    if (army3Present == 0)
    {
        if (CountPlayerUnits(3) > 0)
        {
            armiesPresent += 1;
            army3Present = 1;
        }
    }
    else if (army3Present > 0)
    {
        armiesPresent += 1;
    }

    army4Present = CountArmyProductionProperties(HQ_ARMY4);
    if (army4Present == 0)
    {
        if (CountPlayerUnits(4) > 0)
        {
            armiesPresent += 1;
            army4Present = 1;
        }
    }
    else if (army4Present > 0)
    {
        armiesPresent += 1;
    }

    isPlayable = 0;
    if (army1Present != 0 && army2Present != 0 && army3Present != 0 && army4Present != 0 && armiesPresent > 1)
        isPlayable = 1;
    return isPlayable;
}

/*
 * Finds the mask of armies present (0 to 15, one bit per army) that matches the four army colors
 * in the game state; returns 0 if none matches.
 */
s32 GetArmyMaskFromColors(void)
{
    s32 mask = 0;
    s32 i;
    u8 firstArmyColor;

    for (i = 0; i < ARMY_MASK_TABLE_SIZE; i++)
    {
        firstArmyColor = gGameState.armies[1];
        if ((ARMY_SLOT_NUMBER(gSlot1OriginalArmies[i]) == firstArmyColor)
            && (ARMY_SLOT_NUMBER(gSlot2OriginalArmies[i]) == gGameState.armies[2])
            && (ARMY_SLOT_NUMBER(gSlot3OriginalArmies[i]) == gGameState.armies[3])
            && (ARMY_SLOT_NUMBER(gSlot4OriginalArmies[i]) == gGameState.armies[4]))
        {
            mask = i;
            break;
        }
    }
    return mask;
}

/*
 * Changes the owner and tile of every property on the map. With mode = 0, packs the armies
 * that have an HQ into the first player places, stores their colors and returns the mask of
 * armies. With mode = 1, restores the original armies from mask and returns it.
 */
s32 RemapMapArmies(s32 mode, s32 mask)
{
    s32 armyMask;
    s32 x;
    s32 y;
    s32 cell;
    s32 tileNumber;

    if (mode == 0)
    {
        armyMask = (CountArmyProductionProperties(HQ_ARMY1) >= 0) ? 8 : 0;
        if (CountArmyProductionProperties(HQ_ARMY2) >= 0)
            armyMask |= 4;
        if (CountArmyProductionProperties(HQ_ARMY3) >= 0)
            armyMask |= 2;
        if (CountArmyProductionProperties(HQ_ARMY4) >= 0)
            armyMask |= 1;
        gGameState.armies[1] =
            gArmyColors[(((struct PackedArmySlots *)gArmy1PackedSlots)->row1[armyMask] >> 1) - 1];
        gGameState.armies[2] =
            gArmyColors[(((struct PackedArmySlots *)gArmy2PackedSlots)->row1[armyMask] >> 1) - 1];
        gGameState.armies[3] =
            gArmyColors[(((struct PackedArmySlots *)gArmy3PackedSlots)->row1[armyMask] >> 1) - 1];
        gGameState.armies[4] =
            gArmyColors[(((struct PackedArmySlots *)gArmy4PackedSlots)->row1[armyMask] >> 1) - 1];
    }
    else
    {
        armyMask = mask;
        gPlayers[1].army = 1;
        gPlayers[2].army = 2;
        gPlayers[3].army = 3;
        gPlayers[4].army = 4;
    }

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            cell = gMap->terrain[gMap->rowOffsets[y] + x];
            switch (cell & 0xE0)
            {
            case 0x20:
                cell = (cell & 0x1F) | (gArmy1PackedSlots[armyMask + mode * 0x10] << 4);
                gMap->terrain[gMap->rowOffsets[y] + x] = cell;
                switch (cell & 0x1F)
                {
                case TERRAIN_HQ:
                    tileNumber = gHqTiles[(gArmy1PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_CITY:
                    tileNumber = gCityTiles[(gArmy1PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_BASE:
                    tileNumber = gBaseTiles[(gArmy1PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_AIRPORT:
                    tileNumber = gAirportTiles[(gArmy1PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_PORT:
                    tileNumber = gPortTiles[(gArmy1PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                default:
                    tileNumber = -1;
                    break;
                }
                if (tileNumber >= 0)
                    gMap->tiles[gMap->rowOffsets[y] + x] = tileNumber;
                break;
            case 0x40:
                cell = (cell & 0x1F) | (gArmy2PackedSlots[armyMask + mode * 0x10] << 4);
                gMap->terrain[gMap->rowOffsets[y] + x] = cell;
                switch (cell & 0x1F)
                {
                case TERRAIN_HQ:
                    tileNumber = gHqTiles[(gArmy2PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_CITY:
                    tileNumber = gCityTiles[(gArmy2PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_BASE:
                    tileNumber = gBaseTiles[(gArmy2PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_AIRPORT:
                    tileNumber = gAirportTiles[(gArmy2PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_PORT:
                    tileNumber = gPortTiles[(gArmy2PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                default:
                    tileNumber = -1;
                    break;
                }
                if (tileNumber >= 0)
                    gMap->tiles[gMap->rowOffsets[y] + x] = tileNumber;
                break;
            case 0x60:
                cell = (cell & 0x1F) | (gArmy3PackedSlots[armyMask + mode * 0x10] << 4);
                gMap->terrain[gMap->rowOffsets[y] + x] = cell;
                switch (cell & 0x1F)
                {
                case TERRAIN_HQ:
                    tileNumber = gHqTiles[(gArmy3PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_CITY:
                    tileNumber = gCityTiles[(gArmy3PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_BASE:
                    tileNumber = gBaseTiles[(gArmy3PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_AIRPORT:
                    tileNumber = gAirportTiles[(gArmy3PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_PORT:
                    tileNumber = gPortTiles[(gArmy3PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                default:
                    tileNumber = -1;
                    break;
                }
                if (tileNumber >= 0)
                    gMap->tiles[gMap->rowOffsets[y] + x] = tileNumber;
                break;
            case 0x80:
                cell = (cell & 0x1F) | (gArmy4PackedSlots[armyMask + mode * 0x10] << 4);
                gMap->terrain[gMap->rowOffsets[y] + x] = cell;
                switch (cell & 0x1F)
                {
                case TERRAIN_HQ:
                    tileNumber = gHqTiles[(gArmy4PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_CITY:
                    tileNumber = gCityTiles[(gArmy4PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_BASE:
                    tileNumber = gBaseTiles[(gArmy4PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_AIRPORT:
                    tileNumber = gAirportTiles[(gArmy4PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                case TERRAIN_PORT:
                    tileNumber = gPortTiles[(gArmy4PackedSlots[armyMask + mode * 0x10] - 2) >> 1];
                    break;
                default:
                    tileNumber = -1;
                    break;
                }
                if (tileNumber >= 0)
                    gMap->tiles[gMap->rowOffsets[y] + x] = tileNumber;
                break;
            }
        }
    }

    return armyMask;
}
