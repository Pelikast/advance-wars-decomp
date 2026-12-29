/*
 * Task script commands: the operations that scripted tasks run from their command lists, such as
 * waiting on callbacks, fading and wiping the screen, music and sound effects, jumping, and moving
 * sprites along paths.
 */

#include "system.h"
#include "menu.h"
#include "campaign.h"
#include "sound.h"

/* Every script command is two words: the operation, then its argument. */
#define SCRIPT_COMMAND_SIZE 8

/* An x offset of this value ends the list of offsets of RunMoveAlongPathCommand. */
#define PATH_END (-1)

/* A command that calls a callback every frame until it returns 1. */
struct WaitUntilCommand
{
    u8 (*callback)(struct Task *);
    s32 arg;
};

/* A command that calls a callback every frame while it returns true. */
struct WaitWhileCommand
{
    bool8 (*callback)(struct Task *);
    s32 arg;
};

/* A fade or wipe command: the speed of the screen transition. */
struct ScreenTransitionCommand
{
    u32 unused;
    u16 speed;
    u16 unused2;
};

/* A music or sound effect command: the number of the sound. */
struct AudioCommand
{
    s32 unused;
    s16 sound;
    u16 unused2;
};

/* A jump command: the address of the script to continue at when the command is cancelled. */
struct JumpCommand
{
    void *target;
    u32 unused;
};

/* One x, y offset in the list followed by RunMoveAlongPathCommand. */
struct PathOffset
{
    s16 x;
    s16 y;
};

/* The command data of a move along a path. */
struct PathCommand
{
    struct PathOffset *offsets;
    u32 unused;
};

/* Parameters of an accelerated move: speeds, accelerations and frame count. */
struct AcceleratedMoveParams
{
    float xSpeed;
    float ySpeed;
    float xAccel;
    float yAccel;
    float frames;
};

/* The command data of an accelerated move. */
struct AcceleratedMoveCommand
{
    struct AcceleratedMoveParams *params;
    u32 unused;
};

/* A command giving a constant speed and the number of frames to keep it. */
struct ConstantMoveCommand
{
    s32 speed;
    u16 frames;
    u16 unused;
};

/* The command data of an arc move: the pointer to the four floats of the current step. */
struct ArcMoveCommand
{
    float *steps; /* x offset, y offset, horizontal speed and gravity */
    u32 unused;
};

/* A command giving the address of an animation script. */
struct AnimationScriptCommand
{
    void *data;
    u32 unused;
};

/* A command giving the number of an animation in the current animation table. */
struct AnimationCommand
{
    u32 unused;
    u16 animation;
    u16 unused2;
};

/*
 * Task script command: calls the callback in the command with the task every frame, and moves to
 * the next command once it returns 1. The argument is the task number.
 */
u8 RunWaitUntilCommand(u8 taskId)
{
    u8 (*callback)(struct Task *) = ((struct WaitUntilCommand *)gTasks[taskId].command)->callback;

    if (callback(&gTasks[taskId]) == 1)
    {
        gTasks[taskId].command = (struct WaitUntilCommand *)gTasks[taskId].command + 1;
        return TRUE;
    }
    return FALSE;
}

/*
 * Task script command: calls the function given in the command with the task, and stays on this
 * command as long as it returns true; the argument is the task number.
 */
s32 RunWaitWhileCommand(u8 taskId)
{
    bool8 (*callback)(struct Task *) = ((struct WaitWhileCommand *)gTasks[taskId].command)->callback;
    s32 commandDone;

    if (callback(&gTasks[taskId]))
    {
        commandDone = FALSE;
    }
    else
    {
        gTasks[taskId].command = (struct WaitWhileCommand *)gTasks[taskId].command + 1;
        commandDone = TRUE;
    }
    return commandDone;
}

/*
 * Task script command: starts a fade out to black at the speed given in the command, then moves to
 * the next command.
 */
u8 RunFadeOutToBlackCommand(u8 taskId)
{
    StartFadeOutToBlack(((struct ScreenTransitionCommand *)gTasks[taskId].command)->speed);
    gTasks[taskId].command = (struct ScreenTransitionCommand *)gTasks[taskId].command + 1;
    return FALSE;
}

/*
 * Task script command: starts a fade in from black at the speed given in the command, then moves
 * to the next command.
 */
u8 RunFadeInFromBlackCommand(u8 taskId)
{
    StartFadeInFromBlack(((struct ScreenTransitionCommand *)gTasks[taskId].command)->speed);
    gTasks[taskId].command = (struct ScreenTransitionCommand *)gTasks[taskId].command + 1;
    return FALSE;
}

