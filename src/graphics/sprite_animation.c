/*
 * Sprite animations: the 40 animation entries, their scripts, frames, transforms and drawing.
 */

#include "system.h"
#include "graphics.h"
#include "title.h"

#define SPRITE_ANIMATION_SIZE       0x4C
#define SPRITE_ANIMATION_COUNT      40
#define SPRITE_ANIMATION_LAST       (SPRITE_ANIMATION_COUNT - 1)
#define SPRITE_ANIMATION_WORDS      (SPRITE_ANIMATION_SIZE / 4)
#define SPRITE_TRANSFORM_SLOT_COUNT 32
#define SPRITE_TRANSFORM_SLOT_LAST  (SPRITE_TRANSFORM_SLOT_COUNT - 1)

/* Positions and offsets hold 8 bits of fraction per pixel. */
#define FIXED_POINT_UNIT 256

/* Converts a whole-pixel coordinate to the fixed-point the animations hold. */
#define PIXEL_TO_FIXED(value) ((s32)(((value) << 16) >> 8))

/* A 100 percent scale is 1.0, written 0x100 in the transform's fixed-point format. */
#define PERCENT_ONE               100
#define SCALE_ONE                 0x100
#define PERCENT_TO_SCALE(percent) (((percent) * SCALE_ONE) / PERCENT_ONE)

/* Smallest scale used for a matrix, instead of 0 which cannot divide. */
#define SCALE_MINIMUM 2

/* ORed into a task number or matrix slot, gives -1: none. */
#define NONE_BITS 0xFFFF

/* Script words: the top 4 bits are the command, the low 12 the argument. */
#define SCRIPT_COMMAND_MASK    0xF000
#define SCRIPT_ARGUMENT_MASK   0x0FFF
#define SCRIPT_SUBCOMMAND_MASK 0x0F00
#define SCRIPT_FRAME_MASK      0x00FF

/* Script commands. */
enum
{
    SCRIPT_WAIT = 0x0000,
    SCRIPT_DRAW = 0x1000,
    SCRIPT_JUMP = 0x2000,
    SCRIPT_ANGLE = 0x5000,
    SCRIPT_SCALE = 0x6000,
    SCRIPT_FLAGS = 0xD000,
    SCRIPT_SIGNAL = 0xE000,
    SCRIPT_CONTROL = 0xF000,
};

/* Secondary commands of SCRIPT_CONTROL. */
enum
{
    SCRIPT_CONTROL_DRAW = 0x0F00, /* stay here and draw the current frame */
    SCRIPT_CONTROL_END = 0x0E00,
    SCRIPT_CONTROL_PRIORITY = 0x0A00,
    SCRIPT_CONTROL_SAVE_POSITION = 0x0900, /* the next runs start after this command */
};

/* Bits of the animation state flags, marking the transform commands already applied. */
enum
{
    SCRIPT_STATE_ANGLE_SET = 0x04,
    SCRIPT_STATE_ANGLE_CHANGING = 0x08,
    SCRIPT_STATE_SCALE_SET = 0x10,
    SCRIPT_STATE_SCALE_CHANGING = 0x20,
};

/* Bit of the animation flags that draws the frame through the rotation/scaling slot. */
#define ANIMATION_FLAG_TRANSFORMED 0x01

/* Variables shared with the rest of the sprite animation code. */
extern u16 gCurrentSpriteAnimation;
extern s32 gSpriteAnimationLimit;
extern s16 gSpriteTransformSlotsUsed[SPRITE_TRANSFORM_SLOT_COUNT];

/* The task number and matrix slot of a sprite animation, seen as unsigned (needed to match). */
struct SpriteAnimationLinks
{
    u16 taskNumber;
    u16 matrixSlot;
};

/*
 * Queues one frame of a sprite animation: a rotated/scaled sprite when the transformed flag is set,
 * otherwise a sprite template with its attributes added. x and y are in pixels.
 */
