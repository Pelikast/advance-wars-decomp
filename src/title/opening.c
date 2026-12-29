/*
 * Opening sequence: song cues, fade from white and to black, the band window animation, the CO
 * introduction scenes, and their name and strip sprite animations.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "ai.h"
#include "title.h"
#include "lib.h"

#define FADE_FROM_WHITE_DURATION 66
#define MAX_FADE_BRIGHTNESS      16

#define BAND_WINDOW_CENTER_Y   48
#define BAND_WINDOW_LAST_INDEX 52

#define CO_NAME_SHADOW_DURATION 12
#define CO_NAME_START_Y         0x70
#define CO_NAME_START_ANGLE     0xFA

#define CO_INTRO_STRIP_START_DELAY 27
#define CO_INTRO_STRIP_START_STEPS 37
#define CO_INTRO_STRIP_WRAP_Y      78

#define SPRITE_X_WRAP 0x200
#define SPRITE_X_MASK 0x1FF

/* First byte of WINOUT: what is shown outside the windows. */
struct WindowOutsideControl
{
    u8 outsideBg0 : 1;
    u8 outsideBg1 : 1;
    u8 outsideBg2 : 1;
    u8 outsideBg3 : 1;
    u8 outsideSprites : 1;
    u8 outsideBlend : 1;
    u8 unused : 2;
};

extern u8 gOpeningSceneSongCues[];
extern s16 gOpeningSceneDurations[];
extern s16 gBandWindowHalfHeights[];

extern u8 gCoIntroIndex;
extern u8 gCoNameLetterShadowScript;
extern u8 gCoNameLetterScript;
extern u8 gCoNameLetterSprite;
extern s16 gCoNameCenterX[];
extern s16 gCoIntroExitAccelerations[];
extern s16 gFourLetterNameOffsets[];
extern s16 gThreeLetterNameOffsets[];
extern s16 gCoIntroStripEntryOffsets[];
extern s32 gCoIntroStripSprites[];
extern u16 gCoIntroStripFinalY[];

extern u8 gFadeToBlackScript;
extern u8 gCoBgPictureTilemap;
extern u8 gBandWindowOpeningScript;
extern u8 gFadeFromWhiteScript;
extern u8 gCoIntroStripScript;
extern u8 gMaxIntroBackgroundPalette;
extern u8 gSamiIntroBackgroundPalette;

#define TRIG_SCALE_SHIFT             14
#define CO_NAME_MAX_SWING_ANGLE      90
#define CO_NAME_ARC_VERTICAL_FACTOR  13
#define CO_NAME_ARC_SQUASH_SHIFT     4
#define CO_NAME_ARC_SHIFT            (TRIG_SCALE_SHIFT + CO_NAME_ARC_SQUASH_SHIFT)
#define CO_NAME_ARC_ROUNDING_BIAS    ((1 << CO_NAME_ARC_SQUASH_SHIFT) - 1)
#define CO_NAME_WAIT_BASE            0x20
#define CO_NAME_WAIT_PER_LETTER      4
#define CO_NAME_PALETTE_SHIFT        12
#define TRIG_TO_MATRIX_DIVISOR       64
#define MATRIX_SIN_MULTIPLIER        4
#define MATRIX_SIN_DIVISOR           256
#define CO_INTRO_STRIP_RIGHT_START_X 0xA8
#define CO_INTRO_STRIP_LEFT_START_X  0x28
#define COORDINATE_BYTE_MASK         0xFF

#define TRIG_FIXED_SHIFT        16
#define TRIG_TO_MATRIX_ROUNDING (TRIG_TO_MATRIX_DIVISOR - 1)
#define TRIG_TO_MATRIX_SHIFT    6
#define MATRIX_SIN_SHIFT        8
#define MATRIX_SIN_ROUNDING     (MATRIX_SIN_DIVISOR - 1)
#define MATRIX_SQUEEZE_DIVISOR  8

