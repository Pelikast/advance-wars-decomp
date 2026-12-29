/*
 * Meteor Strike CO Power effect: the falling meteor, its shadow, the palette flashes and the
 * animation that moves the meteor to its impact point.
 */

#include "system.h"
#include "co.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "versus.h"
#include "title.h"
#include "lib.h"

enum
{
    METEOR_RED_FLASH_STEPS = 8,
    METEOR_WHITE_FLASH_STEPS = 32,
    METEOR_FALL_FRAMES = 51,
    METEOR_INITIAL_SCALE = 0x200,
    METEOR_SCALE_STEP = 5
};

/* Fields of the work area of a meteor task, accessed through the generic task work union. */
#define METEOR_WORK_WORD(task, index) ((task)->work.words[index])
#define METEOR_WORK_S16(task, index)  ((task)->work.halfwords[index])
#define METEOR_WORK_U16(task, index)  (((u16 *)(task)->work.halfwords)[index])

#define METEOR_PARENT(task)      ((struct Task *)METEOR_WORK_WORD(task, 1))
#define METEOR_START_X(task)     METEOR_WORK_WORD(task, 2)
#define METEOR_START_Y(task)     METEOR_WORK_WORD(task, 3)
#define METEOR_TARGET_X(task)    METEOR_WORK_WORD(task, 4)
#define METEOR_TARGET_Y(task)    METEOR_WORK_WORD(task, 5)
#define METEOR_CURRENT_X(task)   METEOR_WORK_WORD(task, 6)
#define METEOR_CURRENT_Y(task)   METEOR_WORK_WORD(task, 7)
#define METEOR_VELOCITY_X(task)  METEOR_WORK_WORD(task, 8)
#define METEOR_VELOCITY_Y(task)  METEOR_WORK_WORD(task, 9)
#define METEOR_FLASH_STEPS(task) METEOR_WORK_U16(task, 20)
#define METEOR_SCALE(task)       METEOR_WORK_U16(task, 24)
#define METEOR_FRAMES(task)      METEOR_WORK_S16(task, 25)
#define METEOR_FRAMES_U16(task)  METEOR_WORK_U16(task, 25)
#define METEOR_NEXT_PHASE(task)  METEOR_WORK_U16(task, 26)
#define METEOR_SCROLL_X(task)    METEOR_WORK_U16(task, 27)
#define METEOR_SCROLL_Y(task)    METEOR_WORK_U16(task, 28)

extern u16 gMeteorPalette[];
extern u8 gMeteorShadowSprite;
extern u8 gMeteorTiles[];

/*
 * Sets up transparency over the four backgrounds for the shadow of the falling meteor, invisible
 * at first (weights 0 and 16).
 */
void InitMeteorShadowBlend(void)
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

    gBlendWeightA = 0;
    gBlendWeightB = 0x10;
}

/*
 * Draws the see-through black copy of the falling meteor on the map, slightly offset from the
 * point of impact.
 */
void DrawMeteorShadow(void)
{
    DrawSprite((gMeteorTargetX + 0x206) & 0x1FF, (gMeteorTargetY + 0x104) & 0xFF, &gMeteorShadowSprite,
               0x1000);
}

/*
 * During the last frames of the fall, makes the meteor's shadow darker as the impact gets closer
 * and asks for it to be drawn.
 */
void UpdateMeteorShadow(struct Task *task)
{
    s32 frames;
    s32 quarter;

    frames = METEOR_FRAMES(METEOR_PARENT(task));
    if (frames < 0)
    {
        frames += 3;
    }
    quarter = frames >> 2;
    if (quarter <= 4)
    {
        gBlendWeightA = 4 - quarter;
        gBlendWeightB = quarter + 0xC;
        QueueDrawCallback((s32)((u8 *)&DrawMeteorShadow + 1), 0x7F);
    }
}

/*
 * Adds the fade step of each fading palette to the red level only, leaving green and blue as they
 * are, and sends the palettes.
 */
void UpdateRedPaletteFades(void)
{
    s32 i;
    s32 j;
    s16 red;
    s16 green;
    s16 blue;

    for (i = 0x1F; i >= 0; i--)
    {
        if (gPaletteFadeSteps[i] != 0)
        {
            for (j = 0xF; j >= 0; j--)
            {
                /* levels are signed and stored with 0x20 added; the flat index is needed to match */
                gPaletteFadeColors[0][(i * 16 + j) * 3] += gPaletteFadeSteps[i];
                red = (s8)gPaletteFadeColors[0][(i * 16 + j) * 3] - 0x20;
                if (red > 0x1F)
                    red = 0x1F;
                if (red < 0)
                    red = 0;
                green = (s8)gPaletteFadeColors[0][(i * 16 + j) * 3 + 1] - 0x20;
                blue = (s8)gPaletteFadeColors[0][(i * 16 + j) * 3 + 2] - 0x20;
                gPaletteBuffer[i * 16 + j] = (blue << 10) + (green << 5) + red;
            }
        }
    }
    RequestPaletteUpdate();
}

