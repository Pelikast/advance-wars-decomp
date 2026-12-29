/*
 * Event script commands: waiting, variable reads and writes, map scrolling and transitions,
 * unit creation, key override, and the dialogue window and portrait.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"
#include "sound.h"
#include "misc.h"

/*
 * One command of an event script: a command word, then three parameters whose meaning depends on
 * the command. Coordinates and unit types are 16-bit, while addresses and values are 32-bit.
 */
struct ScriptCommand
{
    u32 command; /* number of the command */
    u32 address; /* address, pointer or value, depending on the command */
    u16 param1;  /* x, pressed keys, CO or picture number, depending on the command */
    u16 param2;  /* y or picture number, depending on the command */
    union
    {
        u32 word;     /* value or address, depending on the command */
        s16 halfword; /* unit type of CreateUnitCommand */
    } param3;
};

/* Dialogue window variables used only here. */
extern u8 *gDialogueHBlankHandlers[];
extern u16 gDialogueSlideOffset;
extern u16 gDialogueWindowTilemap[];
extern u16 gDialogueUnusedValue;

/* Bitfield view of a background control register as one 32-bit word. */
struct BgControlWord
{
    u32 a : 2;
    u32 b : 2;
    u32 c : 28;
};

#define SOUND_PORTRAIT_OUT  0x73
#define SOUND_PORTRAIT_SWAP 0x72

#define DIALOGUE_PORTRAIT_SIZE        6
#define DIALOGUE_PORTRAIT_BLANK_TILE  0x174
#define DIALOGUE_PORTRAIT_TILE_BASE   0x1CC
#define DIALOGUE_PORTRAIT_TILE_OFFSET 0x7000
#define DIALOGUE_TILEMAP_ROW_SHIFT    5
#define ACTIVE_EVENT_COUNT            10

#define DIALOGUE_PORTRAIT_SLIDE_END 15

#define CO_PORTRAIT_BLANK        12
#define BG_TILESET_ADDRESS_SHIFT 14
#define VRAM_PORTRAIT_TILES      0x06003980
#define PORTRAIT_TILE_DATA_SIZE  0x480
#define PORTRAIT_PALETTE_ADDRESS 0x120
#define PORTRAIT_PALETTE_SIZE    0x20

#define DIALOGUE_WINDOW_SCROLL_BASE  0x70
#define DIALOGUE_WINDOW_SLIDE_LIMIT  0x2e
#define DIALOGUE_WINDOW_SLIDE_OFFSET 0x2f

#define BG_PALETTE_SHIFT             12
#define DIALOGUE_WINDOW_ATTRIBUTES   0x330
#define DIALOGUE_BG0_TILEMAP_BLOCK   12
#define DIALOGUE_BG2_TILEMAP_BLOCK   13
#define VRAM_DIALOGUE_WINDOW_TILEMAP 0x06006800
#define VRAM_DIALOGUE_TILEMAP        0x06006000
#define DIALOGUE_TILEMAP_SIZE        0x200

#define TEXT_TILE_X          7
#define DIALOGUE_TEXT_TILE_Y 1
#define BG0_TEXT_TILE_Y      15

#define DIALOGUE_ACTIVE_PLAYER_PALETTE 15
#define DIALOGUE_DEFAULT_PALETTE       8
#define DIALOGUE_PALETTE_SIZE          0x20

/* Turn state in which the active player can give orders. */
#define TURN_STATE_PLAYER_TURN 10

/* Window palette used when a command names no player: the fifth one. */
#define NO_PLAYER_PALETTE 5

/* Script that draws the extra event cursor; used by the show and hide cursor commands. */
extern struct ScriptCommand gEventCursorScript[];

/* One entry in the list of action scripts: an action number and the script it runs. */
struct ActionScriptEntry
{
    u8 action;
    u8 filler[3];
    u32 *script;
};

/* Last entry of the list of (action, script) pairs given to SetActionScriptsByEvent. */
#define ACTION_SCRIPT_LIST_END 0xFF

/* Action rule that runs a script when the action is tried. */
#define ACTION_RULE_RUN_SCRIPT 2

/* Event command: sets the event's delay from the command and moves to the next command. */
s32 WaitFramesCommand(s16 eventIndex)
{
    gActiveEvents[eventIndex].delay =
        ((struct ScriptCommand *)gActiveEvents[eventIndex].command)->param3.word;
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 0;
}

/*
 * Event command: calls the function given by the command with the event as parameter, then
 * moves to the next command. Returns 1 if the event is still active.
 */
s32 CallFunctionCommand(s16 eventIndex)
{
    void (*function)(struct Event *);

    function = (void (*)(struct Event *))((struct ScriptCommand *)gActiveEvents[eventIndex].command)->address;
    function(&gActiveEvents[eventIndex]);
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    if (gActiveEvents[eventIndex].script != NULL)
        return 1;
    return 0;
}

/* Per-frame wait function of an event: ends the wait once the started task has finished. */
void WaitForMapTransition(struct Event *event)
{
    u8 isRunning;

    isRunning = IsMapTransitionRunning();
    if (isRunning == 0)
        event->waitFunction = NULL;
}

