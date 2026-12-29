/*
 * Name entry screen: the on-screen keyboard, the typed name and its caret, and the scripts
 * and tasks of the introduction and closing sequence.
 */

#include "system.h"
#include "text.h"
#include "co.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "sound.h"

#define NAME_ENTRY_COLUMNS 15

/* Special keys of the name entry keyboard, as returned by GetNameEntryKeyCharacter. */
enum
{
    NAME_ENTRY_KEY_OK = 0x23,
    NAME_ENTRY_KEY_CANCEL = 0x24,
    NAME_ENTRY_KEY_BACKSPACE = 0x25,
    NAME_ENTRY_KEY_PAGE = 0x40
};

#define NAME_ENTRY_PRESSED_KEYS    (KEY_A | KEY_B | KEY_START)
#define NAME_ENTRY_MOVE_KEYS       (KEY_RIGHT | KEY_LEFT | KEY_UP | KEY_DOWN)
#define NAME_ENTRY_HORIZONTAL_KEYS (KEY_RIGHT | KEY_LEFT)
#define NAME_ENTRY_VERTICAL_KEYS   (KEY_UP | KEY_DOWN)

/* Event script of the dialogue that asks whether name entry should be cancelled. */
extern u8 gNameEntryCancelDialogue[];

extern u8 gNameEntryColumnX[];
extern u8 gNameEntryCursorScript;
extern u8 gNameEntryIntroDialogue;
extern u8 gNameEntryKeyCursorSprite;
extern u8 gNameEntryOutroDialogue;
extern u8 gNameEntryPage1KeyTiles;
extern s32 gNameEntryPromptDialogues[];
extern u8 gNameEntryRowY[];
extern u8 gNameEntryScript;
extern u8 gNameEntrySlideInScript;
extern u8 gNameEntrySpecialKeyCycleColors[];

#define NAME_ENTRY_KEYBOARD_ROWS  6
#define NAME_ENTRY_CHARACTER_ROWS 5
#define NAME_ENTRY_LAST_ROW       (NAME_ENTRY_KEYBOARD_ROWS - 1)
#define NAME_ENTRY_LAST_COLUMN    (NAME_ENTRY_COLUMNS - 1)

#define NAME_ENTRY_OK_COLUMN        13
#define NAME_ENTRY_CANCEL_COLUMN    5
#define NAME_ENTRY_BACKSPACE_COLUMN 9
#define NAME_ENTRY_PAGE_COLUMN      2

#define NAME_ENTRY_PAGE_REDRAW 0x80
#define NAME_ENTRY_BYTE_MASK   0xFF

#define NAME_ENTRY_CURSOR_COLOR_TIMER 30
#define NAME_ENTRY_CURSOR_COLOR_DELAY 7
#define NAME_ENTRY_CURSOR_COLOR_CYCLE 120

#define NAME_ENTRY_PALETTE_SIZE             0x20
#define NAME_ENTRY_KEY_PALETTE              0x2FE
#define NAME_ENTRY_CARET_PALETTE            0x29E
#define NAME_ENTRY_SPECIAL_KEY_COLOR_OFFSET 0x10

#define NAME_ENTRY_SPRITE_COORD_MASK 0x1FF
#define NAME_ENTRY_KEY_CURSOR_ATTR   0x701C
#define NAME_ENTRY_CARET_SPRITE_ATTR 0x401D
#define NAME_ENTRY_TOP_SPRITE_ATTR   0x5018
#define NAME_ENTRY_KEY_CURSOR_OFFSET 0x30
#define NAME_ENTRY_CARET_Y           0x20
#define NAME_ENTRY_TOP_SPRITE_Y      8

#define NAME_ENTRY_TEXT_ROW        2
#define NAME_ENTRY_TEXT_HEIGHT     2
#define NAME_ENTRY_BLANK_TILE      0x174
#define NAME_ENTRY_TEXT_FLAGS      0x8000
#define NAME_ENTRY_KEY_TILES_ADDR  0x060103C0
#define NAME_ENTRY_KEYBOARD_TEXT_X 6

#define TILEMAP_WIDTH_TILES  32
#define TILEMAP_HEIGHT_TILES 20

