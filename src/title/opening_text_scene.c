/*
 * Opening text scene of the title screen: the full-screen picture zoom and fade, then the letters
 * of the game name appearing, gathering and flying away.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "title.h"
#include "sound.h"
#include "lib.h"

#define SCREEN_CENTER_X     0x78
#define SCREEN_CENTER_Y     0x50
#define OAM_X_ORIGIN        (0x200 + SCREEN_CENTER_X)
#define OAM_Y_ORIGIN        (0x100 + SCREEN_CENTER_Y)
#define OAM_X_MASK          0x1FF
#define OAM_Y_MASK          0xFF
#define OPENING_FADE_FRAMES 0x10
#define OPENING_MUSIC_ID    0xC8

/* The task update functions read the current task number as a byte. */
#define CURRENT_TASK (gCurrentTask)

/* Source data of one background affine transformation, as expected by BgAffineSet. */
struct BgAffineSource
{
    s32 textureX;
    s32 textureY;
    u16 screenX;
    u16 screenY;
    u16 scaleX;
    u16 scaleY;
    u16 rotation;
};

extern u8 gOpeningFadeOutScript;
extern u8 gOpeningFadeInScript;
extern u8 gOpeningPictureZoomScript;
extern u8 gOpeningDelayedMusicScript;
extern u8 gOpeningPictureTop;
extern u8 gOpeningPictureBottom;
extern u8 gOpeningPicturePalette;
extern u8 gShrinkingLetterScript;
extern u8 gShrinkingLetterSprite;
extern u8 gFlyingLetterScript;
extern u8 gFlyingLetterSprite;
extern s16 gLetterGatherScales[];
extern u8 gOpeningFallingSpriteShape;
extern s32 gOpeningTranslucentSpriteShape[];
extern u8 gOpeningFallingSpriteScript;
extern u8 gOpeningTranslucentSpritesScript;

/* Frames at which groups of letters of the opening text appear. */
#define FRAME_FIRST_GROUP       0x6E
#define FRAME_SECOND_GROUP      0x89
#define FRAME_THIRD_GROUP       0xA5
#define FRAME_FLYING_GROUP      0xC0
#define FRAME_SCROLL_ACCELERATE 0xD7

/* Constants for the opening text scene. */
#define OAM_X_BASE 0x200
#define OAM_Y_BASE 0x100

#define OPENING_PICTURE_CENTER_X     (SCREEN_CENTER_X << 8)
#define OPENING_PICTURE_CENTER_Y     (SCREEN_CENTER_Y << 8)
#define OPENING_PICTURE_NORMAL_SCALE 0x200
#define OPENING_ZOOM_STEP_SLOW       (-1)
#define OPENING_ZOOM_STEP_FAST       (-0x10)

#define BLEND_EFFECT_DARKEN  0xC0
#define BLEND_BRIGHTNESS_MAX 0x10
#define BLEND_WEIGHT_FULL    0x10
#define BLEND_WEIGHT_HALF    8

#define SHRINKING_LETTER_FRAMES          0x19
#define SHRINKING_LETTER_INITIAL_SCALE   0x200
#define SHRINKING_LETTER_SCALE_DECREMENT 0xE
#define SHRINKING_LETTER_FADE_LAST_FRAME 0xF

#define FLYING_LETTER_APPEAR_FRAMES  8
#define FLYING_LETTER_SCATTER_FRAMES 0x10
#define FIXED_POINT_DIVISION_BIAS    0xFF

#define FLYING_LETTER_ROW1_Y       (-0x14)
#define FLYING_LETTER_ROW2_Y       0x14
#define FLYING_LETTER_ROW1_START_X (-0x68)
#define FLYING_LETTER_ROW2_START_X (-0x30)
#define FLYING_LETTER_SPACING      0x20

#define TRANSLUCENT_SPRITE_X         0x258
#define TRANSLUCENT_SPRITE_X_MIDDLE  0x25C
#define TRANSLUCENT_SPRITE_MAX_DRIFT 6

