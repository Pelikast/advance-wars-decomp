/*
 * Credits and campaign result screens: mission result scroll, rank emblems, staff credits and
 * the animated title of the final campaign rank.
 */

#include "system.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "versus.h"
#include "title.h"
#include "sound.h"
#include "lib.h"

/* State of the credits: scroll position, next mission result, number of results shown and the
 * rank shown in each of the two result slots. */
struct CreditsScreenState
{
    u16 scroll;
    u8 missionIndex;
    u8 resultCount;
    u8 slotRanks[2];
};

/* Registers of a DMA channel, used for the final copy of a tilemap or a palette. */
struct DmaRegs
{
    vu32 sad;
    vu32 dad;
    vu32 cnt;
};

/* Layers shown outside window 0. */
struct WindowOutsideControl
{
    u8 bg0 : 1;
    u8 bg1 : 1;
    u8 bg2 : 1;
    u8 bg3 : 1;
    u8 sprites : 1;
    u8 backdrop : 1;
    u8 unused : 2;
};

#define WINDOW_OUTSIDE ((struct WindowOutsideControl *)&gWindowOutside)

/* One entry of a title letter layout; a negative x ends the layout. */
struct TitleLetterLayoutEntry
{
    s16 x;
    s16 y;
    u16 tileAttr;
    u16 delay;
};

/* The two layouts of the title, chosen by a campaign flag. */
struct TitleLetterLayouts
{
    struct TitleLetterLayoutEntry normal[13];
    struct TitleLetterLayoutEntry alternate[19];
};

/* One page of the staff credits: compressed tilemap and how long it stays. */
struct StaffCreditsPage
{
    void *tilemap;
    u16 duration;
    u16 filler;
};

/* One demonstration battle of the credits: three settings for the first side, then the same three
 * for the second side. */
struct CreditsBattle
{
    u8 unit;
    u8 weapon; /* CREDITS_BATTLE_STAGED = staged battle */
    u8 terrain;
    u8 rightUnit;
    u8 rightWeapon;
    u8 rightTerrain;
    u8 unk06;
    u8 unk07;
};

extern struct CreditsScreenState gCreditsState;
extern u32 gCampaignMissionResults[];
extern u16 gBg0TilemapBufferRow8[];
extern u16 gBg0TilemapBufferRow16[];
extern u16 gBg0TilemapBufferRow24[];
extern u16 gBg0TilemapStagingRow8[];
extern u16 gBg0TilemapStagingRow16[];
extern u16 gBg0TilemapStagingRow24[];
extern u16 gRankEmblemFrameTiles[];
extern s32 gRank2EmblemFrames[];
extern s32 gRank3EmblemFrames[];
extern s32 gTopRankEmblemFrames[];
extern u8 gCreditsSmallDigitTiles[];
extern u8 gCreditsMissionTitleTiles;
extern u8 gCreditsRankEmblemTiles;
extern u16 gCreditsResultFrameTilemap[];
extern u16 gCreditsMissionTitleTilemap[];
extern u16 gRankEmblemTilemap[];
extern u8 gCreditsResultTiles;
extern u8 gCreditsBattleTaskScript;
extern u8 gCreditsFinalPageTilemap;
extern u8 gCampaignRankBackgroundTiles;
extern u8 gCampaignRankBackgroundPalette;
extern u8 gCampaignRankAltPalettes;
extern u8 gCampaignRankTitleLayout[];
extern u8 gCampaignRankAltTitleLayout[];
extern s32 gTitleLetterZoomSprites[];
extern s16 gTitleLetterBounceOffsets[];
extern u8 gTitleLetterTaskScript[];
extern s32 gTitleLetterSprite;
extern u8 gCampaignRankPanelSprite[];
extern s16 gCampaignRankPanelPositions[];
extern u8 gCampaignRankEmblemSprite;
extern u8 gCampaignRankPanelTaskScript;
extern u8 gRankTextTaskScript;
extern u8 gTopRankEmblemPalette;
extern u8 gStaffCreditsTiles;
extern u8 gStaffCreditsPalette;
extern struct StaffCreditsPage gStaffCreditsPages[];
extern struct CreditsBattle gCreditsBattles[];

/* Scroll and tilemap copy stages of the credits result list. */
#define CREDITS_SCROLL_MASK          0x3FF
#define CREDITS_SCROLL_COPY_FIRST    0x180
#define CREDITS_SCROLL_COPY_SECOND   0x280
#define CREDITS_SCROLL_COPY_THIRD    0x380
#define CREDITS_SCROLL_COPY_FOURTH   0x080
#define CREDITS_RESULT_SCROLL_OFFSET 0x180
#define CREDITS_TILEMAP_CHUNK_COUNT  0x200
#define CREDITS_STAGING_ROW8_OFFSET  0x200
#define CREDITS_STAGING_ROW16_OFFSET 0x400
#define CREDITS_STAGING_ROW24_OFFSET 0x600
#define CREDITS_FADE_FRAME_MASK      2
#define CREDITS_BRIGHTNESS_MAX       0x10
#define CREDITS_BRIGHTNESS_STEP      2

/* Hardware addresses and DMA settings. */
#define CREDITS_DMA3_ADDRESS           0x040000D4
#define CREDITS_BG0_TILEMAP_ADDRESS    0x06002000
#define DMA3_COPY_FULL_TILEMAP         0x80000400
#define CREDITS_PALETTE_MEMORY_ADDRESS 0x05000000
#define CREDITS_BG_PALETTE_ADDRESS     0x05000020
#define CREDITS_SPRITE_PALETTE_ADDRESS 0x05000200
#define DMA3_COPY_PALETTE              0x84000100

/* Sepia conversion of the credits battle palettes. */
#define SEPIA_RED_WEIGHT         3
#define SEPIA_GREEN_WEIGHT       6
#define SEPIA_TOTAL_WEIGHT       10
#define SEPIA_GREEN_SHIFT        5
#define SEPIA_BLUE_SHIFT         10
#define SEPIA_BG_FIRST_COLOR     0x10
#define SEPIA_BG_LAST_COLOR      0x6F
#define SEPIA_SPRITE_FIRST_COLOR 0x100
#define SEPIA_SPRITE_LAST_COLOR  0x1DF
#define PALETTE_COLOR_SIZE       3 /* red, green and blue levels in gPaletteFadeColors */

/* Rank emblem animation and credits digits. */
#define RANK_EMBLEM_FRAME_PERIOD       10
#define RANK2_EMBLEM_FRAMES            3
#define RANK3_EMBLEM_FRAMES            4
#define TOP_RANK_EMBLEM_FRAMES         5
#define CREDITS_VRAM_BASE              0x06000000
#define BLANK_DIGIT                    0xFF
#define LARGE_DIGIT_BOTTOM_TILE_OFFSET 0x10
#define DIGIT_COUNT                    10
#define RANK_LETTER_TOP_TILE           0x2A
#define RANK_LETTER_BOTTOM_TILE        0x3A
#define CREDITS_MAX_RANK               5
#define TILE_PALETTE_BANK(bank)        ((bank) << 12)
#define MISSION_TITLE_PALETTE          15
#define RANK_EMBLEM_PALETTE            11
#define TOP_RANK_EMBLEM_PALETTE        12
#define TILEMAP_WIDTH                  32

/* Positions of the elements drawn in each mission result slot. */
#define CREDITS_RESULT_SLOT_WIDTH         16
#define CREDITS_RESULT_SLOT_HEIGHT        16
#define CREDITS_RESULT_MISSION_DIGIT_X    0xB
#define CREDITS_RESULT_SCORE_X            2
#define CREDITS_RESULT_RANK_X             0xB
#define CREDITS_RESULT_DIGIT_Y            6
#define CREDITS_RESULT_EMBLEM_X           0xD
#define CREDITS_RESULT_EMBLEM_Y           5
#define CREDITS_RESULT_RANK_SCORE(result) ((result) >> 20)
#define CREDITS_RESULT_SCORE(result)      (((result) << 12) >> 20)

