/*
 * War Room ranking screen: record backup, map selection, CO pictures and labels, score digits,
 * rotating digit ring and screen title.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "title.h"
#include "sound.h"
#include "lib.h"

#define RANKING_PLACE_COUNT        5
#define WAR_ROOM_MAP_BASE          0x60
#define GAME_MODE_WAR_ROOM_RANKING 4

extern struct WarRoomRecord gWarRoomRecordsBackup[RANKING_PLACE_COUNT];
extern struct WarRoomRecord gPreviousWarRoomRecordsBackup[RANKING_PLACE_COUNT];
extern u8 gRankingRowSlideSprite1[];
extern u8 gRankingRowSlideSprite2[];
extern s8 gRankingCos[RANKING_PLACE_COUNT];
extern u8 gRankingSpriteTiles[];
extern u16 gRankingSpritePalettes[];
extern u8 gBlockInputScript[];
extern u8 gRankingRowScript[];
extern u8 gRankingCosOpenScript[];
extern u8 gRankingCosReopenScript[];
extern u8 gRankingCosCloseScript[];
extern u8 gWarRoomMapSelectScript[];
extern u8 gBg2TilemapBufferRow5;
extern s16 gRankingRowSlideOffsets[];
extern s32 *gEnlargedDigitSprites[];
extern s32 *gScaledDigitSprites[];
extern u8 gScreenTitleScript[];

struct RankingRowSpriteTask
{
    u8 filler0[0x24];
    s32 x; /* 0x24 */
    s32 y; /* 0x28 */
    u8 filler2C[0x10];
    s32 spriteShape;    /* 0x3c */
    u16 tileAttributes; /* 0x40 */
    s16 delay;          /* 0x42 */
    s16 slideOffset;    /* 0x44 */
    s16 place;          /* 0x46 */
};

struct ScreenTitleTask
{
    u8 filler0[0x24];
    s32 spriteTile;    /* 0x24 */
    s32 spritePalette; /* 0x28 */
    s32 titleNumber;   /* 0x2c */
};

extern u8 gRankingCoNameY[];
extern u8 gRankingCoFaceY[];
extern void *gRankingCoNameOpenFrames[];
extern s32 *gRankingCoNameCloseFrames[];
extern u8 gDigitRingDigitScript[];
extern u8 gDigitRingRotationScript[];
extern struct Matrix3D gDigitRingMatrix;

struct DigitRingDigitTask
{
    u8 filler0[0x24];
    s32 x;
    s32 y;
    s32 z;
    u8 filler30[0x14];
    s16 scaleSlot; /* 0x44 */
    s16 digit;     /* 0x46 */
};

struct RankingCosTask
{
    u8 filler0[0x44];
    s16 frame;
};

struct DmaChannel
{
    u32 src;
    u32 dest;
    u32 control;
};

struct ScoreDigitZoomEffect
{
    u8 filler0[0x1C];
    u16 digit; /* 0x1c */
    u8 filler1E[6];
    s32 x;      /* 0x24 */
    s32 y;      /* 0x28 */
    s32 offset; /* 0x2c */
    u8 filler30[0x12];
    s16 delay; /* 0x42 */
    s16 timer; /* 0x44 */
    u8 filler46[2];
    u8 palette; /* 0x48 */
};

#define CO_NONE 0xFF /* no CO in the ranking records */

/* CO face tiles: the first place uses a large portrait, the other places 8 small face tiles. */
#define CO_FACE_TILE_FIRST 0x2AD
#define CO_FACE_TILE_BASE  0x2E5
#define CO_ICON_TILE_BASE  0x30D

/* Sprite tiles and palette loaded once for the ranking screens. */
#define RANKING_SPRITE_TILES_ADDRESS 0x060130A0
#define RANKING_SPRITE_TILES_SIZE    0x1F80
#define RANKING_PALETTE_ADDRESS      0x200
#define RANKING_PALETTE_SIZE         0x40
#define RANKING_CO_ICON_PALETTE      0xA

/* The sprite position registers wrap: x on 9 bits, y on 8 bits. */
#define SPRITE_X_WRAP 0x200
#define SPRITE_Y_WRAP 0x100
#define SPRITE_X_MASK 0x1FF
#define SPRITE_Y_MASK 0xFF

/* Slide of a ranking row: 18 offsets from the side, suffix sprite at a fixed x delta. */
#define RANKING_ROW_SLIDE_OFFSET_MAX 0x11
#define RANKING_ROW_SUFFIX_DELTA     0x7D
#define RANKING_ROW_TILE_ATTRIBUTES  0x4000 /* palette 4 */