/* Starts the palette fade of the meteor's impact with step 1 and sets 8 steps for its red phase. */
void StartMeteorFlash(struct Task *task)
{
    StartAllPaletteFadesFromNormal(1);
    METEOR_FLASH_STEPS(task) = METEOR_RED_FLASH_STEPS;
}

/*
 * Makes the screen redder every other frame for 8 steps, then prepares the 32 steps of the white
 * phase.
 */
void UpdateMeteorRedFlash(struct Task *task)
{
    s32 steps;

    if (!(gFrameCounter & 1))
    {
        UpdateRedPaletteFades();
        steps = METEOR_FLASH_STEPS(task) - 1;
        METEOR_FLASH_STEPS(task) = steps;
        if ((steps << 16) == 0)
        {
            METEOR_FLASH_STEPS(task) = METEOR_WHITE_FLASH_STEPS;
            ClearTaskUpdateFunction(gCurrentTask);
        }
    }
}

/* Continues the palette fade towards white every other frame for 32 steps, then ends. */
void UpdateMeteorWhiteFlash(struct Task *task)
{
    u32 steps;

    if (!(gFrameCounter & 1))
    {
        ApplyPaletteFades();
        RequestPaletteUpdate();
        steps = METEOR_FLASH_STEPS(task) - 1;
        METEOR_FLASH_STEPS(task) = steps;
        if ((steps << 16) == 0)
        {
            ClearTaskUpdateFunction(gCurrentTask);
        }
    }
}

/*
 * Loads the graphics of the falling object, very likely the meteor of Sturm's CO Power, computes
 * its path to screen point (x, y) over 51 frames, starts its shadow and saves the map scroll
 * position.
 */
void InitMeteorFall(struct Task *task, s32 x, s32 y)
{
    u8 *base;
    s16 *p;
    s32 count;
    s32 zero;
    s32 startX;
    s32 startY;
    u16 scrollX;
    u16 scrollY;

    QueueCopy(&gMeteorTiles, 0x060129A0, 0x800);
    LoadPalette(&gMeteorPalette, 0x260, 0x20);
    base = (u8 *)gPaletteBuffer;
    zero = 0;
    count = 0xF;
    p = (s16 *)(base + 0x29E);
    do
    {
        *p = zero;
        p -= 1;
        count -= 1;
    } while (count >= 0);
    task->work.meteor.targetX = x << 12;
    task->work.meteor.targetY = y << 12;
    task->work.meteor.startX = (0xF0 - x) << 12;
    task->work.meteor.startY = (y - 0x80) << 12;
    task->work.meteor.unk4C = 0x200;
    task->work.meteor.frameCount = 51;
    startX = task->work.meteor.startX;
    task->work.meteor.x = startX;
    startY = task->work.meteor.startY;
    task->work.meteor.y = startY;
    task->work.meteor.speedX = (task->work.meteor.targetX - startX) / task->work.meteor.frameCount;
    task->work.meteor.speedY = (task->work.meteor.targetY - startY) / task->work.meteor.frameCount;
    CreateTask(&gMeteorShadowTaskScript, 0)->work.words[1] = (s32)task;
    scrollX = gMap->scrollX;
    task->work.meteor.savedScrollX = scrollX;
    scrollY = gMap->scrollY;
    task->work.meteor.savedScrollY = scrollY;
}

/*
 * Moves the meteor towards the point of impact while shrinking it from double to normal size,
 * draws it, and ends when it lands.
 */
void UpdateMeteorFall(struct Task *task)
{
    s32 m00, m01, m10, m11;
    s32 screenY, frames;

    METEOR_CURRENT_X(task) += METEOR_VELOCITY_X(task);
    METEOR_CURRENT_Y(task) += METEOR_VELOCITY_Y(task);
    METEOR_SCALE(task) -= METEOR_SCALE_STEP;
    m00 = (s16)(GetCos(0) * 4 / (s16)METEOR_SCALE(task));
    m01 = (s16)(-(GetSin(0) * 4) / (s16)METEOR_SCALE(task));
    m10 = (s16)(GetSin(0) * 4 / (s16)METEOR_SCALE(task));
    m11 = (s16)(GetCos(0) * 4 / (s16)METEOR_SCALE(task));
    ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(0, m00, m01, m10, m11);
    screenY = METEOR_CURRENT_Y(task) >> 12;
    if (screenY > -0x40)
    {
        DrawSprite((((METEOR_CURRENT_X(task) >> 12) + 0x200) & 0x1FF), ((screenY + 0x100) & 0xFF),
                   (s32 *)&gMapImpactSprite, 0);
    }
    gMeteorTargetX = (u16)(METEOR_TARGET_X(task) >> 12);
    gMeteorTargetY = (u16)(METEOR_TARGET_Y(task) >> 12);
    frames = METEOR_FRAMES_U16(task) - 1;
    METEOR_FRAMES_U16(task) = frames;
    if ((s32)(frames << 16) < 0)
    {
        METEOR_FRAMES_U16(task) = 0;
        METEOR_NEXT_PHASE(task) = 0x30;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}