/* Display mode of the opening picture: 240x160 8bpp bitmap. */
#define OPENING_VIDEO_MODE 4

/* Palette load: byte offset into palette RAM and number of colors. */
#define OPENING_SPRITE_PALETTE_OFFSET 0x200
#define OPENING_SPRITE_PALETTE_COUNT  0xE0
#define OPENING_PICTURE_PALETTE_COUNT 0x40

/* VRAM addresses of the opening scene data. */
#define OPENING_SPRITE_TILES_VRAM   0x06014000
#define OPENING_PICTURE_TOP_VRAM    0x06000000
#define OPENING_PICTURE_BOTTOM_VRAM 0x06004B00

/* EWRAM buffer that holds the decompressed half picture before its transfer to VRAM. */
#define OPENING_PICTURE_BUFFER 0x02000000

/* Base of the three DMA3 registers: source address, destination address, control. */
#define DMA3_BASE 0x040000D4

/* DMA3 control: enabled, 0x2580 halfwords per transfer (80 lines of 240 pixels). */
#define OPENING_PICTURE_DMA_CONTROL 0x80002580

/* Frames before the end of the scene at which the music starts and the final zoom begins. */
#define OPENING_MUSIC_FRAMES_BEFORE_END      0x89
#define OPENING_FINAL_ZOOM_FRAMES_BEFORE_END 0x1B

/* Distance in pixels between the centres of two neighbouring letters of the title. */
#define LETTER_SPACING      0x20
#define LETTER_HALF_SPACING (LETTER_SPACING / 2)

/* Every letter of the title uses 0x10 consecutive tiles, starting with letter A's tile. */
#define LETTER_TILE_A       0x292
#define LETTER_TILE_STRIDE  0x10
#define LETTER_TILE(letter) (LETTER_TILE_A + (letter) * LETTER_TILE_STRIDE)

/* Order of the letter tiles in the title sprite sheet; 3 is not used. */
enum
{
    LETTER_A = 0,
    LETTER_D = 1,
    LETTER_V = 2,
    LETTER_N = 4,
    LETTER_C = 5,
    LETTER_E = 6,
    LETTER_W = 7,
    LETTER_R = 8,
    LETTER_S = 9
};

/*
 * First step of the opening picture's fade-out task: starts a palette fade towards black and sets
 * a 16-frame timer.
 */
void StartOpeningFadeOut(struct Task *task)
{
    ((s32 (*)(s32))StartScreenFadeFromNormal)(-2);
    task->work.openingFade.frame = OPENING_FADE_FRAMES;
}

/* Advances the palette fade each frame, sends the palette and ends the step after 16 frames. */
void UpdateOpeningFadeOut(struct Task *task)
{
    s32 frame;

    ApplyPaletteFades();
    RequestPaletteUpdate();
    frame = task->work.openingFade.frame - 1;
    task->work.openingFade.frame = frame;
    if ((frame << 16) == 0)
    {
        ClearTaskUpdateFunction(CURRENT_TASK);
    }
}

/*
 * Sets the starting scale (0x200, normal size) and the slow zoom speed (-1 per frame) of the
 * opening's full-screen picture.
 */
void InitOpeningPictureZoom(struct Task *task)
{
    task->work.openingZoom.scale = OPENING_PICTURE_NORMAL_SCALE;
    task->work.openingZoom.scaleStep = OPENING_ZOOM_STEP_SLOW;
}

/*
 * Zooms into the background 2 picture around the screen centre; when its timer ends, starts the
 * fade-out and zooms 16 times faster.
 */
