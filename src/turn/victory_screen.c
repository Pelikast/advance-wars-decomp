/*
 * Victory and defeat screens: results panel, score bars, rank display, victory banner, defeat
 * banner and the ending dialogues.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "link.h"
#include "title.h"
#include "sound.h"
#include "lib.h"

#define NORMAL_SPRITE_SCALE 0x100
#define DOUBLE_SPRITE_SCALE 0x200

/* Results of the battle, shared by the victory and defeat screens. */
struct VictoryResultsWork
{
    u8 filler00[0x2e];
    u8 winner;         /* 0x2e: player whose results are shown */
    u8 totalScoreDone; /* 0x2f: set when the total score counter has finished */
    u8 filler30[0x10];
    u8 defeatBannerExit; /* 0x40: set to slide the defeat letters out */
    u8 filler41[0x05];
    u8 waitForConfirm; /* 0x46: set to wait for A before ending */
};

extern struct VictoryResultsWork *gBattleResultsWork;
extern u8 gDefeatLetterAnimations;
extern u8 gDefeatLetterTaskScript;
extern u8 gRankLabelAnimations;
extern u8 gResultsSpritesLandedCount;
extern u8 gScoreBarsTaskScript;
extern u8 gScoreLabelAnimations;
extern u8 gThirdScoreLabelAnimations;
extern u8 gTotalScorePanelTaskScript;
extern u8 gTotalScoreSpriteAnimations;
extern u8 gTotalScoreTaskScript;
extern u8 gVictoryBannerPieceTaskScript;
extern u8 gVictoryResultsDone;
extern u8 gZoomingResultsTextTaskScript;
extern u8 gRankAwardDialogue;
extern u8 gRankAwardEndDialogue;
extern u8 gDefeatBannerTiles;
extern u8 gDefeatBannerPalette;
extern u8 gDefeatLetterTileOffsets[];
extern const u8 gDefeatBannerTaskScript[];
extern u8 gVictoryBannerTiles;
extern u8 gVictoryHeadingSprite;
extern const u8 gVictoryHeadingTaskScript[];
extern u8 gVictoryResultsTaskScript;
extern const u8 gVictoryCoPortraitTaskScript[];
extern u8 gVictoryScreenEndDialogue;
extern u8 gDefeatScreenTiles;
extern const u8 gResultsRankTaskScript[];
extern s32 gTrainingVictoryDialogues[];

/* Sprite positions are kept in fixed point: whole pixels shifted left by 8. */
#define FIXED_POINT_SHIFT 8
#define FIXED_POINT_SCALE 256

/* Mask that wraps a horizontal sprite position around the screen. */
#define SCREEN_WRAP_MASK 0x1FF

/* Sounds played by the results screens. */
#define SOUND_SPRITE_LAND 0x79
#define SOUND_SCORE_TICK  0x77

/* Palette and tiles of the victory banner and of the defeat letters. */
#define BANNER_SPRITE_PALETTE      3
#define VICTORY_BANNER_TILE_BASE   0x28D
#define VICTORY_BANNER_PIECE_TILES 0x10
#define DEFEAT_LETTER_TILE_BASE    0x14D

/* Placement of the victory banner pieces: starting and final positions. */
#define VICTORY_BANNER_PIECE_COUNT   4
#define VICTORY_BANNER_INTERVAL      5
#define VICTORY_BANNER_INTRO_END     16
#define VICTORY_BANNER_START_X       0x48
#define VICTORY_BANNER_START_Y       0x48
#define VICTORY_BANNER_FINAL_Y       0x26
#define VICTORY_BANNER_PIECE_SPACING 32

/* Height of the defeat letters once they have moved up. */
#define DEFEAT_LETTER_FINAL_Y 0x10

/* Tiles and placement of the total score digits. */
#define SCORE_DIGIT_TILE_BASE    0x31E
#define SCORE_DIGIT_TILE_STRIDE  4
#define SCORE_DIGIT_PALETTE_BITS (-0x1000) /* palette 15 in the tile attribute */
#define SCORE_DIGIT_X            0x33
#define SCORE_DIGIT_Y            0x59
#define SCORE_DIGIT_SPACING      13

/* The total score counter moves by a fraction of the score each frame, at least 2. */
#define SCORE_COUNTER_DIVISOR  125U
#define SCORE_COUNTER_MIN_STEP 2

/* Pictures of the rank text and of the rank label. */
#define RANK_PICTURE_BASE  0x4E
#define RANK_LABEL_PICTURE 0x57

/* Pictures of the three score labels (speed, power and technique). */
#define SPEED_LABEL_PICTURE     0x54
#define POWER_LABEL_PICTURE     0x55
#define TECHNIQUE_LABEL_PICTURE 0x56

/* Rank display on the results panel. */
#define RANK_PALETTE_PICTURE 0x4F
#define RANK_WAIT_LAST_FRAME 0x1D /* 30 frames before the rank appears */
#define RANK_TEXT_X          0x70
#define RANK_TEXT_Y          0x48
#define RANK_LABEL_Y         0x50
#define RANK_TILE            0x2F9
#define RANK_LABEL_TILE      0x309
#define RANK_TEXT_PALETTE    0xE
#define RANK_PALETTE_SLOT    0x3C0
#define PALETTE_SHIFT        5 /* palettes are 0x20 bytes each */

/* Field Training: map 0x80 and the offset of its progress stage. */
#define FIELD_TRAINING_MAP          0x80
#define FIELD_TRAINING_STAGE_OFFSET 0x1D

/* Sliding out of the results panel. */
#define PANEL_SLIDE_SPEED 4
#define PANEL_SLIDE_END   0x90
#define PANEL_OFFSET_WRAP 0x200
#define TILEMAP_ROW_MASK  0x1F /* 32 columns per row */

/* Defeat banner: music, palette slot, letters and their placement. */
#define DEFEAT_BANNER_MUSIC           0xCD
#define BANNER_PALETTE_SLOT           0x260
#define DEFEAT_BANNER_X               0x58
#define DEFEAT_BANNER_Y               0x4C
#define DEFEAT_LETTER_SPACING         16
#define DEFEAT_BANNER_LETTER_INTERVAL 4
#define DEFEAT_BANNER_END_FRAME       21 /* stops updating after the last letter */

/* First sprite tile of the three score labels. */
#define SCORE_LABEL_TILE 0x30D

/* Heading drawn above the victory banner. */
#define VICTORY_HEADING_X         8
#define VICTORY_HEADING_Y         3
#define VICTORY_HEADING_VERSUS_Y  0x24
#define VICTORY_HEADING_TILE_ATTR 0x42CD

/* Palette slots of the results panel. */
#define PANEL_PALETTE_SLOT      0x80
#define RANK_TITLE_PALETTE_SLOT 0x280

/* Palette size in bytes and width of one tilemap row. */
#define PALETTE_BYTES     0x20
#define TILEMAP_ROW_WIDTH 0x20

/* Palette slots and picture entry used by the results screens. */
#define SCORE_PANEL_PALETTE_SLOT       0x300
#define SCORE_BAR_PALETTE_SLOT         0x3A0
#define CO_PORTRAIT_PALETTE_SLOT       0x340
#define MAP_ICON_PALETTE_SLOT          0x140
#define TOTAL_SCORE_PALETTE_SLOT       0x220
#define TOTAL_SCORE_PANEL_PALETTE_SLOT 0x3E0
#define SCORE_PANEL_GRAPHICS           0x54

/* Frames at which the results panel heading, labels and score bars appear. */
#define HEADING_FRAME               8
#define SCORE_LABEL_SPEED_FRAME     0x30
#define SCORE_LABEL_POWER_FRAME     0x40
#define SCORE_LABEL_TECHNIQUE_FRAME 0x50
#define SCORE_BARS_START_FRAME      0x60

/* Placement, tiles and palette of the three score labels. */
#define SCORE_LABEL_X              0x20
#define SCORE_LABEL_SPEED_Y        0x41
#define SCORE_LABEL_POWER_Y        0x49
#define SCORE_LABEL_TECHNIQUE_Y    0x51
#define SCORE_POWER_LABEL_TILE     0x311
#define SCORE_TECHNIQUE_LABEL_TILE 0x315
#define SCORE_LABEL_PALETTE        8

/* Tiles of the score bars and their sound. */
#define SCORE_BAR_TILES_ADDRESS 0x06015DA0
#define SCORE_BAR_TILES_SIZE    0x180
#define SCORE_BAR_TILE_ATTR     0xD2ED
#define SOUND_SCORE_BAR_TICK    0x7C

/* Placement and growth of the three score bars: a segment is 8 pixels wide and worth 24 points. */
#define SCORE_BAR_X             0x30
#define SCORE_BAR_VALUE_X       0x38
#define SCORE_BAR_Y             0x3E
#define SCORE_BAR_SEGMENT_WIDTH 8
#define SCORE_BAR_ROW_SPACING   8
#define SCORE_BAR_MAX           100
#define SCORE_BAR_SEGMENT_SCORE 24
#define SCORE_BAR_PIXEL_SCORE   3

/* Total score panel and counter. */
#define SCORE_WINDOW_CENTER       0xE8
#define TOTAL_SCORE_WINDOW_CENTER 0x188
#define TOTAL_SCORE_DIGIT_TILES   0x31A
#define TOTAL_SCORE_DIGIT_PALETTE 0xF
#define TOTAL_SCORE_SPRITE_X      0x73
#define TOTAL_SCORE_SPRITE_Y      0x61
#define TOTAL_SCORE_SPRITE_FRAME  23
#define TOTAL_SCORE_COUNT_FRAME   24
#define TOTAL_SCORE_DONE_FRAME    25

/* Tiles used to draw the windows of the results panel. */
#define WINDOW_TILE_BLANK        0x4000
#define WINDOW_TILE_TOP          0x4001
#define WINDOW_TILE_BOTTOM       0x4002
#define WINDOW_TILE_TOP_RIGHT    0x4003
#define WINDOW_TILE_BOTTOM_RIGHT 0x4004
#define WINDOW_TILE_TOP_LEFT     0x4005
#define WINDOW_TILE_BOTTOM_LEFT  0x4006

/* Bit of the A key in the key masks. */
#define KEY_BIT_A 0x0001

/* Step interval of the end-of-battle music fade. */
#define VICTORY_MUSIC_FADE_STEP 4

/* Placement of the winning CO's portrait and its slide-in. */
#define VICTORY_PORTRAIT_TILE        0x14D
#define VICTORY_PORTRAIT_X           0x88
#define VICTORY_PORTRAIT_Y           8
#define VICTORY_PORTRAIT_START_X     0x50
#define VICTORY_PORTRAIT_SLIDE_SPEED 4
#define VICTORY_PORTRAIT_TILE_ATTR   0xAD4D

