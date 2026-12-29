/*
 * Map editor map utilities: clearing and filling memory, setting and querying map cells,
 * terrain types and property tiles.
 */

#include "map.h"
#include "editor.h"

#define SHADOW_TILE_PAIR_COUNT    0x31
#define TILE_NEEDS_MOUNTAIN_BELOW 0x21
#define TILE_SHADED_BY_MOUNTAIN   3

#define TERRAIN_OWNER_1 0x20
#define TERRAIN_OWNER_2 0x40
#define TERRAIN_OWNER_3 0x60
#define TERRAIN_OWNER_4 0x80

extern s16 gShadowTilePairs[];

/* One entry of the terrain palette table: a terrain type and the palette number it uses. */
struct IdMapEntry
{
    u8 id;
    u8 value;
} __attribute__((packed));

extern struct IdMapEntry gTerrainPalettes[];

#define TILE_NUMBER_MASK 0x1FF
#define SIGN_BIT_SHIFT   31

#define PROPERTY_OFFSET_CITY    0
#define PROPERTY_OFFSET_HQ      (TERRAIN_HQ - TERRAIN_CITY)
#define PROPERTY_OFFSET_AIRPORT (TERRAIN_AIRPORT - TERRAIN_CITY)
#define PROPERTY_OFFSET_PORT    (TERRAIN_PORT - TERRAIN_CITY)
#define PROPERTY_OFFSET_BASE    (TERRAIN_BASE - TERRAIN_CITY)

#define TERRAIN_SELECTABLE_COUNT 14
#define UNIT_SELECTABLE_COUNT    19
#define TERRAIN_TYPE_MASK        0x1F
#define UNIT_TYPE_MASK           0x3F

#define DEFAULT_TERRAIN_PALETTE 14
#define TERRAIN_PALETTE_END     0xFF

/* Sets count bytes to 0 starting at dest. */
void ClearBytes(s8 *dest, s32 count)
{
    s8 *bytePtr;
    s32 remaining;

    bytePtr = dest;
    remaining = count;
    if (remaining > 0)
    {
        do
        {
            *bytePtr = 0;
            bytePtr += 1;
            remaining -= 1;
        } while (remaining > 0);
    }
}

/* Sets count bytes to fillValue starting at dest. */
void FillBytes(s8 *dest, s32 count, s32 fillValue)
{
    s8 *bytePtr;
    s32 remaining;

    bytePtr = dest;
    remaining = count;
    if (remaining > 0)
    {
        do
        {
            *bytePtr = fillValue;
            bytePtr += 1;
            remaining -= 1;
        } while (remaining > 0);
    }
}

/* Writes a 16-bit fillValue count times starting at dest. */
void FillHalfwords(s16 *dest, s32 count, s32 fillValue)
{
    while (count > 0)
    {
        *dest++ = fillValue;
        count--;
    }
}

/* Sets the tile number of map cell x, y, kept to 9 bits; a negative value changes nothing. */
void SetMapTile(s32 x, s32 y, s32 tile)
{
    s32 index;

    if (tile >= 0)
    {
        index = gMap->rowOffsets[y] + x;
        gMap->tiles[index] = tile & TILE_NUMBER_MASK;
    }
}

/* Returns 1 if map cell x, y holds exactly terrain, or 0 if it does not or is outside the map. */
s32 IsTerrainAt(s32 x, s32 y, s32 terrain)
{
    s32 found;

    if (x < 0 || y < 0 || y > gMap->height - 1 || x > gMap->width - 1)
        return 0;
    found = 0;
    if (gMap->terrain[gMap->rowOffsets[y] + x] == terrain)
        found = 1;
    return found;
}

/*
 * Sets the terrain type of map cell x, y; if it becomes sea, a unit that cannot stand there is
 * removed.
 */
void SetMapTerrain(s32 x, s32 y, s32 terrain)
{
    s32 index;

    index = gMap->rowOffsets[y] + x;
    gMap->terrain[index] = terrain;
    if (terrain == TERRAIN_SEA)
        RemoveUnitIfTerrainImpassable(x, y);
}

