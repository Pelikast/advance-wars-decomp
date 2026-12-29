/*
 * Link cable map exchange: the transition fades and messages, then the selection of the player
 * and design map slot, the map preview, and the sending or receiving of a design map into a
 * save slot.
 */

#include "system.h"
#include "text.h"
#include "battle.h"
#include "menu.h"
#include "link.h"
#include "save.h"
#include "title.h"
#include "sound.h"
#include "lib.h"

/*
 * Player count byte of a design map summary in the shared map information. The summaries start
 * at block 1 of gLinkSharedMapInfo, so the byte lies 0x35 bytes after the start of the preceding
 * block.
 */
struct LinkMapSlotPlayerCount
{
    u8 filler[0x35];
    u8 playerCount;
};

extern u8 gPlayerLeftPacketTaskScript[];
extern const u8 gMapSenderCursorTaskScript[];
extern u8 gSendMapTaskScript;
extern u8 gReceiveMapTaskScript;
extern u8 gTextSendingData;
extern u8 gTextPleaseWait;
extern u16 gMapPreviewSlideOffsets[];
extern u8 gMapPreviewSlideInTaskScript;
extern u8 gMapPreviewChangeTaskScript;
extern u8 gDesignMapSlotNames;

struct DesignMapSlotLabels
{
    u8 *text[3];
};

/* The display control register, read and written as one 16-bit value. */
struct DisplayControlRegister
{
    u16 videoMode : 3;
    u16 unk00Bit3 : 1;
    u16 bitmapFrame : 1;
    u16 hblankOamAccess : 1;
    u16 linearSpriteTiles : 1;
    u16 forcedBlank : 1;
    u16 showBg0 : 1;
    u16 showBg1 : 1;
    u16 showBg2 : 1;
    u16 showBg3 : 1;
    u16 showSprites : 1;
    u16 window0Enabled : 1;
    u16 window1Enabled : 1;
    u16 spriteWindowEnabled : 1;
};

/* One byte of the window outside control register. */
struct WindowOutsideControl
{
    u8 bg0 : 1;
    u8 bg1 : 1;
    u8 bg2 : 1;
    u8 bg3 : 1;
    u8 sprites : 1;
    u8 blend : 1;
    u8 unused : 2;
};

extern struct DesignMapSlotLabels gDesignMapSlotLabels;
extern u8 gMapSelectionArrowOffsets[];
extern u8 gMapSelectionLeftArrowSprite;
extern u8 gMapSelectionRightArrowSprite;
extern u8 gTextNoSavedData;

extern const u8 gDesignMapSelectionTaskScript[];

#define LINK_FADE_STEPS                  32
#define LINK_SPRITE_PALETTE              0x11 /* second sprite palette, faded during the link screens */
#define MAX_LINK_PLAYERS                 4
#define DESIGN_MAPS_PER_PLAYER           3
#define EMPTY_MAP_SLOT                   0xFF /* player count of an empty design map slot */
#define MAP_NUMBER_FIRST_DESIGN_MAP      0xA4
#define DESIGN_MAP_SAVE_SLOT_BASE        5
#define DESIGN_MAP_SAVE_SIZE             0x728
#define LINK_PLAYER_LIST_MODE_SENDER     1
#define LINK_PLAYER_LIST_MODE_MAP_NUMBER 3
#define MAP_SENDER_LIST_X                10
#define MAP_SENDER_LIST_Y                5
#define MAP_SENDER_LIST_WIDTH            12
#define MAP_SENDER_LIST_HEIGHT           10
#define MAP_SENDER_CURSOR_X              0x54
#define MAP_SENDER_CURSOR_Y              0x30
#define SOUND_MAP_TRANSFER_COMPLETE      0x6C
#define SOUND_LINK_CONFIRM               0x71

/* General purpose I/O control register (RCNT) and the value written when the link is reset. */
#define LINK_RCNT        (*(u16 *)0x04000134)
#define LINK_RCNT_NORMAL 0x8000

/* The link state as read by the functions that also watch fields changed by the link interrupt. */
#define LINK_STATE_VOLATILE ((volatile struct LinkState *)gLinkState)