/* Victory dialogues: seven per CO in a campaign mission, one per training map from 0x74 on. */
#define CAMPAIGN_DIALOGUES_PER_CO 7
#define CAMPAIGN_PROGRESS_OFFSET  0x20
#define FIRST_FIELD_TRAINING_MAP  0x74

/* Pictures and sprite tiles of the defeat screen. */
#define DEFEAT_BANNER_TILE          0x1B5 /* first tile of the banner pictures */
#define DEFEAT_BANNER_PICTURE_FIRST 0x62
#define DEFEAT_PANEL_TILE           0x1C5 /* first tile of the panel pictures */
#define DEFEAT_PANEL_PICTURE_FIRST  0
#define DEFEAT_SCREEN_TILES_ADDRESS 0x06013BA0

/* Results of the battle, with the fields used by the property tally and the bouncing screens. */
struct BattleResultsData
{
    u8 filler00[0x20];
    u16 bouncingBaseY; /* 0x20: base Y of the bouncing result sprites */
    u8 filler22[8];
    u8 bounceDoneFlag; /* 0x2a: set when the first result sprite lands */
    u8 filler2b[1];
    u16 bouncingWaitTimer; /* 0x2c: wait before leaving the bouncing screen */
    u8 winner;             /* 0x2e: player whose results are shown */
    u8 totalScoreDone;     /* 0x2f */
    s16 coFaceX[4];        /* 0x30: horizontal offset of each CO face */
    s16 armyIconX;         /* 0x38 */
    s16 propertyIconX;     /* 0x3a */
    s16 propertyIconY;     /* 0x3c */
    s16 digitSlideX;       /* 0x3e */
    u8 defeatBannerExit;   /* 0x40 */
    u8 propertyCount[4];   /* 0x41: properties counted for each player */
    u8 playerCount;        /* 0x45: number of players in the battle */
    u8 filler46[0x22];     /* 0x46 to 0x67 */
};

extern u8 gPropertyTallyArmyPalettes[];
extern u16 gPropertyTallyBarLeftTiles[];
extern u16 gPropertyTallyBarMiddleTiles[];
extern u16 gPropertyTallyBarRightTiles[];
extern const u8 gVictoryResultsPanelTaskScript[];
extern u8 gPropertyTallyVictoryTaskScript;
extern u8 gScoredVictoryTaskScript;
extern u8 gBouncingResultLetterTaskScript;
extern u8 gBouncingResultBannerTaskScript;
extern u8 gBouncingResultLetterTiles;
extern u8 gBouncingResultLetterPalette;
extern u8 gVictoryScreenTaskScript;
extern u8 gBouncingResultScreenTaskScript;

/* Access to the shared results data through the fields used by the property tally. */
#define RESULTS_WORK ((struct BattleResultsData *)gBattleResultsWork)

/* Sprite positions are kept in fixed point: whole pixels shifted left by 8. */
#define SPRITE_PALETTE_SHIFT 12

/* Icons of the property tally: 50, 10, 5 and 1 properties per icon. */
#define PROPERTY_TALLY_PALETTE_BASE 3
#define PROPERTY_TALLY_START_X      0x54
#define PROPERTY_TALLY_50_X         0x6F
#define PROPERTY_TALLY_Y            0x20
#define PROPERTY_TALLY_ROW_HEIGHT   0x20
#define PROPERTY_TALLY_50_TILE      0x1DD
#define PROPERTY_TALLY_10_TILE      0x1ED
#define PROPERTY_TALLY_5_TILE       0x1FD
#define PROPERTY_TALLY_1_TILE       0x205
#define PROPERTY_TALLY_10_SPACING   0x13
#define PROPERTY_TALLY_5_SPACING    0x0F
#define PROPERTY_TALLY_1_SPACING    0x0B

#define TALLY_ICON_PALETTE_SLOT       0x320
#define TALLY_ARMY_PALETTE_BYTES      0x80
#define TALLY_FACE_Y                  0x1e
#define TALLY_FACE_X_OFFSET           0x18
#define TALLY_ARMY_ICON_TILE_BASE     0x1c1
#define TALLY_ARMY_ICON_PALETTE       0x9000
#define TALLY_ARMY_ICON_X_OFFSET      8
#define TALLY_ARMY_ICON_Y_OFFSET      0x28
#define TALLY_PROPERTY_ICON_TILE_BASE 0x1b5
#define TALLY_PROPERTY_ICON_PALETTE   0x8000
#define TALLY_PROPERTY_ICON_X_OFFSET  7
#define TALLY_PROPERTY_ICON_Y_OFFSET  0x1a
#define TALLY_DIGIT_TEN_X             0x38
#define TALLY_DIGIT_ONE_X             0x44
#define TALLY_DIGIT_Y                 0x27
#define TALLY_BAR_RIGHT_EDGE          0x1c
#define TALLY_BAR_RIGHT_INNER         0x1a
#define TALLY_BAR_RIGHT_OUTER         0x1b
#define TALLY_BAR_LEFT_CLOSE_FRAMES   2

/* Sounds played by the property tally. */
#define SOUND_TALLY_SLIDE_IN   0x72
#define SOUND_TALLY_COUNT_HIGH 0x6F
#define SOUND_TALLY_COUNT_LOW  0x80
#define SOUND_TALLY_BAR_OPEN   0x73

/* Placement and steps of the property tally. */
#define TALLY_FACE_START        0xE0
#define TALLY_BAR_OPEN_LEFT     0x18
#define TALLY_BAR_OPEN_RIGHT    0x18
#define TALLY_BAR_OPEN_Y        8
#define TALLY_BAR_OPEN_SLIDE    0x20
#define TALLY_BAR_Y             6
#define TALLY_BAR_ROW_HEIGHT    4
#define TALLY_BAR_LEFT_FRAMES   3
#define TALLY_BAR_MIDDLE_FRAMES 0x17
#define TALLY_BAR_RIGHT_FRAMES  0x18
#define TALLY_BAR_CLOSE_MIDDLE  0x16
#define TALLY_BAR_CLOSE_END     0x17
#define TALLY_BAR_FILL_TILE     0x174
#define TALLY_BAR_TILE_ATTR     0x4008
#define TALLY_HOLD_FRAMES       0x78
#define TALLY_LEVEL_STEP        0x1C0

/* Sprites and CO faces of the property tally. */
#define TALLY_PICTURE_49           0x62
#define TALLY_PICTURE_0            0x00
#define TALLY_CO_FACE_TILE         0x175
#define TALLY_CO_FACE_STRIDE       16
#define TALLY_CO_FACE_PALETTE_BASE 10

/* FillTilemapRect is called here with a prototype of narrower parameters. */
#define FILL_TILEMAP_RECT(dest, x, y, w, h, tile) \
    ((void (*)(void *, u16, u16, u16, u16, u16))FillTilemapRect)(dest, x, y, w, h, tile)

/* Sounds and tasks of the bouncing result screen. */
#define SOUND_VICTORY_RESULTS            0xCC
#define SOUND_BOUNCING_BANNER            0xDA
#define BOUNCING_LETTER_TILES_ADDRESS    0x060129A0
#define BOUNCING_LETTER_PALETTE_SLOT     0x260
#define BOUNCING_LETTER_START_X          0x38
#define BOUNCING_LETTER_Y                0x40
#define BOUNCING_LETTER_INIT_SPEED       0x50
#define BOUNCING_LETTER_INDEX_SHIFT      5
#define BOUNCING_LETTER_GRAVITY          0x28
#define BOUNCING_LETTER_BOUNCE_DIVISOR   3
#define BOUNCING_LETTER_MAX_BOUNCE       10
#define BOUNCING_LETTER_TIMER_PER_BOUNCE 12
#define BOUNCING_LETTER_TILE_BASE        0x314D
#define BOUNCING_LETTER_TILE_STRIDE      16
#define BOUNCING_LETTER_INTERVAL         10
#define BOUNCING_LETTER_HOLD_FRAMES      0xDC

/* Fields of the property tally task, at their absolute offsets in the task. */
struct PropertyTallyTask
{
    u8 filler00[0x1e];
    s16 state;     /* 0x1e: step of the tally */
    s16 index;     /* 0x20: player or frame being handled */
    s16 soundDone; /* 0x22: set once the slide-in sound was played */
};

/* Absolute layout of the bouncing letter task, as seen when it is set up. */
struct BouncingLetterTaskData
{
    u8 filler00[0x1e];
    s16 x; /* 0x1e: horizontal position */
    u8 filler20[2];
    u16 index;      /* 0x22: which of the four letters */
    s16 state;      /* 0x24: stage of the bounce */
    u8 speed;       /* 0x26 */
    u8 gravity;     /* 0x27 */
    u8 bounceCount; /* 0x28 */
    u8 timer;       /* 0x29 */
};

/* Properties represented by one icon of the tally, and the decimal digits of its count. */
#define PROPERTY_ICON_VALUE_50 50
#define PROPERTY_ICON_VALUE_10 10
#define PROPERTY_ICON_VALUE_5  5
#define PROPERTY_TENS_DIVISOR  10
#define PROPERTY_ONES_MODULUS  10U

/* Vertical distance between two rows of CO faces in the property tally. */
#define TALLY_FACE_ROW_HEIGHT 32

/* Y positions passed to DrawSprite wrap within a byte. */
#define SPRITE_Y_WRAP_MASK 0xFF

/* Number of bouncing result letters shown at the end of a battle. */
#define BOUNCING_LETTER_COUNT 4

/* DecompressNow takes the destination buffer and the source address. */
#define DECOMPRESS_NOW(dest, source) ((s32 (*)(void *, s32))DecompressNow)(dest, source)

/*
 * Task update: brings a sprite's scale halfway to normal each frame, then turns off double size,
 * switches to animation 1 and stops updating.
 */
