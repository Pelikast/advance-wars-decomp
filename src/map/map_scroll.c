/*
 * Map scrolling: prepares and animates the smooth scroll of the map view, and scrolls the view
 * when the cursor is placed near an edge.
 */

#include "system.h"
#include "map.h"
#include "turn.h"
#include "battle.h"
#include "editor.h"

/* Per-frame scroll speeds, read backwards so that the scroll slows down at the end. */
extern u8 gMapScrollSpeeds[];

/* Scroll position updated directly while a map scroll is running. */
extern struct MapData gMapData;

#define MAP_CELL_SIZE      16    /* pixels in one map cell */
#define SCREEN_CELL_WIDTH  15    /* map cells visible across the screen */
#define SCREEN_CELL_HEIGHT 10    /* map cells visible down the screen */
#define SCROLL_MARGIN      2     /* cells kept between the cursor and the screen edge when scrolling */
#define MAX_SCROLL_SPEED   8     /* fastest step of a smooth scroll, in cells per frame */
#define FIXED_POINT_SHIFT  16    /* fractional bits of the smooth scroll interpolation */
#define FIXED_POINT_ONE    65536 /* 1.0 in the fixed point scale */

/*
 * Prepares an automatic map scroll: stores the start position and the distance to the target, and
 * builds the list of per-frame speeds so that the scroll slows down at the end.
 */
void InitMapScroll(struct Task *task)
{
    s32 distanceX, longestDistance, absDistanceX, absDistanceY;
    u16 remaining, speed;

    task->work.mapScroll.startX = gMap->scrollX;
    task->work.mapScroll.startY = gMap->scrollY;
    task->work.mapScroll.distanceX = task->work.mapScroll.targetX - gMap->scrollX;
    task->work.mapScroll.distanceY = task->work.mapScroll.targetY - gMap->scrollY;

    distanceX = task->work.mapScroll.distanceX;
    absDistanceX = distanceX;
    if (distanceX < 0)
    {
        absDistanceX = -distanceX;
    }
    longestDistance = task->work.mapScroll.distanceY;
    absDistanceY = longestDistance;
    if (longestDistance < 0)
    {
        absDistanceY = -longestDistance;
    }
    if (absDistanceX > absDistanceY)
    {
        longestDistance = distanceX;
    }
    if (longestDistance < 0)
    {
        longestDistance = -longestDistance;
    }
    remaining = (u16)longestDistance;
    speed = 1;
    task->work.mapScroll.speedIndex = 0;
    while (remaining - speed >= 0)
    {
        remaining = (u16)(remaining - speed);
        gMapScrollSpeeds[task->work.mapScroll.speedIndex] = (u8)speed;
        if (speed <= MAX_SCROLL_SPEED - 1)
        {
            speed = (u16)(speed + 1);
        }
        task->work.mapScroll.speedIndex++;
    }
    gMapScrollSpeeds[task->work.mapScroll.speedIndex] = (u8)remaining;
    task->work.mapScroll.progress = 0;
}

/*
 * Moves the map scroll one step in a straight line toward the target; on the last step sets the
 * exact position, ends the task and unlocks map input.
 */
void UpdateMapScroll(struct Task *task)
{
    s32 absDistanceX, absDistanceY;
    s32 majorOffset;
    s32 slope;
    s32 xFixed, yFixed;
    u16 travelled;

    absDistanceX = task->work.mapScroll.distanceX;
    if (absDistanceX < 0)
    {
        absDistanceX = -absDistanceX;
    }
    absDistanceY = task->work.mapScroll.distanceY;
    if (absDistanceY < 0)
    {
        absDistanceY = -absDistanceY;
    }
    if (absDistanceX > absDistanceY)
    {
        task->work.mapScroll.progress += gMapScrollSpeeds[task->work.mapScroll.speedIndex];
        travelled = task->work.mapScroll.progress;
        if (task->work.mapScroll.distanceX <= 0)
        {
            majorOffset = 0;
            if (task->work.mapScroll.distanceX < 0)
            {
                majorOffset = -travelled;
            }
        }
        else
        {
            majorOffset = travelled;
        }
        slope = ((u16)task->work.mapScroll.distanceY << FIXED_POINT_SHIFT) / task->work.mapScroll.distanceX;
        xFixed = (task->work.mapScroll.startX + majorOffset) << FIXED_POINT_SHIFT;
        yFixed = ((u16)task->work.mapScroll.startY << FIXED_POINT_SHIFT) + majorOffset * slope;
    }
    else
    {
        task->work.mapScroll.progress += gMapScrollSpeeds[task->work.mapScroll.speedIndex];
        travelled = task->work.mapScroll.progress;
        if (task->work.mapScroll.distanceY <= 0)
        {
            majorOffset = 0;
            if (task->work.mapScroll.distanceY < 0)
            {
                majorOffset = -travelled;
            }
        }
        else
        {
            majorOffset = travelled;
        }
        slope = ((u16)task->work.mapScroll.distanceX << FIXED_POINT_SHIFT) / task->work.mapScroll.distanceY;
        xFixed = ((u16)task->work.mapScroll.startX << FIXED_POINT_SHIFT) + majorOffset * slope;
        yFixed = (task->work.mapScroll.startY + majorOffset) << FIXED_POINT_SHIFT;
    }
    gMapData.scrollX = xFixed / FIXED_POINT_ONE;
    gMapData.scrollY = yFixed / FIXED_POINT_ONE;
    if (task->work.mapScroll.speedIndex == 0)
    {
        gMapData.scrollX = task->work.mapScroll.targetX;
        gMapData.scrollY = task->work.mapScroll.targetY;
        EndTask(gCurrentTask);
        UnlockMapInput();
    }
    else
    {
        task->work.mapScroll.speedIndex = task->work.mapScroll.speedIndex - 1;
    }
    UpdateMapBackgroundScroll();
}