/* Event command: sets the map number to the one of the compressed map data given by the command. */
s32 SetMapNumberCommand(s16 eventIndex)
{
    gGameState.mapNumber =
        FindMapNumberByData((s32)((struct ScriptCommand *)gActiveEvents[eventIndex].command)->address);
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 0;
}

/*
 * Event command: locks map input, starts the map transition for the current map and the command's
 * parameter, and makes the event wait for its end.
 */
s32 StartMapTransitionCommand(s16 eventIndex)
{
    gActiveEvents[eventIndex].waitFunction = (void (*)())((s32)&WaitForMapTransition + 1);
    LockMapInput();
    StartMapTransition(gGameState.mapNumber,
                       (s32)((struct ScriptCommand *)gActiveEvents[eventIndex].command)->address);
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 0;
}

/* Event command: marks the event as no longer active, ending its script. */
void EndEventCommand(s16 eventIndex)
{
    gActiveEvents[eventIndex].script = NULL;
}

/* Event command that does nothing and does not advance, keeping the script on it. */
s32 HoldEventCommand(void)
{
    return 0;
}

/* Event command: writes the 8-bit value given by the command to the address it gives. */
s32 SetByteCommand(s16 eventIndex)
{
    struct ScriptCommand *command = (struct ScriptCommand *)gActiveEvents[eventIndex].command;

    *(s8 *)command->address = (s8)command->param3.word;
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 1;
}

/* Event command: writes the 16-bit value given by the command to the address it gives. */
s32 SetHalfwordCommand(s16 eventIndex)
{
    struct ScriptCommand *command = (struct ScriptCommand *)gActiveEvents[eventIndex].command;

    *(s16 *)command->address = (s16)command->param3.word;
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 1;
}

/* Event command: writes the 32-bit value given by the command to the address it gives. */
s32 SetWordCommand(s16 eventIndex)
{
    struct ScriptCommand *command = (struct ScriptCommand *)gActiveEvents[eventIndex].command;

    *(s32 *)command->address = (s32)command->param3.word;
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 1;
}

/*
 * Event command: copies an 8-bit variable from the source address to the destination address
 * given by the command.
 */
s32 CopyByteCommand(s16 eventIndex)
{
    struct ScriptCommand *command = (struct ScriptCommand *)gActiveEvents[eventIndex].command;

    *(u8 *)command->address = *(u8 *)command->param3.word;
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 1;
}

/*
 * Event command: copies a 16-bit variable from the source address to the destination address
 * given by the command.
 */
s32 CopyHalfwordCommand(s16 eventIndex)
{
    struct ScriptCommand *command = (struct ScriptCommand *)gActiveEvents[eventIndex].command;

    *(u16 *)command->address = *(u16 *)command->param3.word;
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 1;
}

/*
 * Event command: copies a 32-bit variable from the source address to the destination address
 * given by the command.
 */
s32 CopyWordCommand(s16 eventIndex)
{
    struct ScriptCommand *command = (struct ScriptCommand *)gActiveEvents[eventIndex].command;

    *(s32 *)command->address = *(s32 *)command->param3.word;
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 1;
}

/* Per-frame wait function of an event: ends the wait once the map scrolling task is no longer running. */
void WaitForMapScroll(struct Event *event)
{
    if (FindTaskByScript(&gMapScrollTask) == -1)
        event->waitFunction = NULL;
}

/* Event command: scrolls the map to the cell given by the command and waits for the scrolling to end. */
s32 ScrollMapCommand(s16 eventIndex)
{
    struct ScriptCommand *command = (struct ScriptCommand *)gActiveEvents[eventIndex].command;

    ScrollMapToCell((s16)command->param1, (s16)command->param2);
    gActiveEvents[eventIndex].waitFunction = (void (*)())((s32)&WaitForMapScroll + 1);
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 0;
}

/* Event command: creates a unit of the given type at the given map cell. */
s32 CreateUnitCommand(s16 eventIndex)
{
    struct ScriptCommand *command = (struct ScriptCommand *)gActiveEvents[eventIndex].command;

    CreateUnitAndRefreshMap((s16)command->param1, (s16)command->param2, command->param3.halfword);
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 0;
}

/*
 * Event command: sets the keys pressed by the event and the event's delay, unless the player
 * skipped the text, then moves to the next command.
 */
bool8 PressKeysCommand(s16 eventIndex)
{
    if (gTextSkipState != 1)
    {
        gEventKeys = ((struct ScriptCommand *)gActiveEvents[eventIndex].command)->param1;
        gActiveEvents[eventIndex].delay =
            ((struct ScriptCommand *)gActiveEvents[eventIndex].command)->param3.word;
    }
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 0;
}

/* Turns on the replacement of the player's keys by the keys chosen by the event. */
void EnableEventKeyOverride(void)
{
    gEventKeyOverride = 1;
}

/* Turns off the replacement of the player's keys, giving control back to the player. */
void DisableEventKeyOverride(void)
{
    gEventKeyOverride = 0;
}

/* Event command: gives control of the keys back to the player and moves to the next command. */
s32 DisableEventKeyOverrideCommand(u16 eventIndex)
{
    DisableEventKeyOverride();
    gActiveEvents[(s16)eventIndex].command =
        ((struct ScriptCommand *)gActiveEvents[(s16)eventIndex].command) + 1;
    return 1;
}

/*
 * Event command: replaces the player's keys by those chosen by the event from now on, and moves to
 * the next command.
 */
