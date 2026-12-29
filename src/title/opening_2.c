/*
 * Opening sequence of the title screen: turning columns, black fade, the staged battle and CO
 * scenes, the zooming pictures and the skip handling.
 */

#include "system.h"
#include "co.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "ai.h"
#include "title.h"
#include "sound.h"
#include "lib.h"

#define MAX_COLUMN_ANGLE    0xB4
#define ZOOM_BUFFER_ADDRESS 0x02000000

extern u8 gFlippingColumnTaskScript;
extern u8 gFlippingColumnsFromLeftTaskScript;
extern u8 gFlippingColumnsFromRightTaskScript;
extern u8 gBlackFadeTaskScript;
extern u8 gOpeningCoBandTaskScript;
extern u8 gOpeningCoSceneFlashTaskScript;
extern u8 gOpeningZoomBackdropTaskScript;
extern u8 gOpeningZoomPictureTaskScript;
extern u8 gOpeningWhiteFadeTaskScript;
extern u8 gOpeningSkipTaskScript[];
extern u8 gOpeningTaskScript[];
extern s16 gOpeningCoBandWindowHeights[];
extern u8 gOpeningCoOrder[];
extern u16 gOpeningCoPictureTilemap[];
extern u8 gOpeningZoomPalette;
extern u8 gOpeningZoomBackdropTiles;
extern u8 gOpeningZoomBackdropTilemap;

/* Table of four pictures used by the zooming pictures. */
struct OpeningZoomTable
{
    s32 entries[4];
};

extern struct OpeningZoomTable gOpeningZoomPictureTiles;
extern struct OpeningZoomTable gOpeningZoomPictureTilemaps;

/* One byte of window flags, used to reach the low byte of a 16-bit register. */
struct OpeningWindowBits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

/* Parameters of the zooming picture given to BgAffineSet. */
struct OpeningZoomPictureAffine
{
    s32 centerFixedX;
    s32 centerFixedY;
    u16 screenCenterX;
    u16 screenCenterY;
    u16 scaleX;
    u16 scaleY;
    u16 rotation;
    u16 filler12;
    u16 fillValue; /* set to 0xFFFF for the DMA fill at the end */
};

/* Parameters of the backdrop picture given to BgAffineSet. */
struct OpeningZoomBackdropAffine
{
    s32 centerFixedX;
    s32 centerFixedY;
    u16 screenCenterX;
    u16 screenCenterY;
    u16 scaleX;
    u16 scaleY;
    u16 rotation;
};

#define COLUMN_COUNT             15
#define COLUMN_TILE_STRIDE       16
#define COLUMN_DELAY_STEP        20
#define COLUMN_SPACING           40
#define COLUMN_LEFT_START_X      0x230
#define COLUMN_HALF_TURN         0x5A
#define COLUMN_WIDTH_SHIFT       10
#define COLUMN_OFFSET_SHIFT      11
#define COLUMN_SCALE_SHIFT       6
#define COLUMN_FRONT_DENOMINATOR 0x18
#define COLUMN_BACK_DENOMINATOR  0x30
#define UNIT_SCALE               64
#define FADE_MAX_DARKNESS        0x10
#define CLEAR_BG_FRAMES          16

#define PALETTE_ROW_SIZE    0x20   /* one 16-color palette, in bytes */
#define SCREEN_CENTER_X     0x78   /* middle of the 240-pixel screen */
#define SCREEN_CENTER_Y     0x50   /* middle of the 160-pixel screen */
#define ZOOM_INITIAL_SCALE  0x110  /* initial zoom of the picture and of the backdrop */
#define ZOOM_LAST_DURATION  0x40   /* frames the last zoom picture stays on screen */
#define WHITE_FADE_STEPS    0x20   /* frames the fade to white lasts */
#define WHITE_PALETTE_COLOR 0x7FFF /* brightest color, RGB(31, 31, 31) */

/* Creates the 15 turning columns from the rightmost one to the first, evenly spread. */
void CreateFlippingColumnsFromLeft(struct Task *task)
{
    s32 i;
    s32 x;
    s32 delay;
    struct Task *column;

    i = 14;
    x = 0x230;
    delay = 0;
    do
    {
        column = CreateTask(&gFlippingColumnTaskScript, 1);
        column->work.openingColumn.x = i * 16;
        column->work.openingColumn.y = 0;
        column->work.openingColumn.angle = 0;
        column->work.openingColumn.shape = gFlippingColumnSprites[i];
        column->work.openingColumn.start = x;
        column->work.openingColumn.index = i;
        column->work.openingColumn.delay = delay;
        delay += 0x14;
        task->work.openingColumnsScene.columns[i] = column;
        x -= 0x28;
        i--;
    } while (i >= 0);
}

/*
 * Turns the 15 columns with the shared angle and packs them from the left edge of the screen.
 * Left and Right turn all the columns together.
 */