/* Timing and window of a credits battle scene. */
#define CREDITS_BATTLE_DURATION         0x168
#define CREDITS_BATTLE_FADE_DURATION    0x40
#define CREDITS_BATTLE_FADE_STEP_FRAMES 4
#define CREDITS_BATTLE_END_PAUSE        0x3C
#define CREDITS_BATTLE_WINDOW_LEFT      8
#define CREDITS_BATTLE_WINDOW_RIGHT     0x88
#define CREDITS_BATTLE_WINDOW_BOTTOM    0xA0
#define CREDITS_BATTLE_BG_SCROLL        0xFFF8
#define CREDITS_BLEND_DARKEN            3

/* Addresses of the tilemap and tileset blocks of the credits backgrounds. */
#define CREDITS_BG1_TILES_ADDRESS   0x06004000
#define CREDITS_BG2_TILES_ADDRESS   0x06008000
#define CREDITS_BG3_TILES_ADDRESS   0x0600C000
#define CREDITS_BG1_TILEMAP_ADDRESS 0x06002800
#define CREDITS_BG2_TILEMAP_ADDRESS 0x06003000
#define CREDITS_BG3_TILEMAP_ADDRESS 0x06003800
#define CREDITS_VRAM_CLEAR_SIZE     0x01006000

/* Sizes and palette positions of the credits graphics. */
#define CREDITS_RESULT_TILES_SIZE             0xC00
#define CREDITS_RANK_EMBLEM_PALETTE_OFFSET    0x160
#define CREDITS_RANK_EMBLEM_PALETTE_COLORS    0x40
#define CREDITS_TILEMAP_COPY_COUNT            0x800
#define CREDITS_STAFF_PALETTE_COLORS          0x20
#define CREDITS_PAGE_TILEMAP_SIZE             0x500
#define CREDITS_CAMPAIGN_RANK_SPRITES_ADDRESS 0x06014200
#define CREDITS_RANK_SCREEN_PALETTE           0x200
#define CREDITS_SCORE_DIGIT_PALETTE           0x220
#define CREDITS_SCORE_DIGIT_ALT_PALETTE       0x2A0
#define CREDITS_SCORE_DIGIT_TILES_START       0x1DD
#define CREDITS_SCORE_DIGIT_TILES_PADDED      0x1E1
#define CREDITS_RANK_LEFT_TILE_ATTR           0x7040 /* palette 7, tile 4 high */
#define CREDITS_RANK_RIGHT_TILE_ATTR          0x7050 /* palette 7, tile 5 high */

/* Timers and masks of the credits screens. */
#define CREDITS_FADE_IN_FRAMES         0x100
#define CREDITS_FADE_OUT_FRAMES        0x80
#define CREDITS_FADE_IN_INTERVAL_MASK  7 /* palette updated every 8 frames */
#define CREDITS_FADE_OUT_INTERVAL_MASK 3 /* palette updated every 4 frames */
#define CREDITS_RANK_FADE_FRAME_MASK   1 /* every 2 frames */
#define CREDITS_BATTLE_TASK_PRIORITY   0x80

/* Layout of the campaign result screen. */
#define CREDITS_RANK_SCREEN_ROWS          20
#define CREDITS_RANK_SCREEN_COLUMNS       16
#define CREDITS_RANK_DIALOG_X             0xD
#define CREDITS_RANK_DIALOG_Y             0xD
#define CREDITS_RANK_DIALOG_WIDTH         0x10
#define CREDITS_RANK_DIALOG_HEIGHT        6
#define CREDITS_RANK_SCREEN_TIMER         0x40
#define CREDITS_RANK_SCREEN_VOLUME        0xC0
#define CREDITS_WINDOW_OFFSCREEN_LEFT     0xF0
#define CREDITS_WINDOW_BOTTOM             0xA0
#define PLAYER_PROGRESS_CAMPAIGN_RANK_ALT 0x21

/* Scale 1.0 for the affine sprite transform of a title letter. */
#define SPRITE_TRANSFORM_ONE 0x100

/* Layout and timing of the campaign result title letters and score digits. */
#define TITLE_SPRITE_COUNT          12
#define TITLE_BOUNCE_START          0xF
#define SCORE_DIGIT_X_HUNDREDS      (-6)
#define SCORE_DIGIT_X_TENS          6
#define SCORE_DIGIT_X_UNITS         0x12
#define SCORE_DIGIT_Y               0x34
#define SCORE_DIGIT_SCREEN_Y        0x96
#define SCORE_DIGIT_MATRIX_HUNDREDS 0xD
#define SCORE_DIGIT_MATRIX_TENS     0xE
#define SCORE_DIGIT_MATRIX_UNITS    0xF
#define SCORE_DIGIT_BOUNCE_START    0x10
#define SCORE_DIGIT_DELAY_HUNDREDS  0x14
#define SCORE_DIGIT_DELAY_TENS      0x19
#define SCORE_DIGIT_DELAY_UNITS     0x1E

/* Layout of the sliding overall campaign rank panel. */
#define CREDITS_RANK_PANEL_X             0xF0
#define CREDITS_RANK_PANEL_Y             0x68
#define CREDITS_RANK_PANEL_TILE          0x210
#define CREDITS_RANK_PANEL_ALT_TILE      0x220
#define CREDITS_RANK_PANEL_POSITIONS     0xF
#define CREDITS_RANK_EMBLEM_TILES        0x8E0
#define CREDITS_TOP_RANK_PALETTE         0x240
#define CREDITS_RANK_PANEL_EMBLEM_X      0x58
#define CREDITS_RANK_PANEL_SUFFIX_X      0x29
#define CREDITS_RANK_PANEL_SUFFIX_Y      0x14
#define CREDITS_RANK_PANEL_SCROLL_BASE   0x68
#define CREDITS_RANK_PANEL_EMBLEM_ATTR   0x20E0
#define CREDITS_RANK_PANEL_EMBLEM_VRAM   0x10000
#define CREDITS_RANK_TEXT_TILE           0xF0
#define CREDITS_RANK_FADE_OUT_FRAME_MASK 7
#define CREDITS_CONFIRM_KEYS             (KEY_A | KEY_B | KEY_START) /* accepts the result screen */
#define CREDITS_MUSIC_FADE_OUT_FRAMES    0x10

/* Sound and task priority used when the credits start. */
#define SOUND_MODE_CREDITS    0xB00
#define MUSIC_CREDITS         0xDF
#define CREDITS_TASK_PRIORITY 0x80

/* Staff credits pages and their fade. */
#define STAFF_CREDITS_TILES_ADDRESS 0x06004000
#define STAFF_MAP_SIZE              0x20
#define STAFF_BLANK_TILE            0x1FF
#define STAFF_CLEAR_TILE            0x3FF
#define STAFF_PAGE_ALLOC_SIZE       0x400
#define STAFF_PAGE_X                0x12
#define STAFF_PAGE_TILE_ATTR        0x9000
#define STAFF_FADE_UP_TIMER         0x7F
#define STAFF_FADE_MAX_LEVEL        0x1F
#define STAFF_FADE_DOWN_MARGIN      0x90
#define STAFF_FADE_INTERVAL_MASK    3 /* palette updated every 4 frames */
#define STAFF_PALETTE_INDEX         9

/* Direction of a palette fade. */
#define FADE_STEP_FROM_BLACK 1
#define FADE_STEP_TO_BLACK   (-1)

/* Number of score digit tasks started for the campaign rank (hundreds, tens, units). */
#define SCORE_DIGIT_COUNT 3

/* Demonstration battles of the credits. */
#define BATTLE_FULL_HP               0x64
#define CREDITS_BATTLE_VOLUME_FIRST  0x100
#define CREDITS_BATTLE_VOLUME_SECOND 0x66
#define DEMO_BATTLE_NO_TIMER_STOP    0xFFFF
#define CREDITS_BATTLE_STAGED        3

/*
 * Frame callback of the credits: scrolls the list of mission results on background 0, prepares the
 * next result and copies each new quarter of the tilemap to video memory.
 */
