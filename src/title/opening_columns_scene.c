/*
 * Opening scene with turning columns: each 16-pixel slice of the screen flips around its vertical
 * axis, its palette darkens with the column index, and a countdown ends the effect.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "title.h"

#define COLUMN_COUNT                 15
#define COLUMN_WIDTH                 16
#define COLUMN_ANGLE_MAX             90
#define COLUMN_ANGLE_PALETTE_STEP    16
#define COLUMN_MAX_FRONT_FACE_ANGLE  44
#define COLUMN_TILE_STRIDE           40
#define COLUMN_TILE_PALETTE_DIVISOR  3
#define COLUMN_TURNED_TILE           0x258
#define COLUMN_EDGE_PALETTE_BITS     0xF000
#define COLUMN_PALETTE_SIZE          16
#define COLUMN_PALETTE_START         16
#define COLUMN_BASE_PALETTE_OFFSET   0x100
#define COLUMN_RGB5_MAX              31
#define COLUMN_RGB5_GREEN_SHIFT      5
#define COLUMN_RGB5_BLUE_SHIFT       10
#define COLUMN_SCENE_POSITION_START  0x100
#define COLUMN_CENTER_X_START        100
#define COLUMN_DELAY_STEP            4
#define COLUMN_VRAM_FILL_PATTERN     0x1111
#define COLUMN_DMA3_REGISTERS        0x040000D4
#define COLUMN_VRAM_FILL_DESTINATION 0x06014B00
#define COLUMN_DMA_FILL_CONTROL      0x81000280
#define COLUMN_SPRITE_X_OFFSET       0x200
#define COLUMN_SPRITE_Y_OFFSET       0x100
#define COLUMN_SPRITE_X_MASK         0x1FF
#define COLUMN_SPRITE_Y_MASK         0xFF
#define COLUMN_COLLAPSE_X            0x40
#define COLUMN_COLLAPSE_Y            8
#define COLUMN_FIXED_POINT_ONE       256
#define COLUMN_SCALE_DIVISOR         64

extern u8 gFlatColumnSprite;
extern u8 gFlippingColumnScript;

/*
 * Computes the turning angle (0 to 90 degrees) of one 16-pixel-wide screen column from the scene
 * position and its own delay, and draws it with matching width, tiles and palette.
 */
void UpdateFlippingColumn(struct Task *task)
{
    s32 unclampedAngle, drawX, drawY, m00, m01, m10, m11;
    s32 collapseX, collapseY, turnedX, tiles;

    unclampedAngle = gOpeningScenePosition - task->work.flippingColumn.delay;
    task->work.flippingColumn.angle = unclampedAngle;
    if (unclampedAngle < 0)
    {
        task->work.flippingColumn.angle = 0;
    }
    if (task->work.flippingColumn.angle > COLUMN_ANGLE_MAX)
    {
        task->work.flippingColumn.angle = COLUMN_ANGLE_MAX;
    }
    collapseX = (GetCos(task->work.flippingColumn.angle) >> 8) - COLUMN_COLLAPSE_X;
    drawX = task->work.flippingColumn.x + collapseX;
    collapseY = (GetCos(task->work.flippingColumn.angle) >> 11) - COLUMN_COLLAPSE_Y;
    drawY = task->work.flippingColumn.y + collapseY;
    if (task->work.flippingColumn.angle == COLUMN_ANGLE_MAX)
    {
        turnedX = drawX + COLUMN_ANGLE_MAX;
        drawX = turnedX - unclampedAngle;
    }
    m00 = (s16)((GetCos(0) * 4) / (GetCos(task->work.flippingColumn.angle * 2) >> 6));
    m01 = -(GetSin(0) * 4) / COLUMN_FIXED_POINT_ONE;
    m10 = (s16)((GetSin(0) * 4) / (GetCos(task->work.flippingColumn.angle * 2) >> 6));
    m11 = GetCos(0) / COLUMN_SCALE_DIVISOR;
    ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(task->work.flippingColumn.transformIndex,
                                                                 m00, m01, m10, m11);
    tiles = task->work.flippingColumn.angle <= COLUMN_MAX_FRONT_FACE_ANGLE
                ? task->work.flippingColumn.tileBase
                : COLUMN_TURNED_TILE;
    tiles += (task->work.flippingColumn.angle <= COLUMN_MAX_FRONT_FACE_ANGLE
                  ? (task->work.flippingColumn.angle / COLUMN_TILE_PALETTE_DIVISOR) << 12
                  : COLUMN_EDGE_PALETTE_BITS);
    if (task->work.flippingColumn.angle == 0 || task->work.flippingColumn.angle == COLUMN_ANGLE_MAX)
    {
        DrawSprite((drawX + COLUMN_SPRITE_X_OFFSET) & COLUMN_SPRITE_X_MASK,
                   (drawY + COLUMN_SPRITE_Y_OFFSET) & COLUMN_SPRITE_Y_MASK, (s32)&gFlatColumnSprite, tiles);
    }
    else
    {
        DrawSprite((drawX + COLUMN_SPRITE_X_OFFSET) & COLUMN_SPRITE_X_MASK,
                   (drawY + COLUMN_SPRITE_Y_OFFSET) & COLUMN_SPRITE_Y_MASK, task->work.flippingColumn.sprite,
                   tiles);
    }
}