#define NAME_ENTRY_SCROLL_COLUMN_MASK 0x1F
#define NAME_ENTRY_SCROLL_OFFSET \
    0xFFFFFEC8 /* pixels subtracted from the scroll to get the column being revealed */
#define NAME_ENTRY_SCROLL_STEP_IN      6
#define NAME_ENTRY_SCROLL_STEP_OUT     0xA
#define NAME_ENTRY_KEYBOARD_SCROLL     0x1D8
#define NAME_ENTRY_KEYBOARD_BG0_SCROLL 0x1D9

#define NAME_ENTRY_PORTRAIT_X        0xF0 /* x of the large portrait once it is in place */
#define NAME_ENTRY_PORTRAIT_MIN_X    0xA0
#define NAME_ENTRY_PORTRAIT_STEP_IN  3
#define NAME_ENTRY_PORTRAIT_STEP_OUT 4
#define NAME_ENTRY_PORTRAIT_ATTR     0x6026

#define NAME_ENTRY_BLANK_TILE_BG2 0x33F
#define NAME_ENTRY_SIZE           0x6C

/*
 * Redraws the name being typed in the name field and recomputes the pixel position of the caret,
 * minus caretAdjust when it is not zero.
 */
void DrawEnteredName(u8 caretAdjust)
{
    u32 caretX;

    ResetStringCache(0xB0);
    FillTilemapRect(&gBg0TilemapBuffer, gNameEntry->textColumn, NAME_ENTRY_TEXT_ROW,
                    gNameEntry->maxCharacters + 1, NAME_ENTRY_TEXT_HEIGHT, NAME_ENTRY_BLANK_TILE);
    DrawTextImmediately(gNameEntry->textColumn, NAME_ENTRY_TEXT_ROW, &gBg0TilemapBuffer,
                        gNameEntry->typedName, NAME_ENTRY_TEXT_FLAGS, 0);
    caretX = gNameEntry->typedLength + GetTextWidth(gNameEntry->typedName);
    gNameEntry->caretX = caretX;
    if ((u8)caretX != 0)
        gNameEntry->caretX = (u8)(gNameEntry->caretX - caretAdjust);
    RequestBg0TilemapUpdate();
}

/*
 * Handles the keys of the name entry screen: moves the key cursor, types or deletes characters,
 * switches keyboard page, asks to confirm or cancel, and copies the finished name to its
 * destination.
 */
