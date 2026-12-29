/*
 * Menu transitions: panel translucency, scene palette fades and the menu background fade.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "lib.h"

#define PANEL_TILE_DATA_SIZE    0x100
#define MAX_SCENE_FADE_PALETTES 24
#define SCENE_FADE_FRAMES       32

/* Effect of the color blending control register: translucent. */
#define BLEND_EFFECT_TRANSLUCENT 1

/* Panel tile data copied to video memory. */
extern const u8 gPanelTileGraphics[];

/* Palette indices to fade to white, ended by 0xFF. */
extern const u8 gSceneFadePalettes[];

#define PANEL_TILES_VRAM        0x06000000
#define SECOND_PANEL_TILES_VRAM (PANEL_TILES_VRAM + PANEL_TILE_DATA_SIZE)
#define SCENE_FADE_LIST_END     0xFF

/*
 * Loads two small sets of panel tiles at the start of video memory, makes background 1 see-through
 * over background 3 and sprites, and starts the scrolling of the menu background.
 */
void SetupTranslucentPanels(void)
{
    CopyMemory(gPanelTileGraphics, PANEL_TILES_VRAM, PANEL_TILE_DATA_SIZE);
    CopyMemory(&gPanelTiles, SECOND_PANEL_TILES_VRAM, PANEL_TILE_DATA_SIZE);
    ResetBlendRegisters();
    gBlendCnt.effect = BLEND_EFFECT_TRANSLUCENT;
    gBlendCnt.firstTargetBg1 = 1;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendCnt.secondTargetSprites = 1;
    gBlendWeightA = 0xF;
    gBlendWeightB = 6;
    AddFrameCallback((s32)ScrollMenuBackground);
}

/* Starts a fade to white of every palette in a fixed list ended by SCENE_FADE_LIST_END. */
void StartSceneFadeToWhite(void)
{
    u8 palettes[MAX_SCENE_FADE_PALETTES];
    s8 i;

    CopyMemory_StringMemory(palettes, gSceneFadePalettes, MAX_SCENE_FADE_PALETTES);
    i = 0;
    ClearPaletteFades();
    if (palettes[0] != SCENE_FADE_LIST_END)
    {
        do
        {
            StartPaletteFadeFromNormal(palettes[i], 1);
            i++;
        } while (palettes[i] != SCENE_FADE_LIST_END);
    }
}

/*
 * Advances the palette fades for 32 frames, then ends the step; the task's work area counts the
 * frames.
 */
void UpdateSceneFade(struct Task *task)
{
    if (++task->work.sceneFade.frameCounter > SCENE_FADE_FRAMES)
    {
        ClearTaskUpdateFunction(gCurrentTask);
        task->work.sceneFade.frameCounter = 0;
        return;
    }
    UpdatePaletteFades();
}

/*
 * Removes all frame callbacks and installs the main and vertical blank callbacks used by menus and
 * ordinary screens.
 */
void SetMenuCallbacks(void)
{
    ClearFrameCallbacks();
    SetVBlankCallback((s32)UpdateMenuVBlank);
    SetMainCallback((s32)UpdateMenuFrame);
}

/*
 * Loads the menu picture on background 3 and starts a fade of its palette (0) from white to its
 * normal colours.
 */
void StartMenuBackgroundFadeFromWhite(void)
{
    LoadMenuBackground_MenuBackground(0, 0, 0);
    RequestBg3TilemapUpdate();
    ClearPaletteFades();
    StartPaletteFadeFromWhite(0, -1);
}
