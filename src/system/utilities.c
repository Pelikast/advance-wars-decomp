/*
 * Utility routines: the idle animation frame, simple text drawing, byte copying and clearing,
 * screen task callbacks, and a few small screen or string helpers.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "title.h"

#define SIMPLE_TEXT_PALETTE 12

extern u8 gCallbackTaskScript[];
extern u8 gScreenTaskScript[];

/* Palette shift of a background tilemap entry. */
#define TILE_PALETTE_SHIFT 12

/* Tiles of punctuation in the simple text font. */
enum
{
    FONT_TILE_OPEN_PAREN = 0x3A,
    FONT_TILE_CLOSE_PAREN = 0x3B,
    FONT_TILE_COMMA_PERIOD = 0x3C,
    FONT_TILE_DASH = 0x3D,
    FONT_TILE_PERCENT = 0x3E,
    FONT_TILE_SPACE = 0x3F
};

/* Values added to an ASCII character to get its tile in the simple text font. */
#define LOWERCASE_TILE_OFFSET 0xFFBF
#define UPPERCASE_TILE_OFFSET 0xFFDF
#define DIGIT_TILE_OFFSET     0xFFE0

/* Full-width space in Shift-JIS, used to trim text. */
#define FULLWIDTH_SPACE_LEAD  0x81
#define FULLWIDTH_SPACE_TRAIL 0x40

/* Steps of the 32-frame idle animation: 12, 4, 12 and 4 frames. */
enum
{
    IDLE_FRAME_MASK = 0x1F,
    IDLE_FRAME_STEP0_END = 0xB,
    IDLE_FRAME_STEP1_END = 0xF,
    IDLE_FRAME_STEP2_END = 0x1B
};

/*
 * Returns the current step (0, 1, 2, 1) of a 32-frame back-and-forth animation cycle, taken from
 * the frame counter.
 */
s32 GetIdleAnimationFrame(void)
{
    u32 frame;
    u32 frameCopy;

    frame = gFrameCounter & IDLE_FRAME_MASK;
    frameCopy = frame;
    if (frame <= IDLE_FRAME_STEP0_END)
        return 0;
    if (frame <= IDLE_FRAME_STEP1_END)
        return 1;
    if (frameCopy <= IDLE_FRAME_STEP2_END)
        return 2;
    return 1;
}

/* Task step that calls the callback stored in the task's data pointer. */
void RunTaskCallback(struct Task *task)
{
    ((void (*)(void))task->data)();
}

/* Creates a task that runs the given callback. */
void StartCallbackTask(s32 callback)
{
    CreateTask(gCallbackTaskScript, 0)->data = (void *)callback;
}

/*
 * Writes one character tile at the given column and row of background 0's tilemap, using
 * palette 12.
 */
void PutSimpleTextTile(u16 column, u16 row, u16 tile)
{
    u16 *tilemap;

    tilemap = gBg0TilemapBuffer;
    tilemap[column + (row << 5)] = tile | (SIMPLE_TEXT_PALETTE << TILE_PALETTE_SHIFT);
}

/*
 * Draws one ASCII character using the simple one-tile font at the given column and row.
 */
void DrawSimpleTextChar(u16 column, u16 row, u8 character)
{
    /* Needed to match. */
    *(volatile u16 *)&gQueuedSpriteOamEnd;

    if (character == '.' || character == ',')
    {
        PutSimpleTextTile(column, row, FONT_TILE_COMMA_PERIOD);
        return;
    }
    if (character == '-' || character == '=' || character == '_')
    {
        PutSimpleTextTile(column, row, FONT_TILE_DASH);
        return;
    }
    if (character == '(')
    {
        PutSimpleTextTile(column, row, FONT_TILE_OPEN_PAREN);
        return;
    }
    if (character == ')')
    {
        PutSimpleTextTile(column, row, FONT_TILE_CLOSE_PAREN);
        return;
    }
    if (character == ':')
    {
        PutSimpleTextTile(column, row, FONT_TILE_DASH);
        return;
    }
    if (character == ' ')
    {
        PutSimpleTextTile(column, row, FONT_TILE_SPACE);
        return;
    }
    if (character == '/')
    {
        PutSimpleTextTile(column, row, FONT_TILE_DASH);
        return;
    }
    if (character == '%')
    {
        PutSimpleTextTile(column, row, FONT_TILE_PERCENT);
        return;
    }
    if (character > '`')
    {
        PutSimpleTextTile(column, row, (u16)(character + LOWERCASE_TILE_OFFSET));
        return;
    }
    if (character > '@')
    {
        PutSimpleTextTile(column, row, (u16)(character + UPPERCASE_TILE_OFFSET));
        return;
    }
    PutSimpleTextTile(column, row, (u16)(character + DIGIT_TILE_OFFSET));
}

