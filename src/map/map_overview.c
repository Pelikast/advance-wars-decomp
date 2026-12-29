/*
 * Map overview: shows a small picture of the whole map over the battle map while the player
 * scrolls around, darkening the map behind it and then brightening it again.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "title.h"
#include "sound.h"

extern u8 gMapOverviewTask[];

#define VRAM_BASE_ADDRESS 0x06000000

/* A tileset block is 0x4000 bytes: its number is shifted by this amount to get its address. */
#define TILESET_BLOCK_SHIFT 14

/* Brightness the map is darkened to, also the first brightness when it brightens back. */
#define OVERVIEW_BRIGHTNESS 6

/* Last value of the darkening timer before the overview shows; the brightness is half of it. */
#define LAST_DARKEN_TIMER (2 * OVERVIEW_BRIGHTNESS - 1)

/* The darkening timer runs in steps of half a brightness level, as a signed 16-bit value. */
#define TIMER_TO_BRIGHTNESS(timer) ((s16)(((s32)((timer) << 16)) >> 17))

/* Set while the cursor is still between two cells. */
#define CURSOR_DRIFT_MASK 0x70007

/* Low bits of the scroll timer of the map, set while the map is still moving. */
#define MAP_SCROLL_MASK 0xF

/* Offset in cells from the top left visible cell to the middle of the screen. */
#define SCREEN_CENTER_X 7
#define SCREEN_CENTER_Y 5

/* Scroll position in pixels to the cell it starts at, with the scroll taken as a signed value. */
#define SCROLL_TO_CELL(scroll) (((s32)((scroll) << 16)) >> 20)

/*
 * Starts the overview task and hides background 0 while the map behind it darkens.
 */
void StartMapOverview(void)
{
    CreateTask(gMapOverviewTask, 0);
    gDispCnt.showBg0 = 0;
}

/*
 * Saves the map scroll position in the task, draws the map preview, and sets the layer priorities
 * and the darkening effect for the map behind it.
 */
void InitMapOverview(struct Task *task)
{
    u16 initialBrightness;
    u16 scrollX;

    RedrawMap();
    scrollX = gMap->scrollX;
    initialBrightness = 0;
    task->work.mapOverview.savedScroll.pos.axis.x = scrollX;
    task->work.mapOverview.savedScroll.pos.axis.y = gMap->scrollY;
    SetArmyColorsFromPlayers();
    ShowCurrentMapPreview((gBg0Cnt.tilesetBlock << TILESET_BLOCK_SHIFT) + VRAM_BASE_ADDRESS, 0, 0, 0, 9);
    ResetWindowRegisters();
    ResetBlendRegisters();

    gBg0Cnt.priority = 0;
    gBg1Cnt.priority = 2;
    gBg2Cnt.priority = 1;
    gBg3Cnt.priority = 3;

    ResetBlendRegisters();

    gBlendCnt.effect = 3;
    gBlendCnt.firstTargetBg1 = 1;
    gBlendCnt.firstTargetBg3 = 1;
    gBlendCnt.firstTargetSprites = 1;

    gBlendBrightness = initialBrightness;
}

/*
 * Darkens the map a little more each frame, the brightness being half of the timer. After the
 * last step, shows the overview and lets the script continue.
 */
void DarkenMapForOverview(struct Task *task)
{
    s16 *brightness = (s16 *)&gBlendBrightness;
    u16 timer;
    s32 signedTimer;

    timer = task->work.mapOverview.fadeTimer;
    signedTimer = (s32)((s16)timer);
    *brightness = TIMER_TO_BRIGHTNESS(timer);
    if (signedTimer > LAST_DARKEN_TIMER)
    {
        gDispCnt.showBg0 = 1;
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    task->work.mapOverview.fadeTimer = (u16)(timer + 1);
}

/*
 * Runs each frame while the overview is shown: lets the player scroll the map, and ends when A, B
 * or Start is pressed while the map and cursor are still.
 */
void UpdateMapOverview(void)
{
    UpdateCursorDriftOffset();
    ScrollMapWithHeldKeys();
    ScrollMapToCursor();
    if (!(gMap->scrollState & MAP_SCROLL_MASK) && !(gCursorPixelPosition.pos.both & CURSOR_DRIFT_MASK)
        && (gKeyState->pressed & (KEY_A | KEY_B | KEY_START)))
    {
        PlaySoundEffect(SOUND_CANCEL);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Erases the overview, stops its animation and sets the counter used to brighten the map again.
 */
void CloseMapOverview(struct Task *task)
{
    RedrawMap();
    ClearBg0TilemapBuffer();
    RequestBg0TilemapUpdate();
    StopCurrentMapPreview();
    task->work.mapOverview.fadeTimer = OVERVIEW_BRIGHTNESS;
}

/*
 * Removes the darkening of the map step by step each frame, then clears the blend settings and
 * lets the script continue.
 */
void BrightenMapAfterOverview(struct Task *task)
{
    u16 *brightness = &gBlendBrightness;
    u16 fade;

    if (fade)
    {
        fade = task->work.mapOverview.fadeTimer;
        *brightness = fade;
    }
    else
    {
        fade = task->work.mapOverview.fadeTimer;
        *brightness = fade;
    }
    if ((fade << 0x10) == 0)
    {
        ResetBlendRegisters();
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    task->work.mapOverview.fadeTimer = (u16)(fade - 1);
}

/*
 * Puts the cursor near the middle of the screen if the map was scrolled during the overview, then
 * gives back free control of the cursor.
 */
void FinishMapOverview(struct Task *task)
{
    s32 savedScroll = task->work.mapOverview.savedScroll.pos.both;

    if (savedScroll != *(s32 *)&gMap->scrollX)
    {
        gCursorPosition.value.cell.x = (s16)(SCROLL_TO_CELL(gMap->scrollX) + SCREEN_CENTER_X);
        gCursorPosition.value.cell.y = (s16)(SCROLL_TO_CELL(gMap->scrollY) + SCREEN_CENTER_Y);
    }
    ((s32 (*)(s32))LoadMapCharactersStub)(0);
    gMapInputState = 0;
}