s32 EnableEventKeyOverrideCommand(u16 eventIndex)
{
    EnableEventKeyOverride();
    gActiveEvents[(s16)eventIndex].command =
        ((struct ScriptCommand *)gActiveEvents[(s16)eventIndex].command) + 1;
    return 1;
}

/* Copies the slide offset of the dialogue window to the variable read by the screen line handlers. */
void CommitDialogueSlideOffset(void)
{
    gCommittedDialogueSlideOffset = gDialogueSlideOffset;
}

/*
 * Event command: stops all ten events except the one that runs it, removes the function called at
 * the end of a unit's move, and moves to the next command.
 */
s32 StopOtherEventsCommand(s16 eventIndex)
{
    u8 event;

    gUnitMoveEndFunction = 0;
    for (event = 0; event < ACTIVE_EVENT_COUNT; event++)
    {
        if (event != eventIndex)
            gActiveEvents[event].script = NULL;
    }
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 0;
}

/*
 * Script command: sets the CO and picture of the dialogue portrait and starts the slide out/slide
 * in animation with a sound effect; the change is passed over if the player skipped the text.
 */
bool8 ChangeDialoguePortraitCommand(s16 eventIndex)
{
    if (gTextSkipState != 1)
    {
        gDialogueSettings.portraitCo = ((struct ScriptCommand *)gActiveEvents[eventIndex].command)->param1;
        gDialogueSettings.portraitPicture =
            ((struct ScriptCommand *)gActiveEvents[eventIndex].command)->param2;
        gActiveEvents[eventIndex].counter = 0;
        gActiveEvents[eventIndex].waitFunction = (void (*)())SlideDialoguePortraitOut;
        PlaySoundEffect(SOUND_PORTRAIT_OUT);
    }
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 0;
}

/*
 * Draws the 6x6 tile portrait in the dialogue tilemap shifted left by shift columns, filling the
 * uncovered columns with a blank tile.
 */
void DrawShiftedDialoguePortrait(u8 shift)
{
    u8 row;
    u8 column;
    u16 tile;

    for (row = 0; row < DIALOGUE_PORTRAIT_SIZE; row++)
    {
        for (column = 0; column < DIALOGUE_PORTRAIT_SIZE; column++)
        {
            if (column + shift <= DIALOGUE_PORTRAIT_SIZE - 1)
                tile = column + DIALOGUE_PORTRAIT_TILE_BASE + shift + row * DIALOGUE_PORTRAIT_SIZE
                       - DIALOGUE_PORTRAIT_TILE_OFFSET;
            else
                tile = DIALOGUE_PORTRAIT_BLANK_TILE;
            gDialogueTilemapBuffer[column + (row << DIALOGUE_TILEMAP_ROW_SHIFT)] = tile;
        }
    }
    QueueDialogueTilemapCopy();
}

/*
 * Per-frame step of a script: decreases the portrait shift by one column and ends the wait when it
 * reaches 0.
 */
void SlideDialoguePortraitIn(struct Event *event)
{
    s32 shift;
    s32 remaining;

    shift = *(u16 *)&event->counter - 1;
    *(u16 *)&event->counter = shift;
    DrawShiftedDialoguePortrait((u8)shift);
    remaining = *(s16 *)&event->counter;
    if (remaining == 0)
    {
        *(u16 *)&event->counter = (u16)remaining;
        event->waitFunction = NULL;
    }
}

/*
 * Per-frame step of a script: increases the portrait shift by one column; at the end of the slide
 * it plays the portrait swap sound, loads the new portrait and switches to the slide in step.
 */
void SlideDialoguePortraitOut(struct Event *event)
{
    u32 shift;

    shift = *(u16 *)&event->counter + 1;
    *(u16 *)&event->counter = shift;
    DrawShiftedDialoguePortrait((u8)shift);
    if (*(u16 *)&event->counter == DIALOGUE_PORTRAIT_SLIDE_END)
    {
        PlaySoundEffect(SOUND_PORTRAIT_SWAP);
        LoadDialoguePortrait(gDialogueSettings.portraitCo, gDialogueSettings.portraitPicture);
        event->waitFunction = (void (*)())((s32)&SlideDialoguePortraitIn + 1);
    }
}

/*
 * Script command: changes the CO and picture of the dialogue portrait at once, without animation;
 * passed over if the player skipped the text.
 */
bool8 SetDialoguePortraitCommand(s16 eventIndex)
{
    if (gTextSkipState != 1)
    {
        gDialogueSettings.portraitCo = ((struct ScriptCommand *)gActiveEvents[eventIndex].command)->param1;
        gDialogueSettings.portraitPicture =
            ((struct ScriptCommand *)gActiveEvents[eventIndex].command)->param2;
        LoadDialoguePortrait(gDialogueSettings.portraitCo, gDialogueSettings.portraitPicture);
    }
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 0;
}

/*
 * Loads the tiles and palette of the portrait of CO co, picture number, for the dialogue window;
 * for the blank portrait the tiles are cleared instead.
 */
