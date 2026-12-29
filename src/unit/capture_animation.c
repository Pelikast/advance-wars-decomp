/*
 * Capture animation: the sprites, palettes and task updates that play when an infantry or mech
 * captures a property, from the opening window to the completed capture.
 */

#include "system.h"
#include "text.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "sound.h"

#define CAPTURE_WINDOW_MIN_X      24
#define CAPTURE_WINDOW_MAX_X      216
#define CAPTURE_WINDOW_MIN_Y      48
#define CAPTURE_WINDOW_MAX_Y      128
#define CAPTURE_BUILDING_Y_OFFSET 14

#define CAPTURE_STEP(value, step) ((value) > 0 ? (step) : ((value) < 0 ? -(step) : 0))

/* State kept by the capture animation while its script runs. */
struct CaptureAnimationState
{
    u16 frame;
    u8 filler02[2];
    s8 capturePoints;       /* currently displayed capture points / building height step */
    s8 targetCapturePoints; /* capture points the display moves toward */
    s8 buildingOwner;       /* player who owns the captured property */
    s8 capturingPlayer;     /* player whose soldier captures it */
    s8 windowSpriteTask;
    s8 buildingSpriteTask;
    s8 soldierSpriteTask;
    s8 completeSpriteTask;
    u16 cellX;
    u16 cellY;
    u16 windowX;
    u16 windowY;
    s16 buildingX;
    u16 buildingY;
    s16 soldierX;
    s16 soldierY;
    s16 completeX;
    s16 completeY;
};

extern struct CaptureAnimationState *gCaptureAnimation;

extern u8 gCaptureAnimationScript[];
extern u8 gCaptureWindowScript[];
extern u8 gCaptureBuildingScript[];
extern u8 gCaptureSoldierScript[];
extern u8 gCaptureCompleteScript[];
extern u8 gCaptureAnimations[];
extern u8 gCaptureSoldierAnimations[];

extern u8 gCaptureWindowTiles[];
extern u8 gCaptureCityTiles[];
extern u8 gCaptureBaseTiles[];
extern u8 gCaptureAirportTiles[];
extern u8 gCapturePortTiles[];
extern u8 gCaptureHqTiles[];
extern u8 gCaptureAnimationPalettes[];
extern u32 gCaptureSoldierTiles[];

extern s32 gCaptureOpeningScales[];
extern u8 gCaptureJumpOffsets[];
extern s16 gCaptureCompleteSpriteHeights[];
extern const s16 gCaptureSpriteGrowScales[];

/* Scale of the capture sprites before the opening animation grows them to full size. */
#define CAPTURE_INITIAL_SCALE 0x10
#define CAPTURE_FULL_SCALE    0x100

/* Base tiles of the capture animation sprites. */
#define TILE_CAPTURE_WINDOW   0x14D
#define TILE_CAPTURE_BUILDING 0x1D1
#define TILE_CAPTURE_SOLDIER  0x1A1
#define TILE_CAPTURE_COMPLETE 0x18D

/* Palette numbers of the capture animation sprites. */
#define PALETTE_CAPTURE_WINDOW   3
#define PALETTE_CAPTURE_BUILDING 4

/* Capture sounds. */
#define SOUND_CAPTURE_JUMP     0x6D
#define SOUND_CAPTURE_LAND     0x6E
#define SOUND_CAPTURE_COMPLETE 0x6F

/* Number of capture points needed to capture a property. */
#define CAPTURE_POINTS_TOTAL 20

/* Height of the building per capture point when scaled by 256. */
#define CAPTURE_BUILDING_HEIGHT_STEP    0xCCC
#define CAPTURE_BUILDING_HEIGHT(points) ((points) * CAPTURE_BUILDING_HEIGHT_STEP / 256)

/* Height in pixels of one capture point on the unscaled building. */
#define CAPTURE_POINT_HEIGHT 2

/* Number of frames the capture points stay drawn after the capture completes. */
#define CAPTURE_COMPLETE_WAIT_FRAMES 30

/* Step at which the completion sprite appears. */
#define CAPTURE_COMPLETE_SPRITE_STEP 12

/* Marker for a sprite task that does not exist. */
#define NO_SPRITE_TASK (-1)

/* End marker of gCaptureJumpOffsets. */
#define CAPTURE_JUMP_OFFSETS_END 0xFF

/* Vertical offset of the capture points text below the window. */
#define CAPTURE_POINTS_Y_OFFSET 16