void UpdateOpeningPictureZoom(struct Task *task)
{
    struct BgAffineSource affine;
    s32 sum;
    s32 count;

    sum = task->work.openingZoom.scale + task->work.openingZoom.scaleStep;
    task->work.openingZoom.scale = sum;

    affine.textureX = OPENING_PICTURE_CENTER_X;
    affine.textureY = OPENING_PICTURE_CENTER_Y;
    affine.screenX = SCREEN_CENTER_X;
    affine.screenY = SCREEN_CENTER_Y;
    affine.scaleX = sum / 2;
    affine.scaleY = sum / 2;
    affine.rotation = 0;

    BgAffineSet(&affine, &gBg2Affine, 1);

    count = task->work.openingZoom.timer - 1;
    task->work.openingZoom.timer = count;
    if ((u16)count == 0)
    {
        CreateTask(&gOpeningFadeOutScript, 0);
        task->work.openingZoom.scaleStep = OPENING_ZOOM_STEP_FAST;
    }
}

/* Selects the darken effect at full strength so that the opening picture starts black. */
void StartOpeningFadeIn(struct Task *task)
{
    task->work.openingFade.frame = OPENING_FADE_FRAMES;
    *(u8 *)&gBlendCnt |= BLEND_EFFECT_DARKEN;
    gBlendBrightness = BLEND_BRIGHTNESS_MAX;
}

/*
 * Lowers the darken effect by one step every four frames until the picture is fully visible, then
 * ends the step.
 */
void UpdateOpeningFadeIn(struct Task *task)
{
    u16 *brightness = &gBlendBrightness;
    u16 frame;

    frame = task->work.openingFade.frame;
    *brightness = frame;
    if (!(gFrameCounter & 3))
    {
        task->work.openingFade.frame = frame - 1;
    }
    if ((s32)(s16)task->work.openingFade.frame < 0)
    {
        ClearTaskUpdateFunction(CURRENT_TASK);
    }
}

/* Empty function with no known caller. */
void Unused_OpeningTextScene(void)
{
}

/* Waits for the timer to reach 0, then starts the opening music and ends the step. */
void PlayOpeningMusicAfterDelay(struct Task *task)
{
    if ((s16)task->work.openingMusic.timer != 0)
    {
        task->work.openingMusic.timer = task->work.openingMusic.timer - 1;
        return;
    }
    PlayMusic(OPENING_MUSIC_ID);
    ClearTaskUpdateFunction(CURRENT_TASK);
}

/*
 * Sets up transparency, a 25-frame timer and a double-size starting scale for a letter sprite that
 * shrinks away.
 */
void InitShrinkingLetter(struct Task *task)
{
    gBlendCnt.effect = 1;
    gBlendCnt.firstTargetBg0 = 0;
    gBlendCnt.firstTargetBg1 = 0;
    gBlendCnt.firstTargetBg2 = 0;
    gBlendCnt.firstTargetBg3 = 0;
    gBlendCnt.firstTargetSprites = 0;

    gBlendCnt.secondTargetBg0 = 1;
    gBlendCnt.secondTargetBg1 = 1;
    gBlendCnt.secondTargetBg2 = 1;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendCnt.secondTargetSprites = 0;

    gBlendWeightA = BLEND_WEIGHT_FULL;
    gBlendWeightB = 0;
    task->work.shrinkingLetter.timer = SHRINKING_LETTER_FRAMES;
    task->work.shrinkingLetter.scale = SHRINKING_LETTER_INITIAL_SCALE;
}

/*
 * Draws a letter sprite that shrinks towards the screen centre and fades out during its last 16
 * frames.
 */
