/*
 * Background setup: configures the four backgrounds from a table, clears their tilemaps with
 * blank tiles, writes the blank tile graphics and finally copies the prepared tilemaps.
 */

#include "system.h"
#include "graphics.h"
#include "menu.h"

/* One background entry of the setup table. */
struct BgSetupEntry
{
    u32 tileset;   /* address of the tile graphics */
    u32 tilemap;   /* address of the prepared tilemap */
    s32 blankTile; /* tile number used to clear the tilemap */
    s32 size;      /* tilemap size */
};

struct BgSetup
{
    struct BgSetupEntry bg[4];
};

/* A 16-bit cell of a tilemap. */
struct TilemapCell
{
    u16 tile;
};

/* Blank tile graphics copied into the first tile of each background. */
extern u16 gBlankTile2[16];

/* Number of halfwords copied for one blank 4bpp tile, and its size in bytes. */
#define BLANK_TILE_HALFWORDS 16
#define BG_TILE_SIZE         32

/* Size of a 32x32 tilemap in bytes, and the index of its last cell. */
#define BG_TILEMAP_SIZE      0x800
#define BG_TILEMAP_LAST_CELL 0x3FF

/*
 * Sets up the four backgrounds in video mode 0 from a table (tile graphics address, tilemap
 * address, blank tile number and size for each), then fills their tilemaps with the blank tile.
 */
void SetupBackgrounds(struct BgSetup *setup)
{
    u16 i;
    s32 blankTile0Copy;
    u32 offset;
    u16 *base;
    s32 lastCell;
    u16 *fillTileGraphics0;
    u16 *fillTileGraphics1;
    u16 *fillTileGraphics2;
    u16 *fillTileGraphics3;
    s32 fillTile0, fillTile1, fillTile2, fillTile3;

    ResetBgRegisters();
    SetBgTilesetAddress(&gBg0Cnt, setup->bg[0].tileset);
    SetBgTilemapAddress(&gBg0Cnt, setup->bg[0].tilemap);
    SetBgTilemapSize(&gBg0Cnt, setup->bg[0].size);
    SetBgTilesetAddress(&gBg1Cnt, setup->bg[1].tileset);
    SetBgTilemapAddress(&gBg1Cnt, setup->bg[1].tilemap);
    SetBgTilemapSize(&gBg1Cnt, setup->bg[1].size);
    SetBgTilesetAddress(&gBg2Cnt, setup->bg[2].tileset);
    SetBgTilemapAddress(&gBg2Cnt, setup->bg[2].tilemap);
    SetBgTilemapSize(&gBg2Cnt, setup->bg[2].size);
    SetBgTilesetAddress(&gBg3Cnt, setup->bg[3].tileset);
    SetBgTilemapAddress(&gBg3Cnt, setup->bg[3].tilemap);
    SetBgTilemapSize(&gBg3Cnt, setup->bg[3].size);

    gDispCnt.videoMode = 0;
    gDispCnt.linearSpriteTiles = 1;
    gDispCnt.showBg0 = 1;
    gDispCnt.showBg1 = 1;
    gDispCnt.showBg2 = 1;
    gDispCnt.showBg3 = 1;
    gDispCnt.showSprites = 1;

    gBg0Cnt.priority = 0;
    gBg1Cnt.priority = 2;
    gBg2Cnt.priority = 1;
    gBg3Cnt.priority = 3;

    CommitDisplayRegisters();

    i = 0;
    lastCell = BG_TILEMAP_LAST_CELL;
    fillTile0 = setup->bg[0].blankTile;
    fillTile1 = setup->bg[1].blankTile;
    fillTile2 = setup->bg[2].blankTile;
    fillTile3 = setup->bg[3].blankTile;
    base = gBg0TilemapBuffer;
    blankTile0Copy = fillTile0;
    do
    {
        offset = i * 2;
        base[i] = blankTile0Copy;
        ((struct TilemapCell *)((u8 *)gBg1TilemapBuffer + offset))->tile = setup->bg[1].blankTile;
        ((struct TilemapCell *)((u8 *)gBg2TilemapBuffer + offset))->tile = setup->bg[2].blankTile;
        ((struct TilemapCell *)((u8 *)gBg3TilemapBuffer + offset))->tile = setup->bg[3].blankTile;
        /* needed to match */
        fillTileGraphics0 = (u16 *)(i * 8 + 4);
        fillTileGraphics1 = (u16 *)(i * 16 + 4);
        fillTileGraphics2 = (u16 *)(i * 32 + 4);
        fillTileGraphics3 = (u16 *)(i * 64 + 4);
        i++;
    } while (i <= (u32)lastCell);

    fillTileGraphics0 = (u16 *)(setup->bg[0].tileset + fillTile0 * BG_TILE_SIZE);
    fillTileGraphics1 = (u16 *)(setup->bg[1].tileset + fillTile1 * BG_TILE_SIZE);
    fillTileGraphics2 = (u16 *)(setup->bg[2].tileset + fillTile2 * BG_TILE_SIZE);
    fillTileGraphics3 = (u16 *)(setup->bg[3].tileset + fillTile3 * BG_TILE_SIZE);
    for (i = 0; i < BLANK_TILE_HALFWORDS; i++)
        fillTileGraphics0[i] = fillTileGraphics1[i] = fillTileGraphics2[i] = fillTileGraphics3[i] =
            gBlankTile2[i];

    CopyMemory(gBg0TilemapBuffer, setup->bg[0].tilemap, BG_TILEMAP_SIZE);
    CopyMemory(gBg1TilemapBuffer, setup->bg[1].tilemap, BG_TILEMAP_SIZE);
    CopyMemory(gBg2TilemapBuffer, setup->bg[2].tilemap, BG_TILEMAP_SIZE);
    CopyMemory(gBg3TilemapBuffer, setup->bg[3].tilemap, BG_TILEMAP_SIZE);
}
