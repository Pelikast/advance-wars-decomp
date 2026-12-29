/*
 * Name entry screen: keyboard characters, animated special key sprites, and the setup and editing
 * of the entered name.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "co.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "ai.h"
#include "sound.h"

#define NAME_ENTRY_KEY_COLUMNS 15

#define NAME_FIELD_CENTER_COLUMN 14 /* middle column of the 30 tile wide screen, less one */
#define SCREEN_TILES_WIDE        30
#define SCREEN_TILES_HIGH        20

#define SPRITE_X_MASK 0x1FF /* sprite x positions wrap every 512 pixels */

#define SPECIAL_KEY_NORMAL_SCALE     0x100
#define SPECIAL_KEY_SELECTED_SCALE   0x110
#define SPECIAL_KEY_PULSE_ANGLE_STEP 16 /* degrees added to the pulse angle each frame */

#define CIRCLE_DEGREES 360

#define PORTRAIT_SLIDE_START     0xA0 /* the portrait slides in from here */
#define PORTRAIT_SLIDE_OFFSCREEN 0xF0 /* further below the screen when the intro is skipped */

#define DIALOGUE_NONE    0
#define DIALOGUE_PROMPT  1 /* the name is asked again */
#define DIALOGUE_CONFIRM 2 /* the name is submitted */

extern u8 gNameEntryBackgroundSetup[];
extern u8 gNameEntryBlankCharacter;
extern u8 gNameEntryCancelableKeysPage0[];
extern u8 gNameEntryCancelableKeysPage1[];
extern u8 *gNameEntryConfirmScripts[];
extern u16 gNameEntryKeyboardTilemap[];
extern u8 gNameEntryKeysPage0[];
extern u8 gNameEntryKeysPage1[];
extern u8 gNameEntrySpecialKeyAnimations[];
extern u8 gNameEntrySpriteTiles[];
extern u16 gNameFieldLeftTilemap[];
extern u16 gNameFieldMiddleTilemap[];
extern u16 gNameFieldRightTilemap[];

/*
 * Returns the character of a keyboard key at an index (row * 15 + column), using the page and
 * the cancelable keys when cancel is available.
 */
u8 GetNameEntryKeyCharacter(u8 index)
{
    u8 *character;

    if (gNameEntry->canCancel != 0)
    {
        if (gNameEntry->keyboardPage != 0)
            character = index + gNameEntryCancelableKeysPage1;
        else
            character = index + gNameEntryCancelableKeysPage0;
    }
    else if (gNameEntry->keyboardPage == 0)
    {
        character = index + gNameEntryKeysPage0;
    }
    else
    {
        u8 *base = gNameEntryKeysPage1;

        character = index + base;
    }
    return *character;
}

/*
 * Saves the unscrolled x position of a special key sprite in its task, then shifts the sprite by
 * the background 2 scroll.
 */
void InitNameEntrySpecialKey(void)
{
    s16 x;
    s16 y;
    s16 *yPointer;
    s16 storedX;
    struct Task *task = &gTasks[gCurrentTask];

    yPointer = &x + 1;
    GetSpriteTaskPosition(gCurrentTask, &x, yPointer);
    storedX = x;
    task->work.nameEntrySpecialKey.originalX = storedX;
    x = (u16)((storedX - *(vu16 *)&gBg2ScrollX) & 0x1FF);
    SetSpriteTaskPosition(gCurrentTask, x, *yPointer);
}

/*
 * Makes a special key sprite pulse in size while the key cursor is on its character, and keeps it
 * aligned with the scrolling keyboard.
 */
void UpdateNameEntrySpecialKey(void)
{
    s16 x;
    s16 y;
    struct Task *task = &gTasks[gCurrentTask];
    s16 scale;
    u8 character;
    u32 isSelected;

    isSelected = 0;
    character = GetNameEntryKeyCharacter((u8)gNameEntry->cursorColumn
                                         + gNameEntry->cursorRow * NAME_ENTRY_KEY_COLUMNS);
    switch (task->work.nameEntrySpecialKey.keyKind)
    {
    case 0:
        if (character == 0x40)
            isSelected = 1;
        break;
    case 1:
        if (character == 0x24)
            isSelected = 1;
        break;
    case 2:
        if (character == 0x25)
            isSelected = 1;
        break;
    case 3:
        if (character == 0x23)
            isSelected = 1;
        break;
    }
    if (isSelected != 0)
    {
        task->work.nameEntrySpecialKey.baseScale = SPECIAL_KEY_SELECTED_SCALE;
        task->work.nameEntrySpecialKey.angle++;
    }
    else
    {
        task->work.nameEntrySpecialKey.baseScale = SPECIAL_KEY_NORMAL_SCALE;
        task->work.nameEntrySpecialKey.angle = 0;
    }
    /* the sine, scaled by 512, is added to the base scale */
    scale = task->work.nameEntrySpecialKey.baseScale
            + ((s32)(GetSin((s32)((s16)task->work.nameEntrySpecialKey.angle * SPECIAL_KEY_PULSE_ANGLE_STEP)
                            % CIRCLE_DEGREES)
                     << 0x10)
               >> 0x19);
    SetSpriteTaskScaleX(gCurrentTask, scale);
    SetSpriteTaskScaleY(gCurrentTask, scale);
    GetSpriteTaskPosition(gCurrentTask, &x, &y);
    x = (u16)((task->work.nameEntrySpecialKey.originalX - *(vu16 *)&gBg2ScrollX) & SPRITE_X_MASK);
    SetSpriteTaskPosition(gCurrentTask, x, y);
}