void UpdateShrinkingLetter(struct Task *task)
{
    s32 matrixCos;
    s32 matrixMinusSin;
    s32 matrixSin;
    u32 nextLife;
    u16 life;
    s32 x;
    s32 y;

    matrixCos = (s32)(s16)(((s32)((s32)(GetCos(0) << 0x10) >> 0xE)) / task->work.shrinkingLetter.scale);
    matrixMinusSin =
        (s32)(s16)(((s32)(0 - ((s32)((s32)(GetSin(0) << 0x10) >> 0xE)))) / task->work.shrinkingLetter.scale);
    matrixSin = (s32)(s16)(((s32)((s32)(GetSin(0) << 0x10) >> 0xE)) / task->work.shrinkingLetter.scale);
    ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(
        0, matrixCos, matrixMinusSin, matrixSin,
        (s32)(s16)(((s32)((s32)(GetCos(0) << 0x10) >> 0xE)) / task->work.shrinkingLetter.scale));

    x = (s32)(task->work.shrinkingLetter.x * task->work.shrinkingLetter.scale) >> 8;
    y = (s32)(task->work.shrinkingLetter.y * task->work.shrinkingLetter.scale) >> 8;
    DrawSprite((x + OAM_X_ORIGIN) & OAM_X_MASK, (y + OAM_Y_ORIGIN) & OAM_Y_MASK,
               (s32)task->work.shrinkingLetter.sprite, task->work.shrinkingLetter.tile);

    life = task->work.shrinkingLetter.timer;
    if ((s32)(s16)task->work.shrinkingLetter.timer <= SHRINKING_LETTER_FADE_LAST_FRAME)
    {
        gBlendWeightA = life;
        gBlendWeightB = BLEND_WEIGHT_FULL - life;
    }
    task->work.shrinkingLetter.scale =
        (s32)(task->work.shrinkingLetter.scale - SHRINKING_LETTER_SCALE_DECREMENT);
    nextLife = task->work.shrinkingLetter.timer - 1;
    task->work.shrinkingLetter.timer = nextLife;
    if ((s32)(nextLife << 0x10) < 0)
    {
        ClearTaskUpdateFunction(CURRENT_TASK);
    }
}

/*
 * Creates a shrinking letter sprite; parameters are x and y from the screen centre and the tile
 * and palette value.
 */
void CreateShrinkingLetter(s32 x, s32 y, s32 tile)
{
    struct Task *task;

    task = CreateTask(&gShrinkingLetterScript, 0);
    task->work.shrinkingLetter.x = x;
    task->work.shrinkingLetter.y = y;
    task->work.shrinkingLetter.sprite = &gShrinkingLetterSprite;
    task->work.shrinkingLetter.tile = tile;
}

/* Sets the timer for the appearing step of a letter of the final opening text. */
void InitFlyingLetter(struct Task *task)
{
    task->work.flyingLetter.timer = FLYING_LETTER_APPEAR_FRAMES - 1;
}

/* Draws a letter that widens from a thin line to its normal width over 8 frames. */
void UpdateFlyingLetterAppear(struct Task *task)
{
    s32 matrixScaleX;
    s32 matrixMinusSkew;
    s32 matrixSkew;
    s32 matrixScaleY;
    s32 x;
    s32 y;
    s32 timer;

    matrixScaleX =
        (s16)((GetCos(0) * 4) / ((FLYING_LETTER_APPEAR_FRAMES - task->work.flyingLetter.timer) << 5));
    matrixMinusSkew = -(GetSin(0) * 4) / 256;
    matrixSkew =
        (s16)((GetSin(0) * 4) / ((FLYING_LETTER_APPEAR_FRAMES - task->work.flyingLetter.timer) << 5));
    matrixScaleY = GetCos(0) / 64;
    ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(0, matrixScaleX, matrixMinusSkew, matrixSkew,
                                                                 matrixScaleY);
    x = task->work.flyingLetter.x + SCREEN_CENTER_X;
    y = task->work.flyingLetter.y + SCREEN_CENTER_Y;
    DrawSprite((s16)x, (s16)y, (s32)task->work.flyingLetter.sprite, task->work.flyingLetter.tile);
    timer = (u16)task->work.flyingLetter.timer - 1;
    task->work.flyingLetter.timer = timer;
    if ((s32)(timer << 16) < 0)
    {
        task->work.flyingLetter.timer = 0xF;
        ClearTaskUpdateFunction(CURRENT_TASK);
    }
}