void UpdateNameEntryInput(void)
{
    u8 cursorMoved = 0;
    u8 keyChar =
        GetNameEntryKeyCharacter(gNameEntry->cursorColumn + gNameEntry->cursorRow * NAME_ENTRY_COLUMNS);
    u8 oldChar;
    u8 *dst;
    u16 i;
    s32 page;
    s32 palette;
    s32 step;

    switch (gNameEntry->openDialogue)
    {
    case 2:
        if (gDialogueAnswer != 1)
        {
            dst = gNameEntry->destination;
            TrimTrailingSpaces(gNameEntry->typedName);
            i = 0;
            while (1)
            {
                if (i >= gNameEntry->maxLength)
                    break;
                dst[i] = (*(struct NameEntry *volatile *)&gNameEntry)->typedName[i];
                i++;
            }
            ClearTaskUpdateFunction(gCurrentTask);
            return;
        }
        gNameEntry->openDialogue = 0;
        break;
    case 3:
        if (gDialogueAnswer != 1)
        {
            ClearTaskUpdateFunction(gCurrentTask);
            return;
        }
        gNameEntry->openDialogue = 0;
        break;
    case 1:
        gNameEntry->openDialogue = 0;
        break;
    }

    switch (NAME_ENTRY_PRESSED_KEYS & gKeyState->pressed)
    {
    case KEY_START:
        gNameEntry->cursorColumn = NAME_ENTRY_COLUMNS - 1;
        gNameEntry->cursorRow = 5;
        SubmitEnteredName();
        break;
    case KEY_A:
        switch (keyChar)
        {
        case NAME_ENTRY_KEY_OK:
            SubmitEnteredName();
            break;
        default:
            if (gNameEntry->caretX + 1 + gFontCharacterWidths[keyChar] <= gNameEntry->maxWidth
                && gNameEntry->typedLength <= gNameEntry->maxLength - 1)
            {
                PlaySoundEffect(SOUND_CONFIRM);
                TypeSelectedNameCharacter();
                DrawEnteredName(0);
                gNameEntry->typedLength++;
            }
            else
                PlaySoundEffect(SOUND_ERROR);
            break;
        case NAME_ENTRY_KEY_PAGE:
            page = gNameEntry->keyboardPage + 1;
            step = 0;
            page &= 0xFF;
            page |= 0x80;
            gNameEntry->keyboardPage = page;
            gNameEntry->redrawStep = step;
            break;
        case NAME_ENTRY_KEY_CANCEL:
            PlaySoundEffect(SOUND_CONFIRM);
            gNameEntry->openDialogue = 3;
            StartEvent((s32)gNameEntryCancelDialogue);
            break;
        case NAME_ENTRY_KEY_BACKSPACE:
            if (gNameEntry->typedLength == 0)
                PlaySoundEffect(SOUND_ERROR);
            else
            {
                gNameEntry->typedLength--;
                TerminateEnteredName();
                DrawEnteredName(1);
                PlaySoundEffect(SOUND_CANCEL);
            }
            break;
        }
        break;
    case KEY_B:
        if (gNameEntry->typedLength != 0)
        {
            gNameEntry->typedLength--;
            TerminateEnteredName();
            DrawEnteredName(1);
            PlaySoundEffect(SOUND_CANCEL);
        }
        break;
    default:
        if (!(NAME_ENTRY_MOVE_KEYS & gKeyState->held))
            break;
retryMove:
        {
            if (NAME_ENTRY_HORIZONTAL_KEYS & gKeyState->repeated)
            {
                oldChar = GetNameEntryKeyCharacter(gNameEntry->cursorColumn
                                                   + gNameEntry->cursorRow * NAME_ENTRY_COLUMNS);
                switch (oldChar)
                {
                case NAME_ENTRY_KEY_OK:
                case NAME_ENTRY_KEY_CANCEL:
                case NAME_ENTRY_KEY_BACKSPACE:
                case NAME_ENTRY_KEY_PAGE:
                    break;
                default:
                    oldChar = 0;
                    break;
                }
moveColumn:
                if (KEY_RIGHT & gKeyState->repeated)
                    gNameEntry->cursorColumn =
                        gNameEntry->cursorColumn < NAME_ENTRY_COLUMNS - 1 ? gNameEntry->cursorColumn + 1 : 0;
                else if (gNameEntry->cursorColumn == 0)
                    gNameEntry->cursorColumn = NAME_ENTRY_COLUMNS - 1;
                else
                    gNameEntry->cursorColumn = gNameEntry->cursorColumn - 1;
                if (GetNameEntryKeyCharacter(gNameEntry->cursorColumn
                                             + gNameEntry->cursorRow * NAME_ENTRY_COLUMNS)
                    == oldChar)
                    goto moveColumn;
                switch (GetNameEntryKeyCharacter(gNameEntry->cursorColumn
                                                 + gNameEntry->cursorRow * NAME_ENTRY_COLUMNS))
                {
                case NAME_ENTRY_KEY_PAGE:
                    gNameEntry->cursorColumn = 2;
                    break;
                case NAME_ENTRY_KEY_CANCEL:
                    gNameEntry->cursorColumn = 5;
                    break;
                case NAME_ENTRY_KEY_BACKSPACE:
                    gNameEntry->cursorColumn = 9;
                    break;
                case NAME_ENTRY_KEY_OK:
                    gNameEntry->cursorColumn = 13;
                    break;
                }
                cursorMoved = 1;
            }
            if (NAME_ENTRY_VERTICAL_KEYS & gKeyState->repeated)
            {
                if (KEY_DOWN & gKeyState->repeated)
                    gNameEntry->cursorRow = gNameEntry->cursorRow < 5 ? gNameEntry->cursorRow + 1 : 0;
                else if (gNameEntry->cursorRow == 0)
                    gNameEntry->cursorRow = 5;
                else
                    gNameEntry->cursorRow = gNameEntry->cursorRow - 1;
                cursorMoved = 1;
            }
        }
        if (gNameEntry->canCancel == 0
            && GetNameEntryKeyCharacter(gNameEntry->cursorColumn + gNameEntry->cursorRow * NAME_ENTRY_COLUMNS)
                   == NAME_ENTRY_KEY_CANCEL)
            goto retryMove;
        if (cursorMoved == 1)
            do
            {
                if (keyChar == NAME_ENTRY_KEY_PAGE || keyChar == NAME_ENTRY_KEY_CANCEL
                    || keyChar == NAME_ENTRY_KEY_BACKSPACE || keyChar == NAME_ENTRY_KEY_OK)
                {
                    i = 0;
                    if (keyChar != NAME_ENTRY_KEY_PAGE)
                    {
                        i = 1;
                        if (keyChar != NAME_ENTRY_KEY_CANCEL)
                        {
                            i = 2;
                            if (keyChar != NAME_ENTRY_KEY_BACKSPACE)
                                i = 3;
                        }
                    }
                    palette = i;
                    ((s32 (*)(void *, u16, s32))LoadPalette)(&gCommonSpritePalette, (palette + 16) << 5,
                                                             0x20);
                }
                gNameEntry->cursorColorTimer = 0x1E;
                gNameEntry->cursorColorDelay = 7;
                PlaySoundEffect(SOUND_CURSOR);
            } while (0);
        break;
    }
}

