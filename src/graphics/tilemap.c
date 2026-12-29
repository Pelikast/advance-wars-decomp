/*
 * Tilemap helpers: filling and copying tilemap entries, drawing rectangles of tiles, and setting
 * the tilemap and tileset addresses and size of a background.
 */

#include "graphics.h"

#define TILEMAP_WIDTH 32

/* Tilemap blocks in video memory are 0x800 bytes apart; the field is 5 bits wide. */
#define BG_TILEMAP_BLOCK_SHIFT 11
#define BG_TILEMAP_BLOCK_MASK  0x1F

/* Tileset blocks in video memory are 0x4000 bytes apart; the field is 2 bits wide. */
#define BG_TILESET_BLOCK_SHIFT 14
#define BG_TILESET_BLOCK_MASK  3

/* Adds an offset to each 16-bit entry of a tilemap buffer. size is in bytes. */
void AddToTilemapEntries(u16 *entries, u32 size, s16 offset)
{
    u16 *entry = entries;
    u16 remaining = size;
    u16 addend = offset;

    while (remaining != 0)
    {
        *entry += addend;
        entry++;
        remaining -= 2;
    }
}

/* Copies 16-bit tilemap entries from block to dst, adding offset to each. size is in bytes. */
void CopyTilemapWithOffset(u16 *block, u16 *dst, u16 size, u16 offset)
{
    u16 *out = dst;
    u16 entry;

    while (size != 0)
    {
        entry = *block;
        *out = entry + offset;
        block++;
        out++;
        size -= 2;
    }
}

/* Fills a tilemap buffer with one 16-bit value. size is in bytes. */
void FillTilemapEntries(u16 *entries, s16 size, u16 value)
{
    u16 *entry = entries;
    u16 remaining = size;
    s16 fill = value;

    while (remaining != 0)
    {
        *entry = fill;
        entry++;
        remaining -= 2;
    }
}

/*
 * Copies a block of tiles, whose data begins with its width and height, into a 32-wide tilemap at
 * (x, y), adding attr to each entry.
 */
void DrawTilemapRect(u16 *dest, u16 *src, u16 x, u16 y, u16 attr)
{
    u16 width = *(u8 *)src;
    u16 height = *src >> 8;
    u16 *base = dest + x + y * TILEMAP_WIDTH;
    u16 col, row;

    src++;
    for (row = 0; row < height; row++)
    {
        dest = base + row * TILEMAP_WIDTH;
        for (col = 0; col < width; col++)
        {
            *dest++ = *src++ + attr;
        }
    }
}

/*
 * Fills a rectangle of a 32-wide tilemap with one entry. The tilemap is given as a pointer to its
 * first entry; x and y are the top-left tile, width and height the size in tiles.
 */
void FillTilemapRect(u16 *tilemap, s32 x, u16 y, s32 width, s32 height, s32 fill)
{
    u32 xShifted = (u32)(x << 16);
    u32 yShifted = (u32)(y << 16);
    u16 tileWidth = width;
    u16 tileHeight = height;
    u16 tileValue = fill;
    u16 rowOffset = 0;
    u16 *base;
    u16 *entry;
    u16 row;
    u16 col;

    base = (u16 *)((u8 *)tilemap + (xShifted >> 15) + (yShifted >> 10));
    for (row = 0; row < tileHeight; row++)
    {
        entry = base + rowOffset;
        for (col = 0; col < tileWidth; col++)
        {
            *entry++ = tileValue;
        }
        rowOffset += TILEMAP_WIDTH;
    }
}

/* Sets the tilemap base of a background from an offset in video memory. */
void SetBgTilemapAddress(struct BgControl *bg, u32 address)
{
    bg->tilemapBlock = (address >> BG_TILEMAP_BLOCK_SHIFT) & BG_TILEMAP_BLOCK_MASK;
}

/* Sets the tile graphics base of a background from an offset in video memory. */
void SetBgTilesetAddress(struct BgControl *bg, u32 address)
{
    bg->tilesetBlock = (address >> BG_TILESET_BLOCK_SHIFT) & BG_TILESET_BLOCK_MASK;
}

/* Sets the screen size field of a background. */
void SetBgTilemapSize(struct BgControl *bg, s32 size)
{
    bg->tilemapSize = size;
}
