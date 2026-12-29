/*
 * Text drawing: loading character sets, drawing strings and numbers, moving the text cursor, and
 * deciding whether the player may skip the current text.
 */

#include "system.h"
#include "text.h"
#include "campaign.h"

/* Scripts that force text skipping on or off, and character lists used only by the link screens. */
extern u8 gAllowTextSkipScript;
extern u8 gForbidTextSkipScript;
extern u8 gDigitAndKatakanaCharacters;
extern u8 gPlayerCountCharacters;

/*
 * Prepares the Japanese characters needed for the yes/no choice (ha, i, e and a down arrow) at
 * character set position base.
 */
s8 LoadYesNoCharacters_Text(u16 base)
{
    LoadCharacterSet(&gYesNoCharacters, base, 0, 0);
}

/*
 * Prepares the character list that starts with the digits 0-9 and continues with katakana at
 * character set position base; used by the link screens.
 */
s8 LoadDigitAndKatakanaCharacters(u16 base)
{
    LoadCharacterSet(&gDigitAndKatakanaCharacters, base, 0, 0);
}

/*
 * Prepares the Japanese characters used for the 2/3/4 player and link choices of the match setup
 * screen at character set position base.
 */
s8 LoadPlayerCountCharacters(u16 base)
{
    LoadCharacterSet(&gPlayerCountCharacters, base, 0, 0);
}

/*
 * Draws a whole text at once at column column, row row of tilemap; text is the string, palette a
 * tile or palette setting and style the style. It borrows a free task entry as its text state.
 */
void DrawTextImmediately(s16 column, s16 row, u16 *tilemap, void *text, u16 palette, u16 style)
{
    struct Task *task;
    u8 *q;
    s32 address;
    s32 result;

    task = &gTasks[FindTaskByScript(0)];
    *(void **)(task->work.bytes + 4) = text;
    *(s32 *)(task->work.bytes + 8) = 0;
    *(u16 **)(task->work.bytes + 12) = tilemap;
    *(u16 *)(task->work.bytes + 16) = palette;
    *(u16 *)(task->work.bytes + 18) = 0;

    q = &task->work.bytes[20];
    *q = column;
    q += 2;
    *q = column;
    q += 1;
    *q = row;

    for (;;)
    {
        address = GetTextCursorTilemapAddress(task);
        result = ProcessTextControlCode(task, (u16 *)address);
        switch (result)
        {
        case 0:
            return;
        case 1:
            PrintCachedString(task, address, style);
            break;
        case 2:
            break;
        }
    }
}

/*
 * Writes number n to tilemap base with digits one tile wide and two tiles high, the last digit at
 * column x, row y; pal is the palette bits and digitSet picks the digit set (20 tiles each).
 */
void DrawNumber(s16 x, s16 y, u16 *base, u32 n, u16 pal, u16 digitSet)
{
    u16 *dest = base + x + y * 32;
    u32 offset = (u32)digitSet * 20;

    do
    {
        u32 digit = (n % 10U) * 2;

        dest[0] = (offset + digit) | pal;
        dest[32] = (digit + offset + 1) | pal;
        dest--;
        n = n / 10U;
    } while (n != 0);
}

/*
 * Writes number n to tilemap base with two-tile-high digits taken from fixed tiles 0x123 and
 * 0x133, the last digit at column x, row y; no direct caller is known.
 */
void DrawNumberFixedTiles(s16 x, s16 y, u16 *base, s32 n, u16 pal)
{
    u16 *dest = base + x + y * 32;

    do
    {
        s32 digit = n % 10;

        dest[0] = (digit + 0x123) | pal;
        dest[32] = (digit + 0x133) | pal;
        dest--;
        n /= 10;
    } while (n != 0);
}

/*
 * Sets the text skipping state back to 0 (normal); called from the two small task scripts that
 * forbid or allow text skipping.
 */
void ClearTextSkipState(void)
{
    gTextSkipState = 0;
}

/*
 * Returns 1 if the player may skip the current text: on the map, the campaign map or one other
 * screen, but not during surrender dialogues, the status screen or the unit information panel; two
 * marker scripts force the answer to 0 or 1.
 */
s32 IsTextSkipAllowed(void)
{
    if (FindTaskByScript(&gAllowTextSkipScript) == -1
        && (FindTaskByScript(&gForbidTextSkipScript) != -1
            || FindEventByScript(&gSurrenderDialogueScript) != -1
            || FindEventByScript(&gAlternateSurrenderDialogueScript) != -1
            || FindEventByScript(&gSaveEventScript) != -1 || FindTaskByScript(&gStatusScreenScript) != -1
            || FindTaskByScript(&gUnitInfoPanelScript) != -1
            || (GetMainCallback() != (u32)&UpdateMapFrame + 1 && FindTaskByScript(&gCampaignMapScript) == -1
                && FindTaskByScript(&gSkippableTextScreenTaskScript) == -1)))
    {
        return 0;
    }
    return 1;
}

/*
 * Moves the drawing position of text task right by pixels, stepping to the next tile column every
 * 8 pixels; returns 1 if the position is inside a tile, 0 if it is on a tile edge.
 */
s32 AdvanceTextPosition(struct Task *task, s32 pixels)
{
    s32 result;
    u8 *pixelOffset;
    u8 *column;
    s32 value;

    pixelOffset = &task->work.bytes[0x24];
    value = *pixelOffset + pixels;
    *pixelOffset = value;
    result = 0;
    if ((u8)value > 7U)
    {
        column = &task->work.bytes[0x16];
        do
        {
            *pixelOffset = *pixelOffset - 8;
            *(u16 *)&task->work.bytes[0x18] = *(u16 *)&task->work.bytes[0x18] + 2;
            *column = *column + 1;
        } while (*pixelOffset > 7U);
    }
    if (task->work.bytes[0x24] != 0)
    {
        result = 1;
    }
    return result;
}
