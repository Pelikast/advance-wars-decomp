/*
 * Text printing: loading text tiles, drawing fixed-width text, and the text tasks that print
 * characters and handle their control codes.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "battle.h"
#include "menu.h"
#include "ai.h"
#include "sound.h"
#include "lib.h"

#define KEY_A_BIT     0x0001
#define KEY_START_BIT 0x0008

/* Layout of a text task and of the pending text state it is created from. */
struct TextState
{
    void *script;             /* 0x00 */
    void *command;            /* 0x04 */
    void (*updateFunction)(); /* 0x08 */
    void (*endFunction)();    /* 0x0c */
    u16 delay;                /* 0x10 */
    u16 isWaitingToRun;       /* 0x12 */
    u8 priority;              /* 0x14 */
    u8 filler15[3];           /* 0x15 */
    void *data;               /* 0x18 */
    u8 filler1C[2];           /* 0x1c */
    s16 timer;                /* 0x1e */
    u8 *text;                 /* 0x20 */
    u8 *nextText;             /* 0x24 */
    u16 *tilemap;             /* 0x28 */
    u16 tileAttr;             /* 0x2c */
    u16 color;                /* 0x2e */
    u8 startX;                /* 0x30 */
    u8 startY;                /* 0x31 */
    u8 cursorX;               /* 0x32 */
    u8 cursorY;               /* 0x33 */
    u16 tile;                 /* 0x34 */
    u16 startTile;            /* 0x36 */
    u8 playsSound;            /* 0x38 */
    u8 delayCounter;          /* 0x39 */
    u8 delaySpeed;            /* 0x3a */
    u8 filler3B;              /* 0x3b */
    void (*callback)(void);   /* 0x3c */
    u8 pixelOffset;           /* 0x40 */
};

/* Layout of the prompt, page wait and pause tasks created by the text control codes. */
struct TextPromptTask
{
    u8 filler00[0x18];
    void *position; /* 0x18 */
    u8 filler1C[2];
    s16 timer; /* 0x1e */
    u8 filler20[8];
    s32 startAddress;       /* 0x28 */
    void (*callback)(void); /* 0x2c */
};

/* Text task scripts and character tables used only by this file. */
extern u8 gInstantTextTaskScript;
extern u8 gTextPauseTaskScript;
extern u8 gTextPageWaitTaskScript;
extern u8 gTextPromptTaskScript;
extern u16 *gShiftJisCharacterTiles[];
extern u16 gKanjiCharacterTiles[];
extern struct TextState gPendingTextState;

/* Text script control codes. */
#define TEXT_CTRL_END          0x00
#define TEXT_CTRL_ICON         0x09
#define TEXT_CTRL_UNIT_PICTURE 0x0A
#define TEXT_CTRL_SPEED        0x0B
#define TEXT_CTRL_CLEAR        0x0C
#define TEXT_CTRL_NEW_LINE     0x0D
#define TEXT_CTRL_PAUSE        0x0E
#define TEXT_CTRL_PAGE         0x0F
#define TEXT_CTRL_PROMPT       0x14
#define TEXT_CTRL_INSERT_NAME  0x15
#define TEXT_CTRL_PROMPT_16    0x16
#define TEXT_CTRL_PROMPT_17    0x17
#define TEXT_CTRL_COLOR_0      0x80
#define TEXT_CTRL_COLOR_1      0x81
#define TEXT_CTRL_COLOR_2      0x82
#define TEXT_CTRL_COLOR_3      0x83

/* Optional parameter ranges following some control codes. */
#define TEXT_ICON_PARAM_FIRST         0x80
#define TEXT_ICON_PARAM_LAST          0x94
#define TEXT_UNIT_PICTURE_PARAM_FIRST 0x80
#define TEXT_UNIT_PICTURE_PARAM_LAST  0x81

/* Speed values of the speed control code: 1 to 9 frames, 0x80 = instant. */
#define TEXT_SPEED_INSTANT 0x80
#define TEXT_SPEED_1       0x81
#define TEXT_SPEED_2       0x82
#define TEXT_SPEED_3       0x83
#define TEXT_SPEED_4       0x84
#define TEXT_SPEED_5       0x85
#define TEXT_SPEED_6       0x86
#define TEXT_SPEED_7       0x87
#define TEXT_SPEED_8       0x88
#define TEXT_SPEED_9       0x89

