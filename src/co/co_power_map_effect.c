/*
 * CO Power effects drawn over the map: loading their graphics and palettes, and the task that
 * grows then animates the effect sprite on the targeted cell.
 */

#include "system.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "editor.h"
#include "ai.h"
#include "sound.h"

#define VRAM_TILE_BASE 0x06010000

#define CO_POWER_TILE_BYTES           32
#define CO_POWER_PALETTE_BYTES        32
#define CO_POWER_SPRITE_PALETTE_BASE  0x10
#define CO_POWER_GROWING_TILES_OFFSET 0x80

#define CO_POWER_SOUND_COUNT 3

#define CO_POWER_START_SCALE       4
#define CO_POWER_SCALE_BITS        2  /* 4 = 1 << 2 */
#define CO_POWER_FIXED_POINT_SHIFT 16 /* needed to match the scaled sprite transforms */
#define CO_POWER_SCALE_LEFT_SHIFT  (CO_POWER_FIXED_POINT_SHIFT + CO_POWER_SCALE_BITS)
#define CO_POWER_SCALE_RIGHT_SHIFT (CO_POWER_FIXED_POINT_SHIFT - CO_POWER_SCALE_BITS)
#define CO_POWER_GROWTH_TARGET     0x100
#define CO_POWER_GROWTH_RATE       4
#define CO_POWER_GROWTH_END_TIMER  0xF9U

#define CO_POWER_FRAME_TILE_STEP    0x10
#define CO_POWER_CELL_SIZE          16
#define CO_POWER_CELL_CENTER_OFFSET 8
#define CO_POWER_ON_SCREEN_MARGIN   0x40

/* GBA OAM attribute bits packed into the coordinates given to DrawSprite. */
#define CO_POWER_OAM_Y_MASK        0xFF
#define CO_POWER_OAM_AFFINE        0x100
#define CO_POWER_OAM_X_MASK        0x1FF
#define CO_POWER_OAM_AFFINE_SHIFT  9
#define CO_POWER_OAM_PALETTE_SHIFT 12

#define CO_POWER_ANIMATION_START 3

/* Offsets from the first animation frame at which the effect advances to its next tile. */
enum
{
    CO_POWER_TILE_CHANGE_1 = 0,
    CO_POWER_TILE_CHANGE_2 = 3,
    CO_POWER_TILE_CHANGE_3 = 6,
    CO_POWER_TILE_CHANGE_4 = 9,
    CO_POWER_TILE_CHANGE_5 = 11,
    CO_POWER_TILE_CHANGE_6 = 13,
    CO_POWER_TILE_CHANGE_7 = 15,
    CO_POWER_TILE_CHANGE_8 = 17
};

extern u8 *gCoPowerMapEffectTiles[];
extern u8 gCoPowerMapEffectPalettes[];
extern u8 gCoPowerGrowingEffectTiles[];
extern s32 gCoPowerEffectSoundIndex;
extern s16 gCoPowerEffectSounds[];
extern u8 gCoPowerMapEffectScript[];
extern u8 gCoPowerGrowingEffectSprite[];
extern u8 gCenteredSprite32x32[];

#define CO_POWER_GROWTH_SHIFT_LEFT  14 /* scaling by 4, needed to match */
#define CO_POWER_GROWTH_SHIFT_RIGHT 16

/* Loads the tiles and palette of a CO Power map effect, and the shared growing-effect tiles. */
void LoadCoPowerMapEffectGraphics(u8 effectIndex, u8 paletteIndex, u16 firstTile, u16 paletteSlot)
{
    gCoPowerEffectSoundIndex = 0;
    Decompress(gCoPowerMapEffectTiles[effectIndex], (firstTile * CO_POWER_TILE_BYTES) + VRAM_TILE_BASE);
    LoadPalette((u16 *)((paletteIndex * CO_POWER_PALETTE_BYTES) + gCoPowerMapEffectPalettes),
                (u16)((paletteSlot + CO_POWER_SPRITE_PALETTE_BASE) * CO_POWER_PALETTE_BYTES),
                CO_POWER_PALETTE_BYTES);
    Decompress(gCoPowerGrowingEffectTiles,
               ((firstTile + CO_POWER_GROWING_TILES_OFFSET) * CO_POWER_TILE_BYTES) + VRAM_TILE_BASE);
}

