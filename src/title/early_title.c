/*
 * Early title screen: the build date text, the first player name entry, the bobbing and fixed
 * title sprites, and the spinning sprite that shrinks.
 */

#include "system.h"
#include "text.h"
#include "battle.h"
#include "menu.h"
#include "title.h"
#include "sound.h"

#define PLAYER_NAME_LENGTH    6
#define PROGRESS_STAGE_OFFSET 0x1D

#define BOB_FRAMES_PER_STEP 3
#define BOB_OFFSET_COUNT    10

#define SPINNING_SPRITE_ANGLE_STEP    0x10
#define SPINNING_SPRITE_SCALE_STEP    0x10
#define SPINNING_SPRITE_INITIAL_SCALE 0x200
#define SPINNING_SPRITE_FINAL_SCALE   0x80

/* The two words of a sprite task's attributes; the second holds the tile number and palette. */
struct SpriteTaskAttributes
{
    u32 position;
    u32 tileAndPalette; /* tile number in bits 0 to 9, palette in bits 12 to 15 */
};

/* Data of the early title screen, used only by this file. */
extern u8 gBuildDateText[];
extern u16 gEarlyTitleBobOffsets[];
extern s32 gEarlyTitleBobbingSprite[];
extern s32 gEarlyTitleFixedSprite[];
extern u8 gEarlyTitleSpinningSpriteAnimSet[];
extern u8 gEarlyTitleSpinningSpriteScript[];
extern const u8 gEarlyTitleSpritesScript[];

#define BUILD_DATE_Y 0x98

#define BOBBING_SPRITE_X          0x38
#define BOBBING_SPRITE_BASE_Y     0x6C
#define FIXED_SPRITE_X            0x48
#define FIXED_SPRITE_Y            0x88
#define BOBBING_SPRITE_ATTRIBUTES 0x5054
#define FIXED_SPRITE_ATTRIBUTES   0x2000

#define SPINNING_SPRITE_X       0xAA
#define SPINNING_SPRITE_Y       0x20
#define SPINNING_SPRITE_TILE    0x74
#define SPINNING_SPRITE_PALETTE (4 << 12)
#define SPRITE_PALETTE_MASK     0xFFFF0FFF
#define SPRITE_TILE_MASK        0xFFFFFC00

/*
 * Draws a random number and ignores it, so that the time spent on the title screen changes later
 * random results; always returns 0.
 */
s32 AdvanceRandomOnTitleScreen(void)
{
    GetRandomNumber();
    return 0;
}

/*
 * Waits for A or Start, then plays a sound and lets the script continue; meanwhile advances the
 * random numbers and shows the build date text at the bottom of the early title screen.
 */
void WaitForStartWithBuildDate(void)
{
    if ((KEY_A | KEY_START) & gKeyState->pressed)
    {
        PlaySoundEffect(0x71);
        ClearTaskUpdateFunction((u8)gCurrentTask);
    }
    GetRandomNumber();
    DrawDebugString(0, BUILD_DATE_Y, gBuildDateText);
}

/* Sets the task script flag if the R button is held, so that a task script can branch. */
void SetTaskScriptFlagIfRHeld(void)
{
    if (KEY_R & gKeyState->held)
        gScriptCancelRequested = 1;
}

/*
 * Sets the task script flag if the progress stage is 0 or 1, meaning no further than the first
 * name entry, so that a task script can branch.
 */
void SetTaskScriptFlagIfEarlyProgress(void)
{
    if ((u32)gPlayerProgress[PROGRESS_STAGE_OFFSET] <= 1U)
        gScriptCancelRequested = 1;
}

/* Clears the player's name and opens the name entry screen for up to 6 characters. */
void StartPlayerNameEntry(void)
{
    gPlayerProgress[0] = 0;
    StartNameEntry(gPlayerProgress, PLAYER_NAME_LENGTH);
}

/*
 * Clears the byte at 0x0C of the progress data and sets the progress stage to 1 after the first
 * name entry.
 */
void MarkPlayerNameEntered(void)
{
    gPlayerProgress[0xC] = 0;
    gPlayerProgress[PROGRESS_STAGE_OFFSET] = 1;
}

