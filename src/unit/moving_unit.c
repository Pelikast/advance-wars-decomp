/*
 * Moving units: the animation of units travelling on the map, their graphics, sound and the
 * tasks that drive one step after another along a path.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "link.h"
#include "ai.h"
#include "sound.h"
#include "lib.h"

/* Number of moving unit entries that can be active at the same time. */
#define MAX_MOVING_UNITS 3

/* One map cell is 16 pixels wide and high. */
#define CELL_SIZE 16

/* Half the size of a unit sprite, used to keep it on screen. */
#define SPRITE_HALF_SIZE     8
#define SPRITE_DRAW_OFFSET_Y 5
#define OFFSCREEN_Y          0xF0

/* ScrollMapToFollow keeps the unit this far from the edges of the screen, in pixels. */
#define SCROLL_MARGIN 0x20
#define SCROLL_MAX_X  0xC0
#define SCROLL_MAX_Y  0x70
#define SCROLL_UNSET  0x2710

/* Weather 1 is snow. */
#define WEATHER_SNOW 1

/* State of a moving unit. */
enum
{
    MOVE_STATE_NONE = 0,        /* free entry */
    MOVE_STATE_IDLE = 1,        /* standing still */
    MOVE_STATE_MOVING = 2,      /* moving to the next cell */
    MOVE_STATE_WAITING = 3,     /* waiting for a timer */
    MOVE_STATE_WAIT_SCROLL = 4, /* waiting for the map scroll to reach the unit */
    MOVE_STATE_BUBBLE = 5       /* halted with a timed bubble */
};

/* Commands read from a move path. */
enum
{
    MOVE_CMD_HALT = -1,
    MOVE_CMD_UP = 0,
    MOVE_CMD_RIGHT = 1,
    MOVE_CMD_DOWN = 2,
    MOVE_CMD_LEFT = 3,
    MOVE_CMD_STOP = 4,
    MOVE_CMD_TURN_UP = 5,
    MOVE_CMD_TURN_RIGHT = 6,
    MOVE_CMD_TURN_DOWN = 7,
    MOVE_CMD_TURN_LEFT = 8,
    MOVE_CMD_WAIT = 9,
    MOVE_CMD_BUBBLE = 10
};

/* Special values of the stop sound of a unit type. */
#define MOVE_SOUND_NONE      0
#define MOVE_SOUND_WIND_DOWN 0x4000
#define MOVE_SOUND_STEPS     0x8000

/* Footstep sound numbers, by terrain. */
#define SOUND_STEP_GRASS    0x29
#define SOUND_STEP_WATER    0x2D
#define SOUND_STEP_SNOW     0x43
#define SOUND_STEP_WOOD     0x47
#define SOUND_STEP_MOUNTAIN 0x4B

/* Footsteps of a Mech use the sounds two higher than those of Infantry. */
#define MECH_FOOTSTEP_OFFSET 2

/* Pitch changes of the wind-down task. */
#define MOVE_SOUND_TRACK_BITS 1
#define PITCH_STEP            0x14
#define PITCH_DROP_MAX        0x27F
#define PITCH_NORMAL          0

/* Effect sprite left by a moving unit. */
#define MOVE_TRAIL_TILE     0xEC
#define MOVE_TRAIL_PALETTE  8
#define MOVE_TRAIL_Y_OFFSET 2
#define OAM_TILE_CLEAR      0xFFFFFC00
#define OAM_PALETTE_CLEAR   0xFFFF0FFF

#define UNIT_MOVE_GRAPHICS_SIZE sizeof(struct UnitMoveGraphics)

/* Attributes of a sprite, as exchanged with the sprite task functions. */
struct OamAttrs
{
    u32 attr01;
    u32 attr2;
};

/* Sprite attributes: natural word, then tile number, priority and palette of the sprite. */
struct SpriteTaskAttrs
{
    u32 attr01;
    u32 tile : 10;
    u32 priority : 2;
    u32 palette : 4;
    u32 rest : 16;
};

/* One sprite piece of a moving unit, as passed to its tile callback. */
struct SpritePiece
{
    u16 attr0;
    u16 attr1;
    u16 attr2;
};

/* An army has 64 places of 12 bytes; dividing a unit address by this size gives its owner. */
struct OwnerSlot
{
    u8 filler[768];
};

extern u8 gMoveDirectionOffsets[];
extern u8 gMoveSoundWindDownTask[];
extern s32 gMoveTrailAnimationSet;
extern s32 gMoveTrailScript;
extern void (*gMovingUnitStateFunctions[])(void);
extern struct MovingUnit gMovingUnits[];
extern struct UnitMoveGraphics gUnitMoveGraphics[];
extern u8 gUnitMoveSoundScript;
extern u16 gMovingUnitPalettes[];
extern u8 gMovingUnitEffectTiles[];

