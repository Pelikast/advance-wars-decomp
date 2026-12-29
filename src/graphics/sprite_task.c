/*
 * Sprite task transforms and animation callbacks: enabling and disabling the affine transform of
 * a task's sprite, toggling double-size drawing, calling an animation callback and stopping all
 * running sprite animations.
 */

#include "system.h"
#include "graphics.h"

#define AFFINE_ENABLED_FLAG   1
#define DOUBLE_SIZE_FLAG      2 /* also hides a sprite that is not affine */
#define SPRITE_ANIMATION_SIZE 0x4C
#define LAST_SPRITE_ANIMATION 39

/*
 * Sprite attributes of a transformed sprite: byte 1 bit 0 enables the affine transform, and byte
 * 3 holds the transform slot split over three fields plus the double-size field.
 */
struct SpriteTransformAttributes
{
    u8 unk0;
    u8 flags; /* bit 0 = affine transform enabled */
    u8 unk2;
    u8 unk3Bit0 : 1;
    u8 matrixSlotLow : 3;  /* slot bits 0-2 */
    u8 matrixSlotBit3 : 1; /* slot bit 3 */
    u8 matrixSlotBit4 : 1; /* slot bit 4 */
    u8 size : 2;
    u8 filler[4];
};

/* The same attributes with the affine enable flag split out of byte 1, to clear it. */
struct SpriteTransformBits
{
    u8 unk0;
    u8 affineEnabled : 1;
    u8 isDoubleSizeOrHidden : 1;
    u8 unk1Rest : 6;
    u8 unk2;
    u8 unk3Bit0 : 1;
    u8 matrixSlotLow : 3;
    u8 matrixSlotBit3 : 1;
    u8 matrixSlotBit4 : 1;
    u8 unk3Rest : 2;
};

#define SLOT_LOW_MASK 7 /* bits 0-2 of a transform slot */
#define SLOT_BIT3     8
#define SLOT_BIT4     0x10

struct SpriteAttributeBytes
{
    u8 byte0;
    s8 byte1; /* bit 1 = double-size or hide */
    u8 byte2;
    u8 byte3;
    u8 filler[4];
};

/* Reserves a rotation/scaling slot for the sprite of task taskNumber and enables it in its attributes. */
void EnableSpriteTaskTransform(s16 taskNumber)
{
    struct SpriteTransformAttributes attributes;
    u16 task = taskNumber;
    s32 slot;
    u8 slotByte;
    s8 slotSigned;

    slot = AllocateSpriteTransformSlot();
    gSpriteAnimations[gTasks[(s16)task].work.sprite.animationNumber].matrixSlot = slot;
    slotByte = slot;
    ReadSpriteTaskAttributes((s16)task, (s32 *)&attributes);
    attributes.flags |= AFFINE_ENABLED_FLAG;
    slotSigned = slotByte;
    attributes.matrixSlotLow = slotSigned & 7;
    attributes.matrixSlotBit3 = ((u8)(slotSigned & 8)) >> 3;
    attributes.matrixSlotBit4 = ((u8)(slotSigned & 0x10)) >> 4;
    SetSpriteTaskAttributes((s16)task, ((s32 *)&attributes)[0], ((s32 *)&attributes)[1]);
}

/* Releases the rotation/scaling slot of the sprite of task taskNumber and clears its transform bits. */
void DisableSpriteTaskTransform(s16 taskNumber)
{
    s32 attributes[2];
    struct SpriteAnimation *animations = gSpriteAnimations;
    struct Task *tasks = gTasks;
    struct Task *task = &tasks[taskNumber];

    FreeSpriteTransformSlot(animations[task->work.sprite.animationNumber].matrixSlot);
    animations[task->work.sprite.animationNumber].matrixSlot = -1;
    ReadSpriteTaskAttributes(taskNumber, &attributes[0]);
    ((struct SpriteTransformBits *)&attributes[0])->affineEnabled = 0;
    ((struct SpriteTransformBits *)&attributes[0])->isDoubleSizeOrHidden = 0;
    ((struct SpriteTransformBits *)&attributes[0])->matrixSlotLow = 0;
    ((struct SpriteTransformBits *)&attributes[0])->matrixSlotBit3 = 0;
    ((struct SpriteTransformBits *)&attributes[0])->matrixSlotBit4 = 0;
    SetSpriteTaskAttributes(taskNumber, attributes[0], attributes[1]);
}

/* Sets the double-size drawing area bit of the sprite of task taskNumber. */
void EnableSpriteTaskDoubleSize(s16 taskNumber)
{
    s32 attributes[2];

    ReadSpriteTaskAttributes(taskNumber, &attributes[0]);
    *((u8 *)((s8 *)&attributes[0] + 1)) = (u8)(*((u8 *)((s8 *)&attributes[0] + 1)) | DOUBLE_SIZE_FLAG);
    SetSpriteTaskAttributes(taskNumber, attributes[0], attributes[1]);
}

/* Clears the double-size drawing area bit of the sprite of task taskNumber. */
void DisableSpriteTaskDoubleSize(s16 taskNumber)
{
    s32 attributes[2];

    ReadSpriteTaskAttributes(taskNumber, &attributes[0]);
    *(s8 *)((u8 *)&attributes[0] + 1) &= -3; /* ~DOUBLE_SIZE_FLAG */
    SetSpriteTaskAttributes(taskNumber, attributes[0], attributes[1]);
}

/*
 * Calls the custom function attached to the sprite animation of task index, if there is one,
 * passing it the task number and the pointer callbackArg; does nothing for task -1.
 */
void CallSpriteAnimationCallback(s16 index, u16 *callbackArg)
{
    void (*callback)(s16, u16 *);

    if (index != -1)
    {
        callback = gSpriteAnimations[gTasks[index].work.sprite.animationNumber].callback;
        if (callback != NULL)
            callback(index, callbackArg);
    }
}

/* Ends every sprite animation that is currently in use. */
void EndAllSpriteAnimations(void)
{
    u8 animation;

    animation = 0;
    do
    {
        u32 *entry = (u32 *)&gSpriteAnimationScripts;
        if (*(entry + (animation * SPRITE_ANIMATION_SIZE / 4)) != 0)
        {
            EndSpriteAnimation(animation);
        }
        animation += 1;
    } while ((u32)animation <= LAST_SPRITE_ANIMATION);
}
