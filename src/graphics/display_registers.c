/*
 * Buffered copies of the display registers: display control and status, the four backgrounds,
 * scrolling, mosaic, color blending and the hardware windows. The buffered values are reset here,
 * copied to a shadow set, and committed to the hardware.
 */

#include "graphics.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "editor.h"
#include "versus.h"
#include "title.h"

enum
{
    DISPLAY_FORCED_BLANK = 0x80, /* display control: the screen is blanked */
    DISPLAY_VBLANK_IRQ = 8       /* display status: interrupt at each vertical blank */
};

enum
{
    BLEND_ALL_BGS = 0x0F, /* the four backgrounds are changed */
    BLEND_BRIGHTEN = 0x80,
    BLEND_DARKEN_SHIFT = 6,   /* adding 1 at this bit turns brightening into darkening */
    BLEND_HALF_BRIGHTNESS = 8 /* the hardware goes from 0 to 16 */
};

/* Rotation and scaling of a background; the four 16-bit factors are written to the hardware in pairs. */
struct BgAffine
{
    s32 factorsAB;
    s32 factorsCD;
    s32 x;
    s32 y;
};

/* Shadow and dialogue copies of the display registers kept by this file. */
extern u16 gBrightnessEffectDarkens;
extern u16 gCommittedBg1Cnt;
extern u16 gCommittedBg1ScrollX;
extern u16 gCommittedBg1ScrollY;
extern u16 gCommittedBg3Cnt;
extern u16 gCommittedBg3ScrollX;
extern u16 gCommittedBg3ScrollY;
extern u16 gCommittedDialogueBg0ScrollX;
extern u16 gCommittedDialogueBg1ScrollX;
extern u16 gCommittedDialogueBg1ScrollY;
extern u16 gCommittedDialogueBg2ScrollX;
extern u16 gCommittedDialogueBg3ScrollX;
extern u16 gCommittedDialogueBg3ScrollY;
extern u16 gCommittedDispStat;
extern u16 gCommittedMosaic;
extern u8 gCommittedWindow0Bottom;
extern u8 gCommittedWindow0Left;
extern u8 gCommittedWindow0Right;
extern u8 gCommittedWindow0Top;
extern u8 gCommittedWindow1Bottom;
extern u8 gCommittedWindow1Left;
extern u8 gCommittedWindow1Right;
extern u8 gCommittedWindow1Top;
extern u16 gCommittedWindowInside;
extern u16 gCommittedWindowOutside;
extern u16 gDialogueBg0ScrollX;
extern u16 gDialogueBg1ScrollX;
extern u16 gDialogueBg1ScrollY;
extern u16 gDialogueBg2ScrollX;
extern u16 gDialogueBg3ScrollX;
extern u16 gDialogueBg3ScrollY;

/*
 * Clears the buffered scroll positions and control values of the four backgrounds, and the mosaic
 * value.
 */
void ResetBgRegisters(void)
{
    gBg0ScrollX = 0;
    gBg0ScrollY = 0;
    gBg1ScrollX = 0;
    gBg1ScrollY = 0;
    gBg2ScrollX = 0;
    gBg2ScrollY = 0;
    gBg3ScrollX = 0;
    gBg3ScrollY = 0;
    gMosaic = 0;
    *(u16 *)&gBg0Cnt = 0;
    *(u16 *)&gBg1Cnt = 0;
    *(u16 *)&gBg2Cnt = 0;
    *(u16 *)&gBg3Cnt = 0;
}

/* Clears the buffered color blending control, blend weights and brightness level. */
void ResetBlendRegisters(void)
{
    *(u16 *)&gBlendCnt = 0;
    gBlendWeightA = 0;
    gBlendWeightB = 0;
    gBlendBrightness = 0;
}

/*
 * Turns off the hardware windows (0, 1 and sprite window) and clears their buffered edges and
 * layer settings.
 */
void ResetWindowRegisters(void)
{
    gDispCnt.window0Enabled = 0;
    gDispCnt.window1Enabled = 0;
    gDispCnt.spriteWindowEnabled = 0;
    gWindow0Left = 0;
    gWindow0Right = 0;
    gWindow0Top = 0;
    gWindow0Bottom = 0;
    gWindow1Left = 0;
    gWindow1Right = 0;
    gWindow1Top = 0;
    gWindow1Bottom = 0;
    *(u16 *)&gWindowInside = 0;
    gWindowOutside = 0;
}