void QueueAnimationSprite(s32 flags, s32 x, s32 y, s32 frame, s32 priority, s32 transformSlot, u64 attributes,
                          u16 taskNumber)
{
    if (flags & ANIMATION_FLAG_TRANSFORMED)
    {
        QueueTransformedSprite(priority, x, y, frame, transformSlot);
        return;
    }
    QueueSpriteWithAttributes(priority, x, y, frame, attributes, (s16)taskNumber);
}

/*
 * Runs the script of sprite animation index, including rotation and scaling commands. step = 1
 * advances the timing, step = 0 draws the current frame.
 */
void RunTransformedSpriteAnimation(s32 index, s32 step)
{
    struct SpriteAnimation *animation;
    s16 *command;
    s32 argument;
    s32 scaleX;
    void **frame;
    s32 done;

    gCurrentSpriteAnimation = index;
    animation = &gSpriteAnimations[index];
    command = animation->currentCommand;
    done = FALSE; /* never set to TRUE, needed to match */
    while (!done && command != NULL)
    {
        switch ((u16)(*command & SCRIPT_COMMAND_MASK))
        {
        case SCRIPT_WAIT:
            if (step == 0)
                return;
            if (animation->delay != 0)
                animation->delay--;
            else
                animation->delay = (*command & SCRIPT_ARGUMENT_MASK) - 1;
            if (animation->delay == 0)
            {
                animation->currentCommand = command + 1;
                animation->state.fields.flags = 0;
            }
            return;
        case SCRIPT_JUMP:
            argument = *command & SCRIPT_ARGUMENT_MASK;
            command = animation->script;
            command += argument;
            break;
        case SCRIPT_DRAW:
            animation->frameNumber = *command & SCRIPT_FRAME_MASK;
            command++;
            if (step == 0)
            {
                frame = animation->frameTable;
                frame += animation->frameNumber;
                if (animation->attributes.bits.isHidden >= 0)
                    ((void (*)(s32, s32, s32, s32, s32, s32, u64, s16))QueueAnimationSprite)(
                        animation->drawFlags, (animation->x + animation->offsetX) / FIXED_POINT_UNIT,
                        (animation->y + animation->offsetY) / FIXED_POINT_UNIT, (s32)*frame,
                        animation->priority, animation->transformSlot, animation->attributes.all,
                        animation->taskNumber);
            }
            break;
        /* The angle and scale commands are applied once, then skipped until the next wait ends. */
        case SCRIPT_ANGLE:
            argument = *command & SCRIPT_ARGUMENT_MASK;
            command++;
            if (argument != 0)
            {
                if (animation->state.fields.flags & SCRIPT_STATE_ANGLE_CHANGING)
                {
                    command++;
                    break;
                }
                animation->state.fields.flags |= SCRIPT_STATE_ANGLE_CHANGING;
                StartSpriteAngleChange(animation->transformSlot, argument, *command++);
            }
            else
            {
                if (animation->state.fields.flags & SCRIPT_STATE_ANGLE_SET)
                {
                    command++;
                    break;
                }
                animation->state.fields.flags |= SCRIPT_STATE_ANGLE_SET;
                SetSpriteAngle(animation->transformSlot, *command++);
            }
            break;
        case SCRIPT_SCALE:
            argument = *command & SCRIPT_ARGUMENT_MASK;
            command++;
            scaleX = *command;
            command++;
            if (argument != 0)
            {
                if (animation->state.fields.flags & SCRIPT_STATE_SCALE_CHANGING)
                {
                    command++;
                    break;
                }
                animation->state.fields.flags |= SCRIPT_STATE_SCALE_CHANGING;
                StartSpriteScaleChange(animation->transformSlot, argument, PERCENT_TO_SCALE(scaleX),
                                       PERCENT_TO_SCALE(*command++));
            }
            else
            {
                if (animation->state.fields.flags & SCRIPT_STATE_SCALE_SET)
                {
                    command++;
                    break;
                }
                animation->state.fields.flags |= SCRIPT_STATE_SCALE_SET;
                SetSpriteScale(animation->transformSlot, PERCENT_TO_SCALE(scaleX),
                               PERCENT_TO_SCALE(*command++));
            }
            break;
        case SCRIPT_SIGNAL:
            animation->signal = *command & SCRIPT_ARGUMENT_MASK;
            command++;
            animation->currentCommand = command;
            break;
        case SCRIPT_FLAGS:
            animation->drawFlags = *command & SCRIPT_ARGUMENT_MASK;
            command++;
            break;
        case SCRIPT_CONTROL:
            switch (*command & SCRIPT_SUBCOMMAND_MASK)
            {
            case SCRIPT_CONTROL_DRAW:
                animation->currentCommand = command;
                if (step == 0)
                {
                    frame = animation->frameTable;
                    frame += animation->frameNumber;
                    if (animation->attributes.bits.isHidden >= 0)
                        ((void (*)(s32, s32, s32, s32, s32, s32, u64, s16))QueueAnimationSprite)(
                            animation->drawFlags, (animation->x + animation->offsetX) / FIXED_POINT_UNIT,
                            (animation->y + animation->offsetY) / FIXED_POINT_UNIT, (s32)*frame,
                            animation->priority, animation->transformSlot, animation->attributes.all,
                            animation->taskNumber);
                }
                return;
            case SCRIPT_CONTROL_END:
                if (step != 0)
                    EndSpriteAnimation(index);
                return;
            case SCRIPT_CONTROL_PRIORITY:
                animation->priority = *command;
                command++;
                break;
            case SCRIPT_CONTROL_SAVE_POSITION:
                animation->currentCommand = command;
                command++;
                animation->currentCommand++;
                break;
            }
            break;
        }
    }
}

