/*
 * Cursor graphics and drawing: the map and menu cursors, the corner cursor, the bobbing arrows
 * and the small bubbles drawn beside the cursor.
 */

#include "system.h"
#include "graphics.h"
#include "map.h"
#include "unit.h"
#include "campaign.h"
#include "editor.h"
#include "title.h"

/* One entry of the bobbing arrow table: frame data and how far the arrow moves along each axis. */
struct ArrowSprite
{
    s32 frame;
    s8 xOffset;
    s8 yOffset;
    u16 unused;
};

/* The 8 bytes of attributes given to QueueSprite; tile, priority and palette are placed as in the OAM. */
struct CursorSpriteAttributes
{
    u32 low;
    u16 tile : 10;
    u16 priority : 2;
    u16 palette : 4;
    u16 extra;
};

/* Current position and frame of the large cursor, kept between drawing calls. */
struct LargeCursorSprite
{
    s16 x;
    s16 y;
    s16 frame;
};

#define ABS_DIFF(a, b) ((a) - (b) >= 0 ? (a) - (b) : (b) - (a))

/* Sprite attributes are cleared and given to QueueSprite as one 64-bit value (needed to match). */
#define ALL_ATTRIBUTES(attributes) (*(s64 *)&(attributes))
#define QUEUE_SPRITE(x, y, sprite, attributes) \
    ((s32 (*)(s32, s32, s32, s64, s16))QueueSprite)(x, y, sprite, ALL_ATTRIBUTES(attributes), 0)

/*
 * The functions below are defined with other parameter types than those their callers use
 * (needed to match).
 */
#define EASE_CURSOR_TOWARD     ((void (*)(s16, s16, s16, s16 *, s16 *))EaseCursorToward)
#define SLIDE_CURSOR_TOWARD    ((void (*)(s16, s16, s16, s16 *, s16 *))SlideCursorToward)
#define DRAW_CURSOR_IF_ALLOWED ((void (*)(s16, s16, s16))DrawCursorIfAllowed)

extern u8 gCursorGraphics;
extern u8 gLargeCursorGraphics;
extern u8 gLargeCursorPalette;
extern u8 gCursorPaletteCycle;
extern u8 gArrowTiles2;

extern u8 gArrowBobOffsets[];
extern struct ArrowSprite gArrowSprites[];

extern s32 gCursorFrames[];
extern s32 gLargeCursorFrames[];
extern struct LargeCursorSprite gLargeCursorSprite;

extern u8 gCornerCursorTopLeftSprite;
extern u8 gCornerCursorTopRightSprite;
extern u8 gCornerCursorBottomLeftSprite;
extern u8 gCornerCursorBottomRightSprite;

extern s16 gCursorBubbleOffsets[];
extern u8 gCursorBubbleType4LowerRight;
extern u8 gCursorBubbleType4UpperLeft;
extern u8 gCursorBubbleType4LowerLeft;
extern u8 gCursorBubbleType4UpperRight;
extern u8 gCursorBubbleType5LowerRight;
extern u8 gCursorBubbleType5UpperLeft;
extern u8 gCursorBubbleType5LowerLeft;
extern u8 gCursorBubbleType5UpperRight;
extern u8 gCursorBubbleType6LowerRight;
extern u8 gCursorBubbleType6UpperLeft;
extern u8 gCursorBubbleType6LowerLeft;
extern u8 gCursorBubbleType6UpperRight;

#define CELL_PIXELS 16 /* size of a map cell in pixels */

/* Sprite palettes, by their address inside palette memory. */
#define SPRITE_PALETTE_0          0x200
#define SPRITE_PALETTE_0_ROTATING 0x210 /* last 8 colours of sprite palette 0 */
#define SPRITE_PALETTE_1          0x220
#define SPRITE_PALETTE_SIZE       0x20
#define CURSOR_PALETTE_CYCLE_SIZE 0x10 /* 8 colours */

/* Video memory addresses of the cursor and arrow tiles. */
#define VRAM_ARROW_TILES        0x06015E80
#define VRAM_LARGE_CURSOR_TILES 0x06016100
#define VRAM_CURSOR_TILES       0x06016D00
#define ARROW_TILES_SIZE        0x280

/* Tile number and palette of every cursor sprite. */
#define CURSOR_TILE          0x368
#define CURSOR_PALETTE       1
#define LARGE_CURSOR_TILE    0x308
#define LARGE_CURSOR_PALETTE 0