/*
 * Sets the task script flag if the progress stage is not 0, so that the script can skip the first
 * name entry.
 */
void SetTaskScriptFlagIfPlayerNameEntered(void)
{
    if (gPlayerProgress[PROGRESS_STAGE_OFFSET] != 0)
        gScriptCancelRequested = 1;
}

/*
 * Draws a 128-pixel wide sprite that bobs up and down and a fixed 96-pixel wide one below it,
 * both centered on the early title screen.
 */
void DrawEarlyTitleSprites(void)
{
    DrawSprite(BOBBING_SPRITE_X,
               gEarlyTitleBobOffsets[gFrameCounter / BOB_FRAMES_PER_STEP % BOB_OFFSET_COUNT]
                   + BOBBING_SPRITE_BASE_Y,
               gEarlyTitleBobbingSprite, BOBBING_SPRITE_ATTRIBUTES);
    DrawSprite(FIXED_SPRITE_X, FIXED_SPRITE_Y, gEarlyTitleFixedSprite, FIXED_SPRITE_ATTRIBUTES);
}

/* Starts the task that draws the early title screen sprites. */
void StartEarlyTitleSprites(void)
{
    CreateTaskGetIndex(gEarlyTitleSpritesScript, 0);
}

/* Ends the task that draws the early title screen sprites. */
void EndEarlyTitleSprites(void)
{
    EndTaskByScript((s32)gEarlyTitleSpritesScript);
}

/*
 * Turns the sprite of the current task a little each frame and moves its two scale values from
 * 0x200 down to 0x80.
 */
void UpdateEarlyTitleSpinningSprite(void)
{
    s32 angle;
    s32 currentScale;
    s16 scale;

    angle = GetSpriteTaskAngle(gCurrentTask);
    SetSpriteTaskAngle(gCurrentTask, angle + SPINNING_SPRITE_ANGLE_STEP);
    currentScale = ((s16 (*)(s16))GetSpriteTaskScaleX)(gCurrentTask);
    if (currentScale != SPINNING_SPRITE_FINAL_SCALE)
    {
        scale = currentScale - SPINNING_SPRITE_SCALE_STEP;
        SetSpriteTaskScaleX(gCurrentTask, scale);
        SetSpriteTaskScaleY(gCurrentTask, scale);
    }
}

/*
 * Creates the spinning and scaling sprite at x = 170, y = 32 with scale values 0x200, and sets
 * its tile and palette.
 */
void CreateEarlyTitleSpinningSprite(void)
{
    s8 task;
    struct SpriteTaskAttributes attributes;
    struct SpriteTaskAttributes newAttributes;

    task = CreateSpriteTaskFromSet((s32)gEarlyTitleSpinningSpriteScript, 0,
                                   (s32)gEarlyTitleSpinningSpriteAnimSet, 0, 0);
    GetSpriteTaskAttributes((s32 *)&attributes, task);
    newAttributes = attributes;
    newAttributes.tileAndPalette =
        (((SPRITE_PALETTE_MASK & newAttributes.tileAndPalette) | SPINNING_SPRITE_PALETTE) & SPRITE_TILE_MASK)
        | SPINNING_SPRITE_TILE;
    ((void (*)(s16, struct SpriteTaskAttributes))SetSpriteTaskAttributes)(task, newAttributes);
    SetSpriteTaskPosition(task, SPINNING_SPRITE_X, SPINNING_SPRITE_Y);
    EnableSpriteTaskTransform(task);
    EnableSpriteTaskDoubleSize(task);
    SetSpriteTaskScaleX(task, SPINNING_SPRITE_INITIAL_SCALE);
    SetSpriteTaskScaleY(task, SPINNING_SPRITE_INITIAL_SCALE);
}

/* Ends the task of the spinning and scaling sprite of the early title screen. */
void EndEarlyTitleSpinningSprite(void)
{
    EndTaskByScript((s32)gEarlyTitleSpinningSpriteScript);
}

/* Empty function called by two task scripts. */
void EarlyTitleStub(void)
{
}