void LoadDialoguePortrait(u8 co, u8 picture)
{
    if (co == CO_PORTRAIT_BLANK)
    {
        QueueClear16(((u32)gBg0Cnt.tilesetBlock << BG_TILESET_ADDRESS_SHIFT) + VRAM_PORTRAIT_TILES,
                     PORTRAIT_TILE_DATA_SIZE);
    }
    else
    {
        Decompress(GetCoPortraitTiles(co, picture),
                   ((u32)gBg0Cnt.tilesetBlock << BG_TILESET_ADDRESS_SHIFT) + VRAM_PORTRAIT_TILES);
    }
    LoadPalette(GetCoPalette(co), PORTRAIT_PALETTE_ADDRESS, PORTRAIT_PALETTE_SIZE);
}

/*
 * Writes the 6x6 tile portrait in the dialogue tilemap, loads the graphics of CO co, picture
 * number, and queues the tilemap copy.
 */
void DrawDialoguePortrait(u8 co, u8 picture)
{
    u16 row;
    u16 column;

    for (row = 0; row < DIALOGUE_PORTRAIT_SIZE; row++)
    {
        for (column = 0; column < DIALOGUE_PORTRAIT_SIZE; column++)
        {
            gDialogueTilemapBuffer[column + (row << DIALOGUE_TILEMAP_ROW_SHIFT)] =
                column + DIALOGUE_PORTRAIT_TILE_BASE + row * DIALOGUE_PORTRAIT_SIZE
                - DIALOGUE_PORTRAIT_TILE_OFFSET;
        }
    }
    LoadDialoguePortrait(co, picture);
    QueueDialogueTilemapCopy();
}

/*
 * Per-frame step of a script: reduces the window offset by 4 pixels until 0, updating the scroll
 * values, then ends the wait.
 */
void SlideDialogueWindowIn(struct Event *event)
{
    s32 newOffset;
    s32 zero;

    newOffset = *(u16 *)&event->counter - 4;
    zero = 0;
    *(u16 *)&event->counter = newOffset;
    if ((s16)newOffset <= 0)
    {
        event->waitFunction = NULL;
        *(u16 *)&event->counter = zero;
    }
    gDialogueBg0ScrollY = -DIALOGUE_WINDOW_SCROLL_BASE - *(s16 *)&event->counter;
    gDialogueBg2ScrollY = gDialogueBg0ScrollY;
    gDialogueSlideOffset = *(u16 *)&event->counter;
    QueueDeferredCallback((s32)&CommitDialogueSlideOffset + 1);
}

/*
 * Script command: prepares the display settings, frame and CO portrait of the dialogue window and
 * starts sliding it in; command +8 is the CO, +0xA the picture (negative keeps the current one)
 * and +0xC the window position.
 */
s32 OpenDialogueWindowCommand(s16 eventIndex)
{
    gTextSkipState = 0;
    *(u16 *)&gDialogueBg0Cnt = 0;
    gDialogueUnusedValue = 0;
    gDialogueBg0Cnt.tilesetBlock = ((struct BgControlWord *)&gBg0Cnt)->b;
    gDialogueBg0Cnt.tilemapBlock = DIALOGUE_BG0_TILEMAP_BLOCK;
    gDialogueBg2Cnt.tilesetBlock = ((struct BgControlWord *)&gBg2Cnt)->b;
    gDialogueBg2Cnt.tilemapBlock = DIALOGUE_BG2_TILEMAP_BLOCK;
    *(u16 *)&gDialogueDispCnt = 0;
    gDialogueDispCnt.videoMode = 0;
    gDialogueDispCnt.linearSpriteTiles = 1;
    gDialogueDispCnt.showBg0 = 1;
    gDialogueDispCnt.showBg1 = 1;
    gDialogueDispCnt.showBg2 = 1;
    gDialogueDispCnt.showBg3 = 1;
    *(u16 *)&gDialogueBlendCnt = 0;
    gDialogueBlendWeightA = 0;
    gDialogueBlendWeightB = 0;
    gDialogueBlendBrightness = 0;

    gDialogueWindowVariant = ((struct ScriptCommand *)gActiveEvents[eventIndex].command)->param3.word;
    if ((s16)((struct ScriptCommand *)gActiveEvents[eventIndex].command)->param1 >= 0)
        gDialogueSettings.portraitCo = ((struct ScriptCommand *)gActiveEvents[eventIndex].command)->param1;
    if ((s16)((struct ScriptCommand *)gActiveEvents[eventIndex].command)->param2 >= 0)
        gDialogueSettings.portraitPicture =
            ((struct ScriptCommand *)gActiveEvents[eventIndex].command)->param2;

    StartHBlankHandlerDeferred(gDialogueHBlankHandlers[(s16) * (vu16 *)&gDialogueWindowVariant]);
    if (gDialogueWindowDrawFunction != NULL)
        ((void (*)(void))gDialogueWindowDrawFunction)();
    else
        DrawTilemapRect(
            gDialogueWindowTilemapBuffer, gDialogueWindowTilemap, 0, 0,
            (u16)((gDialogueSettings.paletteNumber << BG_PALETTE_SHIFT) | DIALOGUE_WINDOW_ATTRIBUTES));
    QueueCopy(gDialogueWindowTilemapBuffer, (void *)VRAM_DIALOGUE_WINDOW_TILEMAP, DIALOGUE_TILEMAP_SIZE);
    ClearDialogueTilemap();
    DrawDialoguePortrait(gDialogueSettings.portraitCo, gDialogueSettings.portraitPicture);

    gActiveEvents[eventIndex].counter = DIALOGUE_WINDOW_SLIDE_OFFSET;
    gDialogueSlideOffset = DIALOGUE_WINDOW_SLIDE_OFFSET;
    QueueDeferredCallback((s32)&CommitDialogueSlideOffset + 1);
    gActiveEvents[eventIndex].waitFunction = (void (*)())((s32)&SlideDialogueWindowIn + 1);
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 0;
}

