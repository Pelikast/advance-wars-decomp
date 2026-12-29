/*
 * Screen transitions: fades through black or white and slanted wipes, including the horizontal
 * blank handler that draws the wipe with window 0.
 */

#include "system.h"
#include "graphics.h"
#include "battle.h"
#include "menu.h"
#include "title.h"

#define BLEND_BRIGHTNESS_MAX       0x1F
#define FADE_SPEED_DEFAULT         0x100 /* 1.0 in the 1/256 brightness units */
#define FADE_PROGRESS_MAX          (BLEND_BRIGHTNESS_MAX << 8)
#define WIPE_POSITION_FULL         0x140 /* wide enough to cover the screen and its slant */
#define WIPE_OFFSET                0x50  /* the wipe edge drops this far on its slant */
#define WIPE_END_OF_FRAME_SCANLINE 0xE2  /* last line where the wipe window is set */

enum
{
    BLEND_EFFECT_NONE = 0,
    BLEND_EFFECT_TRANSLUCENT = 1,
    BLEND_EFFECT_BRIGHTEN = 2,
    BLEND_EFFECT_DARKEN = 3
};

/* Low byte of the window outside control (WINOUT): layers shown outside the windows. */
struct WindowOutsideControl
{
    u8 bg0 : 1;
    u8 bg1 : 1;
    u8 bg2 : 1;
    u8 bg3 : 1;
    u8 sprites : 1;
    u8 blend : 1;
    u8 unused : 2;
};

extern u8 gFadeOutTaskScript;
extern u8 gWipeInTaskScript;
extern u8 gWipeOutTaskScript;
extern vu16 gNextWipePosition;
extern vu16 gWipePosition;

/* The low byte of window 0's horizontal range is its right edge, the high byte its left edge. */
#define WINDOW0_RIGHT (*(u8 *)&REG_WIN0H)
#define WINDOW0_LEFT  (*((u8 *)&REG_WIN0H + 1))

/* Records that the screen is hidden, so the next transition must fade or wipe in. */
void MarkScreenHidden(void)
{
    gIsScreenHidden = 1;
}

/* Selects every layer of the first blend target and clears all blend weights and brightness. */
void ResetBlending(void)
{
    *(u16 *)&gBlendCnt = 0;
    gBlendCnt.firstTargetBg0 = 1;
    gBlendCnt.firstTargetBg1 = 1;
    gBlendCnt.firstTargetBg2 = 1;
    gBlendCnt.firstTargetBg3 = 1;
    gBlendCnt.firstTargetSprites = 1;
    gBlendCnt.firstTargetBackdrop = 1;
    gBlendWeightA = 0;
    gBlendWeightB = 0;
    gBlendBrightness = 0;
}

/* Blacks out the screen immediately with the darken effect at full strength. */
void BlackOutScreen(void)
{
    ResetBlending();
    gBlendCnt.effect = BLEND_EFFECT_DARKEN;
    gBlendBrightness = BLEND_BRIGHTNESS_MAX;
    CommitDisplayRegisters();
}

/* Starts a fade to black at the default speed, or ends if the screen is already hidden. */
void InitFadeOut(void)
{
    if (gIsScreenHidden == 1)
    {
        EndTask(gCurrentTask);
        return;
    }
    gIsScreenHidden = 1;
    ResetBlending();
    gBlendCnt.effect = BLEND_EFFECT_DARKEN;
    gBlendBrightness = 0;
    gTasks[gCurrentTask].work.fade.speed = FADE_SPEED_DEFAULT;
    gTasks[gCurrentTask].work.fade.progress = 0;
}