void UpdateCreditsResultsScroll(void)
{
    u32 scrollOffset;

    gBg0ScrollY = (u16)(gCreditsState.scroll >> 2);
    REG_BG0VOFS = *(vu16 *)&gBg0ScrollY;
    if ((gFrameCounter & CREDITS_FADE_FRAME_MASK)
        && (*(vu16 *)&gBlendBrightness <= CREDITS_BRIGHTNESS_MAX - CREDITS_BRIGHTNESS_STEP))
    {
        *(vu16 *)&gBlendBrightness += CREDITS_BRIGHTNESS_STEP;
    }
    if (gCreditsState.scroll == ((gCreditsState.resultCount << 9) + CREDITS_RESULT_SCROLL_OFFSET))
    {
        DrawCreditsMissionResult(&gCampaignMissionResults[gCreditsState.missionIndex]);
    }
    scrollOffset = CREDITS_SCROLL_MASK & gCreditsState.scroll;
    if (scrollOffset == CREDITS_SCROLL_COPY_FIRST)
    {
        struct DmaRegs *dma;

        CopyTilemapWithOffset(gBg0TilemapBuffer, gBg0TilemapStaging, CREDITS_TILEMAP_CHUNK_COUNT, 0);
        dma = (struct DmaRegs *)CREDITS_DMA3_ADDRESS;
        dma->sad = (u32)gBg0TilemapStaging;
        dma->dad = CREDITS_BG0_TILEMAP_ADDRESS;
        dma->cnt = DMA3_COPY_FULL_TILEMAP;
        (void)dma->cnt;
    }
    if (scrollOffset == CREDITS_SCROLL_COPY_SECOND)
    {
        struct DmaRegs *dma;

        CopyTilemapWithOffset(gBg0TilemapBufferRow8, gBg0TilemapStagingRow8, CREDITS_TILEMAP_CHUNK_COUNT, 0);
        dma = (struct DmaRegs *)CREDITS_DMA3_ADDRESS;
        dma->sad = (u32)((u8 *)gBg0TilemapStagingRow8 - CREDITS_STAGING_ROW8_OFFSET);
        dma->dad = CREDITS_BG0_TILEMAP_ADDRESS;
        dma->cnt = DMA3_COPY_FULL_TILEMAP;
        (void)dma->cnt;
    }
    if (scrollOffset == CREDITS_SCROLL_COPY_THIRD)
    {
        struct DmaRegs *dma;

        CopyTilemapWithOffset(gBg0TilemapBufferRow16, gBg0TilemapStagingRow16, CREDITS_TILEMAP_CHUNK_COUNT,
                              0);
        dma = (struct DmaRegs *)CREDITS_DMA3_ADDRESS;
        dma->sad = (u32)((u8 *)gBg0TilemapStagingRow16 - CREDITS_STAGING_ROW16_OFFSET);
        dma->dad = CREDITS_BG0_TILEMAP_ADDRESS;
        dma->cnt = DMA3_COPY_FULL_TILEMAP;
        (void)dma->cnt;
    }
    if (scrollOffset == CREDITS_SCROLL_COPY_FOURTH)
    {
        struct DmaRegs *dma;

        CopyTilemapWithOffset(gBg0TilemapBufferRow24, gBg0TilemapStagingRow24, CREDITS_TILEMAP_CHUNK_COUNT,
                              0);
        dma = (struct DmaRegs *)CREDITS_DMA3_ADDRESS;
        dma->sad = (u32)((u8 *)gBg0TilemapStagingRow24 - CREDITS_STAGING_ROW24_OFFSET);
        dma->dad = CREDITS_BG0_TILEMAP_ADDRESS;
        dma->cnt = DMA3_COPY_FULL_TILEMAP;
        (void)dma->cnt;
    }
    gCreditsState.scroll++;
}

/*
 * Turns red, green and blue levels into a sepia colour: weighted brightness (3, 6, 1) for red and
 * green, half of it for blue.
 */
u16 GetSepiaColor(u16 red, u16 green, u16 blue)
{
    s32 brightness;
    u16 level;

    brightness = (s32)((red * SEPIA_RED_WEIGHT) + (green * SEPIA_GREEN_WEIGHT) + blue) / SEPIA_TOTAL_WEIGHT;
    level = (u16)brightness;
    return (u16)(level + ((((u32)level >> 1) << SEPIA_BLUE_SHIFT) + (level << SEPIA_GREEN_SHIFT)));
}

/*
 * Recolours the background and sprite palettes of the credits battle scene in sepia and sends them
 * to palette memory at once.
 */
void ApplyCreditsBattleSepia(void)
{
    s32 i;
    s32 offset;
    s8 *color;
    s8 *fadeColors;
    struct DmaRegs *dma;

    /* Background palettes 1 to 6, then the 16 sprite palettes. */
    StartPaletteFadeWithColors(CREDITS_BG_PALETTE_ADDRESS, 1, 6, 1);
    StartPaletteFadeWithColors(CREDITS_SPRITE_PALETTE_ADDRESS, 16, 16, 1);

    /* Both loops fill gPaletteBuffer[i]; the gotos and offset are needed to match. */
    i = SEPIA_BG_FIRST_COLOR;
    fadeColors = (s8 *)gPaletteFadeColors;
    color = fadeColors + SEPIA_BG_FIRST_COLOR * PALETTE_COLOR_SIZE;
nextBgColor:
    offset = i * 2;
    *(u16 *)(offset = offset + (s32)gPaletteBuffer) = GetSepiaColor(color[0], color[1], color[2]);
    color += PALETTE_COLOR_SIZE;
    i++;
    if (i <= SEPIA_BG_LAST_COLOR)
        goto nextBgColor;

    i = SEPIA_SPRITE_FIRST_COLOR;
    fadeColors = (s8 *)gPaletteFadeColors;
    color = fadeColors + SEPIA_SPRITE_FIRST_COLOR * PALETTE_COLOR_SIZE;
nextSpriteColor:
    offset = i * 2;
    *(u16 *)(offset = offset + (s32)gPaletteBuffer) = GetSepiaColor(color[0], color[1], color[2]);
    color += PALETTE_COLOR_SIZE;
    i++;
    if (i <= SEPIA_SPRITE_LAST_COLOR)
        goto nextSpriteColor;

    gPaletteBuffer[0] = 0;
    dma = (struct DmaRegs *)CREDITS_DMA3_ADDRESS;
    dma->sad = (u32)gPaletteBuffer;
    dma->dad = CREDITS_PALETTE_MEMORY_ADDRESS;
    dma->cnt = DMA3_COPY_PALETTE;
    (void)dma->cnt;
}

/*
 * Loads the current animation frame of the rank emblem in slot into video memory, at extra offset
 * vramOffset (0x10000 for sprites); only ranks 2 to 5 are animated.
 */
void AnimateRankEmblem(s32 slot, s32 vramOffset)
{
    u16 tileOffsets[2];
    s32 frameTime;
    s32 frameAddress;
    struct CreditsScreenState *state;
    u32 videoAddress;

    CopyMemory_StringMemory((u8 *)tileOffsets, (u8 *)gRankEmblemFrameTiles, sizeof(tileOffsets));
    state = &gCreditsState;
    frameTime = (u16)(state->scroll / RANK_EMBLEM_FRAME_PERIOD);
    switch (state->slotRanks[slot])
    {
    case 3:
        frameAddress = gRank3EmblemFrames[frameTime % RANK3_EMBLEM_FRAMES];
        break;
    case 2:
        frameAddress = gRank2EmblemFrames[frameTime % RANK2_EMBLEM_FRAMES];
        break;
    case 4:
    case 5:
        frameAddress = gTopRankEmblemFrames[frameTime % TOP_RANK_EMBLEM_FRAMES];
        break;
    default:
        return;
    }
    videoAddress = (tileOffsets[slot] << 5) + CREDITS_VRAM_BASE;
    ((s32 (*)(s32, s32))DecompressNow)(frameAddress, vramOffset + videoAddress);
}

/*
 * Writes a digit two tiles high (digit, 0xFF = blank) at tile (x, y) of background 0; used for the
 * three-digit number of a mission result.
 */
void DrawCreditsLargeDigit(s32 x, s32 y, u8 digit)
{
    if (digit != BLANK_DIGIT)
    {
        gBg0TilemapBuffer[(y << 5) + x] = digit + 1;
        gBg0TilemapBuffer[((y + 1) << 5) + x] = digit + 1 + LARGE_DIGIT_BOTTOM_TILE_OFFSET;
    }
}