/*
 * Places the cursor on a cell and, if it is too near a screen edge or outside the view, starts a
 * smooth scroll that brings it into view.
 */
void ScrollMapToCell(s16 column, s16 row)
{
    u16 cellX = column;
    u16 cellY = row;
    s16 viewOffsetX = 0;
    s16 viewOffsetY = 0;
    s16 cursorX = cellX;
    s16 viewCellX;
    s16 viewCellY;
    s32 scrollPixels;
    s32 newCell;
    struct Task *task;

    SetCursorPosition(cursorX, (s16)cellY);

    scrollPixels = (s16)gMap->scrollX;
    if (scrollPixels < 0)
        scrollPixels += MAP_CELL_SIZE - 1;
    viewCellX = (s16)((scrollPixels << 12) >> FIXED_POINT_SHIFT);

    scrollPixels = (s16)gMap->scrollY;
    if (scrollPixels < 0)
        scrollPixels += MAP_CELL_SIZE - 1;
    viewCellY = (s16)((scrollPixels << 12) >> FIXED_POINT_SHIFT);

    if (cursorX < viewCellX + SCROLL_MARGIN && viewCellX != 0)
        viewOffsetX = -SCROLL_MARGIN;
    if ((s16)cellX > viewCellX + SCREEN_CELL_WIDTH - 1 - SCROLL_MARGIN
        && viewCellX + SCREEN_CELL_WIDTH < gMap->width)
        viewOffsetX = -(SCREEN_CELL_WIDTH - 1 - SCROLL_MARGIN);

    if ((s16)cellY < viewCellY + SCROLL_MARGIN && viewCellY != 0)
        viewOffsetY = -SCROLL_MARGIN;
    if ((s16)cellY > viewCellY + SCREEN_CELL_HEIGHT - 1 - SCROLL_MARGIN
        && viewCellY + SCREEN_CELL_HEIGHT < gMap->height)
        viewOffsetY = -(SCREEN_CELL_HEIGHT - 1 - SCROLL_MARGIN);

    if (viewOffsetX != 0 || viewOffsetY != 0)
    {
        gMap->scrollState = 0;

        if (viewOffsetX != 0)
        {
            newCell = (s16)cellX + viewOffsetX;
            cellX = newCell;
        }
        else
            cellX = (u16)viewCellX;

        if (viewOffsetY != 0)
        {
            newCell = (s16)cellY + viewOffsetY;
            cellY = newCell;
        }
        else
            cellY = (u16)viewCellY;

        task = CreateTask(&gMapScrollTask, 0);

        if ((s16)cellX < 0)
            cellX = 0;
        if ((s16)cellY < 0)
            cellY = 0;

        if ((s16)cellX + SCREEN_CELL_WIDTH > gMap->width)
            cellX = (u16)(gMap->width - SCREEN_CELL_WIDTH);
        if ((s16)cellY + SCREEN_CELL_HEIGHT > gMap->height)
            cellY = (u16)(gMap->height - SCREEN_CELL_HEIGHT);

        task->work.mapScroll.targetX = (s16)(cellX * MAP_CELL_SIZE);
        task->work.mapScroll.targetY = (s16)(cellY * MAP_CELL_SIZE);
        LockMapInput();
    }
}