/*
 * Creates a special key sprite at a screen position with a tile and palette, for the given kind
 * of special key.
 */
void CreateNameEntrySpecialKey(u16 x, u16 y, u16 tiles, u16 palette, u8 keyKind)
{
    s8 taskIndex;

    taskIndex = CreateSpriteTaskFromSet(&gNameEntrySpecialKeyScript, 0, gNameEntrySpecialKeyAnimations, 0, 0);
    SetSpriteTaskTileAndPalette(taskIndex, tiles, palette);
    SetSpriteTaskPosition(taskIndex, (s16)x, (s16)y);
    gTasks[taskIndex].work.nameEntrySpecialKey.keyKind = keyKind;
    EnableSpriteTaskTransform(taskIndex);
    EnableSpriteTaskDoubleSize(taskIndex);
    SetSpriteTaskScaleX(taskIndex, SPECIAL_KEY_NORMAL_SCALE);
    SetSpriteTaskScaleY(taskIndex, SPECIAL_KEY_NORMAL_SCALE);
}

/*
 * Sets up the name entry screen: resets its data, copies in the existing name, draws the keyboard
 * and name field, loads the graphics and creates the special keys.
 */
void InitNameEntryScreen(void)
{
    s16 i;
    u8 *sourceName;
    u16 *tilemap;

    ResetStringCache(0);
    SetMainCallback(&UpdateMenuFrame + 1);
    SetVBlankCallback(&UpdateMenuVBlank + 1);
    SetupBackgrounds(gNameEntryBackgroundSetup);
    gNameEntry->cursorColumn = 0;
    gNameEntry->cursorRow = 0;
    gNameEntry->cursorColorTimer = 0;
    gNameEntry->cursorColorDelay = 0;
    gNameEntry->caretColorTimer = 0;
    gNameEntry->caretColorDelay = 0;
    gNameEntry->openDialogue = DIALOGUE_NONE;
    gNameEntry->textColumn = NAME_FIELD_CENTER_COLUMN - (gNameEntry->maxCharacters >> 1);
    gNameEntry->areCursorsVisible = 0;
    gNameEntry->portraitSlide = 0;
    gNameEntry->unused64 = 0;
    gNameEntry->keyboardPage = 0;
    LoadWindowGraphics(0);
    LoadCursorGraphics();
    LoadPalette(&gMapIconPalette, 0x140, 0x20);
    gBg0Cnt.tilemapSize = 1;
    gDispCnt.showBg1 = 0;
    FillTilemapRect(gBg1TilemapBuffer, 0, 0, SCREEN_TILES_WIDE, SCREEN_TILES_HIGH, 0x33F);
    if (gSkipNameEntryIntro != 0 || gNameEntry->canCancel != 0)
    {
        gBg0ScrollX = 0x1D9;
        gBg2ScrollX = 0x1D8;
        gNameEntry->portraitSlide = PORTRAIT_SLIDE_OFFSCREEN;
    }
    else
    {
        gBg0ScrollX = 0x139;
        gBg2ScrollX = 0x138;
        gNameEntry->portraitSlide = PORTRAIT_SLIDE_START;
    }
    ClearBg0TilemapBuffer();
    CopyMemory((s32)gBg0TilemapBuffer, 0x06007800, 0x800);
    ClearBg2TilemapBuffer();
    ClearBg3TilemapBuffer();
    DrawTextImmediately(6, 6, gBg0TilemapBuffer, gNameEntryKeyboardRows[0], 0x8000, 0);
    DrawTextImmediately(6, 8, gBg0TilemapBuffer, gNameEntryKeyboardRows[1], 0x8000, 0);
    DrawTextImmediately(6, 10, gBg0TilemapBuffer, gNameEntryKeyboardRows[2], 0x8000, 0);
    DrawTextImmediately(6, 12, gBg0TilemapBuffer, gNameEntryKeyboardRows[3], 0x8000, 0);
    DrawTextImmediately(6, 14, gBg0TilemapBuffer, gNameEntryKeyboardRows[4], 0x8000, 0);
    sourceName = gNameEntry->destination;
    for (i = 0; i < gNameEntry->maxLength; i++)
        gNameEntry->initialName[i] = sourceName[i];
    gNameEntry->initialName[i] = 0;
    TrimTrailingSpaces(gNameEntry->initialName);
    ClearEnteredName();
    for (i = 0; i < gNameEntry->maxLength && gNameEntry->initialName[i] != 0; i++)
        gNameEntry->typedName[i] = gNameEntry->initialName[i];
    gNameEntry->typedLength = i;
    DrawEnteredName(0);
    LoadMenuBackground_MenuBackground(0, 0, 0);
    CreateTaskGetIndex(&gMenuBackgroundScrollTaskScript, 0);
    Decompress(gNameEntrySpriteTiles, 0x06010000);
    Decompress(&gNameEntryPage0KeyTiles, 0x060103C0);
    LoadPalette(gNameEntryCursorCycleColors, 0x2E0, 0x20);
    LoadPalette(gNameEntryCursorCycleColors, 0x280, 0x20);
    LoadPalette(&gCommonSpritePalette, 0x200, 0x20);
    LoadPalette(&gCommonSpritePalette, 0x220, 0x20);
    LoadPalette(&gCommonSpritePalette, 0x240, 0x20);
    LoadPalette(&gCommonSpritePalette, 0x260, 0x20);
    LoadPalette(&gCommonSpritePalette, 0x2A0, 0x20);
    if (gSkipNameEntryIntro != 0 || gNameEntry->canCancel != 0)
        tilemap = gBg2TilemapBuffer;
    else
        tilemap = gBg1TilemapBuffer;
    DrawTilemapRect(tilemap, gNameFieldLeftTilemap, gNameEntry->textColumn - 1, 1, 0x8330);
    for (i = 0; i < gNameEntry->maxCharacters; i++)
        DrawTilemapRect(tilemap, gNameFieldMiddleTilemap, gNameEntry->textColumn + i, 1, 0x8330);
    DrawTilemapRect(tilemap, gNameFieldRightTilemap, gNameEntry->textColumn + i, 1, 0x8330);
    DrawTilemapRect(tilemap, gNameEntryKeyboardTilemap, 5, 5, 0x8330);
    RequestBg0TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
    LoadCoPortrait(0, 0x26, 6);
    CreateTaskGetIndex(&gNameEntryPortraitScript, 0);
    if (gNameEntry->canCancel != 0)
        CreateNameEntrySpecialKey(0x64, 0x8C, 0, 1, 1);
    CreateNameEntrySpecialKey(0x86, 0x8C, 8, 2, 2);
    CreateNameEntrySpecialKey(0xA8, 0x8C, 0x10, 3, 3);
    PlayMusic(0xCE);
}