/*
 * Writes a one-tile digit (digit, 0xFF = blank) at tile (x, y) of background 0; used for the
 * mission number.
 */
void DrawCreditsSmallDigit(s32 x, s32 y, u8 digit)
{
    u16 digitTiles[DIGIT_COUNT];
    u8 savedDigit;

    savedDigit = digit;
    CopyMemory_StringMemory((u8 *)digitTiles, gCreditsSmallDigitTiles, sizeof(digitTiles));
    if (savedDigit != BLANK_DIGIT)
    {
        gBg0TilemapBuffer[(y << 5) + x] = digitTiles[savedDigit];
    }
}

/* Writes the symbol two tiles high for rank at tile (x, y) of background 0. */
void DrawCreditsRankLetter(s32 x, s32 y, s32 rank)
{
    gBg0TilemapBuffer[(y << 5) + x] = RANK_LETTER_TOP_TILE + rank;
    gBg0TilemapBuffer[((y + 1) << 5) + x] = RANK_LETTER_BOTTOM_TILE + rank;
}

/*
 * Draws the next mission result of the credits in one of two screen slots: mission title, mission
 * number, score, rank and rank emblem. missionResult packs the mission, its score and the score
 * that gives the rank; a score of 0 leaves the slot empty.
 */
void DrawCreditsMissionResult(u32 *missionResult)
{
    u16 missionTitleTileSlots[2];
    u16 rankEmblemTileSlots[2];
    u8 resultDigits[4];
    int screenSlot;
    u16 *tilemap;
    int firstRow;
    int rank;
    int score;

    CopyMemory_StringMemory((u8 *)missionTitleTileSlots, &gCreditsMissionTitleTiles,
                            sizeof(missionTitleTileSlots));
    CopyMemory_StringMemory((u8 *)rankEmblemTileSlots, &gCreditsRankEmblemTiles, sizeof(rankEmblemTileSlots));
    screenSlot = gCreditsState.resultCount & 1;
    tilemap = &gBg0TilemapBuffer[screenSlot * (CREDITS_RESULT_SLOT_HEIGHT * TILEMAP_WIDTH)];
    firstRow = screenSlot * CREDITS_RESULT_SLOT_HEIGHT;
    rank = GetRankFromScore(CREDITS_RESULT_RANK_SCORE(*missionResult));
    if (rank > CREDITS_MAX_RANK)
    {
        /* Invalid rank; should never happen. */
        for (;;)
        {
        }
    }
    gCreditsState.resultCount++;
    gCreditsState.slotRanks[screenSlot] = 0;
    DrawTilemapRect(tilemap, gCreditsResultFrameTilemap, 0, 0, 0);
    score = CREDITS_RESULT_SCORE(*missionResult);
    if (score == 0)
    {
        FillTilemapRect(tilemap, 1, 0, CREDITS_RESULT_SLOT_WIDTH, CREDITS_RESULT_SLOT_HEIGHT, 0);
        return;
    }
    LoadCampaignMissionTitleBgTiles(*(u8 *)missionResult, missionTitleTileSlots[screenSlot]);
    DrawTilemapRect(tilemap, gCreditsMissionTitleTilemap, 1, 1,
                    missionTitleTileSlots[screenSlot] + TILE_PALETTE_BANK(MISSION_TITLE_PALETTE));
    SplitNumberIntoDigits(gCreditsState.missionIndex + 1, &resultDigits[0], &resultDigits[1],
                          (s8 *)&resultDigits[2]);
    DrawCreditsSmallDigit(CREDITS_RESULT_MISSION_DIGIT_X, firstRow, resultDigits[1]);
    DrawCreditsSmallDigit(CREDITS_RESULT_MISSION_DIGIT_X + 1, firstRow, resultDigits[2]);
    SplitNumberIntoDigits(CREDITS_RESULT_SCORE(*missionResult), &resultDigits[0], &resultDigits[1],
                          (s8 *)&resultDigits[2]);
    DrawCreditsLargeDigit(CREDITS_RESULT_SCORE_X, firstRow + CREDITS_RESULT_DIGIT_Y, resultDigits[0]);
    DrawCreditsLargeDigit(CREDITS_RESULT_SCORE_X + 1, firstRow + CREDITS_RESULT_DIGIT_Y, resultDigits[1]);
    DrawCreditsLargeDigit(CREDITS_RESULT_SCORE_X + 2, firstRow + CREDITS_RESULT_DIGIT_Y, resultDigits[2]);
    DrawCreditsRankLetter(CREDITS_RESULT_RANK_X, firstRow + CREDITS_RESULT_DIGIT_Y, rank);
    LoadRankBgTiles(rank, rankEmblemTileSlots[screenSlot]);
    DrawTilemapRect(tilemap, gRankEmblemTilemap, CREDITS_RESULT_EMBLEM_X, CREDITS_RESULT_EMBLEM_Y,
                    rankEmblemTileSlots[screenSlot]
                        + (rank == CREDITS_MAX_RANK ? TILE_PALETTE_BANK(TOP_RANK_EMBLEM_PALETTE)
                                                    : TILE_PALETTE_BANK(RANK_EMBLEM_PALETTE)));
    gCreditsState.slotRanks[screenSlot] = rank;
    gCreditsState.missionIndex++;
}

/*
 * Prepares a credits battle scene: sets its 360-frame timer, turns the layers on and starts with
 * the scene fully darkened.
 */
void InitCreditsBattleFade(struct Task *task)
{
    task->work.creditsBattle.battleTimer = CREDITS_BATTLE_DURATION;
    task->work.creditsBattle.fadeInTimer = 0;

    gDispCnt.showBg0 = 1;
    gDispCnt.showBg1 = 1;
    gDispCnt.showBg2 = 1;
    gDispCnt.showBg3 = 1;
    gDispCnt.showSprites = 1;

    gBlendCnt.effect = CREDITS_BLEND_DARKEN;
    gBlendCnt.firstTargetBg0 = 0;
    gBlendCnt.firstTargetBg1 = 0;
    gBlendCnt.firstTargetBg2 = 1;
    gBlendCnt.firstTargetBg3 = 1;
    gBlendCnt.firstTargetSprites = 1;

    gBlendCnt.secondTargetBg0 = 0;
    gBlendCnt.secondTargetBg1 = 0;
    gBlendCnt.secondTargetBg2 = 0;
    gBlendCnt.secondTargetBg3 = 0;
    gBlendCnt.secondTargetSprites = 0;

    gBlendBrightness = CREDITS_BRIGHTNESS_MAX;

    WINDOW_OUTSIDE->bg0 = 1;
    WINDOW_OUTSIDE->bg1 = 1;
    WINDOW_OUTSIDE->bg2 = 0;
    WINDOW_OUTSIDE->bg3 = 0;
    WINDOW_OUTSIDE->sprites = 0;

    gBg2ScrollX = CREDITS_BATTLE_BG_SCROLL;
    gBg3ScrollX = CREDITS_BATTLE_BG_SCROLL;
}

/*
 * Brightens the credits battle scene at its start, darkens it at its end, closes the battle when
 * the timer runs out, and keeps window 0 on the area of the scene.
 */
void UpdateCreditsBattleFade(struct Task *task)
{
    gBlendBrightness = 0;
    /* The battle animation is held still during both fades. */
    if (task->work.creditsBattle.fadeInTimer <= CREDITS_BATTLE_FADE_DURATION)
    {
        gBlendBrightness =
            CREDITS_BRIGHTNESS_MAX - task->work.creditsBattle.fadeInTimer / CREDITS_BATTLE_FADE_STEP_FRAMES;
        gBattleAnimationTimer--;
    }
    if (task->work.creditsBattle.battleTimer <= CREDITS_BATTLE_FADE_DURATION)
    {
        gBlendBrightness =
            CREDITS_BRIGHTNESS_MAX - task->work.creditsBattle.battleTimer / CREDITS_BATTLE_FADE_STEP_FRAMES;
        gBattleAnimationTimer--;
    }
    if (task->work.creditsBattle.battleTimer == 0)
    {
        StopDemoBattle();
        task->work.creditsBattle.battleTimer = CREDITS_BATTLE_END_PAUSE;
        ClearTaskUpdateFunction(gCurrentTask);
    }
    task->work.creditsBattle.fadeInTimer++;
    task->work.creditsBattle.battleTimer--;
    gDispCnt.window1Enabled = 0;
    gWindow0Left = CREDITS_BATTLE_WINDOW_LEFT;
    gWindow0Top = 0;
    gWindow0Right = CREDITS_BATTLE_WINDOW_RIGHT;
    gWindow0Bottom = CREDITS_BATTLE_WINDOW_BOTTOM;
}

