/*
 * Battle results screen: the rank level gained by the player, the sliding bands naming the
 * winners and losers, the coin counters and the result panel, the CO portraits and the closing
 * animation.
 */

#include "system.h"
#include "text.h"
#include "co.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "versus.h"
#include "save.h"
#include "sound.h"
#include "lib.h"

#define MAX_RANK_LEVEL 96

/* View of the saved player progress: total score is at 0x14. */
struct PlayerProgressData
{
    u8 filler[0x14];
    s32 totalScore;
};

/* Working data of the battle results screen, allocated when the screen starts. */
extern struct BattleResultsScreen *gBattleResultsData;

/* Background setup of the battle results screen. */
extern u8 gBattleResultsBackgrounds;

/* Colours of the winner and loser bands. */
extern u8 gResultBandPalette[];

/* Scripts of the tasks of the battle results screen. */
extern u8 gResultBandsSlideInTaskScript[];
extern u8 gBattleResultsTaskScript[];
extern u8 gResultPortraitsTaskScript[];
extern u8 gResultPanelCountersTaskScript[];
extern u8 gFirstCoinsMessageTaskScript[];
extern void gFirstCoinsMessageScript(void);

/* Texts and panel graphics of the battle results screen. */
extern u8 gTextEarned[];
extern u8 gTextTotal[];
extern u16 gResultPanelLeftColumn[];
extern u16 gResultPanelMiddleColumn[];
extern u16 gResultPanelRightColumn[];
extern u16 gSmallResultPanelLeftColumn[];
extern u16 gSmallResultPanelMiddleColumn[];
extern u16 gSmallResultPanelRightColumn[];

/* Graphics and tilemaps of the winner and loser bands. */
extern u8 gWinnerBandTiles[];
extern u8 gLoserBandTiles[];
extern u8 gDrawBandTiles[];
extern u8 gDrawBandFillTiles[];
extern u16 gWinnerBandTilemap[];
extern u16 gLoserBandTilemap[];
extern u16 gWinnerBandFillColumn[];
extern u16 gLoserBandFillColumn[];
extern u8 gDayLabelTiles[];

/* Portrait of a winning CO (48x48) and small face of a losing CO (32x32). */
extern u8 gCoPortrait48x48Sprite[];

/* Horizontal scroll of each band, applied at the lines 48 and 226 of the screen. */
extern volatile u16 gWinnerBandScrollX;
extern volatile u16 gLoserBandScrollX;
extern u16 gWinnerBandScrollXHBlank;
extern u16 gLoserBandScrollXHBlank;

#define RANK_POINTS_PER_LEVEL 20
#define LOSER_BAND_SCANLINE   48
#define WINNER_BAND_SCANLINE  226
#define COIN_ICON_PICTURE     0x6D
#define COIN_SIGN_PICTURE     0x6E
#define COIN_PALETTE_ENTRY    0x32

/* The steps before the first one are only a delay, one frame each. */
enum
{
    BAND_STEP_SLIDE_IN = 60,
    BAND_STEP_BOUNCE,
    BAND_STEP_END
};

/* Steps 0 to 7 of the result panel open it from the middle to the sides. */
enum
{
    PANEL_STEP_OPENED = 7,
    PANEL_STEP_MAP_INFO,
    PANEL_STEP_CHECK_COINS,
    PANEL_STEP_COUNT_EARNED,
    PANEL_STEP_PAUSE,
    PANEL_STEP_TRANSFER,
    PANEL_STEP_WAIT_MESSAGE
};

#define MUSIC_BATTLE_RESULTS 0xCD
#define SOUND_COIN_TICK      0x6B
#define SOUND_COIN_DONE      0x6C
#define SOUND_BANDS_IN_PLACE 0x78

#define MAX_COINS                 999
#define UNLOCK_FLAG_COINS_MESSAGE 6 /* the message about the first coins has been shown */

#define PALETTE_SIZE  0x20 /* bytes, 16 colours */
#define TILEMAP_WIDTH 0x20 /* cells */
#define SCREEN_ROWS   20   /* tiles */
#define SPRITE_X_MASK 0x1FF
#define SPRITE_Y_MASK 0xFF
#define SPRITE_FLIP_X 0x1000 /* added to the x position */

/* Destinations in video memory. */
#define BAND_TILES_VRAM           0x06003E00
#define LOSER_BAND_TILES_VRAM     0x06004A00
#define DRAW_BAND_FILL_TILES_VRAM 0x06004FA0
#define BG1_RIGHT_TILEMAP_VRAM    0x0600F800
#define SPRITE_TILES_VRAM         0x06010000
#define DAY_LABEL_TILES_VRAM      0x06011B00