#define CO_NAME_TILE_STEP      4
#define CO_NAME_TILE_BASE_ANDY 0x60
#define CO_NAME_TILE_BASE_MAX  0x70
#define CO_NAME_TILE_BASE_SAMI 0x7C

#define FADE_TO_BLACK_LEAD_FRAMES   0x18
#define SCENE_TIMER_SIGN_SHIFT      16
#define CO_INTRO_SCENE_TIMER_OFFSET 0x42

#define CO_INTRO_BG0_SCROLL_STEP  1
#define CO_INTRO_BG2_SCROLL_SPEED 0x18
#define CO_INTRO_MAX_BG0_START_X  0x70

#define OPENING_SPRITE_TILES_VRAM      0x06010000
#define BAND_BACKGROUND_TILES_VRAM     0x06008000
#define BAND_BACKGROUND_TILES_SIZE     0x800
#define OPENING_SPRITE_PALETTE_OFFSET  0x200
#define OPENING_SPRITE_PALETTE_SIZE    0xE0
#define BAND_BACKGROUND_PALETTE_OFFSET 0x20
#define BAND_BACKGROUND_PALETTE_SIZE   0x20
#define BAND_BACKGROUND_TILEMAP_HEIGHT 0xC
#define BAND_BACKGROUND_TILE_ATTR      0x1000

#define BLEND_EFFECT_BRIGHTEN 2
#define BLEND_EFFECT_DARKEN   3

/*
 * Returns 1 when the value written by the song in shared music memory equals the cue of the
 * current opening scene; no caller is known.
 */
s32 HasSongReachedSceneCue(void)
{
    if (gSongMemoryArea == gOpeningSceneSongCues[gOpeningSceneIndex])
        return 1;
    return 0;
}

/* Returns the duration in frames of the given opening scene. */
s16 GetOpeningSceneDuration(s32 scene)
{
    return gOpeningSceneDurations[scene];
}

/*
 * Sets up the brighten effect on all layers and a 66-frame timer for a fade from white; the area
 * outside the window is not affected.
 */
void InitFadeFromWhite(struct Task *task)
{
    ResetBlendRegisters();
    gBlendCnt.effect = BLEND_EFFECT_BRIGHTEN;
    gBlendCnt.firstTargetBg0 = 1;
    gBlendCnt.firstTargetBg1 = 1;
    gBlendCnt.firstTargetBg2 = 1;
    gBlendCnt.firstTargetBg3 = 1;
    gBlendCnt.firstTargetSprites = 1;
    gBlendCnt.secondTargetBg0 = 0;
    gBlendCnt.secondTargetBg1 = 0;
    gBlendCnt.secondTargetBg2 = 0;
    gBlendCnt.secondTargetBg3 = 0;
    gBlendCnt.secondTargetSprites = 0;
    gWindowInside.window0Blend = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->outsideBlend = 0;
    task->work.fadeFromWhite.timer = FADE_FROM_WHITE_DURATION;
}