/*
 * Main step of the name entry screen: redraws the keyboard one row per frame while the page is
 * being switched, otherwise handles input when no dialogue is open.
 */
void UpdateNameEntryKeyboard(void)
{
    u8 redrawStep;
    u8 newPage;
    u8 row;

    if ((s32)(s8)gNameEntry->keyboardPage < 0)
    {
        redrawStep = gNameEntry->redrawStep;
        switch ((s32)redrawStep)
        {
        case 0:
            ResetStringCache(0);
        case 1:
        case 2:
        case 3:
        case 4:
            row = gNameEntry->redrawStep;
            DrawTextImmediately(
                NAME_ENTRY_KEYBOARD_TEXT_X, (s32)((row << 0x11) + 0x60000) >> 0x10, &gBg0TilemapBuffer,
                gNameEntryKeyboardRows[row + (1 & gNameEntry->keyboardPage) * NAME_ENTRY_CHARACTER_ROWS],
                NAME_ENTRY_TEXT_FLAGS, 0);
            break;
        case 5:
            newPage = 1 & gNameEntry->keyboardPage;
            gNameEntry->keyboardPage = newPage;
            if (newPage != 0)
                Decompress(&gNameEntryPage1KeyTiles, NAME_ENTRY_KEY_TILES_ADDR);
            else
                Decompress(&gNameEntryPage0KeyTiles, NAME_ENTRY_KEY_TILES_ADDR);
            ResetStringCache(0xB0);
            break;
        }
        gNameEntry->redrawStep = (u8)(gNameEntry->redrawStep + 1);
        RequestBg0TilemapUpdate();
        return;
    }
    if ((IsAnyEventActive() << 0x18) == 0)
        UpdateNameEntryInput();
}

/*
 * Animates the colours of the name entry cursors and of the selected special key, and draws the
 * key cursor, the text caret and a small 32x8 sprite above the name.
 */