/*
 * Draws a zero-terminated ASCII string from the given column and row using the simple font.
 */
void DrawSimpleText(s16 column, u32 row, u8 *text)
{
    u8 *textPosition;
    u16 x;
    u16 y;
    u8 character;

    textPosition = text;
    x = column;
    y = row;

    if (textPosition[0] != 0)
    {
        do
        {
            character = textPosition[0];
            textPosition += 1;
            DrawSimpleTextChar(x, y, character);
            x += 1;
        } while (textPosition[0] != 0);
    }
}

/* Copies count bytes one by one from source to destination. */
void CopyBytes(u8 *source, u8 *destination, s32 count)
{
    s32 remaining;
    u8 *destinationPosition;
    u8 *sourcePosition;

    destinationPosition = destination;
    remaining = count;
    sourcePosition = source;
    if (remaining != 0)
    {
        do
        {
            *destinationPosition = *sourcePosition;
            sourcePosition += 1;
            destinationPosition += 1;
            remaining -= 1;
        } while (remaining != 0);
    }
}

/* Sets count bytes to zero, starting at buffer. */
void ClearBytes_Utilities(s8 *buffer, s32 count)
{
    s32 remaining;
    s8 *position;

    position = buffer;
    remaining = count;
    if (remaining != 0)
    {
        do
        {
            *position = 0;
            position += 1;
            remaining -= 1;
        } while (remaining != 0);
    }
}

/*
 * Creates a screen task from three functions: setup is called immediately, update is called
 * repeatedly until it returns 0, and end is called when the task script flag is set.
 */
void StartScreenTask(s32 (*setup)(void), s32 (*update)(void), s32 (*end)(void))
{
    struct Task *task;

    task = CreateTask(gScreenTaskScript, 0);
    setup();
    task->work.screen.update = update;
    task->work.screen.end = end;
}

/*
 * Task step that calls the screen's update function and moves on to the next step when it
 * returns 0.
 */
void UpdateScreenTask(struct Task *task)
{
    if ((u8)task->work.screen.update() == 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Task step that, when the task script flag is set, clears it and calls the screen's end
 * function.
 */
void RunScreenTaskEndCallback(struct Task *task)
{
    if (*(u16 *)&gScriptCancelRequested != 0)
    {
        gScriptCancelRequested = 0;
        task->work.screen.end();
    }
}

/* Sets the task script flag, which makes a waiting screen task call its end function. */
void SignalScreenTaskEnd(void)
{
    gScriptCancelRequested = 1;
}

/*
 * Removes the full-width (Shift-JIS 0x8140) spaces at the end of a string of two-byte characters.
 */
void TrimTrailingSpaces(u8 *string)
{
    u8 index;
    u8 *lastCharacter;

    index = 0;
    if (string[0] != 0)
    {
        do
        {
            index += 2;
        } while (string[index] != 0);
    }

    while (index != 0)
    {
        index -= 2;
        lastCharacter = string + index;
        if (lastCharacter[0] != FULLWIDTH_SPACE_LEAD || lastCharacter[1] != FULLWIDTH_SPACE_TRAIL)
            break;
    }
    *(s8 *)((u8 *)((u32)index + (u32)string) + 2) = 0;
}

/*
 * Returns 1 if an object of the given size centred at (x, y) is at least partly inside the
 * 240x160 screen, otherwise 0.
 */
s32 IsOnScreen(s32 x, s32 y, s32 size)
{
    s32 halfSize;
    s32 minPos;
    s32 maxX;

    halfSize = size >> 1;
    minPos = -halfSize;
    if (x < minPos)
        return 0;
    maxX = halfSize + SCREEN_WIDTH;
    if (maxX < x || y < minPos || maxX - (SCREEN_WIDTH - SCREEN_HEIGHT) < y)
        return 0;
    return 1;
}

/*
 * Empty function taking a variable number of arguments, called by the debug screens; probably a
 * debug message routine disabled in the released game.
 */
void DebugPrint(s32 format, s32 arg1, s32 arg2, ...)
{
}

/* Empty function with no known caller. */
void Unused_Utilities(void)
{
}