/*
 * Apparently unused: draws one column whose width and distance from a centre point follow
 * the scene position counter.
 */
void DrawStretchingColumn(struct Task *task)
{
    s32 drawX;
    s32 m00, m01, m10, m11;

    drawX = task->work.flippingColumn.x - task->work.flippingColumn.centerX;
    drawX *= gOpeningScenePosition;
    drawX >>= 8;
    drawX += task->work.flippingColumn.centerX;
    m00 = (s16)((GetCos(0) * 4) / ((gOpeningScenePosition * 9) >> 3));
    m01 = -(GetSin(0) * 4) / COLUMN_FIXED_POINT_ONE;
    m10 = (s16)((GetSin(0) * 4) / ((gOpeningScenePosition * 9) >> 3));
    m11 = GetCos(0) / COLUMN_SCALE_DIVISOR;
    ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(task->work.flippingColumn.transformIndex,
                                                                 m00, m01, m10, m11);
    DrawSprite((drawX + COLUMN_SPRITE_X_OFFSET) & COLUMN_SPRITE_X_MASK,
               (task->work.flippingColumn.y + COLUMN_SPRITE_Y_OFFSET) & COLUMN_SPRITE_Y_MASK,
               task->work.flippingColumn.sprite, task->work.flippingColumn.tileBase);
}

/*
 * Sets up the scene where the screen is cut into 15 turning columns: creates them and builds 15
 * palettes of varying shade.
 */