#define BAND_START_SCROLL   0x100  /* pixels, the bands start one tilemap away */
#define BAND_BOUNCE_SIZE    0x12   /* pixels, first bounce */
#define BAND_TILES_ATTR     0x41F0 /* first tile and palette of the bands */
#define BAND_PALETTE_OFFSET 0x80
#define LOSER_BAND_ROW      17

#define BG0_BLANK_TILE 0x174
#define BG2_BLANK_TILE 0x33F

#define PANEL_TEXT_PALETTE 0x8000
#define PANEL_TILES_ATTR   0x8330 /* palette attribute of the result panel tiles */
#define COIN_ICON_TILE     0xDC
#define COIN_PALETTE       0xA
#define DAY_ICON_SPRITE    0xA0D8

#define CO_PORTRAIT_X_SPACING     0x1A /* between winning COs */
#define CO_FACE_X_SPACING         0x21 /* between losing COs */
#define CO_PORTRAIT_TILES         36   /* 48x48 pixels */
#define CO_PORTRAIT_BYTES         0x480
#define CO_FACE_TILES             16   /* 32x32 pixels */
#define FIRST_CO_FACE_TILE        0x90 /* after the four portraits */
#define FIRST_CO_PORTRAIT_PALETTE 2
#define FIRST_CO_FACE_PALETTE     6
#define CO_CURSOR_TILE            0xD0

#define RANK_PANEL_X       0x310
#define RANK_PANEL_Y       0x58
#define RANK_PANEL_TILES   0xE1
#define RANK_PANEL_PALETTE 0xD
#define RANK_PANEL_STYLE   3

/* The shared prototype of DecompressNow has no parameters. */
#define DECOMPRESS_NOW(source, dest) (((void (*)(void *, s32))DecompressNow)(source, dest))

/*
 * Computes and stores the player's rank level (total score / 20 + 1, at most 96) and returns it;
 * if usePreviousLevel is nonzero, returns the level before the battle when it differs.
 */
s32 GetPlayerRankLevel(u8 usePreviousLevel)
{
    struct BattleResults *results = &gBattleResults;
    struct PlayerProgressData *progress = (struct PlayerProgressData *)gPlayerProgress;
    s32 level;

    if (Div(progress->totalScore, RANK_POINTS_PER_LEVEL) + 1 < MAX_RANK_LEVEL)
        level = Div(progress->totalScore, RANK_POINTS_PER_LEVEL) + 1;
    else
        level = MAX_RANK_LEVEL;
    results->rankLevel = level;
    level = (u8)level;
    if (usePreviousLevel != 0)
    {
        struct BattleResults *battleResults = &gBattleResults;
        if (battleResults->rankLevel != battleResults->previousRankLevel)
            level = battleResults->previousRankLevel;
    }
    return level;
}

/*
 * Horizontal blank handler of the battle results screen: gives the top and bottom bands of
 * background 1 different horizontal scrolls, switching at lines 48 and 226.
 */
void SplitResultBandScrollHBlank(void)
{
    u8 scanline = REG_VCOUNT;

    if (scanline != LOSER_BAND_SCANLINE)
    {
        if (scanline == WINNER_BAND_SCANLINE)
            REG_BG1HOFS = gWinnerBandScrollXHBlank;
    }
    else
    {
        REG_BG1HOFS = gLoserBandScrollXHBlank;
    }
}

/*
 * Copies the scroll values of the two result bands to the copies read by the horizontal blank
 * handler.
 */
void CommitResultBandScroll(void)
{
    gLoserBandScrollXHBlank = gLoserBandScrollX;
    gWinnerBandScrollXHBlank = gWinnerBandScrollX;
}

/*
 * Installs the split scroll handler and starts the task that slides in the two bands of the battle
 * results screen.
 */
void StartResultBandsSlideIn(void)
{
    gBg1ScrollX = 0;
    gLoserBandScrollXHBlank = gLoserBandScrollX;
    gWinnerBandScrollXHBlank = gWinnerBandScrollX;
    StartHBlankHandlerDeferred(&SplitResultBandScrollHBlank + 1);
    CreateTaskGetIndex(gResultBandsSlideInTaskScript, 0);
}

/*
 * After a delay of 60 frames, slides the winner and loser bands in from opposite sides, makes them
 * bounce with decreasing strength, then stops the split scroll handler.
 */