/*
 * Reinstalls the horizontal blank handler of the current dialogue window position and restarts the
 * sound output.
 */
void ResumeDialogueWindowDisplay(void)
{
    StartHBlankHandlerDeferred(gDialogueHBlankHandlers[(s16) * (vu16 *)&gDialogueWindowVariant]);
    ResumeSoundOutput();
}

/* Stops the horizontal blank handler used by the dialogue window and suspends the sound output. */
void SuspendDialogueWindowDisplay(void)
{
    StopHBlankHandlerDeferred();
    SuspendSoundOutput();
}

/*
 * Per-frame step of a script: increases the window offset by 4 pixels; at the end of the slide it
 * ends the wait and stops the horizontal blank handler.
 */
void SlideDialogueWindowOut(struct Event *event)
{
    s32 newOffset;

    newOffset = *(u16 *)&event->counter + 4;
    *(u16 *)&event->counter = newOffset;
    if ((s16)newOffset > DIALOGUE_WINDOW_SLIDE_LIMIT)
    {
        event->waitFunction = NULL;
        StopHBlankHandlerDeferred();
        return;
    }
    gDialogueBg0ScrollY = -DIALOGUE_WINDOW_SCROLL_BASE - *(s16 *)&event->counter;
    gDialogueBg2ScrollY = gDialogueBg0ScrollY;
    gDialogueSlideOffset = *(u16 *)&event->counter;
    QueueDeferredCallback((s32)&CommitDialogueSlideOffset + 1);
}

/* Script command: resets the text skipping state and starts sliding the dialogue window out. */
s32 CloseDialogueWindowCommand(s16 eventIndex)
{
    gTextSkipState = 0;
    gActiveEvents[eventIndex].counter = 0;
    gActiveEvents[eventIndex].waitFunction = (void (*)())((s32)&SlideDialogueWindowOut + 1);
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 0;
}

/* Queues the copy of the dialogue text and portrait tilemap to video memory. */
void QueueDialogueTilemapCopy(void)
{
    QueueCopy(gDialogueTilemapBuffer, (void *)VRAM_DIALOGUE_TILEMAP, DIALOGUE_TILEMAP_SIZE);
}

/* Per-frame step of a script: ends the wait once no text task is running. */
void WaitForTextEnd(struct Event *event)
{
    s16 isRunning;

    isRunning = IsTextTaskRunning();
    if (isRunning == 0)
        event->waitFunction = NULL;
}

/*
 * Script command: prints the text at command +4 in the dialogue window and waits for its end;
 * passed over if the player skipped the text, unless the text contains a prompt.
 */
s32 PrintDialogueTextCommand(s16 eventIndex)
{
    void *result;

    if (!IsTextWithoutPrompt((u8 *)((struct ScriptCommand *)gActiveEvents[eventIndex].command)->address))
        gTextSkipState = 2;
    if (gTextSkipState != 1)
    {
        result = ((void *(*)(s32, s32, void *, s32, s32, s32))StartText)(
            TEXT_TILE_X, DIALOGUE_TEXT_TILE_Y, gDialogueTilemapBuffer,
            (s32)((struct ScriptCommand *)gActiveEvents[eventIndex].command)->address,
            (s32)(u16)(gDialogueSettings.paletteNumber << BG_PALETTE_SHIFT), 0x100);
        *(u32 *)((u8 *)result + 0x3c) = (u32)&QueueDialogueTilemapCopy + 1;
        *(u8 *)((u8 *)result + 0x38) = 1;
        gActiveEvents[eventIndex].waitFunction = (void (*)())((s32)&WaitForTextEnd + 1);
    }
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 0;
}

/*
 * Script command: same as the dialogue text command, but prints in the ordinary background 0
 * tilemap.
 */
s32 PrintBg0DialogueTextCommand(s16 eventIndex)
{
    void *result;

    if (!IsTextWithoutPrompt((u8 *)((struct ScriptCommand *)gActiveEvents[eventIndex].command)->address))
        gTextSkipState = 2;
    if (gTextSkipState != 1)
    {
        result = ((void *(*)(s32, s32, void *, s32, s32, s32))StartText)(
            TEXT_TILE_X, BG0_TEXT_TILE_Y, gBg0TilemapBuffer,
            (s32)((struct ScriptCommand *)gActiveEvents[eventIndex].command)->address,
            (s32)(u16)(gDialogueSettings.paletteNumber << BG_PALETTE_SHIFT), 0x100);
        *(u32 *)((u8 *)result + 0x3c) = (u32)&RequestBg0TilemapUpdate + 1;
        *(u8 *)((u8 *)result + 0x38) = 1;
        gActiveEvents[eventIndex].waitFunction = (void (*)())((s32)&WaitForTextEnd + 1);
    }
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 0;
}

/*
 * Script command: prints in the dialogue window the text whose address is stored in the running
 * script itself and waits for its end.
 */
