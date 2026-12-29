/*
 * Screen wipe transitions: loads the wipe tiles, draws the wipe columns on background 0, and
 * runs the tasks that cover and uncover the screen.
 */

#include "system.h"
#include "graphics.h"
#include "menu.h"
#include "editor.h"

#define SCREEN_TILE_WIDTH      32
#define SCREEN_TILE_HEIGHT     20
#define SCREEN_WIPE_COLUMNS    15
#define SCREEN_WIPE_MAX_STEP   6
#define SCREEN_WIPE_END_FRAME  21
#define SCREEN_WIPE_TILES_VRAM ((void *)0x06004E40)
#define SCREEN_WIPE_TILES_SIZE 0x380
#define SCREEN_WIPE_FIRST_TILE 0x272
#define SCREEN_WIPE_PALETTE    10
#define SCREEN_WIPE_HFLIP      0x0400
#define SCREEN_WIPE_ROW_BYTES  0x40
#define SCREEN_WIPE_BASE_ENTRY ((s32)(s16)((SCREEN_WIPE_PALETTE << 12) | SCREEN_WIPE_FIRST_TILE))

extern u8 gScreenWipeTiles[];

/*
 * Draws one 16-pixel-wide column of the screen wipe into the background tilemap. The step is
 * clamped to 0 to 6, and isMirrored swaps each pair of tiles and sets their horizontal flip.
 */
void DrawScreenWipeColumn(u8 column, u16 step, u16 isMirrored)
{
    s32 baseEntry;
    u32 pairEntry;
    u16 tileEntry;
    u16 flip;
    u16 tileStep;
    u8 row;
    void *tilemap;

    flip = isMirrored;
    baseEntry = SCREEN_WIPE_BASE_ENTRY;
    tileStep = step;
    if (((s32)((s16)step)) > SCREEN_WIPE_MAX_STEP - 1)
    {
        tileStep = SCREEN_WIPE_MAX_STEP;
    }
    if (((s32)(tileStep << 0x10)) < 0)
    {
        tileStep = 0;
    }
    tilemap = &gBg0TilemapBuffer[column * 2];
    tileEntry = ((((s32)(tileStep << 0x10)) >> 0xE) + baseEntry) + (flip << 0xA);
    row = 0;
    do
    {
        pairEntry = tileEntry + flip;
        *((s16 *)tilemap) = pairEntry;
        *((s16 *)((s8 *)tilemap + 2)) = (s16)(tileEntry - (flip - 1));
        *((s16 *)((s8 *)tilemap + SCREEN_WIPE_ROW_BYTES)) = (s16)(pairEntry + 2);
        *((s16 *)((s8 *)tilemap + SCREEN_WIPE_ROW_BYTES + 2)) = (s16)(((tileEntry + 1) - flip) + 2);
        tilemap = (s8 *)tilemap + SCREEN_WIPE_ROW_BYTES * 2;
        row += 1;
    } while (((u32)row) <= 9U);
}

/*
 * Loads the wipe tiles, clears both scroll registers and starts a screen wipe that covers the map
 * with every column empty.
 */
void InitScreenWipeOut(struct Task *task)
{
    u8 column;

    gBg0ScrollY = 0;
    gBg0ScrollX = 0;
    QueueCopy(gScreenWipeTiles, SCREEN_WIPE_TILES_VRAM, SCREEN_WIPE_TILES_SIZE);
    column = 0;
    do
    {
        DrawScreenWipeColumn(column, 0, 1);
        column += 1;
    } while ((u32)column <= (SCREEN_WIPE_COLUMNS - 1));
    task->work.screenWipe.counter = 0;
}

/*
 * Loads the wipe tiles and starts a screen wipe that uncovers the map, with every column full.
 */
void InitScreenWipeIn(struct Task *task)
{
    u8 column;

    QueueCopy(gScreenWipeTiles, SCREEN_WIPE_TILES_VRAM, SCREEN_WIPE_TILES_SIZE);
    column = 0;
    do
    {
        DrawScreenWipeColumn(column, SCREEN_WIPE_MAX_STEP, 0);
        column += 1;
    } while ((u32)column <= (SCREEN_WIPE_COLUMNS - 1));
    task->work.screenWipe.counter = 0;
}

/*
 * Advances the wipe that covers the map by one frame, drawing columns from the current count, and
 * stops the task when the count reaches the end.
 */
void UpdateScreenWipeOut(struct Task *task)
{
    u16 counter;
    u16 drawStep;
    u16 remainingStep;
    u8 column;

    remainingStep = task->work.screenWipe.counter;
    column = 0;
    if (column < (s16)task->work.screenWipe.counter)
    {
        do
        {
            drawStep = remainingStep;
            remainingStep = (u16)(((u32)((drawStep << 0x10) + 0xFFFF0000)) >> 0x10);
            ((s32 (*)(u8, s16, s32))DrawScreenWipeColumn)(column, (s16)drawStep, 1);
            column = (u8)(column + 1);
            if (column >= (s16)task->work.screenWipe.counter)
            {
                break;
            }
        } while ((u32)column <= (SCREEN_WIPE_COLUMNS - 1));
    }
    RequestBg0TilemapUpdate();
    counter = task->work.screenWipe.counter;
    if (counter == SCREEN_WIPE_END_FRAME)
    {
        task->updateFunction = NULL;
        return;
    }
    task->work.screenWipe.counter = counter + 1;
}

/*
 * Advances the wipe that uncovers the map by one frame, drawing columns from the current count,
 * and stops the task when the count reaches the end.
 */
void UpdateScreenWipeIn(struct Task *task)
{
    u16 counter;
    u16 drawStep;
    u16 remainingStep;
    u8 column;

    remainingStep = (u16)(SCREEN_WIPE_MAX_STEP - task->work.screenWipe.counter);
    column = 0;
    if (column <= (s16)task->work.screenWipe.counter)
    {
        do
        {
            drawStep = remainingStep;
            remainingStep = (u16)(((u32)((drawStep << 0x10) + 0x10000)) >> 0x10);
            ((s32 (*)(u8, s16, s32))DrawScreenWipeColumn)(column, (s16)drawStep, 0);
            column = (u8)(column + 1);
            if (column > (s16)task->work.screenWipe.counter)
            {
                break;
            }
        } while ((u32)column <= (SCREEN_WIPE_COLUMNS - 1));
    }
    RequestBg0TilemapUpdate();
    counter = task->work.screenWipe.counter;
    if (counter == SCREEN_WIPE_END_FRAME)
    {
        task->updateFunction = NULL;
        return;
    }
    task->work.screenWipe.counter = counter + 1;
}
