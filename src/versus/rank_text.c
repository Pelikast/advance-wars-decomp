/*
 * Rank text of the results screen: waits and loads its palette, creates the zooming or static
 * sprites for a score, and sets the timer of the task script that follows.
 */

#include "system.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "sound.h"

/* Sprite graphics entry whose palette is loaded for the rank text. */
#define RANK_TEXT_PALETTE_ENTRY 0x4F

/* Frames the intro waits before it starts, except in War Room. */
#define RANK_TEXT_INTRO_WAIT_FRAMES 30

/* Frames at which each step of the rank text intro happens. */
enum
{
    RANK_TEXT_STEP_PALETTE = 0,
    RANK_TEXT_STEP_FIRST_SPRITE = 30,
    RANK_TEXT_STEP_SOUND = 35,
    RANK_TEXT_STEP_SECOND_SPRITE = 40
};

extern u8 gRankTextFirstSpriteAnimation;
extern u8 gRankTextSecondSpriteAnimation;

/* An OBJ or BG palette: 16 colours of 2 bytes each. */
#define PALETTE_BYTES 0x20

/* Tile numbers of the rank text lines in video memory; the two lines are 0x10 tiles apart. */
#define RANK_TEXT_TILE                    0x20D
#define RANK_TEXT_ZOOM_TILE               0xF0
#define RANK_TEXT_SECOND_LINE_TILE_OFFSET 0x10

/* Screen position of the two lines of rank text. */
#define RANK_TEXT_X       0x46
#define RANK_TEXT_ZOOM_X  0xB0
#define RANK_TEXT_LINE1_Y 0x82
#define RANK_TEXT_LINE2_Y 0x8A

/* OBJ palettes of the rank text sprites, and their offset 0x200 and up in palette memory. */
#define RANK_TEXT_PALETTE             2
#define RANK_TEXT_PALETTE_OFFSET      (0x200 + RANK_TEXT_PALETTE * PALETTE_BYTES)
#define RANK_TEXT_ZOOM_PALETTE        14
#define RANK_TEXT_ZOOM_PALETTE_OFFSET (0x200 + RANK_TEXT_ZOOM_PALETTE * PALETTE_BYTES)

/* Sound effect played while the rank text zooms in. */
#define SOUND_RANK_TEXT 0x79

/* Frames the task script that follows the rank text waits. */
#define RANK_TEXT_TIMER_FRAMES 1200

/*
 * Waits 30 frames (skipped in War Room), loads the rank text palette, then brings in the two
 * zooming sprites and plays a sound at fixed frames.
 */
void UpdateRankTextIntro(struct Task *task)
{
    gResultsPanelXOffset = 0;
    if (gGameState.gameMode != GAME_MODE_WAR_ROOM
        && (s16)task->work.rankText.wait < RANK_TEXT_INTRO_WAIT_FRAMES)
    {
        task->work.rankText.wait = (u16)(task->work.rankText.wait + 1);
        return;
    }

    switch (task->work.rankText.frame)
    {
    case RANK_TEXT_STEP_PALETTE:
        LoadPalette((gSpriteGraphicsInfo[RANK_TEXT_PALETTE_ENTRY].data.picture.palette << 5)
                        + &gSpritePalettes,
                    RANK_TEXT_ZOOM_PALETTE_OFFSET, PALETTE_BYTES);
        break;

    case RANK_TEXT_STEP_FIRST_SPRITE:
        CreateZoomingResultsTextSprite(RANK_TEXT_ZOOM_X, RANK_TEXT_LINE1_Y, RANK_TEXT_ZOOM_TILE,
                                       RANK_TEXT_ZOOM_PALETTE, &gRankTextFirstSpriteAnimation);
        break;

    case RANK_TEXT_STEP_SOUND:
        PlaySoundEffect(SOUND_RANK_TEXT);
        break;

    case RANK_TEXT_STEP_SECOND_SPRITE:
        CreateZoomingResultsTextSprite(RANK_TEXT_ZOOM_X, RANK_TEXT_LINE2_Y,
                                       RANK_TEXT_ZOOM_TILE + RANK_TEXT_SECOND_LINE_TILE_OFFSET,
                                       RANK_TEXT_ZOOM_PALETTE, &gRankTextSecondSpriteAnimation);
        ClearTaskUpdateFunction(gCurrentTask);
        break;
    }

    /* The casts through u16 are needed to match. */
    task->work.rankText.frame = (s16)((u16)task->work.rankText.frame + 1);
}

/*
 * Works out the rank for a score, draws its text into sprite tiles and creates the two sprites
 * that show it, without zoom.
 */
void ShowRankTextForScore(s16 score)
{
    u32 rank;

    rank = GetRankFromScore(score);
    gResultsPanelXOffset = 0;
    LoadRankTextTiles(RANK_TEXT_TILE, (u16)(5 - rank));
    LoadPalette((gSpriteGraphicsInfo[RANK_TEXT_PALETTE_ENTRY].data.picture.palette << 5) + &gSpritePalettes,
                RANK_TEXT_PALETTE_OFFSET, PALETTE_BYTES);
    CreateResultsTextSprite(RANK_TEXT_X, RANK_TEXT_LINE1_Y, RANK_TEXT_TILE, RANK_TEXT_PALETTE,
                            &gRankTextFirstSpriteAnimation);
    CreateResultsTextSprite(RANK_TEXT_X, RANK_TEXT_LINE2_Y,
                            RANK_TEXT_TILE + RANK_TEXT_SECOND_LINE_TILE_OFFSET, RANK_TEXT_PALETTE,
                            &gRankTextSecondSpriteAnimation);
}

/*
 * Sets the timer of the task script that follows the rank text to 1200 frames. It has something
 * to do with that script, whose purpose is not seen here.
 */
void SetRankTextFollowupTimer(struct Task *task)
{
    task->work.rankTextTimer.timer = RANK_TEXT_TIMER_FRAMES;
}