/* Raises the darken brightness each frame until the screen is black, then ends the task. */
void UpdateFadeOut(void)
{
    if (gBlendBrightness == BLEND_BRIGHTNESS_MAX)
    {
        EndTask(gCurrentTask);
        return;
    }
    gTasks[gCurrentTask].work.fade.progress += gTasks[gCurrentTask].work.fade.speed;
    if (gTasks[gCurrentTask].work.fade.progress > FADE_PROGRESS_MAX - 1)
        gTasks[gCurrentTask].work.fade.progress = FADE_PROGRESS_MAX;
    gBlendBrightness = (s8)(gTasks[gCurrentTask].work.fade.progress >> 8);
}

/* Starts a fade in from black at the default speed, or ends if the screen is already visible. */
void InitFadeIn(void)
{
    if (gIsScreenHidden == 0)
    {
        EndTask(gCurrentTask);
        return;
    }
    gIsScreenHidden = 0;
    ResetBlending();
    gBlendCnt.effect = BLEND_EFFECT_DARKEN;
    gBlendBrightness = BLEND_BRIGHTNESS_MAX;
    gTasks[gCurrentTask].work.fade.speed = FADE_SPEED_DEFAULT;
    gTasks[gCurrentTask].work.fade.progress = FADE_PROGRESS_MAX;
}

/* Lowers the darken brightness each frame until the screen is clear, then ends the task. */
void UpdateFadeIn(void)
{
    if (gBlendBrightness == 0)
    {
        EndTask(gCurrentTask);
    }
    gTasks[gCurrentTask].work.fade.progress -= gTasks[gCurrentTask].work.fade.speed;
    if (gTasks[gCurrentTask].work.fade.progress <= 0)
        gTasks[gCurrentTask].work.fade.progress = 0;
    gBlendBrightness = (s8)(gTasks[gCurrentTask].work.fade.progress >> 8);
}

/*
 * Horizontal blank handler of a wipe. Window 0 hides the layers inside it: from the left up to
 * the edge on even lines, and from the edge to the right on odd lines, which slants the wipe.
 * The edges are set once more on the last line of the vertical blank.
 */
void UpdateWipeWindowOnHBlank(void)
{
    u8 scanline = REG_VCOUNT;
    s16 edge;
    s32 wipePosition;

    if (scanline == WIPE_END_OF_FRAME_SCANLINE)
    {
        wipePosition = gWipePosition;
        edge = wipePosition - WIPE_OFFSET;
        if (edge < 0)
            edge = 0;
        if (edge > SCREEN_WIDTH)
            edge = SCREEN_WIDTH;
        WINDOW0_RIGHT = SCREEN_WIDTH;
        WINDOW0_LEFT = -0x10 - edge; /* = SCREEN_WIDTH - edge in a byte */
    }
    else if (scanline <= SCREEN_HEIGHT)
    {
        if (scanline & 1)
        {
            edge = ((scanline + 1) >> 1) + (u16)gWipePosition - WIPE_OFFSET;
            if (edge < 0)
                edge = 0;
            if (edge > SCREEN_WIDTH)
                edge = SCREEN_WIDTH;
            WINDOW0_RIGHT = SCREEN_WIDTH;
            WINDOW0_LEFT = -0x10 - edge; /* = SCREEN_WIDTH - edge in a byte */
        }
        else
        {
            edge = gWipePosition - ((scanline + 1) >> 1);
            if (edge < 0)
                edge = 0;
            if (edge > SCREEN_WIDTH)
                edge = SCREEN_WIDTH;
            WINDOW0_RIGHT = edge;
            WINDOW0_LEFT = 0;
        }
    }
}

/* Starts hiding the screen with a slanted wipe, or ends if the screen is already hidden. */
void InitWipeOut(struct Task *task)
{
    if (gIsScreenHidden == 1)
    {
        EndTaskByPointer(task);
        return;
    }
    gIsScreenHidden = 1;
    gWipePosition = (gNextWipePosition = 0);
    task->work.wipe.speed = 1;
    SetupWipeWindowLayers();
    SetWindow0FullScreen();
    StartHBlankHandler((s32)UpdateWipeWindowOnHBlank);
}