/* Fixed-width text markers. */
#define TEXT_CHAR_C 0x43
#define TEXT_CHAR_M 0x4D
#define TEXT_CHAR_1 0x31
#define TEXT_CHAR_2 0x32

/* Shift-JIS table boundaries and tile offset masks. */
#define SHIFT_JIS_FIRST_CODE      0x8140
#define SHIFT_JIS_TABLE_1_END     0x8240
#define SHIFT_JIS_TABLE_2_END     0x8340
#define SHIFT_JIS_KANJI_TABLE_END 0x8398
#define SHIFT_JIS_TABLE_OFFSET    0x200
#define SHIFT_JIS_ROW_MASK        0xFFF8
#define SHIFT_JIS_COLUMN_MASK     0x0007

/* Tilemap geometry. */
#define TILEMAP_ROW_TILES 32

/* Constant tile bases and counters used by the text code. */
#define TEXT_ICON_TILE_0           0x9F75
#define TEXT_ICON_TILE_1           0x9F76
#define TEXT_ICON_TILE_2           0x9F77
#define TEXT_ICON_TILE_3           0x9F78
#define TEXT_M_ICON_TILE_0         0xA071
#define TEXT_M_ICON_TILE_1         0xA072
#define TEXT_M_ICON_TILE_2         0xA073
#define TEXT_M_ICON_TILE_3         0xA074
#define TEXT_PAUSE_FRAMES          10
#define TEXT_INSTANT_DELAY_COUNTER 0xFE

/* DMA copy of the text tiles to video memory. */
#define DMA3_BASE            0x040000D4
#define TEXT_TILES_DMA_DEST  0x06000000
#define TEXT_TILES_DMA_COUNT 0x2C00
#define DMA3_ENABLE_BIT      0x80000000

/* Text layout constants and task defaults. */
#define TEXT_CHAR_CELL_WIDTH  2
#define TEXT_CHAR_CELL_HEIGHT 2
#define TEXT_PROMPT_WIDTH     8
#define TEXT_TILES_PER_LINE   2

/* Tiles written at the bottom of a page. */
#define TEXT_PAGE_TILE_0 0x174
#define TEXT_PAGE_TILE_1 0xA1C9

/* Defaults of a new text state. */
#define TEXT_INITIAL_DELAY_COUNTER 0xFF
#define TEXT_DEFAULT_SPEED         2

/* Sound played with a character when the text is marked to beep. */
#define SOUND_TEXT_CHARACTER 0x70

/*
 * Copies the text tiles to video memory by DMA and resets the text skip state.
 */
void LoadTextTiles(void)
{
    vu32 *dma3 = (vu32 *)DMA3_BASE;

    dma3[0] = (u32)&gTextTiles;
    dma3[1] = TEXT_TILES_DMA_DEST;
    dma3[2] = DMA3_ENABLE_BIT | TEXT_TILES_DMA_COUNT;
    (void)dma3[2];
    gTextSkipState = 0;
}

/* Returns the tilemap address of the current drawing position of a text task. */
s32 GetTextCursorTilemapAddress(struct Task *task)
{
    struct TextState *state = (struct TextState *)task;

    return (s32)state->tilemap + state->cursorX * 2 + (state->cursorY << 6);
}

/* Returns the tilemap address of the starting position of a text task. */
s32 GetTextStartTilemapAddress(struct Task *task)
{
    struct TextState *state = (struct TextState *)task;

    return (s32)state->tilemap + state->startX * 2 + (state->startY << 6);
}

/*
 * Writes the Shift-JIS string text into a tilemap at tile x, y with attribute bits attr, using
 * ready-made character tiles; the codes C1 and C2 draw the first and second unit carried by the
 * selected unit, and M draws an icon.
 */