/* War Room layout of the map selection screen. */
#define WAR_ROOM_VISIBLE_ROWS   7
#define WAR_ROOM_FIRST_ROW_Y    0x30
#define WAR_ROOM_PREVIEW_AREA_X 0xFF57
#define WAR_ROOM_PREVIEW_AREA_Y 0xFFAF
#define WAR_ROOM_LAYOUT_2E      0x46
#define WAR_ROOM_LAYOUT_30      0x50
#define WAR_ROOM_LIST_SPRITE_X  0x4F
#define WAR_ROOM_LIST_SPRITE_Y  0x38
#define WAR_ROOM_LAYOUT_36      0x5B
#define WAR_ROOM_LIST_TILE_Y    6

#define RANKING_DIGIT_TILE_BASE 0x1E1

/* Palette bits and tile offsets of the CO labels and pictures. */
#define CO_NAME_PALETTE                 0xA
#define CO_NAME_TILE_ATTRIBUTES         ((CO_NAME_PALETTE << 12) | CO_ICON_TILE_BASE)
#define CO_FACE_PALETTE_BASE            0xB
#define CO_FACE_PALETTE_TILE_ATTRIBUTES (CO_FACE_PALETTE_BASE << 12)

/* Horizontal positions of the CO pictures and labels, and the affine slot they use. */
#define RANKING_PORTRAIT_X  0x84
#define RANKING_FACE_X      0x94
#define RANKING_AFFINE_SLOT 0x1F
#define CO_TURN_ANGLE_STEP  11

/* Slide of a ranking row out, and the screen position turned into a tilemap row. */
#define RANKING_ROW_SLIDE_OUT_END  0x12
#define PIXELS_TO_TILE_ROW(pixels) ((u32)((pixels) << 13) >> 16)
#define TILEMAP_BLANK_TILE         0x33F

/* DMA3 and VRAM constants used to duplicate digit tiles. */
#define DMA3_BASE             0x040000D4
#define DMA_ENABLE            0x80000000
#define DMA_CTRL_FILL         0x81000B00
#define DMA_CTRL_COPY         0x80000020
#define OBJ_VRAM_BASE         0x06010000
#define TILE_INDEX_MASK       0x3FF
#define NUMBER_OF_DIGIT_TILES 11

/* Perspective of the rotating digit ring and its circle. */
#define PERSPECTIVE_DISTANCE 0x200
#define DEGREES_FULL_TURN    360
#define ANGLE_ONE            0x4000
#define RING_DIGIT_COUNT     16
#define RING_RADIUS          80

#define DIGIT_HIDDEN       0xFF /* leading digit not drawn */
#define DIGIT_ZERO_PICTURE 10   /* picture of zero in the tens or units place */

/*
 * Copies the five best records of the selected War Room map, and the five records saved before
 * the new score was inserted, to work buffers.
 */
void BackupRankingRecords(void)
{
    s32 place;

    for (place = 0; place < RANKING_PLACE_COUNT; place++)
    {
        gWarRoomRecordsBackup[place] =
            gWarRoomRecords[gRankingState.mapNumber - WAR_ROOM_MAP_BASE].places[place];
        gPreviousWarRoomRecordsBackup[place] = gPreviousWarRoomRecords.places[place];
    }
}

/*
 * Draws at x and y a wide translucent streak that alternates between two pictures while a ranking
 * row slides.
 */
void DrawRankingRowSlideEffect(s32 x, s32 y)
{
    if ((gFrameCounter + x) & 1)
    {
        DrawSprite(x, y, gRankingRowSlideSprite2, 0);
        return;
    }
    DrawSprite(x, y, gRankingRowSlideSprite1, 0);
}

/*
 * Returns the sprite tile number of the CO picture for a ranking place: the first place uses a
 * large portrait, the other places small faces.
 */
u32 GetRankingCoFaceTile(s32 place)
{
    if (place == 0)
        return CO_FACE_TILE_FIRST;
    return (u32)((place << 19) + (CO_FACE_TILE_BASE << 16)) >> 16;
}

/*
 * Loads the palette, the picture (large portrait for first place, small face for the others) and
 * the small label of a CO for one ranking place.
 */
void LoadRankingCoSprite(s32 place, s32 co)
{
    LoadCoSpritePalette_ScreenUtil(co, place + 0xB);
    if (place == 0)
    {
        LoadCenteredCoPortraitSpriteTiles(co, 1, (u16)GetRankingCoFaceTile(0));
    }
    else
    {
        LoadCoSmallFaceSpriteTiles(co, (u16)GetRankingCoFaceTile(place));
    }
    LoadCoIconSpriteTiles(co, place * 4 + CO_ICON_TILE_BASE);
}

/*
 * Loads the sprite tiles and palettes shared by the ranking screens, including the palette of the
 * small CO labels.
 */