void UpdateResultBandsSlideIn(void)
{
    struct Task *task = &gTasks[gCurrentTask];
    struct BattleResultsScreen *screen;

    switch (task->work.resultBands.step)
    {
    case BAND_STEP_SLIDE_IN:
        if (((s16)gLoserBandScrollX | (s16)gWinnerBandScrollX) != 0)
        {
            gLoserBandScrollX += 7;
            if ((s16)gLoserBandScrollX > 0)
                gLoserBandScrollX = 0;
            gWinnerBandScrollX -= 7;
            if ((s16)gWinnerBandScrollX < 0)
                gWinnerBandScrollX = 0;
            if (((s16)gLoserBandScrollX | (s16)gWinnerBandScrollX) == 0)
            {
                gBattleResultsData->loserBandBounceSize = -BAND_BOUNCE_SIZE;
                gBattleResultsData->loserBandBounceTarget = -BAND_BOUNCE_SIZE;
                gBattleResultsData->winnerBandBounceSize = BAND_BOUNCE_SIZE;
                gBattleResultsData->winnerBandBounceTarget = BAND_BOUNCE_SIZE;
                gBattleResultsData->bouncePhase = 0;
                PlaySoundEffect(SOUND_BANDS_IN_PLACE);
                task->work.resultBands.step++;
            }
        }
        break;
    case BAND_STEP_BOUNCE:
        screen = gBattleResultsData;
        if ((screen->bouncePhase & 1) == 0)
        {
            gLoserBandScrollX = ((s16)gLoserBandScrollX + screen->loserBandBounceTarget) / 2;
            if (((s16)gLoserBandScrollX - screen->loserBandBounceTarget) / 2 == 0)
                gLoserBandScrollX = 0;
            gWinnerBandScrollX = ((s16)gWinnerBandScrollX + screen->winnerBandBounceTarget) / 2;
            if (((s16)gWinnerBandScrollX - screen->winnerBandBounceTarget) / 2 == 0)
                gWinnerBandScrollX = 0;
            if (((s16)gLoserBandScrollX | (s16)gWinnerBandScrollX) == 0)
            {
                screen->loserBandBounceSize = screen->loserBandBounceSize / 2;
                screen->loserBandBounceTarget = screen->loserBandBounceSize;
                screen->winnerBandBounceSize = screen->winnerBandBounceSize / 2;
                screen->winnerBandBounceTarget = screen->winnerBandBounceSize;
                screen->bouncePhase++;
            }
        }
        else
        {
            if ((u16)screen->loserBandBounceTarget == gLoserBandScrollX)
                gLoserBandScrollX++;
            if ((u16)screen->winnerBandBounceTarget == gWinnerBandScrollX)
                gWinnerBandScrollX--;
            if (((s16)gLoserBandScrollX | (s16)gWinnerBandScrollX) == 0)
                screen->bouncePhase++;
        }
        if ((gBattleResultsData->loserBandBounceTarget | gBattleResultsData->winnerBandBounceTarget) == 0)
            task->work.resultBands.step++;
        break;
    case BAND_STEP_END:
        QueueDeferredCallback(&StopHBlankHandlerDeferred + 1);
        task->work.resultBands.step++;
        return;
    default:
        if (task->work.resultBands.step < BAND_STEP_END)
            task->work.resultBands.step++;
        return;
    }
    QueueDeferredCallback(&CommitResultBandScroll + 1);
}

/*
 * Loads the coin icon and the small sign drawn before a coin number into the sprite tiles at
 * `tile`, and their colours into the sprite palette at `palette`.
 */
void LoadCoinGraphics(u16 tile, u16 palette)
{
    LoadSpritePicture((u16)(tile + LoadSpritePicture(tile, COIN_ICON_PICTURE)), COIN_SIGN_PICTURE);
    LoadPalette(gSpriteGraphicsInfo[COIN_PALETTE_ENTRY].data.picture.palette * PALETTE_SIZE
                    + &gSpritePalettes,
                (u16)((palette + 16) * PALETTE_SIZE), PALETTE_SIZE);
}

/*
 * Shows a number of coins ending at column x, row y: one icon per coin up to 5, otherwise one
 * icon, a small sign and the number; the text part is redrawn only if drawNumber is set.
 */