void UpdateFlippingColumnsFromLeft(struct Task *task)
{
    s32 i, y, width, cosine, n;
    s32 transformA, transformB, transformC, transformD;
    struct Task *column;

    y = 0;
    if (gKeyState->held & 0x20)
        task->work.openingColumnsScene.angle += 4;
    if (gKeyState->held & 0x10)
        task->work.openingColumnsScene.angle -= 4;
    for (i = 0; i < 15; i++)
    {
        column = task->work.openingColumnsScene.columns[i];
        column->work.openingColumn.angle =
            task->work.openingColumnsScene.angle - column->work.openingColumn.delay;
        if (column->work.openingColumn.angle < 0)
            column->work.openingColumn.angle = 0;
        if (column->work.openingColumn.angle > MAX_COLUMN_ANGLE)
            column->work.openingColumn.angle = MAX_COLUMN_ANGLE;
        cosine = GetCos(column->work.openingColumn.angle);
        width = cosine >> 10;
        transformD = (16 - width) >> 1;
        if (transformD < 0)
            transformD = -transformD;
        column->work.openingColumn.x = y - transformD;
        column->work.openingColumn.y = (cosine >> 11) - 8;
        y += width;
        n = cosine >> 6;
        column->work.openingColumn.scale = n;
        if (column->work.openingColumn.angle < 0x5A)
        {
            transformA = (s16)((GetCos(0) * 4) / (n + 0x18));
            transformB = -(GetSin(0) * 4) / 256;
            transformC = (s16)((GetSin(0) * 4) / (n + 0x18));
            transformD = GetCos(0) / 64;
            ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(i, transformA, transformB,
                                                                         transformC, transformD);
        }
        else
        {
            transformA = (s16)((GetCos(0) * 4) / (n - 0x30));
            transformB = -(GetSin(0) * 4) / 256;
            transformC = (s16)((GetSin(0) * 4) / (n - 0x30));
            transformD = GetCos(0) / 64;
            ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(i, transformA, transformB,
                                                                         transformC, transformD);
        }
    }
}

/* Creates the 15 turning columns from the first one to the last, evenly spread. */
void CreateFlippingColumnsFromRight(struct Task *task)
{
    s32 i;
    s32 x;
    s32 delay;
    struct Task *column;

    i = 0;
    x = 0;
    delay = 0;
    do
    {
        column = CreateTask(&gFlippingColumnTaskScript, 1);
        column->work.openingColumn.x = i * 16;
        column->work.openingColumn.y = 0;
        column->work.openingColumn.angle = 0;
        column->work.openingColumn.shape = gFlippingColumnSprites[i];
        column->work.openingColumn.start = x;
        column->work.openingColumn.index = i;
        column->work.openingColumn.delay = delay;
        delay += 0x14;
        task->work.openingColumnsScene.columns[i] = column;
        x += 0x28;
        i++;
    } while (i <= 14);
}

/*
 * Turns the 15 columns with the shared angle and packs them from the right edge of the screen.
 * Left and Right turn all the columns together.
 */
void UpdateFlippingColumnsFromRight(struct Task *task)
{
    struct Task **currentSlot;
    struct Task *cur;
    s32 i, base, cosine, width, gap;

    base = 0xF0;
    if (gKeyState->held & 0x20)
    {
        task->work.openingColumnsScene.angle = (u16)task->work.openingColumnsScene.angle + 4;
    }
    if (gKeyState->held & 0x10)
    {
        task->work.openingColumnsScene.angle = (u16)task->work.openingColumnsScene.angle - 4;
    }
    for (i = 0xE, currentSlot = &task->work.openingColumnsScene.columns[14]; i >= 0; i--)
    {
        cur = *currentSlot;
        cur->work.openingColumn.angle = task->work.openingColumnsScene.angle - cur->work.openingColumn.delay;
        if (cur->work.openingColumn.angle < 0)
            cur->work.openingColumn.angle = 0;
        if (cur->work.openingColumn.angle > MAX_COLUMN_ANGLE)
            cur->work.openingColumn.angle = MAX_COLUMN_ANGLE;
        cosine = GetCos(cur->work.openingColumn.angle);
        width = cosine >> 10;
        base -= width;
        if (cur->work.openingColumn.angle > 0x5A && currentSlot[1]->work.openingColumn.angle <= 0x59)
            base--;
        gap = (0x10 - width) >> 1;
        if (gap < 0)
            gap = -gap;
        cur->work.openingColumn.x = base - gap;
        cur->work.openingColumn.y = (cosine >> 11) - 8;
        cur->work.openingColumn.scale = cosine >> 6;
        if (cur->work.openingColumn.angle <= 0x59)
        {
            ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(
                i, (s16)((GetCos(0) * 4) / ((cosine >> 6) + 0x18)), -(GetSin(0) * 4) / 256,
                (s16)((GetSin(0) * 4) / ((cosine >> 6) + 0x18)), GetCos(0) / 64);
        }
        else
        {
            ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(
                i, (s16)((GetCos(0) * 4) / ((cosine >> 6) - 0x30)), -(GetSin(0) * 4) / 256,
                (s16)((GetSin(0) * 4) / ((cosine >> 6) - 0x30)), GetCos(0) / 64);
        }
        currentSlot--;
    }
}