/* Turns on window 0, hiding all layers inside it and showing all of them outside. */
void SetupWipeWindowLayers(void)
{
    gDispCnt.window0Enabled = 1;
    gWindowInside.window0Bg0 = 0;
    gWindowInside.window0Bg1 = 0;
    gWindowInside.window0Bg2 = 0;
    gWindowInside.window0Bg3 = 0;
    gWindowInside.window0Sprites = 0;
    ((struct WindowOutsideControl *)&gWindowOutside)->bg0 = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->bg1 = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->bg2 = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->bg3 = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->sprites = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->blend = 1;
}

/* Sets the edges of window 0 to cover the whole 240x160 screen. */
void SetWindow0FullScreen(void)
{
    gWindow0Left = 0;
    gWindow0Top = 0;
    gWindow0Right = SCREEN_WIDTH;
    gWindow0Bottom = SCREEN_HEIGHT;
}

/* Starts unhiding the screen with a slanted wipe, or ends if the screen is already visible. */
void InitWipeIn(struct Task *task)
{
    if (gIsScreenHidden == 0)
    {
        EndTaskByPointer(task);
        return;
    }
    gIsScreenHidden = 0;
    gWipePosition = (gNextWipePosition = WIPE_POSITION_FULL);
    task->work.wipe.speed = 1;
    SetupWipeWindowLayers();
    SetWindow0FullScreen();
    StartHBlankHandler((s32)UpdateWipeWindowOnHBlank);
}

/* Turns off the color blending effect and sets the brightness strength to 0. */
void ClearFadeEffect(void)
{
    gBlendCnt.effect = BLEND_EFFECT_NONE;
    gBlendBrightness = 0;
}

/* Copies the newly computed wipe position to the one read by the horizontal blank handler. */
void ApplyWipePosition(void)
{
    gWipePosition = gNextWipePosition;
}

/*
 * Advances the wipe position by the task's speed until the screen is fully covered, then fixes
 * window 0 over the screen and ends the step.
 */
void UpdateWipeOut(struct Task *task)
{
    gNextWipePosition += task->work.wipe.speed;
    if ((s32)(s16)gNextWipePosition >= (s32)((s16)task->work.wipe.speed + WIPE_POSITION_FULL))
    {
        gNextWipePosition = WIPE_POSITION_FULL;
        SetupWipeWindowLayers();
        SetWindow0FullScreen();
        task->updateFunction = 0;
        return;
    }
    if ((s32)(gNextWipePosition << 0x10) > ((WIPE_POSITION_FULL - 1) << 16))
        gNextWipePosition = WIPE_POSITION_FULL;
    QueueDeferredCallback((void *)(&ApplyWipePosition + 1));
}

/*
 * Reduces the wipe position by the task's speed until the screen is uncovered, then turns off
 * window 0 and ends the step.
 */
void UpdateWipeIn(struct Task *task)
{
    gNextWipePosition -= task->work.wipe.speed;
    if ((s32)(gNextWipePosition << 0x10) <= 0)
    {
        gNextWipePosition = 0;
        gDispCnt.window0Enabled = 0;
        task->updateFunction = 0;
        return;
    }
    QueueDeferredCallback((void *)(&ApplyWipePosition + 1));
}

/* Stops the horizontal blank handler and ends the wipe task. */
void EndWipe(struct Task *task)
{
    StopHBlankHandler();
    task->updateFunction = 0;
}

/*
 * Creates the task that fades the screen out to black; speed is in 1/256 brightness units per
 * frame.
 */
void StartFadeOutToBlack(u16 speed)
{
    s16 taskIndex;

    taskIndex = CreateTaskGetIndex(&gFadeOutTaskScript, 0);
    gTasks[taskIndex].work.fade.speed = speed;
}

/*
 * Creates the task that fades the screen in from black; speed is in 1/256 brightness units per
 * frame.
 */
void StartFadeInFromBlack(u16 speed)
{
    s16 taskIndex;

    taskIndex = CreateTaskGetIndex(&gFadeInTaskScript, 0);
    gTasks[taskIndex].work.fade.speed = speed;
}