void DrawCoinCount(u16 tile, u16 palette, u16 coinCount, u16 x, u16 y, u8 drawNumber, u16 numberTile)
{
    u16 i;
    u16 limit;
    s32 nextIcon;
    s32 iconOffset;

    if (drawNumber)
        FillTilemapRect(gBg0TilemapBuffer, (u16)(x - 5), y, 6, 2, BG0_BLANK_TILE);

    switch (coinCount)
    {
    case 0:
        if (drawNumber)
            DrawNumber(x, y, gBg0TilemapBuffer, 0, numberTile, 0);
        break;
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
        for (i = 0; i < coinCount; i++)
        {
            nextIcon = i + 1; /* needed to match */
            DrawSprite(((x - (coinCount - (nextIcon - 1))) * 8 - *(vu16 *)&gBg0ScrollX) & SPRITE_X_MASK,
                       y * 8, &gSprite16x16, tile | (palette << 12));
        }
        break;
    default:
        /* i becomes the number of digits - 1 */
        limit = 10;
        for (i = 0; i < 10; i++)
        {
            if (coinCount < limit)
                break;
            limit *= 10;
        }
        iconOffset = i + 3;
        DrawSprite(((x - iconOffset) * 8 - *(vu16 *)&gBg0ScrollX) & SPRITE_X_MASK, y * 8, &gSprite16x16,
                   tile | (palette << 12));
        iconOffset = i + 1;
        DrawSprite(((x - iconOffset) * 8 - *(vu16 *)&gBg0ScrollX) & SPRITE_X_MASK, y * 8 + 6, &gSprite8x8,
                   (tile + 4) | (palette << 12));
        if (drawNumber)
            DrawNumber(x, y, gBg0TilemapBuffer, coinCount, numberTile, 0);
        break;
    }
}

/*
 * Sets up the battle results screen: backgrounds, winner and loser bands, CO portraits, rank panel
 * and coin graphics. The band of a draw is used when the winners are not all on one team.
 */
void InitBattleResultsScreen(void)
{
    s32 isDraw;
    s8 i;
    struct BattleResultsScreen *screen;
    s8 teamOrWinner; /* one variable for both: needed to match */
    s8 player;

    isDraw = 0;
    ResetStringCache(0);
    PlayMusic(MUSIC_BATTLE_RESULTS);

    screen = gBattleResultsData;
    screen->panelStep = 0;
    screen->earnedCoinsShown = 0;

    *(s16 *)&gLoserBandScrollX = -BAND_START_SCROLL;
    gWinnerBandScrollX = BAND_START_SCROLL;

    SetupBackgrounds(&gBattleResultsBackgrounds);
    LoadWindowGraphics(0);
    InitPlayerRankPanel(RANK_PANEL_TILES, RANK_PANEL_PALETTE, 1);
    RenderPlayerNameTiles(RANK_PANEL_TILES);
    gBg1Cnt.tilemapSize = 1;

    gBg0ScrollX = 4;
    gBg0ScrollY = 0;
    gBg1ScrollX = BAND_START_SCROLL;
    gBg1ScrollY = 0;
    gBg2ScrollX = 4;
    gBg2ScrollY = 0;

    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    ClearBg3TilemapBuffer();

    Decompress(gDayLabelTiles, DAY_LABEL_TILES_VRAM);
    LoadCoinGraphics(COIN_ICON_TILE, COIN_PALETTE);
    DECOMPRESS_NOW(gLoserBandTiles, LOSER_BAND_TILES_VRAM);

    if (gBattleResults.winners[0] != -1)
    {
        teamOrWinner = gPlayers[gBattleResults.winners[0]].team;
        for (i = 1; i < 4 && (player = gBattleResults.winners[i]) != -1; i++)
        {
            if (teamOrWinner != gPlayers[player].team)
                isDraw = 1;
        }
        if (isDraw)
        {
            DECOMPRESS_NOW(gDrawBandTiles, BAND_TILES_VRAM);
            DECOMPRESS_NOW(gDrawBandFillTiles, DRAW_BAND_FILL_TILES_VRAM);
        }
        else
        {
            DECOMPRESS_NOW(gWinnerBandTiles, BAND_TILES_VRAM);
        }
    }

    for (i = 0; i < TILEMAP_WIDTH; i++)
    {
        DrawTilemapRect(gBg1TilemapBuffer, gWinnerBandFillColumn, i, 0, BAND_TILES_ATTR);
        if (gBattleResults.losers[0] != -1)
            DrawTilemapRect(gBg1TilemapBuffer, gLoserBandFillColumn, i, LOSER_BAND_ROW, BAND_TILES_ATTR);
    }

    CopyMemory(gBg1TilemapBuffer, BG1_RIGHT_TILEMAP_VRAM, sizeof(gBg1TilemapBuffer));
    DrawTilemapRect(gBg1TilemapBuffer, gWinnerBandTilemap, 0, 0, BAND_TILES_ATTR);
    if (gBattleResults.losers[0] != -1)
        DrawTilemapRect(gBg1TilemapBuffer, gLoserBandTilemap, 0, LOSER_BAND_ROW, BAND_TILES_ATTR);
    LoadPalette(gResultBandPalette, BAND_PALETTE_OFFSET, PALETTE_SIZE);

    for (i = 0; i < 4 && (teamOrWinner = gBattleResults.winners[i]) != -1; i++)
    {
        u8 expression = 1;

        if (isDraw)
            expression = 0;
        Decompress((u8 *)GetCoPortraitTiles(gPlayers[teamOrWinner].co, expression),
                   i * CO_PORTRAIT_BYTES + SPRITE_TILES_VRAM);
        LoadCoSpritePalette(gPlayers[teamOrWinner].co, i + FIRST_CO_PORTRAIT_PALETTE);
    }

    for (i = 0; i < 4 && (player = gBattleResults.losers[i]) != -1; i++)
    {
        LoadCoFaceTiles(gPlayers[player].co, i * CO_FACE_TILES + FIRST_CO_FACE_TILE);
        LoadCoSpritePalette(gPlayers[player].co, i + FIRST_CO_FACE_PALETTE);
    }

    LoadCoCursorGraphics(CO_CURSOR_TILE, 0);
    LoadMenuBackground(0, 0);
    CreateTaskGetIndex(&gMenuBackgroundScrollTaskScript, 0);
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
}

