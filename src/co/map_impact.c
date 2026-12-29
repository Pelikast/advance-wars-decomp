/*
 * Map impact effect: the scroll shake and screen cropping when a meteor hits the map, the impact
 * sprite that follows the shake, and the tasks that start and end with it.
 */

#include "system.h"
#include "map.h"
#include "co.h"
#include "battle.h"
#include "editor.h"
#include "title.h"
#include "sound.h"

/* One command of a task script: an opcode, a small argument and a pointer argument. */
struct TaskScriptCommand
{
    s16 opcode;
    s16 dataImm;
    const void *dataPtr;
};

extern s8 gMapImpactShakeOffsets[];
extern struct TaskScriptCommand gMapImpactTaskScript[];
extern u8 gMeteorFlashTaskScript;

/* The shake table ends with a pair whose second offset is above this value. */
#define SHAKE_TABLE_SENTINEL   0x5A
#define MAP_CELL_SIZE_PIXELS   16
#define MAP_CELL_CENTER_PIXELS 8
#define FIXED_POINT_BITS       12

/* Sprite coordinates wrap at 512 in X and 256 in Y. */
#define SPRITE_X_WRAP 0x200
#define SPRITE_X_MASK 0x1FF
#define SPRITE_Y_WRAP 0x100
#define SPRITE_Y_MASK 0xFF

#define WINDOW_RIGHT_EDGE  (-0x10) /* 240 as an 8-bit window coordinate */
#define WINDOW_BOTTOM_EDGE (-0x60) /* 160 as an 8-bit window coordinate */

#define SOUND_METEOR_IMPACT 0xC5

/*
 * Updates the map impact task: counts down to the flash task, and every other frame applies the
 * next pair of shake offsets to the map scroll, crops the screen with window 0 and moves the
 * impact sprite.
 */
void UpdateMapImpactShake(struct Task *task)
{
    u32 countdown;
    s32 shakeX;
    s32 shakeY;
    s32 spriteX;
    s32 spriteY;
    struct MapData *map;

    countdown = task->work.mapImpact.flashCountdown - 1;
    task->work.mapImpact.flashCountdown = countdown;
    if ((countdown << 16) == 0) /* tests the low 16 bits */
    {
        CreateTask(&gMeteorFlashTaskScript, 0);
    }
    if (!(gFrameCounter & 1))
    {
        shakeX = gMapImpactShakeOffsets[task->work.mapImpact.shakeIndex * 2];
        shakeY = gMapImpactShakeOffsets[task->work.mapImpact.shakeIndex * 2 + 1];
        if (shakeY > SHAKE_TABLE_SENTINEL)
        {
            shakeY = 0;
            shakeX = 0;
            ClearTaskUpdateFunction(gCurrentTask);
        }
        else
        {
            task->work.mapImpact.shakeIndex += 1;
        }
        map = gMap;
        map->scrollX = task->work.mapImpact.baseScrollX + shakeX;
        map->scrollY = task->work.mapImpact.baseScrollY + shakeY;
        UpdateMapBackgroundScroll();
        ResetWindowRegisters();
        gDispCnt.window0Enabled = 1;
        gWindowInside.window0Bg0 = 1;
        gWindowInside.window0Bg1 = 1;
        gWindowInside.window0Bg2 = 1;
        gWindowInside.window0Bg3 = 1;
        gWindowInside.window0Sprites = 1;
        gWindowInside.window0Blend = 1;
        if (shakeX <= 0)
        {
            gWindow0Left = (shakeX < 0) ? (-shakeX) : (shakeX);
            gWindow0Right = SCREEN_WIDTH;
        }
        else
        {
            gWindow0Left = 0;
            gWindow0Right = WINDOW_RIGHT_EDGE - shakeX;
        }
        if (shakeY <= 0)
        {
            gWindow0Top = (shakeY < 0) ? (-shakeY) : (shakeY);
            gWindow0Bottom = SCREEN_HEIGHT;
        }
        else
        {
            gWindow0Top = 0;
            gWindow0Bottom = WINDOW_BOTTOM_EDGE - shakeY;
        }
        task->work.mapImpact.x = task->work.mapImpact.startX - (shakeX << FIXED_POINT_BITS);
        task->work.mapImpact.y = task->work.mapImpact.startY - (shakeY << FIXED_POINT_BITS);
    }
    gMeteorTargetX = spriteX = task->work.mapImpact.x >> FIXED_POINT_BITS;
    gMeteorTargetY = spriteY = task->work.mapImpact.y >> FIXED_POINT_BITS;
    DrawSprite(((u16)(spriteX + SPRITE_X_WRAP)) & SPRITE_X_MASK,
               ((u16)(spriteY + SPRITE_Y_WRAP)) & SPRITE_Y_MASK, (s32)&gMapImpactSprite, 0);
}

/* Ends the shadow and flash tasks of the map impact effect. */
void EndMapImpactSprites(void)
{
    EndTaskByScript(&gMeteorShadowTaskScript);
    EndTaskByScript(&gMeteorFlashTaskScript);
}

/*
 * Plays the impact sound, then starts the map impact and falling object effects centred on map
 * cell (x, y), with positions relative to the current scroll.
 */
void StartMapImpactEffect(s32 x, s32 y)
{
    PlaySoundEffect(SOUND_METEOR_IMPACT);
    InitMeteorFall(CreateTask(&gMapImpactTaskScript, 0),
                   x * MAP_CELL_SIZE_PIXELS + MAP_CELL_CENTER_PIXELS - (s16)gMap->scrollX,
                   y * MAP_CELL_SIZE_PIXELS + MAP_CELL_CENTER_PIXELS - (s16)gMap->scrollY);
}

/* Returns true while the map impact task is still running. */
u8 IsMapImpactEffectActive(void)
{
    return FindTaskByScript((s32)gMapImpactTaskScript) != -1;
}