/*
 * Starts the CO Power effect on a map cell, playing in turn one of the three sounds of the active
 * CO with the given first tile and palette slot.
 */
void StartCoPowerMapEffect(u16 x, u16 y, u16 firstTile, u16 paletteSlot)
{
    s16 *sounds = gCoPowerEffectSounds;
    s32 soundIndex;
    struct Task *task;

    PlaySoundEffect(sounds[GetCoGraphicsId(gPlayers[gActivePlayer].co) * CO_POWER_SOUND_COUNT
                           + gCoPowerEffectSoundIndex]);
    soundIndex = gCoPowerEffectSoundIndex + 1;
    gCoPowerEffectSoundIndex = soundIndex;
    if (soundIndex >= CO_POWER_SOUND_COUNT)
    {
        gCoPowerEffectSoundIndex = 0;
    }
    task = CreateTask(gCoPowerMapEffectScript, 0);
    task->work.coPowerMapEffect.x = x;
    task->work.coPowerMapEffect.y = y;
    task->work.coPowerMapEffect.tileNumber = firstTile;
    task->work.coPowerMapEffect.palette = paletteSlot;
    task->work.coPowerMapEffect.timer = 0;
    task->work.coPowerMapEffect.unk26 = 0;
}

/* Returns 1 while a CO Power effect is running on the map, otherwise 0. */
u32 IsCoPowerMapEffectActive(void)
{
    return FindTaskByScript(gCoPowerMapEffectScript) != NO_TASK;
}

/*
 * Reserves a sprite scaling slot for the CO Power map effect, ending the task if none is free, and
 * sets its first scale.
 */
void InitCoPowerMapEffect(struct Task *task)
{
    s32 scale;
    s16 *timer;
    s16 slot;
    s32 cosScale;
    s32 sinScale;

    task->work.coPowerMapEffect.transformSlot = slot = AllocateSpriteTransformSlot();
    if (slot == -1)
    {
        EndTaskByPointer(task);
    }

    scale = CO_POWER_START_SCALE;
    timer = (s16 *)&task->work.coPowerMapEffect.timer;
    cosScale = (s16)(GetCos(0) * scale);
    /* Fixed-point scale of the effect sprite, needed to match. */
    sinScale = ((s32)(0 - (GetSin(0) << CO_POWER_SCALE_LEFT_SHIFT))) >> CO_POWER_FIXED_POINT_SHIFT;
    ((s32 (*)(s16, s32, s32, s16, s32))SetSpriteTransformMatrix)(
        task->work.coPowerMapEffect.transformSlot, cosScale, sinScale, GetSin(0) * CO_POWER_START_SCALE,
        (s32)((s16)(GetCos(0) * CO_POWER_START_SCALE)));
    *timer = 0;
}

/*
 * First part of the CO Power map effect: draws a 64x64 sprite on the cell that grows quickly to
 * full size, then releases the scaling slot.
 */