/* Moves the battle results panel to its next step and resets its two frame counters. */
void AdvanceResultPanelStep(void)
{
    struct BattleResultsScreen *screen = gBattleResultsData;

    screen->panelStep++;
    screen->frameCounter = 0;
    screen->secondFrameCounter = 0;
}

/*
 * Counts one frame and returns 1 once `frames` frames have passed in the current step of the
 * results panel, otherwise 0.
 */
s16 WaitResultPanelFrames(s32 frames)
{
    u16 target = frames;
    s32 elapsed;

    gBattleResultsData->secondFrameCounter++;
    elapsed = 0;
    if (gBattleResultsData->secondFrameCounter == target)
        elapsed = 1;
    return elapsed;
}

/*
 * Raises the displayed number of earned coins by one every nine frames with a sound; returns 0
 * when the full amount is shown.
 */
s16 CountUpEarnedCoins(void)
{
    struct BattleResultsScreen *screen = gBattleResultsData;

    if (screen->frameCounter < 8)
    {
        screen->frameCounter++;
        if (screen->frameCounter == 8)
            PlaySoundEffect(SOUND_COIN_TICK);
    }
    else
    {
        screen->frameCounter = 0;
        screen->earnedCoinsShown++;
        if (screen->earnedCoinsShown >= gBattleResults.earnedCoins)
        {
            PlaySoundEffect(SOUND_COIN_DONE);
            gBattleResultsData->earnedCoinsShown = gBattleResults.earnedCoins;
        }
        gBattleResultsData->needsRedraw++;
    }

    return gBattleResultsData->earnedCoinsShown < gBattleResults.earnedCoins;
}

/*
 * Moves earned coins one by one to the displayed total (at most 999) with a sound; returns the
 * number left to move.
 */
u16 TransferEarnedCoinsToTotal(void)
{
    struct BattleResultsScreen *screen = gBattleResultsData;

    if (screen->frameCounter < 6)
    {
        screen->frameCounter++;
        if (screen->frameCounter == 6)
            PlaySoundEffect(SOUND_COIN_TICK);
    }
    else
    {
        screen->frameCounter = 0;
        screen->earnedCoinsShown--;
        screen->needsRedraw++;
        if (gBattleResults.totalCoins < MAX_COINS)
            gBattleResults.totalCoins++;
        if (gBattleResultsData->earnedCoinsShown == 0)
            PlaySoundEffect(SOUND_COIN_DONE);
    }
    return gBattleResultsData->earnedCoinsShown;
}

/*
 * Runs the steps of the battle results panel: opens the window, writes the map name, the day,
 * Earned and Total, counts the coins, and starts a message the first time coins are earned.
 */
