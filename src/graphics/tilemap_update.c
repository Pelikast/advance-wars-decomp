/*
 * Background tilemap updates: the request flags that ask for a tilemap buffer to be copied to
 * video memory, the routine that performs those copies, and helpers that fill a tilemap buffer
 * with a blank tile.
 */

#include "system.h"
#include "graphics.h"
#include "menu.h"

#define BG_TILEMAP_SIZE 0x800
#define BG_VRAM         0x06000000
#define BLANK_TILE      0x174
#define BG2_BLANK_TILE  0x33F

enum
{
    TILEMAP_UPDATE_BG0 = 1 << 0,
    TILEMAP_UPDATE_BG1 = 1 << 1,
    TILEMAP_UPDATE_BG2 = 1 << 2,
    TILEMAP_UPDATE_BG3 = 1 << 3
};

/* Bit mask of the backgrounds whose tilemap buffer must be copied to video memory. */
extern volatile u16 gTilemapUpdateRequests;

/* Cancels all pending copies of background tilemaps to video memory. */
void ClearTilemapUpdateRequests(void)
{
    gTilemapUpdateRequests = 0;
}

/* Asks for the tilemap buffer of background bg (0 to 3) to be copied to video memory. */
void RequestBgTilemapUpdate(u8 bg)
{
    gTilemapUpdateRequests |= 1 << bg;
}

/* Asks for the background 0 tilemap buffer to be copied to video memory. */
void RequestBg0TilemapUpdate(void)
{
    /* Operand order is needed to match. */
    gTilemapUpdateRequests = TILEMAP_UPDATE_BG0 | gTilemapUpdateRequests;
}

/* Asks for the background 1 tilemap buffer to be copied to video memory. */
void RequestBg1TilemapUpdate(void)
{
    /* Operand order is needed to match. */
    gTilemapUpdateRequests = TILEMAP_UPDATE_BG1 | gTilemapUpdateRequests;
}

/* Asks for the background 2 tilemap buffer to be copied to video memory. */
void RequestBg2TilemapUpdate(void)
{
    /* Operand order is needed to match. */
    gTilemapUpdateRequests = TILEMAP_UPDATE_BG2 | gTilemapUpdateRequests;
}

/* Asks for the background 3 tilemap buffer to be copied to video memory. */
void RequestBg3TilemapUpdate(void)
{
    /* Operand order is needed to match. */
    gTilemapUpdateRequests = TILEMAP_UPDATE_BG3 | gTilemapUpdateRequests;
}

/*
 * Copies each requested background tilemap buffer to video memory, then clears the tilemap
 * requests and the palette pending flag.
 */
void CopyPendingTilemaps(void)
{
    if (gTilemapUpdateRequests & TILEMAP_UPDATE_BG0)
        CopyMemory(gBg0TilemapBuffer, gBg0Cnt.tilemapBlock * BG_TILEMAP_SIZE + BG_VRAM, BG_TILEMAP_SIZE);
    if (gTilemapUpdateRequests & TILEMAP_UPDATE_BG1)
        CopyMemory(gBg1TilemapBuffer, gBg1Cnt.tilemapBlock * BG_TILEMAP_SIZE + BG_VRAM, BG_TILEMAP_SIZE);
    if (gTilemapUpdateRequests & TILEMAP_UPDATE_BG2)
        CopyMemory(gBg2TilemapBuffer, gBg2Cnt.tilemapBlock * BG_TILEMAP_SIZE + BG_VRAM, BG_TILEMAP_SIZE);
    if (gTilemapUpdateRequests & TILEMAP_UPDATE_BG3)
        CopyMemory(gBg3TilemapBuffer, gBg3Cnt.tilemapBlock * BG_TILEMAP_SIZE + BG_VRAM, BG_TILEMAP_SIZE);
    gTilemapUpdateRequests = 0;
    gPaletteUpdatePending = 0;
}

/* Fills the background 0 tilemap buffer with the blank tile 0x174. */
void ClearBg0TilemapBuffer(void)
{
    u16 i;

    i = 0;
    do
    {
        /* The cast through u8 * is needed to match. */
        *(u16 *)((u8 *)gBg0TilemapBuffer + i * 2) = BLANK_TILE;
        i += 1;
    } while ((u32)i <= 0x3FFU);
}

/* Fills the background 1 tilemap buffer with the blank tile 0x174. */
void ClearBg1TilemapBuffer(void)
{
    u16 i;

    i = 0;
    do
    {
        /* The cast through u8 * is needed to match. */
        *(u16 *)((u8 *)gBg1TilemapBuffer + i * 2) = BLANK_TILE;
        i += 1;
    } while ((u32)i <= 0x3FFU);
}

/* Fills the background 2 tilemap buffer with tile 0x33F, the blank tile of that layer. */
void ClearBg2TilemapBuffer(void)
{
    u16 i;

    i = 0;
    do
    {
        /* The cast through u8 * is needed to match. */
        *(u16 *)((u8 *)gBg2TilemapBuffer + i * 2) = BG2_BLANK_TILE;
        i += 1;
    } while ((u32)i <= 0x3FFU);
}