/*
 * Task script command: starts a fade out to white at the speed given in the command, then moves to
 * the next command.
 */
u8 RunFadeOutToWhiteCommand(u8 taskId)
{
    StartFadeOutToWhite(((struct ScreenTransitionCommand *)gTasks[taskId].command)->speed);
    gTasks[taskId].command = (struct ScreenTransitionCommand *)gTasks[taskId].command + 1;
    return FALSE;
}

/*
 * Task script command: starts a fade in from white at the speed given in the command, then moves
 * to the next command.
 */
u8 RunFadeInFromWhiteCommand(u8 taskId)
{
    StartFadeInFromWhite(((struct ScreenTransitionCommand *)gTasks[taskId].command)->speed);
    gTasks[taskId].command = (struct ScreenTransitionCommand *)gTasks[taskId].command + 1;
    return FALSE;
}

/*
 * Task script command: if the cancelled flag is set, clears it and jumps to the script address
 * given in the command; otherwise moves to the next command.
 */
u8 RunJumpIfCancelledCommand(u8 taskId)
{
    /* needed to match: the flag is read as u16, only the zero test matters */
    if (*(u16 *)&gScriptCancelRequested == 0)
    {
        gTasks[taskId].command = (void *)((s32)gTasks[taskId].command + SCRIPT_COMMAND_SIZE);
    }
    else
    {
        gScriptCancelRequested = 0;
        gTasks[taskId].command = ((struct JumpCommand *)gTasks[taskId].command)->target;
    }
    return TRUE;
}

/*
 * Task script command: sets the cancelled flag, then moves to the next command.
 */
s32 RunSetCancelledCommand(u8 taskId)
{
    gScriptCancelRequested = 1;
    gTasks[taskId].command = (void *)((s32)gTasks[taskId].command + SCRIPT_COMMAND_SIZE);
    return TRUE;
}

/*
 * Task script command: starts the music whose number is given in the command, then moves to the
 * next command.
 */
u8 RunPlayMusicCommand(u8 taskId)
{
    PlayMusic(((struct AudioCommand *)gTasks[taskId].command)->sound);
    gTasks[taskId].command = (struct AudioCommand *)gTasks[taskId].command + 1;
    return FALSE;
}

/*
 * Task script command: plays the sound effect whose number is given in the command, then moves to
 * the next command.
 */
u8 RunPlaySoundEffectCommand(u8 taskId)
{
    PlaySoundEffect(((struct AudioCommand *)gTasks[taskId].command)->sound);
    gTasks[taskId].command = (struct AudioCommand *)gTasks[taskId].command + 1;
    return FALSE;
}

/*
 * Task script command: starts the slanted wipe that hides the screen at the speed given in the
 * command, then moves to the next command.
 */
u8 RunWipeOutCommand(u8 taskId)
{
    StartWipeOut(((struct ScreenTransitionCommand *)gTasks[taskId].command)->speed);
    gTasks[taskId].command = (struct ScreenTransitionCommand *)gTasks[taskId].command + 1;
    return FALSE;
}

/*
 * Task script command: starts the slanted wipe that uncovers the screen at the speed given in the
 * command, then moves to the next command.
 */
u8 RunWipeInCommand(u8 taskId)
{
    StartWipeIn(((struct ScreenTransitionCommand *)gTasks[taskId].command)->speed);
    gTasks[taskId].command = (struct ScreenTransitionCommand *)gTasks[taskId].command + 1;
    return FALSE;
}

/*
 * Task script command: each frame places the task's sprite at its starting position plus the next
 * x, y offset of a list, until an x of -1 ends the list.
 */
s32 RunMoveAlongPathCommand(u8 taskId)
{
    s16 xPosition;
    s16 yPosition;
    struct PathCommand *command;
    struct PathOffset *offset;
    s32 x;
    s16 y;

    if (gTasks[taskId].work.spriteMotion.stepIndex == 0)
    {
        GetSpriteTaskPosition(taskId, &xPosition, &yPosition);
        gTasks[taskId].work.spriteMotion.x = xPosition;
        gTasks[taskId].work.spriteMotion.y = yPosition;
    }

    command = gTasks[taskId].command;
    offset = command->offsets;
    offset += gTasks[taskId].work.spriteMotion.stepIndex;

    if (offset->x == PATH_END)
    {
        gTasks[taskId].command = command + 1;
        gTasks[taskId].work.spriteMotion.stepIndex = 0;
    }
    else
    {
        x = (s16)(gTasks[taskId].work.spriteMotion.x + offset->x);
        y = (s16)(gTasks[taskId].work.spriteMotion.y + offset->y);
        SetSpriteTaskPosition(taskId, x, y);
        gTasks[taskId].work.spriteMotion.stepIndex++;
    }

    return 0;
}