/* The same values for DrawSprite, which takes them packed as in the OAM. */
#define CURSOR_ATTRIBUTES       ((CURSOR_PALETTE << 12) | CURSOR_TILE)
#define LARGE_CURSOR_ATTRIBUTES ((LARGE_CURSOR_PALETTE << 12) | LARGE_CURSOR_TILE)
#define SPRITE_SEMI_TRANSPARENT 0x400 /* added to the y position given to DrawSprite */

/* Cursor types; 4 to 6 have a bubble, those after 6 use the large cursor sprites. */
#define CURSOR_NORMAL          0
#define CURSOR_PRODUCTION_SITE 4
#define CURSOR_LAST_SMALL_TYPE 6

#define CURSOR_PULSE_PERIOD       33 /* frames */
#define CURSOR_SLIDE_SPEED        4  /* pixels per call */
#define CURSOR_SLIDE_MAX_DISTANCE 16 /* pixels, the cursor jumps when it is farther */

/*
 * Groups of gCursorBubbleOffsets, by place of the bubble: 3 animation steps of an x and a y
 * offset. The group of the lower left bubble is the first one.
 */
#define BUBBLE_OFFSETS_UPPER_LEFT  6
#define BUBBLE_OFFSETS_LOWER_RIGHT 12
#define BUBBLE_OFFSETS_UPPER_RIGHT 18

/* Cursor positions beyond which a bubble is drawn on the other side of the cursor. */
#define BUBBLE_RIGHT_LIMIT       0xCF
#define BUBBLE_BOTTOM_LIMIT      0x8F
#define BUBBLE_BOTTOM_LIMIT_TALL 0x7F

#define ACTION_RULE_HIDE_CURSOR 0x13 /* action rule that hides the cursor when it is 1 */

/*
 * Draws a small arrow at screen position x, y, bobbing back and forth along the direction of
 * the given arrow type.
 */
void DrawBobbingArrow(u16 x, u16 y, u8 arrowType)
{
    struct CursorSpriteAttributes attributes;
    s32 bob;
    s32 xStep;
    s32 yStep;
    struct ArrowSprite *sprites;
    struct ArrowSprite *sprite;

    ALL_ATTRIBUTES(attributes) = 0;
    bob = gArrowBobOffsets[(gFrameCounter / 7) & 3];
    sprites = gArrowSprites; /* needed to match */
    sprite = &sprites[arrowType];
    xStep = sprite->xOffset;
    yStep = sprite->yOffset;
    attributes.palette = CURSOR_PALETTE;
    QUEUE_SPRITE((s16)x + bob * xStep, (s16)y + bob * yStep, sprite->frame, attributes);
}

/*
 * Loads the tiles and palettes of the map and menu cursors and the tiles of the small arrows
 * into sprite video memory.
 */
void LoadCursorGraphics(void)
{
    Decompress(&gCursorGraphics, VRAM_CURSOR_TILES);
    LoadPalette(&gCursorPalette, SPRITE_PALETTE_1, SPRITE_PALETTE_SIZE);
    Decompress(&gLargeCursorGraphics, VRAM_LARGE_CURSOR_TILES);
    LoadPalette(&gLargeCursorPalette, SPRITE_PALETTE_0, SPRITE_PALETTE_SIZE);
    CopyMemory(&gArrowTiles2, VRAM_ARROW_TILES, ARROW_TILES_SIZE);
}

/* Advances the rotating colours of the large cursor palette by one step every two frames. */
void AnimateCursorPalette(void)
{
    LoadPaletteImmediately((((gFrameCounter >> 1) & 7) * 2) + &gCursorPaletteCycle, SPRITE_PALETTE_0_ROTATING,
                           CURSOR_PALETTE_CYCLE_SIZE);
}

/*
 * Places the cursor on map cell x, y and sets its pixel position to match at once, without
 * sliding.
 */
void SetCursorPosition(s16 cellX, s16 cellY)
{
    u16 x;
    u16 y;

    x = cellX;
    y = cellY;
    gCursorPosition.value.cell.x = x;
    gCursorPosition.value.cell.y = y;
    gCursorPixelPosition.pos.axis.x = x * CELL_PIXELS;
    gCursorPixelPosition.pos.axis.y = y * CELL_PIXELS;
}

/* Sets only the displayed pixel position of the cursor, not its map cell. */
void SetCursorPixelPosition(s16 x, s16 y)
{
    gCursorPixelPosition.pos.axis.x = x;
    gCursorPixelPosition.pos.axis.y = y;
}

/* Puts the displayed pixel position of the cursor back on the map cell it points to. */
void ResetCursorPixelPosition(void)
{
    gCursorPixelPosition.pos.axis.x = gCursorPosition.value.cell.x * CELL_PIXELS;
    gCursorPixelPosition.pos.axis.y = gCursorPosition.value.cell.y * CELL_PIXELS;
}