void DrawFixedWidthText(s32 x, s32 y, u16 *tilemap, u8 *text, u16 attr)
{
    u16 i = 0;
    u16 base = x + y * TILEMAP_ROW_TILES;
    struct Unit *unit;
    u16 hp;
    u16 shiftJisCode;
    u16 byteSwappedCode;
    u16 tileOffset;
    u16 rowStride;
    u16 *table;
    u16 *destination;
    u16 *source;

    while (*text != 0)
    {
        if (*text == TEXT_CTRL_UNIT_PICTURE)
        {
            if (text[1] == 0)
                break;
            text++;
            continue;
        }
        if (*text == TEXT_CHAR_C && text[1] == TEXT_CHAR_1)
        {
            unit = &gUnits[gSelectedUnit->cargo[0]];
            hp = DISPLAYED_HP(unit->hp);
            DrawUnitTiles(tilemap + (x + i) + y * TILEMAP_ROW_TILES, unit->type, gActiveArmyUnitBase,
                          unit->cargo[0], 0, hp, 0, 1);
            i += 2;
            text += 2;
        }
        else if (*text == TEXT_CHAR_C && text[1] == TEXT_CHAR_2)
        {
            unit = &gUnits[gSelectedUnit->cargo[1]];
            hp = DISPLAYED_HP(unit->hp);
            DrawUnitTiles(tilemap + (x + i) + y * TILEMAP_ROW_TILES, unit->type, gActiveArmyUnitBase,
                          unit->cargo[0], 0, hp, 0, 1);
            i += 2;
            text += 2;
        }
        else if (*text == TEXT_CHAR_M)
        {
            (tilemap + base)[i] = text[1] * 4 + TEXT_M_ICON_TILE_0;
            (tilemap + base)[i + 1] = text[1] * 4 + TEXT_M_ICON_TILE_1;
            (tilemap + base)[i + TILEMAP_ROW_TILES] = text[1] * 4 + TEXT_M_ICON_TILE_2;
            (tilemap + base)[i + TILEMAP_ROW_TILES + 1] = text[1] * 4 + TEXT_M_ICON_TILE_3;
            i += 2;
            text += 2;
        }
        else
        {
            shiftJisCode = text[1] | (text[0] << 8);
            byteSwappedCode = (text[1] << 8) | text[0];
            text += 2;
            tileOffset = ((shiftJisCode - SHIFT_JIS_FIRST_CODE) & SHIFT_JIS_ROW_MASK) * 2
                         + (shiftJisCode & SHIFT_JIS_COLUMN_MASK);
            rowStride = 8;
            if (shiftJisCode < SHIFT_JIS_TABLE_1_END)
                table = gShiftJisCharacterTiles[0];
            else
            {
                tileOffset -= SHIFT_JIS_TABLE_OFFSET;
                if (shiftJisCode < SHIFT_JIS_TABLE_2_END)
                    table = gShiftJisCharacterTiles[1];
                else
                {
                    tileOffset -= SHIFT_JIS_TABLE_OFFSET;
                    if (shiftJisCode < SHIFT_JIS_KANJI_TABLE_END)
                        table = gShiftJisCharacterTiles[2];
                    else
                    {
                        rowStride = 1;
                        table = gKanjiCharacterTiles;
                        do
                        {
                            if (byteSwappedCode == *table)
                                break;
                            table += 3;
                        } while (table < (u16 *)gProductionUnitOrder);
                        table++;
                        tileOffset = 0;
                    }
                }
            }
            destination = (u16 *)(i * 2 + (u32)(tilemap + base));
            source = (u16 *)(tileOffset * 2 + (u32)table);
            destination[0] = attr | source[0];
            destination[TILEMAP_ROW_TILES] = attr | source[rowStride];
            i++;
        }
    }
}

/*
 * Task function that counts down the pause timer and stops itself at zero; text printing waits
 * while this task exists.
 */
void UpdateTextPause(struct Task *task)
{
    s16 timer;

    timer = ((struct TextState *)task)->timer;
    if (timer == 0)
        ((struct TextState *)task)->updateFunction = NULL;
    ((struct TextState *)task)->timer--;
}

/*
 * Scans a text, skipping control codes and their parameters; returns FALSE if it contains code
 * 0x14 (one of the codes that open a prompt), TRUE otherwise.
 */