/*
 * Moves the task's sprite by its velocity, adds the acceleration to the velocity, and moves to the
 * next script command when the frame counter runs out.
 */
void UpdateSpriteTaskMotion(u8 taskId)
{
    u32 previousFrames;

    gTasks[taskId].work.spriteMotion.x += gTasks[taskId].work.spriteMotion.velocityX;
    gTasks[taskId].work.spriteMotion.y += gTasks[taskId].work.spriteMotion.velocityY;
    gTasks[taskId].work.spriteMotion.velocityX += gTasks[taskId].work.spriteMotion.accelerationX;
    gTasks[taskId].work.spriteMotion.velocityY += gTasks[taskId].work.spriteMotion.accelerationY;
    SetSpriteTaskPosition(taskId, (s16)gTasks[taskId].work.spriteMotion.x,
                          (s16)gTasks[taskId].work.spriteMotion.y);
    previousFrames = gTasks[taskId].work.spriteMotion.remainingFrames--;
    if (previousFrames == 0)
    {
        /* previousFrames is 0 here: clears the step index as well */
        gTasks[taskId].work.spriteMotion.stepIndex = previousFrames;
        gTasks[taskId].command = (void *)((s32)gTasks[taskId].command + SCRIPT_COMMAND_SIZE);
    }
}

/*
 * Task script command: moves the task's sprite with the x and y speed, x and y acceleration and
 * number of frames given in the command's data.
 */
s32 RunAcceleratedMoveCommand(u8 taskId)
{
    s16 xPosition;
    s16 yPosition;
    struct AcceleratedMoveParams *params;

    params = ((struct AcceleratedMoveCommand *)gTasks[taskId].command)->params;
    if (gTasks[taskId].work.spriteMotion.stepIndex == 0)
    {
        GetSpriteTaskPosition(taskId, &xPosition, &yPosition);
        gTasks[taskId].work.spriteMotion.x = xPosition;
        gTasks[taskId].work.spriteMotion.y = yPosition;
        gTasks[taskId].work.spriteMotion.velocityX = params->xSpeed;
        gTasks[taskId].work.spriteMotion.velocityY = params->ySpeed;
        gTasks[taskId].work.spriteMotion.accelerationX = params->xAccel;
        gTasks[taskId].work.spriteMotion.accelerationY = params->yAccel;
        gTasks[taskId].work.spriteMotion.remainingFrames = params->frames;
        gTasks[taskId].work.spriteMotion.stepIndex++;
    }
    UpdateSpriteTaskMotion(taskId);
    return 0;
}

/*
 * Task script command: moves the task's sprite horizontally at a constant speed for the number of
 * frames given in the command.
 */
s32 RunHorizontalMoveCommand(u8 taskId)
{
    s16 xPosition;
    s16 yPosition;
    struct ConstantMoveCommand *move;

    if (gTasks[taskId].work.spriteMotion.stepIndex == 0)
    {
        GetSpriteTaskPosition(taskId, &xPosition, &yPosition);
        gTasks[taskId].work.spriteMotion.x = xPosition;
        gTasks[taskId].work.spriteMotion.y = yPosition;
        gTasks[taskId].work.spriteMotion.velocityX =
            (move = (struct ConstantMoveCommand *)gTasks[taskId].command)->speed;
        gTasks[taskId].work.spriteMotion.velocityY = 0.0f;
        gTasks[taskId].work.spriteMotion.accelerationX = 0.0f;
        gTasks[taskId].work.spriteMotion.accelerationY = 0.0f;
        gTasks[taskId].work.spriteMotion.remainingFrames = move->frames;
        gTasks[taskId].work.spriteMotion.stepIndex++;
    }
    UpdateSpriteTaskMotion(taskId);
    return 0;
}

/*
 * Task script command: moves the task's sprite vertically at a constant speed for the number of
 * frames given in the command.
 */
s32 RunVerticalMoveCommand(u8 taskId)
{
    s16 xPosition;
    s16 yPosition;
    struct ConstantMoveCommand *move;

    if (gTasks[taskId].work.spriteMotion.stepIndex == 0)
    {
        GetSpriteTaskPosition(taskId, &xPosition, &yPosition);
        gTasks[taskId].work.spriteMotion.x = xPosition;
        gTasks[taskId].work.spriteMotion.y = yPosition;
        gTasks[taskId].work.spriteMotion.velocityX = 0.0f;
        gTasks[taskId].work.spriteMotion.velocityY =
            (move = (struct ConstantMoveCommand *)gTasks[taskId].command)->speed;
        gTasks[taskId].work.spriteMotion.accelerationX = 0.0f;
        gTasks[taskId].work.spriteMotion.accelerationY = 0.0f;
        gTasks[taskId].work.spriteMotion.remainingFrames = move->frames;
        gTasks[taskId].work.spriteMotion.stepIndex++;
    }
    UpdateSpriteTaskMotion(taskId);
    return 0;
}

