/*
 * Funds and day display: draws the active player's funds and the current day at the top of the
 * screen, chooses the side panel position, and holds the decimal number drawing routines.
 */

#include "system.h"
#include "map.h"
#include "co.h"
#include "turn.h"
#include "menu.h"
#include "editor.h"
#include "ai.h"

#define FUNDS_NUMBER_OFFSET 0x46
#define DAY_NUMBER_OFFSET   0x0E
#define DAY_SIGN_OFFSET     0x16
#define FUNDS_SIGN_OFFSET   0x4E

#define DAY_SIGN_TILE   0x700A
#define FUNDS_SIGN_TILE 0x700B

#define DECIMAL_BASE             10U
#define DIGIT_SPACING            7
#define SECOND_DIGIT_TILE_OFFSET 0x10
#define SPRITE_X_MASK            0x1FF
#define Y_COORDINATE_MASK        0xFF
#define HALFWORD_SHIFT           16

#define CELL_SIZE 16

#define UPPER_LEFT_MAX_X 127
#define UPPER_LEFT_MAX_Y 64

#define THUMB_BIT 1

/*
 * Draws the active player's funds and the current day at the top of the screen, followed by their
 * two symbols, relative to the left position of the display.
 */
void DrawFundsAndDay(s16 x)
{
    ((s32 (*)(u32, s32, s32))DrawNumberSecondFont)((u32)(u16)(x + FUNDS_NUMBER_OFFSET), 5,
                                                   (s32)gPlayers[gActivePlayer].funds);
    ((s32 (*)(u32, s32, s32))DrawNumberSecondFont)((u32)(u16)(x + DAY_NUMBER_OFFSET), 5, (s32)gCurrentDay);
    DrawSprite((s16)(x + DAY_SIGN_OFFSET), 5, (s32)&gDigitSprite, DAY_SIGN_TILE);
    DrawSprite((s16)(x + FUNDS_SIGN_OFFSET), 6, (s32)&gDigitSprite, FUNDS_SIGN_TILE);
    gFundsAndDayDrawn = 1;
}

/* Draws the funds and day display on the left for player 1 and on the right for player 2. */
void DrawFundsAndDayOnPlayerSide(void)
{
    DrawFundsAndDay(gCoPanelSidePositions[gActivePlayer - 1]);
}

/*
 * Draws the funds and day display away from the cursor: on the right panel when the cursor is in
 * the upper left part of the screen, otherwise on the left panel.
 */
void DrawFundsAndDayAwayFromCursor(void)
{
    struct CellPosition *cursor = &gCursorPosition;
    s32 screenX;
    s16 panelX;

    screenX = (u16)(s16)(cursor->value.cell.x * CELL_SIZE - gMap->scrollX);
    if ((s16)(s32)(cursor->value.cell.y * CELL_SIZE - gMap->scrollY) <= UPPER_LEFT_MAX_Y
        && (s32)(s16)screenX <= UPPER_LEFT_MAX_X)
    {
        panelX = gCoPanelSidePositions[1];
    }
    else
    {
        panelX = gCoPanelSidePositions[0];
    }
    DrawFundsAndDay(panelX);
}

/* Queues the drawing of the funds and day display as a callback. */
void QueueFundsAndDay(void)
{
    QueueDrawCallback((s32)&DrawFundsAndDayOnPlayerSide + THUMB_BIT, 0);
}

/* Empty function with no caller, placed after the funds and day display code. */
void Unused_FundsAndDayDisplay(void)
{
}

/*
 * Draws a number with the first set of digit sprites, 7 pixels apart. (x, y) is the position of
 * the rightmost digit; digits are drawn from right to left.
 */
void DrawNumberFirstFont(s16 x, s16 y, u32 number)
{
    s16 digitX;
    u16 digit;
    u16 currentX;
    u32 remaining;
    s32 shiftedY;

    remaining = number;
    currentX = x;
    shiftedY = (y & Y_COORDINATE_MASK) << HALFWORD_SHIFT;
    while (1)
    {
        digitX = currentX & SPRITE_X_MASK;
        digit = remaining % DECIMAL_BASE;
        DrawSprite(digitX, (s32)(shiftedY >> HALFWORD_SHIFT), (s32)&gDigitSprite, digit);
        remaining = remaining / DECIMAL_BASE;
        if (remaining == 0)
            break;
        currentX -= DIGIT_SPACING;
    }
}

/*
 * Draws a number with the second set of digit sprites (tile number plus 0x10), 7 pixels apart.
 * (x, y) is the position of the rightmost digit; digits are drawn from right to left.
 */
void DrawNumberSecondFont(s16 x, s16 y, u32 number)
{
    u16 digitX;
    u16 currentX;
    u32 remaining;
    s32 shiftedY;

    remaining = number;
    currentX = x;
    shiftedY = (y & Y_COORDINATE_MASK) << HALFWORD_SHIFT;
    while (1)
    {
        digitX = currentX & SPRITE_X_MASK;
        DrawSprite(digitX, (s32)(shiftedY >> HALFWORD_SHIFT), (s32)&gDigitSprite,
                   (u16)((remaining % DECIMAL_BASE) + SECOND_DIGIT_TILE_OFFSET));
        remaining = remaining / DECIMAL_BASE;
        if (remaining == 0)
            break;
        currentX -= DIGIT_SPACING;
    }
}