#define TILE_BYTES              32         /* bytes of one 4bpp 8x8 tile */
#define FRAME_TILE_COUNT        9          /* tiles in one frame of a unit sprite */
#define FRAME_TILES_SIZE        0x120      /* bytes of the tiles shown for one frame */
#define MOVE_GRAPHICS_SIZE      0xA20      /* decompressed graphics of one moving unit: 9 frames */
#define MOVE_TILES_VRAM         0x06011D80 /* static moving unit tiles in video memory */
#define MOVE_TILES_SIZE         0x600
#define FRAME_TILES_VRAM        0x06010000 /* where the frame being shown is copied */
#define TILE_INDEX_MASK         0x3FF
#define OAM_TILE_KEEP           0xFC00
#define SOUND_ARRIVE_BUBBLE     0x7D
#define BUBBLE_ACTION_RULE      0xB
#define LINK_TURN_STATE         0x10
#define VIEW_FLAGS_SHOW_ALL     2
#define MOVE_TRAIL_ANIMATION    0xFF
#define MOVE_UNIT_TASK_PRIORITY 2

#define UNIT_FLAGS_MOVING_CLEARED 0xF9 /* clears the hidden and carried flags of a unit */
#define MOVE_UNIT_TASK            0xFF
#define MOVE_UNIT_FIRST_TILE      0x21D /* tile number of the moving unit tiles in video memory */
#define MOVE_UNIT_INITIAL_UNK18   0x100
#define MOVE_UNIT_OFFSET_X        0x10 /* pixels in one cell, as a shift */
#define MOVE_UNIT_OFFSET_Y        0x20

/*
 * Takes a free moving unit entry, sets it in cell x, y with unit type unitType and starts the
 * task that briefly plays its movement sound; used by the map editor.
 */
void PlayUnitMoveSoundAt(s32 x, s32 y, s32 unitType)
{
    s32 i;
    struct MovingUnit *scan;
    u8 *entry;

    i = 0;
    if (gMovingUnits[0].state != 0)
    {
        scan = &gMovingUnits[0];
        do
        {
            scan++;
            i++;
            if (i > MAX_MOVING_UNITS - 1)
                break;
        } while (scan->state != 0);
    }

    if (i != MAX_MOVING_UNITS)
    {
        entry = (u8 *)((i << 5) + (s32)gMovingUnits);
        ((struct MovingUnit *)entry)->x = (s16)(x * CELL_SIZE);
        ((struct MovingUnit *)entry)->y = (s16)(y * CELL_SIZE);
        ((struct MovingUnit *)entry)->state = MOVE_STATE_MOVING;
        ((struct MovingUnit *)entry)->unitType = unitType;
        ((struct Task *)CreateTask(&gUnitMoveSoundScript, 0))->work.unitMoveSound.movingUnitIndex = (s16)i;
    }
}

/* Script step that starts the movement sound of the moving unit entry of task. */
void StartUnitMoveSoundFromTask(struct Task *task)
{
    StartUnitMoveSound(&gMovingUnits[task->work.unitMoveSound.movingUnitIndex]);
}

/* Script step that frees the moving unit entry of task and ends its movement sound. */
void StopUnitMoveSoundFromTask(struct Task *task)
{
    gMovingUnits[task->work.unitMoveSound.movingUnitIndex].state = 0;
    StopUnitMoveSound(&gMovingUnits[task->work.unitMoveSound.movingUnitIndex]);
}

/*
 * Scrolls the map, within its limits, so that the map pixel position x, y stays away from the
 * screen edges.
 */
void ScrollMapToFollow(s16 x, s16 y)
{
    u16 yU16;
    u16 scrollY;
    u16 scrollX;
    s16 posX;
    s32 distanceX;
    s16 posY;
    s32 distanceY;

    yU16 = y;
    scrollY = SCROLL_UNSET;
    scrollX = SCROLL_UNSET;

    posX = x;
    distanceX = posX - *(s16 *)&gMap->scrollX;
    if (distanceX < SCROLL_MARGIN)
        scrollX = posX - SCROLL_MARGIN;
    if (distanceX > SCROLL_MAX_X)
        scrollX = posX - SCROLL_MAX_X;

    posY = (s16)yU16;
    distanceY = posY - *(s16 *)&gMap->scrollY;
    if (distanceY < SCROLL_MARGIN)
        scrollY = posY - SCROLL_MARGIN;
    if (distanceY > SCROLL_MAX_Y)
        scrollY = posY - SCROLL_MAX_Y;

    if ((s16)scrollX == SCROLL_UNSET)
    {
        if ((s16)scrollY == (s16)scrollX)
            return;
        scrollX = gMap->scrollX;
    }
    else if ((s16)scrollX < 0)
    {
        scrollX = 0;
    }
    else
    {
        s32 maxX = (gMap->width - SCREEN_WIDTH / CELL_SIZE) * CELL_SIZE;

        if ((s16)scrollX > maxX)
            scrollX = maxX;
    }

    if ((s16)scrollY == SCROLL_UNSET)
        scrollY = gMap->scrollY;
    else if ((s16)scrollY < 0)
        scrollY = 0;
    else
    {
        s32 maxY = (gMap->height - SCREEN_HEIGHT / CELL_SIZE) * CELL_SIZE;

        if ((s16)scrollY > maxY)
            scrollY = maxY;
    }

    gMap->scrollX = scrollX;
    gMap->scrollY = scrollY;
    UpdateMapBackgroundScroll();
}