/* Resets all buffered display registers, leaving the screen in forced blank. */
void ResetDisplayRegisters(void)
{
    *(u16 *)&gDispCnt = DISPLAY_FORCED_BLANK;
    *(s16 *)&gDispStat = 0;
    *(s16 *)&gUnusedDisplayControl = 0;
    ResetBgRegisters();
    ResetBlendRegisters();
    ResetWindowRegisters();
}

/*
 * Writes the buffered display, background, mosaic, blending and affine values to the hardware, but
 * not the window values.
 */
void WriteDisplayRegisters(void)
{
    REG_DISPCNT = *(vu16 *)&gDispCnt;
    REG_DISPSTAT = *(vu16 *)&gDispStat;
    REG_BG0HOFS = gBg0ScrollX;
    REG_BG0VOFS = gBg0ScrollY;
    REG_BG1HOFS = gBg1ScrollX;
    REG_BG1VOFS = gBg1ScrollY;
    REG_BG2HOFS = gBg2ScrollX;
    REG_BG2VOFS = gBg2ScrollY;
    REG_BG3HOFS = gBg3ScrollX;
    REG_BG3VOFS = gBg3ScrollY;
    REG_MOSAIC = gMosaic;
    REG_BG0CNT = *(vu16 *)&gBg0Cnt;
    REG_BG1CNT = *(vu16 *)&gBg1Cnt;
    REG_BG2CNT = *(vu16 *)&gBg2Cnt;
    REG_BG3CNT = *(vu16 *)&gBg3Cnt;
    REG_BLDCNT = *(vu16 *)&gBlendCnt;
    REG_BLDALPHA = *(vu16 *)&gBlendWeightA + (*(vu16 *)&gBlendWeightB << 8);
    REG_BLDY = gBlendBrightness;
    *(vu32 *)&REG_BG2PA = ((struct BgAffine *)&gBg2Affine)->factorsAB;
    *(vu32 *)&REG_BG2PC = ((struct BgAffine *)&gBg2Affine)->factorsCD;
    REG_BG2X = ((struct BgAffine *)&gBg2Affine)->x;
    REG_BG2Y = ((struct BgAffine *)&gBg2Affine)->y;
    *(vu32 *)&REG_BG3PA = ((struct BgAffine *)&gBg3Affine)->factorsAB;
    *(vu32 *)&REG_BG3PC = ((struct BgAffine *)&gBg3Affine)->factorsCD;
    REG_BG3X = ((struct BgAffine *)&gBg3Affine)->x;
    REG_BG3Y = ((struct BgAffine *)&gBg3Affine)->y;
}

/*
 * Copies the buffered display register values, and the separate set prepared for the dialogue
 * window, to a second set of variables that keeps the values last committed.
 */
void CopyDisplayRegisterBuffers(void)
{
    gCommittedDispCnt = *(u16 *)&gDispCnt;
    gCommittedDispStat = *(u16 *)&gDispStat;
    gCommittedBg0ScrollX = gBg0ScrollX;
    gCommittedBg0ScrollY = gBg0ScrollY;
    gCommittedBg1ScrollX = gBg1ScrollX;
    gCommittedBg1ScrollY = gBg1ScrollY;
    gCommittedBg2ScrollX = gBg2ScrollX;
    gCommittedBg2ScrollY = gBg2ScrollY;
    gCommittedBg3ScrollX = gBg3ScrollX;
    gCommittedBg3ScrollY = gBg3ScrollY;
    gCommittedMosaic = gMosaic;
    gCommittedWindowInside = *(u16 *)&gWindowInside;
    gCommittedWindowOutside = gWindowOutside;
    gCommittedWindow0Left = gWindow0Left;
    gCommittedWindow0Top = gWindow0Top;
    gCommittedWindow0Right = gWindow0Right;
    gCommittedWindow0Bottom = gWindow0Bottom;
    gCommittedWindow1Left = gWindow1Left;
    gCommittedWindow1Top = gWindow1Top;
    gCommittedWindow1Right = gWindow1Right;
    gCommittedWindow1Bottom = gWindow1Bottom;
    gCommittedBg0Cnt = *(u16 *)&gBg0Cnt;
    gCommittedBg1Cnt = *(u16 *)&gBg1Cnt;
    gCommittedBg2Cnt = *(u16 *)&gBg2Cnt;
    gCommittedBg3Cnt = *(u16 *)&gBg3Cnt;
    gCommittedBlendCnt = *(u16 *)&gBlendCnt;
    gCommittedBlendWeightA = gBlendWeightA;
    gCommittedBlendWeightB = gBlendWeightB;
    gCommittedBlendBrightness = gBlendBrightness;
    gCommittedDialogueBlendCnt = *(u16 *)&gDialogueBlendCnt;
    gCommittedDialogueBlendWeightA = gDialogueBlendWeightA;
    gCommittedDialogueBlendWeightB = gDialogueBlendWeightB;
    gCommittedDialogueBlendBrightness = gDialogueBlendBrightness;
    gCommittedDialogueBg0Cnt = *(u16 *)&gDialogueBg0Cnt;
    gCommittedDialogueBg2Cnt = *(u16 *)&gDialogueBg2Cnt;
    gCommittedDialogueDispCnt = *(u16 *)&gDialogueDispCnt;
    gCommittedDialogueBg0ScrollX = gDialogueBg0ScrollX;
    gCommittedDialogueBg0ScrollY = gDialogueBg0ScrollY;
    gCommittedDialogueBg1ScrollX = gDialogueBg1ScrollX;
    gCommittedDialogueBg1ScrollY = gDialogueBg1ScrollY;
    gCommittedDialogueBg2ScrollX = gDialogueBg2ScrollX;
    gCommittedDialogueBg2ScrollY = gDialogueBg2ScrollY;
    gCommittedDialogueBg3ScrollX = gDialogueBg3ScrollX;
    gCommittedDialogueBg3ScrollY = gDialogueBg3ScrollY;
}

