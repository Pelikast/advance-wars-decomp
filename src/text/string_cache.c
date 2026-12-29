/*
 * Text string cache: renders strings into free background tiles and remembers where each style
 * was rendered, draws cached strings onto a tilemap, and advances the proportional text pen.
 */

#include "system.h"
#include "text.h"
#include "lib.h"

#define STRING_LIST_END        1
#define STRING_BASE_TILE_COUNT 0x28
#define STRING_BASE_TILES_SIZE 0x500

#define TEXT_TILE_BYTES       32
#define TEXT_COLUMN_PIXELS    8
#define TEXT_COLUMNS_TO_TILES 2
#define TEXT_COLUMN_BYTES     (TEXT_COLUMNS_TO_TILES * TEXT_TILE_BYTES)
#define TEXT_TILEMAP_WIDTH    32
#define TEXT_VRAM_BASE        0x06000000

#define TEXT_CHARACTER_SPACING 1

/* Fields read from the text state by PrintCachedString; the rest is not used here. */
struct TextState
{
    u8 filler00[0x20];
    u8 *string;
    u8 filler24[0x08];
    u16 baseTile;
    u16 tileOffset;
    u8 filler30[0x02];
    u8 drawnTileCount;
};

extern u8 gDigitStrings[];
extern struct StringCache gStringCache;
extern u8 gTextBaseTiles[STRING_BASE_TILES_SIZE];
extern s32 gTextGlyphWidth;
extern s32 gTextPenX;
extern s32 gTextStringWidth;

#define TILE_ADDRESS_SHIFT  5  /* tile number to byte address in video memory */
#define TILESET_BLOCK_SHIFT 14 /* 0x4000 bytes per block of the background tileset */

/* Resets the cache of rendered strings, then renders the full-width digits into it in style 0. */
void InitDigitStringCache(void)
{
    /* No argument is passed, as in the original: needed to match. */
    ((s32 (*)())ResetStringCache)();
    CacheStringList(gDigitStrings, 0);
}

/*
 * Empties the string cache, sets its first free tile to baseTile + 0x28 and copies the basic
 * text tiles to the start of the background 0 tile area.
 */
void ResetStringCache(s32 baseTile)
{
    struct StringCache *cache = &gStringCache;

    cache->nextFreeTile = baseTile + STRING_BASE_TILE_COUNT;
    cache->texts[0] = STRING_LIST_END;
    QueueCopy(gTextBaseTiles, (void *)(TEXT_VRAM_BASE + (gBg0Cnt.tilesetBlock << TILESET_BLOCK_SHIFT)),
              STRING_BASE_TILES_SIZE);
}

/*
 * Renders string in style into free video memory tiles and records it in the string cache, unless
 * it is already there.
 */
void CacheString(u8 *string, s32 style)
{
    struct StringCache *cache;
    u8 *scan;
    s32 offset;
    s32 count;
    u32 tilesetBase;
    s32 destination;
    s32 tileCount;
    s32 endOffset;

    cache = &gStringCache;
    if (*string != 0)
    {
        offset = 0;
        count = 0;
        if (cache->texts[0] != STRING_LIST_END)
        {
            scan = &cache->strings[0].style;
            do
            {
                if (*scan == style && CompareStrings(&cache->texts[offset], string) == 0)
                    return;
                offset += GetStringLength(&cache->texts[offset]);
                offset += 1; /* skip the terminator */
                scan += sizeof(struct CachedString);
                count += 1;
            } while (cache->texts[offset] != STRING_LIST_END);
        }
        CopyString_StringMemory(&cache->texts[offset], string);
        tilesetBase = gBg0Cnt.tilesetBlock << TILESET_BLOCK_SHIFT;
        destination = (cache->nextFreeTile << TILE_ADDRESS_SHIFT) + TEXT_VRAM_BASE;
        tileCount = RenderStringTiles(string, tilesetBase + destination, style);
        cache->strings[count].firstTile = cache->nextFreeTile;
        cache->strings[count].width = tileCount >> 1; /* two tiles per column */
        cache->strings[count].style = style;
        cache->nextFreeTile += tileCount;
        tileCount = GetStringLength(string);
        endOffset = offset + tileCount + 1;
        cache->texts[endOffset] = STRING_LIST_END;
    }
}

/*
 * Adds to the string cache every string of a list of zero-terminated strings ended by a byte 1,
 * using style.
 */