/*
 * Places the sprite of moving unit task taskId on screen, hides it when out of view, and makes
 * the map scroll follow it when allowed.
 */
void UpdateMovingUnitSpritePosition(u16 taskId)
{
    u16 sel;
    struct MovingUnit *movingUnit;
    s32 unitY;
    s16 unitX;
    s32 screenX;

    sel = taskId;
    movingUnit = gTasks[(s16)taskId].data;
    unitY = movingUnit->y;
    if (((u32)((unitY - *(s16 *)&gMap->scrollY) + SPRITE_HALF_SIZE) > SCREEN_HEIGHT + SPRITE_HALF_SIZE)
        || ((unitX = movingUnit->x), (screenX = unitX - *(s16 *)&gMap->scrollX),
            (screenX < -SPRITE_HALF_SIZE))
        || (screenX > SCREEN_WIDTH))
    {
        SetSpriteTaskPosition((s16)sel, 0, OFFSCREEN_Y);
        return;
    }
    if ((movingUnit->state == MOVE_STATE_MOVING) && ((gGameState.linkPlay == 0) || (gTurnState != 0x10)))
        ScrollMapToFollow(unitX, (u16)unitY);
    SetSpriteTaskPosition((s16)sel, (s16)((*(u16 *)&movingUnit->x - gMap->scrollX) + SPRITE_HALF_SIZE),
                          (s16)((*(u16 *)&movingUnit->y - gMap->scrollY) + SPRITE_DRAW_OFFSET_Y));
}

/*
 * Returns the sprite palette of a moving unit being created: 4 if index is even, 15 if it is odd.
 */
s16 GetMovingUnitPalette(s16 index)
{
    return gMovingUnitPalettes[index & 1];
}

/* Returns the speed in pixels at which unit type unitType moves on the map. */
s16 GetUnitMoveAnimationSpeed(u16 unitType)
{
    if (gGameState.animationOption == 1)
        return gUnitMoveGraphics[unitType].speed;
    return (u16)gUnitMoveGraphics[unitType].speed << 1;
}

/* Returns the graphics pointer of a moving unit, chosen by its unit type and CO army. */
s32 GetMovingUnitGraphics(struct MovingUnit *movingUnit)
{
    u8 *graphicsBase = (u8 *)gUnitMoveGraphics;
    u32 offset;

    offset = ((u32)(u8)GetPlayerCoArmy(movingUnit->owner + 1) << 2)
             + movingUnit->unitType * UNIT_MOVE_GRAPHICS_SIZE;
    return *(u32 *)(graphicsBase + offset);
}

/* Returns the animation set used when unit type unitType moves on the map. */
u32 GetUnitMoveAnimationSet(u16 unitType)
{
    return (u32)gUnitMoveGraphics[unitType].animationSet;
}

/* Task step that keeps an effect sprite left by a moving unit at its place on the map. */
void UpdateMoveTrailPosition(void)
{
    SetSpriteTaskPosition(gCurrentTask, gTasks[gCurrentTask].work.moveTrail.x - gMap->scrollX,
                          gTasks[gCurrentTask].work.moveTrail.y - gMap->scrollY - MOVE_TRAIL_Y_OFFSET);
}

/*
 * Creates, if on screen, an effect sprite at map pixel position x, y for a moving unit, using
 * animation direction.
 */
void CreateMoveTrail(s16 x, s16 y, u16 direction)
{
    s16 id;
    struct OamAttrs oam;
    struct OamAttrs attrs;

    if (x - *(s16 *)&gMap->scrollX >= 0 && x - *(s16 *)&gMap->scrollX < SCREEN_WIDTH
        && y - *(s16 *)&gMap->scrollY >= 0 && y - *(s16 *)&gMap->scrollY < SCREEN_HEIGHT)
    {
        id = CreateSpriteTaskFromSet(&gMoveTrailScript, 0xFF, &gMoveTrailAnimationSet, direction, 2);
        gTasks[id].work.moveTrail.x = x;
        gTasks[id].work.moveTrail.y = y;
        SetSpriteTaskPosition(id, x - *(s16 *)&gMap->scrollX, y - *(s16 *)&gMap->scrollY);
        GetSpriteTaskAttributes((s32 *)&oam, id);
        attrs = oam;
        attrs.attr2 = (((attrs.attr2 & OAM_TILE_CLEAR) | MOVE_TRAIL_TILE) & OAM_PALETTE_CLEAR)
                      | (MOVE_TRAIL_PALETTE << 12);
        ((void (*)(s16, struct OamAttrs))SetSpriteTaskAttributes)(id, attrs);
    }
}