/*
 * Returns the terrain type without its army bits if it is a type usable in the editor (1 to 14, or
 * 19), otherwise 0.
 */
s32 GetBaseTerrainType(s32 terrain)
{
    u32 base;

    base = TERRAIN_TYPE(terrain) - 1;
    switch (base)
    {
    case TERRAIN_PLAIN - 1:
        return TERRAIN_PLAIN;
    case TERRAIN_RIVER - 1:
        return TERRAIN_RIVER;
    case TERRAIN_MOUNTAIN - 1:
        return TERRAIN_MOUNTAIN;
    case TERRAIN_WOOD - 1:
        return TERRAIN_WOOD;
    case TERRAIN_ROAD - 1:
        return TERRAIN_ROAD;
    case TERRAIN_CITY - 1:
        return TERRAIN_CITY;
    case TERRAIN_SEA - 1:
        return TERRAIN_SEA;
    case TERRAIN_HQ - 1:
        return TERRAIN_HQ;
    case 8:
        return 9;
    case TERRAIN_AIRPORT - 1:
        return TERRAIN_AIRPORT;
    case TERRAIN_PORT - 1:
        return TERRAIN_PORT;
    case TERRAIN_BRIDGE - 1:
        return TERRAIN_BRIDGE;
    case TERRAIN_SHOAL - 1:
        return TERRAIN_SHOAL;
    case TERRAIN_BASE - 1:
        return TERRAIN_BASE;
    case TERRAIN_REEF - 1:
        return TERRAIN_REEF;
    default:
        return 0;
    }
}

/*
 * Returns the map tile number of a property from its terrain type with army bits (five property
 * types, neutral or one of four armies), or 0 if it is not a property.
 */
s32 GetPropertyTile(s32 terrain)
{
    s32 tile;
    u32 offset;

    tile = 0;
    offset = terrain - TERRAIN_CITY;
    switch (offset)
    {
    case PROPERTY_OFFSET_CITY:
        tile = 0x1C2;
        break;
    case TERRAIN_OWNER_1 | PROPERTY_OFFSET_CITY:
        tile = 0x1C7;
        break;
    case TERRAIN_OWNER_2 | PROPERTY_OFFSET_CITY:
        tile = 0x1CC;
        break;
    case TERRAIN_OWNER_3 | PROPERTY_OFFSET_CITY:
        tile = 0x1D1;
        break;
    case TERRAIN_OWNER_4 | PROPERTY_OFFSET_CITY:
        tile = 0x1D6;
        break;
    case PROPERTY_OFFSET_HQ:
        tile = 0x1C0;
        break;
    case TERRAIN_OWNER_1 | PROPERTY_OFFSET_HQ:
        tile = 0x1C5;
        break;
    case TERRAIN_OWNER_2 | PROPERTY_OFFSET_HQ:
        tile = 0x1CA;
        break;
    case TERRAIN_OWNER_3 | PROPERTY_OFFSET_HQ:
        tile = 0x1CF;
        break;
    case TERRAIN_OWNER_4 | PROPERTY_OFFSET_HQ:
        tile = 0x1D4;
        break;
    case PROPERTY_OFFSET_AIRPORT:
        tile = 0x1C3;
        break;
    case TERRAIN_OWNER_1 | PROPERTY_OFFSET_AIRPORT:
        tile = 0x1C8;
        break;
    case TERRAIN_OWNER_2 | PROPERTY_OFFSET_AIRPORT:
        tile = 0x1CD;
        break;
    case TERRAIN_OWNER_3 | PROPERTY_OFFSET_AIRPORT:
        tile = 0x1D2;
        break;
    case TERRAIN_OWNER_4 | PROPERTY_OFFSET_AIRPORT:
        tile = 0x1D7;
        break;
    case PROPERTY_OFFSET_PORT:
        tile = 0x1C4;
        break;
    case TERRAIN_OWNER_1 | PROPERTY_OFFSET_PORT:
        tile = 0x1C9;
        break;
    case TERRAIN_OWNER_2 | PROPERTY_OFFSET_PORT:
        tile = 0x1CE;
        break;
    case TERRAIN_OWNER_3 | PROPERTY_OFFSET_PORT:
        tile = 0x1D3;
        break;
    case TERRAIN_OWNER_4 | PROPERTY_OFFSET_PORT:
        tile = 0x1D8;
        break;
    case PROPERTY_OFFSET_BASE:
        tile = 0x1C1;
        break;
    case TERRAIN_OWNER_1 | PROPERTY_OFFSET_BASE:
        tile = 0x1C6;
        break;
    case TERRAIN_OWNER_2 | PROPERTY_OFFSET_BASE:
        tile = 0x1CB;
        break;
    case TERRAIN_OWNER_3 | PROPERTY_OFFSET_BASE:
        tile = 0x1D0;
        break;
    case TERRAIN_OWNER_4 | PROPERTY_OFFSET_BASE:
        tile = 0x1D5;
        break;
    }
    return tile;
}