void LoadRankingGraphics(void)
{
    QueueCopy(gRankingSpriteTiles, (void *)RANKING_SPRITE_TILES_ADDRESS, RANKING_SPRITE_TILES_SIZE);
    LoadPalette(gRankingSpritePalettes, RANKING_PALETTE_ADDRESS, RANKING_PALETTE_SIZE);
    LoadCoIconSpritePalette(RANKING_CO_ICON_PALETTE);
}

/* Loads the CO pictures for all five places of the ranking. */
void LoadAllRankingCoSprites(void)
{
    s32 place;

    place = 0;
    do
    {
        LoadRankingCoSprite(place, gRankingCos[place]);
        place++;
    } while (place < RANKING_PLACE_COUNT);
}

/*
 * Fills the five CO numbers of the displayed ranking from the records of the selected War Room
 * map, using CO_NONE for an empty record.
 */
void SetRankingCosFromMapRecords(void)
{
    s32 place;

    for (place = 0; place < RANKING_PLACE_COUNT; place++)
    {
        if (gWarRoomRecords[gRankingState.mapNumber - WAR_ROOM_MAP_BASE].places[place].score == 0)
            gRankingState.cos[place] = CO_NONE;
        else
            gRankingState.cos[place] =
                gWarRoomRecords[gRankingState.mapNumber - WAR_ROOM_MAP_BASE].places[place].co;
    }
}

/*
 * Fills the five CO numbers of the displayed ranking from the records saved before the new score
 * was inserted, using CO_NONE for an empty record.
 */
void SetRankingCosFromPreviousRecords(void)
{
    s32 place;

    for (place = 0; place < RANKING_PLACE_COUNT; place++)
    {
        if (gPreviousWarRoomRecords.places[place].score == 0)
            gRankingState.cos[place] |= CO_NONE;
        else
            gRankingState.cos[place] = gPreviousWarRoomRecords.places[place].co;
    }
}

/*
 * Clears the ranking's map change flag and map number, sets the War Room ranking map selection
 * mode and starts the selection task.
 */
void StartWarRoomMapSelect(void)
{
    gRankingState.mapChanged = 0;
    gRankingState.mapNumber = 0;
    gGameState.gameMode = GAME_MODE_WAR_ROOM_RANKING;
    CreateTask(gWarRoomMapSelectScript, 1);
}

/* Returns 1 while the task of the War Room map selection screen exists, otherwise 0. */
u32 IsWarRoomMapSelectActive(void)
{
    return FindTaskByScript(gWarRoomMapSelectScript) != NO_TASK;
}

/*
 * When B is pressed, plays a sound, closes the ranking, makes its rows slide out, blocks input
 * and moves the screen task to its next step.
 */