/*
 * Draws a letter pulled towards the screen centre following a table, then computes its flight
 * speed from its angle.
 */
void UpdateFlyingLetterGather(struct Task *task)
{
    s32 timer;
    s32 y;
    s32 x;
    s16 scale;
    s32 scaledX;
    s32 scaledY;

    scale = gLetterGatherScales[task->work.flyingLetter.timer];
    scaledX = scale * task->work.flyingLetter.x;
    if (scaledX < 0)
    {
        scaledX += FIXED_POINT_DIVISION_BIAS;
    }
    x = scaledX >> 8;
    scaledY = scale * task->work.flyingLetter.y;
    if (scaledY < 0)
    {
        scaledY += FIXED_POINT_DIVISION_BIAS;
    }
    y = scaledY >> 8;
    DrawSprite((s16)(x + SCREEN_CENTER_X), (s16)(y + SCREEN_CENTER_Y), (s32)task->work.flyingLetter.sprite,
               task->work.flyingLetter.tile);
    timer = (u16)task->work.flyingLetter.timer - 1;
    task->work.flyingLetter.timer = timer;
    if ((s32)(timer << 0x10) < 0)
    {
        task->work.flyingLetter.x = (s32)(x << 8);
        task->work.flyingLetter.y = (s32)(y << 8);
        task->work.flyingLetter.velocityX = (s32)((s32)(GetCos(task->work.flyingLetter.angle) * 3) >> 5);
        task->work.flyingLetter.velocityY = (s32)((s32)(GetSin(task->work.flyingLetter.angle) * 3) >> 5);
        task->work.flyingLetter.timer = FLYING_LETTER_SCATTER_FRAMES;
        ClearTaskUpdateFunction(CURRENT_TASK);
    }
}

/* Moves and draws a letter flying away at its own speed until its timer ends. */
void UpdateFlyingLetterScatter(struct Task *task)
{
    s32 x;
    s32 y;
    s32 screenX;
    s32 screenY;
    u32 timer;

    x = task->work.flyingLetter.x + task->work.flyingLetter.velocityX;
    task->work.flyingLetter.x = x;
    y = task->work.flyingLetter.y + task->work.flyingLetter.velocityY;
    task->work.flyingLetter.y = y;
    screenX = x >> 8;
    screenY = y >> 8;
    DrawSprite((screenX + OAM_X_ORIGIN) & OAM_X_MASK, (screenY + OAM_Y_ORIGIN) & OAM_Y_MASK,
               (s32)task->work.flyingLetter.sprite, task->work.flyingLetter.tile);
    timer = *(u16 *)&task->work.flyingLetter.timer - 1;
    task->work.flyingLetter.timer = timer;
    if ((s32)(timer << 0x10) < 0)
    {
        ClearTaskUpdateFunction(CURRENT_TASK);
    }
}

/*
 * Creates a letter that appears, gathers and flies off; parameters are x and y from the centre,
 * tile and palette value, and flight angle in degrees.
 */
void CreateFlyingLetter(s32 x, s32 y, s32 tile, s32 angle)
{
    struct Task *task;

    task = CreateTask(&gFlyingLetterScript, 0);
    task->work.flyingLetter.x = x;
    task->work.flyingLetter.y = y;
    task->work.flyingLetter.sprite = &gFlyingLetterSprite;
    task->work.flyingLetter.tile = tile;
    task->work.flyingLetter.angle = angle;
}

/*
 * Creates the 11 letters of the final opening text, in a row of seven and a row of four (the
 * pattern fits ADVANCE / WARS), each with its flight angle.
 */