/*
 * Returns 1 if cell x, y counts as land when coasts are drawn: not sea, shoal or reef, and neither
 * a bridge over sea nor a river mouth.
 */
s32 IsCoastalLandAt(s32 x, s32 y)
{
    s32 index;
    s32 isSeaBridge;
    s32 isRiverMouth;
    s32 isCoastalLand;
    u8 terrain;

    index = gMap->rowOffsets[y] + x;
    terrain = gMap->terrain[index];
    if (terrain == TERRAIN_RIVER)
        isRiverMouth = IsRiverMouthAt(x, y);
    else
        isRiverMouth = 0;
    isSeaBridge = IsSeaBridgeAt(x, y);
    isCoastalLand = 0;
    if (terrain != TERRAIN_SEA && terrain != TERRAIN_SHOAL && terrain != TERRAIN_REEF && isSeaBridge == 0
        && isRiverMouth == 0)
        isCoastalLand = 1;
    return isCoastalLand;
}

/* Returns 1 if the terrain of cell x, y is not sea, shoal or reef. */
u32 IsLandOrRiverAt(s32 x, s32 y)
{
    u8 terrain;
    s32 difference;
    u32 isLand;

    terrain = gMap->terrain[gMap->rowOffsets[y] + x];
    isLand = 0;
    if (terrain != TERRAIN_SEA && terrain != TERRAIN_SHOAL)
    {
        difference = TERRAIN_REEF ^ terrain;
        isLand = (u32)(-(difference) | (difference)) >> SIGN_BIT_SHIFT;
    }
    return isLand;
}

/* Returns 1 if the terrain of cell x, y is not sea, shoal, reef or river. */
u32 IsDryLandAt(s32 x, s32 y)
{
    u8 terrain;
    s32 difference;
    u32 isDryLand;

    terrain = gMap->terrain[gMap->rowOffsets[y] + x];
    isDryLand = 0;
    if (terrain != TERRAIN_SEA && terrain != TERRAIN_SHOAL && terrain != TERRAIN_REEF)
    {
        difference = TERRAIN_RIVER ^ terrain;
        isDryLand = (u32)(-(difference) | (difference)) >> SIGN_BIT_SHIFT;
    }
    return isDryLand;
}

/*
 * Finds, for the tile now at cell x, y, the version with or without shadow that suits the terrain
 * on its left, or -1 if no change is needed.
 */
s32 GetShadowVariantOfMapTile(s32 x, s32 y)
{
    return GetTileShadowVariant(x, y, gMap->tiles[gMap->rowOffsets[y] + x]);
}

/*
 * Returns the apparently shaded version of tile key if the cell left of x, y is a mountain, wood
 * or property, otherwise the plain version, or -1 if there is no change; tile 0x21 becomes 3 when
 * a mountain is just below.
 */