void UpdateResultPanel(void)
{
    u8 i;
    u8 y;
    u16 *left;
    u16 *middle;
    u16 *right;

    switch (gBattleResultsData->panelStep)
    {
    case 0:
        if (gGameState.gameMode == GAME_MODE_VERSUS)
            gBattleResultsData->panelColumn = 6;
        else
            gBattleResultsData->panelColumn = 0;
        /* fall through */
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
    case PANEL_STEP_OPENED:
        i = PANEL_STEP_OPENED - gBattleResultsData->panelStep;
        if (gGameState.gameMode == GAME_MODE_VERSUS)
        {
            left = gSmallResultPanelLeftColumn;
            middle = gSmallResultPanelMiddleColumn;
            right = gSmallResultPanelRightColumn;
        }
        else
        {
            left = gResultPanelLeftColumn;
            middle = gResultPanelMiddleColumn;
            right = gResultPanelRightColumn;
        }
        DrawTilemapRect(gBg2TilemapBuffer, left, gBattleResultsData->panelColumn + (u16)(i + 1), 7,
                        PANEL_TILES_ATTR);
        DrawTilemapRect(gBg2TilemapBuffer, right, gBattleResultsData->panelColumn - (u16)(i - 17), 7,
                        PANEL_TILES_ATTR);
        for (i = 0; i < gBattleResultsData->panelStep + 1; i++)
        {
            DrawTilemapRect(gBg2TilemapBuffer, middle, gBattleResultsData->panelColumn - (u16)(i - 9), 7,
                            PANEL_TILES_ATTR);
            DrawTilemapRect(gBg2TilemapBuffer, middle, gBattleResultsData->panelColumn + (u16)(i + 9), 7,
                            PANEL_TILES_ATTR);
        }
        RequestBg2TilemapUpdate();
        AdvanceResultPanelStep();
        break;
    case PANEL_STEP_MAP_INFO:
        y = 8;
        if (gGameState.gameMode == GAME_MODE_VERSUS)
            y = 10;
        DrawTextImmediately(gBattleResultsData->panelColumn + 2, y, gBg0TilemapBuffer, GetCurrentMapName(),
                            PANEL_TEXT_PALETTE, 0);
        DrawNumber(gBattleResultsData->panelColumn + 14, y, gBg0TilemapBuffer, gCurrentDay,
                   PANEL_TEXT_PALETTE, 0);
        y += 2;
        if (gGameState.gameMode != GAME_MODE_VERSUS)
        {
            DrawTextImmediately(gBattleResultsData->panelColumn + 2, y, gBg0TilemapBuffer, gTextEarned,
                                PANEL_TEXT_PALETTE, 0);
            DrawNumber(gBattleResultsData->panelColumn + 14, y, gBg0TilemapBuffer, 0, PANEL_TEXT_PALETTE, 0);
            y += 2;
            DrawTextImmediately(gBattleResultsData->panelColumn + 2, y, gBg0TilemapBuffer, gTextTotal,
                                PANEL_TEXT_PALETTE, 0);
            if (gBattleResults.totalCoins <= 5)
                DrawNumber(gBattleResultsData->panelColumn + 14, y, gBg0TilemapBuffer,
                           gBattleResults.totalCoins, PANEL_TEXT_PALETTE, 0);
        }
        CreateTaskGetIndex(gResultPanelCountersTaskScript, 0);
        RequestBg0TilemapUpdate();
        /* score before the battle: 0 = no coin was earned until now */
        gBattleResultsData->firstCoinsFlag =
            ((struct PlayerProgressData *)gPlayerProgress)->totalScore - gBattleResults.earnedCoins;
        if (gBattleResultsData->firstCoinsFlag == 0 && gBattleResults.earnedCoins != 0)
            gBattleResultsData->firstCoinsFlag = 1;
        else
            gBattleResultsData->firstCoinsFlag = 0;
        if (gBattleResultsData->firstCoinsFlag == 1)
        {
            if (GetUnlockFlag(UNLOCK_FLAG_COINS_MESSAGE))
                gBattleResultsData->firstCoinsFlag = 0;
            else
                SetUnlockFlag(UNLOCK_FLAG_COINS_MESSAGE, 1);
        }
        AdvanceResultPanelStep();
        break;
    case PANEL_STEP_CHECK_COINS:
        if (gBattleResults.earnedCoins == 0)
        {
            ClearTaskUpdateFunction(gCurrentTask);
            break;
        }
        AdvanceResultPanelStep();
        /* fall through */
    case PANEL_STEP_COUNT_EARNED:
        if (CountUpEarnedCoins() == 0)
            AdvanceResultPanelStep();
        break;
    case PANEL_STEP_PAUSE:
        if (WaitResultPanelFrames(60) != 0)
            AdvanceResultPanelStep();
        break;
    case PANEL_STEP_TRANSFER:
        if (TransferEarnedCoinsToTotal() == 0)
        {
            if (gBattleResultsData->firstCoinsFlag != 0)
                CreateTaskGetIndex(gFirstCoinsMessageTaskScript, 0);
            AdvanceResultPanelStep();
        }
        break;
    case PANEL_STEP_WAIT_MESSAGE:
        if (FindTaskByScript(gFirstCoinsMessageTaskScript) == -1)
            ClearTaskUpdateFunction(gCurrentTask);
        break;
    }
}

/*
 * Draws the earned and total coins (except in Versus) and the small picture beside the number of
 * days on the results panel.
 */