/*
 * Resets all buffered display registers when the game starts; simple wrapper of
 * ResetDisplayRegisters.
 */
void InitDisplayRegisters(void)
{
    ResetDisplayRegisters();
}

/*
 * Writes all buffered display registers to the hardware, including the windows, and keeps a copy
 * of the values.
 */
void CommitDisplayRegisters(void)
{
    vu8 *windowRegs;

    WriteDisplayRegisters();
    CopyDisplayRegisterBuffers();

    /* The hardware has the left and right edges of both windows first, then their top and bottom edges */
    do
    {
        windowRegs = (vu8 *)&REG_WIN0H;
        *windowRegs = gWindow0Right;
        windowRegs += 1;
        *windowRegs = gWindow0Left;
        windowRegs += 3;
        *windowRegs = gWindow0Bottom;
        windowRegs += 1;
        *windowRegs = gWindow0Top;
        windowRegs -= 3;
        *windowRegs = gWindow1Right;
        windowRegs += 1;
        *windowRegs = gWindow1Left;
        windowRegs += 3;
        *windowRegs = gWindow1Bottom;
        windowRegs += 1;
        *windowRegs = gWindow1Top;
        windowRegs += 1;
        *(vu16 *)windowRegs = *(u16 *)&gWindowInside;
        windowRegs += 2;
        *(vu16 *)windowRegs = gWindowOutside;
    } while (0); /* needed to match */
}

/* Sets the vertical blank interrupt bit in the buffered display status register. */
void SetVBlankIrqFlag(void)
{
    gDispStat |= DISPLAY_VBLANK_IRQ;
}

/* Sets the forced blank bit in the buffered display control, which blanks the screen. */
void EnableForcedBlank(void)
{
    gDispCnt.forcedBlank = 1;
}

/* Clears the forced blank bit in the buffered display control, so the screen is shown again. */
void DisableForcedBlank(void)
{
    gDispCnt.forcedBlank = 0;
}

/* Sets the blending hardware directly to brighten the four backgrounds at half strength (level 8). */
void InitBrightnessEffect(void)
{
    vu16 *blendControl; /* both variables are needed to match */
    s32 blendWeights;

    gBrightnessEffectDarkens = FALSE;
    blendControl = &REG_BLDCNT;
    blendWeights = 0;
    *blendControl = BLEND_BRIGHTEN | BLEND_ALL_BGS;
    REG_BLDALPHA = blendWeights;
    REG_BLDY = BLEND_HALF_BRIGHTNESS;
}

/* Switches the blending hardware between brightening and darkening the four backgrounds. */
void ToggleBrightnessEffect(void)
{
    s32 darkens;

    darkens = 1 - gBrightnessEffectDarkens;
    gBrightnessEffectDarkens = darkens;
    REG_BLDCNT = (darkens << BLEND_DARKEN_SHIFT) | BLEND_BRIGHTEN | BLEND_ALL_BGS;
}
