/*
 * Tilemap text: drawing a decimal number right to left and a zero-terminated string
 * with the two font base tiles.
 */

#include "text.h"

#define TILEMAP_ROW_WIDTH 32

#define LETTER_TILE_OFFSET 0xFFBF /* -'A' modulo 16 bits */
#define DIGIT_TILE_OFFSET  0xFFD0 /* -'0' modulo 16 bits */

extern u16 gTilemapFontBaseTiles[2];

/* Writes a number in decimal into the tilemap, rightmost digit at the given column on the second
 * row. The row argument is not used; no direct caller. */
void DrawNumberToTilemap(u16 column, s32 row, u16 number, s16 *tilemap)
{
    u16 remaining;

    remaining = number;
    tilemap = tilemap + (column + TILEMAP_ROW_WIDTH);
    do
    {
        *tilemap = gTilemapFontBaseTiles[0] + (remaining % 10U);
        tilemap -= 1;
        remaining = (u16)(remaining / 10U);
    } while (remaining != 0);
}

/* Writes a zero-terminated string to the tilemap at a column and row, using the digit font for
 * characters up to '@' and the letter font from 'A' on. No direct caller. */
void DrawStringToTilemap(u16 column, u16 row, u8 *text, u16 *tilemap)
{
    u16 *tilemapPtr;
    s32 tile;
    s32 baseOffset;

    tilemapPtr = tilemap + (column + (row * TILEMAP_ROW_WIDTH));
    while (*text != '\0')
    {
        if (*text == ' ')
        {
            *tilemapPtr = 0;
        }
        if (*text >= 'A')
        {
            baseOffset = gTilemapFontBaseTiles[1] + LETTER_TILE_OFFSET;
            tile = *text + baseOffset;
        }
        else
        {
            baseOffset = gTilemapFontBaseTiles[0] + DIGIT_TILE_OFFSET;
            tile = *text + baseOffset;
        }
        *tilemapPtr = tile;
        text++;
        tilemapPtr++;
    }
}