/*
 * Sets up sprite animation entry index with script, frameTable, priority and transformSlot. If
 * transformSlot is above 31 a slot is allocated; returns the entry number, or -1 if no transform
 * slot is free.
 */
s32 InitSpriteAnimation(s32 index, s16 *script, void **frameTable, s32 priority, s32 transformSlot)
{
    struct SpriteAnimation *animation;
    s32 slot;

    slot = transformSlot;
    if (slot > SPRITE_TRANSFORM_SLOT_LAST)
    {
        slot = AllocateAnimationTransformSlot();
        if (slot == -1)
            return slot;
    }
    animation = &gSpriteAnimations[index];
    animation->state.fields.flags = 0;
    animation->state.fields.unk00 = 0;
    animation->currentCommand = script;
    animation->script = script;
    animation->offsetY = 0;
    animation->offsetX = 0;
    animation->y = 0;
    animation->x = 0;
    animation->delay = 0;
    animation->frameTable = frameTable;
    animation->priority = priority;
    animation->transformSlot = slot;
    animation->drawFlags = 0;
    animation->signal = 0;
    animation->frameNumber = 0;
    ((struct SpriteAnimationLinks *)&animation->taskNumber)->taskNumber |= NONE_BITS;
    ((struct SpriteAnimationLinks *)&animation->taskNumber)->matrixSlot |= NONE_BITS;
    animation->scaleX = SCALE_ONE;
    animation->scaleY = SCALE_ONE;
    animation->angle = 0;
    animation->callback = NULL;
    animation->attributes.all = 0;
    if (index >= gSpriteAnimationLimit)
        gSpriteAnimationLimit = index + 1;
    return index;
}

/*
 * Sets up sprite animation entry index with script, frameTable and priority, using transform slot 0.
 */
s32 CreateSpriteAnimationAt(s32 index, s16 *script, void **frameTable, s32 priority)
{
    return InitSpriteAnimation(index, script, frameTable, priority, 0);
}

