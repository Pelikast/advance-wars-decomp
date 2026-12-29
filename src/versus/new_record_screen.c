/*
 * War Room new record screen: checks whether the selected map's ranking changed, then slides the
 * old rows and the new record into place with their panels, CO pictures and place labels.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "title.h"
#include "sound.h"

#define WAR_ROOM_MAP_NUMBER_OFFSET 0x60
#define LAST_RANKING_PLACE         4

/* Score digits are drawn at these offsets from the row's left edge; NO_DIGIT means not drawn. */
#define SCORE_HUNDREDS_X 0x80
#define SCORE_TENS_X     0x8D
#define SCORE_UNITS_X    0x9A
#define SCORE_SUFFIX_X   0xA0
#define NO_DIGIT         0xFF

/* Base tile attribute of the CO name sprite drawn on the right of a row. */
#define CO_NAME_TILE_BASE 0xA30D

/* Pictures of the CO on a row: the large portrait of the first place, or a small face. */
#define CO_PICTURE_PORTRAIT      0
#define CO_PICTURE_LAST_FACE     4
#define CO_PICTURE_FIRST_PALETTE 0xB
#define CO_PORTRAIT_RAISE        0x28 /* pixels from the top of the row up to the top of the portrait */
#define CO_FACE_RAISE            4
#define CO_NAME_X                0x4C /* from the row's left edge */
#define SPRITE_Y_MASK            0xFF

/* CO pictures and place labels turn over by changing width; scales have 8 fractional bits. */
#define TURN_STEPS              8
#define SCALE_ONE               256
#define CO_TURN_MATRIX          0x1F
#define PLACE_TURN_FIRST_MATRIX 0x10 /* one sprite matrix per place */

/* Work area of the row to which a part (panel, CO picture or place label) belongs. */
#define ROW_OF(part) (((struct Task *)(part)->rowTask)->work.recordRow)

/* Parameters wider than in the shared prototype: needed to match. */
#define SET_SPRITE_TRANSFORM_MATRIX ((void (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)

/* Script command, used only to declare the script table of the new record screen. */
struct ScriptCommand
{
    s16 opcode;
    s16 dataImm;
    const void *dataPtr;
};

extern s8 gRankingCoColumns[];
extern u8 gRankingPlaceColumns[];
extern s32 gRankingPlaceTurningSprites[];
extern s16 gRankingRowShiftedY[];
extern s16 gRankingRowSlideX[];
extern s16 gRankingRowY[];

extern u8 gRankingRowCoScript;
extern u8 gRankingRowPlaceScript;
extern u8 gRankingRowPanelScript;
extern u8 gRankingRowExitScript;
extern u8 gOldRankingRowScript;
extern u8 gNewRecordRowScript;
extern struct ScriptCommand gNewRecordScreenScript[];
extern u8 gHighlightedRankingPanelScript;
extern u8 gRankingPanelSprite;
extern u8 gRankingHighlightedPanelSprite;

/* Sound effect IDs played during the new record screen. */
#define SOUND_ROW_SLIDE_LEFT  0x7E
#define SOUND_ROW_SLIDE_RIGHT 0x7F
#define SOUND_RECORD_BOUNCE   0x79
#define SOUND_RECORD_INSERT   0x7A

/* Fixed-point (pixels * 256) start and bounce positions of the new record row. */
#define NEW_RECORD_BOUNCE_X       0x1800
#define NEW_RECORD_START_X        0xF000
#define NEW_RECORD_START_VELOCITY 0xFFFFF000
#define NEW_RECORD_ACCELERATION   0xFFFFFF00

/* Parameters of the slide-in animation of a ranking row. */
#define ROW_SHIFT_FRAMES      0x10
#define ROW_SLIDE_OFFSET      0x30
#define ROW_X_MASK            0x1FF
#define ROW_SLIDE_START_TIMER 0x42

