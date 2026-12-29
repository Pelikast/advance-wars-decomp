/*
 * Menu background: loads the picture tiles, tilemap and palettes on background 3, and registers
 * the routine that scrolls that background during the menu.
 */

#include "system.h"
#include "menu.h"

/* Data used only by the menu background. */
extern u8 gMenuBackgroundPictureTiles[];
extern u16 gMenuBackgroundTilemap[];
extern u16 gMenuBackgroundPalettes[];

/* Hardware addresses and sizes of the menu background data. */
#define BG_TILE_SIZE          0x20
#define BG_PALETTE_SIZE       0x20
#define PANEL_TILES_TILE      0xF8
#define PANEL_TILES_VRAM      (0x06000000 + PANEL_TILES_TILE * BG_TILE_SIZE)
#define PANEL_TILES_SIZE      (8 * BG_TILE_SIZE) /* the panel is eight tiles */
#define MENU_PICTURE_VRAM     0x06008000
#define TILEMAP_PALETTE_SHIFT 12 /* palette bits of a tilemap entry */

/*
 * Copies the eight panel tiles to background tile 0xF8 and registers the function that scrolls the
 * menu background every frame.
 */
void StartMenuBackgroundScroll_MenuBackground(void)
{
    CopyMemory(&gPanelTiles, PANEL_TILES_VRAM, PANEL_TILES_SIZE);
    AddFrameCallback((s32)ScrollMenuBackground);
}

/*
 * Loads the menu picture on background 3: tileBase is the first tile, paletteBank the palette used
 * by the tilemap, and paletteSet the colour set copied to that palette.
 */
void LoadMenuBackground_MenuBackground(u16 tileBase, u16 paletteBank, u8 paletteSet)
{
    ((s32 (*)(void *, s32))DecompressNow)(gMenuBackgroundPictureTiles,
                                          tileBase * BG_TILE_SIZE + MENU_PICTURE_VRAM);
    DrawTilemapRect(gBg3TilemapBuffer, gMenuBackgroundTilemap, 0, 0,
                    (paletteBank << TILEMAP_PALETTE_SHIFT) | tileBase);
    CopyToPaletteBuffer(paletteSet * BG_PALETTE_SIZE + (s32)gMenuBackgroundPalettes,
                        (u16)(paletteBank * BG_PALETTE_SIZE), BG_PALETTE_SIZE);
}