/* Lowers the brighten strength as the timer runs down, until the picture is back to normal. */
void UpdateFadeFromWhite(struct Task *task)
{
    u32 brightness;
    s32 timer;

    timer = task->work.fadeFromWhite.timer - 1;
    task->work.fadeFromWhite.timer = timer;
    brightness = (s16)((s16)task->work.fadeFromWhite.timer / 3);
    if ((s32)brightness > MAX_FADE_BRIGHTNESS)
    {
        brightness = MAX_FADE_BRIGHTNESS;
    }
    gBlendBrightness = brightness;
    if ((u16)timer == 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Prepares window 0 as a closed full-width band that shows the backgrounds only inside it and the
 * sprites only outside it.
 */
void InitBandWindowOpening(struct Task *task)
{
    gWindow0Left = 0;
    *(volatile u8 *)&gWindow0Top = 0;
    gWindow0Right = SCREEN_WIDTH;
    gWindow0Bottom = 0;
    gDispCnt.window0Enabled = 1;
    gWindowInside.window0Bg0 = 1;
    gWindowInside.window0Bg1 = 1;
    gWindowInside.window0Bg2 = 1;
    gWindowInside.window0Bg3 = 1;
    gWindowInside.window0Sprites = 0;
    ((struct WindowOutsideControl *)&gWindowOutside)->outsideBg0 = 0;
    ((struct WindowOutsideControl *)&gWindowOutside)->outsideBg1 = 0;
    ((struct WindowOutsideControl *)&gWindowOutside)->outsideBg2 = 0;
    ((struct WindowOutsideControl *)&gWindowOutside)->outsideBg3 = 0;
    ((struct WindowOutsideControl *)&gWindowOutside)->outsideSprites = 1;
    task->work.bandWindowOpening.halfHeightIndex = 0;
}

/* Opens the band window up and down from line 48, following a table of half-heights. */
void UpdateBandWindowOpening(struct Task *task)
{
    s32 halfHeight;
    s16 zero;

    halfHeight = gBandWindowHalfHeights[task->work.bandWindowOpening.halfHeightIndex];
    gWindow0Left = 0;
    gWindow0Top = BAND_WINDOW_CENTER_Y - halfHeight;
    gWindow0Right = SCREEN_WIDTH;
    gWindow0Bottom = halfHeight + BAND_WINDOW_CENTER_Y;
    zero = 0; /* needed to match */
    if ((s32)task->work.bandWindowOpening.halfHeightIndex > BAND_WINDOW_LAST_INDEX)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
    task->work.bandWindowOpening.halfHeightIndex =
        (s16)((u16)task->work.bandWindowOpening.halfHeightIndex + 1);
}

/*
 * Draws a second, coloured copy of a CO name letter that moves up to 4 pixels right and down from
 * it, and ends when the letter leaves the screen.
 */
void UpdateCoNameLetterShadow(struct Task *task)
{
    s32 offset;
    s32 xOffset;
    struct Task *letter;

    offset = (s32)(CO_NAME_SHADOW_DURATION - task->work.coNameLetterShadow.countdown) / 3;
    letter = task->work.coNameLetterShadow.letter;
    xOffset = offset + SPRITE_X_WRAP;
    ((s32 (*)(s32, s16, s32, u16))DrawSprite)(
        (letter->work.coNameLetter.x + xOffset) & SPRITE_X_MASK, (s16)(letter->work.coNameLetter.y + offset),
        (s32)task->work.coNameLetterShadow.sprite, task->work.coNameLetterShadow.attr);
    if (task->work.coNameLetterShadow.countdown != 0)
    {
        task->work.coNameLetterShadow.countdown = (s16)((u16)task->work.coNameLetterShadow.countdown - 1);
    }
    if (task->work.coNameLetterShadow.letter->work.coNameLetter.x > SCREEN_WIDTH)
    {
        ClearTaskUpdateFunction(*(u8 *)&gCurrentTask);
    }
    if (task->work.coNameLetterShadow.letter->work.coNameLetter.x < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Swings a letter of the CO's name along an arc to its place, then creates its coloured copy and
 * sets how long it waits before leaving.
 */
void UpdateCoNameLetterSwing(struct Task *task)
{
    s32 angle;
    s32 nextAngle;
    s32 x;
    s32 y;
    s32 arc;
    u16 attr;
    s32 wait;
    struct Task *shadow;

    angle = task->work.coNameLetter.angle;
    if (angle > CO_NAME_MAX_SWING_ANGLE)
    {
        angle = CO_NAME_MAX_SWING_ANGLE;
    }
    x = (task->work.coNameLetter.amplitude * GetCos(angle)) >> TRIG_SCALE_SHIFT;
    arc = CO_NAME_ARC_VERTICAL_FACTOR * (GetSin(angle) * task->work.coNameLetter.amplitude);
    if (arc < 0)
    {
        arc += CO_NAME_ARC_ROUNDING_BIAS;
    }
    y = arc >> CO_NAME_ARC_SHIFT;
    x += task->work.coNameLetter.x;
    y += task->work.coNameLetter.y;
    DrawSprite((s16)x, (s16)y, (s32)task->work.coNameLetter.sprite, task->work.coNameLetter.attr);
    nextAngle = (u16)task->work.coNameLetter.angle - 5;
    task->work.coNameLetter.angle = nextAngle;
    if ((s16)nextAngle < 0)
    {
        shadow = CreateTask(&gCoNameLetterShadowScript, 4);
        shadow->work.coNameLetterShadow.letter = task;
        shadow->work.coNameLetterShadow.sprite = task->work.coNameLetter.sprite;
        attr = task->work.coNameLetter.attr + ((gCoIntroIndex + 1) << CO_NAME_PALETTE_SHIFT);
        shadow->work.coNameLetterShadow.attr = attr;
        shadow->work.coNameLetterShadow.countdown = CO_NAME_SHADOW_DURATION;
        task->work.coNameLetter.x = x;
        task->work.coNameLetter.y = y;
        wait = task->work.coNameLetter.index * CO_NAME_WAIT_PER_LETTER + CO_NAME_WAIT_BASE;
        task->work.coNameLetter.waitTimer = wait;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Holds a letter of the CO's name in place for its waiting time, then slides it off the screen
 * with acceleration.
 */
void UpdateCoNameLetterExit(struct Task *task)
{
    s32 velocity;
    s32 x;

    DrawSprite((task->work.coNameLetter.x + SPRITE_X_WRAP) & SPRITE_X_MASK,
               *(s16 *)&task->work.coNameLetter.y, (s32)task->work.coNameLetter.sprite,
               task->work.coNameLetter.attr);
    if ((s16)task->work.coNameLetter.waitTimer != 0)
    {
        task->work.coNameLetter.waitTimer = (u16)((u16)task->work.coNameLetter.waitTimer - 1);
        return;
    }
    velocity = task->work.coNameLetter.velocity + task->work.coNameLetter.acceleration;
    task->work.coNameLetter.velocity = velocity;
    x = task->work.coNameLetter.x + velocity;
    task->work.coNameLetter.x = x;
    if (x > SCREEN_WIDTH)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
    if ((s32)task->work.coNameLetter.x < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Sets normal sprite scaling and the starting delay (27 frames) and entry step (37) of the tall
 * sprite strip of a CO introduction scene.
 */
void InitCoIntroStrip(struct Task *task)
{
    s32 matrixA;
    s32 matrixB;
    s32 matrixC;
    s32 matrixD;

    matrixA = GetCos(0) / TRIG_TO_MATRIX_DIVISOR;
    matrixB = -(GetSin(0) * MATRIX_SIN_MULTIPLIER) / MATRIX_SIN_DIVISOR;
    matrixC = GetSin(0) / TRIG_TO_MATRIX_DIVISOR;
    matrixD = GetCos(0) / TRIG_TO_MATRIX_DIVISOR;
    ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(0, matrixA, matrixB, matrixC, matrixD);
    task->work.coIntroStrip.delay = CO_INTRO_STRIP_START_DELAY;
    task->work.coIntroStrip.y = 0;
    task->work.coIntroStrip.step = CO_INTRO_STRIP_START_STEPS;
}

/*
 * After a delay, slides the tall sprite strip into place while it scrolls vertically; in the
 * second scene it comes from the opposite side.
 */
void UpdateCoIntroStripEntry(struct Task *task)
{
    s32 x;
    s32 y;
    s32 upperY;

    if (task->work.coIntroStrip.delay != 0)
    {
        task->work.coIntroStrip.delay--;
        return;
    }
    if (task->work.coIntroStrip.index == 1)
    {
        x = (CO_INTRO_STRIP_RIGHT_START_X - gCoIntroStripEntryOffsets[task->work.coIntroStrip.step])
            & SPRITE_X_MASK;
    }
    else
    {
        x = gCoIntroStripEntryOffsets[task->work.coIntroStrip.step] + CO_INTRO_STRIP_LEFT_START_X;
    }
    task->work.coIntroStrip.x = x;
    y = gCoIntroStripEntryOffsets[task->work.coIntroStrip.step] / 2;
    y = gCoIntroStripFinalY[task->work.coIntroStrip.index] + y;
    task->work.coIntroStrip.y = y;
    y %= CO_INTRO_STRIP_WRAP_Y;
    upperY = y - CO_INTRO_STRIP_WRAP_Y;
    DrawSprite(x, upperY & COORDINATE_BYTE_MASK, gCoIntroStripSprites[task->work.coIntroStrip.index], 0);
    DrawSprite(x, y + CO_INTRO_STRIP_WRAP_Y, gCoIntroStripSprites[task->work.coIntroStrip.index], 0);
    if (--task->work.coIntroStrip.step < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Creates the letter sprites of the introduced CO's name (4, 3 or 4 letters for scenes 0 to 2)
 * with their place, tiles and exit direction.
 */
void CreateCoNameLetters(struct Task *task)
{
    s32 i;
    struct Task *letter;

    task->work.coNameLetter.unk44 = CO_NAME_WAIT_BASE;
    task->work.coNameLetter.acceleration = gCoIntroExitAccelerations[task->work.coNameLetter.index];

    switch (task->work.coNameLetter.index)
    {
    case 0:
        for (i = 0; i < 4; i++)
        {
            letter = CreateTask(&gCoNameLetterScript, 3);
            letter->work.coNameLetter.index = 3 - i;
            letter->work.coNameLetter.x = gCoNameCenterX[task->work.coNameLetter.index];
            letter->work.coNameLetter.acceleration = gCoIntroExitAccelerations[task->work.coNameLetter.index];
            letter->work.coNameLetter.y = CO_NAME_START_Y;
            letter->work.coNameLetter.amplitude = gFourLetterNameOffsets[i];
            letter->work.coNameLetter.angle = CO_NAME_START_ANGLE;
            letter->work.coNameLetter.unk44 = 0;
            letter->work.coNameLetter.sprite = &gCoNameLetterSprite;
            letter->work.coNameLetter.attr = i * CO_NAME_TILE_STEP + CO_NAME_TILE_BASE_ANDY;
        }
        break;
    case 1:
        for (i = 0; i < 3; i++)
        {
            letter = CreateTask(&gCoNameLetterScript, 3);
            letter->work.coNameLetter.x = gCoNameCenterX[task->work.coNameLetter.index];
            letter->work.coNameLetter.acceleration = gCoIntroExitAccelerations[task->work.coNameLetter.index];
            letter->work.coNameLetter.y = CO_NAME_START_Y;
            letter->work.coNameLetter.amplitude = gThreeLetterNameOffsets[i];
            letter->work.coNameLetter.angle = CO_NAME_START_ANGLE;
            letter->work.coNameLetter.unk44 = 0;
            letter->work.coNameLetter.sprite = &gCoNameLetterSprite;
            letter->work.coNameLetter.attr = i * CO_NAME_TILE_STEP + CO_NAME_TILE_BASE_MAX;
            letter->work.coNameLetter.index = i;
        }
        break;
    case 2:
        for (i = 0; i < 4; i++)
        {
            letter = CreateTask(&gCoNameLetterScript, 3);
            letter->work.coNameLetter.index = 3 - i;
            letter->work.coNameLetter.x = gCoNameCenterX[task->work.coNameLetter.index];
            letter->work.coNameLetter.acceleration = gCoIntroExitAccelerations[task->work.coNameLetter.index];
            letter->work.coNameLetter.y = CO_NAME_START_Y;
            letter->work.coNameLetter.amplitude = gFourLetterNameOffsets[i];
            letter->work.coNameLetter.angle = CO_NAME_START_ANGLE;
            letter->work.coNameLetter.unk44 = 0;
            letter->work.coNameLetter.sprite = &gCoNameLetterSprite;
            letter->work.coNameLetter.attr = i * CO_NAME_TILE_STEP + CO_NAME_TILE_BASE_SAMI;
        }
        break;
    }
}

/*
 * After a delay, draws the tall sprite strip with a horizontal scaling that changes each frame,
 * seemingly making it narrower and narrower.
 */
void UpdateCoIntroStripSqueeze(struct Task *task)
{
    s16 delay;
    s32 step;
    s32 matrixPA;
    s32 rawMatrixB;
    s32 matrixPB;
    s32 matrixPC;
    s32 matrixPD;
    s32 upperY;
    s32 screenX;
    s32 y;

    delay = (s16)(u16)task->work.coIntroStrip.delay;
    if (delay != 0)
    {
        task->work.coIntroStrip.delay = (u16)((u16)task->work.coIntroStrip.delay - 1);
        return;
    }

    matrixPA = (s16)(((s32)(GetCos(0) << TRIG_FIXED_SHIFT) >> TRIG_SCALE_SHIFT)
                     / (task->work.coIntroStrip.step * MATRIX_SQUEEZE_DIVISOR));

    rawMatrixB = 0 - ((s32)(GetSin(0) << TRIG_FIXED_SHIFT) >> TRIG_SCALE_SHIFT);
    if (rawMatrixB < 0)
    {
        rawMatrixB += MATRIX_SIN_ROUNDING;
    }
    matrixPB = rawMatrixB >> MATRIX_SIN_SHIFT;

    matrixPC = (s16)(((s32)(GetSin(0) << TRIG_FIXED_SHIFT) >> TRIG_SCALE_SHIFT)
                     / (task->work.coIntroStrip.step * MATRIX_SQUEEZE_DIVISOR));

    matrixPD = (s32)GetCos(0);
    if (matrixPD < 0)
    {
        matrixPD += TRIG_TO_MATRIX_ROUNDING;
    }

    ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(0, matrixPA, matrixPB, matrixPC,
                                                                 matrixPD >> TRIG_TO_MATRIX_SHIFT);

    y = task->work.coIntroStrip.y % CO_INTRO_STRIP_WRAP_Y;
    upperY = y - CO_INTRO_STRIP_WRAP_Y;
    screenX = (task->work.coIntroStrip.x + SPRITE_X_WRAP) & SPRITE_X_MASK;

    DrawSprite(screenX, upperY & COORDINATE_BYTE_MASK, gCoIntroStripSprites[task->work.coIntroStrip.index],
               0);
    DrawSprite(screenX, (s16)(y + CO_INTRO_STRIP_WRAP_Y), gCoIntroStripSprites[task->work.coIntroStrip.index],
               0);

    step = (u16)task->work.coIntroStrip.step - 1;
    task->work.coIntroStrip.step = step;
    if ((s16)step <= 5)
    {
        task->work.coIntroStrip.velocity = delay;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Slides the tall sprite strip off the screen with acceleration. */
void UpdateCoIntroStripExit(struct Task *task)
{
    s32 wrappedY;
    s32 upperY;
    s32 velocity;
    s32 x;
    s32 screenX;

    wrappedY = task->work.coIntroStrip.y % CO_INTRO_STRIP_WRAP_Y;
    upperY = wrappedY - CO_INTRO_STRIP_WRAP_Y;

    velocity = task->work.coIntroStrip.velocity + task->work.coIntroStrip.acceleration;
    task->work.coIntroStrip.velocity = velocity;
    x = task->work.coIntroStrip.x + velocity;
    task->work.coIntroStrip.x = x;

    screenX = (x + SPRITE_X_WRAP) & SPRITE_X_MASK;

    DrawSprite(screenX, upperY & COORDINATE_BYTE_MASK, gCoIntroStripSprites[task->work.coIntroStrip.index],
               0);
    DrawSprite(screenX, (s16)(wrappedY + CO_INTRO_STRIP_WRAP_Y),
               gCoIntroStripSprites[task->work.coIntroStrip.index], 0);

    if ((s32)task->work.coIntroStrip.x > SCREEN_WIDTH)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
    if ((s32)task->work.coIntroStrip.x < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Sets up the darken effect on all layers, inside and outside the window, and resets the fade
 * step.
 */
void InitFadeToBlack(struct Task *task)
{
    ResetBlendRegisters();
    gBlendCnt.effect = BLEND_EFFECT_DARKEN;
    gBlendCnt.firstTargetBg0 = 1;
    gBlendCnt.firstTargetBg1 = 1;
    gBlendCnt.firstTargetBg2 = 1;
    gBlendCnt.firstTargetBg3 = 1;
    gBlendCnt.firstTargetSprites = 1;
    gBlendCnt.secondTargetBg0 = 0;
    gBlendCnt.secondTargetBg1 = 0;
    gBlendCnt.secondTargetBg2 = 0;
    gBlendCnt.secondTargetBg3 = 0;
    gBlendCnt.secondTargetSprites = 0;
    gWindowInside.window0Blend = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->outsideBlend = 1;
    task->work.fadeToBlack.strength = 0;
}

/* Raises the darken strength by one each frame up to 16, then finishes. */
void UpdateFadeToBlack(struct Task *task)
{
    u16 *blendBrightness = &gBlendBrightness;
    u16 strength;
    u32 nextStrength;

    strength = task->work.fadeToBlack.strength;
    (*blendBrightness) = strength;
    nextStrength = strength + 1;
    task->work.fadeToBlack.strength = nextStrength;
    if ((s32)(s16)nextStrength > MAX_FADE_BRIGHTNESS)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Scrolls the band background and the CO picture in a CO introduction scene, starts the fade to
 * black 24 frames before the end, then finishes.
 */
void UpdateCoIntroScene(struct Task *task)
{
    u32 timer;

    *(vu16 *)&gBg2ScrollX += task->work.coIntroScene.bg2ScrollSpeed;
    if (gFrameCounter & 1)
    {
        *(vu16 *)&gBg0ScrollX += task->work.coIntroScene.bg0ScrollSpeed;
    }
    if (task->work.coIntroScene.timer == FADE_TO_BLACK_LEAD_FRAMES)
    {
        CreateTask(&gFadeToBlackScript, 0);
    }
    timer = task->work.coIntroScene.timer - 1;
    task->work.coIntroScene.timer = timer;
    if ((s32)(timer << SCENE_TIMER_SIGN_SHIFT) < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Sets up the first CO introduction scene of the opening (CO 1, four-letter name, probably Andy):
 * loads graphics, picture and palettes, and starts the band, fade and name animations.
 */
void InitAndyIntroScene(struct Task *task)
{
    s32 duration;
    s32 zero;
    s16 *timerPtr;

    gCoIntroIndex = 0;
    duration = GetOpeningSceneDuration(gOpeningSceneIndex++);
    timerPtr = (s16 *)((s8 *)task + CO_INTRO_SCENE_TIMER_OFFSET);
    zero = 0;
    *timerPtr = duration;
    SetupBackgrounds(&gDefaultBackgroundSetup);
    RLUnCompVram(&gOpeningSpriteTiles, OPENING_SPRITE_TILES_VRAM);
    LoadPalette(&gOpeningSpritePalettes, OPENING_SPRITE_PALETTE_OFFSET, OPENING_SPRITE_PALETTE_SIZE);
    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    ClearBg3TilemapBuffer();
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
    LoadCoBgPicture(1, 0, 0);
    DrawTilemapRect(&gBg0TilemapBuffer, &gCoBgPictureTilemap, 0, 1, zero);
    QueueCopy(&gBandBackgroundTiles, BAND_BACKGROUND_TILES_VRAM, BAND_BACKGROUND_TILES_SIZE);
    LoadPalette(&gBandBackgroundPalettes, BAND_BACKGROUND_PALETTE_OFFSET, BAND_BACKGROUND_PALETTE_SIZE);
    DrawTilemapRect_ScreenUtil(&gBg2TilemapBuffer, &gBandBackgroundTilemap, 0, 0,
                               BAND_BACKGROUND_TILEMAP_HEIGHT, BAND_BACKGROUND_TILE_ATTR);
    CreateTask(&gBandWindowOpeningScript, 0);
    CreateTask(&gFadeFromWhiteScript, 0);
    CreateTask(&gCoIntroStripScript, 0)->work.coIntroStrip.index = (s16)zero;
    gBg0ScrollX = zero;
    task->work.coIntroScene.bg2ScrollSpeed = CO_INTRO_BG2_SCROLL_SPEED;
    task->work.coIntroScene.bg0ScrollSpeed = -CO_INTRO_BG0_SCROLL_STEP;
}

/*
 * Sets up the second CO introduction scene of the opening (CO 2, the only three-letter name: Max),
 * with scrolling in the opposite direction.
 */
void InitMaxIntroScene(struct Task *task)
{
    s32 zero;
    s32 one;
    s16 duration;
    s16 *timerPtr;
    struct Task *strip;

    gCoIntroIndex += 1;
    duration = GetOpeningSceneDuration(gOpeningSceneIndex++);
    timerPtr = (s16 *)((s8 *)task + CO_INTRO_SCENE_TIMER_OFFSET);
    zero = 0;
    *timerPtr = duration;
    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    ClearBg3TilemapBuffer();
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
    LoadCoBgPicture(2, 0, 0);
    DrawTilemapRect(&gBg0TilemapBuffer, &gCoBgPictureTilemap, 0, 2, zero);
    LoadPalette(&gMaxIntroBackgroundPalette, BAND_BACKGROUND_PALETTE_OFFSET, BAND_BACKGROUND_PALETTE_SIZE);
    DrawTilemapRect_ScreenUtil(&gBg2TilemapBuffer, &gBandBackgroundTilemap, 0, 0,
                               BAND_BACKGROUND_TILEMAP_HEIGHT, BAND_BACKGROUND_TILE_ATTR);
    CreateTask(&gBandWindowOpeningScript, 0);
    CreateTask(&gFadeFromWhiteScript, 0);
    strip = CreateTask(&gCoIntroStripScript, 0);
    one = 1;
    strip->work.coIntroStrip.index = (s16)one;
    gBg0ScrollX = CO_INTRO_MAX_BG0_START_X;
    task->work.coIntroScene.bg2ScrollSpeed = -CO_INTRO_BG2_SCROLL_SPEED;
    task->work.coIntroScene.bg0ScrollSpeed = one;
}

/*
 * Sets up the third CO introduction scene of the opening (CO 4, four-letter name, probably Sami).
 */
void InitSamiIntroScene(struct Task *task)
{
    s32 zero;
    s32 duration;
    s16 *timerPtr;

    gCoIntroIndex++;
    duration = GetOpeningSceneDuration(gOpeningSceneIndex++);
    timerPtr = (s16 *)((s8 *)task + CO_INTRO_SCENE_TIMER_OFFSET);
    zero = 0;
    *timerPtr = duration;
    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    ClearBg3TilemapBuffer();
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
    LoadCoBgPicture(4, 0, 0);
    DrawTilemapRect(&gBg0TilemapBuffer, &gCoBgPictureTilemap, 0, 2, zero);
    LoadPalette(&gSamiIntroBackgroundPalette, BAND_BACKGROUND_PALETTE_OFFSET, BAND_BACKGROUND_PALETTE_SIZE);
    DrawTilemapRect_ScreenUtil(&gBg2TilemapBuffer, &gBandBackgroundTilemap, 0, 0,
                               BAND_BACKGROUND_TILEMAP_HEIGHT, BAND_BACKGROUND_TILE_ATTR);
    CreateTask(&gBandWindowOpeningScript, 0);
    CreateTask(&gFadeFromWhiteScript, 0);
    CreateTask(&gCoIntroStripScript, 0)->work.coIntroStrip.index = 2;
    gBg0ScrollX = zero;
    task->work.coIntroScene.bg2ScrollSpeed = CO_INTRO_BG2_SCROLL_SPEED;
    task->work.coIntroScene.bg0ScrollSpeed = -CO_INTRO_BG0_SCROLL_STEP;
}