/* Step of the soldier moving up when the capture completes. */
#define SOLDIER_RISE_STEP 2

/* Soldier animations during the capture. */
#define SOLDIER_ANIM_JUMP     1
#define SOLDIER_ANIM_COMPLETE 2
#define SOLDIER_ANIM_WAIT     3

/* Size in pixels of one map cell. */
#define MAP_CELL_SIZE 16

/* Size of one army's palette in bytes (16 colours). */
#define ARMY_PALETTE_SIZE 0x20

/* VRAM destinations and sizes of the capture animation graphics. */
#define VRAM_CAPTURE_DEBUG_FONT     0x06015560
#define VRAM_CAPTURE_BUILDING_TILES 0x06013A20
#define VRAM_CAPTURE_WINDOW_TILES   0x060129A0
#define VRAM_CAPTURE_SOLDIER_TILES  0x06013420
#define CAPTURE_DEBUG_FONT_SIZE     0x220
#define CAPTURE_BUILDING_TILES_SIZE 0x400
#define CAPTURE_WINDOW_TILES_SIZE   0xA80

/* Palette RAM destinations and sizes of the capture animation palettes. */
#define CAPTURE_WINDOW_PALETTE_OFFSET   0x260
#define CAPTURE_BUILDING_PALETTE_OFFSET 0x280
#define CAPTURE_SOLDIER_PALETTE_OFFSET  0x28C
#define CAPTURE_WINDOW_PALETTE_SIZE     0x20
#define CAPTURE_BUILDING_PALETTE_SIZE   0xC
#define CAPTURE_SOLDIER_PALETTE_SIZE    0x14

/*
 * Creates the background window sprite of the capture animation at x, y, at 1/16 scale, and
 * returns its task number.
 */
s8 CreateCaptureWindowSprite(s16 x, s16 y)
{
    s8 task;

    task = CreateSpriteTaskFromSet(gCaptureWindowScript, 0, gCaptureAnimations, 0, 0);
    EnableSpriteTaskTransform(task);
    SetSpriteTaskScale(task, CAPTURE_INITIAL_SCALE, CAPTURE_INITIAL_SCALE);
    SetSpriteTaskPosition(task, x, y);
    SetSpriteTaskTileAndPalette(task, TILE_CAPTURE_WINDOW, PALETTE_CAPTURE_WINDOW);
    return task;
}

/*
 * Creates the building sprite of the capture animation at x, y, at 1/16 scale, and returns its
 * task number.
 */
s8 CreateCaptureBuildingSprite(s16 x, s16 y)
{
    s8 task;

    task = CreateSpriteTaskFromSet(gCaptureBuildingScript, 0, gCaptureAnimations, 1, 0);
    EnableSpriteTaskTransform(task);
    SetSpriteTaskScale(task, CAPTURE_INITIAL_SCALE, CAPTURE_INITIAL_SCALE);
    SetSpriteTaskPosition(task, x, y);
    SetSpriteTaskTileAndPalette(task, TILE_CAPTURE_BUILDING, PALETTE_CAPTURE_BUILDING);
    return task;
}

/*
 * Creates the sprite of the capturing soldier, who stands on the building, at x, y, at 1/16
 * scale, and returns its task number.
 */
s8 CreateCaptureSoldierSprite(s16 x, s16 y)
{
    s8 task;

    task = CreateSpriteTaskFromSet(gCaptureSoldierScript, 0, gCaptureSoldierAnimations, 0, 0);
    EnableSpriteTaskTransform(task);
    SetSpriteTaskScale(task, CAPTURE_INITIAL_SCALE, CAPTURE_INITIAL_SCALE);
    SetSpriteTaskPosition(task, x, y);
    SetSpriteTaskTileAndPalette(task, TILE_CAPTURE_SOLDIER, PALETTE_CAPTURE_BUILDING);
    return task;
}

/*
 * Creates the extra sprite shown when the capture is complete, at x, y, at full width and 1/16
 * height, and returns its task number.
 */
s8 CreateCaptureCompleteSprite(s16 x, s16 y)
{
    s8 task;

    task = CreateSpriteTaskFromSet(gCaptureCompleteScript, 0, gCaptureAnimations, 3, 0);
    EnableSpriteTaskTransform(task);
    SetSpriteTaskScale(task, CAPTURE_FULL_SCALE, CAPTURE_INITIAL_SCALE);
    SetSpriteTaskPosition(task, x, y);
    SetSpriteTaskTileAndPalette(task, TILE_CAPTURE_COMPLETE, PALETTE_CAPTURE_WINDOW);
    return task;
}