/* Draws a pulsing cursor made of four corners around the rectangle x, y, width, height. */
void DrawCornerCursor(u8 x, u8 y, u8 width, u8 height)
{
    u8 inset;

    inset = gFrameCounter % CURSOR_PULSE_PERIOD;
    if (inset <= 4)
        inset = 2;
    else if (inset > 8)
    {
        if (inset <= 28)
            inset = 0;
        else
            inset = 1;
    }
    else
        inset = 1;

    DrawSprite(x + inset, (y + inset) | SPRITE_SEMI_TRANSPARENT, &gCornerCursorTopLeftSprite,
               CURSOR_ATTRIBUTES);
    DrawSprite(x + width - inset, (y + inset) | SPRITE_SEMI_TRANSPARENT, &gCornerCursorTopRightSprite,
               CURSOR_ATTRIBUTES);
    DrawSprite(x + inset, (y + height - inset) | SPRITE_SEMI_TRANSPARENT, &gCornerCursorBottomLeftSprite,
               CURSOR_ATTRIBUTES);
    DrawSprite(x + width - inset, (y + height - inset) | SPRITE_SEMI_TRANSPARENT,
               &gCornerCursorBottomRightSprite, CURSOR_ATTRIBUTES);
}

/* Empty function with no direct caller. */
void Unused_Cursor(void)
{
}

/*
 * For cursor types 4, 5 and 6, draws the extra bubble sprite beside the cursor at screen
 * position x, y, on the side where it stays on screen.
 */
void DrawCursorBubble(s16 x, s16 y, s16 cursorType)
{
    struct CursorSpriteAttributes attributes;
    u8 offsetIndex;
    u8 *sprite;

    ALL_ATTRIBUTES(attributes) = 0;
    offsetIndex = gFrameCounter % CURSOR_PULSE_PERIOD;
    if (offsetIndex <= 4)
        offsetIndex = 0;
    else if (offsetIndex <= 8)
        offsetIndex = 2;
    else if (offsetIndex <= 28)
        offsetIndex = 4;
    else
        offsetIndex = 2;

    switch (cursorType)
    {
    case CURSOR_PRODUCTION_SITE:
        if (x > BUBBLE_RIGHT_LIMIT)
        {
            if (y > BUBBLE_BOTTOM_LIMIT)
            {
                offsetIndex += BUBBLE_OFFSETS_UPPER_LEFT;
                sprite = &gCursorBubbleType4UpperLeft;
            }
            else
            {
                sprite = &gCursorBubbleType4LowerLeft;
            }
        }
        else
        {
            if (y > BUBBLE_BOTTOM_LIMIT_TALL)
            {
                offsetIndex += BUBBLE_OFFSETS_UPPER_RIGHT;
                sprite = &gCursorBubbleType4UpperRight;
            }
            else
            {
                offsetIndex += BUBBLE_OFFSETS_LOWER_RIGHT;
                sprite = &gCursorBubbleType4LowerRight;
            }
        }
        attributes.tile = CURSOR_TILE;
        attributes.palette = CURSOR_PALETTE;
        QUEUE_SPRITE(x + gCursorBubbleOffsets[offsetIndex], y + gCursorBubbleOffsets[offsetIndex + 1],
                     (s32)sprite, attributes);
        break;
    case 5:
        if (x > BUBBLE_RIGHT_LIMIT)
        {
            if (y > BUBBLE_BOTTOM_LIMIT)
            {
                offsetIndex += BUBBLE_OFFSETS_UPPER_LEFT;
                sprite = &gCursorBubbleType5UpperLeft;
            }
            else
            {
                sprite = &gCursorBubbleType5LowerLeft;
            }
        }
        else
        {
            if (y > BUBBLE_BOTTOM_LIMIT_TALL)
            {
                offsetIndex += BUBBLE_OFFSETS_UPPER_RIGHT;
                sprite = &gCursorBubbleType5UpperRight;
            }
            else
            {
                offsetIndex += BUBBLE_OFFSETS_LOWER_RIGHT;
                sprite = &gCursorBubbleType5LowerRight;
            }
        }
        attributes.tile = CURSOR_TILE;
        attributes.palette = CURSOR_PALETTE;
        QUEUE_SPRITE(x + gCursorBubbleOffsets[offsetIndex], y + gCursorBubbleOffsets[offsetIndex + 1],
                     (s32)sprite, attributes);
        break;
    case 6:
        if (x > BUBBLE_RIGHT_LIMIT)
        {
            if (y > BUBBLE_BOTTOM_LIMIT)
            {
                offsetIndex += BUBBLE_OFFSETS_UPPER_LEFT;
                sprite = &gCursorBubbleType6UpperLeft;
            }
            else
            {
                sprite = &gCursorBubbleType6LowerLeft;
            }
        }
        else
        {
            if (y > BUBBLE_BOTTOM_LIMIT_TALL)
            {
                offsetIndex += BUBBLE_OFFSETS_UPPER_RIGHT;
                sprite = &gCursorBubbleType6UpperRight;
            }
            else
            {
                offsetIndex += BUBBLE_OFFSETS_LOWER_RIGHT;
                sprite = &gCursorBubbleType6LowerRight;
            }
        }
        attributes.tile = CURSOR_TILE;
        attributes.palette = CURSOR_PALETTE;
        QUEUE_SPRITE(x + gCursorBubbleOffsets[offsetIndex], y + gCursorBubbleOffsets[offsetIndex + 1],
                     (s32)sprite, attributes);
        break;
    }
}