void UpdateSpriteZoomToNormalSize(void)
{
    s16 scale;
    s16 newScale;

    scale = (s16)GetSpriteTaskScaleX(gCurrentTask);
    newScale = scale - (scale - NORMAL_SPRITE_SCALE) / 2;
    if ((newScale - NORMAL_SPRITE_SCALE) / 2 == 0) /* within 1 of normal size */
        newScale = NORMAL_SPRITE_SCALE;
    SetSpriteTaskScaleX(gCurrentTask, newScale);

    scale = (s16)GetSpriteTaskScaleY(gCurrentTask);
    newScale = scale - (scale - NORMAL_SPRITE_SCALE) / 2;
    if ((newScale - NORMAL_SPRITE_SCALE) / 2 == 0) /* within 1 of normal size */
        newScale = NORMAL_SPRITE_SCALE;
    SetSpriteTaskScaleY(gCurrentTask, newScale);

    if (newScale == NORMAL_SPRITE_SCALE)
    {
        DisableSpriteTaskDoubleSize(gCurrentTask);
        SetSpriteTaskAnimation(gCurrentTask, 1);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Stores the current sprite position in the task's fixed-point fields and adds one to the count of
 * result sprites that have landed.
 */
void SaveResultsSpritePosition(void)
{
    struct Task *task;
    s16 x;
    s16 y;

    task = &gTasks[gCurrentTask];
    GetSpriteTaskPosition(gCurrentTask, &x, &y);
    task->work.resultsSprite.x = x << FIXED_POINT_SHIFT;
    task->work.resultsSprite.y = y << FIXED_POINT_SHIFT;
    gResultsSpritesLandedCount += 1;
}

/*
 * Task update: once all four banner pieces have landed, slides this piece left to its final x, and
 * also up to y = 0x26 except in game mode 3.
 */
void UpdateVictoryBannerPieceMove(void)
{
    struct Task *task;
    s32 target;
    s32 dx;
    s32 dy;

    task = &gTasks[gCurrentTask];
    if ((u32)gResultsSpritesLandedCount > 3U)
    {
        target = ((task->work.resultsSprite.index << 5) + 0x18) << 8;
        dx = (task->work.resultsSprite.x - target) / 4;
        task->work.resultsSprite.x -= dx;
        if (dx == 0)
            task->work.resultsSprite.x = target;
        if (gGameState.gameMode != 3)
        {
            dy = (task->work.resultsSprite.y - 0x2600) / 4;
            task->work.resultsSprite.y -= dy;
            if (dy == 0)
                task->work.resultsSprite.y = 0x2600;
            SetSpriteTaskPosition(gCurrentTask, task->work.resultsSprite.x / 256,
                                  task->work.resultsSprite.y / 256);
            if (dx == 0 && dy == 0)
                ClearTaskUpdateFunction(gCurrentTask);
        }
        else
        {
            SetSpriteTaskPosition(gCurrentTask, task->work.resultsSprite.x / 256,
                                  task->work.resultsSprite.y / 256);
            if (dx == 0)
                ClearTaskUpdateFunction(gCurrentTask);
        }
    }
}

/*
 * Task update: draws a results sprite at its saved position plus the horizontal offset of the
 * results panel, so that both slide together.
 */
void UpdateResultsSpriteScroll(void)
{
    s16 taskId;
    struct Task *task;
    s32 xFixed;
    s32 yFixed;
    s16 x;

    taskId = gCurrentTask;
    task = &gTasks[taskId];

    xFixed = task->work.resultsSprite.x;
    x = ((xFixed / FIXED_POINT_SCALE) + (u16)gResultsPanelXOffset) & SCREEN_WRAP_MASK;

    yFixed = task->work.resultsSprite.y;
    SetSpriteTaskPosition(taskId, x, (s16)(yFixed / FIXED_POINT_SCALE));
}

/*
 * Task update: moves a defeat letter up to its final height, then slides it out to the left once
 * the banner has asked to leave.
 */
void UpdateDefeatLetterMove(void)
{
    struct Task *task;
    s32 dy;
    s32 half;

    task = &gTasks[gCurrentTask];
    dy = (task->work.resultsSprite.y - (DEFEAT_LETTER_FINAL_Y << FIXED_POINT_SHIFT)) / 4;

    if (dy != 0)
    {
        task->work.resultsSprite.y -= dy;
        SetSpriteTaskPosition(gCurrentTask, task->work.resultsSprite.x / FIXED_POINT_SCALE,
                              task->work.resultsSprite.y / FIXED_POINT_SCALE);
    }

    if (gBattleResultsWork->defeatBannerExit != 0)
    {
        half = task->work.resultsSprite.x / 2;
        task->work.resultsSprite.x -= half;
        task->work.resultsSprite.offset += 2;
        SetSpriteTaskPosition(
            gCurrentTask,
            (task->work.resultsSprite.x / FIXED_POINT_SCALE - task->work.resultsSprite.offset)
                & SCREEN_WRAP_MASK,
            task->work.resultsSprite.y / FIXED_POINT_SCALE);
        if (half == 0)
            ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Creates one piece of the victory banner at x, y, with the tile offset of the piece, at double
 * size before it zooms to normal.
 */
void CreateVictoryBannerPiece(u16 x, u16 y, u16 tileOffset)
{
    s8 id;

    id = CreateSpriteTaskFromSet(&gVictoryBannerPieceTaskScript, 0, &gLargeSpriteAnimations, 0, 0);
    SetSpriteTaskTileAndPalette(id, (u16)(tileOffset + VICTORY_BANNER_TILE_BASE), BANNER_SPRITE_PALETTE);
    SetSpriteTaskPosition(id, (s16)x, (s16)y);
    gTasks[id].work.resultsSprite.index = tileOffset >> 4;
    EnableSpriteTaskTransform(id);
    EnableSpriteTaskDoubleSize(id);
    SetSpriteTaskScaleX(id, DOUBLE_SPRITE_SCALE);
    SetSpriteTaskScaleY(id, DOUBLE_SPRITE_SCALE);
}

/*
 * Plays a sound when a defeat letter lands, only for the first letter (whose stored index is 0).
 */
void PlayDefeatLetterSound(void)
{
    struct Task *task;

    task = &gTasks[gCurrentTask];
    if (task->work.resultsSprite.index == 0)
        PlaySoundEffect(SOUND_SPRITE_LAND);
}

/*
 * Creates one letter of the defeat banner at x, y, with the tile offset of the letter, at double
 * size before it zooms to normal.
 */
void CreateDefeatLetterSprite(u16 x, u16 y, u16 tileOffset)
{
    s8 id;

    id = CreateSpriteTaskFromSet(&gDefeatLetterTaskScript, 0, &gDefeatLetterAnimations, 0, 0);
    SetSpriteTaskTileAndPalette(id, (u16)(tileOffset + DEFEAT_LETTER_TILE_BASE), BANNER_SPRITE_PALETTE);
    SetSpriteTaskPosition(id, (s16)x, (s16)y);
    gTasks[id].work.resultsSprite.index = tileOffset >> 4;
    EnableSpriteTaskTransform(id);
    EnableSpriteTaskDoubleSize(id);
    SetSpriteTaskScaleX(id, DOUBLE_SPRITE_SCALE);
    SetSpriteTaskScaleY(id, DOUBLE_SPRITE_SCALE);
}

/*
 * Task update: resets the landed count, creates the four pieces of the victory banner five frames
 * apart, then stops updating.
 */
void UpdateVictoryBannerIntro(struct Task *task)
{
    s16 piece;

    switch (task->work.resultsSprite.timer)
    {
    case 0:
        gResultsSpritesLandedCount = 0;
        /* fall through */
    case VICTORY_BANNER_INTERVAL:
    case VICTORY_BANNER_INTERVAL * 2:
    case VICTORY_BANNER_INTERVAL * 3:
        piece = task->work.resultsSprite.timer / VICTORY_BANNER_INTERVAL;
        CreateVictoryBannerPiece((u16)(piece * VICTORY_BANNER_PIECE_SPACING + VICTORY_BANNER_START_X),
                                 VICTORY_BANNER_START_Y, (u16)(piece * VICTORY_BANNER_PIECE_TILES));
        break;
    case VICTORY_BANNER_INTRO_END:
        ClearTaskUpdateFunction(gCurrentTask);
        break;
    }
    task->work.resultsSprite.timer = (s16)((u16)task->work.resultsSprite.timer + 1);
}

/*
 * Creates a results text sprite that zooms to normal size; parameters are x, y, tile, palette and
 * animation set.
 */
void CreateZoomingResultsTextSprite(u16 x, u16 y, u16 tile, u16 palette, s32 animations)
{
    s8 id;

    id = CreateSpriteTaskFromSet(&gZoomingResultsTextTaskScript, 0, animations, 0, 0);
    SetSpriteTaskTileAndPalette(id, tile, palette);
    SetSpriteTaskPosition(id, (s16)x, (s16)y);
    gTasks[id].work.resultsSprite.index = tile >> 4;
    EnableSpriteTaskTransform(id);
    EnableSpriteTaskDoubleSize(id);
    SetSpriteTaskScaleX(id, DOUBLE_SPRITE_SCALE);
    SetSpriteTaskScaleY(id, DOUBLE_SPRITE_SCALE);
}

/*
 * Creates a results text sprite directly at normal size; parameters are x, y, tile, palette and
 * animation set.
 */
void CreateResultsTextSprite(u16 x, u16 y, u16 tile, u16 palette, s32 animations)
{
    s8 id;

    id = CreateSpriteTaskFromSet(&gZoomingResultsTextTaskScript, 0, animations, 0, 0);
    SetSpriteTaskTileAndPalette(id, tile, palette);
    SetSpriteTaskPosition(id, (s16)x, (s16)y);
    gTasks[id].work.resultsSprite.index = tile >> 4;
    EnableSpriteTaskTransform(id);
    EnableSpriteTaskDoubleSize(id);
    SetSpriteTaskScaleX(id, NORMAL_SPRITE_SCALE);
    SetSpriteTaskScaleY(id, NORMAL_SPRITE_SCALE);
}

/*
 * Task update: counts the displayed total score up to the total score of the winner with a ticking
 * sound, draws up to four digits, and signals when the count is finished.
 */
void UpdateTotalScoreCounter(struct Task *task)
{
    struct VictoryResultsWork *results;
    u8 *winner;
    struct Player *players;
    s32 score;
    u16 step;
    u16 digit;
    u16 flag;

    results = gBattleResultsWork;
    winner = &results->winner;
    do
    {
        players = gPlayers;
    } while (0);

    score = players[*winner].totalScore;
    do
    {
        step = score / 125U;
    } while (0);
    if (step <= 1U)
        step = 2;

    if (task->work.totalScoreCounter.score < score)
    {
        do
        {
            task->work.totalScoreCounter.score += step;
        } while (0);
        if (task->work.totalScoreCounter.score >= players[*winner].totalScore)
        {
            do
            {
                task->work.totalScoreCounter.score = players[*winner].totalScore;
            } while (0);
            results->totalScoreDone++;
        }
        if ((gFrameCounter & 7) == 0)
            PlaySoundEffect(0x77);
    }

    do
    {
        step = task->work.totalScoreCounter.score / 1000;
    } while (0);
    if (step != 0)
    {
        DrawSprite(0x33, 0x59, (s32 *)&gSprite16x16, (u16)(((step * 4) + 0x31E) | -0x1000));
    }

    digit = (s16)(task->work.totalScoreCounter.score % 1000) / 100;
    flag = digit | step;
    if (flag != 0)
    {
        DrawSprite(0x40, 0x59, (s32 *)&gSprite16x16, (u16)(((digit * 4) + 0x31E) | -0x1000));
    }

    do
    {
        digit = (s16)(task->work.totalScoreCounter.score % 100) / 10;
    } while (0);
    flag |= digit;
    if (flag != 0)
    {
        DrawSprite(0x4D, 0x59, (s32 *)&gSprite16x16, (u16)(((digit * 4) + 0x31E) | -0x1000));
    }

    do
    {
        digit = task->work.totalScoreCounter.score % 10;
        DrawSprite(0x5A, 0x59, (s32 *)&gSprite16x16, (u16)(((digit * 4) + 0x31E) | -0x1000));
    } while (0);
}

/*
 * Creates the zooming sprite shown to the right of the total score, whose task then counts up the
 * score; parameters are x, y, tile, palette and animation set.
 */
void CreateTotalScoreSprite(u16 x, u16 y, u16 tile, u16 palette, s32 animations)
{
    s8 id;

    id = CreateSpriteTaskFromSet(&gTotalScoreTaskScript, 0, animations, 0, 0);
    SetSpriteTaskTileAndPalette(id, tile, palette);
    SetSpriteTaskPosition(id, (s16)x, (s16)y);
    gTasks[id].work.resultsSprite.index = tile >> 4;
    EnableSpriteTaskTransform(id);
    EnableSpriteTaskDoubleSize(id);
    SetSpriteTaskScaleX(id, DOUBLE_SPRITE_SCALE);
    SetSpriteTaskScaleY(id, DOUBLE_SPRITE_SCALE);
}

/*
 * Copies the picture of the given rank and the rank label picture to sprite tiles starting at the
 * given tile.
 */
void LoadRankTextTiles(u16 tile, s32 rank)
{
    u16 firstTile;

    firstTile = tile;
    LoadSpritePicture(
        (u16)(firstTile
              + LoadSpritePicture(firstTile, (u32)((rank << 0x10) + (RANK_PICTURE_BASE << 16)) >> 0x10)),
        RANK_LABEL_PICTURE);
}

/*
 * Task update: waits 30 frames (skipped in War Room), then loads the rank palette and shows the
 * battle rank, then its label and a sound; stops updating when the label is out.
 */
void UpdateResultsRankDisplay(struct Task *task)
{
    s16 frame;

    if (gGameState.gameMode != GAME_MODE_WAR_ROOM
        && (s32)(s16)task->work.rankDisplay.wait <= RANK_WAIT_LAST_FRAME)
    {
        task->work.rankDisplay.wait = (u16)(task->work.rankDisplay.wait + 1);
        return;
    }
    frame = task->work.rankDisplay.timer;
    switch (frame)
    {
    case 0:
        LoadPalette((gSpriteGraphicsInfo[RANK_PALETTE_PICTURE].data.picture.palette << PALETTE_SHIFT)
                        + &gSpritePalettes,
                    RANK_PALETTE_SLOT, 0x20);
        break;
    case 30:
        CreateZoomingResultsTextSprite(RANK_TEXT_X, RANK_TEXT_Y, RANK_TILE, RANK_TEXT_PALETTE,
                                       &gLargeSpriteAnimations);
        break;
    case 35:
        PlaySoundEffect(SOUND_SPRITE_LAND);
        break;
    case 40:
        CreateZoomingResultsTextSprite(RANK_TEXT_X, RANK_LABEL_Y, RANK_LABEL_TILE, RANK_TEXT_PALETTE,
                                       &gRankLabelAnimations);
        ClearTaskUpdateFunction(gCurrentTask);
        break;
    }
    task->work.rankDisplay.timer = task->work.rankDisplay.timer + 1;
}

/* Ends the two results text sprite tasks: the rank and the label under it. */
void EndRankTextSprites(void)
{
    EndTaskByScript(&gZoomingResultsTextTaskScript);
    EndTaskByScript(&gZoomingResultsTextTaskScript);
}

/* Sets the flag telling the victory screen that the results display is finished. */
void SetVictoryResultsDone(void)
{
    gVictoryResultsDone = 1;
}

/*
 * Lets the rank award continue only on a Field Training mission whose stage is at most 1 and that
 * player 1's team has won; otherwise marks the results as done and waits for A.
 */
void CheckTrainingRankAward(void)
{
    if ((*(u32 *)&gGameState & 0xFFFF00) == (FIELD_TRAINING_MAP << 16)
        && (u32)gPlayerProgress[FIELD_TRAINING_STAGE_OFFSET] <= 1U && (HasPlayerOneTeamWon() << 0x18) != 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    gBattleResultsWork->waitForConfirm = 1;
    SetVictoryResultsDone();
}

/*
 * Clears the dialogue window and starts the dialogue played before the player rank panel appears
 * on the victory screen.
 */
void StartRankAwardDialogue(void)
{
    ClearDialogueText();
    StartEvent(&gRankAwardDialogue);
}

/* Task update: ends when no dialogue script is running any more. */
void WaitForRankAwardDialogue(void)
{
    if (IsAnyEventActive() == 0)
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Task update: waits until no dialogue is running and the player rank panel is ready, then starts
 * the second rank award dialogue.
 */
void StartRankAwardEndDialogue(void)
{
    if (IsAnyEventActive() == 0 && gPlayerRankPanelReady != 0)
    {
        StartEvent(&gRankAwardEndDialogue);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Task update: scrolls background 1 by 4 pixels per frame up to 0x90 to slide the results panel to
 * the left, updating the matching sprite offset and erasing the columns that leave the screen.
 */
void UpdateResultsPanelSlideOut(void)
{
    if ((u32)(*(vu16 *)&gBg1ScrollX) <= PANEL_SLIDE_END - 1)
    {
        *(vu16 *)&gBg1ScrollX += PANEL_SLIDE_SPEED;
    }
    else
    {
        gBg1ScrollX = PANEL_SLIDE_END;
        ClearTaskUpdateFunction(gCurrentTask);
    }
    gResultsPanelXOffset = (PANEL_OFFSET_WRAP - *(vu16 *)&gBg1ScrollX) & SCREEN_WRAP_MASK;
    FillTilemapRect(&gBg1TilemapBuffer, (((u16)(*(vu16 *)&gBg1ScrollX) >> 3) - 1) & TILEMAP_ROW_MASK, 7, 1, 5,
                    0x174);
    RequestBg1TilemapUpdate();
}

/* Loads and creates the player rank panel on the victory screen, and clears its ready flag. */
void ShowRankAwardPanel(void)
{
    InitPlayerRankPanel(0x28D, 0xD, 0);
    gPlayerRankPanelReady = 0;
    CreatePlayerRankPanel(0x1DD, 0x38, 0x28D, 0xD, 0);
}

/*
 * Task update: starts the defeat banner music on the first frame and loads its graphics, creates
 * the six letters of the word four frames apart, then stops updating.
 */
void UpdateDefeatBannerIntro(void)
{
    struct Task *task;
    s16 frame;
    u32 piece;

    task = &gTasks[gCurrentTask];
    frame = task->work.resultsSprite.timer;
    switch (frame)
    {
    case 0:
        PlayMusic(DEFEAT_BANNER_MUSIC);
        gBattleResultsWork->defeatBannerExit = 0;
        LoadPalette(&gDefeatBannerPalette, BANNER_PALETTE_SLOT, 0x20);
        Decompress(&gDefeatBannerTiles, 0x060129A0);
        /* fall through */
    case DEFEAT_BANNER_LETTER_INTERVAL:
    case DEFEAT_BANNER_LETTER_INTERVAL * 2:
    case DEFEAT_BANNER_LETTER_INTERVAL * 3:
    case DEFEAT_BANNER_LETTER_INTERVAL * 4:
    case DEFEAT_BANNER_LETTER_INTERVAL * 5:
        piece = (u16)(task->work.resultsSprite.timer / DEFEAT_BANNER_LETTER_INTERVAL);
        CreateDefeatLetterSprite((u16)(piece * DEFEAT_LETTER_SPACING + DEFEAT_BANNER_X), DEFEAT_BANNER_Y,
                                 gDefeatLetterTileOffsets[piece]);
        break;
    case DEFEAT_BANNER_END_FRAME:
        ClearTaskUpdateFunction((u8)gCurrentTask);
        break;
    }
    task->work.resultsSprite.timer = (s16)((u16)task->work.resultsSprite.timer + 1);
}

/* Starts the task that shows the six-letter defeat banner. */
void StartDefeatBanner(void)
{
    CreateTask(gDefeatBannerTaskScript, 0);
}

/*
 * Loads into sprite memory the winner's rank picture, the three score labels, and the tiles and
 * palette of the victory banner and its heading.
 */
void LoadVictoryResultsGraphics(void)
{
    u16 nextTile;

    LoadRankTextTiles(RANK_TILE, (u16)(5 - gPlayers[gBattleResultsWork->winner].rank));
    nextTile = LoadSpritePicture(SCORE_LABEL_TILE, SPEED_LABEL_PICTURE) + SCORE_LABEL_TILE;
    LoadSpritePicture((u16)(nextTile + LoadSpritePicture(nextTile, POWER_LABEL_PICTURE)),
                      TECHNIQUE_LABEL_PICTURE);
    LoadPalette(&gVictoryBannerPalette, BANNER_PALETTE_SLOT, 0x20);
    ((s32 (*)(void *, s32))DecompressNow)(&gVictoryBannerTiles, 0x060151A0);
}

/*
 * Draws the wide heading above the victory banner, following the results panel offset; it is
 * placed lower in Versus.
 */
void DrawVictoryHeading(void)
{
    struct GameState *state = &gGameState;
    s32 y;

    y = VICTORY_HEADING_Y;
    if (state->gameMode == GAME_MODE_VERSUS)
        y = VICTORY_HEADING_VERSUS_Y;
    DrawSprite((s16)(gResultsPanelXOffset + VICTORY_HEADING_X), y, &gVictoryHeadingSprite,
               VICTORY_HEADING_TILE_ATTR);
}

/* Starts the task that draws the heading above the victory banner. */
void StartVictoryHeading(void)
{
    CreateTask(gVictoryHeadingTaskScript, 0);
}

/*
 * Loads the palettes of the results panel and of the heading; in Versus it also sets the flag that
 * task scripts test, apparently to skip the score part.
 */
void LoadResultsPanelPalettes(void)
{
    LoadPalette(&gPanelPalette, PANEL_PALETTE_SLOT, 0x20);
    LoadPalette(&gPlayerRankTitleFlashPalette, RANK_TITLE_PALETTE_SLOT, 0x20);
    if (gGameState.gameMode == GAME_MODE_VERSUS)
        gScriptCancelRequested = 1;
}

/*
 * Task update: opens the score window from its centre over eight frames, then shows the heading
 * and the three score labels one by one, and finally the score bars.
 */
void UpdateScorePanelIntro(struct Task *task)
{
    u32 base = SCORE_WINDOW_CENTER;
    u16 i = 0;
    u16 limit;
    u16 frame;

    switch (task->work.panelIntro.timer)
    {
    case 0:
        LoadPalette((gSpriteGraphicsInfo[SCORE_PANEL_GRAPHICS].data.picture.palette << PALETTE_SHIFT)
                        + &gSpritePalettes,
                    SCORE_PANEL_PALETTE_SLOT, PALETTE_BYTES);
        /* fall through */
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
        gBg1TilemapBuffer[i + (base - task->work.panelIntro.timer)] = WINDOW_TILE_TOP_LEFT;
        gBg1TilemapBuffer[TILEMAP_ROW_WIDTH + i + (base - task->work.panelIntro.timer)] = WINDOW_TILE_BLANK;
        gBg1TilemapBuffer[TILEMAP_ROW_WIDTH * 2 + i + (base - task->work.panelIntro.timer)] =
            WINDOW_TILE_BLANK;
        gBg1TilemapBuffer[TILEMAP_ROW_WIDTH * 3 + i + (base - task->work.panelIntro.timer)] =
            WINDOW_TILE_BLANK;
        gBg1TilemapBuffer[TILEMAP_ROW_WIDTH * 4 + i + (base - task->work.panelIntro.timer)] =
            WINDOW_TILE_BOTTOM_LEFT;
        limit = (u16)(task->work.panelIntro.timer * 2 + 1);
        for (i = 1; i < limit; i++)
        {
            gBg1TilemapBuffer[i + (base - task->work.panelIntro.timer)] = WINDOW_TILE_TOP;
            gBg1TilemapBuffer[TILEMAP_ROW_WIDTH + i + (base - task->work.panelIntro.timer)] =
                WINDOW_TILE_BLANK;
            gBg1TilemapBuffer[TILEMAP_ROW_WIDTH * 2 + i + (base - task->work.panelIntro.timer)] =
                WINDOW_TILE_BLANK;
            gBg1TilemapBuffer[TILEMAP_ROW_WIDTH * 3 + i + (base - task->work.panelIntro.timer)] =
                WINDOW_TILE_BLANK;
            gBg1TilemapBuffer[TILEMAP_ROW_WIDTH * 4 + i + (base - task->work.panelIntro.timer)] =
                WINDOW_TILE_BOTTOM;
        }
        gBg1TilemapBuffer[i + (base - task->work.panelIntro.timer)] = WINDOW_TILE_TOP_RIGHT;
        gBg1TilemapBuffer[TILEMAP_ROW_WIDTH + i + (base - task->work.panelIntro.timer)] = WINDOW_TILE_BLANK;
        gBg1TilemapBuffer[TILEMAP_ROW_WIDTH * 2 + i + (base - task->work.panelIntro.timer)] =
            WINDOW_TILE_BLANK;
        gBg1TilemapBuffer[TILEMAP_ROW_WIDTH * 3 + i + (base - task->work.panelIntro.timer)] =
            WINDOW_TILE_BLANK;
        gBg1TilemapBuffer[TILEMAP_ROW_WIDTH * 4 + i + (base - task->work.panelIntro.timer)] =
            WINDOW_TILE_BOTTOM_RIGHT;
        RequestBg1TilemapUpdate();
        break;
    case HEADING_FRAME:
        StartVictoryHeading();
        break;
    case SCORE_LABEL_SPEED_FRAME:
        CreateZoomingResultsTextSprite(SCORE_LABEL_X, SCORE_LABEL_SPEED_Y, SCORE_LABEL_TILE,
                                       SCORE_LABEL_PALETTE, &gScoreLabelAnimations);
        break;
    case SCORE_LABEL_POWER_FRAME:
        CreateZoomingResultsTextSprite(SCORE_LABEL_X, SCORE_LABEL_POWER_Y, SCORE_POWER_LABEL_TILE,
                                       SCORE_LABEL_PALETTE, &gScoreLabelAnimations);
        break;
    case SCORE_LABEL_TECHNIQUE_FRAME:
        CreateZoomingResultsTextSprite(SCORE_LABEL_X, SCORE_LABEL_TECHNIQUE_Y, SCORE_TECHNIQUE_LABEL_TILE,
                                       SCORE_LABEL_PALETTE, &gThirdScoreLabelAnimations);
        break;
    case SCORE_BARS_START_FRAME:
        CreateTask(&gScoreBarsTaskScript, 0);
        break;
    }
    if (task->work.panelIntro.timer <= SCORE_BARS_START_FRAME)
        task->work.panelIntro.timer = (s16)((u16)task->work.panelIntro.timer + 1);
}

/* Loads the sprite tiles and palette used by the three score bars. */
void LoadScoreBarGraphics(void)
{
    CopyMemory(&gUnitStatusBarTiles1, SCORE_BAR_TILES_ADDRESS, SCORE_BAR_TILES_SIZE);
    LoadPalette(&gMapIconPalette, SCORE_BAR_PALETTE_SLOT, PALETTE_BYTES);
}

/*
 * Task update: grows and draws the winner's three score bars up to 100 each, with a sound, and
 * starts the total score part when all are full.
 */
void UpdateScoreBars(struct Task *task)
{
    u16 scores[3];
    s32 y;
    u16 fullCount;
    u32 height;
    u16 whole;
    u16 partial;
    u16 score;
    u16 index;
    s32 wholeX;
    s32 endX;

    y = 0x3E;
    scores[0] = gPlayers[gBattleResultsWork->winner].speedScore;
    scores[1] = gPlayers[gBattleResultsWork->winner].powerScore;
    scores[2] = gPlayers[gBattleResultsWork->winner].techniqueScore;
    height = (u16)(task->work.scoreBars.timer << 1);
    if (height <= 0x64)
    {
        if (scores[0] != 0 || scores[1] != 0 || scores[2] != 0)
        {
            if ((gFrameCounter & 3) == 0)
                PlaySoundEffect(0x7C);
        }
        task->work.scoreBars.timer += 1;
    }
    else
    {
        height = 0x65;
    }
    fullCount = 0;
    index = 0;
    do
    {
        score = scores[index];
        if (task->work.scoreBars.allDone == 0)
        {
            if (score < height)
            {
                fullCount = (u16)(fullCount + 1);
                if (fullCount == 3)
                {
                    task->work.scoreBars.allDone = 1;
                    CreateTask(&gTotalScorePanelTaskScript, 0);
                }
            }
            else
            {
                score = height;
            }
        }
        if (score != 0)
        {
            DrawSprite((s16)(gResultsPanelXOffset + 0x30), (s16)y, (s32)&gUnitStatusBarStartSprite, 0xD2ED);
            whole = (u16)(score / 24);
            if (whole != 0)
            {
                DrawSprite((s16)(gResultsPanelXOffset + 0x38), (s16)y, gUnitStatusBarRemainingSprites[whole],
                           0xD2ED);
            }
            partial = (u16)(score % 24) / 3;
            wholeX = whole * 8;
            endX = (u16)gResultsPanelXOffset + 0x38;
            DrawSprite((s16)(wholeX + endX), (s16)y, gUnitStatusBarRemainingEndSprites[partial], 0xD2ED);
        }
        y = (u16)(y + 8);
        index++;
    } while (index <= 2);
}

/* Loads a sprite palette and the digit tiles used to show the total score. */
void LoadTotalScoreGraphics(void)
{
    LoadPalette(&gSpritePalettes, TOTAL_SCORE_PALETTE_SLOT, PALETTE_BYTES);
    LoadScoreDigitSpriteTiles(TOTAL_SCORE_DIGIT_TILES);
}

/*
 * Task update: in War Room opens a small window and counts up the total score before showing the
 * rank; in the other modes it goes straight to the rank.
 */
void UpdateTotalScorePanel(struct Task *task)
{
    u32 base = TOTAL_SCORE_WINDOW_CENTER;
    u16 i = 0;
    u16 limit;

    if (gGameState.gameMode != GAME_MODE_WAR_ROOM)
    {
        StartResultsRankDisplay();
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }

    switch (task->work.panelIntro.timer)
    {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
        gBg1TilemapBuffer[i + (base - task->work.panelIntro.timer)] = WINDOW_TILE_TOP_LEFT;
        gBg1TilemapBuffer[TILEMAP_ROW_WIDTH + i + (base - task->work.panelIntro.timer)] =
            WINDOW_TILE_BOTTOM_LEFT;
        limit = (u16)(task->work.panelIntro.timer * 2 + 1);
        for (i = 1; i < limit; i++)
        {
            gBg1TilemapBuffer[i + (base - task->work.panelIntro.timer)] = WINDOW_TILE_TOP;
            gBg1TilemapBuffer[TILEMAP_ROW_WIDTH + i + (base - task->work.panelIntro.timer)] =
                WINDOW_TILE_BOTTOM;
        }
        gBg1TilemapBuffer[i + (base - task->work.panelIntro.timer)] = WINDOW_TILE_TOP_RIGHT;
        gBg1TilemapBuffer[TILEMAP_ROW_WIDTH + i + (base - task->work.panelIntro.timer)] =
            WINDOW_TILE_BOTTOM_RIGHT;
        RequestBg1TilemapUpdate();
        break;
    case TOTAL_SCORE_SPRITE_FRAME:
        gBattleResultsWork->totalScoreDone = 0;
        LoadPalette(&gCommonSpritePalette, TOTAL_SCORE_PANEL_PALETTE_SLOT, PALETTE_BYTES);
        CreateTotalScoreSprite(TOTAL_SCORE_SPRITE_X, TOTAL_SCORE_SPRITE_Y, TOTAL_SCORE_DIGIT_TILES,
                               TOTAL_SCORE_DIGIT_PALETTE, &gTotalScoreSpriteAnimations);
        task->work.panelIntro.timer = (s16)((u16)task->work.panelIntro.timer + 1);
        /* fall through */
    case TOTAL_SCORE_COUNT_FRAME:
        if (gBattleResultsWork->totalScoreDone != 0)
        {
            StartResultsRankDisplay();
            break;
        }
        return;
    case TOTAL_SCORE_DONE_FRAME:
        return;
    }

    task->work.panelIntro.timer = (s16)((u16)task->work.panelIntro.timer + 1);
}

/* Empty function called by the results panel task script. */
void ResultsPanelStub(void)
{
}

/* Task update: when A is pressed, marks the victory results as done and stops updating. */
void WaitForResultsConfirm(void)
{
    if (gKeyState->pressed & KEY_BIT_A)
    {
        SetVictoryResultsDone();
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Fades out the background music at step interval 4 at the end of the results panel script. */
void FadeOutVictoryMusic(void)
{
    m4aMPlayFadeOut(&gMusicPlayerBgm, VICTORY_MUSIC_FADE_STEP);
}

/*
 * Starts the task script that shows the rank obtained in the battle, and then the player rank
 * award if there is one.
 */
void StartResultsRankDisplay(void)
{
    CreateTask(gResultsRankTaskScript, 0);
}

/*
 * Loads the winning CO's large picture and palettes, prepares its slide-in from the right, and
 * starts the victory dialogue chosen by game mode: by map number in Field Training, by mission
 * and CO in Campaign, by CO only in the other modes.
 */
void StartVictoryCoDialogue(struct Task *task)
{
    u32 *missionTable;
    u8 *coTable;
    u8 *entry;
    s32 *trainingDialogues;
    u8 idx;
    u8 sel;
    u8 dialogueIndex;
    s32 dialogueOffset;
    s32 mapIndex;
    s32 *coGraphics;
    s32 offset;

    ((s32 (*)(s32, s32))LoadCoPortraitGraphics)(gPlayers[gBattleResultsWork->winner].co,
                                                VICTORY_PORTRAIT_TILE);
    CopyToPaletteBuffer(GetCoPalette(gPlayers[gBattleResultsWork->winner].co), CO_PORTRAIT_PALETTE_SLOT,
                        PALETTE_BYTES);
    task->work.victoryCoPortrait.xOffset = VICTORY_PORTRAIT_START_X;
    CopyToPaletteBuffer(&gMapIconPalette, MAP_ICON_PALETTE_SLOT, PALETTE_BYTES);
    switch (gGameState.gameMode)
    {
    default:
        coGraphics = (s32 *)gCoGraphics;
        idx = gPlayers[gBattleResultsWork->winner].co;
        offset = idx * sizeof(struct CoGraphics);
        coGraphics += 4;
        StartEvent(*(s32 *)((u8 *)coGraphics + offset));
        break;
    case GAME_MODE_FIELD_TRAINING:
        trainingDialogues = gTrainingVictoryDialogues;
        mapIndex = gGameState.mapNumber - FIRST_FIELD_TRAINING_MAP;
        StartEvent(trainingDialogues[mapIndex]);
        break;
    case GAME_MODE_CAMPAIGN:
        missionTable = (u32 *)gMissionBriefingDialogues;
        coTable = (u8 *)gCoGraphics;
        idx = gPlayers[gBattleResultsWork->winner].co;
        entry = coTable + idx * sizeof(struct CoGraphics);
        sel = gPlayerProgress[CAMPAIGN_PROGRESS_OFFSET];
        dialogueIndex = entry[0xB]; /* missionDialogueIndex */
        dialogueOffset = (dialogueIndex + sel * CAMPAIGN_DIALOGUES_PER_CO) << 2;
        missionTable += 4;
        StartEvent(*(s32 *)((u8 *)missionTable + dialogueOffset));
        break;
    }
}

/*
 * Task update: slides the winning CO's large picture in from the right and draws it; starts the
 * results panel once it has arrived.
 */
void UpdateVictoryCoPortrait(struct Task *task)
{
    if ((s16)task->work.victoryCoPortrait.xOffset != 0)
    {
        task->work.victoryCoPortrait.xOffset -= VICTORY_PORTRAIT_SLIDE_SPEED;
        if ((s16)task->work.victoryCoPortrait.xOffset <= 0)
        {
            task->work.victoryCoPortrait.xOffset = 0;
            CreateTask(&gVictoryResultsTaskScript, 0);
        }
    }
    DrawSprite((s16)(GetCoPortraitXOffset(gPlayers[gBattleResultsWork->winner].co) + VICTORY_PORTRAIT_X
                     + task->work.victoryCoPortrait.xOffset),
               VICTORY_PORTRAIT_Y, &gCoPortraitSprite, VICTORY_PORTRAIT_TILE_ATTR);
}

/*
 * Resets the hardware windows and the string cache, loads the window graphics in the winner's
 * colours and clears the variables of the victory screen.
 */
void InitVictoryScreen(void)
{
    ResetWindowRegisters();
    ResetStringCache(0);
    LoadWindowGraphics(gBattleResultsWork->winner);
    gResultsPanelXOffset = 0;
    gBattleResultsWork->waitForConfirm = 0;
    gVictoryResultsDone = 0;
}

/*
 * Task update: waits until the results are done and no dialogue is running (and for A when the
 * results ask for it), then starts the closing script and stops updating.
 */
void WaitForVictoryScreenEnd(void)
{
    if (gVictoryResultsDone != 0 && IsAnyEventActive() == 0
        && (gBattleResultsWork->waitForConfirm == 0 || gKeyState->pressed & KEY_BIT_A))
    {
        StartEvent(&gVictoryScreenEndDialogue);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Resets the scroll of background 1 (x = 0, y = 3), clears the tilemaps of backgrounds 1 and 2 and
 * requests their update.
 */
void ResetVictoryBackgrounds(void)
{
    gBg1ScrollX = 0;
    gBg1ScrollY = 3;
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
}

/* Starts the task that shows the winning CO's picture and dialogue, followed by the results panel. */
void StartVictoryCoPortrait(void)
{
    CreateTask(gVictoryCoPortraitTaskScript, 0);
}

/*
 * Loads the defeat banner pictures and the panel pictures at their sprite tiles, then the
 * compressed tiles at the start of the defeat screen graphics.
 */
void LoadDefeatScreenGraphics(void)
{
    u16 tile;

    tile = LoadSpritePicture(0x1B5U, 0x62) + 0x1B5;
    tile += LoadSpritePicture(tile, 0x63);
    tile += LoadSpritePicture(tile, 0x64);
    LoadSpritePicture(tile, 0x65);
    tile = LoadSpritePicture(0x1C5U, 0) + 0x1C5;
    tile += LoadSpritePicture(tile, 1);
    tile += LoadSpritePicture(tile, 2);
    tile += LoadSpritePicture(tile, 3);
    LoadSpritePicture(tile, 4);
    ((s32 (*)(void *, s32))DecompressNow)(&gDefeatScreenTiles, 0x06013BA0);
}

/*
 * Draws, for each player, the running count of the results tally as army-coloured icons worth
 * 50, 10, 5 and 1 properties.
 */
void DrawPropertyTallyIcons(void)
{
    s8 player;
    s8 icon;
    s8 count;
    s8 palette;
    s16 iconX;

    for (player = 0; player < ((struct BattleResultsData *)gBattleResultsWork)->playerCount; player++)
    {
        palette = gPlayers[player + 1].army + PROPERTY_TALLY_PALETTE_BASE;
        iconX = PROPERTY_TALLY_START_X;
        count = ((struct BattleResultsData *)gBattleResultsWork)->propertyCount[player];
        if (count >= PROPERTY_ICON_VALUE_50)
        {
            count -= PROPERTY_ICON_VALUE_50;
            DrawSprite(PROPERTY_TALLY_START_X, player * PROPERTY_TALLY_ROW_HEIGHT + PROPERTY_TALLY_Y,
                       &gSprite32x32, (palette << SPRITE_PALETTE_SHIFT) | PROPERTY_TALLY_50_TILE);
            iconX = PROPERTY_TALLY_50_X;
        }
        count = count / PROPERTY_TENS_DIVISOR;
        for (icon = 0; icon < count; icon++)
        {
            DrawSprite(iconX, player * PROPERTY_TALLY_ROW_HEIGHT + PROPERTY_TALLY_Y, &gSprite32x32,
                       (palette << SPRITE_PALETTE_SHIFT) | PROPERTY_TALLY_10_TILE);
            iconX += PROPERTY_TALLY_10_SPACING;
        }
        count =
            ((struct BattleResultsData *)gBattleResultsWork)->propertyCount[player] % PROPERTY_ONES_MODULUS;
        if (count >= PROPERTY_ICON_VALUE_5)
        {
            count -= PROPERTY_ICON_VALUE_5;
            DrawSprite(iconX, player * PROPERTY_TALLY_ROW_HEIGHT + PROPERTY_TALLY_Y, &gSprite16x32,
                       (palette << SPRITE_PALETTE_SHIFT) | PROPERTY_TALLY_5_TILE);
            iconX += PROPERTY_TALLY_5_SPACING;
        }
        for (icon = 0; icon < count; icon++)
        {
            DrawSprite(iconX, player * PROPERTY_TALLY_ROW_HEIGHT + PROPERTY_TALLY_Y, &gSprite16x32,
                       (palette << SPRITE_PALETTE_SHIFT) | PROPERTY_TALLY_1_TILE);
            iconX += PROPERTY_TALLY_1_SPACING;
        }
    }
}

/*
 * Runs the player tally of the results step by step: CO faces slide in, one bar per player opens,
 * each property count goes up with sounds, then everything closes after A or 120 frames.
 */
void UpdatePropertyTally(struct Task *task)
{
    u8 player;
    u8 y;
    u8 digit;
    u32 tens;

    switch (task->work.propertyTally.state)
    {
    case 0:
        RESULTS_WORK->playerCount = GetCurrentMapPlayerCount();
        RESULTS_WORK->armyIconX = TALLY_BAR_OPEN_LEFT;
        RESULTS_WORK->propertyIconX = TALLY_BAR_OPEN_RIGHT;
        RESULTS_WORK->propertyIconY = TALLY_BAR_OPEN_Y;
        RESULTS_WORK->digitSlideX = TALLY_BAR_OPEN_SLIDE;
        for (player = 0; player < RESULTS_WORK->playerCount; player++)
        {
            RESULTS_WORK->coFaceX[player] = TALLY_FACE_START;
            RESULTS_WORK->propertyCount[player] = 0;
        }
        LoadPalette(&gSpritePalettes
                        + gSpriteGraphicsInfo[TALLY_PICTURE_49].data.picture.palette * PALETTE_BYTES,
                    SCORE_PANEL_PALETTE_SLOT, PALETTE_BYTES);
        LoadPalette(&gSpritePalettes
                        + gSpriteGraphicsInfo[TALLY_PICTURE_0].data.picture.palette * PALETTE_BYTES,
                    TALLY_ICON_PALETTE_SLOT, PALETTE_BYTES);
        LoadPalette(&gPanelPalette, PANEL_PALETTE_SLOT, PALETTE_BYTES);
        for (player = 0; player < RESULTS_WORK->playerCount; player++)
        {
            LoadCoFaceTiles(gPlayers[player + 1].co, player * TALLY_CO_FACE_STRIDE + TALLY_CO_FACE_TILE);
            LoadCoSpritePalette(gPlayers[player + 1].co, player + TALLY_CO_FACE_PALETTE_BASE);
        }
        LoadTotalScoreGraphics();
        LoadPalette(&gCommonSpritePalette, TOTAL_SCORE_PANEL_PALETTE_SLOT, PALETTE_BYTES);
        LoadPalette(gPropertyTallyArmyPalettes, RANK_TITLE_PALETTE_SLOT, TALLY_ARMY_PALETTE_BYTES);
        task->work.propertyTally.index = 0;
        task->work.propertyTally.soundDone = 0;
        task->work.propertyTally.state++;
        break;
    case 1:
        if (task->work.propertyTally.soundDone == 0)
        {
            PlaySoundEffect(SOUND_TALLY_SLIDE_IN);
            task->work.propertyTally.soundDone++;
        }
        if (RESULTS_WORK->coFaceX[task->work.propertyTally.index] != 0)
        {
            RESULTS_WORK->coFaceX[task->work.propertyTally.index] /= 2;
        }
        else
        {
            task->work.propertyTally.soundDone = 0;
            task->work.propertyTally.index++;
        }
        if (task->work.propertyTally.index >= RESULTS_WORK->playerCount)
        {
            task->work.propertyTally.state++;
            task->work.propertyTally.index = 0;
        }
        break;
    case 2:
        if (RESULTS_WORK->armyIconX != 0)
            RESULTS_WORK->armyIconX /= 2;
        if (RESULTS_WORK->propertyIconX != 0)
            RESULTS_WORK->propertyIconX /= 2;
        if (RESULTS_WORK->propertyIconY != 0)
            RESULTS_WORK->propertyIconY--;
        if (RESULTS_WORK->digitSlideX != 0)
            RESULTS_WORK->digitSlideX /= 2;
        if (RESULTS_WORK->armyIconX == 0 && RESULTS_WORK->propertyIconX == 0
            && RESULTS_WORK->propertyIconY == 0 && RESULTS_WORK->digitSlideX == 0)
            task->work.propertyTally.state++;
        break;
    case 3:
        for (player = 0; player < RESULTS_WORK->playerCount; player++)
        {
            y = player * TALLY_BAR_ROW_HEIGHT + TALLY_BAR_Y;
            if (task->work.propertyTally.index < TALLY_BAR_LEFT_FRAMES)
            {
                DrawTilemapRect(gBg1TilemapBuffer, gPropertyTallyBarLeftTiles,
                                TALLY_BAR_LEFT_FRAMES - task->work.propertyTally.index, y,
                                TALLY_BAR_TILE_ATTR);
                DrawTilemapRect(gBg1TilemapBuffer, gPropertyTallyBarMiddleTiles,
                                TALLY_BAR_LEFT_FRAMES - task->work.propertyTally.index + 1, y,
                                TALLY_BAR_TILE_ATTR);
            }
            if (task->work.propertyTally.index < TALLY_BAR_MIDDLE_FRAMES)
            {
                DrawTilemapRect(gBg1TilemapBuffer, gPropertyTallyBarMiddleTiles,
                                task->work.propertyTally.index + 5, y, TALLY_BAR_TILE_ATTR);
                DrawTilemapRect(gBg1TilemapBuffer, gPropertyTallyBarRightTiles,
                                task->work.propertyTally.index + 6, y, TALLY_BAR_TILE_ATTR);
            }
        }
        RequestBg1TilemapUpdate();
        if (++task->work.propertyTally.index >= TALLY_BAR_RIGHT_FRAMES)
        {
            task->work.propertyTally.index = 0;
            task->work.propertyTally.state++;
        }
        break;
    case 4:
        if ((gFrameCounter & 3) == 0)
            RESULTS_WORK->propertyCount[task->work.propertyTally.index]++;
        if (RESULTS_WORK->propertyCount[task->work.propertyTally.index]
            > gPlayers[task->work.propertyTally.index + 1].propertyCount)
        {
            RESULTS_WORK->propertyCount[task->work.propertyTally.index] =
                gPlayers[task->work.propertyTally.index + 1].propertyCount;
            task->work.propertyTally.index++;
        }
        if (task->work.propertyTally.index != RESULTS_WORK->playerCount)
        {
            if ((gFrameCounter & 7) == 0)
            {
                if (gFrameCounter & 8)
                    PlaySoundEffect(SOUND_TALLY_COUNT_HIGH);
                else
                    PlaySoundEffect(SOUND_TALLY_COUNT_LOW);
            }
        }
        else
        {
            task->work.propertyTally.index = 0;
            task->work.propertyTally.state++;
        }
        break;
    case 5:
        if ((gKeyState->pressed & KEY_BIT_A) || ++task->work.propertyTally.index > TALLY_HOLD_FRAMES)
        {
            task->work.propertyTally.index = 0;
            task->work.propertyTally.state++;
        }
        break;
    case 6:
        if (RESULTS_WORK->armyIconX != TALLY_BAR_OPEN_LEFT)
            RESULTS_WORK->armyIconX++;
        if (RESULTS_WORK->propertyIconX != TALLY_BAR_OPEN_RIGHT)
            RESULTS_WORK->propertyIconX++;
        if (RESULTS_WORK->propertyIconY != TALLY_BAR_OPEN_Y)
            RESULTS_WORK->propertyIconY++;
        if (RESULTS_WORK->digitSlideX != TALLY_BAR_OPEN_SLIDE)
            RESULTS_WORK->digitSlideX++;
        if (RESULTS_WORK->armyIconX == TALLY_BAR_OPEN_LEFT
            && RESULTS_WORK->propertyIconX == TALLY_BAR_OPEN_RIGHT
            && RESULTS_WORK->propertyIconY == TALLY_BAR_OPEN_Y
            && RESULTS_WORK->digitSlideX == TALLY_BAR_OPEN_SLIDE)
            task->work.propertyTally.state++;
        break;
    case 7:
        for (player = 0; player < RESULTS_WORK->playerCount; player++)
        {
            y = player * TALLY_BAR_ROW_HEIGHT + TALLY_BAR_Y;
            if (task->work.propertyTally.index < TALLY_BAR_LEFT_CLOSE_FRAMES)
            {
                FILL_TILEMAP_RECT(gBg1TilemapBuffer, task->work.propertyTally.index + 1, y, 1, 2,
                                  TALLY_BAR_FILL_TILE);
                DrawTilemapRect(gBg1TilemapBuffer, gPropertyTallyBarLeftTiles,
                                task->work.propertyTally.index + 2, y, TALLY_BAR_TILE_ATTR);
                DrawTilemapRect(gBg1TilemapBuffer, gPropertyTallyBarMiddleTiles,
                                task->work.propertyTally.index + 3, y, TALLY_BAR_TILE_ATTR);
            }
            if (task->work.propertyTally.index < TALLY_BAR_CLOSE_MIDDLE)
            {
                FILL_TILEMAP_RECT(gBg1TilemapBuffer, TALLY_BAR_RIGHT_EDGE - task->work.propertyTally.index, y,
                                  1, 2, TALLY_BAR_FILL_TILE);
                DrawTilemapRect(gBg1TilemapBuffer, gPropertyTallyBarMiddleTiles,
                                TALLY_BAR_RIGHT_INNER - task->work.propertyTally.index, y,
                                TALLY_BAR_TILE_ATTR);
                DrawTilemapRect(gBg1TilemapBuffer, gPropertyTallyBarRightTiles,
                                TALLY_BAR_RIGHT_OUTER - task->work.propertyTally.index, y,
                                TALLY_BAR_TILE_ATTR);
            }
            if (task->work.propertyTally.index == TALLY_BAR_CLOSE_MIDDLE)
                FILL_TILEMAP_RECT(gBg1TilemapBuffer, TALLY_BAR_LEFT_FRAMES, y, 4, 2, TALLY_BAR_FILL_TILE);
        }
        RequestBg1TilemapUpdate();
        if (++task->work.propertyTally.index == TALLY_BAR_CLOSE_END)
        {
            task->work.propertyTally.index = 0;
            task->work.propertyTally.state++;
            RESULTS_WORK->defeatBannerExit++;
        }
        break;
    case 8:
        RESULTS_WORK->coFaceX[task->work.propertyTally.index] =
            (RESULTS_WORK->coFaceX[task->work.propertyTally.index] - 5) & SCREEN_WRAP_MASK;
        if (RESULTS_WORK->coFaceX[task->work.propertyTally.index] < TALLY_LEVEL_STEP)
        {
            PlaySoundEffect(SOUND_TALLY_BAR_OPEN);
            task->work.propertyTally.index++;
        }
        if (task->work.propertyTally.index >= RESULTS_WORK->playerCount)
        {
            task->work.propertyTally.state++;
            task->work.propertyTally.index = 0;
        }
        break;
    case 9:
        EndTaskByScript(&gDefeatLetterTaskScript);
        EndTaskByScript(&gDefeatLetterTaskScript);
        EndTaskByScript(&gDefeatLetterTaskScript);
        EndTaskByScript(&gDefeatLetterTaskScript);
        EndTaskByScript(&gDefeatLetterTaskScript);
        ClearTaskUpdateFunction(gCurrentTask);
        break;
    }

    for (player = 0; player < RESULTS_WORK->playerCount; player++)
    {
        DrawSprite(RESULTS_WORK->coFaceX[player] + TALLY_FACE_X_OFFSET,
                   player * TALLY_FACE_ROW_HEIGHT + TALLY_FACE_Y, &gSprite32x32,
                   (player * TALLY_CO_FACE_STRIDE + TALLY_CO_FACE_TILE)
                       | ((player + TALLY_CO_FACE_PALETTE_BASE) << SPRITE_PALETTE_SHIFT));
    }

    if (task->work.propertyTally.state <= 1)
        return;
    if (task->work.propertyTally.state < 8)
    {
        for (player = 0; player < RESULTS_WORK->playerCount; player++)
        {
            y = player * TALLY_FACE_ROW_HEIGHT;
            DrawSprite(RESULTS_WORK->armyIconX + TALLY_ARMY_ICON_X_OFFSET, y + TALLY_ARMY_ICON_Y_OFFSET,
                       &gSprite16x16,
                       (gPlayers[player + 1].army * 4 + TALLY_ARMY_ICON_TILE_BASE) | TALLY_ARMY_ICON_PALETTE);
            DrawSprite(RESULTS_WORK->propertyIconX + TALLY_PROPERTY_ICON_X_OFFSET,
                       RESULTS_WORK->propertyIconY + (y + TALLY_PROPERTY_ICON_Y_OFFSET), &gSprite16x16,
                       (player * 4 + TALLY_PROPERTY_ICON_TILE_BASE) | TALLY_PROPERTY_ICON_PALETTE);
            tens = RESULTS_WORK->propertyCount[player] / PROPERTY_TENS_DIVISOR;
            digit = tens;
            if ((s8)tens != 0)
                DrawSprite((TALLY_DIGIT_TEN_X - RESULTS_WORK->digitSlideX) & SCREEN_WRAP_MASK,
                           y + TALLY_DIGIT_Y, &gSprite16x16,
                           ((s8)digit * 4 + SCORE_DIGIT_TILE_BASE) | SCORE_DIGIT_PALETTE_BITS);
            digit = RESULTS_WORK->propertyCount[player] % PROPERTY_TENS_DIVISOR;
            DrawSprite((TALLY_DIGIT_ONE_X - RESULTS_WORK->digitSlideX) & SCREEN_WRAP_MASK, y + TALLY_DIGIT_Y,
                       &gSprite16x16, ((s8)digit * 4 + SCORE_DIGIT_TILE_BASE) | SCORE_DIGIT_PALETTE_BITS);
        }
        DrawPropertyTallyIcons();
    }
}

/* Plays the sound of the victory results. */
void PlayVictoryResultsSound(void)
{
    PlaySoundEffect(SOUND_VICTORY_RESULTS);
}

/* Starts the task script of the results panel, just after the results sound. */
void StartVictoryResultsPanel(void)
{
    CreateTask(gVictoryResultsPanelTaskScript, 0);
}

/*
 * Starts one of the two victory sequences: the property tally when the results flag is set,
 * otherwise the scored sequence.
 */
void StartVictoryResultsSequence(void)
{
    if (((u8 (*)(void))HasPlayerLostByProperties)() == 1)
    {
        CreateTask(&gPropertyTallyVictoryTaskScript, 0);
        return;
    }
    CreateTask(&gScoredVictoryTaskScript, 0);
}

/*
 * Closes the player rank panel and ends every task of the victory screen (banner, texts, score,
 * rank, CO portrait).
 */
void EndVictoryScreenTasks(void)
{
    ClosePlayerRankPanel();
    EndTaskByScript(&gVictoryResultsPanelTaskScript);
    EndTaskByScript(&gPropertyTallyVictoryTaskScript);
    EndTaskByScript(&gScoredVictoryTaskScript);
    EndTaskByScript(&gVictoryBannerPieceTaskScript);
    EndTaskByScript(&gVictoryBannerPieceTaskScript);
    EndTaskByScript(&gVictoryBannerPieceTaskScript);
    EndTaskByScript(&gVictoryBannerPieceTaskScript);
    EndTaskByScript(&gZoomingResultsTextTaskScript);
    EndTaskByScript(&gZoomingResultsTextTaskScript);
    EndTaskByScript(&gZoomingResultsTextTaskScript);
    EndTaskByScript(&gZoomingResultsTextTaskScript);
    EndTaskByScript(&gZoomingResultsTextTaskScript);
    EndTaskByScript(&gZoomingResultsTextTaskScript);
    EndTaskByScript(&gTotalScoreTaskScript);
    EndTaskByScript(&gVictoryCoPortraitTaskScript);
    EndTaskByScript(&gScoreBarsTaskScript);
    EndTaskByScript(&gResultsRankTaskScript);
    EndTaskByScript(&gTotalScorePanelTaskScript);
    EndTaskByScript(&gVictoryResultsTaskScript);
    EndTaskByScript(&gVictoryHeadingTaskScript);
}

/*
 * Sets up one of the four bouncing result sprites: its index, horizontal position, starting
 * height and bounce counters.
 */
void InitBouncingResultLetter(void *task)
{
    struct BouncingLetterTaskData *letter = task;
    struct BattleResultsData *results;
    int shift;

    shift = BOUNCING_LETTER_INDEX_SHIFT;
    letter->index = gResultsSpritesLandedCount;
    /* The index is read as signed here: needed to match. */
    letter->x = ((*(s16 *)&letter->index) << shift) + BOUNCING_LETTER_START_X;
    results = RESULTS_WORK;
    results->bouncingBaseY = BOUNCING_LETTER_Y;
    gResultsSpritesLandedCount++;
    letter->speed = BOUNCING_LETTER_INIT_SPEED;
    letter->bounceCount = 0;
    results->bounceDoneFlag = 0;
    letter->state = 0;
}

/*
 * Makes one result sprite fall and bounce with smaller and smaller rebounds, draws it, and marks
 * the results as done when the fourth one first settles.
 */
void UpdateBouncingResultLetter(struct Task *task)
{
    switch (task->work.bouncingLetter.state)
    {
    case 0:
        task->work.bouncingLetter.speed >>= 1;
        if (task->work.bouncingLetter.speed == 0)
        {
            task->work.bouncingLetter.gravity = BOUNCING_LETTER_GRAVITY;
            task->work.bouncingLetter.state++;
        }
        break;
    case 1:
        if (task->work.bouncingLetter.gravity != 0)
        {
            task->work.bouncingLetter.gravity /= 2;
            task->work.bouncingLetter.speed += task->work.bouncingLetter.gravity;
        }
        else
        {
            task->work.bouncingLetter.state++;
        }
        break;
    case 2:
        task->work.bouncingLetter.speed >>= 1;
        if (task->work.bouncingLetter.speed == 0)
        {
            task->work.bouncingLetter.gravity =
                BOUNCING_LETTER_INIT_SPEED
                / (task->work.bouncingLetter.bounceCount + BOUNCING_LETTER_BOUNCE_DIVISOR);
            if (task->work.bouncingLetter.bounceCount < BOUNCING_LETTER_MAX_BOUNCE)
            {
                task->work.bouncingLetter.bounceCount++;
                task->work.bouncingLetter.state--;
            }
            else
            {
                task->work.bouncingLetter.timer =
                    task->work.bouncingLetter.bounceCount * BOUNCING_LETTER_TIMER_PER_BOUNCE;
                task->work.bouncingLetter.state++;
            }
        }
        break;
    case 3:
        if (((struct BattleResultsData *)gBattleResultsWork)->bounceDoneFlag == 0
            && task->work.bouncingLetter.index == BOUNCING_LETTER_COUNT - 1)
        {
            gVictoryResultsDone++;
            ((struct BattleResultsData *)gBattleResultsWork)->bounceDoneFlag++;
        }
        task->work.bouncingLetter.timer--;
        if (task->work.bouncingLetter.timer == 0)
        {
            task->work.bouncingLetter.bounceCount = 0;
            task->work.bouncingLetter.state -= 2;
        }
        break;
    }
    DrawSprite(
        task->work.bouncingLetter.x,
        (((struct BattleResultsData *)gBattleResultsWork)->bouncingBaseY - task->work.bouncingLetter.speed)
            & SPRITE_Y_WRAP_MASK,
        &gSprite32x32,
        task->work.bouncingLetter.index * BOUNCING_LETTER_TILE_STRIDE + BOUNCING_LETTER_TILE_BASE);
}

/* Resets the sprite count and loads the palette and tiles of the four bouncing result sprites. */
void LoadBouncingResultLetterGraphics(void)
{
    gResultsSpritesLandedCount = 0;
    LoadPalette(&gBouncingResultLetterPalette, BOUNCING_LETTER_PALETTE_SLOT, PALETTE_BYTES);
    DECOMPRESS_NOW(&gBouncingResultLetterTiles, BOUNCING_LETTER_TILES_ADDRESS);
}

/*
 * Starts the four bouncing result sprites one after another, 10 frames apart, then lets the script
 * continue.
 */
void CreateBouncingResultLetters(struct Task *task)
{
    s16 frame;

    frame = task->work.bouncingBanner.timer - BOUNCING_LETTER_INTERVAL;
    switch (frame)
    {
    case 0:
    case BOUNCING_LETTER_INTERVAL:
    case BOUNCING_LETTER_INTERVAL * 2:
    case BOUNCING_LETTER_INTERVAL * 3:
        CreateTask(&gBouncingResultLetterTaskScript, 0);
        break;
    case BOUNCING_LETTER_INTERVAL *BOUNCING_LETTER_COUNT:
        ClearTaskUpdateFunction(gCurrentTask);
        break;
    }
    task->work.bouncingBanner.timer = (u16)(task->work.bouncingBanner.timer + 1);
}

/*
 * Resets the string cache, the results-done flag and the wait timer before the bouncing result
 * banner is shown.
 */
void InitBouncingResultScreen(void)
{
    ResetStringCache(0);
    gVictoryResultsDone = 0;
    RESULTS_WORK->bouncingWaitTimer = 0;
}

/*
 * Once the bouncing banner has settled, waits for A or about 220 frames before letting the script
 * continue.
 */
void WaitForBouncingResultEnd(void)
{
    s32 finished;
    u16 waitFrames;

    finished = 0;
    if (gVictoryResultsDone != 0)
    {
        waitFrames = (RESULTS_WORK->bouncingWaitTimer = RESULTS_WORK->bouncingWaitTimer + 1);
        if ((u32)waitFrames > BOUNCING_LETTER_HOLD_FRAMES)
        {
            finished = 1;
        }
        if (KEY_BIT_A & gKeyState->pressed)
        {
            finished = 1;
        }
        if (finished == 1)
        {
            ClearTaskUpdateFunction(gCurrentTask);
        }
    }
}

/* Plays the bouncing banner music and starts the task that shows the four bouncing result sprites. */
void StartBouncingResultBanner(void)
{
    PlayMusic(SOUND_BOUNCING_BANNER);
    CreateTask(&gBouncingResultBannerTaskScript, 0);
}

/* Ends the tasks of the bouncing result banner and of its four sprites. */
void EndBouncingResultTasks(void)
{
    EndTaskByScript(&gBouncingResultBannerTaskScript);
    EndTaskByScript(&gBouncingResultLetterTaskScript);
    EndTaskByScript(&gBouncingResultLetterTaskScript);
    EndTaskByScript(&gBouncingResultLetterTaskScript);
    EndTaskByScript(&gBouncingResultLetterTaskScript);
}

/* Stores the winner's player number and starts the victory screen. */
void StartVictoryScreen(s8 winner)
{
    RESULTS_WORK->winner = winner;
    CreateTask(&gVictoryScreenTaskScript, 0);
}

/*
 * Stores a player number and starts the other end-of-battle screen, with four bouncing sprites,
 * apparently used for a defeat or a draw.
 */
void StartBouncingResultScreen(s8 player)
{
    RESULTS_WORK->winner = player;
    CreateTask(&gBouncingResultScreenTaskScript, 0);
}