void InitFlippingColumnsScene(struct Task *task)
{
    u16 fillPattern;
    s32 i;
    s32 j;
    s32 delayStep;
    vu32 *dma;
    struct Task *columnTask;

    delayStep = 0;
    ResetWindowRegisters();
    ResetBlendRegisters();
    SetVCountHandler(0);
    task->work.flippingColumn.countdown = GetOpeningSceneDuration(gOpeningSceneIndex++);
    gOpeningScenePosition = COLUMN_SCENE_POSITION_START;
    *(u16 *)&fillPattern = COLUMN_VRAM_FILL_PATTERN;
    dma = (vu32 *)COLUMN_DMA3_REGISTERS;
    dma[0] = (u32)&fillPattern;
    dma[1] = COLUMN_VRAM_FILL_DESTINATION;
    dma[2] = COLUMN_DMA_FILL_CONTROL;
    dma[2];
    for (i = COLUMN_COUNT - 1; i >= 0; i--)
    {
        columnTask = CreateTask(&gFlippingColumnScript, 0);
        columnTask->work.flippingColumn.x = i * COLUMN_WIDTH;
        columnTask->work.flippingColumn.y = 0;
        columnTask->work.flippingColumn.angle = 0;
        columnTask->work.flippingColumn.tileBase = i * COLUMN_TILE_STRIDE;
        columnTask->work.flippingColumn.delay = delayStep++ * COLUMN_DELAY_STEP;
        columnTask->work.flippingColumn.transformIndex = i;
        columnTask->work.flippingColumn.sprite = gFlippingColumnSprites[i];
        columnTask->work.flippingColumn.centerX = COLUMN_CENTER_X_START;
    }
    for (i = 1; i <= COLUMN_COUNT; i++)
    {
        for (j = 0; j < COLUMN_PALETTE_SIZE; j++)
        {
            gPaletteBuffer[(i + COLUMN_PALETTE_START) * COLUMN_PALETTE_SIZE + j] =
                gPaletteBuffer[COLUMN_BASE_PALETTE_OFFSET + j];
        }
        gPaletteBuffer[(i + COLUMN_PALETTE_START) * COLUMN_PALETTE_SIZE + 1] =
            ((COLUMN_RGB5_MAX - i) << COLUMN_RGB5_BLUE_SHIFT)
            + ((COLUMN_RGB5_MAX - i) << COLUMN_RGB5_GREEN_SHIFT) + COLUMN_RGB5_MAX - i;
    }
    gPaletteBuffer[0x1F1] = 0x7F54;
    RequestPaletteUpdate();
}

/*
 * Advances the turning columns, lets Left and Right move the animation back or forward, and
 * removes the columns when time is up.
 */
void UpdateFlippingColumnsScene(struct Task *task)
{
    s32 column;
    s32 remainingFrames;

    if (gKeyState->held & KEY_LEFT)
    {
        gOpeningScenePosition += 4;
    }
    if (gKeyState->held & KEY_RIGHT)
    {
        gOpeningScenePosition -= 4;
    }
    gOpeningScenePosition -= 1;
    remainingFrames = task->work.flippingColumn.countdown - 1;
    task->work.flippingColumn.countdown = remainingFrames;
    if ((s32)(remainingFrames << 0x10) < 0)
    {
        column = COLUMN_COUNT - 1;
        do
        {
            EndTaskByScript(&gFlippingColumnScript);
            column -= 1;
        } while (column >= 0);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Draws a 16-pixel-wide column if it is active, with tiles, palette and shape chosen from
 * its turning angle.
 */
void DrawFlippingColumn(struct Task *task)
{
    s32 angle;
    u32 tiles;

    if (task->work.flippingColumn.isActive != 0)
    {
        angle = task->work.flippingColumn.angle;
        if (angle <= COLUMN_ANGLE_MAX - 1)
        {
            tiles = task->work.flippingColumn.tileBase + ((angle / COLUMN_ANGLE_PALETTE_STEP) << 12);
        }
        else
        {
            tiles = COLUMN_EDGE_PALETTE_BITS | COLUMN_TURNED_TILE;
        }
        if ((angle == 0) || (angle == COLUMN_ANGLE_MAX))
        {
            DrawSprite((task->work.flippingColumn.x + COLUMN_SPRITE_X_OFFSET) & COLUMN_SPRITE_X_MASK,
                       (task->work.flippingColumn.y + COLUMN_SPRITE_Y_OFFSET) & COLUMN_SPRITE_Y_MASK,
                       &gFlatColumnSprite, tiles);
        }
        else
        {
            DrawSprite((task->work.flippingColumn.x + COLUMN_SPRITE_X_OFFSET) & COLUMN_SPRITE_X_MASK,
                       (task->work.flippingColumn.y + COLUMN_SPRITE_Y_OFFSET) & COLUMN_SPRITE_Y_MASK,
                       task->work.flippingColumn.sprite, tiles);
        }
    }
}
