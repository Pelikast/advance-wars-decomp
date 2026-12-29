/*
 * Dialogue display: screen line handlers for the top and bottom dialogue windows, the clearing of
 * the dialogue tilemaps, and the flags that pause or resume the event scripts.
 */

#include "graphics.h"
#include "text.h"
#include "save.h"

#define DIALOGUE_TILEMAP_WIDTH  30
#define DIALOGUE_TILEMAP_HEIGHT 6
#define DIALOGUE_BLANK_TILE     0x174

#define DIALOGUE_TEXT_LAST_COLUMN          0x16
#define DIALOGUE_TEXT_LAST_ROW             3
#define DIALOGUE_WINDOW_TILEMAP_LAST_INDEX 0x1FF
#define DIALOGUE_WINDOW_BLANK_TILE         0x33F

/* Tilemap of the text area of the dialogue window. */
extern u16 gDialogueTextTilemap[];

#define DIALOGUE_TILEMAP_ROW_SIZE   64     /* 32 tiles per tilemap row, 2 bytes each */
#define DIALOGUE_OFFSCREEN_SCROLL_Y 0xFF60 /* scrolls a layer up by one screen, hiding it */

/* Scanlines compared with VCOUNT by the dialogue window handlers. */
#define SCANLINE_TOP_WINDOW_END          0x2F /* bottom edge of a top dialogue window */
#define SCANLINE_BOTTOM_WINDOW_START     0x6F /* top edge of a bottom dialogue window */
#define SCANLINE_BOTTOM_WINDOW_START_ALT 0x71
#define SCANLINE_TOP_HANDLER_RESET       0xE2 /* hidden line where the top handler reloads the registers */
#define SCANLINE_BOTTOM_HANDLER_RESET    0xE1 /* hidden line where the bottom handler reloads them */

/*
 * Screen line handler for a dialogue window at the top of the screen: sets the dialogue display
 * registers before the first line and restores the normal map ones below the window.
 */
void SwitchLayersForTopDialogue(void)
{
    u8 line;

    line = REG_VCOUNT;

    if (line == SCANLINE_TOP_WINDOW_END - (s16)gCommittedDialogueSlideOffset)
    {
        REG_DISPCNT = gCommittedDispCnt;
        REG_BG0CNT = gCommittedBg0Cnt;
        REG_BG2CNT = gCommittedBg2Cnt;
        REG_BG0VOFS = gCommittedBg0ScrollY;
        REG_BG2VOFS = gCommittedBg2ScrollY;
        REG_BLDCNT = gCommittedBlendCnt;
        REG_BLDALPHA = gCommittedBlendWeightA + (gCommittedBlendWeightB << 8);
        REG_BLDY = gCommittedBlendBrightness;
        REG_BG0HOFS = gCommittedBg0ScrollX;
        REG_BG2HOFS = gCommittedBg2ScrollX;
    }
    if (line == SCANLINE_TOP_HANDLER_RESET)
    {
        REG_DISPCNT = gCommittedDialogueDispCnt;
        REG_BG0CNT = gCommittedDialogueBg0Cnt;
        REG_BG2CNT = gCommittedDialogueBg2Cnt;
        REG_BG0VOFS = gCommittedDialogueSlideOffset;
        REG_BG2VOFS = gCommittedDialogueSlideOffset;
        REG_BLDCNT = gCommittedDialogueBlendCnt;
        REG_BLDALPHA = gCommittedDialogueBlendWeightA + (gCommittedDialogueBlendWeightB << 8);
        REG_BLDY = gCommittedDialogueBlendBrightness;
        REG_BG0HOFS = 0;
        REG_BG2HOFS = 0;
    }
}

/*
 * Screen line handler for a dialogue window at the bottom of the screen: restores the normal
 * display registers before the first line and switches to the dialogue ones from the top edge of
 * the window.
 */
void SwitchLayersForBottomDialogue(void)
{
    u16 line;

    line = (u8)REG_VCOUNT;
    if (line == SCANLINE_BOTTOM_HANDLER_RESET)
    {
        REG_DISPCNT = gCommittedDispCnt;
        REG_BG0CNT = gCommittedBg0Cnt;
        REG_BG2CNT = gCommittedBg2Cnt;
        REG_BG0VOFS = gCommittedBg0ScrollY;
        REG_BG2VOFS = gCommittedBg2ScrollY;
        REG_BLDCNT = gCommittedBlendCnt;
        REG_BLDALPHA = gCommittedBlendWeightA + (gCommittedBlendWeightB << 8);
        REG_BLDY = gCommittedBlendBrightness;
        REG_BG0HOFS = gCommittedBg0ScrollX;
        REG_BG2HOFS = gCommittedBg2ScrollX;
    }
    if (line == (s16)gCommittedDialogueSlideOffset + SCANLINE_BOTTOM_WINDOW_START)
    {
        REG_DISPCNT = gCommittedDialogueDispCnt;
        REG_BG0CNT = gCommittedDialogueBg0Cnt;
        REG_BG2CNT = gCommittedDialogueBg2Cnt;
        REG_BG0VOFS = gCommittedDialogueBg0ScrollY;
        REG_BG2VOFS = gCommittedDialogueBg2ScrollY;
        REG_BLDCNT = gCommittedDialogueBlendCnt;
        REG_BLDALPHA = gCommittedDialogueBlendWeightA + (gCommittedDialogueBlendWeightB << 8);
        REG_BLDY = gCommittedDialogueBlendBrightness;
        REG_BG0HOFS = 0;
        REG_BG2HOFS = 0;
    }
}