/*
 * Loads the building, soldier and window graphics and palettes of the capture animation, keeps its
 * position inside the screen, and creates its three sprites.
 */
void InitCaptureAnimation(void)
{
    u8 *buildingTiles;
    s32 terrainType;
    s16 x;
    s16 y;
    s32 buildingY;

    CopyMemory(&gDebugFontTiles, VRAM_CAPTURE_DEBUG_FONT, CAPTURE_DEBUG_FONT_SIZE);

    terrainType =
        TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[gCaptureAnimation->cellY] + gCaptureAnimation->cellX]);

    switch (terrainType)
    {
    case TERRAIN_CITY:
        buildingTiles = gCaptureCityTiles;
        break;
    case TERRAIN_BASE:
        buildingTiles = gCaptureBaseTiles;
        break;
    case TERRAIN_AIRPORT:
        buildingTiles = gCaptureAirportTiles;
        break;
    case TERRAIN_PORT:
        buildingTiles = gCapturePortTiles;
        break;
    case TERRAIN_HQ:
        buildingTiles = gCaptureHqTiles;
        buildingTiles += (gPlayers[gCaptureAnimation->buildingOwner].army - 1) * CAPTURE_BUILDING_TILES_SIZE;
        break;
    }

    CopyMemory(buildingTiles, VRAM_CAPTURE_BUILDING_TILES, CAPTURE_BUILDING_TILES_SIZE);
    CopyMemory(gCaptureWindowTiles, VRAM_CAPTURE_WINDOW_TILES, CAPTURE_WINDOW_TILES_SIZE);
    Decompress((void *)gCaptureSoldierTiles[GetPlayerCoArmy(gCaptureAnimation->capturingPlayer) + 1],
               VRAM_CAPTURE_SOLDIER_TILES);

    LoadPaletteAlt(gCaptureAnimationPalettes, CAPTURE_WINDOW_PALETTE_OFFSET, CAPTURE_WINDOW_PALETTE_SIZE);
    LoadPaletteAlt(gCaptureAnimationPalettes
                       + ((gPlayers[gCaptureAnimation->buildingOwner].army + 1) * ARMY_PALETTE_SIZE),
                   CAPTURE_BUILDING_PALETTE_OFFSET, CAPTURE_BUILDING_PALETTE_SIZE);
    LoadPaletteAlt(gCaptureAnimationPalettes + CAPTURE_BUILDING_PALETTE_SIZE
                       + ((gPlayers[gCaptureAnimation->capturingPlayer].army + 1) * ARMY_PALETTE_SIZE),
                   CAPTURE_SOLDIER_PALETTE_OFFSET, CAPTURE_SOLDIER_PALETTE_SIZE);

    x = gCaptureAnimation->cellX * MAP_CELL_SIZE - gMap->scrollX + MAP_CELL_SIZE / 2;
    y = gCaptureAnimation->cellY * MAP_CELL_SIZE - gMap->scrollY;

    if (x < CAPTURE_WINDOW_MIN_X)
        x = CAPTURE_WINDOW_MIN_X;
    if (x > CAPTURE_WINDOW_MAX_X)
        x = CAPTURE_WINDOW_MAX_X;
    if (y < CAPTURE_WINDOW_MIN_Y)
        y = CAPTURE_WINDOW_MIN_Y;
    if (y > CAPTURE_WINDOW_MAX_Y)
        y = CAPTURE_WINDOW_MAX_Y;

    gCaptureAnimation->windowX = x;
    gCaptureAnimation->windowY = y;
    gCaptureAnimation->buildingX = x;

    buildingY = y + CAPTURE_BUILDING_Y_OFFSET;
    gCaptureAnimation->buildingY = buildingY;
    gCaptureAnimation->soldierX = x;
    gCaptureAnimation->soldierY = buildingY - gCaptureAnimation->capturePoints * CAPTURE_POINT_HEIGHT;
    gCaptureAnimation->completeX = x;
    gCaptureAnimation->completeY = y;

    gCaptureAnimation->windowSpriteTask =
        CreateCaptureWindowSprite(gCaptureAnimation->windowX, gCaptureAnimation->windowY);
    gCaptureAnimation->buildingSpriteTask =
        CreateCaptureBuildingSprite(gCaptureAnimation->buildingX, gCaptureAnimation->buildingY);
    gCaptureAnimation->soldierSpriteTask =
        CreateCaptureSoldierSprite(gCaptureAnimation->soldierX, gCaptureAnimation->soldierY);

    gCaptureAnimation->completeSpriteTask = NO_SPRITE_TASK;
    gCaptureAnimation->frame = 0;
}