bool8 IsTextWithoutPrompt(u8 *text)
{
    while (*text != 0)
    {
        switch (*text)
        {
        case TEXT_CTRL_PROMPT:
            return FALSE;
        case TEXT_CTRL_PROMPT_16:
        case TEXT_CTRL_PROMPT_17:
            if (*text >= TEXT_CTRL_PROMPT_16 && *text <= TEXT_CTRL_PROMPT_17)
            {
                text++;
            }
            break;
        case TEXT_CTRL_UNIT_PICTURE:
            text++;
            if (*text >= TEXT_UNIT_PICTURE_PARAM_FIRST && *text <= TEXT_UNIT_PICTURE_PARAM_LAST)
            {
                text++;
            }
            break;
        case TEXT_CTRL_CLEAR:
        case TEXT_CTRL_NEW_LINE:
        case TEXT_CTRL_PAUSE:
        case TEXT_CTRL_PAGE:
        case TEXT_CTRL_INSERT_NAME:
        case TEXT_CTRL_COLOR_0:
        case TEXT_CTRL_COLOR_1:
        case TEXT_CTRL_COLOR_2:
        case TEXT_CTRL_COLOR_3:
            text++;
            break;
        case TEXT_CTRL_ICON:
            text++;
            if (*text >= TEXT_ICON_PARAM_FIRST && *text <= TEXT_ICON_PARAM_LAST)
            {
                text++;
            }
            break;
        default:
            text += 2;
            break;
        }
    }
    return TRUE;
}

/*
 * Sets the delay of a text task to 0 and its counter to a negative value, so the remaining text is
 * drawn without waiting between characters.
 */
void SetTextSpeedInstant(struct Task *task)
{
    struct TextState *state = (struct TextState *)task;

    state->delaySpeed = 0;
    state->delayCounter = TEXT_INSTANT_DELAY_COUNTER;
}

/*
 * Carries out the control code at the current place in the text state: colour, new line, new
 * page, pause, speed, inserted name, unit picture, icon and prompt. tilemapPos is the current
 * tilemap position; returns 0 at the end of the text, 1 for an ordinary character, 2 to stop
 * for this frame and 3 to go on.
 */