/*
 * Finds the first free sprite animation entry from first to last and initializes it with script,
 * frameTable, priority and transformSlot; returns the entry number or -1.
 */
s32 CreateSpriteAnimationInRange(s16 *script, void **frameTable, s32 priority, s32 transformSlot, s32 first,
                                 s32 last)
{
    s32 i;

    for (i = first; i <= last; i++)
    {
        if (gSpriteAnimations[i].currentCommand == NULL)
            return InitSpriteAnimation(i, script, frameTable, priority, transformSlot);
    }
    return -1;
}

/*
 * Creates a sprite animation in any free entry with script, frameTable, priority and transformSlot;
 * returns the entry number or -1 if no entry is free.
 */
s32 CreateTransformedSpriteAnimation(s16 *script, void **frameTable, s32 priority, s32 transformSlot)
{
    return CreateSpriteAnimationInRange(script, frameTable, priority, transformSlot, 0,
                                        SPRITE_ANIMATION_LAST);
}

/*
 * Creates a sprite animation with transform slot 0 in the first free entry from first to last,
 * with script, frameTable and priority.
 */
s32 CreateUntransformedSpriteAnimationInRange(s16 *script, void **frameTable, s32 priority, s32 first,
                                              s32 last)
{
    return CreateSpriteAnimationInRange(script, frameTable, priority, 0, first, last);
}

/*
 * Creates a sprite animation in any free entry with script, frameTable and priority, using
 * transform slot 0; returns the entry number or -1 if no entry is free.
 */
s32 CreateSpriteAnimation(s16 *script, void **frameTable, s32 priority)
{
    return CreateSpriteAnimationInRange(script, frameTable, priority, 0, 0, SPRITE_ANIMATION_LAST);
}

/*
 * Ends sprite animation index: if it belongs to a task, ends that task (which also frees the
 * sprite), otherwise frees the entry directly.
 */
void EndSpriteAnimation(s32 index)
{
    if (gSpriteAnimations[index].taskNumber != -1)
    {
        EndTask(gSpriteAnimations[index].taskNumber);
        return;
    }
    FreeSpriteAnimation(index);
}

/*
 * Marks sprite animation entry index as free and lowers the limit of entries in use when it was the
 * last one.
 */
void FreeSpriteAnimation(s32 index)
{
    s32 i;

    gSpriteAnimations[index].currentCommand = NULL;
    if (gSpriteAnimationLimit == index + 1)
    {
        for (i = index - 1; i >= 0; i--)
        {
            if (gSpriteAnimations[i].currentCommand != NULL)
            {
                gSpriteAnimationLimit = i + 1;
                break;
            }
        }
    }
}

/* Frees all 40 sprite animation entries and all 32 rotation/scaling slots. */
void ResetSpriteAnimations(void)
{
    s32 index;

    gSpriteAnimationLimit = 0;
    for (index = 0; index < SPRITE_ANIMATION_COUNT; index++)
        gSpriteAnimations[index].currentCommand = NULL;
    ResetSpriteTransformSlots();
}

/*
 * Advances every active sprite animation by one step, using the script runner that supports the
 * rotation and scaling commands.
 */
void UpdateTransformedSpriteAnimations(void)
{
    s32 index;

    for (index = 0; index < gSpriteAnimationLimit; index++)
    {
        if (gSpriteAnimations[index].currentCommand != NULL)
            RunTransformedSpriteAnimation(index, 1);
    }
}

/*
 * Draws every active sprite animation with the script runner that supports rotation and scaling,
 * and updates their matrices.
 */
void DrawTransformedSpriteAnimations(void)
{
    s32 index;

    for (index = 0; index < gSpriteAnimationLimit; index++)
    {
        if (gSpriteAnimations[index].currentCommand != NULL)
        {
            RunTransformedSpriteAnimation(index, 0);
            UpdateSpriteAnimationMatrix(index);
        }
    }
}