/* Returns 1 if the cell under movingUnit has terrain type river. */
u8 IsMovingUnitOnRiver(struct MovingUnit *movingUnit)
{
    u16 row;

    row = gMap->rowOffsets[(movingUnit->y + SPRITE_HALF_SIZE) / CELL_SIZE];
    if (TERRAIN_TYPE(gMap->terrain[row + (movingUnit->x + SPRITE_HALF_SIZE) / CELL_SIZE]) == TERRAIN_RIVER)
        return 1;
    return 0;
}

/* Returns 1 if the current weather is snow. */
s32 IsSnowing(void)
{
    if (gGameState.weather == WEATHER_SNOW)
        return 1;
    return 0;
}

/*
 * Returns the number of the step sound for movingUnit, according to the terrain under it and to
 * snow.
 */
s32 GetFootstepSound(struct MovingUnit *movingUnit)
{
    u16 row;
    u32 terrain;

    if (IsMovingUnitOnRiver(movingUnit))
        return SOUND_STEP_WATER;
    /* The moving unit is passed although IsSnowing ignores it; needed to match. */
    if (((u8 (*)(void *))IsSnowing)(movingUnit))
        return SOUND_STEP_SNOW;

    row = gMap->rowOffsets[(movingUnit->y + SPRITE_HALF_SIZE) / CELL_SIZE];
    terrain = TERRAIN_TYPE(gMap->terrain[row + (movingUnit->x + SPRITE_HALF_SIZE) / CELL_SIZE]);

    switch (terrain)
    {
    case TERRAIN_MOUNTAIN:
        return SOUND_STEP_MOUNTAIN;
    case TERRAIN_WOOD:
    case TERRAIN_SHOAL:
        return SOUND_STEP_WOOD;
    case TERRAIN_PLAIN:
    case TERRAIN_ROAD:
    case TERRAIN_CITY:
    case TERRAIN_HQ:
    case TERRAIN_AIRPORT:
    case TERRAIN_PORT:
    case TERRAIN_BRIDGE:
    case TERRAIN_BASE:
        return SOUND_STEP_GRASS;
    case TERRAIN_RIVER:
    case TERRAIN_SEA:
    case 9:
    case TERRAIN_REEF:
        return SOUND_STEP_WATER;
    }
    return 0;
}

/* Quickly fades out the music player of a unit's movement sound. */
void FadeOutMoveSound(struct MusicPlayer *player)
{
    m4aMPlayFadeOut((s32)player, 1);
}

/*
 * First step of the wind-down task: starts fading out the two music players used for unit
 * movement sounds and clears the pitch drop counter.
 */
void StartMoveSoundWindDown(struct Task *task)
{
    FadeOutMoveSound(&gMusicPlayerSe3);
    FadeOutMoveSound(&gMusicPlayerSe4);
    task->work.moveSoundWindDown.pitch = 0;
}

/*
 * Repeated step of the wind-down task: lowers the pitch of the two movement sound players by
 * 0x14 more each time, and clears the update function once the drop has reached 0x280.
 */
void LowerMoveSoundPitch(struct Task *task)
{
    s32 pitch;

    if (task->work.moveSoundWindDown.pitch > PITCH_DROP_MAX)
        task->updateFunction = 0;
    pitch = (u16)task->work.moveSoundWindDown.pitch + PITCH_STEP;
    task->work.moveSoundWindDown.pitch = pitch;
    MPlayPitchControl(&gMusicPlayerSe3, MOVE_SOUND_TRACK_BITS, (s16)(0 - pitch));
    MPlayPitchControl(&gMusicPlayerSe4, MOVE_SOUND_TRACK_BITS,
                      (s16)(0 - (u16)task->work.moveSoundWindDown.pitch));
}

/* Sets the pitch of the two movement sound players back to normal. */
void ResetMoveSoundPitch(void)
{
    MPlayPitchControl(&gMusicPlayerSe3, MOVE_SOUND_TRACK_BITS, PITCH_NORMAL);
    MPlayPitchControl(&gMusicPlayerSe4, MOVE_SOUND_TRACK_BITS, PITCH_NORMAL);
}

/*
 * Plays the movement sound of movingUnit: for Infantry and Mech a footstep chosen by terrain
 * (alternating between two sounds, with other sounds for Mech), otherwise the sound given by its
 * movement graphics.
 */
void PlayUnitMoveSound(struct MovingUnit *movingUnit)
{
    s32 alternateOffset;
    s32 mechOffset;
    u8 *graphicsBase;
    u32 unitType;
    struct UnitMoveGraphics *graphics;
    u16 sound;

    alternateOffset = 0;
    mechOffset = 0;
    graphicsBase = (u8 *)gUnitMoveGraphics;
    unitType = movingUnit->unitType;
    graphics = (struct UnitMoveGraphics *)(graphicsBase + unitType * UNIT_MOVE_GRAPHICS_SIZE);
    if (graphics->stopSound == MOVE_SOUND_STEPS)
        alternateOffset = 1 & movingUnit->stepCount;
    switch (unitType)
    {
    case UNIT_MECH:
        mechOffset = MECH_FOOTSTEP_OFFSET;
        /* Fall through */
    case UNIT_INFANTRY:
        if (graphics->moveSound != 0)
        {
            sound = GetFootstepSound(movingUnit);
            if (sound != 0)
                StartSoundEffect((s16)(sound + alternateOffset + mechOffset));
        }
        break;
    default:
        if (graphics->moveSound != 0)
            StartSoundEffect((s16)graphics->moveSound);
        break;
    }
}