void HandleWarRoomMapSelectCancel(void)
{
    if (gKeyState->pressed & KEY_B)
    {
        PlaySoundEffect(SOUND_CANCEL);
        EndTaskByScript(&gMapSelectScreenTaskScript);
        ClearTaskUpdateFunctionsByScript(gRankingRowScript);
        RunTasksByScript(gRankingRowScript);
        EndTaskByScript(gRankingCosOpenScript);
        EndTaskByScript(gRankingCosReopenScript);
        CreateTask(gRankingCosCloseScript, 1);
        CreateTask(gBlockInputScript, 1);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Moves the current task to its next step once no ranking row task is left. */
void WaitForRankingRowsEnd(void)
{
    if (FindTaskByScript(gRankingRowScript) == NO_TASK)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Sets up the War Room map selection screen: map list layout, backgrounds, ranking graphics,
 * screen title, the five ranking rows and blending.
 */
void InitWarRoomMapSelect(void)
{
    s16 zero;

    gMapSelectWork->visibleRowCount = WAR_ROOM_VISIBLE_ROWS;
    zero = 0;
    gMapSelectWork->firstRowY = WAR_ROOM_FIRST_ROW_Y;
    gMapSelectWork->previewAreaScrollX = WAR_ROOM_PREVIEW_AREA_X;
    gMapSelectWork->previewAreaScrollY = WAR_ROOM_PREVIEW_AREA_Y;
    gMapSelectWork->previewWidthLimit = WAR_ROOM_LAYOUT_2E;
    gMapSelectWork->previewHeightLimit = WAR_ROOM_LAYOUT_30;
    gMapSelectWork->listSpriteX = WAR_ROOM_LIST_SPRITE_X;
    gMapSelectWork->listSpriteY = WAR_ROOM_LIST_SPRITE_Y;
    gMapSelectWork->scrollBarHeight = WAR_ROOM_LAYOUT_36;
    gMapSelectWork->listTileY = WAR_ROOM_LIST_TILE_Y;
    gMapSelectWork->textAnimationStep = 1;

    UpdateMapListText(gMapSelectWork->visibleRowCount, gMapSelectWork->firstVisibleEntry, 3);
    CopyMemory_StringMemory(&gBg2TilemapBufferRow5, &gBg2TilemapBufferRow5 + 0x80, 0xC0);
    FillMemory(&gBg2TilemapBufferRow5 - 0x40, 0x33F, 0x20);
    FillMemory(&gBg2TilemapBufferRow5 - 0xE0, 0x33F, 0x20);
    FillMemory(&gBg2TilemapBufferRow5 - 0xA0, 0x33F, 0x20);
    LoadRankingGraphics();
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
    CreateScreenTitle(0xE, 0x285, 7);
    CreateRankingRow(0x20, 0, 0x1A);
    CreateRankingRow(0x40, 1, 0x16);
    CreateRankingRow(0x58, 2, 0x12);
    CreateRankingRow(0x70, 3, 0xE);
    CreateRankingRow(0x88, 4, 0xA);

    gBlendCnt.effect = 1; /* translucent */
    gBlendCnt.firstTargetBg0 = 0;
    gBlendCnt.firstTargetBg1 = 0;
    gBlendCnt.firstTargetBg2 = 1;
    gBlendCnt.firstTargetBg3 = 0;
    gBlendCnt.firstTargetSprites = 0;

    gBlendCnt.secondTargetBg0 = 1;
    gBlendCnt.secondTargetBg1 = 1;
    gBlendCnt.secondTargetBg2 = 0;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendCnt.secondTargetSprites = 0;

    gBlendWeightA = 0xF;
    gBlendWeightB = 6;
    gBlendBrightness = zero;
}

/*
 * Stores the selected map, prepares the score digit tiles, starts the opening animation of the
 * ranking and stops blocking input.
 */
void StartWarRoomRanking(void)
{
    gRankingState.mapNumber = ((s16 (*)(void))GetSelectedMapId)();
    PadDigitTilesForScaling(RANKING_DIGIT_TILE_BASE, 0);
    EndTaskByScript(gRankingCosReopenScript);
    EndTaskByScript(gRankingCosOpenScript);
    CreateTask(gRankingCosOpenScript, 1);
    EndTaskByScript(gBlockInputScript);
}

/* Clears the held, repeated and newly pressed keys so that the player's input is ignored. */
void ClearKeyInput(void)
{
    struct KeyState *keyState = gKeyState;

    keyState->pressed = 0;
    keyState->repeated = 0;
    keyState->held = 0;
}

/*
 * Draws a task's sprite from its stored x, y, shape and tile attributes, wrapping the position to
 * the sprite coordinate range.
 */
void DrawTaskSprite(struct RankingRowPartTask *task)
{
    DrawSprite((task->x + SPRITE_X_WRAP) & SPRITE_X_MASK, (task->y + SPRITE_Y_WRAP) & SPRITE_Y_MASK,
               (s32)task->spriteShape, task->tileAttributes);
}

/*
 * Creates the task of a ranking row that slides in; parameters are y position, place (0 to 4) and
 * delay before it moves. The two address pointers and the if (1) are needed to match.
 */
void CreateRankingRow(s32 y, s32 place, s32 delay)
{
    struct RankingRowSpriteTask *task;
    s8 *delayPtr;
    s8 *placePtr;
    s32 zero;

    task = (struct RankingRowSpriteTask *)CreateTask(gRankingRowScript, 3);
    if (1)
    {
        delayPtr = (s8 *)task + 0x42;
        zero = 0;
        *(s16 *)delayPtr = delay;
        placePtr = delayPtr + 4;
        *(s16 *)placePtr = place;
        task->slideOffset = RANKING_ROW_SLIDE_OFFSET_MAX;
        task->y = y;
        task->spriteShape = gRankingPlaceSprites[place];
        task->tileAttributes = zero;
    }
    task->x = (place <= 1) ? -8 : 8;
}

/* After its delay, slides a ranking row's sprites into place, then draws its background tiles. */
void UpdateRankingRowSlideIn(struct RankingRowSpriteTask *task)
{
    s16 *slideOffsets;

    if (task->delay != 0)
    {
        *(u16 *)&task->delay = *(u16 *)&task->delay - 1;
        return;
    }
    slideOffsets = gRankingRowSlideOffsets;
    DrawSprite((s16)(slideOffsets[task->slideOffset] + task->x), *(s16 *)&task->y, task->spriteShape,
               task->tileAttributes);
    DrawSprite((s16)(slideOffsets[task->slideOffset] + RANKING_ROW_SUFFIX_DELTA), *(s16 *)&task->y,
               &gRankingRowSuffixSprite, 0U);
    if (task->slideOffset == 0)
    {
        /* The y position in pixels turned into a tilemap row. */
        DrawTilemapRect(&gBg2TilemapBuffer, &gRankingRowTilemap, 0x11, (u32)(task->y << 13) >> 16,
                        RANKING_ROW_TILE_ATTRIBUTES);
        DrawTilemapRect(&gBg2TilemapBuffer, &gRankingRowTilemap, 0xC, (u32)(task->y << 13) >> 16,
                        RANKING_ROW_TILE_ATTRIBUTES);
        RequestBg2TilemapUpdate();
    }
    if (task->slideOffset > 0)
    {
        DrawRankingRowSlideEffect(slideOffsets[task->slideOffset], task->y);
        *(u16 *)&task->slideOffset = *(u16 *)&task->slideOffset - 1;
    }
}

/*
 * Erases a ranking row's background tiles and starts its slide out, delayed according to its
 * place.
 */
void StartRankingRowSlideOut(struct RankingRowSpriteTask *task)
{
    u16 slideDelay;
    u16 zero;
    u16 *delayPtr;

    slideDelay = *(u16 *)&task->place << 1;
    delayPtr = (u16 *)&task->delay;
    zero = 0;
    *delayPtr = slideDelay;
    *(u16 *)&task->slideOffset = zero;
    FillTilemapRect(&gBg2TilemapBuffer, 0xC, PIXELS_TO_TILE_ROW(task->y), 0x14, 2, TILEMAP_BLANK_TILE);
    UpdateRankingRowSlideOut(task);
    ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * After its delay, slides a ranking row's sprites off the screen, then moves the task to its next
 * step.
 */
void UpdateRankingRowSlideOut(void *rowTask)
{
    struct RankingRowSpriteTask *task = rowTask;
    s16 *slideOffsets = gRankingRowSlideOffsets;
    s32 nextOffset;

    DrawSprite((s16)(slideOffsets[task->slideOffset] + task->x), *(s16 *)&task->y, task->spriteShape,
               task->tileAttributes);
    DrawSprite((s16)(slideOffsets[task->slideOffset] + RANKING_ROW_SUFFIX_DELTA), *(s16 *)&task->y,
               &gRankingRowSuffixSprite, 0U);
    DrawRankingRowSlideEffect(slideOffsets[task->slideOffset], task->y);
    if (task->delay != 0)
    {
        *(u16 *)&task->delay = *(u16 *)&task->delay - 1;
        return;
    }
    if (task->slideOffset == 0)
    {
        RequestBg2TilemapUpdate();
    }
    nextOffset = (u16)task->slideOffset + 2;
    task->slideOffset = nextOffset;
    if ((s16)nextOffset == RANKING_ROW_SLIDE_OUT_END)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * First step of the screen title task: loads the title graphics from the stored title number,
 * tile and palette, then moves to the drawing step.
 */
void InitScreenTitle(void *titleTask)
{
    struct ScreenTitleTask *task = titleTask;

    LoadScreenTitle(*(u16 *)&task->titleNumber, *(u16 *)&task->spriteTile, *(u16 *)&task->spritePalette,
                    RANKING_PALETTE_ADDRESS);
    ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Repeated step of the screen title task: slides and draws the title each frame with the stored
 * tile and palette.
 */
void UpdateScreenTitle(void *titleTask)
{
    struct ScreenTitleTask *task = titleTask;

    DrawScreenTitle(*(u16 *)&task->spriteTile, *(u16 *)&task->spritePalette);
}

/*
 * Creates the task that shows a screen title at the top of a menu screen; parameters are title
 * number, sprite tile and sprite palette.
 */
void CreateScreenTitle(s32 title, s32 tile, s32 palette)
{
    struct ScreenTitleTask *task;

    task = (struct ScreenTitleTask *)CreateTask(gScreenTitleScript, 1);
    task->spriteTile = tile;
    task->spritePalette = palette;
    task->titleNumber = title;
}

/* Ends the task that shows the screen title. */
void EndScreenTitle(void)
{
    EndTaskByScript((s32)gScreenTitleScript);
}

/*
 * Copies eleven 16x16 digit pictures from sprite tile srcTile to the centres of cleared 32x32
 * areas starting at sprite tile destTile, so that they can be enlarged without being cut.
 */
void PadDigitTilesForScaling(u32 srcTile, u32 destTile)
{
    volatile struct DmaChannel *dmaWait;
    volatile struct DmaChannel *dmaFill;
    volatile struct DmaChannel *dmaCopy;
    vu16 fill;
    s32 i;

    dmaWait = (volatile struct DmaChannel *)DMA3_BASE;
    while (dmaWait->control & DMA_ENABLE)
        ;
    srcTile &= TILE_INDEX_MASK;
    srcTile <<= 5;
    srcTile += OBJ_VRAM_BASE;
    destTile &= TILE_INDEX_MASK;
    destTile <<= 5;
    destTile += OBJ_VRAM_BASE;

    fill = 0;
    dmaFill = (volatile struct DmaChannel *)DMA3_BASE;
    dmaFill->src = (u32)&fill;
    dmaFill->dest = destTile;
    dmaFill->control = DMA_CTRL_FILL;
    dmaFill->control;
    dmaWait = dmaFill;
    while (dmaWait->control & DMA_ENABLE)
        ;

    for (i = 0; i < NUMBER_OF_DIGIT_TILES; i++)
    {
        destTile += 0xA0;
        dmaCopy = (volatile struct DmaChannel *)DMA3_BASE;
        dmaCopy->src = srcTile;
        dmaCopy->dest = destTile;
        dmaCopy->control = DMA_CTRL_COPY;
        dmaCopy->control;
        srcTile += 0x40;
        destTile += 0x80;
        dmaCopy->src = srcTile;
        dmaCopy->dest = destTile;
        dmaCopy->control = DMA_CTRL_COPY;
        dmaCopy->control;
        srcTile += 0x40;
        destTile += 0xE0;
    }
}

/*
 * Draws a digit at a 3D position (posX, posY, posZ), scaled by its depth; scaleSlot is the sprite
 * scaling slot and digit the digit to draw. The nested do-while loops are needed to match.
 */
void DrawDigitInPerspective(s32 posX, s32 posY, s32 posZ, s32 scaleSlot, s32 digit)
{
    s32 screenX;
    s32 *sprite;
    u16 tileAttributes;
    s32 affineA, affineB, affineC;

    do
    {
        do
        {
            screenX = (posX << 9) / (PERSPECTIVE_DISTANCE - posZ) + SCREEN_WIDTH / 2;
        } while (0);
    } while (0);
    posY = (posY << 9) / (PERSPECTIVE_DISTANCE - posZ) + SCREEN_HEIGHT / 2;
    posZ = posZ * 3 + 0x100;
    if (posZ > 0x200)
    {
        sprite = gEnlargedDigitSprites[scaleSlot];
        tileAttributes = digit << 4;
    }
    else if (posZ == 0x100)
    {
        DrawSprite(screenX, posY, (s32 *)&gDigitSprite2, (u16)(digit << 2));
        return;
    }
    else
    {
        sprite = gScaledDigitSprites[scaleSlot];
        tileAttributes = digit << 2;
    }
    affineA = (s16)(((GetCos(0) << 16) >> 14) / posZ);
    affineB = (s16)((0 - ((GetSin(0) << 16) >> 14)) / posZ);
    affineC = (s16)(((GetSin(0) << 16) >> 14) / posZ);
    ((s32 (*)(s32, s16, s16, s16, s32))SetSpriteTransformMatrix)(scaleSlot, affineA, affineB, affineC,
                                                                 (s16)(((GetCos(0) << 16) >> 14) / posZ));
    DrawSprite(screenX, posY, sprite, tileAttributes);
}

/*
 * Computes from the frame counter the rotation matrix on three axes used by the ring of rotating
 * digits.
 */
void UpdateDigitRingRotation(void)
{
    struct Matrix3D rotationX;
    struct Matrix3D rotationY;
    struct Matrix3D rotationZ;

    SetRotationMatrixX(&rotationX, (s16)(gFrameCounter % DEGREES_FULL_TURN));
    SetRotationMatrixY(&rotationY, (s16)((gFrameCounter % DEGREES_FULL_TURN) * 2));
    SetRotationMatrixZ(&rotationZ, (s16)((gFrameCounter % DEGREES_FULL_TURN) * 3));
    MultiplyMatrices(&rotationX, &rotationY, &rotationY);
    MultiplyMatrices(&rotationY, &rotationZ, &gDigitRingMatrix);
}

/*
 * Rotates the 3D position of one digit of the ring by the shared matrix and draws it in
 * perspective.
 */
void UpdateDigitRingDigit(struct DigitRingDigitTask *task)
{
    s32 rotated[3];
    s32 position[gCurrentTask][3];

    position[gCurrentTask][0] = task->x;
    position[gCurrentTask][1] = task->y;
    position[gCurrentTask][2] = task->z;

    RotateVector(position[gCurrentTask], &gDigitRingMatrix, rotated);

    DrawDigitInPerspective(rotated[0], rotated[1], rotated[2], task->scaleSlot, task->digit);
}

/*
 * Creates sixteen digits placed in a circle and the task that rotates them; no caller was found,
 * so it is probably an unused test.
 */
void CreateDigitRing(void)
{
    s32 i;
    struct DigitRingDigitTask *task;

    for (i = 0; i < RING_DIGIT_COUNT; i++)
    {
        task = (struct DigitRingDigitTask *)CreateTask(gDigitRingDigitScript, 1);
        task->x = GetCos(i * DEGREES_FULL_TURN / RING_DIGIT_COUNT) * RING_RADIUS / ANGLE_ONE;
        task->y = 0;
        task->z = GetSin(i * DEGREES_FULL_TURN / RING_DIGIT_COUNT) * RING_RADIUS / ANGLE_ONE;
        task->digit = i % 10;
        task->scaleSlot = i;
    }
    CreateTask(gDigitRingRotationScript, 1);
}

/*
 * Selects the map whose ranking is shown and, unless the ranking is already closing or input is
 * blocked, starts closing it so that it reopens with the new map.
 */
void SetWarRoomRankingMap(s16 mapNumber)
{
    s8 noTask;

    gRankingState.mapChanged = 1;
    gRankingState.mapNumber = mapNumber;
    noTask = FindTaskByScript(gRankingCosReopenScript);
    if ((noTask == -1) && (FindTaskByScript(gBlockInputScript) == noTask))
    {
        EndTaskByScript(gRankingCosOpenScript);
        EndTaskByScript(gRankingCosReopenScript);
        CreateTask(gRankingCosReopenScript, 1);
    }
}

/*
 * Loads the COs of the selected map's ranking, starts their opening animation and creates the
 * score digits.
 */
void StartRankingCosOpen(struct RankingCosTask *task)
{
    SetRankingCosFromMapRecords();
    LoadAllRankingCoSprites();
    task->frame = 8;
    CreateRankingScoreDigits();
}

/*
 * Animates the five CO pictures and their labels in the ranking as they turn into view over eight
 * frames.
 */
void UpdateRankingCosOpen(struct RankingCosTask *task)
{
    s32 affineA, affineB, affineC, affineD;
    s32 place;

    task->frame--;
    affineA = (s16)((GetCos(task->frame * CO_TURN_ANGLE_STEP) * 4) / ((8 - task->frame) * 32));
    affineB = -(GetSin(task->frame * CO_TURN_ANGLE_STEP) * 4) / 256;
    affineC = (s16)((GetSin(task->frame * CO_TURN_ANGLE_STEP) * 4) / ((8 - task->frame) * 32));
    affineD = GetCos(task->frame * CO_TURN_ANGLE_STEP) / 64;
    ((void (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(RANKING_AFFINE_SLOT, affineA, affineB,
                                                                  affineC, affineD);
    for (place = 0; place < RANKING_PLACE_COUNT; place++)
    {
        DrawSprite(task->frame * 4 + RANKING_FACE_X, gRankingCoNameY[place],
                   gRankingCoNameOpenFrames[task->frame >> 1], place * 4 + CO_NAME_TILE_ATTRIBUTES);
        if (place != 0)
        {
            DrawSprite(RANKING_FACE_X, gRankingCoFaceY[place], &gRankingCoFaceTurningSprite,
                       GetRankingCoFaceTile(place) + ((place + CO_FACE_PALETTE_BASE) << 12));
        }
        else
        {
            DrawSprite(RANKING_PORTRAIT_X, gRankingCoFaceY[0], &gRankingCoPortraitTurningSprite,
                       GetRankingCoFaceTile(0) + CO_FACE_PALETTE_TILE_ATTRIBUTES);
        }
    }
    if (task->frame == 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Draws the CO pictures and small labels of the five ranking places in their final position. */
void DrawRankingCos(void)
{
    s32 place;
    u8 faceY;
    u8 firstFaceY;

    place = 0;
    do
    {
        DrawSprite(RANKING_FACE_X, gRankingCoNameY[place], &gRankingCoNameSprite,
                   (u32)((place << 0x12) + (CO_NAME_TILE_ATTRIBUTES << 16)) >> 0x10);
        if (place != 0)
        {
            faceY = gRankingCoFaceY[place];
            DrawSprite(RANKING_FACE_X, faceY, &gRankingCoFaceSprite,
                       (u32)(u16)(GetRankingCoFaceTile(place) + ((place + CO_FACE_PALETTE_BASE) << 0xC)));
        }
        else
        {
            firstFaceY = gRankingCoFaceY[0];
            DrawSprite(RANKING_PORTRAIT_X, firstFaceY, &gRankingCoPortraitSprite,
                       (u32)(u16)(GetRankingCoFaceTile(0) + CO_FACE_PALETTE_TILE_ATTRIBUTES));
        }
        place++;
    } while (place <= 4);
}

/*
 * Clears the map change flag and starts the closing animation of the ranking's CO pictures and
 * scores.
 */
void StartRankingCosClose(struct RankingCosTask *task)
{
    gRankingState.mapChanged = 0;
    task->frame = 0;
    UpdateRankingCosClose(task);
    CloseRankingScoreDigits();
}

/*
 * Animates the five CO pictures and their labels in the ranking as they turn out of view over
 * seven frames.
 */
void UpdateRankingCosClose(struct RankingCosTask *task)
{
    s32 affineA, affineB, affineC, affineD;
    s32 place;

    task->frame = (u16)task->frame + 1;
    affineA =
        (s16)((GetCos(DEGREES_FULL_TURN - task->frame * CO_TURN_ANGLE_STEP) * 4) / ((8 - task->frame) << 5));
    affineB = -(GetSin(DEGREES_FULL_TURN - task->frame * CO_TURN_ANGLE_STEP) * 4) / 256;
    affineC =
        (s16)((GetSin(DEGREES_FULL_TURN - task->frame * CO_TURN_ANGLE_STEP) * 4) / ((8 - task->frame) << 5));
    affineD = GetCos(DEGREES_FULL_TURN - task->frame * CO_TURN_ANGLE_STEP) / 64;
    ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(RANKING_AFFINE_SLOT, affineA, affineB,
                                                                 affineC, affineD);

    for (place = 0; place <= 4; place++)
    {
        DrawSprite((s16)(RANKING_FACE_X - task->frame * 4), gRankingCoNameY[place],
                   gRankingCoNameCloseFrames[((s16)(u16)task->frame) >> 1],
                   (u32)((place << 0x12) + (CO_NAME_TILE_ATTRIBUTES << 16)) >> 0x10);
        if (place != 0)
        {
            u8 faceY = gRankingCoFaceY[place];
            DrawSprite(RANKING_FACE_X, faceY, (s32 *)&gRankingCoFaceTurningSprite,
                       (u16)(GetRankingCoFaceTile(place) + ((place + CO_FACE_PALETTE_BASE) << 12)));
        }
        else
        {
            u8 faceY = gRankingCoFaceY[0];
            DrawSprite(RANKING_PORTRAIT_X, faceY, (s32 *)&gRankingCoPortraitTurningSprite,
                       (u16)(GetRankingCoFaceTile(0) + CO_FACE_PALETTE_TILE_ATTRIBUTES));
        }
    }
    if (task->frame == 7)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * After the CO pictures have closed, starts their opening animation again for the new map, as soon
 * as the first blend weight is not zero.
 */
void ReopenRankingCos(void)
{
    if (gBlendWeightA != 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
        CreateTask(gRankingCosOpenScript, 8);
    }
}

/*
 * Splits a number into hundreds, tens and units; leading zeros become DIGIT_HIDDEN, and 0 gives
 * DIGIT_ZERO_PICTURE for the tens and units.
 */
void SplitNumberIntoDigits(s32 number, u8 *hundreds, u8 *tens, s8 *units)
{
    u32 hundredsDigit;

    if (number == 0)
    {
        *units = DIGIT_ZERO_PICTURE;
        *tens = DIGIT_ZERO_PICTURE;
        *hundreds = DIGIT_HIDDEN;
        return;
    }
    *units = (s8)(number % 10);
    number = number / 10;
    *tens = (u8)(number % 10);
    number = number / 10;
    hundredsDigit = number % 10;
    *hundreds = hundredsDigit;
    /* Needed to match: the test is on the low byte of the hundreds digit. */
    if ((hundredsDigit << 24) == 0)
    {
        if (*tens == 0)
            *tens = DIGIT_HIDDEN;
        if (*hundreds == 0)
            *hundreds = DIGIT_HIDDEN;
    }
}

/*
 * After its delay, moves a score digit in depth towards its final place and draws it, lowering the
 * count of digits still arriving near the end.
 */
void UpdateScoreDigitZoomIn(void *effectPtr)
{
    struct ScoreDigitZoomEffect *effect = effectPtr;

    if (effect->delay != 0)
    {
        effect->delay--;
        return;
    }
    if (effect->timer > 0)
    {
        effect->timer--;
        effect->offset = effect->offset * 3 / 4;
        if (effect->timer == 10)
            gRankingState.arrivingDigitCount--;
    }
    DrawDigitInPerspective(effect->x, effect->y, effect->offset, effect->palette, effect->digit);
}

/*
 * Moves a score digit's task to its next step, sets its timer to 8 and runs the first frame of its
 * exit animation.
 */
void StartScoreDigitExit(struct ScoreDigitTask *task)
{
    ClearTaskUpdateFunction(gCurrentTask);
    task->timer = 8;
    AnimateScoreDigitExit(task);
}