s32 PrintEventTextCommand(s16 eventIndex)
{
    void *result;

    result = ((void *(*)(s32, s32, void *, s32, s32, s32))StartText)(
        TEXT_TILE_X, DIALOGUE_TEXT_TILE_Y, gDialogueTilemapBuffer, (s32)gActiveEvents[eventIndex].text,
        (s32)(u16)(gDialogueSettings.paletteNumber << BG_PALETTE_SHIFT), 0x100);
    *(u32 *)((u8 *)result + 0x3c) = (u32)&QueueDialogueTilemapCopy + 1;
    *(u8 *)((u8 *)result + 0x38) = 1;
    gActiveEvents[eventIndex].waitFunction = (void (*)())((s32)&WaitForTextEnd + 1);
    gActiveEvents[eventIndex].command = ((struct ScriptCommand *)gActiveEvents[eventIndex].command) + 1;
    return 0;
}

/*
 * Script command: shows the map information panel, and turns off color blending and the hardware
 * windows.
 */
s32 ShowMapInfoPanelCommand(u16 eventIndex)
{
    gGameState.showsMapInfoPanel = 1;
    ResetBlendAndWindows();
    gActiveEvents[(s16)eventIndex].command =
        ((struct ScriptCommand *)gActiveEvents[(s16)eventIndex].command) + 1;
    return 1;
}

/*
 * Script command: hides the map information panel, and turns off color blending and the hardware
 * windows.
 */
s32 HideMapInfoPanelCommand(u16 eventIndex)
{
    gGameState.showsMapInfoPanel = 0;
    ResetBlendAndWindows();
    gActiveEvents[(s16)eventIndex].command =
        ((struct ScriptCommand *)gActiveEvents[(s16)eventIndex].command) + 1;
    return 1;
}

/*
 * Script command: makes the dialogue window use background palette 15 and loads the window colours
 * of the active player's army there.
 */
s32 UseActivePlayerDialoguePaletteCommand(u16 eventIndex)
{
    s32 palette;
    u8 *base;

    gDialogueSettings.paletteNumber = (palette = DIALOGUE_ACTIVE_PLAYER_PALETTE);
    base = ((gPlayers[gActivePlayer].army - 1) << 5) + &gArmyWindowPalettes;
    LoadPalette(base, palette << 5, DIALOGUE_PALETTE_SIZE);
    gActiveEvents[(s16)eventIndex].command =
        ((struct ScriptCommand *)gActiveEvents[(s16)eventIndex].command) + 1;
    return 1;
}

/*
 * Script command: makes the dialogue window use background palette 8 again and reloads the active
 * player's army colours in palette 11.
 */
s32 UseDefaultDialoguePaletteCommand(u16 eventIndex)
{
    gDialogueSettings.paletteNumber = DIALOGUE_DEFAULT_PALETTE;
    LoadPlayerArmyPalette(gActivePlayer);
    gActiveEvents[(s16)eventIndex].command =
        ((struct ScriptCommand *)gActiveEvents[(s16)eventIndex].command) + 1;
    return 1;
}

/*
 * Script command: loads into the current dialogue palette the window colours of the army of the
 * player named by the command. No player selects the fifth palette.
 */
s32 LoadPlayerDialoguePaletteCommand(s16 eventId)
{
    struct ScriptCommand *command = gActiveEvents[eventId].command;
    s32 army;

    if ((s16)command->param1 == 0)
        army = NO_PLAYER_PALETTE;
    else
        army = gPlayers[(s16)command->param1].army;
    LoadPalette((s32)((army - 1) * DIALOGUE_PALETTE_SIZE + &gArmyWindowPalettes),
                gDialogueSettings.paletteNumber * DIALOGUE_PALETTE_SIZE, DIALOGUE_PALETTE_SIZE);
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 1;
}

/* Script command: loads the window colours of the active player's army. */
s32 LoadActivePlayerWindowPaletteCommand(u16 eventId)
{
    LoadWindowPalette(gActivePlayer);
    gActiveEvents[(s16)eventId].command = (struct ScriptCommand *)gActiveEvents[(s16)eventId].command + 1;
    return 1;
}

/*
 * Script command: waits until the turn state allows the player in turn to act, then advances.
 */
s32 WaitForTurnPlayStartCommand(u16 eventId)
{
    if (gTurnState != TURN_STATE_PLAYER_TURN)
        return 0;

    gActiveEvents[(s16)eventId].command = (struct ScriptCommand *)gActiveEvents[(s16)eventId].command + 1;
    return 1;
}

/*
 * Script command: waits until the turn state no longer allows the player in turn to act, then
 * advances.
 */
s32 WaitForTurnPlayEndCommand(u16 eventId)
{
    if (gTurnState == TURN_STATE_PLAYER_TURN)
        return 0;

    gActiveEvents[(s16)eventId].command = (struct ScriptCommand *)gActiveEvents[(s16)eventId].command + 1;
    return 1;
}

/*
 * Script command: calls the function named by the command with the command's value, then
 * advances. Returns 1 while the script is still active, 0 once it has ended.
 */
s32 CallFunctionCommand_EventCommands(s16 eventId)
{
    struct ScriptCommand *command = gActiveEvents[eventId].command;
    s32 (*function)(s32) = (s32 (*)(s32))command->address;

    function(command->param3.word);
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    if (gActiveEvents[eventId].script != 0)
        return 1;
    return 0;
}