s32 GetTileShadowVariant(s32 x, s32 y, s32 key)
{
    s16 *plainTiles;
    s16 *shadedTiles;
    s32 i;
    s32 rowOffset;

    plainTiles = gShadowTilePairs;
    shadedTiles = gShadowTilePairs + SHADOW_TILE_PAIR_COUNT;

    if (x <= 0)
    {
        for (i = 0; i < SHADOW_TILE_PAIR_COUNT; i++)
        {
            if (key == *shadedTiles)
                return *plainTiles;
            plainTiles++;
            shadedTiles++;
        }
        return -1;
    }

    rowOffset = gMap->rowOffsets[y] - 1;
    switch (gMap->terrain[rowOffset + x])
    {
    case TERRAIN_MOUNTAIN:
    case TERRAIN_WOOD:
    case TERRAIN_CITY:
    case TERRAIN_HQ:
    case TERRAIN_AIRPORT:
    case TERRAIN_PORT:
    case TERRAIN_BASE:
    case TERRAIN_CITY | TERRAIN_OWNER_1:
    case TERRAIN_HQ | TERRAIN_OWNER_1:
    case TERRAIN_AIRPORT | TERRAIN_OWNER_1:
    case TERRAIN_PORT | TERRAIN_OWNER_1:
    case TERRAIN_BASE | TERRAIN_OWNER_1:
    case TERRAIN_CITY | TERRAIN_OWNER_2:
    case TERRAIN_HQ | TERRAIN_OWNER_2:
    case TERRAIN_AIRPORT | TERRAIN_OWNER_2:
    case TERRAIN_PORT | TERRAIN_OWNER_2:
    case TERRAIN_BASE | TERRAIN_OWNER_2:
    case TERRAIN_CITY | TERRAIN_OWNER_3:
    case TERRAIN_HQ | TERRAIN_OWNER_3:
    case TERRAIN_AIRPORT | TERRAIN_OWNER_3:
    case TERRAIN_PORT | TERRAIN_OWNER_3:
    case TERRAIN_BASE | TERRAIN_OWNER_3:
    case TERRAIN_CITY | TERRAIN_OWNER_4:
    case TERRAIN_HQ | TERRAIN_OWNER_4:
    case TERRAIN_AIRPORT | TERRAIN_OWNER_4:
    case TERRAIN_PORT | TERRAIN_OWNER_4:
    case TERRAIN_BASE | TERRAIN_OWNER_4:
        for (i = 0; i < SHADOW_TILE_PAIR_COUNT; i++)
        {
            if (key == *plainTiles)
            {
                if ((u16)*shadedTiles == TILE_NEEDS_MOUNTAIN_BELOW)
                {
                    if (IsTerrainAt(x, y + 1, TERRAIN_MOUNTAIN) != 0)
                        return TILE_SHADED_BY_MOUNTAIN;
                }
                return *shadedTiles;
            }
            plainTiles++;
            shadedTiles++;
        }
        return -1;
    default:
        for (i = 0; i < SHADOW_TILE_PAIR_COUNT; i++)
        {
            if (key == *shadedTiles)
                return *plainTiles;
            plainTiles++;
            shadedTiles++;
        }
        return -1;
    }
}

/*
 * Same choice of apparently shaded or plain tile according to the terrain on the left, but without
 * the special case for a mountain below.
 */