void CreateFlyingLetters(void)
{
    CreateFlyingLetter(FLYING_LETTER_ROW1_START_X, FLYING_LETTER_ROW1_Y, 0x292, -0xA9);
    CreateFlyingLetter(FLYING_LETTER_ROW1_START_X + FLYING_LETTER_SPACING, FLYING_LETTER_ROW1_Y, 0x2A2,
                       -0xA4);
    CreateFlyingLetter(FLYING_LETTER_ROW1_START_X + 2 * FLYING_LETTER_SPACING, FLYING_LETTER_ROW1_Y, 0x2B2,
                       -0x99);
    CreateFlyingLetter(FLYING_LETTER_ROW1_START_X + 3 * FLYING_LETTER_SPACING, FLYING_LETTER_ROW1_Y, 0x292,
                       -0x6F);
    CreateFlyingLetter(FLYING_LETTER_ROW1_START_X + 4 * FLYING_LETTER_SPACING, FLYING_LETTER_ROW1_Y, 0x2D2,
                       -0x27);
    CreateFlyingLetter(FLYING_LETTER_ROW1_START_X + 5 * FLYING_LETTER_SPACING, FLYING_LETTER_ROW1_Y, 0x2E2,
                       -0x13);
    CreateFlyingLetter(FLYING_LETTER_ROW1_START_X + 6 * FLYING_LETTER_SPACING, FLYING_LETTER_ROW1_Y, 0x2F2,
                       -0xC);
    CreateFlyingLetter(FLYING_LETTER_ROW2_START_X, FLYING_LETTER_ROW2_Y, 0x302, 0x9D);
    CreateFlyingLetter(FLYING_LETTER_ROW2_START_X + FLYING_LETTER_SPACING, FLYING_LETTER_ROW2_Y, 0x292, 0x80);
    CreateFlyingLetter(FLYING_LETTER_ROW2_START_X + 2 * FLYING_LETTER_SPACING, FLYING_LETTER_ROW2_Y, 0x312,
                       0x33);
    CreateFlyingLetter(FLYING_LETTER_ROW2_START_X + 3 * FLYING_LETTER_SPACING, FLYING_LETTER_ROW2_Y, 0x322,
                       0x16);
}

/*
 * Draws a 64x32 sprite that accelerates sideways and moves down one pixel per frame while its
 * timer runs, following the background 0 scroll; nothing seen here creates it.
 */
void UpdateOpeningFallingSprite(struct Task *task)
{
    s32 velocity;

    if (task->work.acceleratingSprite.timer != 0)
    {
        *(u16 *)&task->work.acceleratingSprite.timer =
            (u16)(*(u16 *)&task->work.acceleratingSprite.timer - 1);
        velocity = task->work.acceleratingSprite.velocity + task->work.acceleratingSprite.acceleration;
        task->work.acceleratingSprite.velocity = velocity;
        task->work.acceleratingSprite.x = task->work.acceleratingSprite.x + velocity;
        task->work.acceleratingSprite.y = task->work.acceleratingSprite.y + 1;
    }
    DrawSprite((task->work.acceleratingSprite.x + OAM_X_BASE) & OAM_X_MASK,
               (task->work.acceleratingSprite.y - gBg0ScrollY + OAM_Y_BASE) & OAM_Y_MASK,
               (s32)&gOpeningFallingSpriteShape, task->work.acceleratingSprite.tile);
}

/*
 * Sets up half-and-half transparency and resets the timer for a group of three translucent
 * sprites.
 */
void InitOpeningTranslucentSprites(struct Task *task)
{
    gBlendCnt.effect = 1;
    gBlendCnt.firstTargetBg0 = 0;
    gBlendCnt.firstTargetBg1 = 0;
    gBlendCnt.firstTargetBg2 = 0;
    gBlendCnt.firstTargetBg3 = 0;
    gBlendCnt.firstTargetSprites = 0;

    gBlendCnt.secondTargetBg0 = 1;
    gBlendCnt.secondTargetBg1 = 1;
    gBlendCnt.secondTargetBg2 = 1;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendCnt.secondTargetSprites = 0;

    gBlendWeightA = BLEND_WEIGHT_HALF;
    gBlendWeightB = BLEND_WEIGHT_HALF;
    task->work.translucentSprites.timer = 0;
}