void CacheStringList(u8 *strings, s32 style)
{
    while (*strings != STRING_LIST_END)
    {
        CacheString(strings, style);
        strings += GetStringLength(strings);
        strings++; /* skip the terminator */
    }
}

/*
 * Draws the characters of string with proportional spacing into tiles at destination in style;
 * returns the number of tiles used (two per column).
 */
s32 RenderStringTiles(u8 *string, s32 destination, s32 style)
{
    s32 dest;
    u8 *current;
    s32 fontStyle;
    u32 firstCharacter;
    s32 *stringWidth;
    s32 glyphWidth;
    u8 character;

    current = string;
    dest = destination;
    fontStyle = style;
    gTextGlyphWidth = 0;
    gTextPenX = 0;
    gTextStringWidth = 0;
    firstCharacter = *current;
    stringWidth = &gTextStringWidth;
    if (firstCharacter != 0)
    {
        do
        {
            if (gTextStringWidth != 0 && (AdvanceTextPen(TEXT_CHARACTER_SPACING) << 24) != 0)
                dest += TEXT_COLUMN_BYTES;
            character = *current;
            current++;
            glyphWidth = RenderCharacterTiles(character, (u16 *)dest, gTextPenX, fontStyle);
            gTextGlyphWidth = glyphWidth;
            if ((AdvanceTextPen(glyphWidth) << 24) != 0)
                dest += TEXT_COLUMN_BYTES;
        } while (*current != 0);
    }
    return Div(*stringWidth + TEXT_COLUMN_PIXELS - 1, TEXT_COLUMN_PIXELS) * TEXT_COLUMNS_TO_TILES;
}

/*
 * Moves the text drawing position right by distance pixels. Returns 1 when the pen crosses into
 * the next column, wrapped back to the start of it.
 */
s32 AdvanceTextPen(s32 distance)
{
    s32 penX;

    penX = gTextPenX + distance;
    gTextPenX = penX;
    gTextStringWidth += distance;
    if (penX > TEXT_COLUMN_PIXELS - 1)
    {
        gTextPenX = penX - TEXT_COLUMN_PIXELS;
        return 1;
    }
    return 0;
}

/*
 * Draws the string at the read position of the text state onto tilemap in style, then moves the
 * read position past it.
 */
void PrintCachedString(void *stateArg, s32 tilemap, u16 style)
{
    struct TextState *state = stateArg;
    u16 tileBase;
    s32 length;
    u16 tileOffset;

    tileBase = state->baseTile;
    tileOffset = tileBase + state->tileOffset;
    length = DrawCachedString(tilemap, state->string, tileOffset, style);
    state->drawnTileCount = (u8)(state->drawnTileCount + length);
    state->string += length;
}

/*
 * Finds string in style in the string cache, rendering it first if missing, and places its tiles
 * on tilemap with tile offset; returns the string length.
 */
s32 DrawCachedString(s32 tilemap, u8 *string, s32 tileOffset, s32 style)
{
    struct StringCache *cache;
    u8 *scan;
    s32 offset;
    s32 index;
    s32 found;

loop:
    cache = &gStringCache;
    if (*string == 0)
        return 0;

    found = 0;
    offset = 0;
    index = 0;
    scan = &cache->strings[0].style;

    while (cache->texts[offset] != STRING_LIST_END)
    {
        if (*scan == style && CompareStrings(&cache->texts[offset], string) == 0)
        {
            found = 1;
            break;
        }
        offset += GetStringLength(&cache->texts[offset]);
        offset += 1;
        scan += sizeof(struct CachedString);
        index++;
    }

    if (found == 0)
    {
        CacheString(string, style);
        goto loop;
    }

    ((s32 (*)(s32, u16, u8))DrawStringTilemap)(tilemap, (u16)(cache->strings[index].firstTile + tileOffset),
                                               cache->strings[index].width);
    return GetStringLength(string);
}

/*
 * Writes count columns of two stacked tiles to the tilemap at dest, using the tile numbers
 * starting at tile.
 */
void DrawStringTilemap(u16 *dest, s16 tile, s32 count)
{
    s32 i;

    for (i = 0; i < count; i++)
    {
        dest[i] = (u16)tile + i * TEXT_COLUMNS_TO_TILES;
        dest[i + TEXT_TILEMAP_WIDTH] = tile + 1 + i * TEXT_COLUMNS_TO_TILES;
    }
}