/*
 * Per-frame step of a script: ends the wait when the player in turn can act, it is the awaited
 * player and the awaited day has come.
 */
void WaitForPlayerDay(void *event)
{
    if (gTurnState == TURN_STATE_PLAYER_TURN
        && ((s32) * (s16 *)((u8 *)event + 0x12) < 0 || gCurrentDay == (u16) * (s32 *)((u8 *)event + 0x12))
        && gActivePlayer == *(u8 *)((u8 *)event + 0x11))
    {
        ((struct Event *)event)->waitFunction = 0;
    }
}

/*
 * Script command: waits for the turn of the named player on the named day; a negative day means
 * any day. The command's pointer is reloaded for each field, as the original code does.
 */
s32 WaitForPlayerDayCommand(s16 eventId)
{
    gActiveEvents[eventId].awaitedPlayer = ((struct ScriptCommand *)gActiveEvents[eventId].command)->param1;
    gActiveEvents[eventId].awaitedDay = ((struct ScriptCommand *)gActiveEvents[eventId].command)->param2;
    gActiveEvents[eventId].waitFunction = WaitForPlayerDay;
    gActiveEvents[eventId].waitFunction(&gActiveEvents[eventId]);
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 0;
}

/*
 * Per-frame step of a script: ends the wait when player 1's phase is active and the awaited CO
 * Power is in effect.
 */
void WaitForCoPower(struct Event *event)
{
    if (gTurnState == TURN_STATE_PLAYER_TURN && (IsCoPowerActive(event->awaitedPlayer) << 0x10) != 0
        && gActivePlayer == 1)
    {
        event->waitFunction = 0;
    }
}

/*
 * Script command: waits for a turn of player 1 during which the named player's CO Power is active.
 */
s32 WaitForCoPowerCommand(s16 eventId)
{
    gActiveEvents[eventId].awaitedPlayer = ((struct ScriptCommand *)gActiveEvents[eventId].command)->param1;
    gActiveEvents[eventId].waitFunction = WaitForCoPower;
    gActiveEvents[eventId].waitFunction(&gActiveEvents[eventId]);
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 0;
}

/*
 * Script command: sets the function that draws the dialogue window in place of the standard frame
 * when the window opens.
 */
s32 SetDialogueWindowDrawFunctionCommand(s16 eventId)
{
    s32 *drawFunction = &gDialogueWindowDrawFunction;
    struct ScriptCommand *command = gActiveEvents[eventId].command;

    *drawFunction = (s32)command->address;
    gActiveEvents[eventId].command = command + 1;
    return 0;
}

/*
 * Script command: installs the function named by the command as the per-frame step of the script,
 * which stays on hold until that function clears itself.
 */
s32 SetWaitFunctionCommand(s16 eventId)
{
    gActiveEvents[eventId].waitFunction =
        (void (*)())((struct ScriptCommand *)gActiveEvents[eventId].command)->address;
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 0;
}

/*
 * Script command: holds the script until one of the keys in the command's mask is newly pressed,
 * then calls the command's function and turns on the event key override.
 */
s32 WaitForKeysCommand(s16 eventId)
{
    struct ScriptCommand *command = gActiveEvents[eventId].command;
    s32 (*function)() = (s32 (*)())command->address;

    if (command->param3.word & gKeyState->unfilteredPressed)
    {
        function();
        EnableEventKeyOverride();
        gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    }
    return 0;
}

/* Script command: continues the script at the address given by the command. */
s16 JumpCommand(s16 eventId)
{
    struct ScriptCommand *command = gActiveEvents[eventId].command;

    gActiveEvents[eventId].command = (void *)command->address;
    return 1;
}

/*
 * Script command: calls the condition function named by the command and jumps to its address if
 * it returns nonzero; otherwise advances to the next command.
 */
s16 JumpIfCommand(s16 eventId)
{
    s32 completed;

    if (((s16 (*)())((struct ScriptCommand *)gActiveEvents[eventId].command)->param3.word)() == 0)
    {
        gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
        completed = 1;
    }
    else
    {
        completed = JumpCommand(eventId);
    }
    return completed;
}

/*
 * Script command: sets who controls the named player, in both the game state and the player
 * structure.
 */
u8 SetPlayerControllerCommand(s16 eventId)
{
    u8 player = ((struct ScriptCommand *)gActiveEvents[eventId].command)->param1;

    gGameState.controllers[player] = ((struct ScriptCommand *)gActiveEvents[eventId].command)->param2;
    gPlayers[player].controller = ((struct ScriptCommand *)gActiveEvents[eventId].command)->param2;
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 1;
}

/* Script command: sets the conditions that defeat a player (bit mask). */
s32 SetDefeatConditionsCommand(s16 eventId)
{
    gGameState.defeatConditions = ((struct ScriptCommand *)gActiveEvents[eventId].command)->param1;
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 1;
}

/* Script command: gives a CO to the named player, without redrawing anything. */
s32 SetPlayerCoCommand(s16 eventId)
{
    struct ScriptCommand *command = gActiveEvents[eventId].command;
    u8 player = command->param1;

    gPlayers[player].co = command->param2;
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 1;
}