void GrowCoPowerMapEffect(struct Task *task)
{
    s32 sinScale;
    s32 negSinScale;
    s32 cosScale;
    s32 screenX;
    u32 timerValue;
    u32 timerStep;
    u32 screenY;

    timerValue = task->work.coPowerMapEffect.timer;
    timerStep = CO_POWER_GROWTH_TARGET - timerValue;
    if ((s32)timerStep < 0)
    {
        timerStep += 3;
    }
    task->work.coPowerMapEffect.timer =
        (u16)((((timerStep << CO_POWER_GROWTH_SHIFT_LEFT)) >> CO_POWER_GROWTH_SHIFT_RIGHT) + timerValue);
    cosScale = (s16)(((s32)((s32)(GetCos(0) << CO_POWER_FIXED_POINT_SHIFT) >> CO_POWER_SCALE_RIGHT_SHIFT))
                     / (s32)task->work.coPowerMapEffect.timer);
    negSinScale =
        (s16)(((s32)(0 - (((s32)(GetSin(0) << CO_POWER_FIXED_POINT_SHIFT)) >> CO_POWER_SCALE_RIGHT_SHIFT)))
              / (s32)task->work.coPowerMapEffect.timer);
    sinScale = (s16)(((s32)((s32)(GetSin(0) << CO_POWER_FIXED_POINT_SHIFT) >> CO_POWER_SCALE_RIGHT_SHIFT))
                     / (s32)task->work.coPowerMapEffect.timer);
    ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(
        task->work.coPowerMapEffect.transformSlot, cosScale, negSinScale, sinScale,
        (s32)((s16)(((s32)((s32)(GetCos(0) << CO_POWER_FIXED_POINT_SHIFT) >> CO_POWER_SCALE_RIGHT_SHIFT))
                    / (s32)task->work.coPowerMapEffect.timer)));
    if ((u32)task->work.coPowerMapEffect.timer > CO_POWER_GROWTH_END_TIMER)
    {
        task->work.coPowerMapEffect.timer = 0;
        FreeSpriteTransformSlot(task->work.coPowerMapEffect.transformSlot);
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    screenX = (task->work.coPowerMapEffect.x * CO_POWER_CELL_SIZE) - (s16)gMap->scrollX
              + CO_POWER_CELL_CENTER_OFFSET;
    screenY = (task->work.coPowerMapEffect.y * CO_POWER_CELL_SIZE) - (s16)gMap->scrollY
              + CO_POWER_CELL_CENTER_OFFSET;
    if ((u8)IsOnScreen(screenX, screenY, CO_POWER_ON_SCREEN_MARGIN) != 0)
    {
        DrawSprite((s16)((screenX & CO_POWER_OAM_X_MASK)
                         | ((u16)task->work.coPowerMapEffect.transformSlot << CO_POWER_OAM_AFFINE_SHIFT)),
                   (screenY & CO_POWER_OAM_Y_MASK) | CO_POWER_OAM_AFFINE, gCoPowerGrowingEffectSprite,
                   (u16)(task->work.coPowerMapEffect.tileNumber
                         + (task->work.coPowerMapEffect.palette << CO_POWER_OAM_PALETTE_SHIFT)));
    }
}

/*
 * Second part of the CO Power map effect: plays the frames of a 32x32 sprite on the cell, then
 * lets the script continue.
 */
void AnimateCoPowerMapEffect(struct Task *task)
{
    u32 timerOffset;
    u16 nextTile;
    u16 resetTimer;

    timerOffset = task->work.coPowerMapEffect.timer - CO_POWER_ANIMATION_START;
    switch (timerOffset)
    {
    case CO_POWER_TILE_CHANGE_1:
    case CO_POWER_TILE_CHANGE_2:
    case CO_POWER_TILE_CHANGE_3:
    case CO_POWER_TILE_CHANGE_4:
    case CO_POWER_TILE_CHANGE_5:
    case CO_POWER_TILE_CHANGE_6:
    case CO_POWER_TILE_CHANGE_7:
        task->work.coPowerMapEffect.tileNumber =
            (u16)(task->work.coPowerMapEffect.tileNumber + CO_POWER_FRAME_TILE_STEP);
        break;
    case CO_POWER_TILE_CHANGE_8:
        nextTile = task->work.coPowerMapEffect.tileNumber + CO_POWER_FRAME_TILE_STEP;
        resetTimer = 0;
        task->work.coPowerMapEffect.tileNumber = nextTile;
        task->work.coPowerMapEffect.timer = resetTimer;
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }

    if ((u8)IsOnScreen((task->work.coPowerMapEffect.x * CO_POWER_CELL_SIZE) - (s16)gMap->scrollX,
                       (task->work.coPowerMapEffect.y * CO_POWER_CELL_SIZE) - (s16)gMap->scrollY,
                       CO_POWER_ON_SCREEN_MARGIN)
        != 0)
    {
        DrawSprite((((task->work.coPowerMapEffect.x * CO_POWER_CELL_SIZE) - gMap->scrollX)
                    + CO_POWER_CELL_CENTER_OFFSET)
                       & CO_POWER_OAM_X_MASK,
                   (((task->work.coPowerMapEffect.y * CO_POWER_CELL_SIZE) - gMap->scrollY)
                    + CO_POWER_CELL_CENTER_OFFSET)
                       & CO_POWER_OAM_Y_MASK,
                   gCenteredSprite32x32,
                   (u16)(task->work.coPowerMapEffect.tileNumber
                         + (task->work.coPowerMapEffect.palette << CO_POWER_OAM_PALETTE_SHIFT)));
    }
    task->work.coPowerMapEffect.timer = (u16)(task->work.coPowerMapEffect.timer + 1);
}
