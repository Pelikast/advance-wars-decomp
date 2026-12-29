/*
 * Map bubbles: small sprites shown beside a map cell for the supply action and during a
 * unit's move, including the task updates that shrink them back to normal size.
 */

#include "system.h"
#include "map.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"

#define MAP_BUBBLE_SCALE_NORMAL 0x100
#define MAP_BUBBLE_SCALE_LARGE  0x180
#define MAP_BUBBLE_SCALE_TIMED  0x200
#define MAP_BUBBLE_SHRINK_LIMIT 0x103U

#define MAP_BUBBLE_TILE    0x14D
#define MAP_BUBBLE_PALETTE 3

#define MAP_BUBBLE_OFFSET_RIGHT 0x28
#define MAP_BUBBLE_OFFSET_LEFT  0xFFE8

#define MAP_VIEW_WIDTH      15
#define MAP_VIEW_HEIGHT     10
#define MAP_VIEW_HALF_WIDTH 8

/* Signed visible column or row at the top left of the screen: scroll position / 16. */
#define SCROLL_TO_CELL(scroll) (((s32)((scroll) << 16)) >> 20)

extern u8 gMapBubbleTiles[];
extern u8 gMapBubbleAnimations[];
extern u8 gMapBubbleScript[];
extern u8 gTimedMapBubbleScript[];

#define MAP_CELL_SIZE             16
#define MAP_BUBBLE_PALETTE_SIZE   0x20
#define MAP_BUBBLE_PALETTE_OFFSET 0x260 /* OBJ palette 3 in palette memory */
#define MAP_BUBBLE_TILES_SIZE     0x1000
#define MAP_BUBBLE_TILES_VRAM     0x060129A0
#define MAP_BUBBLE_Y_OFFSET       8

/*
 * Task update: halves the distance between the scale of the lasting bubble sprite and normal
 * size each frame, and keeps running afterwards.
 */
void ShrinkMapBubble(void)
{
    u16 scale;

    scale = GetSpriteTaskScaleX(gCurrentTask);
    if (scale <= MAP_BUBBLE_SHRINK_LIMIT)
    {
        scale = MAP_BUBBLE_SCALE_NORMAL;
    }
    else
    {
        scale -= (scale - MAP_BUBBLE_SCALE_NORMAL) / 2;
    }
    SetSpriteTaskScale(gCurrentTask, scale, scale);
}

/* Ends the task of the bubble sprite that stays beside a map cell until it is closed. */
void CloseMapBubble(void)
{
    EndTaskByScript(&gMapBubbleScript);
}

/*
 * Task update: reduces the timed bubble sprite to normal size, then lets its script continue
 * after the final step.
 */
void ShrinkTimedMapBubble(void)
{
    u16 scale;

    scale = GetSpriteTaskScaleX(gCurrentTask);
    scale -= (scale - MAP_BUBBLE_SCALE_NORMAL) / 2;
    if (scale - MAP_BUBBLE_SCALE_NORMAL == 4)
    {
        scale = MAP_BUBBLE_SCALE_NORMAL;
        ClearTaskUpdateFunction(gCurrentTask);
    }
    SetSpriteTaskScale(gCurrentTask, scale, scale);
}

/*
 * Places a bubble sprite task beside map cell (x, y), on the left or right depending on the
 * screen half, chooses animation or animation + 1 to match, and loads its tiles and palette.
 */
void SetUpMapBubble(u8 x, u8 y, u16 spriteTask, s32 animation)
{
    s16 task;
    s32 bubbleXOffset;
    u8 animationId;

    animationId = animation;
    task = (s16)spriteTask;
    EnableSpriteTaskTransform(task);
    EnableSpriteTaskDoubleSize(task);
    SetSpriteTaskTileAndPalette(task, MAP_BUBBLE_TILE, MAP_BUBBLE_PALETTE);
    if (x - SCROLL_TO_CELL(gMap->scrollX) > MAP_VIEW_HALF_WIDTH - 1)
    {
        bubbleXOffset = MAP_BUBBLE_OFFSET_LEFT;
        SetSpriteTaskAnimation(task, animationId + 1);
    }
    else
    {
        bubbleXOffset = MAP_BUBBLE_OFFSET_RIGHT;
        SetSpriteTaskAnimation(task, animationId);
    }
    SetSpriteTaskPosition((s16)spriteTask, (s16)(bubbleXOffset + ((x * MAP_CELL_SIZE) - gMap->scrollX)),
                          (s16)(((y * MAP_CELL_SIZE) - gMap->scrollY) + MAP_BUBBLE_Y_OFFSET));
    CopyMemory(&gMapBubbleTiles, MAP_BUBBLE_TILES_VRAM, MAP_BUBBLE_TILES_SIZE);
    LoadPalette(&gCommonSpritePalette, MAP_BUBBLE_PALETTE_OFFSET, MAP_BUBBLE_PALETTE_SIZE);
}

/*
 * If map cell (x, y) is on screen, shows a bubble sprite beside it that stays until it is
 * closed; used for the supply action.
 */
void ShowMapBubble(u8 x, u8 y)
{
    s32 scrollCellY;
    s32 scrollCellX;
    s8 task;

    scrollCellX = SCROLL_TO_CELL(gMap->scrollX);
    if ((s32)x >= scrollCellX)
    {
        scrollCellY = SCROLL_TO_CELL(gMap->scrollY);
        if ((s32)y >= scrollCellY && (s32)x <= scrollCellX + MAP_VIEW_WIDTH - 1
            && (s32)y <= scrollCellY + MAP_VIEW_HEIGHT - 1)
        {
            task = CreateSpriteTaskFromSet(&gMapBubbleScript, 0, &gMapBubbleAnimations, 2, 0);
            SetSpriteTaskScale(task, MAP_BUBBLE_SCALE_LARGE, MAP_BUBBLE_SCALE_LARGE);
            ((s32 (*)(u8, u8, s8, s32))SetUpMapBubble)(x, y, task, 2);
        }
    }
}

/*
 * If map cell (x, y) is on screen, shows a second kind of bubble sprite beside it, which goes
 * on by itself after shrinking to normal size; used during a unit's move.
 */
void ShowTimedMapBubble(u8 x, u8 y)
{
    s32 scrollCellY;
    s32 scrollCellX;
    s8 task;

    scrollCellX = SCROLL_TO_CELL(gMap->scrollX);
    if ((s32)x >= scrollCellX)
    {
        scrollCellY = SCROLL_TO_CELL(gMap->scrollY);
        if ((s32)y >= scrollCellY && (s32)x <= scrollCellX + MAP_VIEW_WIDTH - 1
            && (s32)y <= scrollCellY + MAP_VIEW_HEIGHT - 1)
        {
            task = CreateSpriteTaskFromSet(&gTimedMapBubbleScript, 0, &gMapBubbleAnimations, 0, 0);
            SetSpriteTaskScale(task, MAP_BUBBLE_SCALE_TIMED, MAP_BUBBLE_SCALE_TIMED);
            ((s32 (*)(u8, u8, s8, s32))SetUpMapBubble)(x, y, task, 0);
        }
    }
}

/* Returns TRUE while the timed bubble sprite started beside a map cell is still running. */
u8 IsTimedMapBubbleActive(void)
{
    return IsTaskScriptRunning(&gTimedMapBubbleScript);
}