/*
 * Plays the movement sound of movingUnit as it sets off, first ending any wind-down of an earlier
 * movement sound unless its type uses repeated step sounds.
 */
void StartUnitMoveSound(struct MovingUnit *movingUnit)
{
    u8 *graphicsBase = (u8 *)gUnitMoveGraphics;

    if (((struct UnitMoveGraphics *)(graphicsBase + movingUnit->unitType * UNIT_MOVE_GRAPHICS_SIZE))
            ->stopSound
        != MOVE_SOUND_STEPS)
    {
        EndTaskByScript((s32)gMoveSoundWindDownTask);
        PlayUnitMoveSound(movingUnit);
        return;
    }
    PlayUnitMoveSound(movingUnit);
}

/*
 * Ends the movement sound of movingUnit according to its type: nothing for step sounds, the
 * wind-down task (fade and pitch drop), or a special stop sound.
 */
void StopUnitMoveSound(struct MovingUnit *movingUnit)
{
    switch (gUnitMoveGraphics[movingUnit->unitType].stopSound)
    {
    case MOVE_SOUND_STEPS:
        return;
    case MOVE_SOUND_WIND_DOWN:
        ((struct Task *)CreateTask(&gMoveSoundWindDownTask, 0))->data =
            gUnitMoveGraphics[movingUnit->unitType].windDownData;
        return;
    default:
        StartSoundEffect(gUnitMoveGraphics[movingUnit->unitType].stopSound);
        /* Fall through */
    case MOVE_SOUND_NONE:
        return;
    }
}

/*
 * Plays the sound of movingUnit coming to a halt: a last step for types with step sounds, the
 * wind-down task, or a special stop sound.
 */
void PlayUnitArrivalSound(struct MovingUnit *movingUnit)
{
    switch (gUnitMoveGraphics[movingUnit->unitType].stopSound)
    {
    case MOVE_SOUND_STEPS:
        PlayUnitMoveSound(movingUnit);
        return;
    case MOVE_SOUND_WIND_DOWN:
        ((struct Task *)CreateTask(&gMoveSoundWindDownTask, 0))->data =
            gUnitMoveGraphics[movingUnit->unitType].windDownData;
        return;
    default:
        StartSoundEffect(gUnitMoveGraphics[movingUnit->unitType].stopSound);
        /* Fall through */
    case MOVE_SOUND_NONE:
        return;
    }
}

/* Plays a step sound for movingUnit as it starts towards a new cell, only for step sound types. */
void PlayUnitStepSound(struct MovingUnit *movingUnit)
{
    u8 *graphicsBase = (u8 *)gUnitMoveGraphics;

    if (((struct UnitMoveGraphics *)(graphicsBase + movingUnit->unitType * UNIT_MOVE_GRAPHICS_SIZE))
            ->stopSound
        == MOVE_SOUND_STEPS)
        PlayUnitMoveSound(movingUnit);
}

/*
 * Reads the next command of the current moving unit's path: 0-3 move one cell, 4 halt and stay,
 * 5-8 only turn, 9 wait for a given time, 10 halt with a bubble (probably an ambush by a hidden
 * unit), -1 halt and remove the moving unit.
 */
