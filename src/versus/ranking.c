/*
 * Ranking score display: the animated digits of the five best War Room records, their entry and
 * exit animation, and the creation and closing of their tasks.
 */

#include "system.h"
#include "battle.h"
#include "versus.h"

/* Digits of one record place and places of the ranking. */
#define SCORE_DIGITS_PER_RECORD   3
#define RANKING_RECORD_COUNT      5
#define RANKING_SCORE_DIGIT_COUNT (RANKING_RECORD_COUNT * SCORE_DIGITS_PER_RECORD)
#define SCORE_DIGIT_BUFFER_SIZE   16 /* one spare byte after the digits */

/* War Room maps come after the other maps in the map list. */
#define WAR_ROOM_MAP_FIRST 0x60

/* A score digit is drawn with 4 sprite tiles. */
#define SCORE_DIGIT_TILES 4

/* Offsets of the score digits on the ranking screen. */
#define SCORE_DIGIT_SCREEN_X      0x78
#define SCORE_DIGIT_SCREEN_Y      0x58
#define SCORE_DIGIT_ZERO_SCREEN_Y 0x50

/* Number of frames of the animation of a score digit: its timer starts there. */
#define SCORE_DIGIT_ANIMATION_FRAMES 16

/* Factors of the sprite transform matrix that squashes or widens a score digit. */
#define SCORE_DIGIT_MATRIX_SCALE 4
#define SCORE_DIGIT_MATRIX_UNIT  64
#define SCORE_DIGIT_SQUASH_UNIT  32
#define SCORE_DIGIT_ENTRY_UNIT   16
#define SCORE_DIGIT_SHEAR_UNIT   256

/* Width stored with a digit for each unit of the layout width code. */
#define SCORE_DIGIT_WIDTH_SCALE 3

/* Values the digit splitter gives back for a digit that is not drawn. */
#define SCORE_DIGIT_NONE 0xFF /* the score has fewer digits */
#define SCORE_DIGIT_ZERO 0xA  /* special picture used for a digit 0 */

/* Entry of the screen layout table of the 15 score digits: position and a width code. */
struct ScoreDigitLayout
{
    /* 0x00 */ s8 x;
    /* 0x01 */ s8 y;
    /* 0x02 */ s8 widthCode;
    /* 0x03 */ s8 filler03;
};

/* A score digit task as written when it is created, with the tail fields of its work area. */
struct NewScoreDigitTask
{
    /* 0x00 */ u8 filler00[0x1c];
    /* 0x1c */ s16 digit;
    /* 0x1e */ u8 filler1E[6];
    /* 0x24 */ s32 x;
    /* 0x28 */ s32 y;
    /* 0x2c */ s32 unk2C;
    /* 0x30 */ u8 filler30[0x12];
    /* 0x42 */ s16 width;
    /* 0x44 */ u16 timer;
    /* 0x46 */ u8 filler46[2];
    /* 0x48 */ u8 index; /* number of the digit in the ranking score, 0 = first */
};

extern struct ScoreDigitLayout gRankingScoreDigitLayout[];
extern u8 gScoreDigitTurningSprite;
extern u8 gZeroScoreDigitTaskScript;
extern u8 gZeroScoreDigitTurningSprite;

/*
 * Flattens a ranking score digit vertically over 16 frames, then moves its task on; skipped if
 * some score digits are still arriving.
 */