/*
 * Sets up a darkening fade of all layers in a fade task: the starting darkness (0-16), the final
 * one and the step per update.
 */
void InitBlackFade(struct Task *task, s32 start, s32 end, s32 step)
{
    gBlendCnt.effect = 3;
    gBlendCnt.firstTargetBg0 = 1;
    gBlendCnt.firstTargetBg1 = 1;
    gBlendCnt.firstTargetBg2 = 1;
    gBlendCnt.firstTargetBg3 = 1;
    gBlendCnt.firstTargetSprites = 1;
    gBlendCnt.secondTargetBg0 = 0;
    gBlendCnt.secondTargetBg1 = 0;
    gBlendCnt.secondTargetBg2 = 0;
    gBlendCnt.secondTargetBg3 = 0;
    gBlendCnt.secondTargetSprites = 0;
    task->work.openingBlackFade.brightness = start;
    task->work.openingBlackFade.target = end;
    task->work.openingBlackFade.step = step;
    gBlendBrightness = (s16)start;
}

/*
 * Adds the step to the darkness level of a fade task, applies it, and ends the task when the final
 * level is reached.
 */
void UpdateBlackFade(struct Task *task)
{
    s32 brightness;

    brightness = task->work.openingBlackFade.brightness + task->work.openingBlackFade.step;
    task->work.openingBlackFade.brightness = brightness;
    gBlendBrightness = (s16)brightness;
    if (brightness == task->work.openingBlackFade.target)
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Clears backgrounds 0 and 1, gets the scene's duration, starts the first staged battle of the
 * opening and fades in from black.
 */
void StartOpeningFirstBattleScene(struct Task *task)
{
    ClearBgTile(0);
    ClearBgTile(0x200);
    FillTilemapRect(&gBg0TilemapStaging, 0, 0, 0x20, 0x14, 0);
    FillTilemapRect(&gBg1TilemapStaging, 0, 0, 0x20, 0x14, 0);
    SetVCountHandler(0);
    task->work.openingScene.duration = GetOpeningSceneDuration(gOpeningSceneIndex++);
    StartDemoBattle(0, 1, 4, 3, 1, 0x64, 0x5A, 3, 2, 6, 6, 2, 0x64, 0xA, 0, 0, 0xFFFF);
    gBattleStateFlags.keepsSceneryScroll = 1;
    InitBlackFade(CreateTask(&gBlackFadeTaskScript, 0), 0x10, 0, -2);
}

/*
 * Gets the scene's duration, starts the second staged battle of the opening with other COs and
 * units, and fades in from black.
 */
void StartOpeningSecondBattleScene(struct Task *task)
{
    SetVCountHandler(0);
    task->work.openingScene.duration = GetOpeningSceneDuration(gOpeningSceneIndex++);
    StartDemoBattle(8, 3, 0xC, 0xE, 1, 0x64, 0x5A, 6, 4, 1, 0x13, 1, 0x64, 0xA, 1, 1, 0xFFFF);
    gBattleStateFlags.keepsSceneryScroll = 1;
    InitBlackFade(CreateTask(&gBlackFadeTaskScript, 0), 0x10, 0, -2);
}

/*
 * Counts down an opening battle scene: starts a fade to black 10 frames before the end, stops the
 * battle at 0, then ends the step.
 */
void UpdateOpeningBattleScene(struct Task *task)
{
    u32 nextDuration;

    nextDuration = task->work.openingScene.duration - 1;
    task->work.openingScene.duration = nextDuration;
    if ((s16)nextDuration == 0xA)
        InitBlackFade(CreateTask(&gBlackFadeTaskScript, 0), 0, 0x10, 2);
    if ((s16)task->work.openingScene.duration == 0)
        StopDemoBattle();
    if ((s32)(s16)task->work.openingScene.duration < 0)
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Starts an opening scene with turning columns: gets its duration, loads the sprite palettes,
 * makes 16 darker and darker copies of the first one and creates the columns.
 */
void StartOpeningFlippingColumnsScene(struct Task *task)
{
    s16 zero;
    s16 *durationPtr;
    s16 duration;
    u16 fillValue;
    s32 i;
    s32 j;
    vu32 *dma;

    ResetWindowRegisters();
    ResetBlendRegisters();
    SetVCountHandler(0);
    duration = GetOpeningSceneDuration(gOpeningSceneIndex++);
    durationPtr = (s16 *)&task->work.openingScene.duration;
    zero = 0;
    *durationPtr = duration;
    gOpeningScenePosition = zero;
    LoadPalette(&gOpeningSpritePalettes, 0x200, 0xC0);
    *(u16 *)&fillValue = 0x1111;
    dma = (vu32 *)0x040000D4;
    dma[0] = (u32)&fillValue;
    dma[1] = 0x06014B00;
    dma[2] = 0x81000280;
    dma[2];
    CreateTask(&gFlippingColumnsFromRightTaskScript, 0);
    for (i = 1; i <= 0xF; i++)
    {
        for (j = 0; j < 16; j++)
        {
            gPaletteBuffer[(i + 0x10) * 16 + j] = gPaletteBuffer[0x100 + j];
        }
        gPaletteBuffer[(i + 0x10) * 16 + 1] = ((0x1F - i) << 10) + ((0x1F - i) << 5) + 0x1F - i;
    }
    gPaletteBuffer[0x1F1] = 0x739F;
    RequestPaletteUpdate();
}

/*
 * Counts down the turning columns scene: stops the battle, hides and clears the backgrounds 16
 * frames before the end, then removes the column tasks.
 */
void UpdateOpeningFlippingColumnsScene(struct Task *task)
{
    u32 nextDuration;

    nextDuration = task->work.openingScene.duration - 1;
    task->work.openingScene.duration = nextDuration;
    if ((s16)nextDuration == 0x10)
    {
        StopDemoBattle();
        gDispCnt.showBg0 = 0;
        gDispCnt.showBg1 = 0;
        gDispCnt.showBg2 = 0;
        gDispCnt.showBg3 = 0;
        ClearBg0TilemapBuffer();
        ClearBg1TilemapBuffer();
        ClearBg2TilemapBuffer();
        ClearBg3TilemapBuffer();
        RequestBg0TilemapUpdate();
        RequestBg1TilemapUpdate();
        RequestBg2TilemapUpdate();
        RequestBg3TilemapUpdate();
    }
    if ((s32)(s16)task->work.openingScene.duration < 0)
    {
        EndTaskByScript(&gFlippingColumnsFromLeftTaskScript);
        ClearTaskUpdateFunctionsByScript(&gFlippingColumnTaskScript);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * First step of an opening CO band task: ends itself at once, which only delays the band's setup
 * by one update.
 */
void DelayOpeningCoBand(void)
{
    ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Prepares one CO's picture and moving band on one of two background pairs (chosen by the backgroundPair
 * field of the task), puts that pair in front and shows it only inside a still closed window.
 */
void InitOpeningCoBand(struct Task *task)
{
    s32 backgroundPair;
    s32 tileBaseOffset;
    u16 *pictureTilemap;
    u16 *bandTilemap;

    if (task->work.openingCoBand.mode == 0)
    {
        tileBaseOffset = 0x41;
        backgroundPair = 0;
        pictureTilemap = gBg0TilemapBuffer;
        bandTilemap = gBg1TilemapBuffer;

        gBg0Cnt.priority = 0;
        gBg1Cnt.priority = 1;
        gBg2Cnt.priority = 2;
        gBg3Cnt.priority = 3;

        gWindow0Left = 0;
        gWindow0Top = 0;
        gWindow0Right = 0;
        gWindow0Bottom = 0;

        gDispCnt.window0Enabled = 1;

        gWindowInside.window0Bg0 = 1;
        gWindowInside.window0Bg1 = 1;
        gWindowInside.window0Bg2 = 0;
        gWindowInside.window0Bg3 = 0;
        gWindowInside.window0Sprites = 1;

        ((struct OpeningWindowBits *)&gWindowOutside)->bit0 = 0;
        ((struct OpeningWindowBits *)&gWindowOutside)->bit1 = 0;
        ((struct OpeningWindowBits *)&gWindowOutside)->bit2 = 1;
        ((struct OpeningWindowBits *)&gWindowOutside)->bit3 = 1;
        ((struct OpeningWindowBits *)&gWindowOutside)->bit4 = 1;

        gBg0ScrollX = 0xFF90;
        *(vu16 *)&gBg1ScrollX = 0xFFE8;
    }
    else
    {
        tileBaseOffset = 0x441;
        backgroundPair = 2;
        pictureTilemap = gBg2TilemapBuffer;
        bandTilemap = gBg3TilemapBuffer;

        gBg0Cnt.priority = 2;
        gBg1Cnt.priority = 3;
        gBg2Cnt.priority = 0;
        gBg3Cnt.priority = 1;

        gWindow0Left = 0;
        gWindow0Top = 0;
        gWindow0Right = 0;
        gWindow0Bottom = 0;

        gDispCnt.window0Enabled = 1;

        gWindowInside.window0Bg0 = 0;
        gWindowInside.window0Bg1 = 0;
        gWindowInside.window0Bg2 = 1;
        gWindowInside.window0Bg3 = 1;
        gWindowInside.window0Sprites = 1;

        ((struct OpeningWindowBits *)&gWindowOutside)->bit0 = 1;
        ((struct OpeningWindowBits *)&gWindowOutside)->bit1 = 1;
        ((struct OpeningWindowBits *)&gWindowOutside)->bit2 = 0;
        ((struct OpeningWindowBits *)&gWindowOutside)->bit3 = 0;
        ((struct OpeningWindowBits *)&gWindowOutside)->bit4 = 1;

        gBg2ScrollX = 0xFFF0;
        gBg3ScrollX = 0;
    }

    LoadCoBgPicture(task->work.openingCoBand.coId, tileBaseOffset, backgroundPair);

    DrawTilemapRect(pictureTilemap, gOpeningCoPictureTilemap, 0, 6, (backgroundPair << 12) + 0x41);

    LoadPalette((u16 *)((u8 *)&gCoBandPalettes + (task->work.openingCoBand.coId << 5)),
                (backgroundPair + 1) << 5, 0x20);

    DrawTilemapRect_ScreenUtil(bandTilemap, (u16 *)&gBandBackgroundTilemap, 0, 6, 8,
                               (backgroundPair + 1) << 12);

    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();

    task->work.openingCoBand.counter = 0;
}

/*
 * Opens the full-width window from the middle of the screen, upwards and downwards, over 8 frames
 * to reveal the new CO band.
 */
void OpenOpeningCoBandWindow(struct Task *task)
{
    u32 nextCounter;
    u8 zero;
    s32 height;
    s32 top;
    s32 bottom;

    nextCounter = task->work.openingCoBand.counter + 1;
    zero = 0;
    task->work.openingCoBand.counter = nextCounter;
    height = gOpeningCoBandWindowHeights[(s16)task->work.openingCoBand.counter];
    top = 0x50 - height;
    bottom = height + 0x50;
    gWindow0Left = zero;
    gWindow0Top = top;
    gWindow0Right = 0xF0;
    gWindow0Bottom = bottom;
    if ((u16)nextCounter > 7)
    {
        task->work.openingCoBand.duration = 3;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Waits a few frames, then turns off window 0, resets the darkening strength and prepares the
 * 16-step darkening that follows.
 */
void FinishOpeningCoBandReveal(struct Task *task)
{
    task->work.openingCoBand.duration--;
    if ((s16)task->work.openingCoBand.duration < 0)
    {
        gDispCnt.window0Enabled = 0;
        gBlendBrightness = 0;
        task->work.openingCoBand.counter = 0x10;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Raises the darkening strength up to 16, one step per frame, so that the CO band already shown
 * goes dark while the next one opens, then ends the step.
 */
void DarkenOpeningCoBand(struct Task *task)
{
    s32 counter;

    counter = task->work.openingCoBand.counter - 1;
    task->work.openingCoBand.counter = counter;
    gBlendBrightness = 0x10 - counter;
    if ((counter << 16) == 0)
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Lowers the white flash at the start of the CO scene by one step per frame; at 0, disables the
 * effect inside the windows and ends.
 */
void UpdateOpeningCoSceneFlash(void)
{
    (gBlendBrightness)--;
    if ((*(vu16 *)&gBlendBrightness) == 0)
    {
        gWindowInside.window0Blend = 0;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Starts the opening scene that presents COs on moving bands. */
void StartOpeningCoScene(struct Task *task)
{
    gDispCnt.showBg0 = 1;
    gDispCnt.showBg1 = 1;
    gDispCnt.showBg2 = 1;
    gDispCnt.showBg3 = 1;
    gDispCnt.showSprites = 1;
    SetHBlankHandler(0);
    SetVCountHandler(0);
    ResetWindowRegisters();
    ClearBgTile(0x40);
    ClearBgTile(0x440);
    FillTilemapRect(gBg0TilemapBuffer, 0, 0, 0x20, 0x14, 0x40);
    FillTilemapRect(gBg1TilemapBuffer, 0, 0, 0x20, 0x14, 0x40);
    FillTilemapRect(gBg2TilemapBuffer, 0, 0, 0x20, 0x14, 0x40);
    FillTilemapRect(gBg3TilemapBuffer, 0, 0, 0x20, 0x14, 0x40);
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
    task->work.openingScene.counter = 0;
    gBg0Cnt.priority = 0;
    gBg1Cnt.priority = 1;
    gBg2Cnt.priority = 2;
    gBg3Cnt.priority = 3;
    task->work.openingScene.duration = GetOpeningSceneDuration(gOpeningSceneIndex++);
    QueueCopy(&gBandBackgroundTiles, (void *)0x06000000, 0x800);
    QueueCopy(&gBandBackgroundTiles, (void *)0x06008000, 0x800);
    gBg2ScrollX = 0xFF90;
    gBg3ScrollX = 0xFF90;
    ResetBlendRegisters();
    gBlendCnt.effect = 2;
    gBlendCnt.firstTargetBg0 = 1;
    gBlendCnt.firstTargetBg1 = 1;
    gBlendCnt.firstTargetBg2 = 1;
    gBlendCnt.firstTargetBg3 = 1;
    gBlendCnt.firstTargetSprites = 1;
    gBlendCnt.secondTargetBg0 = 0;
    gBlendCnt.secondTargetBg1 = 0;
    gBlendCnt.secondTargetBg2 = 0;
    gBlendCnt.secondTargetBg3 = 0;
    gBlendCnt.secondTargetSprites = 0;
    gBlendBrightness = 0x10;
    CreateTask(&gOpeningCoSceneFlashTaskScript, 0);
    gWindowInside.window0Blend = 1;
    ((struct WindowInsideControl *)&gWindowOutside)->window0Blend = 1;
    EnableOpeningSkipBg1Clear();
}

/*
 * Runs the opening CO scene: starts a new CO band every 17 frames (8 in a row), scrolls the
 * pictures and bands, and clears the backgrounds when the time is up.
 */
void UpdateOpeningCoScene(struct Task *task)
{
    s16 v;
    s32 bandIndex;
    s32 duration;
    struct Task *band;
    s32 one;

    if (task->work.openingScene.counter == 0x11)
        *(u8 *)&gBlendCnt |= 0xC0;
    one = 1;
    if ((s16)task->work.openingScene.counter <= 0x76)
    {
        v = (s16)task->work.openingScene.counter;
        if (((v % 17) << 16) == 0)
        {
            bandIndex = (s16)(v / 17);
            band = CreateTask(&gOpeningCoBandTaskScript, 0);
            band->work.openingCoBand.coId = gOpeningCoOrder[bandIndex];
            band->work.openingCoBand.mode = one & (~bandIndex);
        }
    }
    if (gFrameCounter & 1)
    {
        gBg0ScrollX += 1;
        gBg2ScrollX -= 1;
    }
    gBg1ScrollX -= 0x18;
    gBg3ScrollX += 0x18;
    task->work.openingScene.counter = task->work.openingScene.counter + 1;
    duration = task->work.openingScene.duration - 1;
    task->work.openingScene.duration = duration;
    if ((duration << 16) == 0)
    {
        ClearBg0TilemapBuffer();
        ClearBg1TilemapBuffer();
        ClearBg2TilemapBuffer();
        ClearBg3TilemapBuffer();
        RequestBg0TilemapUpdate();
        RequestBg1TilemapUpdate();
        RequestBg2TilemapUpdate();
        RequestBg3TilemapUpdate();
    }
    if ((s32)((s16)task->work.openingScene.duration) < 0)
    {
        DisableOpeningSkipBg1Clear();
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Shrinks the picture on background 2 a little each frame around the screen centre, and erases it
 * and ends the task when its time is up.
 */
void UpdateOpeningZoomPicture(struct Task *task)
{
    struct OpeningZoomPictureAffine local;
    u16 *fillSource;
    vu32 *dma;
    s32 remainingFrames;

    local.centerFixedX = 0x7800;
    local.centerFixedY = 0x5000;
    local.screenCenterX = 0x78;
    local.screenCenterY = 0x50;
    local.scaleX = task->work.openingZoomView.x.low - (task->work.openingZoomView.counter * 3);
    local.scaleY = task->work.openingZoomView.y.low - (task->work.openingZoomView.counter * 3);
    local.rotation = 0;
    BgAffineSet(&local, &gBg2Affine, 1);
    task->work.openingZoomView.counter = task->work.openingZoomView.counter - 1;
    remainingFrames = task->work.openingZoomView.duration - 1;
    task->work.openingZoomView.duration = remainingFrames;
    if ((s16)remainingFrames < 0)
    {
        fillSource = &local.fillValue;
        *fillSource = 0xFFFF;
        dma = (vu32 *)0x040000D4;
        dma[0] = (u32)fillSource;
        dma[1] = 0x06007800;
        dma[2] = 0x81000140;
        (void)dma[2];
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Unpacks and displays picture number `picture` (0-3) on background 2 and starts its zoom; the
 * last picture stays longer.
 */
void ShowOpeningZoomPicture(struct Task *task, s32 picture)
{
    struct OpeningZoomTable tiles;
    struct OpeningZoomTable tilemaps;
    u16 *decompressionBuffer;
    u16 *tilemapDestination;
    vu32 *dma;
    s32 i;
    s32 j;
    u32 size;

    decompressionBuffer = (u16 *)ZOOM_BUFFER_ADDRESS;
    tiles = gOpeningZoomPictureTiles;
    tilemaps = gOpeningZoomPictureTilemaps;
    task->work.openingZoomView.x.value = 0x110;
    task->work.openingZoomView.y.value = 0x110;
    task->work.openingZoomView.counter = 0xD;
    task->work.openingZoomView.duration = 0xD;
    if (picture == 3)
        task->work.openingZoomView.duration = 0x40;
    LoadPalette(&gOpeningZoomPalette, 0, 0x20);
    LZ77UnCompWram((void *)tiles.entries[picture], decompressionBuffer);
    dma = (vu32 *)0x040000D4;
    dma[0] = (u32)decompressionBuffer;
    dma[1] = 0x06000000;
    size = GetDecompressedSize((void *)tiles.entries[picture]);
    dma[2] = ((s32)(size + (size >> 0x1F)) >> 1) | 0x80000000;
    (void)dma[2];
    LZ77UnCompWram((void *)tilemaps.entries[picture], decompressionBuffer);
    tilemapDestination = gBg0TilemapBuffer;
    for (i = 0x13; i >= 0; i--)
    {
        for (j = 0xE; j >= 0; j--)
        {
            *tilemapDestination++ = *decompressionBuffer++;
        }
        tilemapDestination++;
    }
    QueueCopy(gBg0TilemapBuffer, (void *)0x06007800, 0x280);
    UpdateOpeningZoomPicture(task);
    gDispCnt.showBg2 = 1;
    gDispCnt.showBg3 = 1;
}

/*
 * Unpacks the tiles, palette and tilemap of the picture shown on background 3 behind the zooming
 * pictures and resets its zoom.
 */
void LoadOpeningZoomBackdrop(struct Task *task)
{
    u32 buffer;
    vu32 *dma;

    buffer = ZOOM_BUFFER_ADDRESS;
    LZ77UnCompWram(&gOpeningZoomBackdropTiles, buffer);
    dma = (vu32 *)0x040000D4;
    dma[0] = buffer;
    dma[1] = 0x06008000;
    dma[2] = 0x80002000;
    (void)dma[2];
    LoadPalette(&gOpeningZoomPalette, 0, 0x20);
    QueueCopy(&gOpeningZoomBackdropTilemap, (void *)0x0600F800, 0x200);
    task->work.openingZoomView.x.value = 0x110;
    task->work.openingZoomView.y.value = 0x110;
    task->work.openingZoomView.counter = 0;
}

/* Enlarges the picture on background 3 a little more each frame around the screen centre. */
void UpdateOpeningZoomBackdrop(struct Task *task)
{
    struct OpeningZoomBackdropAffine local;

    local.centerFixedX = 0x4C00;
    local.centerFixedY = 0x3400;
    local.screenCenterX = 0x78;
    local.screenCenterY = 0x50;
    local.scaleX = task->work.openingZoomView.x.low - task->work.openingZoomView.counter;
    local.scaleY = task->work.openingZoomView.y.low - task->work.openingZoomView.counter;
    local.rotation = 0;
    BgAffineSet(&local, &gBg3Affine, 1);
    task->work.openingZoomView.counter = task->work.openingZoomView.counter + 2;
}

/*
 * Starts a fade of all palettes towards white, lasting 32 steps, at the end of the zooming
 * pictures scene.
 */
void StartOpeningWhiteFade(struct Task *task)
{
    task->work.openingWhiteFade.counter = 0x20;
    StartAllPaletteFadesFromNormal(1);
}

/* Advances the fade to white each frame, sends the palettes and ends when the counter runs out. */
void UpdateOpeningWhiteFade(struct Task *task)
{
    ApplyPaletteFades();
    RequestPaletteUpdate();
    task->work.openingWhiteFade.counter = task->work.openingWhiteFade.counter - 1;
    if (task->work.openingWhiteFade.counter < 0)
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Starts the opening scene with zooming pictures: switches to the video mode with rotation and
 * scaling, sets up backgrounds 2 and 3 and starts the picture behind.
 */
void StartOpeningZoomScene(struct Task *task)
{
    u8 index;
    s16 v;
    s16 zero;
    s16 *durationPtr;
    u16 fillValue;
    vu32 *dma;

    index = gOpeningSceneIndex++;
    v = GetOpeningSceneDuration(index);
    durationPtr = (s16 *)&task->work.openingScene.duration;
    zero = 0;
    *durationPtr = v;
    gDispCnt.videoMode = 2;
    ResetWindowRegisters();
    ResetBlendRegisters();
    ResetBgAffine();
    SetBgTilesetAddress(&gBg2Cnt, 0);
    SetBgTilemapAddress(&gBg2Cnt, 0x7800);
    SetBgTilesetAddress(&gBg3Cnt, 0x8000);
    SetBgTilemapAddress(&gBg3Cnt, 0xF800);
    gBg2Cnt.priority = 0;
    *(u8 *)&gBg3Cnt = (*(s8 *)&gBg3Cnt & -4) | 1;
    gBg0Cnt.priority = 2;
    *(u8 *)&gBg1Cnt |= 3;
    gDispCnt.showBg0 = 0;
    gDispCnt.showBg1 = 0;
    ((u8 *)&gBg2Cnt)[1] |= 0x20;
    ((u8 *)&gBg3Cnt)[1] |= 0x20;
    SetBgTilemapSize(&gBg2Cnt, 1);
    SetBgTilemapSize(&gBg3Cnt, 1);

    fillValue = zero;
    dma = (vu32 *)0x040000D4;
    dma[0] = (u32)&fillValue;
    dma[1] = 0x06007800;
    dma[2] = 0x81000200;
    dma[2];

    fillValue = zero;
    dma[0] = (u32)&fillValue;
    dma[1] = 0x0600F800;
    dma[2] = 0x81000200;
    dma[2];

    LoadPalette(&gOpeningZoomPalette, 0, 0x20);

    fillValue = 0xF0F;
    dma[0] = (u32)&fillValue;
    dma[1] = 0x06003FC0;
    dma[2] = 0x81000020;
    dma[2];

    fillValue = 0xFFFF;
    dma[0] = (u32)&fillValue;
    dma[1] = (u32)&gBg0TilemapBuffer;
    dma[2] = 0x81000200;
    dma[2];

    CreateTask(&gOpeningZoomBackdropTaskScript, 0);
    task->work.openingScene.counter = zero;
}

/*
 * Shows the four zooming pictures at frames 0, 19, 37 and 53, starts the fade to white with the
 * last one, and ends when the time is up.
 */
void UpdateOpeningZoomScene(struct Task *task)
{
    s16 currentFrame;
    struct Task *picture;

    currentFrame = task->work.openingScene.counter;
    switch (currentFrame)
    {
    case 0:
        picture = CreateTask(&gOpeningZoomPictureTaskScript, 0);
        ShowOpeningZoomPicture(picture, 0);
        break;
    case 0x13:
        picture = CreateTask(&gOpeningZoomPictureTaskScript, 0);
        ShowOpeningZoomPicture(picture, 1);
        break;
    case 0x25:
        picture = CreateTask(&gOpeningZoomPictureTaskScript, 0);
        ShowOpeningZoomPicture(picture, 2);
        break;
    case 0x35:
        picture = CreateTask(&gOpeningZoomPictureTaskScript, 0);
        ShowOpeningZoomPicture(picture, 3);
        CreateTask(&gOpeningWhiteFadeTaskScript, 0);
        break;
    }
    task->work.openingScene.counter = task->work.openingScene.counter + 1;
    task->work.openingScene.duration--;
    if ((s32)(s16)task->work.openingScene.duration < 0)
        ClearTaskUpdateFunction(gCurrentTask);
}

/* Last step of the opening: ends the task that lets the player skip it. */
void EndOpeningSkipTask(void)
{
    ClearTaskUpdateFunctionsByScript((void *)gOpeningSkipTaskScript);
}

/* Clears the fields of the task that watches for the player skipping the opening. */
void InitOpeningSkipTask(struct Task *task)
{
    task->work.openingSkip.clearBg1Counter = 0;
    task->work.openingSkip.field2C = 0;
}

/* Waits until A or Start is newly pressed, then lets the task go on to skip the opening. */
void WaitOpeningSkipInput(void)
{
    if (gKeyState->pressed & 9)
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Cuts the opening short: turns the whole palette white, resets the display effects, clears the
 * scene's backgrounds, stops any staged battle and ends the other tasks.
 */
void SkipOpening(struct Task *task)
{
    u16 fillValue;
    s32 i;
    volatile u32 *dma;

    for (i = 0x1FF; i >= 0; i--)
        gPaletteBuffer[i] = 0x7FFF;

    RequestPaletteUpdate();
    ResetBlendRegisters();
    ResetWindowRegisters();

    gDispCnt.showBg0 = 1;
    gDispCnt.showBg1 = 1;
    gDispCnt.showBg2 = 1;
    gDispCnt.showBg3 = 1;

    if (task->work.openingSkip.clearBg1Counter != 0)
    {
        FillTilemapRect((s32 *)&gBg1TilemapBuffer, 0, 0, 0x20, 0x14, 0);
        RequestBg1TilemapUpdate();
    }

    if (IsDemoBattleRunning())
    {
        gDispCnt.showBg0 = 1;
        gDispCnt.showBg1 = 0;
        gDispCnt.showBg2 = 0;
        gDispCnt.showBg3 = 0;

        SetBgTilesetAddress((s32 *)&gBg0Cnt, 0xC000);
        SetBgTilemapAddress((s32 *)&gBg0Cnt, 0xF800);

        *(u16 *)&fillValue = 0x1111;
        dma = (volatile u32 *)0x040000D4;
        dma[0] = (u32)&fillValue;
        dma[1] = 0x0600C000;
        dma[2] = 0x81000010;
        dma[2];

        FillTilemapRect((s32 *)&gBg0TilemapBuffer, 0, 0, 0x20, 0x14, 0);
    }

    StopDemoBattle();
    SetHBlankHandler(0);
    SetVCountHandler(0);
    EndOtherTasks((s32 *)&gOpeningSkipTaskScript);
    ClearTaskUpdateFunction(gCurrentTask);
}

/* Last step after the opening is skipped: starts the title screen, then ends. */
void StartTitleScreenAfterOpeningSkip(void)
{
    StartTitleScreen();
    ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Raises a counter in the opening skip task so that background 1 is also cleared if the opening is
 * skipped during the CO scene.
 */
void EnableOpeningSkipBg1Clear(void)
{
    struct Task *task;

    task = FindTaskPointerByScript(&gOpeningSkipTaskScript);
    if (task != NULL)
        task->work.openingSkip.clearBg1Counter = task->work.openingSkip.clearBg1Counter + 1;
}

/*
 * Lowers the counter in the opening skip task that asks for background 1 to be cleared, at the end
 * of the CO scene.
 */
void DisableOpeningSkipBg1Clear(void)
{
    struct Task *task;

    task = FindTaskPointerByScript(&gOpeningSkipTaskScript);
    if (task != NULL)
        task->work.openingSkip.clearBg1Counter = task->work.openingSkip.clearBg1Counter - 1;
}

/* Stops all sound and starts the opening sequence from its first scene. */
void StartOpening_Opening(void)
{
    StopAllSound();
    gOpeningSceneIndex = 0;
    CreateTask(&gOpeningTaskScript, 2);
}

/* Returns true if the opening sequence task exists. */
bool8 IsOpeningRunning(void)
{
    return FindTaskByScript((s32)gOpeningTaskScript) != -1;
}