/* Sets the base position of sprite animation index to x and y, in pixels. */
void SetSpriteAnimationPosition(s32 index, s32 x, s32 y)
{
    struct SpriteAnimation *animation = &gSpriteAnimations[index];

    animation->x = PIXEL_TO_FIXED(x);
    animation->y = PIXEL_TO_FIXED(y);
}

/* Sets the offset added to the base position of sprite animation index to x and y, in pixels. */
void SetSpriteAnimationOffset(s32 index, s32 x, s32 y)
{
    struct SpriteAnimation *animation = &gSpriteAnimations[index];

    animation->offsetX = PIXEL_TO_FIXED(x);
    animation->offsetY = PIXEL_TO_FIXED(y);
}

/* Writes to x and y where sprite animation index is drawn (base position plus offset), in pixels. */
void GetSpriteAnimationScreenPosition(s32 index, s16 *x, s16 *y)
{
    struct SpriteAnimation *animation = &gSpriteAnimations[index];

    *x = (s16)((animation->x + animation->offsetX) / FIXED_POINT_UNIT);
    *y = (s16)((animation->y + animation->offsetY) / FIXED_POINT_UNIT);
}

/* Writes to x and y the base position of sprite animation index, in pixels. */
void GetSpriteAnimationPosition(s32 index, s16 *x, s16 *y)
{
    struct SpriteAnimation *animation = &gSpriteAnimations[index];

    *x = (s16)(animation->x / FIXED_POINT_UNIT);
    *y = (s16)(animation->y / FIXED_POINT_UNIT);
}

/* Writes to x and y the offset of sprite animation index, in pixels. */
void GetSpriteAnimationOffset(s32 index, s16 *x, s16 *y)
{
    struct SpriteAnimation *animation = &gSpriteAnimations[index];

    *x = (s16)(animation->offsetX / FIXED_POINT_UNIT);
    *y = (s16)(animation->offsetY / FIXED_POINT_UNIT);
}

/*
 * Returns the value last set by the signal command (0xE000) in the script of the given sprite
 * animation, without clearing it.
 */
s32 GetSpriteAnimationSignal(s32 index)
{
    struct SpriteAnimation *entry = &gSpriteAnimations[index];

    return entry->signal;
}

/*
 * Returns the value last set by the signal command (0xE000) in the script of sprite animation
 * index, and clears it.
 */
s32 TakeSpriteAnimationSignal(s32 index)
{
    struct SpriteAnimation *animation = &gSpriteAnimations[index];
    s32 signal = animation->signal;

    animation->signal = 0;
    return signal;
}

/* Returns the drawing priority of sprite animation index. */
u8 GetSpriteAnimationPriority(s32 index)
{
    struct SpriteAnimation *entry = &gSpriteAnimations[index];

    return entry->priority;
}

/* Always returns 0 (as a floating-point value); no caller seen. */
float ReturnZeroFloat(void)
{
    return 0.0f;
}

/* Returns the rotation/scaling slot number of the given sprite animation. */
u32 GetSpriteAnimationTransformSlot(int index)
{
    struct SpriteAnimation *entry = &gSpriteAnimations[index];

    return entry->transformSlot;
}

/* Marks all 32 sprite rotation/scaling slots as free. */
void ResetSpriteTransformSlots(void)
{
    u16 slot;

    for (slot = 0; slot < SPRITE_TRANSFORM_SLOT_COUNT; slot++)
        gSpriteTransformSlotsUsed[slot] = 0;
}

/*
 * Reserves a free sprite rotation/scaling slot, searching from 31 down to 0; returns its number,
 * or -1 if none is free.
 */
s32 AllocateSpriteTransformSlot(void)
{
    s16 slot;

    for (slot = SPRITE_TRANSFORM_SLOT_LAST; slot >= 0; slot--)
    {
        if (gSpriteTransformSlotsUsed[slot] == 0)
        {
            gSpriteTransformSlotsUsed[slot] = 1;
            return slot;
        }
    }
    return -1;
}