void ReadNextMoveCommand(void)
{
    struct MovingUnit *movingUnit;
    s8 *pathEntry;
    s16 cmd;

    movingUnit = gTasks[gCurrentTask].data;

    for (;;)
    {
        pathEntry = movingUnit->path;
        cmd = *pathEntry;
        movingUnit->path = pathEntry + 1;

        switch (cmd)
        {
        case MOVE_CMD_WAIT:
            movingUnit->progress = *movingUnit->path++;
            movingUnit->state = MOVE_STATE_WAITING;
            return;

        case MOVE_CMD_BUBBLE:
            ApplyActionRule(BUBBLE_ACTION_RULE);
            PlayUnitArrivalSound(gTasks[gCurrentTask].data);
            movingUnit->state = MOVE_STATE_BUBBLE;
            ShowTimedMapBubble((u8)((s16)(u16)movingUnit->x >> 4), (u8)((s16)(u16)movingUnit->y >> 4));
            PlaySoundEffect(SOUND_ARRIVE_BUBBLE);

            if (gGameState.linkPlay == 0)
                return;
            if (gTurnState == LINK_TURN_STATE)
                return;
            if ((u8)IsLinkMoveStored() != 0)
                return;

            SendLinkUnitAction(2, (u8)(movingUnit->unit - gUnits), 0, 0);
            return;

        case MOVE_CMD_STOP:
            HaltMovingUnit(gCurrentTask);
            return;

        case MOVE_CMD_HALT:
            PlayUnitArrivalSound(gTasks[gCurrentTask].data);
            RemoveMovingUnit(gCurrentTask);
            return;

        case MOVE_CMD_UP:
        case MOVE_CMD_RIGHT:
        case MOVE_CMD_DOWN:
        case MOVE_CMD_LEFT:
            PlayUnitStepSound(movingUnit);
            movingUnit->stepCount++;

            if ((gPlayers[gActivePlayer].viewFlags & VIEW_FLAGS_SHOW_ALL) != 0
                || gMap->drawnVision[gMap->rowOffsets[(movingUnit->y + SPRITE_HALF_SIZE) / CELL_SIZE]
                                     + (movingUnit->x + SPRITE_HALF_SIZE) / CELL_SIZE]
                       != 0)
            {
                ((void (*)(s16, s16, s16))CreateMoveTrail)(movingUnit->x, movingUnit->y, cmd);
            }

            if (cmd != movingUnit->direction)
            {
                GetUnitMoveAnimationSet(movingUnit->unitType);
                SetSpriteTaskAnimation(gCurrentTask, (u16)cmd);
                movingUnit->direction = (s8)cmd;
                movingUnit->state = MOVE_STATE_MOVING;
            }
            return;

        case MOVE_CMD_TURN_UP:
        case MOVE_CMD_TURN_RIGHT:
        case MOVE_CMD_TURN_DOWN:
        case MOVE_CMD_TURN_LEFT:
            cmd = cmd - 5;
            if (cmd != movingUnit->direction)
            {
                GetUnitMoveAnimationSet(movingUnit->unitType);
                SetSpriteTaskAnimation(gCurrentTask, (u16)cmd);
                movingUnit->direction = (s8)cmd;
            }
            break;
        }
    }
}

/*
 * Moving unit state 5: waits until the timed bubble has gone, then goes to state 3 so that the
 * path continues.
 */
void WaitForMovingUnitBubble(void)
{
    struct MovingUnit *movingUnit = gTasks[gCurrentTask].data;

    if (IsTimedMapBubbleActive() == 0)
        movingUnit->state = MOVE_STATE_WAITING;
}

/* Moving unit state 4: waits until the map scroll task has ended, then goes to state 2 (moving). */
void WaitForMapScrollBeforeMove(void)
{
    struct MovingUnit *movingUnit = gTasks[gCurrentTask].data;

    if (FindTaskByScript(&gMapScrollTask) == -1)
        movingUnit->state = MOVE_STATE_MOVING;
}

/*
 * Moving unit state 3: takes one off the wait counter; the next path command is read when it
 * reaches 0.
 */
void CountDownMovingUnitWait(void)
{
    ((struct MovingUnit *)gTasks[gCurrentTask].data)->progress--;
}

/* Moving unit state 0 (free entry): does nothing. */
void nullsub_8036240(void)
{
}

/* Moving unit state 1 (standing still): does nothing. */
void nullsub_8036244(void)
{
}

/*
 * Moving unit state 2: moves the unit by its speed in pixels in its current direction, and stops
 * it exactly on the next cell after 16 pixels.
 */
void AdvanceMovingUnit(void)
{
    s16 offsets[8];
    struct MovingUnit *movingUnit;

    CopyMemory_StringMemory((u8 *)offsets, gMoveDirectionOffsets, 0x10);
    movingUnit = gTasks[gCurrentTask].data;
    movingUnit->progress += movingUnit->speed;
    movingUnit->x += movingUnit->speed * offsets[movingUnit->direction * 2];
    movingUnit->y += movingUnit->speed * offsets[movingUnit->direction * 2 + 1];
    if (movingUnit->progress > CELL_SIZE - 1)
    {
        movingUnit->progress -= CELL_SIZE;
        movingUnit->x -= movingUnit->progress * offsets[movingUnit->direction * 2];
        movingUnit->y -= movingUnit->progress * offsets[movingUnit->direction * 2 + 1];
        movingUnit->progress = 0;
    }
}

/*
 * Main update of a moving unit task: reads the next path command when needed, runs its current
 * state, places the sprite, and sets or clears a sprite attribute depending on whether the unit
 * can be seen by the viewing side.
 */
void UpdateMovingUnit(void)
{
    struct MovingUnit *movingUnit;

    movingUnit = gTasks[gCurrentTask].data;
    if (movingUnit->state != 0)
    {
        if ((u8)(movingUnit->state - 2) <= 1 && movingUnit->progress == 0)
            ReadNextMoveCommand();
        gMovingUnitStateFunctions[movingUnit->state]();
    }

    ((void (*)(s16))UpdateMovingUnitSpritePosition)(gCurrentTask);

    if ((gPlayers[gActivePlayer].viewFlags & VIEW_FLAGS_SHOW_ALL) != 0
        || gMap->drawnVision[gMap->rowOffsets[(movingUnit->y + SPRITE_HALF_SIZE) / CELL_SIZE]
                             + (movingUnit->x + SPRITE_HALF_SIZE) / CELL_SIZE]
               != 0)
    {
        if (IsUnitDetectedAt(movingUnit->unit, (movingUnit->x + SPRITE_HALF_SIZE) / CELL_SIZE,
                             (movingUnit->y + SPRITE_HALF_SIZE) / CELL_SIZE)
            != 0)
            goto zero;
    }
    SetSpriteTaskHidden(gCurrentTask, 1);
    return;
zero:
    SetSpriteTaskHidden(gCurrentTask, 0);
}