/*
 * Writes the character of the key under the cursor at the end of the typed name, or over the
 * last character if the name is already at its maximum length.
 */
void TypeSelectedNameCharacter(void)
{
    u8 length;
    s16 row;
    u8 column;
    u8 character;
    u8 *name;

    length = gNameEntry->typedLength;
    if (!(length < gNameEntry->maxLength))
        length = gNameEntry->maxLength - 1;
    row = gNameEntry->cursorRow;
    column = gNameEntry->cursorColumn;
    character = GetNameEntryKeyCharacter((u8)(column + row * NAME_ENTRY_KEY_COLUMNS));
    name = gNameEntry->typedName;
    name[length] = character;
}

/*
 * Ends the typed name at its current length by writing a terminator, which cuts off anything
 * after it.
 */
void TerminateEnteredName(void)
{
    gNameEntry->typedName[gNameEntry->typedLength] = 0;
}

/* Fills the typed name with zeros, over its maximum length plus one. */
void ClearEnteredName(void)
{
    u8 i;

    for (i = 0; i < gNameEntry->maxLength + 1; i++)
        gNameEntry->typedName[i] = 0;
}

/*
 * Checks that the typed name has at least one non-blank character: if so starts the follow-up
 * dialogue script, otherwise shows the name prompt again and plays the error sound.
 */
s32 SubmitEnteredName(void)
{
    u8 count = 0;
    u8 i = 0;
    u8 limit;
    u8 *name;

    limit = gNameEntry->maxLength;
    for (; i < limit; i++)
    {
        name = gNameEntry->typedName;
        if (name[i] != gNameEntryBlankCharacter && name[i] != 0)
            count++;
    }
    if (count != 0)
    {
        gNameEntry->openDialogue = DIALOGUE_CONFIRM;
        StartEvent((s32)gNameEntryConfirmScripts[gNameEntry->canCancel]);
        PlaySoundEffect(0x71);
    }
    else
    {
        gNameEntry->openDialogue = DIALOGUE_PROMPT;
        ShowNameEntryPrompt();
        PlaySoundEffect(SOUND_ERROR);
    }
}