/*
 * Draws the animated cursor of type cursorType at screen position x, y; type 0 becomes type 4
 * over an empty base, airport or port of the active player.
 */
void DrawCursorSprite(s16 x, s16 y, s16 cursorType)
{
    struct CursorSpriteAttributes attributes;
    s16 frame;

    ALL_ATTRIBUTES(attributes) = 0;
    attributes.tile = CURSOR_TILE;
    attributes.palette = CURSOR_PALETTE;

    /* Types up to 6 take their frames from gCursorFrames, the others from gLargeCursorFrames. */
    switch (cursorType)
    {
    case CURSOR_NORMAL:
        frame = gFrameCounter % CURSOR_PULSE_PERIOD;
        if (gMap->units[gMap->rowOffsets[(y + (s16)gMap->scrollY) >> 4] + ((x + (s16)gMap->scrollX) >> 4)]
                == 0
            && IsActivePlayerProductionSiteAt((x + (s16)gMap->scrollX) >> 4, (y + (s16)gMap->scrollY) >> 4))
        {
            cursorType = CURSOR_PRODUCTION_SITE;
            if (frame <= 4)
                frame = 10;
            else if (frame <= 8)
                frame = 11;
            else if (frame <= 28)
                frame = 12;
            else
                frame = 11;
        }
        else
        {
            if (frame <= 4)
                frame = 0;
            else if (frame <= 8)
                frame = 1;
            else if (frame <= 28)
                frame = 2;
            else
                frame = 1;
        }
        break;
    case 1:
        frame = gFrameCounter % CURSOR_PULSE_PERIOD;
        if (frame <= 4)
            frame = 0;
        else if (frame <= 8)
            frame = 1;
        else if (frame <= 28)
            frame = 2;
        else
            frame = 1;
        break;
    case 2:
        frame = gFrameCounter % 20;
        if (frame <= 4)
            frame = 6;
        else if (frame <= 9)
            frame = 7;
        else if (frame <= 14)
            frame = 8;
        else
            frame = 9;
        break;
    case 3:
        frame = gFrameCounter % 28;
        if (frame <= 5)
            frame = 3;
        else if (frame <= 8)
            frame = 4;
        else if (frame <= 25)
            frame = 5;
        else
            frame = 4;
        break;
    case 5:
    case 6:
        frame = gFrameCounter % CURSOR_PULSE_PERIOD;
        if (frame <= 4)
            frame = 10;
        else if (frame <= 8)
            frame = 11;
        else if (frame <= 28)
            frame = 12;
        else
            frame = 11;
        break;
    case 7:
        frame = gFrameCounter % 26;
        if (frame <= 15)
            frame = 0;
        else if (frame <= 18)
            frame = 1;
        else if (frame <= 22)
            frame = 2;
        else
            frame = 1;
        break;
    case 8:
    case 9:
    case 10:
    case 11:
        frame = gFrameCounter % 24;
        if (frame <= 3)
            frame = 3;
        else if (frame <= 5)
            frame = 4;
        else if (frame <= 21)
            frame = 5;
        else
            frame = 3;
        frame += (cursorType - 8) * 3;
        break;
    case 12:
    case 13:
        frame = gFrameCounter % 24;
        if (frame <= 3)
            frame = 15;
        else if (frame <= 5)
            frame = 16;
        else if (frame <= 21)
            frame = 17;
        else
            frame = 16;
        frame += (cursorType - 12) * 3;
        break;
    }

    if (cursorType > CURSOR_LAST_SMALL_TYPE)
    {
        gLargeCursorSprite.x = x;
        gLargeCursorSprite.y = y;
        gLargeCursorSprite.frame = frame;
        DrawSprite(gLargeCursorSprite.x, gLargeCursorSprite.y | SPRITE_SEMI_TRANSPARENT,
                   gLargeCursorFrames[gLargeCursorSprite.frame], LARGE_CURSOR_ATTRIBUTES);
    }
    else
    {
        attributes.tile = CURSOR_TILE;
        attributes.palette = CURSOR_PALETTE;
        QUEUE_SPRITE(x, y, gCursorFrames[frame], attributes);
    }
    DrawCursorBubble(x, y, cursorType);
}