/* Reserves the decompressed graphics of a moving unit: 9 frames of 9 tiles. */
void AllocateMovingUnitGraphics(struct MovingUnit *movingUnit)
{
    movingUnit->graphics = AllocateMemory(MOVE_GRAPHICS_SIZE);
}

/* Frees the graphics buffer of the current moving unit task. */
void FreeMovingUnitGraphics(void)
{
    FreeMemory((s32)((struct MovingUnit *)gTasks[gCurrentTask].data)->graphics);
}

/*
 * Marks the three moving unit entries as free and copies 0x600 bytes of sprite tiles to video
 * memory at 0x06011D80.
 */
void InitMovingUnits(void)
{
    u16 i;

    i = 0;
    do
    {
        gMovingUnits[i].state = 0;
        i++;
    } while (i <= MAX_MOVING_UNITS - 1);
    QueueCopy(gMovingUnitEffectTiles, (void *)MOVE_TILES_VRAM, MOVE_TILES_SIZE);
}

/*
 * Sprite callback of moving unit task id: redirects the sprite piece oam to the unit's own 9 tiles
 * in video memory, and copies the current animation frame there when handling the frame's first
 * tile.
 */
void LoadMovingUnitFrameTiles(s16 id, struct SpritePiece *oam)
{
    struct SpriteTaskAttrs base = ((struct SpriteTaskAttrs (*)(s16))GetSpriteTaskAttributes)(id);
    u16 tileOffset = (oam->attr2 - base.tile) & TILE_INDEX_MASK;
    u16 tileInFrame = tileOffset % FRAME_TILE_COUNT;

    oam->attr2 = (oam->attr2 & OAM_TILE_KEEP) + tileInFrame + base.tile;
    if (tileInFrame == 0)
    {
        struct MovingUnit *movingUnit = gTasks[id].data;

        QueueCopy(movingUnit->graphics + tileOffset * TILE_BYTES,
                  (void *)(base.tile * TILE_BYTES + FRAME_TILES_VRAM), FRAME_TILES_SIZE);
    }
}

/*
 * Creates a moving unit sprite for map unit unit, sets two flags on the unit (probably hiding it
 * on the map) and links the two; returns the task number, or 0 on failure.
 */
s16 CreateMovingUnitFromUnit(struct Unit *unit)
{
    s32 taskNumber;
    u16 taskId;

    unit->flags |= 6;
    taskNumber = CreateMovingUnit(unit->x, unit->y,
                                  (u16)((struct OwnerSlot *)unit - (struct OwnerSlot *)gUnits), unit->type);
    taskId = taskNumber;
    if ((s16)taskNumber == -1)
        return 0;
    ((struct MovingUnit *)gTasks[(s16)taskId].data)->unit = unit;
    return (s16)taskId;
}

/*
 * Creates a moving unit sprite at map cell (x, y) for owner (from 0) and unit type unitType; loads
 * its army palette into the sprite palette number given by GetMovingUnitPalette, sets its tile callback
 * and unpacks its graphics; returns the task number or -1.
 */
s16 CreateMovingUnit(u16 x, u16 y, u16 owner, u16 unitType)
{
    struct SpriteTaskAttrs attrs;
    struct MovingUnit *movingUnit;
    s16 movingUnitIndex;
    s16 taskId;

    movingUnitIndex = FindFreeMovingUnit();
    if (movingUnitIndex == -1)
        return -1;
    taskId = CreateSpriteTaskFromSet(&gMovingUnitTask, 0xFF, GetUnitMoveAnimationSet(unitType), 0, 2);
    if (taskId == -1)
        return -1;
    gTasks[taskId].data = &gMovingUnits[movingUnitIndex];
    movingUnit = &gMovingUnits[movingUnitIndex];
    AllocateMovingUnitGraphics(movingUnit);
    movingUnit->unit = 0;
    movingUnit->state = MOVE_STATE_IDLE;
    movingUnit->x = x << 4;
    movingUnit->y = y << 4;
    if (owner == 0 || owner == 2)
        movingUnit->direction = 1;
    else
        movingUnit->direction = 0;
    movingUnit->stepCount = movingUnit->progress = 0;
    movingUnit->speed = GetUnitMoveAnimationSpeed(movingUnit->unitType);
    movingUnit->unitType = unitType;
    movingUnit->owner = owner;
    movingUnit->index = movingUnitIndex;
    movingUnit->unk18 = 0x100;
    SetSpriteTaskAnimation(taskId, movingUnit->direction);
    SetSpriteTaskCallback(taskId, (s32)((u8 *)LoadMovingUnitFrameTiles + 1));
    attrs = ((struct SpriteTaskAttrs (*)(s16))GetSpriteTaskAttributes)(taskId);
    attrs.tile = movingUnit->index * 9 + 0x21D;
    attrs.palette = GetMovingUnitPalette(movingUnitIndex);
    ((void (*)(s16, struct SpriteTaskAttrs))SetSpriteTaskAttributes)(taskId, attrs);
    LoadPalette((s32)((u8 *)&gArmyPalettes + ((gPlayers[movingUnit->owner + 1].army - 1) << 5)),
                (attrs.palette + 0x10) << 5, 0x20);
    ((void (*)(s16))UpdateMovingUnitSpritePosition)(taskId);
    Decompress((u8 *)GetMovingUnitGraphics(movingUnit), (s32)movingUnit->graphics);
    return taskId;
}