/*
 * Script command: sets the CO number of the dialogue portrait without redrawing.
 */
s32 SetDialogueCoCommand(s16 eventId)
{
    gDialogueSettings.portraitCo = ((struct ScriptCommand *)gActiveEvents[eventId].command)->param2;
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 1;
}

/*
 * Script command: empties the list of action rules and makes 0 the default rule for every action;
 * whether 0 allows or forbids is not seen here.
 */
s32 ResetActionRulesTo0Command(u16 eventId)
{
    ResetActionRules(0);
    gActiveEvents[(s16)eventId].command = (struct ScriptCommand *)gActiveEvents[(s16)eventId].command + 1;
    return 1;
}

/*
 * Script command: empties the list of action rules and makes 1 the default rule for every action;
 * whether 1 allows or forbids is not seen here.
 */
s32 ResetActionRulesTo1Command(u16 eventId)
{
    ResetActionRules(1);
    gActiveEvents[(s16)eventId].command = (struct ScriptCommand *)gActiveEvents[(s16)eventId].command + 1;
    return 1;
}

/*
 * Script command: gives rule 0 to every action in the list named by the command; whether 0 allows
 * or forbids is not seen here.
 */
s32 SetActionRulesTo0Command(s16 eventId)
{
    struct ScriptCommand *command = gActiveEvents[eventId].command;

    ((s32 (*)(s8, s32, s32))SetActionRules)(0, command->address, 0);
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 1;
}

/*
 * Script command: gives rule 1 to every action in the list named by the command; whether 1 allows
 * or forbids is not seen here.
 */
s32 SetActionRulesTo1Command(s16 eventId)
{
    struct ScriptCommand *command = gActiveEvents[eventId].command;

    ((s32 (*)(s32, u32, s32))SetActionRules)(1, command->address, 0);
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 1;
}

/* Empty function with no known caller. */
void nullsub_8018064(void)
{
}

/*
 * Empty function placed in the event command table; it does nothing, does not advance the event
 * and returns no value.
 */
void nullsub_8018068(void)
{
}

/*
 * Event command: reads a list of (action number, script) pairs ended by 0xFF and gives each action
 * the rule that runs its script, so that trying the action starts it.
 */
s32 SetActionScriptsByEvent(s16 eventId)
{
    struct ScriptCommand *command = gActiveEvents[eventId].command;
    struct ActionScriptEntry *entry = (struct ActionScriptEntry *)command->address;

    while (entry->action != ACTION_SCRIPT_LIST_END)
    {
        SetActionRule(ACTION_RULE_RUN_SCRIPT, entry->action, (s32)entry->script);
        entry++;
    }
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 1;
}

/* Event command: places the map cursor at the x and y given in the command. */
s32 SetCursorPositionByEvent(s16 eventId)
{
    gCursorPosition.value.cell.x = ((struct ScriptCommand *)gActiveEvents[eventId].command)->param1;
    gCursorPosition.value.cell.y = ((struct ScriptCommand *)gActiveEvents[eventId].command)->param2;
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 0;
}

/* Event command: moves the map cursor by the x and y offsets given in the command. */
s32 MoveCursorByEvent(s16 eventId)
{
    gCursorPosition.value.cell.x += ((struct ScriptCommand *)gActiveEvents[eventId].command)->param1;
    gCursorPosition.value.cell.y += ((struct ScriptCommand *)gActiveEvents[eventId].command)->param2;
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 0;
}

/*
 * Per-frame function of the event cursor script: draws a cursor at the map pixel position given
 * by the command stored in the event, corrected for map scrolling.
 */
void DrawEventCursor(struct Event *event)
{
    struct ScriptCommand *command = (struct ScriptCommand *)event->text;

    DrawCursorSprite((s16)(command->param1 - gMap->scrollX), (s16)(command->param2 - gMap->scrollY),
                     command->param3.halfword);
}

/*
 * Event command: unless text is being skipped, starts the script that draws an extra cursor at the
 * place described by this command.
 */
bool8 ShowCursorByEvent(s16 eventId)
{
    if (gTextSkipState != 1)
        StartEvent(gEventCursorScript)->text = gActiveEvents[eventId].command;
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 1;
}

/* Event command: ends the script that draws the extra cursor started by the matching show command. */
s32 HideCursorByEvent(u16 eventId)
{
    EndEventByScript((s32)gEventCursorScript);
    gActiveEvents[(s16)eventId].command = (struct ScriptCommand *)gActiveEvents[(s16)eventId].command + 1;
    return 1;
}

/* Event command: waits until no battle is running, then goes on to the next command. */
s32 WaitForBattleEndByEvent(s16 eventId)
{
    if (!IsBattleRunning())
        gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 0;
}

/* Event command without effect: only goes on to the next command at once. */
s32 SkipCommandByEvent(s16 eventId)
{
    gActiveEvents[eventId].command = (struct ScriptCommand *)gActiveEvents[eventId].command + 1;
    return 1;
}

/* Event command: ends the active player's turn, then goes on to the next command on a later frame. */
s32 EndTurnByEvent(u16 eventId)
{
    EndTurn();
    gActiveEvents[(s16)eventId].command = (struct ScriptCommand *)gActiveEvents[(s16)eventId].command + 1;
    return 0;
}
