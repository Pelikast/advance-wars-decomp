/*
 * Graphics copies that use DMA: a 16-bit halfword copy done by DMA3, raw DMA channel register
 * setup, and rectangle copies to background tile memory, sprite tile memory and tilemaps.
 */

#include "graphics.h"

#define DMA_CHANNEL_SIZE 0xC

#define DMA_SOURCE      0x040000B0
#define DMA_DESTINATION 0x040000B4
#define DMA_COUNT       0x040000B8
#define DMA_CONTROL     0x040000BA

#define DMA3_SOURCE           0x040000D4
#define DMA3_DESTINATION      0x040000D8
#define DMA3_COUNT            0x040000DC
#define DMA3_CONTROL          0x040000DE
#define DMA_CONTROL_IMMEDIATE 0x8000 /* control bit 15: start the transfer at once */

#define VRAM_BASE         0x06000000
#define OBJ_TILE_BASE     0x800 /* first sprite tile, in units of 32-byte tiles */
#define BG_ROW_STRIDE     0x400 /* bytes between two rows of a 32-tile-wide tilemap */
#define TILEMAP_ROW_BYTES 0x40  /* bytes of one row of a 32-entry tilemap */
#define TILE_SIZE_SHIFT   5     /* a 16-color tile is 32 bytes */

#define HALFWORDS_PER_TILE 16 /* a 16-color tile is 32 bytes, copied as halfwords */

/* Starts an immediate 16-bit DMA3 copy of count halfwords from source to destination. */
void CopyHalfwordsWithDma3(s32 source, s32 destination, u16 count)
{
    *(vu16 *)0x040000D4 = source;
    *(vu16 *)0x040000D6 = source >> 16;
    *(vu16 *)0x040000D8 = destination;
    *(vu16 *)0x040000DA = destination >> 16;
    *(vu16 *)0x040000DC = count;
    *(vu16 *)0x040000DE = 0x8000;
}

/* Writes the source, destination, count and control registers of one DMA channel. */
void StartDmaTransfer(s32 channel, s32 destination, s32 source, s32 count, s32 control)
{
    s32 offset;
    u8 *registers;

    offset = channel * DMA_CHANNEL_SIZE;
    registers = (u8 *)(DMA_SOURCE + offset);
    *(vu32 *)registers = source;
    registers = (u8 *)(DMA_DESTINATION + offset);
    *(vu32 *)registers = destination;
    registers = (u8 *)(DMA_COUNT + offset);
    *(vu16 *)registers = count;
    registers = (u8 *)(DMA_CONTROL + offset);
    *(vu16 *)registers = control;
}

/*
 * Copies a rectangle of 16-color tiles from source to video memory at tile number tileNumber,
 * width tiles wide and height tiles high. Destination rows are 32 tiles apart.
 */
void CopyTileRectToVram(s32 tileNumber, s32 source, s32 width, s32 height)
{
    s32 rows;
    s32 sourceRow;
    s32 dest;
    s32 sourceRowStride;
    s32 countShift;

    if (height > 0)
    {
        dest = (tileNumber << TILE_SIZE_SHIFT) + VRAM_BASE;
        sourceRow = source;
        countShift = width << 20; /* width * 16 halfwords per row, in bits 16..31 */
        sourceRowStride = width << TILE_SIZE_SHIFT;
        for (rows = height; rows != 0; rows--)
        {
            ((void (*)(s32, s32, s32))CopyHalfwordsWithDma3)(sourceRow, dest, countShift >> 16);
            dest += BG_ROW_STRIDE;
            sourceRow += sourceRowStride;
        }
    }
}

/* Copies a rectangle of 16-color tiles to sprite video memory at sprite tile number tileNumber. */
void CopyTileRectToObjVram(s32 tileNumber, s32 source, s32 width, s32 height)
{
    CopyTileRectToVram(tileNumber + OBJ_TILE_BASE, source, width, height);
}

/*
 * Copies a rectangle of tilemap entries from source to a 32-entry-wide tilemap at destination,
 * width entries wide and height rows high.
 */
void CopyTilemapRect(s32 destination, s32 source, s32 width, s32 height)
{
    s32 rows;
    s32 sourceRow;
    s32 dest;
    s32 sourceRowStride;
    s32 countShift;

    if (height > 0)
    {
        dest = destination;
        sourceRow = source;
        countShift = width << 16; /* width entries per row, in bits 16..31 */
        sourceRowStride = width << 1;
        for (rows = height; rows != 0; rows--)
        {
            ((void (*)(s32, s32, s32))CopyHalfwordsWithDma3)(sourceRow, dest, countShift >> 16);
            dest += TILEMAP_ROW_BYTES;
            sourceRow += sourceRowStride;
        }
    }
}