void DrawResultPanelCounters(void)
{
    s32 row;

    row = 10;
    if (gGameState.gameMode != GAME_MODE_VERSUS)
    {
        DrawCoinCount(COIN_ICON_TILE, COIN_PALETTE, gBattleResultsData->earnedCoinsShown,
                      gBattleResultsData->panelColumn + 16, 10, gBattleResultsData->needsRedraw,
                      PANEL_TEXT_PALETTE);
        DrawCoinCount(COIN_ICON_TILE, COIN_PALETTE, gBattleResults.totalCoins,
                      gBattleResultsData->panelColumn + 16, 12, gBattleResultsData->needsRedraw,
                      PANEL_TEXT_PALETTE);
        row = 8;
    }
    DrawSprite(((gBattleResultsData->panelColumn + 15) * 8 - gBg0ScrollX) & SPRITE_X_MASK, row * 8,
               &gSprite16x16, DAY_ICON_SPRITE);
    if (gBattleResultsData->needsRedraw != 0)
    {
        gBattleResultsData->needsRedraw = 0;
        RequestBg0TilemapUpdate();
    }
}

/* Starts the message shown the first time the player earns coins. */
void StartFirstCoinsMessage(void)
{
    StartEvent((void *)gFirstCoinsMessageScript);
}

/*
 * Lets the task script continue once no event script is running, that is, when the message about
 * the first earned coins has finished.
 */
void WaitForFirstCoinsMessage(void)
{
    if (!IsAnyEventActive())
        ClearTaskUpdateFunction(gCurrentTask);
}

/* Runs the rank change animation each frame and lets the task script continue when it is finished. */
void WaitForPlayerRankChange(void)
{
    if (!UpdatePlayerRankChange())
        ClearTaskUpdateFunction(gCurrentTask);
}