/* Finds the first moving unit task and, if there is one, sets it off along path. */
void StartFirstMovingUnitOnPath(s32 path)
{
    s32 raw;
    s16 taskId;

    raw = (s32)(FindTaskByScript((s32)&gMovingUnitTask) << 0x18);
    raw = raw >> 8;
    taskId = (s16)(((u32)raw) >> 0x10);
    if ((raw >> 0x10) != -1)
        StartMovingUnitOnPath(taskId, path);
}

/*
 * Sets moving unit task taskId off along path, scrolling the map to its cell first except in turn
 * state 0x10 of a link game, and starts its movement sound.
 */
void StartMovingUnitOnPath(s16 taskId, s32 path)
{
    struct MovingUnit *movingUnit;
    s32 x;
    s32 y;

    movingUnit = gTasks[taskId].data;
    movingUnit->path = (s8 *)path;
    movingUnit->state = MOVE_STATE_WAIT_SCROLL;

    if (gGameState.linkPlay == 0 || gTurnState != 0x10)
    {
        x = movingUnit->x;
        if (x < 0)
            x += 15;
        x >>= 4;
        y = movingUnit->y;
        if (y < 0)
            y += 15;
        y >>= 4;
        ((s32 (*)(s32, s32))ScrollMapToCell)(x, y);
    }

    gIsUnitMoving = 1;
    StartUnitMoveSound(movingUnit);
}

/*
 * Creates a moving unit at cell (x, y) for owner and unit type unitType, and sets it off at once
 * along path; returns the task number or -1.
 */
s16 CreateMovingUnitOnPath(u16 x, u16 y, u16 owner, u16 unitType, s32 path)
{
    s16 taskId;

    taskId = CreateMovingUnit(x, y, owner, unitType);
    if (taskId != -1)
        StartMovingUnitOnPath(taskId, path);
    return taskId;
}

/*
 * Finds the first moving unit task, clears the two moving flags of its map unit, ends the task
 * and clears the movement flag.
 */
void RemoveFirstMovingUnit(void)
{
    s16 taskId;
    struct Unit *unit;

    if ((taskId = FindTaskByScript((s32 *)&gMovingUnitTask)) != -1)
    {
        unit = ((struct MovingUnit *)gTasks[taskId].data)->unit;
        if (unit != NULL)
            unit->flags = UNIT_FLAGS_MOVING_CLEARED & unit->flags;
        EndMovingUnitTask(taskId);
        gIsUnitMoving = 0;
    }
}

/*
 * Clears the two moving flags of the map unit linked to moving unit task taskId, ends the task
 * and clears the movement flag.
 */
void RemoveMovingUnit(s16 taskId)
{
    struct Unit *unit;

    unit = ((struct MovingUnit *)gTasks[taskId].data)->unit;
    if (unit != NULL)
        unit->flags = UNIT_FLAGS_MOVING_CLEARED & unit->flags;
    EndMovingUnitTask(taskId);
    gIsUnitMoving = 0;
}

/* Marks the entry of moving unit task taskId as free and ends the task. */
void EndMovingUnitTask(s16 taskId)
{
    ((struct MovingUnit *)gTasks[taskId].data)->state = 0;
    EndTask(taskId);
}

/*
 * Plays the arrival sound of moving unit task taskId, leaves it standing still on the map (state
 * 1) and clears the movement flag.
 */
void HaltMovingUnit(s16 taskId)
{
    struct MovingUnit *movingUnit = gTasks[taskId].data;

    PlayUnitArrivalSound(movingUnit);
    movingUnit->state = MOVE_STATE_IDLE;
    gIsUnitMoving = 0;
}

/*
 * Returns the index of the first free moving unit entry (0 to 2), or -1 if none is free or if no
 * task entry is free.
 */
s32 FindFreeMovingUnit(void)
{
    u16 i;

    if (FindTaskByScript(0) == -1)
        return -1;
    for (i = 0; i <= MAX_MOVING_UNITS - 1; i++)
    {
        if (gMovingUnits[i].state == 0)
            return (s16)i;
    }
    return -1;
}