s16 ProcessTextControlCode(struct TextState *state, u16 *tilemapPos)
{
    struct TextPromptTask *promptTask;
    struct Unit *unit;
    u16 hp;
    u16 secondCargoUnitHp;

loop:
    switch (*state->text)
    {
    case TEXT_CTRL_COLOR_0:
    case TEXT_CTRL_COLOR_1:
    case TEXT_CTRL_COLOR_2:
    case TEXT_CTRL_COLOR_3:
        state->color = *state->text - TEXT_CTRL_COLOR_0;
        state->text++;
        goto loop;
    }
    switch (*state->text)
    {
    case TEXT_CTRL_END:
        if (state->nextText == NULL)
            return 0;
        state->text = state->nextText;
        state->nextText = NULL;
        return ProcessTextControlCode(state, tilemapPos);
    case TEXT_CTRL_INSERT_NAME:
        state->nextText = state->text + 1;
        state->text = gPlayerProgress;
        return ProcessTextControlCode(state, tilemapPos);
    case TEXT_CTRL_PROMPT:
    case TEXT_CTRL_PROMPT_16:
    case TEXT_CTRL_PROMPT_17:
        promptTask = (struct TextPromptTask *)CreateTask(&gTextPromptTaskScript, 0);
        promptTask->position = tilemapPos + 1;
        promptTask->startAddress = GetTextStartTilemapAddress((struct Task *)state);
        promptTask->callback = state->callback;
        if (*state->text == TEXT_CTRL_PROMPT_17)
            promptTask->timer = 1;
        else
            promptTask->timer = 0;
        state->text++;
        state->cursorX += TEXT_PROMPT_WIDTH;
        return 2;
    case TEXT_CTRL_NEW_LINE:
        state->cursorY += TEXT_CHAR_CELL_HEIGHT;
        state->cursorX = state->startX;
        state->tile += TEXT_TILES_PER_LINE;
        state->pixelOffset = 0;
        state->text++;
        return 3;
    case TEXT_CTRL_PAGE:
        tilemapPos[1] = TEXT_PAGE_TILE_0;
        tilemapPos[TILEMAP_ROW_TILES + 1] = TEXT_PAGE_TILE_1;
        state->text++;
        state->cursorX = state->startX;
        state->cursorY = state->startY;
        state->tile = state->startTile;
        state->pixelOffset = 0;
        promptTask = (struct TextPromptTask *)CreateTask(&gTextPageWaitTaskScript, 0);
        promptTask->position = tilemapPos + 1;
        promptTask->startAddress = GetTextStartTilemapAddress((struct Task *)state);
        promptTask->callback = state->callback;
        return 2;
    case TEXT_CTRL_CLEAR:
        state->text++;
        state->cursorX = state->startX;
        state->cursorY = state->startY;
        state->tile = state->startTile;
        state->pixelOffset = 0;
        ClearDialogueTextArea(GetTextStartTilemapAddress((struct Task *)state));
        state->callback();
        return 2;
    case TEXT_CTRL_PAUSE:
        state->text++;
        ((struct TextPromptTask *)CreateTask(&gTextPauseTaskScript, 0))->timer = TEXT_PAUSE_FRAMES;
        return 2;
    case TEXT_CTRL_SPEED:
        state->text++;
        switch (*state->text)
        {
        case TEXT_SPEED_INSTANT:
            SetTextSpeedInstant((struct Task *)state);
            state->text++;
            break;
        case TEXT_SPEED_1:
        case TEXT_SPEED_2:
        case TEXT_SPEED_3:
        case TEXT_SPEED_4:
        case TEXT_SPEED_5:
        case TEXT_SPEED_6:
        case TEXT_SPEED_7:
        case TEXT_SPEED_8:
        case TEXT_SPEED_9:
            state->delaySpeed = *state->text - TEXT_SPEED_INSTANT;
            state->delayCounter = 0;
            state->text++;
            break;
        }
        return 3;
    case TEXT_CTRL_UNIT_PICTURE:
        if (state->text[1] == TEXT_UNIT_PICTURE_PARAM_FIRST)
        {
            unit = &gUnits[gSelectedUnit->cargo[0]];
            if (unit->hp)
                hp = Div(unit->hp - 1, 10) + 1;
            else
                hp = 0;
            DrawUnitTiles(state->tilemap + state->cursorX + state->cursorY * TILEMAP_ROW_TILES, unit->type,
                          gActiveArmyUnitBase, unit->cargo[0], 0, hp, 0, 1);
            state->cursorX += TEXT_CHAR_CELL_WIDTH;
            state->text += 2;
            return 3;
        }
        else
        {
            unit = &gUnits[gSelectedUnit->cargo[1]];
            if (unit->hp)
                secondCargoUnitHp = Div(unit->hp - 1, 10) + 1;
            else
                secondCargoUnitHp = 0;
            DrawUnitTiles(state->tilemap + state->cursorX + state->cursorY * TILEMAP_ROW_TILES, unit->type,
                          gActiveArmyUnitBase, unit->cargo[0], 0, secondCargoUnitHp, 0, 1);
            state->cursorX += TEXT_CHAR_CELL_WIDTH;
            state->text += 2;
            return 3;
        }
    case TEXT_CTRL_ICON:
        tilemapPos[0] = state->text[1] * 4 + TEXT_ICON_TILE_0;
        tilemapPos[1] = state->text[1] * 4 + TEXT_ICON_TILE_1;
        tilemapPos[TILEMAP_ROW_TILES] = state->text[1] * 4 + TEXT_ICON_TILE_2;
        tilemapPos[TILEMAP_ROW_TILES + 1] = state->text[1] * 4 + TEXT_ICON_TILE_3;
        state->cursorX += TEXT_CHAR_CELL_WIDTH;
        state->text += 2;
        return 3;
    default:
        return 1;
    }
}

/*
 * Writes the current tile number of the text task and the next one, with its attribute bits, as
 * the upper and lower halves of a character at tilemap address map.
 */