s32 GetTileShadowVariantIgnoringBelow(s32 x, s32 y, s32 key)
{
    s16 *plainTiles;
    s16 *shadedTiles;
    s32 i;
    s32 rowOffset;

    plainTiles = gShadowTilePairs;
    shadedTiles = gShadowTilePairs + SHADOW_TILE_PAIR_COUNT;

    if (x <= 0)
    {
        for (i = 0; i < SHADOW_TILE_PAIR_COUNT; i++)
        {
            if (key == *shadedTiles)
                return *plainTiles;
            plainTiles++;
            shadedTiles++;
        }
        return -1;
    }

    rowOffset = gMap->rowOffsets[y] - 1;
    switch (gMap->terrain[rowOffset + x])
    {
    case TERRAIN_MOUNTAIN:
    case TERRAIN_WOOD:
    case TERRAIN_CITY:
    case TERRAIN_HQ:
    case TERRAIN_AIRPORT:
    case TERRAIN_PORT:
    case TERRAIN_BASE:
    case TERRAIN_CITY | TERRAIN_OWNER_1:
    case TERRAIN_HQ | TERRAIN_OWNER_1:
    case TERRAIN_AIRPORT | TERRAIN_OWNER_1:
    case TERRAIN_PORT | TERRAIN_OWNER_1:
    case TERRAIN_BASE | TERRAIN_OWNER_1:
    case TERRAIN_CITY | TERRAIN_OWNER_2:
    case TERRAIN_HQ | TERRAIN_OWNER_2:
    case TERRAIN_AIRPORT | TERRAIN_OWNER_2:
    case TERRAIN_PORT | TERRAIN_OWNER_2:
    case TERRAIN_BASE | TERRAIN_OWNER_2:
    case TERRAIN_CITY | TERRAIN_OWNER_3:
    case TERRAIN_HQ | TERRAIN_OWNER_3:
    case TERRAIN_AIRPORT | TERRAIN_OWNER_3:
    case TERRAIN_PORT | TERRAIN_OWNER_3:
    case TERRAIN_BASE | TERRAIN_OWNER_3:
    case TERRAIN_CITY | TERRAIN_OWNER_4:
    case TERRAIN_HQ | TERRAIN_OWNER_4:
    case TERRAIN_AIRPORT | TERRAIN_OWNER_4:
    case TERRAIN_PORT | TERRAIN_OWNER_4:
    case TERRAIN_BASE | TERRAIN_OWNER_4:
        for (i = 0; i < SHADOW_TILE_PAIR_COUNT; i++)
        {
            if (key == *plainTiles)
                return *shadedTiles;
            plainTiles++;
            shadedTiles++;
        }
        return -1;
    default:
        for (i = 0; i < SHADOW_TILE_PAIR_COUNT; i++)
        {
            if (key == *shadedTiles)
                return *plainTiles;
            plainTiles++;
            shadedTiles++;
        }
        return -1;
    }
}

/*
 * Returns the item number found in the editor's list of selectable items at the index stored at
 * 0x28 of the editor state; no caller is known.
 */
s16 GetCurrentSelectableItem(void)
{
    return gEditorSelectableItems[(u16)gMapEditor->selectedStripItem].item;
}

/*
 * Looks up terrain type id in a table and returns its value, apparently the palette number used to
 * draw its picture (14 by default).
 */
s32 GetTerrainPalette(s32 id)
{
    struct IdMapEntry *entry = gTerrainPalettes;
    s32 palette = DEFAULT_TERRAIN_PALETTE;

    for (;; entry++)
    {
        if (entry->id == id)
        {
            palette = entry->value;
            break;
        }
        if (entry->id == TERRAIN_PALETTE_END)
            break;
    }
    return palette;
}

/*
 * Returns the position of terrain or unit item, ignoring its army, in the editor's list of
 * selectable items, or -1 if it is absent.
 */
s32 FindSelectableItemIndex(s32 item)
{
    s32 i;

    if (gMapEditor->itemKind == 0)
    {
        item &= TERRAIN_TYPE_MASK;
        for (i = 0; i < TERRAIN_SELECTABLE_COUNT; i++)
        {
            if ((gEditorSelectableItems[i].item & TERRAIN_TYPE_MASK) == item)
                return i;
        }
    }
    else
    {
        item &= UNIT_TYPE_MASK;
        for (i = 0; i < UNIT_SELECTABLE_COUNT; i++)
        {
            if ((gEditorSelectableItems[i].item & UNIT_TYPE_MASK) == item)
                return i;
        }
    }
    return -1;
}