/*
 * Task script command: moves the task's sprite along an arc to a point given as an offset from its
 * start, using the horizontal speed and the vertical acceleration (gravity) of the current step
 * of the command data.
 */
s32 RunArcMoveCommand(u8 taskId)
{
    s16 xPosition;
    s16 yPosition;
    float *steps;
    float gravity;
    s16 frameCount;
    s32 previousFrames;

    steps = ((struct ArcMoveCommand *)gTasks[taskId].command)->steps;
    if (gTasks[taskId].work.spriteMotion.stepIndex == 0)
    {
        GetSpriteTaskPosition(taskId, &xPosition, &yPosition);
        gTasks[taskId].work.spriteMotion.x = (float)xPosition;
        gTasks[taskId].work.spriteMotion.y = (float)yPosition;
        gTasks[taskId].work.spriteMotion.endX = steps[0] + gTasks[taskId].work.spriteMotion.x;
        gTasks[taskId].work.spriteMotion.endY = steps[1] + gTasks[taskId].work.spriteMotion.y;
        gTasks[taskId].work.spriteMotion.velocityX = steps[2];
        gTasks[taskId].work.spriteMotion.accelerationX = 0.0f;
        gTasks[taskId].work.spriteMotion.accelerationY = gravity = steps[3];
        frameCount = (s16)((gTasks[taskId].work.spriteMotion.endX - gTasks[taskId].work.spriteMotion.x)
                           / gTasks[taskId].work.spriteMotion.velocityX);
        if (frameCount < 0)
        {
            frameCount = -frameCount;
        }
        /* The vertical speed that reaches endY in frameCount frames under the gravity. */
        gTasks[taskId].work.spriteMotion.velocityY =
            -gravity * (float)(frameCount - 1) * 0.5f
            + (gTasks[taskId].work.spriteMotion.endY - gTasks[taskId].work.spriteMotion.y)
                  / (float)frameCount;
        gTasks[taskId].work.spriteMotion.remainingFrames = frameCount;
        gTasks[taskId].work.spriteMotion.stepIndex += 1;
    }
    gTasks[taskId].work.spriteMotion.x += gTasks[taskId].work.spriteMotion.velocityX;
    gTasks[taskId].work.spriteMotion.y += gTasks[taskId].work.spriteMotion.velocityY;
    gTasks[taskId].work.spriteMotion.velocityX += gTasks[taskId].work.spriteMotion.accelerationX;
    gTasks[taskId].work.spriteMotion.velocityY += gTasks[taskId].work.spriteMotion.accelerationY;
    SetSpriteTaskPosition(taskId, (s16)gTasks[taskId].work.spriteMotion.x,
                          (s16)gTasks[taskId].work.spriteMotion.y);
    previousFrames = gTasks[taskId].work.spriteMotion.remainingFrames--;
    if (previousFrames == 0)
    {
        gTasks[taskId].work.spriteMotion.stepIndex = previousFrames;
        gTasks[taskId].command = (void *)((s32)gTasks[taskId].command + SCRIPT_COMMAND_SIZE);
        SetSpriteTaskPosition(taskId, (s16)gTasks[taskId].work.spriteMotion.endX,
                              (s16)gTasks[taskId].work.spriteMotion.endY);
    }
    return 0;
}

/*
 * Task script command: restarts the task's sprite on the animation script whose address is given
 * in the command, then moves to the next command.
 */
u8 RunSetAnimationScriptCommand(u8 taskId)
{
    SetSpriteTaskAnimationScript(taskId,
                                 (s32)((struct AnimationScriptCommand *)gTasks[taskId].command)->data);
    gTasks[taskId].command = (struct AnimationScriptCommand *)gTasks[taskId].command + 1;
    return TRUE;
}

/*
 * Task script command: restarts the task's sprite on the animation number given in the command,
 * taken from its current animation table, then moves to the next command.
 */
u8 RunSetAnimationCommand(u8 taskId)
{
    SetSpriteTaskAnimation(taskId, ((struct AnimationCommand *)gTasks[taskId].command)->animation);
    gTasks[taskId].command = (struct AnimationCommand *)gTasks[taskId].command + 1;
    return TRUE;
}
