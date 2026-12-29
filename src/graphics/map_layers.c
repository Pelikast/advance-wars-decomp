/*
 * Background layer setup for map overlays: the order of the four backgrounds, the alpha blending
 * between them and the hardware windows, for the day banner, menus, and movement and attack ranges.
 */

#include "system.h"
#include "graphics.h"
#include "menu.h"
#include "versus.h"
#include "title.h"

#define PALETTE_SIZE         0x20
#define BG_PALETTE_14        0x050001C0
#define PALETTE_FLASH_PERIOD 40U

#define WEATHER_SNOW 1

enum
{
    BLEND_EFFECT_NONE = 0,
    BLEND_EFFECT_TRANSLUCENT = 1,
    BLEND_EFFECT_BRIGHTEN = 2,
    BLEND_EFFECT_DARKEN = 3
};

extern u8 gGreenEarthPalette;

#define BLEND_WEIGHT_MAX       16 /* the highest weight a blend can have */
#define BLEND_WEIGHT_OVERLAY   6  /* usual weight of the blended layer */
#define BLEND_WEIGHT_SNOW      8  /* weight of the movement range in snow */
#define BLEND_WEIGHT_SNOW_BACK 10

/*
 * Every 40 frames, puts the Orange Star palette in the background palette of player 3 for
 * 4 frames, then the Green Earth palette. No known caller, probably a leftover.
 */
void FlashThirdPlayerPalette(void)
{
    u32 frame;

    frame = gFrameCounter % PALETTE_FLASH_PERIOD;
    switch (frame)
    {
    case 0:
        CopyMemory(&gArmyPalettes, BG_PALETTE_14, PALETTE_SIZE);
        return;
    case 4:
        CopyMemory(&gGreenEarthPalette, BG_PALETTE_14, PALETTE_SIZE);
        return;
    }
}

/*
 * Prepares the backgrounds for the day banner: order 0, 2, 1, 3 from front to back, with
 * background 0 blended over the other backgrounds and the sprites at weight 0 so it can fade in.
 */
void SetDayBannerLayers(void)
{
    gBg0Cnt.priority = 0;
    gBg1Cnt.priority = 2;
    gBg2Cnt.priority = 1;
    gBg3Cnt.priority = 3;

    ResetBlendRegisters();

    gBlendCnt.effect = BLEND_EFFECT_TRANSLUCENT;
    gBlendCnt.firstTargetBg0 = 1;
    gBlendCnt.secondTargetBg1 = 1;
    gBlendCnt.secondTargetBg2 = 1;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendCnt.secondTargetSprites = 1;

    gBlendWeightA = 0;
    gBlendWeightB = BLEND_WEIGHT_MAX;

    ResetWindowRegisters();
}

/*
 * Sets the background order used when an attack range is shown (2, 1, 0, 3 from front to back),
 * with blending and hardware windows off.
 */
void SetAttackRangeLayers(void)
{
    gBg2Cnt.priority = 0;
    gBg1Cnt.priority = 1;
    gBg0Cnt.priority = 2;
    gBg3Cnt.priority = 3;

    ResetBlendRegisters();
    ResetWindowRegisters();
}

/*
 * Sets the background order used after a map cell is selected (2, 1, 0, 3) and blends background 0,
 * probably the movement range, over background 3 and the sprites; the weights change in snow.
 */
void SetMoveRangeLayers(void)
{
    gBg2Cnt.priority = 0;
    gBg1Cnt.priority = 1;
    gBg0Cnt.priority = 2;
    gBg3Cnt.priority = 3;

    ResetBlendRegisters();

    gBlendCnt.effect = BLEND_EFFECT_TRANSLUCENT;
    gBlendCnt.firstTargetBg0 = 1;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendCnt.secondTargetSprites = 1;

    if (gGameState.weather == WEATHER_SNOW)
    {
        gBlendWeightA = BLEND_WEIGHT_SNOW;
        gBlendWeightB = BLEND_WEIGHT_SNOW_BACK;
    }
    else
    {
        gBlendWeightA = BLEND_WEIGHT_OVERLAY;
        gBlendWeightB = BLEND_WEIGHT_MAX;
    }

    ResetWindowRegisters();
}

/*
 * Sets the background order to 2, 1, 0, 3 and adds background 0 at full weight to backgrounds 2
 * and 3, which brightens them; used when the Fire command is chosen.
 */
void SetTargetSelectionLayers(void)
{
    gBg0Cnt.priority = 2;
    gBg1Cnt.priority = 1;
    gBg2Cnt.priority = 0;
    gBg3Cnt.priority = 3;

    ResetBlendRegisters();

    gBlendCnt.effect = BLEND_EFFECT_TRANSLUCENT;
    gBlendCnt.firstTargetBg0 = 1;
    gBlendCnt.secondTargetBg2 = 1;
    gBlendCnt.secondTargetBg3 = 1;

    gBlendWeightA = BLEND_WEIGHT_MAX;
    gBlendWeightB = BLEND_WEIGHT_MAX;

    ResetWindowRegisters();
}

/*
 * Sets the usual background order (0, 2, 1, 3 from front to back) with blending and hardware
 * windows off.
 */
void SetDefaultLayers(void)
{
    gBg0Cnt.priority = 0;
    gBg1Cnt.priority = 2;
    gBg2Cnt.priority = 1;
    gBg3Cnt.priority = 3;

    ResetBlendRegisters();
    ResetWindowRegisters();
}

/*
 * Sets the usual background order (0, 2, 1, 3) and makes background 1 translucent over background
 * 3 and the sprites, with weights 6 and 16.
 */
void SetLayersForBg1Overlay(void)
{
    gBg0Cnt.priority = 0;
    gBg1Cnt.priority = 2;
    gBg2Cnt.priority = 1;
    gBg3Cnt.priority = 3;

    ResetBlendRegisters();

    gBlendCnt.effect = BLEND_EFFECT_TRANSLUCENT;
    gBlendCnt.firstTargetBg1 = 1;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendCnt.secondTargetSprites = 1;

    gBlendWeightA = BLEND_WEIGHT_OVERLAY;
    gBlendWeightB = BLEND_WEIGHT_MAX;

    ResetWindowRegisters();
}

/*
 * Sets the background order used when text and information windows are drawn (0, 2, 1, 3, with no
 * blending); same effect as SetDefaultLayers.
 */
void SetMenuWindowLayers(void)
{
    gBg0Cnt.priority = 0;
    gBg1Cnt.priority = 2;
    gBg2Cnt.priority = 1;
    gBg3Cnt.priority = 3;

    ResetBlendRegisters();
    ResetWindowRegisters();
}

/* Ignores its arguments and resets to the default background layers; no known caller. */
void ResetToDefaultLayers(void)
{
    SetDefaultLayers();
}