/*
 * Draws the cursor of type cursorType at screen position x, y, unless an action rule hides the
 * cursor.
 */
void DrawCursorIfAllowed(u16 x, u16 y, u16 cursorType)
{
    if (GetActionRule(ACTION_RULE_HIDE_CURSOR) != 1)
    {
        DrawCursorSprite(x, y, cursorType);
    }
}

/*
 * Moves the cursor pixel position half of the remaining distance to the target and returns the
 * new position through the last two pointers.
 */
void EaseCursorToward(u16 targetX, s16 targetY, u16 *unused, u16 *outX, u16 *outY)
{
    u16 x;
    u16 y;

    x = gCursorPixelPosition.pos.axis.x;
    y = gCursorPixelPosition.pos.axis.y;

    if (ABS_DIFF((s16)targetX, x) > 0)
    {
        if (ABS_DIFF((s16)targetX, x) == 1)
            x = targetX;
        else
            x += ((s16)targetX - x) >> 1;
    }
    if (ABS_DIFF(targetY, y) > 0)
    {
        if (ABS_DIFF(targetY, y) == 1)
            y = targetY;
        else
            y += (targetY - y) >> 1;
    }

    gCursorPixelPosition.pos.axis.x = x;
    gCursorPixelPosition.pos.axis.y = y;
    *outX = x;
    *outY = y;
}

/*
 * Moves the cursor pixel position 4 pixels toward the target, or jumps there if it is more than
 * 16 pixels away, and returns the new position through the last two pointers.
 */
void SlideCursorToward(s16 targetX, s16 targetY, u16 *unused, u16 *outX, u16 *outY)
{
    u16 x;
    u16 y;

    x = gCursorPixelPosition.pos.axis.x;
    y = gCursorPixelPosition.pos.axis.y;

    if (ABS_DIFF(targetX, x) > CURSOR_SLIDE_MAX_DISTANCE || ABS_DIFF(targetY, y) > CURSOR_SLIDE_MAX_DISTANCE)
    {
        x = targetX;
        y = targetY;
    }
    else
    {
        if (ABS_DIFF(targetX, x) > 0)
        {
            s32 target = targetX;
            s32 current = x;
            u16 next;

            if (target - current <= 0)
            {
                if (target - current < 0)
                    next = current - CURSOR_SLIDE_SPEED;
                else
                    next = current;
            }
            else
            {
                next = current + CURSOR_SLIDE_SPEED;
            }
            x = next;
        }
        if (ABS_DIFF(targetY, y) > 0)
        {
            s32 target = targetY;
            s32 current = y;
            u16 next;

            if (target - current <= 0)
            {
                if (target - current < 0)
                    next = current - CURSOR_SLIDE_SPEED;
                else
                    next = current;
            }
            else
            {
                next = current + CURSOR_SLIDE_SPEED;
            }
            y = next;
        }
    }
    gCursorPixelPosition.pos.axis.x = x;
    gCursorPixelPosition.pos.axis.y = y;
    *outX = x;
    *outY = y;
}

/*
 * Eases the cursor toward screen position x, y and draws it with the given cursor type; used
 * by menus and setup screens.
 */
void DrawMenuCursor(s16 x, s16 y, s16 cursorType)
{
    s16 outX;
    s16 outY;

    EASE_CURSOR_TOWARD(x, y, cursorType, &outX, &outY);
    DRAW_CURSOR_IF_ALLOWED(outX, outY, cursorType);
}

/*
 * Slides the cursor toward its current map cell and draws it with the given cursor type,
 * taking the map scroll into account.
 */
void DrawMapCursor(s16 cursorType)
{
    s16 outX;
    s16 outY;

    SLIDE_CURSOR_TOWARD(gCursorPosition.value.cell.x * CELL_PIXELS,
                        gCursorPosition.value.cell.y * CELL_PIXELS, cursorType, &outX, &outY);
    DRAW_CURSOR_IF_ALLOWED(outX - gMap->scrollX, outY - gMap->scrollY, cursorType);
}