void PlaceCharacterTiles(struct Task *task, u16 *map)
{
    struct TextState *state = (struct TextState *)task;
    u16 tile;
    s32 attr;

    tile = state->tile;
    attr = state->tileAttr;
    map[0] = (s16)(tile | attr);
    map[TILEMAP_ROW_TILES] = (s16)((tile + 1) | attr);
}

/*
 * Task function that prints a text character by character with its delay and control codes; A
 * shows the rest at once and Start, when allowed, clears the text and ends it.
 */
void UpdateTextPrinting(struct Task *task)
{
    struct TextState *state = (struct TextState *)task;
    s8 pauseTask;
    s8 pageWaitTask;
    s32 delay;
    s8 counter;
    s16 controlResult;
    s32 renderResult;

    pauseTask = FindTaskByScript(&gTextPauseTaskScript);
    if (pauseTask != -1)
        return;
    pageWaitTask = FindTaskByScript(&gTextPageWaitTaskScript);
    if (pageWaitTask != pauseTask)
        return;
    if (FindTaskByScript(&gTextPromptTaskScript) != pageWaitTask)
        return;
    if (((IsTextSkipAllowed() << 0x18) != 0) && (KEY_START_BIT & gKeyState->unfilteredPressed)
        && (gTextSkipState == 0))
    {
        gTextSkipState = 1;
        ClearDialogueTextArea(GetTextStartTilemapAddress((struct Task *)state));
        state->callback();
        EndTask(gCurrentTask);
        return;
    }
    if (KEY_A_BIT & gKeyState->unfilteredPressed)
    {
        SetTextSpeedInstant((struct Task *)state);
    }
    delay = state->delayCounter + 1;
    state->delayCounter = delay;
    counter = (s8)delay;
    if ((s32)counter < 0 || (s32)counter >= (s32)(s8)state->delaySpeed)
    {
        if ((s32)counter >= 0)
        {
            state->delayCounter = 0;
        }
        state->callback();
        while (1)
        {
            controlResult =
                ProcessTextControlCode(state, (u16 *)GetTextCursorTilemapAddress((struct Task *)state));
            switch (controlResult)
            {
            case 0:
                EndTask(gCurrentTask);
                return;
            default:
            case 1:
                if ((state->cursorX != state->startX) || (state->pixelOffset != 0))
                {
                    AdvanceTextPosition((struct Task *)state, 1);
                }
                renderResult =
                    RenderCharacterTiles(*state->text,
                                         (u16 *)((u8 *)((((u32)((*(s32 *)&gBg0Cnt) << 0x1C) >> 0x1E) << 0xE))
                                                 + ((state->tile << 5) + 0x06000000)),
                                         state->pixelOffset, state->color);
                if ((u32)state->pixelOffset <= 1U)
                {
                    PlaceCharacterTiles((struct Task *)state,
                                        (u16 *)GetTextCursorTilemapAddress((struct Task *)state));
                }
                if ((AdvanceTextPosition((struct Task *)state, renderResult) << 0x18) != 0)
                {
                    PlaceCharacterTiles((struct Task *)state,
                                        (u16 *)GetTextCursorTilemapAddress((struct Task *)state));
                }
                if (state->playsSound != 0)
                {
                    PlaySoundEffect(SOUND_TEXT_CHARACTER);
                }
                state->text = state->text + 1;
                /* fall through */
            case 3:
                if ((s32)(s8)state->delayCounter >= 0)
                {
                case 2:
                    return;
                }
                continue;
            }
        }
    }
}

/*
 * First step of the text task scripts: resets the text skip state if it is 2 and ends any page
 * wait or prompt task left from an earlier text.
 */
void EndTextPrompts(void)
{
    if (gTextSkipState == 2)
    {
        gTextSkipState = 0;
    }
    EndTaskByScript(&gTextPageWaitTaskScript);
    EndTaskByScript(&gTextPromptTaskScript);
}

/*
 * Copies the prepared text state (text, tilemap, position, tile, speed, callback) into the new
 * text task.
 */