/* Releases a sprite rotation/scaling slot; does nothing for -1. */
void FreeSpriteTransformSlot(s16 slot)
{
    if (slot != -1)
    {
        gSpriteTransformSlotsUsed[slot] = 0;
    }
}

/*
 * Computes the rotation/scaling matrix of sprite animation index from its angle and its x and y
 * scales, and writes it to its hardware slot if it has one.
 */
void UpdateSpriteAnimationMatrix(s16 index)
{
    struct SpriteAnimation *animations;
    struct SpriteAnimation *animation;
    s16 scaleX;
    s16 scaleY;
    s32 matrix00;
    s32 matrix01;
    s32 matrix10;
    s32 matrix11;

    animations = gSpriteAnimations;
    animation = index + animations;
    if (animation->matrixSlot >= 0)
    {
        scaleY = animation->scaleY;
        scaleX = animation->scaleX;
        if (scaleX == 0)
            scaleX = SCALE_MINIMUM;
        if (scaleY == 0)
            scaleY = SCALE_MINIMUM;
        /* Sines have 14 bits of fraction, scales and matrix values 8. */
        matrix00 = (s16)((GetCos(animation->angle) * 4) / scaleX);
        matrix01 = (s16)(-(GetSin(animation->angle) * 4) / scaleY);
        matrix10 = (s16)((GetSin(animation->angle) * 4) / scaleX);
        matrix11 = (s16)((GetCos(animation->angle) * 4) / scaleY);
        ((void (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(animation->matrixSlot, matrix00,
                                                                      matrix01, matrix10, matrix11);
    }
}

/*
 * Starts animation number animationNumber of an animation set, with priority, in the first free
 * entry; returns the entry number or -1. The search looks one entry past the last one.
 */
s32 CreateSpriteAnimationFromSet(void **set, s16 animationNumber, s16 priority)
{
    s16 index;

    for (index = 0; index <= SPRITE_ANIMATION_COUNT; index++)
    {
        if (gSpriteAnimations[index].currentCommand == NULL)
            return (s16)((s32 (*)(s32, void **, s16, s16))InitSpriteAnimationFromSet)(
                index, set, animationNumber, priority);
    }
    return -1;
}

/*
 * Sets up sprite animation entry index with script number animationNumber of an animation set, its
 * frame table and priority; returns the entry number. A set is a frame table followed by scripts.
 */
s16 InitSpriteAnimationFromSet(s16 index, void **set, s32 animationNumber, s8 priority)
{
    struct SpriteAnimation *animation;

    animation = &gSpriteAnimations[index];
    animation->state.fields.flags = 0;
    animation->state.fields.unk00 = 0;
    animation->offsetY = 0;
    animation->offsetX = 0;
    animation->y = 0;
    animation->x = 0;
    animation->delay = 0;
    animation->animationSet = set;
    animation->currentCommand = animation->script = set[(s16)animationNumber + 1];
    animation->frameTable = set[0];
    animation->priority = priority;
    animation->drawFlags = 0;
    animation->signal = 0;
    animation->frameNumber = 0;
    ((struct SpriteAnimationLinks *)&animation->taskNumber)->taskNumber |= NONE_BITS;
    ((struct SpriteAnimationLinks *)&animation->taskNumber)->matrixSlot |= NONE_BITS;
    animation->scaleX = SCALE_ONE;
    animation->scaleY = SCALE_ONE;
    animation->angle = 0;
    animation->transformSlot = 0;
    animation->callback = NULL;
    animation->attributes.all = 0;
    if (index >= gSpriteAnimationLimit)
        gSpriteAnimationLimit = index + 1;
    return index;
}

/*
 * Runs the script of sprite animation index. step = 1 advances the timing, step = 0 draws the
 * current frame unless it is hidden or in the off phase of blinking.
 */
void RunSpriteAnimation(s32 index, s32 step)
{
    struct SpriteAnimation *animation;
    s16 *command;
    s32 done;
    s32 offset;
    void **frame;

    gCurrentSpriteAnimation = index;
    animation = &gSpriteAnimations[index];
    command = animation->currentCommand;
    while (command != NULL)
    {
        done = FALSE; /* never set to TRUE, needed to match */
        switch ((u16)(*command & SCRIPT_COMMAND_MASK))
        {
        case SCRIPT_WAIT:
            if (step != 0)
            {
                if (animation->delay != 0)
                    animation->delay--;
                else
                    animation->delay = (*command & SCRIPT_ARGUMENT_MASK) - 1;
                if (animation->delay == 0)
                    animation->currentCommand = command + 1;
            }
            return;
        case SCRIPT_JUMP:
            offset = *command & SCRIPT_ARGUMENT_MASK;
            command = animation->script;
            command += offset;
            break;
        case SCRIPT_DRAW:
            animation->frameNumber = *command & SCRIPT_FRAME_MASK;
            command++;
            if (step == 0)
            {
                frame = animation->frameTable;
                frame += animation->frameNumber;
                if (animation->attributes.bits.isHidden >= 0
                    && (animation->attributes.bits.isBlinking >= 0 || (gFrameCounter & 1)))
                    ((s32 (*)(s32, s32, s32, s32, u64, s16))QueueSpriteForTask)(
                        animation->priority, (animation->x + animation->offsetX) / FIXED_POINT_UNIT,
                        (animation->y + animation->offsetY) / FIXED_POINT_UNIT, (s32)*frame,
                        animation->attributes.all, animation->taskNumber);
            }
            break;
        case SCRIPT_SIGNAL:
            animation->signal = *command & SCRIPT_ARGUMENT_MASK;
            command++;
            animation->currentCommand = command;
            break;
        case SCRIPT_CONTROL:
            switch (*command & SCRIPT_SUBCOMMAND_MASK)
            {
            case SCRIPT_CONTROL_DRAW:
                animation->currentCommand = command;
                if (step == 0)
                {
                    frame = animation->frameTable;
                    frame += animation->frameNumber;
                    if (animation->attributes.bits.isHidden >= 0
                        && (animation->attributes.bits.isBlinking >= 0 || (gFrameCounter & 1)))
                        ((s32 (*)(s32, s32, s32, s32, u64, s16))QueueSpriteForTask)(
                            animation->priority, (animation->x + animation->offsetX) / FIXED_POINT_UNIT,
                            (animation->y + animation->offsetY) / FIXED_POINT_UNIT, (s32)*frame,
                            animation->attributes.all, animation->taskNumber);
                }
                return;
            case SCRIPT_CONTROL_END:
                if (step != 0)
                    EndSpriteAnimation(index);
                return;
            case SCRIPT_CONTROL_PRIORITY:
                animation->priority = *command;
                command++;
                break;
            case SCRIPT_CONTROL_SAVE_POSITION:
                animation->currentCommand = command;
                command++;
                animation->currentCommand++;
                break;
            }
            break;
        }
        if (done)
            break;
    }
}

/*
 * Draws the current frame of every active sprite animation and updates their rotation/scaling
 * matrices.
 */
void DrawSpriteAnimations(void)
{
    s32 i;

    for (i = 0; i < gSpriteAnimationLimit; i++)
    {
        if (gSpriteAnimations[i].currentCommand != NULL)
        {
            RunSpriteAnimation(i, 0);
            UpdateSpriteAnimationMatrix(i);
        }
    }
}

/* Advances the script of every active sprite animation by one step. */
void UpdateSpriteAnimations(void)
{
    s32 i;

    for (i = 0; i < gSpriteAnimationLimit; i++)
    {
        if (gSpriteAnimations[i].currentCommand != NULL)
            RunSpriteAnimation(i, 1);
    }
}