/* Lets the results script continue when the rank panel is ready and A or Start is pressed. */
void WaitForResultConfirm(void)
{
    if (gPlayerRankPanelReady != 0 && (gKeyState->pressed & (KEY_A | KEY_START)))
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Prepares the closing animation of the results screen: clears its step counter and reads the
 * current x offset of the rank panel.
 */
void InitResultScreenSlideOut(void)
{
    gBattleResultsData->slideOutStep = 0;
    gBattleResultsData->rankPanelOffset = GetPlayerRankPanelOffsetX();
}

/*
 * Closes the results screen: moves the winner band up, the loser band down, and the rank panel and
 * results window sideways, then lets the script continue.
 */
void UpdateResultScreenSlideOut(void)
{
    u8 cellOrEndScroll; /* one variable for both: needed to match */
    s32 columnCount;
    s32 scrollStep;

    if (gBattleResultsData->slideOutStep <= 5)
    {
        for (cellOrEndScroll = 0; cellOrEndScroll < 6 * TILEMAP_WIDTH; cellOrEndScroll++)
            gBg1TilemapBuffer[cellOrEndScroll] = gBg1TilemapBuffer[cellOrEndScroll + TILEMAP_WIDTH];
        gBattleResultsData->winnerPortraitRow--;
        if (gBattleResultsData->slideOutStep > 1)
        {
            for (cellOrEndScroll = 0; cellOrEndScroll < 3 * TILEMAP_WIDTH; cellOrEndScroll++)
            {
                gBg1TilemapBuffer[SCREEN_ROWS * TILEMAP_WIDTH - 1 - cellOrEndScroll] =
                    gBg1TilemapBuffer[(SCREEN_ROWS - 1) * TILEMAP_WIDTH - 1 - cellOrEndScroll];
            }
            gBattleResultsData->loserPortraitRow++;
        }
        gBattleResultsData->slideOutStep++;
    }

    if ((s16)gBattleResultsData->rankPanelOffset > 0x100)
    {
        SetPlayerRankPanelOffset((s16)gBattleResultsData->rankPanelOffset, 0);
        gBattleResultsData->rankPanelOffset = (gBattleResultsData->rankPanelOffset + 7) & SPRITE_X_MASK;
    }
    else
    {
        gBattleResultsData->rankPanelOffset = 0;
    }

    if (gGameState.gameMode == GAME_MODE_VERSUS)
    {
        cellOrEndScroll = 200;
        columnCount = 2;
    }
    else
    {
        cellOrEndScroll = 144;
        columnCount = 1;
    }

    if (gBg0ScrollX < cellOrEndScroll)
    {
        /* erase the columns about to leave the screen, so that they do not come back on the right */
        FillTilemapRect(gBg0TilemapBuffer, *(vu16 *)&gBg0ScrollX >> 3, 0, columnCount, SCREEN_ROWS,
                        BG0_BLANK_TILE);
        FillTilemapRect(gBg2TilemapBuffer, *(vu16 *)&gBg2ScrollX >> 3, 0, columnCount, SCREEN_ROWS,
                        BG2_BLANK_TILE);
        scrollStep = columnCount * 8;
        *(vu16 *)&gBg0ScrollX += scrollStep;
        *(vu16 *)&gBg2ScrollX += scrollStep;
    }
    else
    {
        EndTaskByScript(gResultPanelCountersTaskScript);
        gBg0ScrollX = 0;
        gBg2ScrollX = 0;
        ClearTaskUpdateFunction(gCurrentTask);
    }

    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
}

/* Lets the task script continue once the new record screen is no longer active. */
void WaitForNewRecordScreen(void)
{
    if (!IsNewRecordScreenActive())
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Sets the starting rows, in tiles, of the CO portraits on the results screen: 0 for the winners
 * and 16 for the losers.
 */
void InitResultPortraitPositions(void)
{
    gBattleResultsData->winnerPortraitRow = 0;
    gBattleResultsData->loserPortraitRow = 16;
}

/*
 * Draws the large portraits of the winning COs at the top and the small faces of the losing COs at
 * the bottom, with a frame around the first human player's CO when link play is on.
 */
void DrawResultPortraits(void)
{
    u8 i;
    u8 count;
    u16 x;
    u16 y;

    for (count = 0; count < 4 && gBattleResults.winners[count] != -1; count++)
        ;
    for (i = 0; i < count; i++)
    {
        x = (i * CO_PORTRAIT_X_SPACING + ((4 - count) * 4 + 4)) - gWinnerBandScrollX - (count * 10 - 30);
        y = gBattleResultsData->winnerPortraitRow * 8;
        if (gBattleResults.winners[i] == GetFirstHumanPlayer() && gGameState.linkPlay != 0)
        {
            DrawCoCursorOpeningFrame((x - 8) & SPRITE_X_MASK, (y - 8) & SPRITE_Y_MASK, CO_CURSOR_TILE, 0, 0);
        }
        DrawSprite(x & SPRITE_X_MASK, y & SPRITE_Y_MASK, gCoPortrait48x48Sprite,
                   (i * CO_PORTRAIT_TILES) | ((i + FIRST_CO_PORTRAIT_PALETTE) << 12));
    }

    for (count = 0; count < 4 && gBattleResults.losers[count] != -1; count++)
        ;
    for (i = 0; i < count; i++)
    {
        x = i * CO_FACE_X_SPACING - (gLoserBandScrollX - 136) - (count * 23 - 69);
        y = gBattleResultsData->loserPortraitRow * 8;
        if (gBattleResults.losers[i] == GetFirstHumanPlayer() && gGameState.linkPlay != 0)
        {
            ((void (*)(s16, s16, s32, u32, s32))DrawCoCursor)((x - 8) & SPRITE_X_MASK,
                                                              (y - 8) & SPRITE_Y_MASK, CO_CURSOR_TILE, 0, 0);
        }
        DrawSprite((x & SPRITE_X_MASK) | SPRITE_FLIP_X, y & SPRITE_Y_MASK, &gSprite32x32,
                   (i * CO_FACE_TILES + FIRST_CO_FACE_TILE) | ((i + FIRST_CO_FACE_PALETTE) << 12));
    }
}

/* Starts the task that draws the CO portraits of the results screen. */
void StartResultPortraitsTask(void)
{
    CreateTask(gResultPortraitsTaskScript, 0);
}

/* Ends the portrait drawing task and the band sliding task of the results screen. */
void EndResultDisplayTasks(void)
{
    EndTaskByScript(gResultPortraitsTaskScript);
    EndTaskByScript(gResultBandsSlideInTaskScript);
}

/*
 * Creates the player rank panel on the results screen; in Versus it is skipped and simply marked
 * as ready.
 */
void CreateResultRankPanel(void)
{
    gPlayerRankPanelReady = 0;
    if (gGameState.gameMode == GAME_MODE_VERSUS)
    {
        gPlayerRankPanelReady = 1;
        return;
    }
    CreatePlayerRankPanel(RANK_PANEL_X, RANK_PANEL_Y, RANK_PANEL_TILES, RANK_PANEL_PALETTE, RANK_PANEL_STYLE);
}

/* Reserves the working data of the battle results screen. */
void AllocateBattleResultsData(void)
{
    gBattleResultsData = AllocateMemory(sizeof(struct BattleResultsScreen));
}

/*
 * Sets the task script flag when the game mode is neither Campaign nor War Room, so that the
 * results script skips the rank change animation.
 */
void SkipResultRankChangeByMode(void)
{
    if ((u8)(gGameState.gameMode - 1) > 1)
        gScriptCancelRequested = 1;
}

/* Starts the task script that runs the battle results screen. */
void StartBattleResultsScreen(void)
{
    CreateTask(gBattleResultsTaskScript, 0);
}

/* Frees the working data of the battle results screen. */
void FreeBattleResultsData(void)
{
    FreeMemory(gBattleResultsData);
}