/* Counts down the pause after a credits battle scene, then lets the task go on. */
void WaitCreditsBattleDelay(struct Task *task)
{
    if (--task->work.creditsBattle.battleTimer < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Sets up the credits: backgrounds, palettes, mission results graphics, staff text graphics, fade-
 * in, and the frame callback that scrolls the results.
 */
void InitCreditsScreen(struct Task *task)
{
    s32 clearValue;
    struct DmaRegs *dma;

    clearValue = 0;
    CpuFastSet(&clearValue, (void *)CREDITS_VRAM_BASE, CREDITS_VRAM_CLEAR_SIZE);
    SetBgTilesetAddress(&gBg0Cnt, (void *)CREDITS_VRAM_BASE);
    SetBgTilesetAddress(&gBg1Cnt, (void *)CREDITS_BG1_TILES_ADDRESS);
    SetBgTilesetAddress(&gBg2Cnt, (void *)CREDITS_BG2_TILES_ADDRESS);
    SetBgTilesetAddress(&gBg3Cnt, (void *)CREDITS_BG3_TILES_ADDRESS);
    SetBgTilemapAddress(&gBg0Cnt, (void *)CREDITS_BG0_TILEMAP_ADDRESS);
    SetBgTilemapAddress(&gBg1Cnt, (void *)CREDITS_BG1_TILEMAP_ADDRESS);
    SetBgTilemapAddress(&gBg2Cnt, (void *)CREDITS_BG2_TILEMAP_ADDRESS);
    SetBgTilemapAddress(&gBg3Cnt, (void *)CREDITS_BG3_TILEMAP_ADDRESS);
    gDispCnt.showBg0 = 1;
    gDispCnt.showBg1 = 0;
    gDispCnt.showBg2 = 0;
    gDispCnt.showBg3 = 0;
    gDispCnt.showSprites = 0;
    ResetWindowRegisters();
    ResetBlendRegisters();
    LoadPalette(&gRankEmblemPalette, CREDITS_RANK_EMBLEM_PALETTE_OFFSET, CREDITS_RANK_EMBLEM_PALETTE_COLORS);
    LoadCreditsBgPalette(0xF);
    QueueCopy(&gCreditsResultTiles, (void *)CREDITS_VRAM_BASE, CREDITS_RESULT_TILES_SIZE);
    FillTilemapRect(gBg0TilemapBuffer, CREDITS_RESULT_SLOT_WIDTH, 0, CREDITS_RESULT_SLOT_WIDTH,
                    2 * CREDITS_RESULT_SLOT_HEIGHT, 0);
    DrawTilemapRect(gBg0TilemapBuffer, gCreditsResultFrameTilemap, 0, 0, 0);
    DrawTilemapRect(gBg0TilemapBuffer, gCreditsResultFrameTilemap, 0, CREDITS_RESULT_SLOT_HEIGHT, 0);
    FillTilemapRect(gBg0TilemapBuffer, 1, 0, CREDITS_RESULT_SLOT_WIDTH, 2 * CREDITS_RESULT_SLOT_HEIGHT, 0);
    DrawTilemapRect(gBg0TilemapBuffer, gRankEmblemTilemap, 5, 20, CREDITS_RANK_LEFT_TILE_ATTR);
    DrawTilemapRect(gBg0TilemapBuffer, gRankEmblemTilemap, 9, 20, CREDITS_RANK_RIGHT_TILE_ATTR);
    CopyTilemapWithOffset(gBg0TilemapBuffer, gBg0TilemapStaging, CREDITS_TILEMAP_COPY_COUNT, 0);
    task->work.creditsScreen.battleIndex = 0;
    task->work.creditsScreen.timer = CREDITS_FADE_IN_FRAMES;
    ClearPaletteFades();
    StartPaletteFadeWithColors(&gStaffCreditsPalette, 0, 1, 1);
    StartPaletteFadeWithColors(&gVictoryBannerPalette, 7, 1, 1);
    UpdatePaletteFades();
    dma = (struct DmaRegs *)CREDITS_DMA3_ADDRESS;
    dma->sad = (u32)gBg0TilemapStaging;
    dma->dad = CREDITS_BG0_TILEMAP_ADDRESS;
    dma->cnt = DMA3_COPY_FULL_TILEMAP;
    (void)dma->cnt;
    ClearFrameCallbacks();
    AddFrameCallback((s32)UpdateCreditsResultsScroll);
    LoadStaffCreditsGraphics();
}

/*
 * Advances the opening palette fade of the credits every 8 frames and goes on when the timer runs
 * out.
 */
void UpdateCreditsFadeIn(struct Task *task)
{
    if (--task->work.creditsScreen.timer < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
    if (!(CREDITS_FADE_IN_INTERVAL_MASK & task->work.creditsScreen.timer))
    {
        UpdatePaletteFades();
    }
}

/*
 * Starts the next demonstration battle whenever none is running, and animates the rank emblems of
 * the two visible results.
 */
void UpdateCreditsBattles(struct Task *task)
{
    if (FindTaskByScript((s32)&gCreditsBattleTaskScript) == -1)
    {
        StartCreditsBattle(task->work.creditsScreen.battleIndex++);
        CreateTask(&gCreditsBattleTaskScript, CREDITS_BATTLE_TASK_PRIORITY);
    }
    WINDOW_OUTSIDE->bg0 = 1;
    WINDOW_OUTSIDE->bg1 = 1;
    WINDOW_OUTSIDE->bg2 = 0;
    WINDOW_OUTSIDE->bg3 = 0;
    WINDOW_OUTSIDE->sprites = 0;
    AnimateRankEmblem(0, 0);
    AnimateRankEmblem(1, 0);
    gWindow0Right = CREDITS_BATTLE_WINDOW_RIGHT;
}

/* Starts a fade of all palettes to black and sets a 128-frame timer. */
void StartCreditsFadeOut(struct Task *task)
{
    ((s32 (*)(s32))StartScreenFadeFromNormal)(FADE_STEP_TO_BLACK);
    task->work.creditsScreen.timer = CREDITS_FADE_OUT_FRAMES;
}

/* Advances the fade-out of the credits every 4 frames and goes on when the timer runs out. */
void UpdateCreditsFadeOut(struct Task *task)
{
    if (--task->work.creditsScreen.timer < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
    if (!(CREDITS_FADE_OUT_INTERVAL_MASK & task->work.creditsScreen.timer))
    {
        ApplyPaletteFades();
        RequestPaletteUpdate();
    }
}

/*
 * Closes the battle scene, removes the frame callbacks of the credits and ends the battle scene
 * task.
 */
void EndCreditsBattles(void)
{
    StopDemoBattle();
    ClearFrameCallbacks();
    EndTaskByScript((s32)&gCreditsBattleTaskScript);
    ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Unpacks and shows the full-screen page that follows the staff pages on background 1, and starts
 * its fade-in from black.
 */
void ShowCreditsFinalPage(struct Task *task)
{
    u16 *tilemap;

    tilemap = AllocateMemory(CREDITS_PAGE_TILEMAP_SIZE);
    LZ77UnCompWram(&gCreditsFinalPageTilemap, (s32)tilemap);
    DrawTilemapRect(gBg1TilemapStaging, tilemap, 0, 0, 0);
    QueueCopy(gBg1TilemapStaging, (void *)CREDITS_BG1_TILEMAP_ADDRESS, CREDITS_PAGE_TILEMAP_SIZE);
    FreeMemory((s32)tilemap);
    gDispCnt.showBg0 = 0;
    gDispCnt.showBg2 = 0;
    gDispCnt.showBg3 = 0;
    ResetWindowRegisters();
    ClearPaletteFades();
    LoadPalette(&gStaffCreditsPalette, 0, CREDITS_STAFF_PALETTE_COLORS);
    StartScreenFadeFromBlack(FADE_STEP_FROM_BLACK);
    ApplyPaletteFades();
    task->work.creditsScreen.timer = CREDITS_FADE_OUT_FRAMES;
}

/*
 * Advances the fade-in of the final credits page every 4 frames and goes on when the timer runs
 * out.
 */
void UpdateCreditsFinalPageFadeIn(struct Task *task)
{
    if (--task->work.creditsScreen.timer < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
    if (!(CREDITS_FADE_OUT_INTERVAL_MASK & task->work.creditsScreen.timer))
    {
        ApplyPaletteFades();
        RequestPaletteUpdate();
    }
}

/*
 * Sets up the final campaign result screen after the credits: background picture, palettes (two
 * versions chosen by a campaign flag), score digits, window and fade-in.
 */
void InitCampaignRankScreen(struct Task *task)
{
    int row, column, zero;
    int tileNumber;
    u16 *fadeCounter;
    s16 *timer;
    u16 timerSetting;

    SetupBackgrounds(&gDefaultBackgroundSetup);
    gDispCnt.showBg0 = 0;
    gDispCnt.showBg1 = 0;
    gDispCnt.showSprites = 0;
    ResetWindowRegisters();
    ResetBlendRegisters();
    ((s32 (*)(void *, s32))DecompressNow)(&gCampaignRankBackgroundTiles, CREDITS_BG2_TILES_ADDRESS);
    ((s32 (*)(void *, s32))DecompressNow)(&gCampaignRankSpriteTiles, CREDITS_CAMPAIGN_RANK_SPRITES_ADDRESS);
    LoadPalette(&gCommonSpritePalette, CREDITS_SCORE_DIGIT_PALETTE, CREDITS_STAFF_PALETTE_COLORS);
    LoadPalette(&gCommonSpritePalette, CREDITS_SCORE_DIGIT_ALT_PALETTE, CREDITS_STAFF_PALETTE_COLORS);
    ClearPaletteFades();
    if (gPlayerProgress[PLAYER_PROGRESS_CAMPAIGN_RANK_ALT] != 0)
    {
        StartPaletteFadeWithColors(&gCampaignRankAltPalettes, 0, 1, 1);
        LoadPalette(&gCampaignRankAltPalettes + CREDITS_STAFF_PALETTE_COLORS, CREDITS_RANK_SCREEN_PALETTE,
                    CREDITS_STAFF_PALETTE_COLORS);
    }
    else
    {
        StartPaletteFadeWithColors(&gCampaignRankBackgroundPalette, 0, 1, 1);
        LoadPalette(&gPlayerRankTitleFlashPalette, CREDITS_RANK_SCREEN_PALETTE, CREDITS_STAFF_PALETTE_COLORS);
    }
    UpdatePaletteFades();
    LoadScoreDigitSpriteTiles(CREDITS_SCORE_DIGIT_TILES_START);
    PadDigitTilesForScaling(CREDITS_SCORE_DIGIT_TILES_PADDED, 0);

    /* The picture is stored as two halves of 16 columns, left then right. */
    tileNumber = 0;
    row = 0;
    timer = &task->work.campaignRankScreen.timer;
    fadeCounter = &task->work.campaignRankScreen.fadeCounter;
    for (; row < CREDITS_RANK_SCREEN_ROWS; row++)
    {
        for (column = 0; column < CREDITS_RANK_SCREEN_COLUMNS; column++)
        {
            gBg3TilemapBuffer[row * TILEMAP_WIDTH + column] = tileNumber++;
        }
    }
    for (row = 0; row < CREDITS_RANK_SCREEN_ROWS; row++)
    {
        for (column = 0; column < CREDITS_RANK_SCREEN_COLUMNS; column++)
        {
            u16 *line = &gBg3TilemapBuffer[row * TILEMAP_WIDTH];
            line += CREDITS_RANK_SCREEN_COLUMNS;
            line[column] = tileNumber++;
        }
    }

    zero = 0;
    RequestBg3TilemapUpdate();
    LoadWindowGraphics(0);
    DrawWindow(CREDITS_RANK_DIALOG_X, CREDITS_RANK_DIALOG_Y, CREDITS_RANK_DIALOG_WIDTH,
               CREDITS_RANK_DIALOG_HEIGHT);
    RequestBg0TilemapUpdate();

    gWindow0Left = CREDITS_WINDOW_OFFSCREEN_LEFT;
    gWindow0Top = zero;
    gWindow0Right = CREDITS_WINDOW_OFFSCREEN_LEFT;
    gWindow0Bottom = CREDITS_WINDOW_BOTTOM;

    gDispCnt.window0Enabled = 1;
    gDispCnt.window1Enabled = 0;

    gWindowInside.window0Bg0 = 1;
    gWindowInside.window0Bg1 = 1;
    gWindowInside.window0Bg2 = 1;
    gWindowInside.window0Bg3 = 1;
    gWindowInside.window0Sprites = 1;

    WINDOW_OUTSIDE->bg0 = 0;
    WINDOW_OUTSIDE->bg1 = 0;
    WINDOW_OUTSIDE->bg2 = 0;
    WINDOW_OUTSIDE->bg3 = 1;
    WINDOW_OUTSIDE->sprites = 1;

    timerSetting = CREDITS_RANK_SCREEN_TIMER;
    *timer = timerSetting;
    *fadeCounter = zero;
    SetSoundEffectVolume(timerSetting + CREDITS_RANK_SCREEN_VOLUME);
}

/*
 * Advances the fade-in of the final campaign result screen every 2 frames, then turns sprites on
 * and goes on.
 */
void UpdateCampaignRankFadeIn(struct Task *task)
{
    task->work.campaignRankScreen.fadeCounter++;
    task->work.campaignRankScreen.timer--;
    if (!(CREDITS_RANK_FADE_FRAME_MASK & task->work.campaignRankScreen.fadeCounter))
    {
        UpdatePaletteFades();
    }
    if (task->work.campaignRankScreen.timer < 0)
    {
        gDispCnt.showSprites = 1;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * After its start delay, draws one title sprite of the final result screen while its scaling
 * settles to normal size.
 */
void UpdateTitleLetterZoom(struct Task *task)
{
    s32 matrixSin;
    s32 matrixNegSin;
    s32 matrixCos;

    if (task->work.titleLetter.delay != 0)
    {
        task->work.titleLetter.delay--;
        return;
    }
    matrixCos = (s16)(GetCos(0) * 4 / (task->work.titleLetter.extraScale + SPRITE_TRANSFORM_ONE));
    matrixNegSin = (s16)(-(GetSin(0) * 4) / (task->work.titleLetter.extraScale + SPRITE_TRANSFORM_ONE));
    matrixSin = (s16)(GetSin(0) * 4 / (task->work.titleLetter.extraScale + SPRITE_TRANSFORM_ONE));
    ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(
        task->work.titleLetter.matrixIndex, matrixCos, matrixNegSin, matrixSin,
        (s16)(GetCos(0) * 4 / (task->work.titleLetter.extraScale + SPRITE_TRANSFORM_ONE)));
    if (task->work.titleLetter.extraScale == 0)
    {
        DrawSprite(*(s16 *)&task->work.titleLetter.x, *(s16 *)&task->work.titleLetter.y,
                   (s32)&gTitleLetterSprite, task->work.titleLetter.tileAttr);
    }
    else
    {
        DrawSprite(*(s16 *)&task->work.titleLetter.x, *(s16 *)&task->work.titleLetter.y,
                   task->work.titleLetter.sprite, task->work.titleLetter.tileAttr);
    }
    task->work.titleLetter.extraScale >>= 1;
}

/* Sets the bounce of a title sprite on the final result screen to its first step. */
void InitTitleLetterBounce(struct Task *task)
{
    task->work.titleLetter.bounceIndex = TITLE_BOUNCE_START;
}

/*
 * Draws a title sprite of the final result screen with a vertical offset from the bounce table,
 * until it comes to rest.
 */
void UpdateTitleLetterBounce(struct Task *task)
{
    s32 newY;

    newY = task->work.titleLetter.y + gTitleLetterBounceOffsets[task->work.titleLetter.bounceIndex];
    task->work.titleLetter.screenY = newY;
    DrawSprite(*(s16 *)&task->work.titleLetter.x, (s16)newY, (s32)&gTitleLetterSprite,
               task->work.titleLetter.tileAttr);
    if (task->work.titleLetter.bounceIndex != 0)
    {
        task->work.titleLetter.bounceIndex--;
    }
}

/*
 * Creates the animated title sprites of the final result screen from one of two layouts (x, y,
 * tile, start delay), chosen by a campaign flag.
 */
void CreateCampaignRankTitle(void)
{
    struct TitleLetterLayouts layouts;
    struct TitleLetterLayoutEntry *entry;
    struct Task *task;
    s32 index;
    s32 spriteIndex;
    s32 *zoomSprites;

    CopyMemory_StringMemory((u8 *)layouts.normal, gCampaignRankTitleLayout, sizeof(layouts.normal));
    CopyMemory_StringMemory((u8 *)layouts.alternate, gCampaignRankAltTitleLayout, sizeof(layouts.alternate));
    entry = gPlayerProgress[PLAYER_PROGRESS_CAMPAIGN_RANK_ALT] != 0 ? layouts.alternate : layouts.normal;
    index = 0;
    if (entry->x < 0)
    {
        return;
    }
    zoomSprites = gTitleLetterZoomSprites;
    do
    {
        task = CreateTask(gTitleLetterTaskScript, 0);
        task->work.titleLetter.x = entry->x;
        task->work.titleLetter.y = entry->y;
        spriteIndex = index % TITLE_SPRITE_COUNT;
        task->work.titleLetter.sprite = zoomSprites[spriteIndex];
        task->work.titleLetter.tileAttr = entry->tileAttr;
        task->work.titleLetter.delay = entry->delay;
        task->work.titleLetter.matrixIndex = spriteIndex;
        task->work.titleLetter.extraScale = SPRITE_TRANSFORM_ONE;
        entry++;
        index++;
    } while (entry->x >= 0);
}

/*
 * Stops the zoom step of all the title sprites of the final result screen, so that their scripts
 * go on to the bounce.
 */
void StartCampaignRankTitleBounce(void)
{
    ClearTaskUpdateFunctionsByScript((s32)gTitleLetterTaskScript);
}

/*
 * Prepares the panel that slides in with the overall campaign rank, and loads the rank emblem and
 * its palette.
 */
void InitCampaignRankPanel(struct Task *task)
{
    s32 rank = ((s32 (*)())GetCampaignRank)();

    task->work.rankPanel.x = CREDITS_RANK_PANEL_X;
    task->work.rankPanel.y = CREDITS_RANK_PANEL_Y;
    task->work.rankPanel.sprite = (s32)gCampaignRankPanelSprite;
    task->work.rankPanel.tileAttr = gPlayerProgress[PLAYER_PROGRESS_CAMPAIGN_RANK_ALT]
                                        ? CREDITS_RANK_PANEL_ALT_TILE
                                        : CREDITS_RANK_PANEL_TILE;
    task->work.rankPanel.positionIndex = CREDITS_RANK_PANEL_POSITIONS;
    LoadRankBgTiles(rank, CREDITS_RANK_EMBLEM_TILES);
    if (rank == CREDITS_MAX_RANK)
    {
        LoadPalette(&gTopRankEmblemPalette, CREDITS_TOP_RANK_PALETTE, CREDITS_STAFF_PALETTE_COLORS);
    }
    else
    {
        LoadPalette(&gRankEmblemPalette, CREDITS_TOP_RANK_PALETTE, CREDITS_STAFF_PALETTE_COLORS);
    }
}

/*
 * Slides the overall rank panel in from the right using a position table, and updates its sprites,
 * background scroll and window.
 */
void UpdateCampaignRankPanel(struct Task *task)
{
    s16 *positions = gCampaignRankPanelPositions;
    s16 x;

    x = positions[task->work.rankPanel.positionIndex];
    task->work.rankPanel.x = x;
    DrawSprite((s16)(x + 4), (s16)(task->work.rankPanel.y - 1), task->work.rankPanel.sprite,
               task->work.rankPanel.tileAttr);
    DrawSprite((s16)(task->work.rankPanel.x + CREDITS_RANK_PANEL_EMBLEM_X), (s16)(task->work.rankPanel.y + 8),
               (s32)&gCampaignRankEmblemSprite, CREDITS_RANK_PANEL_EMBLEM_ATTR);
    DrawSprite((s16)(task->work.rankPanel.x + CREDITS_RANK_PANEL_SUFFIX_X),
               (s16)(task->work.rankPanel.y + CREDITS_RANK_PANEL_SUFFIX_Y), (s32)&gRankingRowSuffixSprite, 0);
    gBg0ScrollX = *(vu16 *)&gBg2ScrollX =
        (u16)(CREDITS_RANK_PANEL_SCROLL_BASE - ((u16 *)positions)[task->work.rankPanel.positionIndex]);
    gWindow0Left = (s8)task->work.rankPanel.x;
    gWindow0Top = 0;
    gWindow0Right = CREDITS_RANK_PANEL_X;
    gWindow0Bottom = CREDITS_WINDOW_BOTTOM;
    if (task->work.rankPanel.positionIndex != 0)
    {
        task->work.rankPanel.positionIndex--;
    }
}

/*
 * Draws the text of the overall campaign rank into sprite tiles and stores the rank for the emblem
 * animation.
 */
void LoadCampaignRankText(void)
{
    s32 rank = ((s32 (*)())GetCampaignRank)();

    LoadRankTextTiles(CREDITS_RANK_TEXT_TILE, (u16)(CREDITS_MAX_RANK - rank));
    gCreditsState.slotRanks[0] = rank;
}

/*
 * Animates the overall rank emblem and, when A, B or Start is pressed, starts the screen and music
 * fade-out.
 */
void UpdateCampaignRankInput(struct Task *task)
{
    if (gKeyState->pressed & CREDITS_CONFIRM_KEYS)
    {
        task->work.campaignRankScreen.timer = CREDITS_FADE_IN_FRAMES;
        ((s32 (*)(s32))StartScreenFadeFromNormal)(FADE_STEP_TO_BLACK);
        ClearTaskUpdateFunction(gCurrentTask);
        m4aMPlayFadeOut(&gMusicPlayerBgm, CREDITS_MUSIC_FADE_OUT_FRAMES);
    }
    gCreditsState.scroll++;
    AnimateRankEmblem(0, CREDITS_RANK_PANEL_EMBLEM_VRAM);
}

/*
 * Advances the fade-out of the final result screen, then ends its digit, panel, rank text and
 * title tasks and resets the sound.
 */
void UpdateCampaignRankFadeOut(struct Task *task)
{
    s32 i;

    if (!(--task->work.campaignRankScreen.timer & CREDITS_RANK_FADE_OUT_FRAME_MASK))
    {
        UpdatePaletteFades();
    }
    if (task->work.campaignRankScreen.timer < 0)
    {
        for (i = 0; i < SCORE_DIGIT_COUNT; i++)
        {
            EndTaskByScript((s32)&gScoreDigitTaskScript);
        }
        EndTaskByScript((s32)&gCampaignRankPanelTaskScript);
        EndTaskByScript((s32)&gRankTextTaskScript);
        ClearTaskUpdateFunctionsByScript((s32)gTitleLetterTaskScript);
        InitSound();
        SetSoundSampleRate(3);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Splits the average campaign score into three digits and creates an animated sprite for each,
 * skipping blank leading digits.
 */
void CreateCampaignScoreDigits(void)
{
    u8 digits[SCORE_DIGIT_COUNT];
    struct Task *task;

    SplitNumberIntoDigits(GetCampaignAverageScore(), &digits[0], &digits[1], (s8 *)&digits[2]);
    if (digits[0] != BLANK_DIGIT)
    {
        task = CreateTask(&gScoreDigitTaskScript, 0);
        task->work.scoreDigit.x = SCORE_DIGIT_X_HUNDREDS;
        task->work.scoreDigit.y = SCORE_DIGIT_Y;
        task->work.scoreDigit.screenY = SCORE_DIGIT_SCREEN_Y;
        task->work.scoreDigit.digit = digits[0];
        task->work.scoreDigit.matrixIndex = SCORE_DIGIT_MATRIX_HUNDREDS;
        task->work.scoreDigit.bounceIndex = SCORE_DIGIT_BOUNCE_START;
        task->work.scoreDigit.delay = SCORE_DIGIT_DELAY_HUNDREDS;
    }
    if (digits[1] != BLANK_DIGIT)
    {
        task = CreateTask(&gScoreDigitTaskScript, 0);
        task->work.scoreDigit.x = SCORE_DIGIT_X_TENS;
        task->work.scoreDigit.y = SCORE_DIGIT_Y;
        task->work.scoreDigit.screenY = SCORE_DIGIT_SCREEN_Y;
        task->work.scoreDigit.digit = digits[1];
        task->work.scoreDigit.matrixIndex = SCORE_DIGIT_MATRIX_TENS;
        task->work.scoreDigit.bounceIndex = SCORE_DIGIT_BOUNCE_START;
        task->work.scoreDigit.delay = SCORE_DIGIT_DELAY_TENS;
    }
    task = CreateTask(&gScoreDigitTaskScript, 0);
    task->work.scoreDigit.x = SCORE_DIGIT_X_UNITS;
    task->work.scoreDigit.y = SCORE_DIGIT_Y;
    task->work.scoreDigit.screenY = SCORE_DIGIT_SCREEN_Y;
    task->work.scoreDigit.digit = digits[2];
    task->work.scoreDigit.matrixIndex = SCORE_DIGIT_MATRIX_UNITS;
    task->work.scoreDigit.bounceIndex = SCORE_DIGIT_BOUNCE_START;
    task->work.scoreDigit.delay = SCORE_DIGIT_DELAY_UNITS;
}

/*
 * Resets the credits state and scrolling, starts the music and launches the credits task, which
 * ends with the final campaign result.
 */
void StartCredits(void)
{
    SoundMode_rev01(SOUND_MODE_CREDITS);
    gCreditsState.scroll = 0;
    gCreditsState.missionIndex = 0;
    gCreditsState.resultCount = 0;
    gCreditsState.slotRanks[0] = 0;
    gCreditsState.slotRanks[1] = 0;
    gBg0ScrollY = 0;
    gBg1ScrollY = 0;
    PlayMusic(MUSIC_CREDITS);
    CreateTask(&gCreditsTaskScript, CREDITS_TASK_PRIORITY);
}

/* Returns true while the credits task is still running. */
u8 IsCreditsActive(void)
{
    return FindTaskByScript((s32)&gCreditsTaskScript) != -1;
}

/* Loads the staff text tiles into video memory and clears the background 1 tilemaps. */
void LoadStaffCreditsGraphics(void)
{
    ((s32 (*)(void *, s32))DecompressNow)(&gStaffCreditsTiles, STAFF_CREDITS_TILES_ADDRESS);
    ClearBgTile(STAFF_CLEAR_TILE);
    FillTilemapRect(&gBg1TilemapStaging, 0, 0, STAFF_MAP_SIZE, STAFF_MAP_SIZE, STAFF_BLANK_TILE);
    FillTilemapRect(&gBg1TilemapBuffer, 0, 0, STAFF_MAP_SIZE, STAFF_MAP_SIZE, STAFF_BLANK_TILE);
    RequestBg1TilemapUpdate();
}

/* Prepares the staff text palette for fading and resets the page number and page timer. */
void InitStaffCredits(struct Task *task)
{
    StartPaletteFadeWithColors(&gStaffCreditsPalette, STAFF_PALETTE_INDEX, 1, 1);
    task->work.staffCredits.pageIndex = 0;
    task->work.staffCredits.timer = 0;
}

/*
 * Shows the staff pages one after another on the right side, fading each in and out; Start or the
 * end of the list moves the credits on.
 */
void UpdateStaffCredits(struct Task *task)
{
    s32 pageTimer;
    u16 *tilemap;

    if (gKeyState->pressed & KEY_START)
    {
        ClearTaskUpdateFunctionsByScript((s32)&gCreditsTaskScript);
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }

    pageTimer = task->work.staffCredits.timer;
    if (pageTimer == 0)
    {
        if (gStaffCreditsPages[task->work.staffCredits.pageIndex].tilemap == 0)
        {
            ClearTaskUpdateFunctionsByScript((s32)&gCreditsTaskScript);
            ClearTaskUpdateFunction(gCurrentTask);
            return;
        }
        tilemap = AllocateMemory(STAFF_PAGE_ALLOC_SIZE);
        LZ77UnCompWram(gStaffCreditsPages[task->work.staffCredits.pageIndex].tilemap, (s32)tilemap);
        DrawTilemapRect(gBg1TilemapStaging, tilemap, STAFF_PAGE_X, 0, STAFF_PAGE_TILE_ATTR);
        QueueCopy(gBg1TilemapStaging, (void *)CREDITS_BG1_TILEMAP_ADDRESS, CREDITS_PAGE_TILEMAP_SIZE);
        FreeMemory((s32)tilemap);
        task->work.staffCredits.fadeLevel = 0;
    }

    if ((task->work.staffCredits.timer & STAFF_FADE_INTERVAL_MASK) == 0)
    {
        if (task->work.staffCredits.timer <= STAFF_FADE_UP_TIMER
            && task->work.staffCredits.fadeLevel <= STAFF_FADE_MAX_LEVEL)
        {
            ClearPaletteFades();
            gPaletteFadeSteps[STAFF_PALETTE_INDEX] = FADE_STEP_FROM_BLACK;
            ApplyPaletteFades();
            RequestPaletteUpdate();
            task->work.staffCredits.fadeLevel++;
        }
        if (task->work.staffCredits.timer
                >= gStaffCreditsPages[task->work.staffCredits.pageIndex].duration - STAFF_FADE_DOWN_MARGIN
            && task->work.staffCredits.fadeLevel > 0)
        {
            ClearPaletteFades();
            gPaletteFadeSteps[STAFF_PALETTE_INDEX] = FADE_STEP_TO_BLACK;
            ApplyPaletteFades();
            RequestPaletteUpdate();
            task->work.staffCredits.fadeLevel--;
        }
    }

    task->work.staffCredits.timer++;
    if (task->work.staffCredits.timer >= gStaffCreditsPages[task->work.staffCredits.pageIndex].duration)
    {
        task->work.staffCredits.pageIndex++;
        task->work.staffCredits.timer = 0;
    }
}

/*
 * Starts demonstration battle number battleIndex of the credits, with the two sides described in a
 * table; sound effects are heard only in the first two.
 */
void StartCreditsBattle(s32 battleIndex)
{
    struct CreditsBattle *battle = &gCreditsBattles[battleIndex];
    s32 isStaged;
    s32 leftWeapon;
    s32 rightWeapon;
    s32 volume;

    isStaged = FALSE;
    if (battle->weapon == CREDITS_BATTLE_STAGED)
    {
        isStaged = TRUE;
    }
    /* The staged mark itself is replaced by setting 1. */
    leftWeapon = battle->weapon == CREDITS_BATTLE_STAGED ? 1 : battle->weapon;
    rightWeapon = battle->rightWeapon == CREDITS_BATTLE_STAGED ? 1 : battle->rightWeapon;
    switch (battleIndex)
    {
    case 0:
        volume = CREDITS_BATTLE_VOLUME_FIRST;
        break;
    case 1:
        volume = CREDITS_BATTLE_VOLUME_SECOND;
        break;
    default:
        volume = 0;
        break;
    }
    SetSoundEffectVolume(volume);
    StartDemoBattle(0, 1, battle->terrain, battle->unit, leftWeapon, BATTLE_FULL_HP, 0, 0, 2,
                    battle->rightTerrain, battle->rightUnit, rightWeapon, BATTLE_FULL_HP, BATTLE_FULL_HP,
                    isStaged, 0, DEMO_BATTLE_NO_TIMER_STOP);
    gBattleStateFlags.keepsSceneryScroll = 0;
}