void AnimateScoreDigitExit(struct ScoreDigitTask *scoreDigit)
{
    u8 *ranking = (u8 *)&gRankingState;
    s32 pa, pb, pc, pd;

    if (*(s16 *)(ranking + 4) != 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    scoreDigit->timer = scoreDigit->timer - 1;
    pa = GetCos(0) / SCORE_DIGIT_MATRIX_UNIT;
    pb = (s16)(-(GetSin(0) * SCORE_DIGIT_MATRIX_SCALE) / ((s16)scoreDigit->timer * SCORE_DIGIT_SQUASH_UNIT));
    pc = GetSin(0) / SCORE_DIGIT_MATRIX_UNIT;
    pd = (s16)((GetCos(0) * SCORE_DIGIT_MATRIX_SCALE) / ((s16)scoreDigit->timer * SCORE_DIGIT_SQUASH_UNIT));
    /* The shared prototype takes u16 arguments; the matrix entries are signed here. */
    ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(0, pa, pb, pc, pd);
    DrawSprite((s16)(scoreDigit->x + SCORE_DIGIT_SCREEN_X),
               (s16)(scoreDigit->y - (scoreDigit->timer - SCORE_DIGIT_SCREEN_Y)),
               (s32 *)&gScoreDigitTurningSprite, (u16)(scoreDigit->digit * SCORE_DIGIT_TILES));
    if ((s32)(s16)scoreDigit->timer <= 1)
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Widens the special picture used for a ranking score of 0 into place, and lowers the count of
 * arriving digits near the end.
 */
void AnimateZeroScoreDigitEntry(struct ScoreDigitTask *scoreDigit)
{
    s32 pa, pb, pc, pd, offsetX, digitX;
    u16 old;

    old = scoreDigit->timer;
    if (*(s16 *)&scoreDigit->timer != 0)
        scoreDigit->timer = old - 2;
    pa = (s16)(GetCos(0) * SCORE_DIGIT_MATRIX_SCALE
               / ((SCORE_DIGIT_ANIMATION_FRAMES - *(s16 *)&scoreDigit->timer) * SCORE_DIGIT_ENTRY_UNIT));
    pb = -(GetSin(0) * SCORE_DIGIT_MATRIX_SCALE) / SCORE_DIGIT_SHEAR_UNIT;
    pc = (s16)(GetSin(0) * SCORE_DIGIT_MATRIX_SCALE
               / ((SCORE_DIGIT_ANIMATION_FRAMES - *(s16 *)&scoreDigit->timer) * SCORE_DIGIT_ENTRY_UNIT));
    pd = GetCos(0) / SCORE_DIGIT_MATRIX_UNIT;
    /* The shared prototype takes u16 arguments; the matrix entries are signed here. */
    ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(0xF, pa, pb, pc, pd);
    digitX = scoreDigit->x;
    offsetX = *(s16 *)&scoreDigit->timer / 2 + SCORE_DIGIT_SCREEN_X;
    DrawSprite((s16)(digitX + offsetX), (s16)(scoreDigit->y + SCORE_DIGIT_ZERO_SCREEN_Y),
               (s32 *)&gZeroScoreDigitTurningSprite, (u16)(scoreDigit->digit * SCORE_DIGIT_TILES));
    if (*(s16 *)&scoreDigit->timer == 2)
        gRankingState.arrivingDigitCount--;
}

/*
 * Splits the five best scores of the selected War Room map into digits and creates an animated
 * task for each visible digit, counting them in the ranking state.
 */
void CreateRankingScoreDigits(void)
{
    u8 buf[SCORE_DIGIT_BUFFER_SIZE];
    struct NewScoreDigitTask *digitTask;
    u8 *script;
    int i;

    SplitNumberIntoDigits(gWarRoomRecords[gRankingState.mapNumber - WAR_ROOM_MAP_FIRST].places[0].score,
                          &buf[0], &buf[1], &buf[2]);
    SplitNumberIntoDigits(gWarRoomRecords[gRankingState.mapNumber - WAR_ROOM_MAP_FIRST].places[1].score,
                          &buf[1 * SCORE_DIGITS_PER_RECORD], &buf[1 * SCORE_DIGITS_PER_RECORD + 1],
                          &buf[1 * SCORE_DIGITS_PER_RECORD + 2]);
    SplitNumberIntoDigits(gWarRoomRecords[gRankingState.mapNumber - WAR_ROOM_MAP_FIRST].places[2].score,
                          &buf[2 * SCORE_DIGITS_PER_RECORD], &buf[2 * SCORE_DIGITS_PER_RECORD + 1],
                          &buf[2 * SCORE_DIGITS_PER_RECORD + 2]);
    SplitNumberIntoDigits(gWarRoomRecords[gRankingState.mapNumber - WAR_ROOM_MAP_FIRST].places[3].score,
                          &buf[3 * SCORE_DIGITS_PER_RECORD], &buf[3 * SCORE_DIGITS_PER_RECORD + 1],
                          &buf[3 * SCORE_DIGITS_PER_RECORD + 2]);
    SplitNumberIntoDigits(gWarRoomRecords[gRankingState.mapNumber - WAR_ROOM_MAP_FIRST].places[4].score,
                          &buf[4 * SCORE_DIGITS_PER_RECORD], &buf[4 * SCORE_DIGITS_PER_RECORD + 1],
                          &buf[4 * SCORE_DIGITS_PER_RECORD + 2]);

    gRankingState.arrivingDigitCount = 0;

    for (i = 0; i <= RANKING_SCORE_DIGIT_COUNT - 1; i++)
    {
        switch (buf[i])
        {
        case SCORE_DIGIT_NONE:
            continue;
        case SCORE_DIGIT_ZERO:
            script = &gZeroScoreDigitTaskScript;
            break;
        default:
            script = &gScoreDigitTaskScript;
            break;
        }

        digitTask = CreateTask(script, 0);
        digitTask->x = gRankingScoreDigitLayout[i].x;
        digitTask->y = gRankingScoreDigitLayout[i].y;
        digitTask->unk2C = 0xC8;
        digitTask->digit = buf[i];
        digitTask->index = i;
        digitTask->timer = SCORE_DIGIT_ANIMATION_FRAMES;
        digitTask->width = gRankingScoreDigitLayout[i].widthCode * SCORE_DIGIT_WIDTH_SCALE;
        gRankingState.arrivingDigitCount++;
    }
}

/* Asks all score digit tasks of the ranking, normal and zero-score ones, to finish. */
void CloseRankingScoreDigits(void)
{
    ClearTaskUpdateFunctionsByScript(&gScoreDigitTaskScript);
    RunTasksByScript(&gScoreDigitTaskScript);
    ClearTaskUpdateFunctionsByScript(&gZeroScoreDigitTaskScript);
    RunTasksByScript(&gZeroScoreDigitTaskScript);
}
