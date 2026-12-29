/*
 * Font character rendering: draws one character's 4bpp graphics into a tile buffer at a horizontal
 * pixel offset, recolours the placeholder colour and returns the character width in pixels.
 */

#include "text.h"
#include "menu.h"

extern u8 *gFontCharacterGraphics[];

#define FONT_NIBBLE_LOW       0x0F
#define FONT_NIBBLE_HIGH      0xF0
#define FONT_PLACEHOLDER_LOW  0x0A
#define FONT_PLACEHOLDER_HIGH 0xA0
#define FONT_BYTE_MASK        0xFF
#define FONT_TILE_WIDTH       8  /* pixels in the width of one tile slot */
#define FONT_CHARACTER_ROWS   16 /* pixel rows in one character */
#define FONT_CHARACTER_WORDS  32 /* u16 words used by one 8x16 character in 4bpp */

/*
 * Draws the font character `character` (16 pixels high) into the tile buffer `tiles` at pixel
 * offset `offset`, recolouring the placeholder colour to palette colour `color`, and returns the
 * character width in pixels.
 */
s32 RenderCharacterTiles(u8 character, u16 *tiles, s32 offset, s32 color)
{
    s32 j;
    u32 buffer[2];
    s32 width;
    s32 i;
    s32 pixelPair;
    s32 total;
    u8 *graphics;

    width = gFontCharacterWidths[character];
    offset &= FONT_TILE_WIDTH - 1;
    if (offset <= 1)
    {
        for (j = 0; j < FONT_CHARACTER_WORDS; j++)
            tiles[j] = 0;
    }
    total = offset + width;
    if (total > FONT_TILE_WIDTH)
    {
        total &= FONT_TILE_WIDTH;
        for (j = 0; j < FONT_CHARACTER_WORDS; j++)
            tiles[total * 4 + j] = 0;
    }
    if (width != 0)
    {
        graphics = gFontCharacterGraphics[character];
        for (j = 0; j < FONT_CHARACTER_ROWS; j++)
        {
            /* Two copies of the row: one shifted for the first tile, one for the tile on its right. */
            buffer[0] = buffer[1] = 0;
            total = (width + 1) >> 1;
            for (i = 0; i < total; i++)
            {
                pixelPair = *graphics;
                if ((pixelPair & FONT_NIBBLE_HIGH) == FONT_PLACEHOLDER_HIGH)
                    pixelPair += color << 4;
                if ((pixelPair & FONT_NIBBLE_LOW) == FONT_PLACEHOLDER_LOW)
                    pixelPair += color;
                ((u8 *)buffer)[i + 4] = pixelPair;
                pixelPair &= FONT_BYTE_MASK;
                ((u8 *)buffer)[i] = pixelPair;
                graphics++;
            }
            buffer[0] <<= offset * 4;
            tiles[0] |= ((u16 *)buffer)[0];
            tiles[1] |= ((u16 *)buffer)[1];
            buffer[1] >>= (FONT_TILE_WIDTH - offset) * 4;
            if (buffer[1] != 0)
            {
                tiles[FONT_CHARACTER_WORDS] |= ((u16 *)buffer)[2];
                tiles[FONT_CHARACTER_WORDS + 1] |= ((u16 *)buffer)[3];
            }
            tiles += 2;
        }
    }
    return width;
}