void DrawNameEntryCursors(void)
{
    s32 keyChar;
    u32 colorIndex;
    s32 specialKeyIndex;
    u16 caretPos;
    s32 maxCaretPos;

    if (gNameEntry->areCursorsVisible != 0)
    {
        keyChar =
            GetNameEntryKeyCharacter(gNameEntry->cursorColumn + gNameEntry->cursorRow * NAME_ENTRY_COLUMNS);
        if (gNameEntry->cursorColorTimer > NAME_ENTRY_CURSOR_COLOR_CYCLE)
            gNameEntry->cursorColorTimer = 0;
        colorIndex = ((gNameEntry->cursorColorTimer / 4) & 15) * 2;
        LoadPaletteAlt((u16 *)(gNameEntryCursorCycleColors + colorIndex), NAME_ENTRY_KEY_PALETTE, 2);
        if (keyChar == NAME_ENTRY_KEY_PAGE || keyChar == NAME_ENTRY_KEY_CANCEL
            || keyChar == NAME_ENTRY_KEY_BACKSPACE || keyChar == NAME_ENTRY_KEY_OK)
        {
            specialKeyIndex = 0;
            if (keyChar != NAME_ENTRY_KEY_PAGE)
            {
                specialKeyIndex = 1;
                if (keyChar != NAME_ENTRY_KEY_CANCEL)
                {
                    specialKeyIndex = 2;
                    if (keyChar != NAME_ENTRY_KEY_BACKSPACE)
                        specialKeyIndex = 3;
                }
            }
            LoadPaletteAlt((u16 *)(gNameEntrySpecialKeyCycleColors + colorIndex),
                           ((specialKeyIndex + NAME_ENTRY_SPECIAL_KEY_COLOR_OFFSET) << 5) + 0xC, 2);
        }
        if (*(s16 *)&gNameEntry->cursorColorDelay != 0)
            gNameEntry->cursorColorDelay = gNameEntry->cursorColorDelay - 1;
        else
            *(u16 *)&gNameEntry->cursorColorTimer = *(u16 *)&gNameEntry->cursorColorTimer + 1;
        if (gNameEntry->caretColorTimer > NAME_ENTRY_CURSOR_COLOR_CYCLE)
            gNameEntry->caretColorTimer = 0;
        colorIndex = ((gNameEntry->caretColorTimer / 4) & 15) * 2;
        if (gNameEntry->caretX > gNameEntry->maxWidth - 2
            || gNameEntry->typedLength > gNameEntry->maxLength - 1)
        {
            LoadPaletteAlt((u16 *)((u8 *)gMissionMarkerCycleColors + colorIndex), NAME_ENTRY_CARET_PALETTE,
                           2);
        }
        else
        {
            LoadPaletteAlt((u16 *)(gNameEntryCursorCycleColors + colorIndex), NAME_ENTRY_CARET_PALETTE, 2);
        }
        if (*(s16 *)&gNameEntry->caretColorDelay != 0)
            gNameEntry->caretColorDelay = gNameEntry->caretColorDelay - 1;
        else
            *(u16 *)&gNameEntry->caretColorTimer = *(u16 *)&gNameEntry->caretColorTimer + 1;
        switch (keyChar)
        {
        case NAME_ENTRY_KEY_OK:
        case NAME_ENTRY_KEY_CANCEL:
        case NAME_ENTRY_KEY_BACKSPACE:
        case NAME_ENTRY_KEY_PAGE:
            break;
        default:
        {
            u8 *columnX = gNameEntryColumnX;

            DrawSprite((columnX[gNameEntry->cursorColumn] + NAME_ENTRY_KEY_CURSOR_OFFSET - gBg2ScrollX)
                           & NAME_ENTRY_SPRITE_COORD_MASK,
                       gNameEntryRowY[gNameEntry->cursorRow] + NAME_ENTRY_KEY_CURSOR_OFFSET,
                       &gNameEntryKeyCursorSprite, NAME_ENTRY_KEY_CURSOR_ATTR);
        }
        break;
        }
        caretPos = gNameEntry->caretX;
        maxCaretPos = gNameEntry->maxWidth - 8;
        if (caretPos > maxCaretPos)
            caretPos = (u16)maxCaretPos;
        DrawSprite((caretPos + gNameEntry->textColumn * 8 - gBg2ScrollX) & NAME_ENTRY_SPRITE_COORD_MASK,
                   NAME_ENTRY_CARET_Y, &gSprite8x8, NAME_ENTRY_CARET_SPRITE_ATTR);
    }
    DrawSprite((gNameEntry->textColumn * 8 - (gBg2ScrollX + 4)) & NAME_ENTRY_SPRITE_COORD_MASK,
               NAME_ENTRY_TOP_SPRITE_Y, &gSprite32x8, NAME_ENTRY_TOP_SPRITE_ATTR);
    AnimateArrowTiles();
}

/* Starts the task that draws the cursors of the name entry screen. */
void StartNameEntryCursorTask(void)
{
    CreateTask(&gNameEntryCursorScript, 0);
}

/*
 * Opens the dialogue that asks for a name, chosen by whether the name entry can be cancelled (0 =
 * no, 1 = yes).
 */
void ShowNameEntryPrompt(void)
{
    StartEvent(gNameEntryPromptDialogues[gNameEntry->canCancel]);
}