/*
 * Draws three translucent 64x32 sprites that drift diagonally by up to 6 pixels, following the
 * background 0 scroll.
 */
void UpdateOpeningTranslucentSprites(struct Task *task)
{
    s32 drift;
    u16 x;

    drift = task->work.translucentSprites.timer++ >> 2;
    if (drift > TRANSLUCENT_SPRITE_MAX_DRIFT)
        drift = TRANSLUCENT_SPRITE_MAX_DRIFT;
    x = (drift + TRANSLUCENT_SPRITE_X) & OAM_X_MASK;
    DrawSprite(x,
               (task->work.translucentSprites.y[0] - *(vu16 *)&gBg0ScrollY + drift + OAM_Y_BASE) & OAM_Y_MASK,
               (s32)gOpeningTranslucentSpriteShape, task->work.translucentSprites.tileAndPalette[0] + 0x4000);
    DrawSprite((drift + TRANSLUCENT_SPRITE_X_MIDDLE) & OAM_X_MASK,
               (task->work.translucentSprites.y[1] - *(vu16 *)&gBg0ScrollY + drift + OAM_Y_BASE) & OAM_Y_MASK,
               (s32)gOpeningTranslucentSpriteShape, task->work.translucentSprites.tileAndPalette[1] + 0x4000);
    DrawSprite(x,
               (task->work.translucentSprites.y[2] - *(vu16 *)&gBg0ScrollY + drift + OAM_Y_BASE) & OAM_Y_MASK,
               (s32)gOpeningTranslucentSpriteShape, task->work.translucentSprites.tileAndPalette[2] + 0x4000);
}

/*
 * Sets up the opening text scene: loads the letter sprites and the opening picture into VRAM,
 * selects the bitmap display mode, and starts the fade-in task, the music task and the zoom task
 * whose timer is counted from the duration of the scene.
 */
void InitOpeningTextScene(struct Task *task)
{
    u32 pictureBuffer = OPENING_PICTURE_BUFFER;
    u8 sceneIndex;
    s32 delay;
    struct Task *subTask;
    u16 zero;
    volatile u32 *dma;

    sceneIndex = gOpeningSceneIndex++;
    task->work.openingTextScene.duration = GetOpeningSceneDuration(sceneIndex);
    ResetWindowRegisters();
    ResetBlendRegisters();
    ResetBgAffine();

    /* The picture is a 240x160 bitmap, sprites use linear tile numbering. */
    gDispCnt.videoMode = OPENING_VIDEO_MODE;
    gDispCnt.bitmapFrame = 0;
    gDispCnt.showSprites = 1;
    gDispCnt.showBg2 = 1;
    gDispCnt.showBg3 = 1;
    gDispCnt.linearSpriteTiles = 1;
    gDispCnt.forcedBlank = 0;

    RLUnCompVram(&gOpeningSpriteTiles, OPENING_SPRITE_TILES_VRAM);
    LoadPalette(&gOpeningSpritePalettes, OPENING_SPRITE_PALETTE_OFFSET, OPENING_SPRITE_PALETTE_COUNT);
    LZ77UnCompWram(&gOpeningPictureTop, pictureBuffer);
    dma = (volatile u32 *)DMA3_BASE;
    zero = 0;
    dma[0] = pictureBuffer;
    dma[1] = OPENING_PICTURE_TOP_VRAM;
    dma[2] = OPENING_PICTURE_DMA_CONTROL;
    dma[2];
    LZ77UnCompWram(&gOpeningPictureBottom, pictureBuffer);
    dma[0] = pictureBuffer;
    dma[1] = OPENING_PICTURE_BOTTOM_VRAM;
    dma[2] = OPENING_PICTURE_DMA_CONTROL;
    dma[2];
    LoadPalette(&gOpeningPicturePalette, 0, OPENING_PICTURE_PALETTE_COUNT);

    /* Every background and the sprites can be darkened by the fade-in. */
    gBlendCnt.firstTargetBg0 = 1;
    gBlendCnt.firstTargetBg1 = 1;
    gBlendCnt.firstTargetBg2 = 1;
    gBlendCnt.firstTargetBg3 = 1;
    gBlendCnt.firstTargetSprites = 1;

    CreateTask(&gOpeningFadeInScript, 0);
    subTask = CreateTask(&gOpeningDelayedMusicScript, zero);
    delay = task->work.openingTextScene.duration - OPENING_MUSIC_FRAMES_BEFORE_END;
    subTask->work.openingMusic.timer = delay;
    subTask = CreateTask(&gOpeningPictureZoomScript, zero);
    delay = task->work.openingTextScene.duration - OPENING_FINAL_ZOOM_FRAMES_BEFORE_END;
    subTask->work.openingZoom.timer = delay;
    gBg0ScrollY = zero;
    task->work.openingTextScene.frame = zero;
}