/*
 * Task update: enlarges the capture animation sprites to full size, with the building's height
 * proportional to the capture points left.
 */
void OpenCaptureAnimation(struct Task *task)
{
    gCaptureAnimation->frame++;
    SetSpriteTaskScale(gCaptureAnimation->windowSpriteTask, gCaptureOpeningScales[gCaptureAnimation->frame],
                       gCaptureOpeningScales[gCaptureAnimation->frame]);
    SetSpriteTaskScale(gCaptureAnimation->buildingSpriteTask, gCaptureOpeningScales[gCaptureAnimation->frame],
                       gCaptureOpeningScales[gCaptureAnimation->frame]
                               * CAPTURE_BUILDING_HEIGHT(gCaptureAnimation->capturePoints)
                           >> 8);
    SetSpriteTaskScale(gCaptureAnimation->soldierSpriteTask, gCaptureOpeningScales[gCaptureAnimation->frame],
                       gCaptureOpeningScales[gCaptureAnimation->frame]);
    if (gCaptureOpeningScales[gCaptureAnimation->frame] == CAPTURE_FULL_SCALE)
    {
        task->updateFunction = NULL;
        gCaptureAnimation->frame = 0;
    }
}

/*
 * Shrinks the sprite of task task by one step and ends the task once it is tiny; returns the task
 * number, or -1 when it has ended.
 */
s16 ShrinkAndEndSpriteTask(s16 task)
{
    u16 oldScaleX;
    u16 scaleX;
    u16 scaleY;
    s16 step;

    if ((IsTaskActive(task) << 24) == 0)
        return -1;
    oldScaleX = GetSpriteTaskScaleX(task);
    scaleX = oldScaleX;
    step = scaleX - (scaleX >> 1);
    scaleX = step;
    scaleY = GetSpriteTaskScaleY(task);
    step = scaleX >> 1;
    scaleY = scaleY - step;
    if (scaleX <= 0x10U || scaleY <= 0x10U)
    {
        SetSpriteTaskScaleX(task, 1);
        SetSpriteTaskScaleY(task, 1);
        EndTask(task);
        return -1;
    }
    SetSpriteTaskScale(task, (s16)scaleX, (s16)scaleY);
    return task;
}

/*
 * Task update: shrinks the four possible sprites of the capture animation and finishes when all
 * have ended.
 */
void CloseCaptureAnimation(struct Task *task)
{
    if (gCaptureAnimation->windowSpriteTask != NO_SPRITE_TASK)
        gCaptureAnimation->windowSpriteTask = ShrinkAndEndSpriteTask(gCaptureAnimation->windowSpriteTask);
    if (gCaptureAnimation->buildingSpriteTask != NO_SPRITE_TASK)
        gCaptureAnimation->buildingSpriteTask = ShrinkAndEndSpriteTask(gCaptureAnimation->buildingSpriteTask);
    if (gCaptureAnimation->soldierSpriteTask != NO_SPRITE_TASK)
        gCaptureAnimation->soldierSpriteTask = ShrinkAndEndSpriteTask(gCaptureAnimation->soldierSpriteTask);
    if (gCaptureAnimation->completeSpriteTask != NO_SPRITE_TASK)
        gCaptureAnimation->completeSpriteTask = ShrinkAndEndSpriteTask(gCaptureAnimation->completeSpriteTask);
    if (gCaptureAnimation->windowSpriteTask + gCaptureAnimation->buildingSpriteTask
            + gCaptureAnimation->soldierSpriteTask + gCaptureAnimation->completeSpriteTask
        == 4 * NO_SPRITE_TASK)
        task->updateFunction = NULL;
}

/*
 * Draws the number of capture points left, 16 pixels below the position of the capture animation
 * window.
 */
void DrawCapturePoints()
{
    ((s32 (*)(u16, u16, s8))DrawNumberSecondFont)(gCaptureAnimation->windowX,
                                                  (u16)(gCaptureAnimation->windowY + CAPTURE_POINTS_Y_OFFSET),
                                                  gCaptureAnimation->capturePoints);
}