/* Delays of the new record screen, in frames. */
#define NEW_RECORD_SCROLL_SETTLE_DELAY 0x3C
#define NEW_RECORD_KEY_WAIT_DELAY      0x32
#define NEW_RECORD_EXIT_DELAY          0x18
#define NEW_RECORD_INSERT_DELAY        0x10

/* Offset in bytes of a sprite palette in palette memory. */
#define PALETTE_SIZE                   0x20
#define SPRITE_PALETTE_OFFSET(palette) (0x200 + (palette) * PALETTE_SIZE)

/* The highlighted panel uses sprite palette 3, whose colours 1 to 15 are cycled. */
#define HIGHLIGHT_PALETTE_INDEX (SPRITE_PALETTE_OFFSET(3) / 2)
#define HIGHLIGHT_COLOR_COUNT   15

#define BLEND_EFFECT_ALPHA 1
#define START_SCROLL_Y     0x90

/* Movement of a row sliding off the screen. */
#define ROW_EXIT_STEP        3
#define ROW_EXIT_MAX_TIMER   0x42
#define ROW_EXIT_OFFSCREEN_X 0x100

/*
 * Compares the selected map's five records with the copy taken before the new score, and returns
 * the first place (0-4) that differs, or -1 if all are the same.
 */
s32 FindChangedRankingPlace(void)
{
    struct RankingState *ranking = &gRankingState;
    s32 place = 0;
    struct WarRoomMapRecords *mapRecords = gWarRoomRecords;
    s32 mapIndex = ranking->mapNumber - WAR_ROOM_MAP_NUMBER_OFFSET;
    struct WarRoomRecord *currentRecord = mapRecords[mapIndex].places;
    struct WarRoomRecord *previousRecord = gPreviousWarRoomRecords.places;

    while (place <= LAST_RANKING_PLACE)
    {
        if (previousRecord->score != currentRecord->score || previousRecord->co != currentRecord->co)
        {
            return place;
        }
        /* Tested apart from the CO: needed to match. */
        if (previousRecord->days != currentRecord->days)
        {
            return place;
        }
        currentRecord++;
        previousRecord++;
        place++;
    }
    return -1;
}

/*
 * Loads the CO picture of a ranking row just before the row arrives, then draws it with the CO's
 * name; for the first place, moves on when the row starts to shift down.
 */
void UpdateRankingRowCo(struct RankingRowPartTask *part)
{
    s32 rowY;

    if (ROW_OF(part).arrivalDelay == 1)
    {
        LoadRankingCoSprite(part->pictureSlot, (s8)gRankingState.cos[ROW_OF(part).place]);
    }
    if (ROW_OF(part).arrivalDelay == 0)
    {
        DrawSprite(ROW_OF(part).screenX + CO_NAME_X, ROW_OF(part).screenY + 8, (s32)&gRankingCoNameSprite,
                   (u16)part->pictureSlot * 4 + CO_NAME_TILE_BASE);
        part->x = ROW_OF(part).screenX + gRankingCoColumns[part->pictureSlot] * 8 - 4;
        rowY = ROW_OF(part).screenY;
        part->y = rowY;
        if (part->pictureSlot == CO_PICTURE_PORTRAIT)
        {
            part->y = (rowY - CO_PORTRAIT_RAISE) & SPRITE_Y_MASK;
        }
        else
        {
            part->y = rowY - CO_FACE_RAISE;
        }
        DrawTaskSprite(part);
        if (ROW_OF(part).isShiftingDown != 0 && part->pictureSlot == CO_PICTURE_PORTRAIT)
        {
            ClearTaskUpdateFunction(gCurrentTask);
        }
    }
}

/*
 * Shrinks the large first-place CO portrait when its row loses first place, then loads the small
 * face that replaces it.
 */
