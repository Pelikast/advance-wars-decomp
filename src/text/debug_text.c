/*
 * Debug text: a small font drawn with sprites for strings and numbers, and the halt routine
 * that displays a message.
 */

#include "system.h"
#include "text.h"

#define DEBUG_FONT_VRAM 0x06017800
#define DEBUG_FONT_SIZE 0x800
#define MAX_OAM_ENTRIES 0x80

/* position fields of the OAM attributes, for a sprite anchored at its top-left corner */
#define OAM_Y_MASK 0xFF
#define OAM_X_MASK 0x1FF

/* tiles of the debug font in sprite video memory */
#define DEBUG_TILE_ZERO     0x3D0
#define DEBUG_TILE_QUESTION 0x3DC
#define DEBUG_TILE_A        0x3E0
#define DEBUG_TILE_OPEN     0x3FA
#define DEBUG_TILE_CLOSE    0x3FB
#define DEBUG_TILE_DOT      0x3FC
#define DEBUG_TILE_DASH     0x3FD
#define DEBUG_TILE_PERCENT  0x3FE
#define DEBUG_TILE_SPACE    0x3FF

/* first hexadecimal value drawn as a letter */
#define HEX_LETTER_FIRST 10

/* OAM attributes 0, 1 and 2 of the sprite used for every debug glyph */
extern u16 gDebugGlyphOamTemplate[3];

/* Copies the 64 tiles of the small debug font to the end of sprite video memory. */
void LoadDebugFont(void)
{
    CopyMemory(&gDebugFontTiles, DEBUG_FONT_VRAM, DEBUG_FONT_SIZE);
}

/*
 * Adds an 8x8 sprite to the sprite buffer at x, y with the given tile, unless all 128
 * entries are already used.
 */
void DrawDebugGlyph(u16 x, u16 y, u16 tile)
{
    u8 *oamEntry;

    if ((*(volatile u16 *)&gQueuedSpriteOamEnd + 1) <= MAX_OAM_ENTRIES)
    {
        oamEntry = (u8 *)gOamBuffer + *(volatile u16 *)&gQueuedSpriteOamEnd * 8;
        *(u16 *)oamEntry = gDebugGlyphOamTemplate[0] + (OAM_Y_MASK & y);
        oamEntry += 2;
        *(u16 *)oamEntry = gDebugGlyphOamTemplate[1] + (OAM_X_MASK & x);
        oamEntry += 2;
        *(volatile u16 *)oamEntry = gDebugGlyphOamTemplate[2] + tile;
        *(volatile u16 *)&gQueuedSpriteOamEnd += 1;
    }
}

/*
 * Draws one ASCII character as a debug font sprite at x, y; lowercase letters are shown as
 * capitals and several symbols share a tile.
 */
void DrawDebugChar(u16 x, u16 y, u8 character)
{
    (void)*(volatile u16 *)&gQueuedSpriteOamEnd; /* needed to match */

    switch (character)
    {
    case ',':
    case '.':
        DrawDebugGlyph(x, y, DEBUG_TILE_DOT);
        return;
    case '-':
        DrawDebugGlyph(x, y, DEBUG_TILE_DASH);
        return;
    case '=':
        DrawDebugGlyph(x, y, DEBUG_TILE_DASH);
        return;
    case '_':
        DrawDebugGlyph(x, y, DEBUG_TILE_DASH);
        return;
    case '(':
    case '<':
        DrawDebugGlyph(x, y, DEBUG_TILE_OPEN);
        return;
    case ')':
    case '>':
        DrawDebugGlyph(x, y, DEBUG_TILE_CLOSE);
        return;
    case ':':
        DrawDebugGlyph(x, y, DEBUG_TILE_DASH);
        return;
    case ' ':
        DrawDebugGlyph(x, y, DEBUG_TILE_SPACE);
        return;
    case '/':
        DrawDebugGlyph(x, y, DEBUG_TILE_DASH);
        return;
    case '%':
        DrawDebugGlyph(x, y, DEBUG_TILE_PERCENT);
        return;
    case '?':
        DrawDebugGlyph(x, y, DEBUG_TILE_QUESTION);
        return;
    default:
        if (character >= 'a' && character <= 'z')
        {
            DrawDebugGlyph(x, y, character + (DEBUG_TILE_A - 'a'));
            return;
        }
        if (character >= 'A' && character <= 'Z')
        {
            DrawDebugGlyph(x, y, character + (DEBUG_TILE_A - 'A'));
            return;
        }
        DrawDebugGlyph(x, y, character + (DEBUG_TILE_ZERO - '0'));
    }
}

/*
 * Draws a zero-terminated string with debug font sprites from x, y, 8 pixels per character.
 */
void DrawDebugString(s16 x, u32 y, u8 *string)
{
    u8 *text = string;
    u16 screenX = x;
    u16 screenY = y;
    u8 character;

    while (*text != 0)
    {
        character = text[0];
        text += 1;
        DrawDebugChar(screenX, screenY, character);
        screenX += 8;
    }
}

/*
 * Draws a number in hexadecimal with debug font sprites, right-aligned with its last digit at
 * x, y.
 */
void DrawDebugHexNumber(u32 x, s16 y, u32 number)
{
    u16 screenY;
    u16 screenX;
    u32 digit;
    u32 remaining;
    int moreDigits; /* needed to match */

    remaining = number;
    screenX = x;
    screenY = y;

    do
    {
        digit = 0xF & remaining;
        if (digit <= 9)
        {
            DrawDebugGlyph(screenX, screenY, digit | DEBUG_TILE_ZERO);
        }
        else
        {
            DrawDebugGlyph(screenX, screenY, digit - HEX_LETTER_FIRST + DEBUG_TILE_A);
        }
        screenX -= 8;
        remaining = remaining >> 4;
    } while ((moreDigits = remaining != 0));
}

/*
 * Draws a number in decimal with debug font sprites, right-aligned with its last digit at
 * x, y.
 */
void DrawDebugNumber(s16 x, u32 y, u32 number)
{
    u32 remaining;
    u16 screenX;
    u16 screenY;

    remaining = number;
    screenX = x;
    screenY = y;

    do
    {
        DrawDebugGlyph(screenX, screenY, (u16)((remaining % 10U) + DEBUG_TILE_ZERO));
        screenX -= 8;
        remaining = remaining / 10U;
    } while (remaining != 0);
}

/*
 * Hides all sprites, draws the message at x, y, runs the tasks once, then halts in an endless
 * loop.
 */
void HaltWithDebugMessage(u16 x, u16 y, s32 message)
{
    HideAllOamBufferEntries();
    ((s32 (*)(u16, u16, s32))DrawDebugString)(x, y, message);
    RunTasks();
    WaitForVBlankEnd();
loop:
    goto loop;
}