/*
 * Task update: draws the capture points and moves the building vertically following an offset
 * table while the soldier jumps; plays a sound and finishes at the end of the table.
 */
void UpdateCaptureJump(struct Task *task)
{
    struct CaptureAnimationState *anim;
    u8 *offset;
    u16 nextFrame;

    DrawCapturePoints();
    anim = gCaptureAnimation;
    nextFrame = anim->frame + 1;
    anim->frame = nextFrame;
    offset = gCaptureJumpOffsets + anim->frame;
    if (*offset == CAPTURE_JUMP_OFFSETS_END)
    {
        task->updateFunction = NULL;
        anim->frame = 0;
        PlaySoundEffect(SOUND_CAPTURE_LAND);
        return;
    }
    SetSpriteTaskPosition(anim->buildingSpriteTask, anim->buildingX, anim->buildingY + *offset);
}

/*
 * Plays a sound, starts the soldier's jump animation and installs the function that updates it;
 * the capture script calls it three times.
 */
void StartCaptureJump(struct Task *task)
{
    s32 (*updateFunction)(void *);

    PlaySoundEffect(SOUND_CAPTURE_JUMP);
    SetSpriteTaskAnimation(gCaptureAnimation->soldierSpriteTask, SOLDIER_ANIM_JUMP);
    updateFunction = (s32 (*)(void *))((u8 *)&UpdateCaptureJump + 1);
    task->updateFunction = (void (*)())updateFunction;
    updateFunction(task);
}

/*
 * Task update: moves the displayed capture points one step toward their new value, changing the
 * building's height and the soldier's position to match.
 */
void LowerCapturedBuilding(struct Task *task)
{
    s16 soldierX;
    s16 soldierY;

    DrawCapturePoints(task);
    GetSpriteTaskPosition(gCaptureAnimation->soldierSpriteTask, &soldierX, &soldierY);
    soldierY = soldierY
               - CAPTURE_STEP(gCaptureAnimation->targetCapturePoints - gCaptureAnimation->capturePoints,
                              SOLDIER_RISE_STEP);
    SetSpriteTaskPosition(gCaptureAnimation->soldierSpriteTask, soldierX, soldierY);
    gCaptureAnimation->capturePoints +=
        CAPTURE_STEP(gCaptureAnimation->targetCapturePoints - gCaptureAnimation->capturePoints, 1);
    SetSpriteTaskScaleY(gCaptureAnimation->buildingSpriteTask,
                        CAPTURE_BUILDING_HEIGHT(gCaptureAnimation->capturePoints));
    if ((u8)gCaptureAnimation->capturePoints == (u8)gCaptureAnimation->targetCapturePoints)
        task->updateFunction = NULL;
}

/*
 * Last step of the capture animation: keeps drawing the capture points for about 30 frames, then
 * clears the update function of the task so that its script continues.
 */
void WaitAfterCaptureComplete(struct Task *task)
{
    struct CaptureAnimationState *anim = gCaptureAnimation;

    if ((u32)(++anim->frame) > CAPTURE_COMPLETE_WAIT_FRAMES)
    {
        anim->frame = 0;
        task->updateFunction = NULL;
    }
    DrawCapturePoints(task);
}

/*
 * Runs each frame after a property is fully captured: moves the soldier sprite up, stretches the
 * building sprite back to full height, shows the completion sprite from step 12, then goes to the
 * final wait at step 20.
 */
void UpdateCaptureCompleteAnimation(struct Task *task)
{
    s16 soldierX;
    s16 soldierY;
    s32 buildingTask;

    DrawCapturePoints();
    GetSpriteTaskPosition(gCaptureAnimation->soldierSpriteTask, &soldierX, &soldierY);
    soldierY -= SOLDIER_RISE_STEP;
    SetSpriteTaskPosition(gCaptureAnimation->soldierSpriteTask, soldierX, soldierY);
    gCaptureAnimation->capturePoints = (u8)(gCaptureAnimation->capturePoints + 1);
    buildingTask = gCaptureAnimation->buildingSpriteTask;
    SetSpriteTaskScaleY(buildingTask, CAPTURE_BUILDING_HEIGHT(gCaptureAnimation->capturePoints));
    if (gCaptureAnimation->capturePoints == CAPTURE_COMPLETE_SPRITE_STEP)
        gCaptureAnimation->completeSpriteTask =
            CreateCaptureCompleteSprite(gCaptureAnimation->completeX, gCaptureAnimation->completeY);
    if (gCaptureAnimation->capturePoints > CAPTURE_COMPLETE_SPRITE_STEP - 1)
        SetSpriteTaskScaleY(gCaptureAnimation->completeSpriteTask,
                            gCaptureCompleteSpriteHeights[gCaptureAnimation->capturePoints]);
    if (gCaptureAnimation->capturePoints == CAPTURE_POINTS_TOTAL)
    {
        SetSpriteTaskAnimation(gCaptureAnimation->soldierSpriteTask, SOLDIER_ANIM_WAIT);
        task->updateFunction = (void (*)())((u8 *)&WaitAfterCaptureComplete + 1);
    }
}

