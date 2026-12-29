/*
 * Attack range opening animation: the cells of the selected unit's attack range move outward from
 * its destination, drawn as sprites while they move, then the range overlay is shown.
 */

#include "system.h"
#include "graphics.h"
#include "map.h"
#include "battle.h"
#include "editor.h"
#include "ai.h"

#define MAP_CELL_SIZE          16
#define RANGE_EXPAND_FRAMES    8
#define RANGE_EXPAND_STEP      2     /* pixels per frame: one cell in RANGE_EXPAND_FRAMES frames */
#define RANGE_EXPAND_LIST_SIZE 0x660 /* bytes: room for 204 cells */
#define RANGE_CELL_WORDS       4     /* s16 per cell: x, y, dx, dy, in pixels and pixels per frame */
#define MAX_DRAWN_RANGE_CELLS  16
#define MAX_OAM_SPRITES        128
#define OAM_SPRITE_SIZE        8     /* bytes per sprite in gOamBuffer */
#define OAM_Y_MASK             0xFF  /* y coordinate bits of OAM attribute 0 */
#define OAM_X_MASK             0x1FF /* x coordinate bits of OAM attribute 1 */

/* List of the moving range cells: RANGE_CELL_WORDS s16 each. */
extern s16 *gRangeExpandCells;

/* Base OAM attributes of a range cell sprite: attr0 (y), attr1 (x) and attr2 (tile). */
extern const u16 gRangeExpandSpriteAttributes[];

/*
 * Allocates the list of cells in the attack range. Each cell starts at the move destination and
 * moves one cell towards its own cell over the animation.
 */
void InitRangeExpandAnimation(void)
{
    s16 column;
    s16 row;

    gRangeExpandCells = (s16 *)AllocateMemory(RANGE_EXPAND_LIST_SIZE);
    gTasks[gCurrentTask].work.rangeExpand.cellCount = 0;
    gTasks[gCurrentTask].work.rangeExpand.frame = 0;
    for (column = 0; column < gMap->width; column++)
    {
        for (row = 0; row < gMap->height; row++)
        {
            if (gRangeMap[row][column] >= 0)
            {
                gRangeExpandCells[gTasks[gCurrentTask].work.rangeExpand.cellCount * RANGE_CELL_WORDS + 0] =
                    gMoveDestination.value.cell.x * MAP_CELL_SIZE;
                gRangeExpandCells[gTasks[gCurrentTask].work.rangeExpand.cellCount * RANGE_CELL_WORDS + 1] =
                    gMoveDestination.value.cell.y * MAP_CELL_SIZE;
                gRangeExpandCells[gTasks[gCurrentTask].work.rangeExpand.cellCount * RANGE_CELL_WORDS + 2] =
                    (column - gMoveDestination.value.cell.x) * RANGE_EXPAND_STEP;
                gRangeExpandCells[gTasks[gCurrentTask].work.rangeExpand.cellCount * RANGE_CELL_WORDS + 3] =
                    (row - gMoveDestination.value.cell.y) * RANGE_EXPAND_STEP;
                gTasks[gCurrentTask].work.rangeExpand.cellCount++;
            }
        }
    }
}

/* End function of the range opening animation: frees the list of moving cells. */
void FreeRangeExpandCells(void)
{
    FreeMemory((s32)gRangeExpandCells);
}

/*
 * Moves the range cells outward for 8 frames, drawing them as sprites if there are 16 or fewer,
 * then shows the attack range overlay and ends the task.
 */
void UpdateRangeExpandAnimation(void)
{
    s16 cell;
    u16 *oam;

    oam = (u16 *)((u8 *)gOamBuffer + (*(vu16 *)&gQueuedSpriteOamEnd) * OAM_SPRITE_SIZE);
    if (gTasks[gCurrentTask].work.rangeExpand.frame == RANGE_EXPAND_FRAMES)
    {
        ShowRangeOverlay(gMoveDestination.value.cell.x, gMoveDestination.value.cell.y, 1);
        EndTask(gCurrentTask);
        return;
    }
    gTasks[gCurrentTask].work.rangeExpand.frame++;
    if (gTasks[gCurrentTask].work.rangeExpand.cellCount <= MAX_DRAWN_RANGE_CELLS)
    {
        for (cell = 0; cell < gTasks[gCurrentTask].work.rangeExpand.cellCount
                       && (gQueuedSpriteOamEnd) + 1 <= MAX_OAM_SPRITES;
             cell++)
        {
            gRangeExpandCells[cell * RANGE_CELL_WORDS] += gRangeExpandCells[cell * RANGE_CELL_WORDS + 2];
            gRangeExpandCells[cell * RANGE_CELL_WORDS + 1] += gRangeExpandCells[cell * RANGE_CELL_WORDS + 3];
            *oam++ = gRangeExpandSpriteAttributes[0]
                     + ((gRangeExpandCells[cell * RANGE_CELL_WORDS + 1] - gMap->scrollY) & OAM_Y_MASK);
            *oam++ = gRangeExpandSpriteAttributes[1]
                     + ((gRangeExpandCells[cell * RANGE_CELL_WORDS] - gMap->scrollX) & OAM_X_MASK);
            *oam = gRangeExpandSpriteAttributes[2];
            oam += 2;
            (gQueuedSpriteOamEnd)++;
        }
    }
}

/* Starts the task that opens the attack range outward from the selected unit's destination. */
void StartRangeExpandAnimation(void)
{
    CreateTaskGetIndex((s32)&gRangeExpandTask, 0);
}

/*
 * Removes the range overlay when target selection ends; the two buffers are passed on to
 * HideRangeOverlay.
 */
void HideAttackRange(void)
{
    HideRangeOverlay();
}