/*
 * Screen line handler that covers both window positions (variant 0 is the top, others the bottom)
 * and turns blending off inside the dialogue window; it has no known use.
 */
void SwitchLayersForDialogue(void)
{
    u8 line;
    s32 mode;

    line = REG_VCOUNT;
    mode = (s16) * (vu16 *)&gDialogueWindowVariant;
    if (mode == 0)
    {
        if (line == SCANLINE_TOP_WINDOW_END - (s16)gCommittedDialogueSlideOffset)
        {
            REG_BG0CNT = gCommittedBg0Cnt;
            REG_BG2CNT = gCommittedBg2Cnt;
            REG_DISPCNT = gCommittedDispCnt;
            REG_BG0VOFS = gCommittedBg0ScrollY;
            REG_BG2VOFS = gCommittedBg2ScrollY;
            REG_BLDCNT = gCommittedBlendCnt;
            REG_BG0HOFS = gCommittedBg0ScrollX;
            REG_BG2HOFS = gCommittedBg2ScrollX;
        }
        if (line == SCANLINE_TOP_HANDLER_RESET)
        {
            REG_BG0CNT = gCommittedDialogueBg0Cnt;
            REG_BG2CNT = gCommittedDialogueBg2Cnt;
            REG_DISPCNT = gCommittedDialogueDispCnt;
            REG_BG0VOFS = gCommittedDialogueSlideOffset + 2;
            REG_BG2VOFS = gCommittedDialogueSlideOffset + 2;
            REG_BLDCNT = mode;
            REG_BG0HOFS = mode;
            REG_BG2HOFS = mode;
        }
    }
    else
    {
        if (line == SCANLINE_TOP_HANDLER_RESET)
        {
            REG_BG0CNT = gCommittedBg0Cnt;
            REG_BG2CNT = gCommittedBg2Cnt;
            REG_DISPCNT = gCommittedDispCnt;
            REG_BG0VOFS = gCommittedBg0ScrollY;
            REG_BG2VOFS = gCommittedBg2ScrollY;
            REG_BLDCNT = gCommittedBlendCnt;
            REG_BG0HOFS = gCommittedBg0ScrollX;
            REG_BG2HOFS = gCommittedBg2ScrollX;
        }
        if (line == (s16)gCommittedDialogueSlideOffset + SCANLINE_BOTTOM_WINDOW_START_ALT)
        {
            REG_BG0CNT = gCommittedDialogueBg0Cnt;
            REG_BG2CNT = gCommittedDialogueBg2Cnt;
            REG_DISPCNT = gCommittedDialogueDispCnt;
            REG_BG0VOFS = gCommittedDialogueBg0ScrollY;
            REG_BG2VOFS = gCommittedDialogueBg2ScrollY;
            REG_BLDCNT = 0;
            REG_BG0HOFS = 0;
            REG_BG2HOFS = 0;
        }
    }
}

/*
 * Pauses the event scripts by setting their flag to 1. Used when a match is reset and when the
 * turn passes to another player.
 */
void PauseEvents(void)
{
    gEventsPaused = 1;
}

/*
 * Resumes the event scripts by clearing their flag. Used when events are initialised and by a
 * task script step.
 */
void ResumeEvents(void)
{
    gEventsPaused = 0;
}

/* Returns the event script pause flag read by the event update. */
s16 AreEventsPaused(void)
{
    return gEventsPaused;
}

/* Clears the text area of the dialogue window and queues the copy of the tilemap to video memory. */
void ClearDialogueText(void)
{
    ClearDialogueTextArea((u32)&gDialogueTextTilemap);
    QueueDialogueTilemapCopy();
}

/* Fills the whole dialogue text and portrait tilemap (30 by 6 tiles) with the blank tile. */
void ClearDialogueTilemap(void)
{
    FillTilemapRect(gDialogueTilemapBuffer, 0, 0, DIALOGUE_TILEMAP_WIDTH, DIALOGUE_TILEMAP_HEIGHT,
                    DIALOGUE_BLANK_TILE);
}

/* Fills a 23 by 4 tile text area with the blank tile, starting at tilemap address address. */
void ClearDialogueTextArea(u32 address)
{
    s16 row;
    s32 rowShifted;
    s16 col;
    s32 oldCol;

    row = 0;
    do
    {
        col = 0;
        rowShifted = row << 16;
        do
        {
            oldCol = col;
            *(u16 *)((rowShifted >> 10) + ((oldCol << 1) + address)) = DIALOGUE_BLANK_TILE;
            col = (s16)(oldCol + 1);
        } while (col <= DIALOGUE_TEXT_LAST_COLUMN);
        row = (s16)((rowShifted + 0x10000) >> 16);
    } while (row <= DIALOGUE_TEXT_LAST_ROW);
}

/*
 * Fills the first 16 rows of the dialogue window frame tilemap with one empty tile and hides both
 * dialogue layers by scrolling them off the top of the screen.
 */
void ResetDialogueWindowTilemap(void)
{
    s16 i;

    for (i = 0; i <= DIALOGUE_WINDOW_TILEMAP_LAST_INDEX; i++)
        gDialogueWindowTilemapBuffer[i] = DIALOGUE_WINDOW_BLANK_TILE;
    *(u16 *)&gDialogueBg0ScrollY = DIALOGUE_OFFSCREEN_SCROLL_Y;
    *(u16 *)&gDialogueBg2ScrollY = DIALOGUE_OFFSCREEN_SCROLL_Y;
}