/*
 * If the capture points shown have reached 0, loads the capturing army's colours, plays sound 0x6F
 * and starts the completion animation; otherwise draws the points and lets the script of the task
 * continue.
 */
void StartCaptureCompleteAnimation(struct Task *task)
{
    if (gCaptureAnimation->capturePoints == 0)
    {
        LoadPaletteAlt(gCaptureAnimationPalettes
                           + ((gPlayers[gCaptureAnimation->capturingPlayer].army + 1) * ARMY_PALETTE_SIZE),
                       CAPTURE_BUILDING_PALETTE_OFFSET, CAPTURE_BUILDING_PALETTE_SIZE);
        PlaySoundEffect(SOUND_CAPTURE_COMPLETE);
        task->updateFunction = (void (*)())((u8 *)&UpdateCaptureCompleteAnimation + 1);
        SetSpriteTaskAnimation(gCaptureAnimation->soldierSpriteTask, SOLDIER_ANIM_COMPLETE);
        ((s32 (*)(void *))task->updateFunction)(task);
        return;
    }
    DrawCapturePoints(task);
    task->updateFunction = NULL;
}

/*
 * Starts the capture animation for the property at map position (cellX, cellY); progressBefore and
 * progressAfter are the capture progress before and after (out of 20) and capturingPlayer is the
 * capturing player.
 */
void StartCaptureAnimation(u16 cellX, u16 cellY, u16 progressBefore, u16 progressAfter, u16 capturingPlayer)
{
    struct CaptureAnimationState *anim;

    CreateTask(gCaptureAnimationScript, 0);
    anim = gCaptureAnimation;
    anim->cellX = cellX;
    anim->cellY = cellY;
    anim->capturePoints = CAPTURE_POINTS_TOTAL - progressBefore;
    anim = gCaptureAnimation;
    anim->targetCapturePoints = CAPTURE_POINTS_TOTAL - progressAfter;
    anim = gCaptureAnimation;
    if (anim->targetCapturePoints < 0)
        anim->targetCapturePoints = 0;
    gCaptureAnimation->buildingOwner = gMap->terrain[gMap->rowOffsets[cellY] + cellX] >> 5;
    gCaptureAnimation->capturingPlayer = capturingPlayer;
}

/*
 * Task update that enlarges a capture animation sprite to full size through a table of scales with
 * a slight overshoot.
 */
void GrowCaptureSprite(void)
{
    gTasks[gCurrentTask].work.captureGrow.growFrame++;
    SetSpriteTaskScaleX(gCurrentTask,
                        gCaptureSpriteGrowScales[gTasks[gCurrentTask].work.captureGrow.growFrame]);
    SetSpriteTaskScaleY(gCurrentTask,
                        gCaptureSpriteGrowScales[gTasks[gCurrentTask].work.captureGrow.growFrame]);
    if (gCaptureSpriteGrowScales[gTasks[gCurrentTask].work.captureGrow.growFrame] == CAPTURE_FULL_SCALE)
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Task update that halves the height of a capture animation sprite each frame and ends its task
 * when it is almost flat.
 */
void ShrinkCaptureSprite(void)
{
    s16 scaleY;

    scaleY = GetSpriteTaskScaleY(gCurrentTask);
    scaleY -= scaleY / 2;
    if (scaleY <= CAPTURE_INITIAL_SCALE)
    {
        SetSpriteTaskScaleY(gCurrentTask, 1);
        EndTask(gCurrentTask);
    }
    else
    {
        SetSpriteTaskScaleY(gCurrentTask, scaleY);
    }
}