/*
 * Runs the opening text scene frame by frame: creates the shrinking letters of the title at
 * fixed frames ("AD", then "VANCE", then "WARS"), scrolls the background and stops the other
 * tasks of the scene when the scene time is over.
 */
void UpdateOpeningTextScene(struct Task *task)
{
    s16 frame;
    u32 remaining;

    frame = task->work.openingTextScene.frame;
    switch (frame)
    {
    case FRAME_FIRST_GROUP:
        /* A D */
        CreateShrinkingLetter(-LETTER_HALF_SPACING, 0, LETTER_TILE(LETTER_A));
        CreateShrinkingLetter(LETTER_HALF_SPACING, 0, LETTER_TILE(LETTER_D));
        break;
    case FRAME_SECOND_GROUP:
        /* V A N C E */
        CreateShrinkingLetter(-2 * LETTER_SPACING, 0, LETTER_TILE(LETTER_V));
        CreateShrinkingLetter(-LETTER_SPACING, 0, LETTER_TILE(LETTER_A));
        CreateShrinkingLetter(0, 0, LETTER_TILE(LETTER_N));
        CreateShrinkingLetter(LETTER_SPACING, 0, LETTER_TILE(LETTER_C));
        CreateShrinkingLetter(2 * LETTER_SPACING, 0, LETTER_TILE(LETTER_E));
        break;
    case FRAME_THIRD_GROUP:
        /* W A R S */
        CreateShrinkingLetter(-3 * LETTER_HALF_SPACING, 0, LETTER_TILE(LETTER_W));
        CreateShrinkingLetter(-LETTER_HALF_SPACING, 0, LETTER_TILE(LETTER_A));
        CreateShrinkingLetter(LETTER_HALF_SPACING, 0, LETTER_TILE(LETTER_R));
        CreateShrinkingLetter(3 * LETTER_HALF_SPACING, 0, LETTER_TILE(LETTER_S));
        break;
    case FRAME_FLYING_GROUP:
        CreateFlyingLetters();
        break;
    }
    /* The background scroll speeds up late in the scene. */
    if ((s32)task->work.openingTextScene.frame > FRAME_SCROLL_ACCELERATE)
    {
        gBg0ScrollY += 5;
    }
    gBg0ScrollY += 1;
    task->work.openingTextScene.frame = (s16)((u16)task->work.openingTextScene.frame + 1);
    remaining = task->work.openingTextScene.duration - 1;
    task->work.openingTextScene.duration = remaining;
    if ((remaining << 16) == 0)
    {
        EndTaskByScript(&gOpeningPictureZoomScript);
        ClearTaskUpdateFunctionsByScript(&gOpeningFallingSpriteScript);
        EndTaskByScript(&gOpeningTranslucentSpritesScript);
    }
    if ((s32)(s16)task->work.openingTextScene.duration < 0)
    {
        ClearTaskUpdateFunction(CURRENT_TASK);
    }
}
