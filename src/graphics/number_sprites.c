/*
 * Number sprites: decompression of the digit graphics and drawing of numbers with 8 by 16
 * digit sprites, used for values such as funds, HP and damage forecasts.
 */

#include "system.h"
#include "graphics.h"
#include "versus.h"
#include "lib.h"

/* Graphics used only by the number drawing functions. */
extern u8 gNumberSpriteTiles;
extern u8 gSprite8x16;

/* Masks that keep the X and Y position of a sprite in its 9-bit and 8-bit OAM fields. */
#define SPRITE_X_MASK 0x1FF
#define SPRITE_Y_MASK 0xFF

/* OAM attribute bit of the number sprites: palette bank 1. */
#define NUMBER_PALETTE 0x1000

/* Width in pixels of one digit sprite, and tiles it takes (8 by 16 = two 8 by 8 tiles). */
#define DIGIT_WIDTH      8
#define DIGIT_TILE_COUNT 2

/* Tile offsets of the symbol after the ten digits and of the 32 by 32 backdrop. */
#define SUFFIX_TILE_OFFSET   20
#define BACKDROP_TILE_OFFSET 22

/* Complete OAM attributes of those two sprites: palette 1 plus their tile offset. */
#define SUFFIX_TILE   (NUMBER_PALETTE + SUFFIX_TILE_OFFSET)
#define BACKDROP_TILE (NUMBER_PALETTE + BACKDROP_TILE_OFFSET)

/* Position of the backdrop, up and left of the digits, and start of the OBJ tile data in VRAM. */
#define BACKDROP_X_OFFSET 24
#define BACKDROP_Y_OFFSET 8
#define OBJ_VRAM_BASE     0x06010000

#define DECIMAL_BASE 10

/* Complete attribute word (tile number in the high half) of the symbol after the digits. */
#define SUFFIX_TILE_ATTRIBUTE (SUFFIX_TILE << 16)

/* Decompresses the digit graphics into OBJ VRAM, starting at the given tile number. */
void LoadNumberSpriteTiles(s32 baseTile)
{
    s32 truncated;

    /* keeps only the low 16 bits of the tile number, then times the 32 bytes of one tile */
    truncated = baseTile << 16;
    Decompress(&gNumberSpriteTiles, (((u32)truncated) >> 11) + OBJ_VRAM_BASE);
}

/*
 * Draws the number in decimal with 8 by 16 digit sprites, its right edge at x and its top at y.
 * baseTile is the first tile, with its sprite attributes.
 */
void DrawNumberSprites(u16 x, u16 y, u16 number, s16 baseTile)
{
    u16 digitsLeft;
    u16 digitX;
    s32 digitY;
    u16 tile;

    digitsLeft = number;
    tile = baseTile;
    digitX = x - DIGIT_WIDTH;
    /* kept in the high half, then read back as a signed coordinate */
    digitY = (y & SPRITE_Y_MASK) << 16;
    while (1)
    {
        DrawSprite(digitX & SPRITE_X_MASK, digitY >> 16, &gSprite8x16,
                   (u16)(DivRem(digitsLeft, DECIMAL_BASE) * DIGIT_TILE_COUNT + tile + NUMBER_PALETTE));
        digitsLeft = Div(digitsLeft, DECIMAL_BASE);
        if (!digitsLeft)
            break;
        digitX -= DIGIT_WIDTH;
    }
}

/*
 * Draws the number with digit sprites and, at x and y, the symbol stored after the digits,
 * probably a percent sign since it is used by a progress bar. baseTile is the first tile, with its
 * sprite attributes.
 */
void DrawNumberSpritesWithSuffix(u16 x, u16 y, u16 number, u16 baseTile)
{
    u16 savedX;
    u16 savedY;

    savedX = x;
    savedY = y;
    DrawSprite(SPRITE_X_MASK & savedX, SPRITE_Y_MASK & savedY, &gSprite8x16,
               (u16)((u32)((baseTile << 16) + SUFFIX_TILE_ATTRIBUTE) >> 16));
    ((s32 (*)(u16, u16, u16, u16))DrawNumberSprites)(savedX, savedY, number, baseTile);
}

/*
 * Draws the number with digit sprites together with a 32 by 32 picture placed around it; used for
 * the damage forecast. x and y are the position, baseTile the first tile and attributes.
 */
void DrawNumberSpritesWithBackdrop(u16 x, u16 y, u16 number, u16 baseTile)
{
    u16 tile;
    u16 savedX;
    u16 savedY;

    savedX = x;
    savedY = y;
    tile = baseTile;
    ((s32 (*)(u16, u16, u16, u16))DrawNumberSprites)(savedX, savedY, number, tile);
    DrawSprite((savedX - BACKDROP_X_OFFSET) & SPRITE_X_MASK, (savedY - BACKDROP_Y_OFFSET) & SPRITE_Y_MASK,
               &gSprite32x32, (u16)(tile + BACKDROP_TILE));
}