#define BLANK_TILE                  0x174 /* tile with no pattern, used to clear a map area */
#define WINDOW_TILE                 0x33F /* background tile of a window interior */
#define SCREEN_TILE_WIDTH           0x20  /* screen size in 8-pixel map cells */
#define SCREEN_TILE_HEIGHT          0x14
#define MAP_SLOT_NAME_LENGTH        0x13   /* bytes reserved for each design map slot name */
#define TEXT_PALETTE_BANK           0x8000 /* parameter of DrawTextImmediately: bank of the text */
#define MAP_PREVIEW_SCROLL_Y        0xFFD8 /* vertical scroll of the preview, its top margin */
#define MAP_PREVIEW_SCROLL_X        0x60   /* horizontal margin of the preview window */
#define MAP_PREVIEW_SLIDE_STEPS     0xF
#define SOUND_MAP_PREVIEW           0x76 /* played when the map preview has slid into place */
#define MAP_SELECTION_ARROW_Y       0x4C
#define MAP_SELECTION_LEFT_ARROW_X  0x58
#define MAP_SELECTION_RIGHT_ARROW_X 0xD8
#define MAP_SENDER_CURSOR_Y_HIGH    0x300000 /* MAP_SENDER_CURSOR_Y in the high half of the word */

#define MAP_PREVIEW_WINDOW_LEFT   0x5E /* hardware window 0 shown around the preview */
#define MAP_PREVIEW_WINDOW_RIGHT  0xDC
#define MAP_PREVIEW_WINDOW_TOP    0x20
#define MAP_PREVIEW_WINDOW_BOTTOM 0x80

#define MAP_SLOT_LIST_X             0xA /* the 3-slot list of design maps */
#define MAP_SLOT_LIST_Y             5
#define MAP_SLOT_LIST_WIDTH         0xC
#define MAP_SLOT_LIST_HEIGHT        0xA
#define DESIGN_MAP_NAME_BUFFER_SIZE 0x34 /* temporary buffer for a design map name */

/* Ends the task of the animated sprite that follows the map transfer progress. */
void EndMapTransferUnitSprite(void)
{
    EndTaskByScript((void *)&gMapTransferUnitSpriteTaskScript);
}

/*
 * Stops all palette fades, then starts a fade of the second sprite palette in from white and
 * counts 32 steps in the task.
 */
void StartLinkSpritePaletteFadeFromWhite(struct Task *task)
{
    task->work.linkFade.spritePaletteCounter = LINK_FADE_STEPS;
    ClearPaletteFades();
    StartPaletteFadeFromWhite(LINK_SPRITE_PALETTE, -1);
    ApplyPaletteFades();
    RequestPaletteUpdate();
}

/*
 * Every 4 frames advances the palette fade by one step; lets the task script continue when the
 * 32 steps are done.
 */