/*
 * Waits until the prompt dialogue is closed, then makes the name entry cursors visible and lets
 * the script continue.
 */
void WaitNameEntryPrompt(void)
{
    if ((IsAnyEventActive() << 0x18) == 0)
    {
        gNameEntry->areCursorsVisible++;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Opens the introduction dialogue shown before the keyboard slides in on the name entry screen. */
void ShowNameEntryIntroDialogue(void)
{
    StartEvent(&gNameEntryIntroDialogue);
}

/*
 * Waits until the introduction dialogue is closed, then starts the task that slides the keyboard
 * in.
 */
void WaitNameEntryIntroDialogue(void)
{
    if ((IsAnyEventActive() << 0x18) == 0)
    {
        CreateTaskGetIndex(&gNameEntrySlideInScript, 0);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Scrolls the name entry keyboard onto the screen, revealing its background column by column, and
 * moves the large portrait to the left edge; ends when both are in place.
 */
void SlideNameEntryKeyboardIn(void)
{
    u16 i;
    s32 j;
    s16 end;
    u16 v;

    gBg0ScrollX += NAME_ENTRY_SCROLL_STEP_IN;
    gBg2ScrollX = *(vu16 *)&gBg2ScrollX + NAME_ENTRY_SCROLL_STEP_IN;
    if (*(vu16 *)&gBg2ScrollX > NAME_ENTRY_KEYBOARD_SCROLL)
    {
        gBg0ScrollX = NAME_ENTRY_KEYBOARD_BG0_SCROLL;
        gBg2ScrollX = NAME_ENTRY_KEYBOARD_SCROLL;
    }

    i = 0;
    do
    {
        j = (((s32)(*(vu16 *)&gBg2ScrollX + NAME_ENTRY_SCROLL_OFFSET) >> 3) + 3)
            & NAME_ENTRY_SCROLL_COLUMN_MASK;
        end = j + 3;
        if (j < end)
        {
            do
            {
                gBg2TilemapBuffer[i * TILEMAP_WIDTH_TILES + j] =
                    gBg1TilemapBuffer[i * TILEMAP_WIDTH_TILES + j];
                j = (s32)(u16)(j + 1);
            } while (j < end);
        }
        i++;
    } while (i < TILEMAP_HEIGHT_TILES);

    RequestBg2TilemapUpdate();

    v = gNameEntry->portraitSlide;
    if ((s16)gNameEntry->portraitSlide <= NAME_ENTRY_PORTRAIT_X - 1)
        gNameEntry->portraitSlide = v + NAME_ENTRY_PORTRAIT_STEP_IN;
    else
        gNameEntry->portraitSlide = NAME_ENTRY_PORTRAIT_X;

    if (*(vu16 *)&gBg2ScrollX == NAME_ENTRY_KEYBOARD_SCROLL
        && gNameEntry->portraitSlide == NAME_ENTRY_PORTRAIT_X)
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Draws the large portrait, probably of the character who speaks, at x = 240 minus its slide
 * position.
 */
void DrawNameEntryPortrait(void)
{
    DrawSprite((NAME_ENTRY_PORTRAIT_X - gNameEntry->portraitSlide) & NAME_ENTRY_SPRITE_COORD_MASK, 0,
               &gCoPortraitSprite, NAME_ENTRY_PORTRAIT_ATTR);
}

/*
 * Sets the script jump flag, so that the introduction is skipped, if the skip setting is on or if
 * the name entry can be cancelled.
 */
void CheckSkipNameEntryIntro(void)
{
    if (gSkipNameEntryIntro != 0 || gNameEntry->canCancel != 0)
        gScriptCancelRequested = 1;
}

/*
 * Sets the script jump flag, so that the closing slide and dialogue are skipped, if the name entry
 * can be cancelled.
 */
void CheckSkipNameEntryOutro(void)
{
    if (gNameEntry->canCancel != 0)
        gScriptCancelRequested = 1;
}

/*
 * Scrolls the name entry keyboard off the screen while clearing its columns, moves the large
 * portrait back, then opens the closing dialogue.
 */
void SlideNameEntryKeyboardOut(void)
{
    struct NameEntry *entry;
    s32 column;

    gBg0ScrollX -= NAME_ENTRY_SCROLL_STEP_OUT;
    gBg2ScrollX -= NAME_ENTRY_SCROLL_STEP_OUT;
    entry = gNameEntry;
    if ((s32)(s16)entry->portraitSlide > NAME_ENTRY_PORTRAIT_MIN_X)
    {
        entry->portraitSlide = entry->portraitSlide - NAME_ENTRY_PORTRAIT_STEP_OUT;
    }
    else
    {
        entry->portraitSlide = NAME_ENTRY_PORTRAIT_MIN_X;
    }
    column = ((((s32)(*(vu16 *)&gBg2ScrollX + NAME_ENTRY_SCROLL_OFFSET)) >> 3) + 5)
             & NAME_ENTRY_SCROLL_COLUMN_MASK;
    FillTilemapRect(&gBg0TilemapBuffer, column, 0, 3, TILEMAP_HEIGHT_TILES, NAME_ENTRY_BLANK_TILE);
    FillTilemapRect(&gBg2TilemapBuffer, column, 0, 3, TILEMAP_HEIGHT_TILES, NAME_ENTRY_BLANK_TILE_BG2);
    RequestBg0TilemapUpdate();
    RequestBg2TilemapUpdate();
    if (column == 0)
    {
        StartEvent(&gNameEntryOutroDialogue);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Waits until the closing dialogue of the name entry screen is closed, then lets the script
 * continue.
 */
void WaitNameEntryOutroDialogue(void)
{
    if ((IsAnyEventActive() << 0x18) == 0)
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Resets the horizontal scroll of backgrounds 0 and 2 and ends the cursor, special key and
 * portrait tasks of the name entry screen.
 */
void EndNameEntryTasks(void)
{
    gBg0ScrollX = 0;
    gBg2ScrollX = 0;
    EndTaskByScript(&gNameEntryCursorScript);
    /* the special key script is ended three times, as in the original */
    EndTaskByScript(&gNameEntrySpecialKeyScript);
    EndTaskByScript(&gNameEntrySpecialKeyScript);
    EndTaskByScript(&gNameEntrySpecialKeyScript);
    EndTaskByScript(&gNameEntryPortraitScript);
}

/* Reserves the 0x6C bytes of working data of the name entry screen. */
void AllocateNameEntry(void)
{
    gNameEntry = AllocateMemory(NAME_ENTRY_SIZE);
}

/*
 * Starts the name entry screen without the possibility to cancel; destination is where the name
 * is written, maxCharacters its maximum length in full-width characters (two bytes each).
 */
void StartNameEntry(s32 destination, u8 maxCharacters)
{
    u8 characters;

    characters = maxCharacters;
    CreateTask(&gNameEntryScript, 0);
    gNameEntry->canCancel = 0;
    gNameEntry->maxCharacters = characters;
    gNameEntry->maxLength = characters * 2;
    gNameEntry->maxWidth = characters * 8;
    gNameEntry->destination = (u8 *)destination;
}

/*
 * Starts the name entry screen with the cancel key available and without introduction or closing
 * dialogue; destination is where the name is written, maxCharacters its maximum length in
 * full-width characters (two bytes each).
 */
void StartCancellableNameEntry(s32 destination, u8 maxCharacters)
{
    u8 characters;

    characters = maxCharacters;
    CreateTask(&gNameEntryScript, 0);
    gNameEntry->canCancel = 1;
    gNameEntry->maxCharacters = characters;
    gNameEntry->maxLength = characters * 2;
    gNameEntry->maxWidth = characters * 8;
    gNameEntry->destination = (u8 *)destination;
}

/* Frees the working data of the name entry screen. */
void FreeNameEntry(void)
{
    FreeMemory((s32)gNameEntry);
}

/* Returns 1 while the name entry screen task is running, otherwise 0. */
u32 IsNameEntryRunning(void)
{
    return FindTaskByScript(&gNameEntryScript) != NO_TASK;
}

/*
 * Sets the game mode to Field Training and starts a screen where the player may skip texts; its
 * script is not in the C code.
 */
void StartSkippableTextScreen(void)
{
    gGameState.gameMode = GAME_MODE_FIELD_TRAINING;
    ((s32 (*)(void *))CreateTask)(&gSkippableTextScreenTaskScript);
}