void AnimateRankingRowCoTurnOut(struct RankingRowPartTask *part)
{
    s32 scaleX, shearX, shearY, scaleY;

    part->turnStep--;
    scaleX = (s16)(GetCos(0) * 4 / (SCALE_ONE / ((TURN_STEPS - part->turnStep) >> 1)));
    shearX = (s16)(-(GetSin(0) * 4) / (SCALE_ONE / (TURN_STEPS - part->turnStep)));
    shearY = (s16)(GetSin(0) * 4 / (SCALE_ONE / ((TURN_STEPS - part->turnStep) >> 1)));
    scaleY = (s16)(GetCos(0) * 4 / (SCALE_ONE / (TURN_STEPS - part->turnStep)));
    SET_SPRITE_TRANSFORM_MATRIX(CO_TURN_MATRIX, scaleX, shearX, shearY, scaleY);
    DrawSprite(ROW_OF(part).screenX + CO_NAME_X, ROW_OF(part).screenY + 8, (s32)&gRankingCoNameSprite,
               (u16)part->pictureSlot * 4 + CO_NAME_TILE_BASE);
    part->x = ROW_OF(part).screenX + gRankingCoColumns[part->pictureSlot] * 8 - 4;
    part->y = ROW_OF(part).screenY;
    if (ROW_OF(part).place == 0)
    {
        part->y = (part->y - CO_PORTRAIT_RAISE) & SPRITE_Y_MASK;
    }
    else
    {
        part->y -= CO_FACE_RAISE;
    }
    DrawSprite(part->x, part->y, (s32)&gRankingCoPortraitTurningSprite, part->tileAttributes);
    if (part->turnStep == 0)
    {
        part->pictureSlot = CO_PICTURE_LAST_FACE;
        part->tileAttributes = GetRankingCoFaceTile(CO_PICTURE_LAST_FACE)
                               + ((CO_PICTURE_LAST_FACE + CO_PICTURE_FIRST_PALETTE) << 12);
        LoadRankingCoSprite(CO_PICTURE_LAST_FACE, (s8)gRankingState.cos[1]);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Widens the small CO face to normal size over 8 frames on a row that has just lost first place. */
void AnimateRankingRowCoTurnIn(struct RankingRowPartTask *part)
{
    s32 scaleX, shearX, shearY, scaleY;

    scaleX = (s16)(GetCos(0) * 4 / (SCALE_ONE / (TURN_STEPS - part->turnStep)));
    shearX = -(GetSin(0) * 4) / SCALE_ONE;
    shearY = (s16)(GetSin(0) * 4 / (SCALE_ONE / (TURN_STEPS - part->turnStep)));
    scaleY = GetCos(0) / (SCALE_ONE / 4);
    SET_SPRITE_TRANSFORM_MATRIX(CO_TURN_MATRIX, scaleX, shearX, shearY, scaleY);
    DrawSprite(ROW_OF(part).screenX + CO_NAME_X, ROW_OF(part).screenY + 8, (s32)&gRankingCoNameSprite,
               (u16)part->pictureSlot * 4 + CO_NAME_TILE_BASE);
    part->x = ROW_OF(part).screenX + gRankingCoColumns[part->pictureSlot] * 8 - 4;
    part->y = ROW_OF(part).screenY;
    DrawSprite(part->x, part->y, (s32)&gRankingCoFaceTurningSprite, part->tileAttributes);
    part->turnStep++;
    if (part->turnStep == TURN_STEPS)
    {
        part->spriteShape = &gRankingCoFaceSprite;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Creates the task showing the CO picture of ranking row task rowTask, using picture slot
 * pictureSlot (0 is the large portrait, others the small face).
 */
void CreateRankingRowCo(struct Task *rowTask, s32 pictureSlot)
{
    struct RankingRowPartTask *part;

    part = (struct RankingRowPartTask *)CreateTask(&gRankingRowCoScript, 4);
    part->rowTask = rowTask;
    part->pictureSlot = pictureSlot;
    part->turnStep = TURN_STEPS;
    if (pictureSlot == CO_PICTURE_PORTRAIT)
    {
        part->spriteShape = &gRankingCoPortraitSprite;
    }
    else
    {
        part->spriteShape = &gRankingCoFaceSprite;
    }
    part->tileAttributes =
        GetRankingCoFaceTile(pictureSlot) + ((pictureSlot + CO_PICTURE_FIRST_PALETTE) << 12);
}

/*
 * Draws the place label of a ranking row at the row's position, and moves on when the row starts
 * to shift down.
 */
void UpdateRankingRowPlace(struct RankingRowPartTask *part)
{
    if (ROW_OF(part).arrivalDelay == 0)
    {
        part->x = ROW_OF(part).screenX + gRankingPlaceColumns[part->place] * 8;
        part->y = ROW_OF(part).screenY;
        DrawTaskSprite(part);
        if (ROW_OF(part).isShiftingDown != 0)
        {
            ClearTaskUpdateFunction(gCurrentTask);
        }
    }
}

/*
 * Narrows the place label of a shifting ranking row over 8 frames, then raises its place number by
 * one.
 */
void AnimateRankingRowPlaceTurnOut(struct RankingRowPartTask *part)
{
    s32 scaleX, shearX, shearY, scaleY;

    part->turnStep--;
    scaleX = (s16)(GetCos(0) * 4 / (SCALE_ONE / (TURN_STEPS - part->turnStep)));
    shearX = -(GetSin(0) * 4) / SCALE_ONE;
    shearY = (s16)(GetSin(0) * 4 / (SCALE_ONE / (TURN_STEPS - part->turnStep)));
    scaleY = GetCos(0) / (SCALE_ONE / 4);
    SET_SPRITE_TRANSFORM_MATRIX(ROW_OF(part).place + PLACE_TURN_FIRST_MATRIX, scaleX, shearX, shearY, scaleY);
    part->spriteShape = (void *)gRankingPlaceTurningSprites[part->place];
    part->x = ROW_OF(part).screenX + gRankingPlaceColumns[part->place] * 8;
    part->y = ROW_OF(part).screenY;
    DrawTaskSprite(part);
    if (part->turnStep == 0)
    {
        part->place++;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Widens the new place label of a shifted ranking row to normal size over 8 frames. */
void AnimateRankingRowPlaceTurnIn(struct RankingRowPartTask *part)
{
    s32 scaleX, shearX, shearY, scaleY;

    scaleX = (s16)(GetCos(0) * 4 / (SCALE_ONE / (TURN_STEPS - part->turnStep)));
    shearX = -(GetSin(0) * 4) / SCALE_ONE;
    shearY = (s16)(GetSin(0) * 4 / (SCALE_ONE / (TURN_STEPS - part->turnStep)));
    scaleY = GetCos(0) / (SCALE_ONE / 4);
    SET_SPRITE_TRANSFORM_MATRIX(ROW_OF(part).place + PLACE_TURN_FIRST_MATRIX, scaleX, shearX, shearY, scaleY);
    part->spriteShape = (void *)gRankingPlaceTurningSprites[part->place];
    part->x = ROW_OF(part).screenX + gRankingPlaceColumns[part->place] * 8;
    part->y = ROW_OF(part).screenY;
    DrawTaskSprite(part);
    part->turnStep++;
    if (part->turnStep == TURN_STEPS)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Creates the task showing the place label of ranking row task rowTask. */
void CreateRankingRowPlace(struct Task *rowTask)
{
    struct RankingRowPartTask *part;

    part = (struct RankingRowPartTask *)CreateTask(&gRankingRowPlaceScript, 5);
    part->rowTask = rowTask;
    part->turnStep = TURN_STEPS;
    part->spriteShape = (void *)gRankingPlaceSprites[rowTask->work.recordRow.place];
    part->tileAttributes = 0;
    part->place = rowTask->work.recordRow.place;
}

/* Draws the highlighted row panel at the position of its row. */
void DrawHighlightedRankingPanel(struct RankingRowPartTask *part)
{
    part->x = ROW_OF(part).screenX;
    part->y = ROW_OF(part).screenY;
    DrawSprite(part->x, part->y, (s32)&gRankingHighlightedPanelSprite, 0);
}

/*
 * Creates a task that draws only the highlighted panel, attached to row task rowTask; no caller
 * is seen.
 */
void CreateHighlightedRankingPanel(struct Task *rowTask)
{
    ((struct RankingRowPartTask *)CreateTask(&gHighlightedRankingPanelScript, 6))->rowTask = rowTask;
}

/*
 * Draws the panel of a ranking row with its three score digits and the sprite at its right, and
 * cycles the colours if the row is highlighted.
 */
void UpdateRankingRowPanel(struct RankingRowPartTask *part)
{
    if (ROW_OF(part).arrivalDelay == 0)
    {
        part->x = ROW_OF(part).screenX;
        part->y = ROW_OF(part).screenY;
        DrawSprite(part->x + SCORE_SUFFIX_X, part->y, (s32)&gRankingRowSuffixSprite, 0);
        if (part->scoreHundreds != NO_DIGIT)
        {
            DrawSprite(part->x + SCORE_HUNDREDS_X, part->y + 8, (s32)&gDigitSprite2, part->scoreHundreds * 4);
        }
        if (part->scoreTens != NO_DIGIT)
        {
            DrawSprite(part->x + SCORE_TENS_X, part->y + 8, (s32)&gDigitSprite2, part->scoreTens * 4);
        }
        if (part->scoreUnits != NO_DIGIT)
        {
            DrawSprite(part->x + SCORE_UNITS_X, part->y + 8, (s32)&gDigitSprite2, part->scoreUnits * 4);
        }
        if (part->spriteShape == &gRankingHighlightedPanelSprite)
        {
            CycleRankingHighlightPalette();
        }
        DrawTaskSprite(part);
    }
}

/*
 * Creates the panel task of ranking row task rowTask, showing score, highlighted if isHighlighted
 * is not 0.
 */
void CreateRankingRowPanel(struct Task *rowTask, s32 score, u8 isHighlighted)
{
    struct RankingRowPartTask *part;

    part = (struct RankingRowPartTask *)CreateTask(&gRankingRowPanelScript, 6);
    part->rowTask = rowTask;
    part->tileAttributes = 0;
    if (isHighlighted != 0)
    {
        part->spriteShape = &gRankingHighlightedPanelSprite;
    }
    else
    {
        part->spriteShape = &gRankingPanelSprite;
    }
    SplitNumberIntoDigits(score, &part->scoreHundreds, &part->scoreTens, (s8 *)&part->scoreUnits);
}

/*
 * After a delay, slides a ranking row into place from the left or right depending on its place,
 * with a sound, and follows the background scroll.
 */
void UpdateRankingRowSlideIn_NewRecordScreen(struct Task *task)
{
    if (--task->work.recordRow.arrivalDelay < 0)
    {
        task->work.recordRow.arrivalDelay = 0;
    }
    if (task->work.recordRow.arrivalDelay == 1)
    {
        PlaySoundEffect((task->work.recordRow.place & 1) ? SOUND_ROW_SLIDE_RIGHT : SOUND_ROW_SLIDE_LEFT);
    }
    if (task->work.recordRow.arrivalDelay == 0)
    {
        if (task->work.recordRow.place & 1)
        {
            task->work.recordRow.screenX =
                (ROW_SLIDE_OFFSET - gRankingRowSlideX[task->work.recordRow.timer]) & ROW_X_MASK;
        }
        else
        {
            task->work.recordRow.screenX = gRankingRowSlideX[task->work.recordRow.timer];
        }
        task->work.recordRow.screenY = (task->work.recordRow.y >> 8) - gBg2ScrollY;
        if (task->work.recordRow.timer != 0)
        {
            task->work.recordRow.timer--;
        }
    }
}

/* Flags a ranking row as shifting down one place and sets the duration of the shift. */
void StartRankingRowShift(struct Task *task)
{
    task->work.recordRow.isShiftingDown = 1;
    task->work.recordRow.timer = ROW_SHIFT_FRAMES;
    ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Moves a ranking row smoothly towards the position of the place below, to make room for a new
 * record.
 */
void AnimateRankingRowShift(struct Task *task)
{
    s32 y;
    s32 distance;

    /* The table is in tiles of 8 pixels; the distance left is reduced to 5/6 each frame. */
    y = gRankingRowShiftedY[task->work.recordRow.place] << 11;
    distance = y - task->work.recordRow.y;
    y -= distance * 5 / 6;
    task->work.recordRow.y = y;
    task->work.recordRow.screenY = y >> 8;
    if (--task->work.recordRow.timer < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
    task->work.recordRow.isShiftingDown = 0;
}

/* Sets a shifted ranking row exactly at its final height and moves its task on. */
void FinishRankingRowShift(struct Task *task)
{
    task->work.recordRow.y = gRankingRowShiftedY[task->work.recordRow.place] << 11;
    task->work.recordRow.timer = 0;
    ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Creates the row for the given place of the old ranking, with panel, CO picture and place label,
 * sliding in after delay frames; returns its task.
 */
struct Task *CreateRankingRow_NewRecordScreen(s32 place, s32 delay)
{
    struct Task *task;

    task = CreateTask(&gOldRankingRowScript, 2);
    task->work.recordRow.place = place;
    task->work.recordRow.arrivalDelay = delay;
    task->work.recordRow.timer = ROW_SLIDE_START_TIMER;
    task->work.recordRow.y = gRankingRowY[place] << 8;
    task->work.recordRow.isShiftingDown = 0;
    /* The game does not give isHighlighted here: needed to match. */
    ((void (*)(struct Task *, s32))CreateRankingRowPanel)(task, gPreviousWarRoomRecords.places[place].score);
    CreateRankingRowCo(task, task->work.recordRow.place);
    CreateRankingRowPlace(task);
    return task;
}

/*
 * After a delay, slides the new record's row in from the right with growing speed and makes it
 * bounce at its final position, with a sound.
 */
void UpdateNewRecordRow(struct Task *task)
{
    if (--task->work.recordRow.arrivalDelay < 0)
    {
        task->work.recordRow.arrivalDelay = 0;
    }
    if (task->work.recordRow.arrivalDelay == 0)
    {
        task->work.recordRow.velocity += task->work.recordRow.acceleration;
        task->work.recordRow.x += task->work.recordRow.velocity;
        if (task->work.recordRow.x <= NEW_RECORD_BOUNCE_X)
        {
            task->work.recordRow.x = NEW_RECORD_BOUNCE_X;
            task->work.recordRow.velocity = -task->work.recordRow.velocity / 6;
            if (task->work.recordRow.soundPlayedOrExitPlace == 0)
            {
                PlaySoundEffect(SOUND_RECORD_BOUNCE);
                task->work.recordRow.soundPlayedOrExitPlace = 1;
            }
        }
        task->work.recordRow.screenX = task->work.recordRow.x >> 8;
        task->work.recordRow.screenY = task->work.recordRow.y >> 8;
    }
}

/* Creates the highlighted row of the new record at the given place, arriving after delay frames. */
void CreateNewRecordRow(s32 place, s32 delay)
{
    struct Task *task;

    task = CreateTask(&gNewRecordRowScript, 2);
    task->work.recordRow.place = place;
    task->work.recordRow.arrivalDelay = delay;
    task->work.recordRow.timer = 0;
    task->work.recordRow.y = gRankingRowY[place] << 8;
    task->work.recordRow.isShiftingDown = 0;
    task->work.recordRow.x = NEW_RECORD_START_X;
    task->work.recordRow.velocity = NEW_RECORD_START_VELOCITY;
    task->work.recordRow.acceleration = NEW_RECORD_ACCELERATION;
    task->work.recordRow.soundPlayedOrExitPlace = 0;
    CreateRankingRowPanel(
        task, gWarRoomRecords[gRankingState.mapNumber - WAR_ROOM_MAP_NUMBER_OFFSET].places[place].score, 1);
    CreateRankingRowCo(task, task->work.recordRow.place != 0 ? CO_PICTURE_LAST_FACE : CO_PICTURE_PORTRAIT);
    CreateRankingRowPlace(task);
}

/*
 * Prepares the War Room new record screen: clears backgrounds, sets blending, loads graphics and
 * creates the five rows of the old ranking.
 */
void InitNewRecordScreen(void)
{
    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    gBlendCnt.effect = BLEND_EFFECT_ALPHA;
    gBlendCnt.firstTargetSprites = 0;
    gBlendCnt.secondTargetBg1 = 1;
    gBlendCnt.secondTargetBg2 = 1;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendWeightA = 8;
    gBlendWeightB = 8;
    LoadRankingGraphics();
    SetRankingCosFromPreviousRecords();
    LoadPalette((s32)&gPanelPalette, SPRITE_PALETTE_OFFSET(8), PALETTE_SIZE);
    LoadPalette((s32)&gCommonSpritePalette, SPRITE_PALETTE_OFFSET(5), PALETTE_SIZE);
    gBg2ScrollY = START_SCROLL_Y;
    /* The screen scrolls up from the bottom, so the last place arrives first. */
    gRankingState.rowTasks[4] = CreateRankingRow_NewRecordScreen(4, 0x10);
    gRankingState.rowTasks[3] = CreateRankingRow_NewRecordScreen(3, 0x40);
    gRankingState.rowTasks[2] = CreateRankingRow_NewRecordScreen(2, 0x70);
    gRankingState.rowTasks[1] = CreateRankingRow_NewRecordScreen(1, 0xA0);
    gRankingState.rowTasks[0] = CreateRankingRow_NewRecordScreen(0, 0xE0);
}

/*
 * Makes the rows from the given place down shift by one, plays a sound and creates the new
 * record's row there.
 */
void InsertNewRecordRow(s32 place)
{
    s32 i;

    for (i = place; i <= LAST_RANKING_PLACE; i++)
    {
        gRankingState.rowTasks[i]->updateFunction = 0;
    }
    PlaySoundEffect(SOUND_RECORD_INSERT);
    CreateNewRecordRow(place, NEW_RECORD_INSERT_DELAY);
}

/* Rotates 15 colours of a sprite palette over time to make the highlighted ranking row shimmer. */
void CycleRankingHighlightPalette(void)
{
    s32 frame;
    s32 i;

    frame = gFrameCounter >> 2;
    for (i = 1; i <= HIGHLIGHT_COLOR_COUNT; i++)
    {
        gPaletteBuffer[HIGHLIGHT_PALETTE_INDEX + i] = gRankingHighlightColors[(frame - i) & 0xF];
    }
    RequestPaletteUpdate();
}

/*
 * Puts a ranking row almost at once at its final position by shortening its delay and ending its
 * slide.
 */
void SkipRankingRowSlideIn(struct Task *task)
{
    task->work.recordRow.arrivalDelay = 2;
    task->work.recordRow.timer = 0;
}

/*
 * Scrolls the new record screen up to the top of the ranking, one pixel every two frames; A or B
 * skips to the end.
 */
void ScrollNewRecordScreen(struct Task *task)
{
    if (gBg2ScrollY != 0 && (gFrameCounter & 1))
    {
        *(vu16 *)&gBg2ScrollY -= 1;
    }
    if (gKeyState->pressed & (KEY_A | KEY_B))
    {
        CallForEachTaskByScript((s32)&gOldRankingRowScript, (s32 (*)(s32 *))SkipRankingRowSlideIn);
        gBg2ScrollY = 0;
    }
    if (gBg2ScrollY == 0)
    {
        gBg2ScrollY = 0;
        task->work.newRecordScreen.delay = NEW_RECORD_SCROLL_SETTLE_DELAY;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Waits, then loads the new ranking's COs, finds the place that changed and inserts the new record
 * there.
 */
void ShowNewRecordAfterDelay(struct Task *task)
{
    if (task->work.newRecordScreen.delay != 0)
    {
        task->work.newRecordScreen.delay--;
        return;
    }
    SetRankingCosFromMapRecords();
    InsertNewRecordRow(FindChangedRankingPlace());
    ClearTaskUpdateFunction(gCurrentTask);
    task->work.newRecordScreen.delay = NEW_RECORD_KEY_WAIT_DELAY;
}

/* After a short delay, waits for A or B before closing the new record screen. */
void WaitForKeyOnNewRecordScreen(struct Task *task)
{
    if (task->work.newRecordScreen.delay != 0)
    {
        task->work.newRecordScreen.delay--;
        return;
    }
    if (gKeyState->pressed & (KEY_A | KEY_B))
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Gives the four remaining old rows and the new record's row the script that slides them off the
 * screen.
 */
void StartRankingRowsExit(struct Task *task)
{
    s32 i;

    for (i = 0; i < LAST_RANKING_PLACE; i++)
    {
        SetTaskScript(FindTaskPointerByScript((s32)&gOldRankingRowScript), (s32)&gRankingRowExitScript);
    }
    SetTaskScript(FindTaskPointerByScript((s32)&gNewRecordRowScript), (s32)&gRankingRowExitScript);
    task->work.newRecordScreen.delay = NEW_RECORD_EXIT_DELAY;
    ClearTaskUpdateFunction(gCurrentTask);
}

/* After a delay, ends all row, panel, CO and place label tasks of the new record screen. */
void EndNewRecordScreenTasks(struct Task *task)
{
    s32 i;

    if (task->work.newRecordScreen.delay != 0)
    {
        task->work.newRecordScreen.delay--;
        return;
    }
    /* Five old rows and the new one. */
    for (i = 0; i < LAST_RANKING_PLACE + 2; i++)
    {
        EndTaskByScript((s32)&gNewRecordRowScript);
        EndTaskByScript((s32)&gOldRankingRowScript);
        EndTaskByScript((s32)&gRankingRowCoScript);
        EndTaskByScript((s32)&gRankingRowPlaceScript);
        EndTaskByScript((s32)&gHighlightedRankingPanelScript);
        EndTaskByScript((s32)&gRankingRowPanelScript);
    }
    ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Starts the new record screen if the mode is War Room, player 1's team has won and the map's
 * ranking has changed.
 */
void StartNewRecordScreenIfNeeded(void)
{
    gRankingState.mapNumber = gGameState.mapNumber;
    BackupRankingRecords();
    if (gGameState.gameMode == GAME_MODE_WAR_ROOM && HasPlayerOneTeamWon() != 0
        && FindChangedRankingPlace() >= 0)
    {
        CreateTask(gNewRecordScreenScript, 1);
    }
}

/* Returns true while the new record screen's task exists. */
bool8 IsNewRecordScreenActive(void)
{
    return FindTaskByScript((s32)gNewRecordScreenScript) != -1;
}

/*
 * Finds the place of a row from its height on screen, to choose its exit side, and resets its
 * slide.
 */
void InitRankingRowExit(struct Task *task)
{
    s32 place;

    for (place = 0; place <= LAST_RANKING_PLACE; place++)
    {
        if (task->work.recordRow.screenY == gRankingRowY[place])
        {
            task->work.recordRow.soundPlayedOrExitPlace = place;
        }
    }
    task->work.recordRow.timer = 0;
}

/* Slides a ranking row off the screen, to the left or right depending on its place, then hides it. */
void AnimateRankingRowExit(struct Task *task)
{
    task->work.recordRow.timer += ROW_EXIT_STEP;
    if ((u16)task->work.recordRow.timer > ROW_EXIT_MAX_TIMER)
    {
        task->work.recordRow.screenX = ROW_EXIT_OFFSCREEN_X;
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    if (task->work.recordRow.soundPlayedOrExitPlace & 1)
    {
        task->work.recordRow.screenX = gRankingRowSlideX[task->work.recordRow.timer];
    }
    else
    {
        task->work.recordRow.screenX =
            (ROW_SLIDE_OFFSET - gRankingRowSlideX[task->work.recordRow.timer]) & ROW_X_MASK;
    }
}