void InitTextTaskFromPendingState(struct TextState *state)
{
    struct TextState *pending = &gPendingTextState;

    state->text = pending->text;
    state->nextText = pending->nextText;
    state->tilemap = pending->tilemap;
    state->tileAttr = pending->tileAttr;
    state->color = pending->color;
    state->startTile = pending->tile;
    state->tile = pending->tile;
    state->playsSound = pending->playsSound;
    state->startX = pending->startX;
    state->startY = pending->startY;
    state->cursorX = pending->cursorX;
    state->cursorY = pending->cursorY;
    state->delayCounter = pending->delayCounter;
    state->delaySpeed = pending->delaySpeed;
    state->callback = pending->callback;
    state->pixelOffset = pending->pixelOffset;
}

/*
 * Starts a text task that shows its text without delay between characters; parameters are x, y,
 * tilemap, text, tile attribute bits and first tile number; returns the task.
 */
struct Task *StartInstantText(s16 x, s16 y, s32 tilemap, s32 text, u16 tileAttr, u16 tile)
{
    struct TextState *obj = &gPendingTextState;

    gTextSkipState = 0;
    ((void (*)(void *, s16, s16, s32, s32, s32, s32))InitTextState)(obj, x, y, tilemap, text, tileAttr, tile);
    SetTextSpeedInstant((struct Task *)obj);
    return CreateTask(&gInstantTextTaskScript, 0);
}

/*
 * Same as StartInstantText, but its task script has a wait step where the other calls the printing
 * function directly, so the text seems to appear one frame later.
 */
struct Task *StartInstantTextNextFrame(s16 x, s16 y, s32 tilemap, s32 text, u16 tileAttr, u16 tile)
{
    struct TextState *obj = &gPendingTextState;

    gTextSkipState = 0;
    ((void (*)(void *, s16, s16, s32, s32, s32, s32))InitTextState)(obj, x, y, tilemap, text, tileAttr, tile);
    SetTextSpeedInstant((struct Task *)obj);
    return CreateTask(&gInstantTextNextFrameTaskScript, 0);
}

/*
 * Starts a text task that prints at the normal speed; parameters are x, y, tilemap, text, tile
 * attribute bits and first tile number; returns the task.
 */
s32 StartText(u16 x, u16 y, s32 tilemap, s32 text, s16 attr, s32 tile)
{
    s32 tileAsInt;
    u16 startTile;
    s32 taskAddress;

    startTile = (u16)tile;
    gTextSkipState = 0;
    tileAsInt = (s32)startTile;
    taskAddress = CreateTask(&gTextTaskScript, 0);
    ((s32 (*)(s32, s16, s16, s32, s32, s32, s32))InitTextState)(taskAddress, (s16)x, (s16)y, tilemap, text,
                                                                (s32)((u16)attr), (s32)startTile);
    return taskAddress;
}

/*
 * Fills a text state with position x, y, tilemap, text, attribute bits and first tile, plus the
 * default speed and tilemap update callback.
 */
void InitTextState(struct TextState *p, u16 x, u16 y, s32 tilemap, s32 text, s32 tileAttr, u16 tile)
{
    u8 zero;

    p->text = (u8 *)text;
    p->nextText = NULL;
    p->tilemap = (u16 *)tilemap;
    zero = 0;
    p->tileAttr = tileAttr;
    p->color = 0;
    p->tile = p->startTile = tile;
    p->playsSound = zero;
    p->startX = x;
    p->startY = y;
    p->cursorX = x;
    p->cursorY = y;
    p->delayCounter = 0xFF;
    p->delaySpeed = 2;
    p->callback = RequestBg0TilemapUpdate;
    p->pixelOffset = zero;
}

/* Returns 1 if any of the three kinds of text task is running, 0 otherwise. */
s32 IsTextTaskRunning(void)
{
    s32 count;

    count = FindTaskByScript(&gTextTaskScript) != -1;
    if (FindTaskByScript(&gInstantTextTaskScript) != -1)
        count++;
    if (FindTaskByScript(&gInstantTextNextFrameTaskScript) != -1)
        count++;
    return count > 0 ? 1 : 0;
}

/* Ends the first running task of each of the three kinds of text task. */
void EndTextTasks(void)
{
    EndTaskByScript(&gTextTaskScript);
    EndTaskByScript(&gInstantTextTaskScript);
    EndTaskByScript(&gInstantTextNextFrameTaskScript);
}