void UpdateLinkSpritePaletteFade(struct Task *task)
{
    if (!(gFrameCounter & 3))
    {
        ApplyPaletteFades();
        RequestPaletteUpdate();
        task->work.linkFade.spritePaletteCounter = (u16)(task->work.linkFade.spritePaletteCounter - 1);
    }
    if (task->work.linkFade.spritePaletteCounter == 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Starts a fade of all palettes away from their normal colours and counts 32 fade steps in the
 * task.
 */
void StartLinkScreenFadeToWhite(struct Task *task)
{
    task->work.linkFade.screenCounter = LINK_FADE_STEPS;
    StartAllPaletteFadesFromNormal(1);
    RequestPaletteUpdate();
}

/*
 * Advances the fade of all palettes each frame; lets the task script continue when the counter
 * goes below zero.
 */
void UpdateLinkScreenFade(struct Task *task)
{
    u32 remaining;

    ApplyPaletteFades();
    RequestPaletteUpdate();
    remaining = task->work.linkFade.screenCounter - 1;
    task->work.linkFade.screenCounter = remaining;
    if ((s16)remaining < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Starts a fade of all palettes from white to their normal colours, with a counter of 32 frames
 * in the task.
 */
void StartLinkScreenFadeFromWhite(struct Task *task)
{
    task->work.linkFade.screenCounter = LINK_FADE_STEPS;
    StartAllPaletteFadesFromWhite(-1);
    RequestPaletteUpdate();
}

/*
 * Plays the end-of-transfer sound and, when the link state is 3, shows link message 12; run by
 * both the sending and receiving scripts once the map is transferred.
 */
void ShowMapTransferCompleteMessage(void)
{
    PlaySoundEffect(SOUND_MAP_TRANSFER_COMPLETE);
    if (gLinkState->linkMode == 3)
    {
        gLinkMenuState->message = ShowLinkMessage(gLinkMenuState->message, 0xC, 2);
    }
}

/*
 * When a design map is exchanged, shows link message 13 on the receiving side, shortly before the
 * received map is saved.
 */
void ShowMapSavingMessage(void)
{
    if (gLinkState->linkMode == 3)
    {
        gLinkMenuState->message = ShowLinkMessage(gLinkMenuState->message, 0xD, 0);
    }
}

/*
 * When the link state is 3, writes the received map from the save buffer to the design map slot
 * stored in the task (save slot 5 + slot).
 */
void SaveReceivedDesignMap(struct Task *task)
{
    if (gLinkState->linkMode == 3)
    {
        WriteSaveFile((u8)(task->work.mapTransfer.mapSlot + DESIGN_MAP_SAVE_SLOT_BASE), &gSaveBuffer,
                      DESIGN_MAP_SAVE_SIZE);
    }
}

/* Shows link message 5: nobody can receive the map. */
void ShowNoMapReceiverMessage(void)
{
    gLinkMenuState->message = ShowLinkMessage(gLinkMenuState->message, 5, 2);
}

/*
 * Counts the design maps owned by each connected player (3 slots each) and sets the task script
 * flag if nobody has any.
 */
void CountLinkPlayersDesignMaps(void)
{
    s32 count;
    s32 i;
    s32 j;

    count = 0;
    for (i = 0; i < MAX_LINK_PLAYERS; i++)
    {
        if (IsLinkPlayerConnected(i) != 0)
        {
            for (j = 0; j < DESIGN_MAPS_PER_PLAYER; j++)
            {
                if (((struct LinkMapSlotPlayerCount *)&gLinkSharedMapInfo[i * DESIGN_MAPS_PER_PLAYER + j])
                        ->playerCount
                    != EMPTY_MAP_SLOT)
                {
                    count++;
                    gLinkSelectableEntries[i] = gLinkSelectableEntries[i] + 1;
                }
            }
        }
    }

    if (count == 0)
    {
        gScriptCancelRequested = 1;
    }
}

/*
 * Finds the owner and slot of the chosen design map from its map number, and clears the masks
 * used by the map exchange.
 */
void SetMapTransferSourceFromMapNumber(void)
{
    gLinkMapInfoReceivedMask = gLinkMapInfoConfirmedMask = 0;
    gLinkMenuState->playerListMode = LINK_PLAYER_LIST_MODE_MAP_NUMBER;
    gLinkMenuState->mapSlot =
        (s8)((gGameState.mapNumber - MAP_NUMBER_FIRST_DESIGN_MAP) % DESIGN_MAPS_PER_PLAYER);
    gLinkMenuState->senderPlayer =
        (s8)((gGameState.mapNumber - MAP_NUMBER_FIRST_DESIGN_MAP) / DESIGN_MAPS_PER_PLAYER);
}

/*
 * Sets the task script flag if the current map number is that of a linked player's design map.
 */
void CheckDesignMapChosen(void)
{
    if ((u32)gGameState.mapNumber >= MAP_NUMBER_FIRST_DESIGN_MAP)
    {
        gScriptCancelRequested = 1;
    }
}

/* Shows link message 11; the texts are not in the C code. */
void ShowLinkMessage11(void)
{
    gLinkMenuState->message = ShowLinkMessage(gLinkMenuState->message, 0xB, 2);
}

/*
 * Tells the other consoles that this player has left; repeated by its task until that task is
 * ended.
 */
void SendPlayerLeftPacket(void)
{
    gLinkControlPacket.type = 0x38;
    gLinkControlPacket.sender = (u8)gLinkState->localPlayer;
    gLinkControlPacket.value = 0;
    QueueLinkPacket((u16 *)&gLinkControlPacket, sizeof(struct LinkControlPacket));
}

/* Ends the task that keeps telling the other consoles that this player has left. */
void StopPlayerLeftPackets(void)
{
    EndTaskByScript((void *)gPlayerLeftPacketTaskScript);
}

/*
 * Shows link message 15 and empties the send queue by moving its write position back to its read
 * position.
 */
void ClearLinkSendQueueAndShowMessage(void)
{
    gLinkMenuState->message = ShowLinkMessage(gLinkMenuState->message, 0xF, 2);
    gLinkSendWritePos = gLinkSendReadPos;
}

/*
 * If the link step is 7 (apparently a failure), resets the link state, buffers and serial port,
 * and sets the task script flag.
 */
void ResetLinkIfFailed(void)
{
    if (LINK_STATE_VOLATILE->step == 7)
    {
        LINK_STATE_VOLATILE->mode = 0;
        LINK_STATE_VOLATILE->step = 0;
        LINK_STATE_VOLATILE->localPlayer = -1;
        LINK_STATE_VOLATILE->connectedPlayerCount = 0;
        LINK_STATE_VOLATILE->detectedMask = 0;
        LINK_STATE_VOLATILE->connectedMask = 0;
        LINK_STATE_VOLATILE->acknowledgedMask = 0;
        LINK_STATE_VOLATILE->resendTimer = 0;
        LINK_STATE_VOLATILE->sendCount = 0;
        ResetLinkKeySync();
        ResetLinkBuffers();
        ClearLinkSharedMapInfo();
        LINK_RCNT = LINK_RCNT_NORMAL;
        gScriptCancelRequested = 1;
    }
}

/*
 * Draws the window listing the linked players and asks which one sends the map;
 * sets the task script flag and goes on at once if the local player's status is 2.
 */
void OpenMapSenderSelection(void)
{
    FillTilemapRect(&gBg2TilemapBuffer, MAP_SENDER_LIST_X, MAP_SENDER_LIST_Y, MAP_SENDER_LIST_WIDTH,
                    MAP_SENDER_LIST_HEIGHT, 0x33F);
    ((s32 (*)(s32, s32, s32, s16))DrawWindow)(MAP_SENDER_LIST_X, MAP_SENDER_LIST_Y, MAP_SENDER_LIST_WIDTH,
                                              (s8)LINK_STATE_VOLATILE->connectedPlayerCount * 2 + 2);
    SetLinkMenuWindow(0);
    gLinkMenuState->message = ShowLinkMessage(gLinkMenuState->message, 4, 2);
    gLinkMenuState->playerListMode = LINK_PLAYER_LIST_MODE_SENDER;
    if (LINK_STATE_VOLATILE->playerStatus[LINK_STATE_VOLATILE->localPlayer] == 2)
    {
        gScriptCancelRequested = 1;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * When A or START is pressed, stores the player under the cursor as the map sender and continues
 * the script; B only plays a sound.
 */
void ConfirmMapSenderSelection(void)
{
    if (gKeyState->pressed & KEY_B)
    {
        PlaySoundEffect(SOUND_ERROR);
    }
    if (gKeyState->pressed & (KEY_A | KEY_START))
    {
        gLinkMenuState->senderPlayer = (s8)gLinkMenuState->cursorPosition;
        PlaySoundEffect(SOUND_LINK_CONFIRM);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Moves the player cursor with Up and Down, skipping players without a design map, and plays a
 * sound when it moves.
 */
void MoveMapSenderCursor(void)
{
    s16 position;
    s16 previousPosition;
    u8 playerCount;

    position = gLinkMenuState->cursorPosition;
    playerCount = CountConnectedLinkPlayers();
    if (gKeyState->pressed & KEY_UP)
    {
        do
        {
            position--;
            if (position < 0)
                position = (s8)playerCount;
        } while (gLinkSelectableEntries[position] == 0);
    }
    if (gKeyState->pressed & KEY_DOWN)
    {
        do
        {
            position++;
            if (position >= (s8)playerCount)
                position = 0;
        } while (gLinkSelectableEntries[position] == 0);
    }
    previousPosition = gLinkMenuState->cursorPosition;
    gLinkMenuState->previousCursorPosition = previousPosition;
    gLinkMenuState->cursorPosition = position;
    if (previousPosition != position)
        PlaySoundEffect(SOUND_CURSOR);
    if (gLinkMenuState->cursorPosition != gLinkMenuState->previousCursorPosition)
    {
        gLinkMenuState->animationCounter = (gLinkMenuState->animationCounter + 1) & 1;
    }
}

/* Draws the cursor of the map sender list at x 0x54 and y 0x30 + offset. */
void DrawMapSenderCursor(s32 offset)
{
    DrawMenuCursor(MAP_SENDER_CURSOR_X, (s32)((offset << 0x10) + MAP_SENDER_CURSOR_Y_HIGH) >> 0x10, 3);
}

/* Places the cursor on the first connected player who has a design map. */
void InitMapSenderCursor(void)
{
    s32 i;

    gLinkMenuState->animationCounter = 0;
    for (i = 3; i >= 0; i--)
    {
        if (IsLinkPlayerConnected(i) != 0 && gLinkSelectableEntries[i] != 0)
        {
            gLinkMenuState->previousCursorPosition = i;
            gLinkMenuState->cursorPosition = i;
        }
    }
}

/* Each frame, moves the cursor of the map sender list and draws it at 16 pixels per row. */
void UpdateMapSenderCursor(void)
{
    struct LinkMenuState *menu;
    s32 positionOffset;
    s32 rowOffset;

    MoveMapSenderCursor();
    menu = gLinkMenuState;
    positionOffset = menu->cursorPosition << 4;
    rowOffset = (menu->previousCursorPosition - menu->cursorPosition) << 3;
    DrawMapSenderCursor((s16)(positionOffset + rowOffset * menu->animationCounter));
}

/* Starts the task of the cursor that chooses the player who sends a map. */
void StartMapSenderCursor(void)
{
    CreateTask(gMapSenderCursorTaskScript, 0);
}

/* Ends the task of the map sender cursor and sets the display mode of the player list to 3. */
void EndMapSenderCursor(void)
{
    EndTaskByScript(&gMapSenderCursorTaskScript);
    gLinkMenuState->playerListMode = LINK_PLAYER_LIST_MODE_MAP_NUMBER;
}

/*
 * Draws the window asking to wait during the transfer, then starts the sending script (after loading the
 * map from the save) if the local player is the sender, or the receiving script otherwise.
 */
void StartMapTransfer(void)
{
    struct Task *task;

    FillTilemapRect(&gBg0TilemapBuffer, 0, 0, SCREEN_TILE_WIDTH, SCREEN_TILE_HEIGHT, BLANK_TILE);
    FillTilemapRect(&gBg1TilemapBuffer, 0, 0, SCREEN_TILE_WIDTH, SCREEN_TILE_HEIGHT, BLANK_TILE);
    FillTilemapRect(&gBg2TilemapBuffer, 0xD, 1, 0xD, 4, WINDOW_TILE);
    DrawWindow(0xB, 5, 0xE, 7);
    DrawTextImmediately(0xC, 6, &gBg0TilemapBuffer, &gTextSendingData, TEXT_PALETTE_BANK, 0);
    DrawTextImmediately(0xC, 8, &gBg0TilemapBuffer, &gTextPleaseWait, TEXT_PALETTE_BANK, 0);
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    SetLinkMenuWindow(2);
    gLinkMenuState->message = ShowLinkMessage(gLinkMenuState->message, 8, 2);
    gLinkMapInfoReceivedMask = 0;
    if (gLinkMenuState->senderPlayer == LINK_STATE_VOLATILE->localPlayer)
    {
        ((s32 (*)(u8, void *))LoadSaveFile)(gLinkMenuState->mapSlot + DESIGN_MAP_SAVE_SLOT_BASE,
                                            &gSaveBuffer);
        task = CreateTask(&gSendMapTaskScript, 0);
    }
    else
    {
        task = CreateTask(&gReceiveMapTaskScript, 0);
    }
    /* the slot is stored as a halfword in the task work */
    *(u16 *)&task->work.mapTransfer.mapSlot = (u8)gLinkMenuState->mapSlot;
}

/* Shows link message 6 to the player who sends the map and message 7 to the others. */
void ShowDesignMapSelectionMessage(void)
{
    if (gLinkMenuState->senderPlayer == (s8)((volatile struct LinkState *)gLinkState)->localPlayer)
    {
        gLinkMenuState->message = ShowLinkMessage(gLinkMenuState->message, 6, 2);
    }
    else
    {
        gLinkMenuState->message = ShowLinkMessage(gLinkMenuState->message, 7, 2);
    }
}

/*
 * Places the map preview at the start of its slide in, on the side given by the last direction
 * pressed (1 left, 2 right).
 */
void StartMapPreviewSlideIn(void)
{
    gLinkMenuState->animationCounter = MAP_PREVIEW_SLIDE_STEPS;
    if (gLinkMenuState->lastDirection == 1)
        gLinkMenuState->previewSlideOffset = -gMapPreviewSlideOffsets[MAP_PREVIEW_SLIDE_STEPS];
    if (gLinkMenuState->lastDirection == 2)
        gLinkMenuState->previewSlideOffset = gMapPreviewSlideOffsets[gLinkMenuState->animationCounter];
    *(u16 *)&gBg1ScrollY = MAP_PREVIEW_SCROLL_Y;
    gBg1ScrollX = gLinkMenuState->previewSlideOffset - MAP_PREVIEW_SCROLL_X;
}

/* Slides the map preview to its place over 15 frames, then plays a sound and continues the script. */
void UpdateMapPreviewSlideIn(void)
{
    gLinkMenuState->animationCounter--;
    if (gLinkMenuState->lastDirection == 1)
        gLinkMenuState->previewSlideOffset = -gMapPreviewSlideOffsets[gLinkMenuState->animationCounter];
    if (gLinkMenuState->lastDirection == 2)
        gLinkMenuState->previewSlideOffset = gMapPreviewSlideOffsets[gLinkMenuState->animationCounter];
    *(u16 *)&gBg1ScrollY = MAP_PREVIEW_SCROLL_Y;
    gBg1ScrollX = gLinkMenuState->previewSlideOffset - MAP_PREVIEW_SCROLL_X;
    if (gLinkMenuState->animationCounter == 0)
    {
        PlaySoundEffect(SOUND_MAP_PREVIEW);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Prepares the slide out of the current map preview, according to the last direction pressed. */
void StartMapPreviewSlideOut(void)
{
    gLinkMenuState->animationCounter = 0;
    if (gLinkMenuState->lastDirection == 1)
        gLinkMenuState->previewSlideOffset = gMapPreviewSlideOffsets[0];
    if (gLinkMenuState->lastDirection == 2)
        gLinkMenuState->previewSlideOffset = -gMapPreviewSlideOffsets[gLinkMenuState->animationCounter];
    *(u16 *)&gBg1ScrollY = MAP_PREVIEW_SCROLL_Y;
    gBg1ScrollX = gLinkMenuState->previewSlideOffset - MAP_PREVIEW_SCROLL_X;
}

/* Slides the map preview away over 15 frames, then continues the script. */
void UpdateMapPreviewSlideOut(void)
{
    gLinkMenuState->animationCounter++;
    if (gLinkMenuState->lastDirection == 1)
        gLinkMenuState->previewSlideOffset = gMapPreviewSlideOffsets[gLinkMenuState->animationCounter];
    if (gLinkMenuState->lastDirection == 2)
        gLinkMenuState->previewSlideOffset = -gMapPreviewSlideOffsets[gLinkMenuState->animationCounter];
    *(u16 *)&gBg1ScrollY = MAP_PREVIEW_SCROLL_Y;
    gBg1ScrollX = gLinkMenuState->previewSlideOffset - MAP_PREVIEW_SCROLL_X;
    if (gLinkMenuState->animationCounter == MAP_PREVIEW_SLIDE_STEPS)
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Draws the preview of the selected design map slot; if the slot is empty, clears the area and,
 * for a player who is not the sender, prints the slot's text instead.
 */
void DrawSelectedDesignMapPreview(void)
{
    u8 isAvailable;

    isAvailable = ShowDesignMapPreviewOnBg1((u8)gLinkMenuState->cursorPosition);
    if (isAvailable == 0)
    {
        FillTilemapRect(&gBg1TilemapBuffer, 0, 0, SCREEN_TILE_WIDTH, SCREEN_TILE_HEIGHT, BLANK_TILE);
        if (gLinkMenuState->senderPlayer != (s8)LINK_STATE_VOLATILE->localPlayer)
        {
            FillTilemapRect(&gBg1TilemapBuffer, 3, 4, 9, 2, BLANK_TILE);
            DrawTextImmediately(3, 4, &gBg1TilemapBuffer,
                                gLinkMenuState->cursorPosition * MAP_SLOT_NAME_LENGTH + &gDesignMapSlotNames,
                                TEXT_PALETTE_BANK, (s32)isAvailable);
        }
        RequestBg1TilemapUpdate();
    }
}

/*
 * Changes the selected map slot with Left and Right, skipping unavailable slots, and starts the
 * slide to the new preview.
 */
void MoveDesignMapSelection(void)
{
    u32 previousPosition;
    u16 position;
    u16 *cursor;

    position = *(u16 *)&gLinkMenuState->cursorPosition;
    if (FindTaskByScript(&gMapPreviewChangeTaskScript) == -1)
    {
        if (gKeyState->pressed & KEY_LEFT)
        {
            do
            {
                position = (position - 1) & 3;
            } while (gLinkSelectableEntries[position] == 0);
            gLinkMenuState->lastDirection = 1;
        }
        if (gKeyState->pressed & KEY_RIGHT)
        {
            do
            {
                position = (position + 1) & 3;
            } while (gLinkSelectableEntries[position] == 0);
            gLinkMenuState->lastDirection = 2;
        }
        cursor = (u16 *)&gLinkMenuState->cursorPosition;
        previousPosition = cursor[1] = cursor[0];
        cursor[0] = position;
        if ((previousPosition << 0x10) != (position << 0x10))
        {
            EndTaskByScript(&gMapPreviewChangeTaskScript);
            EndTaskByScript(&gMapPreviewSlideInTaskScript);
            CreateTask(&gMapPreviewChangeTaskScript, 0);
            PlaySoundEffect(SOUND_CURSOR);
        }
    }
}

/*
 * Draws the label and name of the selected map slot, and moving arrows on both sides if there is
 * more than one choice.
 */
void DrawDesignMapSelection(void)
{
    struct DesignMapSlotLabels local;

    local = gDesignMapSlotLabels;
    if (gLinkMenuState->availableSlotCount > 1)
    {
        DrawSprite(MAP_SELECTION_LEFT_ARROW_X - gMapSelectionArrowOffsets[((u32)gFrameCounter >> 3) & 3],
                   MAP_SELECTION_ARROW_Y, &gMapSelectionLeftArrowSprite, 0);
        DrawSprite(gMapSelectionArrowOffsets[((u32)gFrameCounter >> 3) & 3] + MAP_SELECTION_RIGHT_ARROW_X,
                   MAP_SELECTION_ARROW_Y, &gMapSelectionRightArrowSprite, 0);
    }
    FillTilemapRect(&gBg0TilemapBuffer, 0xE, 2, 0xC, 2, BLANK_TILE);
    DrawTextImmediately(0xE, 2, &gBg0TilemapBuffer, local.text[gLinkMenuState->cursorPosition],
                        TEXT_PALETTE_BANK, 0);
    DrawTextImmediately(0x10, 2, &gBg0TilemapBuffer,
                        gLinkMenuState->cursorPosition * MAP_SLOT_NAME_LENGTH + &gDesignMapSlotNames,
                        TEXT_PALETTE_BANK, 0);
    *(u16 *)&gBg1ScrollY = MAP_PREVIEW_SCROLL_Y;
    gBg1ScrollX = gLinkMenuState->previewSlideOffset - MAP_PREVIEW_SCROLL_X;
    RequestBg0TilemapUpdate();
}

/*
 * Sets hardware window 0 to the preview area, so that background 1 with the map preview is shown
 * only inside it.
 */
void SetMapPreviewWindow(void)
{
    ((struct DisplayControlRegister *)&gDispCnt)->window0Enabled = 1;
    gWindow0Left = MAP_PREVIEW_WINDOW_LEFT;
    gWindow0Right = MAP_PREVIEW_WINDOW_RIGHT;
    gWindow0Top = MAP_PREVIEW_WINDOW_TOP;
    gWindow0Bottom = MAP_PREVIEW_WINDOW_BOTTOM;
    gWindowInside.window0Bg0 = 1;
    gWindowInside.window0Bg1 = 1;
    gWindowInside.window0Bg2 = 1;
    gWindowInside.window0Bg3 = 1;
    gWindowInside.window0Sprites = 1;
    gWindowInside.window0Blend = 0;
    ((struct WindowOutsideControl *)&gWindowOutside)->bg0 = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->bg1 = 0;
    ((struct WindowOutsideControl *)&gWindowOutside)->bg2 = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->bg3 = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->sprites = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->blend = 1;
}

/*
 * Prepares the choice of a design map slot: draws the window, gathers the names of the 3 slots
 * (empty ones only for receivers), selects the first available and shows its preview.
 */
void InitDesignMapSelection(void)
{
    u8 buf[DESIGN_MAP_NAME_BUFFER_SIZE];
    s32 i;
    s32 off;

    for (i = 0; i < MAX_LINK_PLAYERS; i++)
    {
        gLinkSelectableEntries[i] = 0;
    }
    gLinkMenuState->availableSlotCount = 0;
    FillTilemapRect(&gBg2TilemapBuffer, MAP_SLOT_LIST_X, MAP_SLOT_LIST_Y, MAP_SLOT_LIST_WIDTH,
                    MAP_SLOT_LIST_HEIGHT, WINDOW_TILE);
    FillTilemapRect(&gBg0TilemapBuffer, MAP_SLOT_LIST_X, MAP_SLOT_LIST_Y, MAP_SLOT_LIST_WIDTH,
                    MAP_SLOT_LIST_HEIGHT, BLANK_TILE);
    DrawWindow(0xD, 1, 0xD, 4);
    SetLinkMenuWindow(1);
    RequestBg0TilemapUpdate();
    RequestBg2TilemapUpdate();

    for (i = 0, off = 0; i < DESIGN_MAPS_PER_PLAYER; i++)
    {
        if (CopyDesignMapName((u8)i, buf) == 1)
        {
            CopyLinkMapName(&gDesignMapSlotNames + off, buf);
            gLinkSelectableEntries[i] = gLinkSelectableEntries[i] + 1;
            gLinkMenuState->availableSlotCount = gLinkMenuState->availableSlotCount + 1;
        }
        else if (gLinkMenuState->senderPlayer != (s8)LINK_STATE_VOLATILE->localPlayer)
        {
            CopyString_StringMemory((u8 *)&gDesignMapSlotNames + off, &gTextNoSavedData);
            gLinkSelectableEntries[i] = gLinkSelectableEntries[i] + 1;
            gLinkMenuState->availableSlotCount = gLinkMenuState->availableSlotCount + 1;
        }
        off += MAP_SLOT_NAME_LENGTH;
    }

    for (i = DESIGN_MAPS_PER_PLAYER - 1; i >= 0; i--)
    {
        if (gLinkSelectableEntries[i] != 0)
        {
            gLinkMenuState->cursorPosition = i;
            gLinkMenuState->previousCursorPosition = i;
        }
    }

    gLinkMenuState->lastDirection = 0;
    gLinkMenuState->previewSlideOffset = 0;
    SetMapPreviewWindow();
    DrawSelectedDesignMapPreview();
    gLinkMenuState->animationCounter = 0;
    CreateTask(&gMapPreviewSlideInTaskScript, 0);
}

/* Each frame, draws the design map selection and moves it with Left and Right. */
void UpdateDesignMapSelection(void)
{
    DrawDesignMapSelection();
    MoveDesignMapSelection();
}

/* Starts the task for choosing the design map slot to send or to receive into. */
void StartDesignMapSelection(void)
{
    CreateTask(gDesignMapSelectionTaskScript, 0);
}

/* Ends the task for choosing a design map slot. */
void EndDesignMapSelection(void)
{
    EndTaskByScript((void *)gDesignMapSelectionTaskScript);
}

/*
 * When A or START is pressed and no preview is sliding, stores the chosen map slot, ends the
 * selection and continues the script; B only plays a sound.
 */
void ConfirmDesignMapSelection(void)
{
    if (gKeyState->pressed & KEY_B)
    {
        PlaySoundEffect(0x68);
    }
    if (gKeyState->pressed & (KEY_A | KEY_START))
    {
        if (FindTaskByScript(&gMapPreviewChangeTaskScript) == -1
            && FindTaskByScript(&gMapPreviewSlideInTaskScript) == -1)
        {
            EndDesignMapSelection();
            EndTaskByScript(&gMapPreviewChangeTaskScript);
            EndTaskByScript(&gMapPreviewSlideInTaskScript);
            gLinkMenuState->mapSlot = gLinkMenuState->cursorPosition;
            gLinkMapInfoReceivedMask = gLinkMapInfoConfirmedMask = 0;
            PlaySoundEffect(0x71);
            ClearTaskUpdateFunction(gCurrentTask);
        }
    }
}

/* Clears the tilemaps of backgrounds 0 to 2 and resets the scroll of background 1. */
void ClearLinkScreenBackgrounds(void)
{
    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    gBg1ScrollY = 0;
    gBg1ScrollX = 0;
}

/*
 * Ends all the tasks of the link screens: title, player list, frame callbacks, progress bar,
 * transfer sprite, map selection and map sender cursor.
 */
void EndLinkScreenTasks(void)
{
    EndLinkScreenTitle();
    EndLinkPlayerList();
    ClearFrameCallbacks();
    EndMapTransferProgressBar();
    EndMapTransferUnitSprite();
    EndDesignMapSelection();
    EndMapSenderCursor();
}