/*
 * Creates the fade out task and switches the effect to brighten, so the screen fades to white;
 * speed is in 1/256 brightness units per frame.
 */
void StartFadeOutToWhite(u16 speed)
{
    s16 taskIndex;

    taskIndex = CreateTaskGetIndex(&gFadeOutTaskScript, 0);
    gTasks[taskIndex].work.fade.speed = speed;
    gBlendCnt.effect = BLEND_EFFECT_BRIGHTEN;
}

/*
 * Creates the fade in task and switches the effect to brighten, so the screen fades in from
 * white; speed is in 1/256 brightness units per frame.
 */
void StartFadeInFromWhite(u16 speed)
{
    s16 taskIndex;

    taskIndex = CreateTaskGetIndex(&gFadeInTaskScript, 0);
    gTasks[taskIndex].work.fade.speed = speed;
    gBlendCnt.effect = BLEND_EFFECT_BRIGHTEN;
}

/* Creates the task that hides the screen with a slanted wipe; speed is the step per frame. */
void StartWipeOut(u16 speed)
{
    CreateTask(&gWipeOutTaskScript, 0)->work.wipe.speed = speed;
}

/* Creates the task that uncovers the screen with a slanted wipe; speed is the step per frame. */
void StartWipeIn(u16 speed)
{
    CreateTask(&gWipeInTaskScript, 0)->work.wipe.speed = speed;
}

/*
 * Returns 1 if a fade or wipe task from the four main transition scripts is still running, 0
 * otherwise.
 */
s32 IsScreenTransitionActive(void)
{
    s32 fadeOutTask;
    s32 fadeInTask;
    s32 wipeInTask;

    fadeOutTask = FindTaskByScript(&gFadeOutTaskScript);
    if (fadeOutTask == -1)
    {
        fadeInTask = FindTaskByScript(&gFadeInTaskScript);
        if (fadeInTask == fadeOutTask)
        {
            wipeInTask = FindTaskByScript(&gWipeInTaskScript);
            if (wipeInTask == fadeInTask && FindTaskByScript(&gWipeOutTaskScript) == wipeInTask)
                return 0;
        }
    }
    return 1;
}

/*
 * First step of the fixed speed fade to white: ends if the screen is already hidden, otherwise
 * marks it hidden and selects the brighten effect at strength 0.
 */
void InitFixedFadeOutToWhite(void)
{
    if (gIsScreenHidden == 1)
    {
        EndTask(gCurrentTask);
        return;
    }
    gIsScreenHidden = 1;
    ResetBlending();
    gBlendCnt.effect = BLEND_EFFECT_BRIGHTEN;
    gBlendBrightness = 0;
}

/* Raises the brighten strength by 1 per call until it reaches its maximum of 31, then ends. */
void UpdateFixedFadeOutToWhite(void)
{
    if (gBlendBrightness == BLEND_BRIGHTNESS_MAX)
    {
        EndTask(gCurrentTask);
        return;
    }
    *(vu16 *)&gBlendBrightness += 1;
}

/*
 * First step of the fixed speed fade in from white: ends if the screen is already visible,
 * otherwise marks it visible and selects the brighten effect at full strength.
 */
void InitFixedFadeInFromWhite(void)
{
    if (gIsScreenHidden == 0)
    {
        EndTask(gCurrentTask);
        return;
    }
    gIsScreenHidden = 0;
    ResetBlending();
    gBlendCnt.effect = BLEND_EFFECT_BRIGHTEN;
    gBlendBrightness = BLEND_BRIGHTNESS_MAX;
}

/* Lowers the brighten strength by 1 per call until it reaches 0, then ends the task. */
void UpdateFixedFadeInFromWhite(void)
{
    gBlendBrightness -= 1;
    if (*(vu16 *)&gBlendBrightness == 0)
    {
        EndTask(gCurrentTask);
    }
}
