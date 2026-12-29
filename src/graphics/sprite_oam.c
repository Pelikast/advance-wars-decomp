/*
 * Sprite OAM buffer: byte access to the buffer, queuing and drawing sprites, hiding entries,
 * and the rotation/scaling transforms of the 32 affine slots.
 */

#include "system.h"
#include "graphics.h"

/* One OAM entry is 8 bytes: three attributes and one padding halfword. */
#define OAM_ENTRY_SIZE 8
/* The buffer holds the 128 entries of the hardware sprite memory. */
#define OAM_ENTRY_COUNT      128
#define OAM_BUFFER_SIZE      (OAM_ENTRY_COUNT * OAM_ENTRY_SIZE)
#define OAM_BUFFER_BYTE_MASK (OAM_BUFFER_SIZE - 1)

/*
 * Rotation/scaling slots of the hardware. Slot n uses the padding halfword of the entries
 * 4n to 4n + 3, that is the halfwords n * 16 + 3, + 7, + 11 and + 15 of the buffer.
 */
#define OAM_AFFINE_SLOT_COUNT 32

/* Scale of a sprite at normal size: 0x100 is 100%. */
#define SPRITE_SCALE_NORMAL 0x100

#define SPRITE_DRAW_TYPE_MASK    0xC0000000
#define SPRITE_DRAW_ADDRESS_MASK 0x3FFFFFFF

#define SPRITE_DRAW_ANIMATED    0
#define SPRITE_DRAW_SPRITE      0x40000000
#define SPRITE_DRAW_TRANSFORMED 0x80000000

/* One sprite waiting in the queue. The top two bits of graphics select the drawing routine. */
struct QueuedSprite
{
    s16 x;
    s16 y;
    s32 graphics;
    s16 attr;
    s16 aff;
    s64 animAttr;
};

/*
 * One halfword of the sprite buffer seen as a full bit field, so a write reads the old value
 * back first, as the affine matrix values of the hardware are stored this way.
 */
struct OamHalfword
{
    u16 value : 16;
};

/* One flag per rotation/scaling slot: 1 while the slot is reserved by an animation. */
extern volatile u8 gAnimationTransformSlotsUsed[OAM_AFFINE_SLOT_COUNT];

/* Returns the byte at the given position of the sprite buffer, kept within the buffer. */
u8 ReadOamBufferByte(s32 position)
{
    u8 *buffer = (u8 *)gOamBuffer;
    u8 *byteAddress;

    buffer = (position & OAM_BUFFER_BYTE_MASK) + buffer;
    byteAddress = buffer;
    return *byteAddress;
}

/* Writes a byte at the given position of the sprite buffer, kept within the buffer. */
void WriteOamBufferByte(s32 position, u8 byte)
{
    volatile u8 *byteAddress;

    byteAddress = (volatile u8 *)gOamBuffer;
    byteAddress = (position & OAM_BUFFER_BYTE_MASK) + byteAddress;
    *byteAddress = byte;
}

/* Returns the address of the sprite buffer. */
u16 *GetOamBuffer(void)
{
    return gOamBuffer;
}

/*
 * Resets all sprite drawing: empties the queue, frees the rotation/scaling slots and sets them to
 * normal size and angle 0, hides all sprites and copies the buffer to sprite memory.
 */
void InitSprites(void)
{
    s32 i;

    gSpriteQueueCount = 0;
    ResetSpriteQueue();
    gQueuedSpriteOamEnd = 0x10;
    gReservedSpriteCount = 0;
    i = 0;
    do
    {
        gAnimationTransformSlotsUsed[i] = 0;
        SetSpriteTransform(i, SPRITE_SCALE_NORMAL, SPRITE_SCALE_NORMAL, 0);
        i++;
    } while (i < OAM_AFFINE_SLOT_COUNT);
    HideAllOamBufferEntries();
    CopyOamBufferToHardware();
}

/*
 * Writes all sprites of the queue to the sprite buffer, choosing the animated, plain or transformed
 * drawing from the top two bits of the graphics address, then empties the queue.
 */
void DrawQueuedSprites(void)
{
    struct QueuedSprite *sprite;
    s32 graphics;
    s32 drawType;

    sprite = (struct QueuedSprite *)TakeNextQueuedSprite();
    if (sprite != NULL)
    {
        do
        {
            graphics = sprite->graphics;
            drawType = graphics & SPRITE_DRAW_TYPE_MASK;
            graphics &= SPRITE_DRAW_ADDRESS_MASK;
            switch (drawType)
            {
            case SPRITE_DRAW_ANIMATED:
                ((s32 (*)(s16, s16, s16, s32, s64, s16))WriteAnimatedSpriteToOamBuffer)(
                    *(volatile u16 *)&gQueuedSpriteOamEnd, sprite->x, sprite->y, graphics, sprite->animAttr,
                    sprite->aff);
                break;
            case SPRITE_DRAW_SPRITE:
                WriteSpriteToOamBuffer(gQueuedSpriteOamEnd, sprite->x, sprite->y, (u16 *)graphics,
                                       sprite->attr);
                break;
            case SPRITE_DRAW_TRANSFORMED:
                WriteTransformedSpriteToOamBuffer(gQueuedSpriteOamEnd, sprite->x, sprite->y, (u16 *)graphics,
                                                  sprite->attr);
                break;
            }
            (*(volatile u16 *)&gQueuedSpriteOamEnd) += *(u16 *)graphics;
            sprite = (struct QueuedSprite *)TakeNextQueuedSprite();
        } while (sprite != NULL);
    }
    gSpriteQueueCount = 0;
    ResetSpriteQueue();
}

/* Copies the whole sprite buffer to the hardware sprite memory. */
void CopyOamBufferToHardware(void)
{
    CopyMemoryFast((s32)gOamBuffer, 0x07000000, OAM_BUFFER_SIZE);
}

/* Returns the number of the next free entry in the sprite buffer. */
u16 GetOamBufferCount(void)
{
    return gQueuedSpriteOamEnd;
}

/* Hides the given number of sprite buffer entries starting at the given one: their y is moved
 * below the screen and their attributes cleared. */
void HideOamBufferEntries(s32 firstEntry, s32 entryCount)
{
    u16 *p = (u16 *)gOamBuffer;

    p = (u16 *)(firstEntry * OAM_ENTRY_SIZE + (s32)p);
    if (entryCount > 0)
    {
        do
        {
            *p++ = SCREEN_HEIGHT;
            *p++ = 0;
            *p = 0;
            p += 2;
            entryCount--;
        } while (entryCount != 0);
    }
}

/* Hides all 128 entries of the sprite buffer and sets the next free entry to 0. */
void HideAllOamBufferEntries(void)
{
    HideOamBufferEntries(0, OAM_ENTRY_COUNT);
    gQueuedSpriteOamEnd = 0;
}

/*
 * Writes the four hardware affine matrix values of a rotation/scaling slot to the sprite buffer.
 * The values sit in the padding halfword of the four entries of the slot.
 */
void SetSpriteTransformMatrix(s32 slot, u16 pa, u16 pb, u16 pc, u16 pd)
{
    u16 *buffer = gOamBuffer;
    s32 firstHalfword = slot * 0x10; /* slot's 32 bytes hold 16 halfwords */
    s32 paIndex, pbIndex, pcIndex, pdIndex;

    paIndex = firstHalfword + 3;
    ((volatile struct OamHalfword *)&buffer[paIndex])->value = pa;
    pbIndex = firstHalfword + 7;
    ((volatile struct OamHalfword *)&buffer[pbIndex])->value = pb;
    pcIndex = firstHalfword + 0xB;
    ((volatile struct OamHalfword *)&buffer[pcIndex])->value = pc;
    pdIndex = firstHalfword + 0xF;
    ((volatile struct OamHalfword *)&buffer[pdIndex])->value = pd;
}

/*
 * Reserves the first free rotation/scaling slot, searching from 0 to 31, and cancels its gradual
 * changes; returns its number or -1 if none is free. Used when a sprite animation is created.
 */
s32 AllocateAnimationTransformSlot(void)
{
    s32 i;

    for (i = 0; i < OAM_AFFINE_SLOT_COUNT; i++)
    {
        if (gAnimationTransformSlotsUsed[i] == 0)
        {
            gAnimationTransformSlotsUsed[i] = 1;
            gSpriteTransforms[i].scaleFramesLeft = 0;
            gSpriteTransforms[i].angleFramesLeft = 0;
            return i;
        }
    }
    return -1;
}

/* Marks a rotation/scaling slot as free in the list used by AllocateAnimationTransformSlot. */
void FreeAnimationTransformSlot(s32 slot)
{
    vu8 *ptr = &gAnimationTransformSlotsUsed[slot];
    u8 oldValue = *ptr; /* the read is needed to match */

    *ptr = 0;
}

/*
 * Computes the hardware affine matrix values of a rotation/scaling slot from its x scale, y scale
 * and angle, and writes them to the sprite buffer.
 */
void UpdateSpriteTransformMatrix(s32 slot)
{
    u8 *base = (u8 *)gSpriteTransforms;
    struct SpriteTransform *transform = (struct SpriteTransform *)(base + (slot << 4));
    s32 pa, pb, pc, pd;

    pa = (s16)(((s32)(GetCos(transform->angle) << 0x10) >> 0xE) / transform->scaleX);
    pb = (s16)((0 - ((s32)(GetSin(transform->angle) << 0x10) >> 0xE)) / transform->scaleY);
    pc = (s16)(((s32)(GetSin(transform->angle) << 0x10) >> 0xE) / transform->scaleX);
    pd = (s16)(((s32)(GetCos(transform->angle) << 0x10) >> 0xE) / transform->scaleY);
    ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(slot, pa, pb, pc, pd);
}

/*
 * Sets the x scale, y scale (0x100 is normal size) and angle in degrees of a rotation/scaling slot.
 */
void SetSpriteTransform(s32 slot, s16 scaleX, s16 scaleY, s16 angle)
{
    u8 *base = (u8 *)gSpriteTransforms;
    struct SpriteTransform *transform = (struct SpriteTransform *)(base + (slot << 4));

    transform->scaleX = scaleX;
    transform->scaleY = scaleY;
    transform->angle = angle;
    UpdateSpriteTransformMatrix(slot);
}

/* Sets the x and y scales (0x100 is normal size) of a rotation/scaling slot. */
void SetSpriteScale(s32 slot, s16 scaleX, s16 scaleY)
{
    u8 *base = (u8 *)gSpriteTransforms;
    struct SpriteTransform *transform = (struct SpriteTransform *)(base + (slot << 4));

    transform->scaleX = scaleX;
    transform->scaleY = scaleY;
    UpdateSpriteTransformMatrix(slot);
}

/* Sets the angle, in degrees, of a rotation/scaling slot. */
void SetSpriteAngle(s32 slot, s16 angle)
{
    u8 *base = (u8 *)gSpriteTransforms;
    struct SpriteTransform *transform = (struct SpriteTransform *)(base + (slot << 4));

    transform->angle = angle;
    UpdateSpriteTransformMatrix(slot);
}

/*
 * Makes a rotation/scaling slot change size gradually over the given number of frames, to the
 * given x and y scales.
 */
void StartSpriteScaleChange(s32 slot, s16 frames, s16 targetScaleX, s16 targetScaleY)
{
    u8 *base = (u8 *)gSpriteTransforms;
    struct SpriteTransform *transform = (struct SpriteTransform *)(base + (slot << 4));

    transform->scaleFramesLeft = frames;
    transform->targetScaleX = targetScaleX;
    transform->targetScaleY = targetScaleY;
}

/*
 * Makes a rotation/scaling slot turn gradually over the given number of frames, to the given
 * angle in degrees.
 */
void StartSpriteAngleChange(s32 slot, s16 frames, s16 targetAngle)
{
    u8 *base = (u8 *)gSpriteTransforms;
    struct SpriteTransform *transform = (struct SpriteTransform *)(base + (slot << 4));

    transform->angleFramesLeft = frames;
    transform->targetAngle = targetAngle;
}

/*
 * Advances the gradual scale and angle changes of all 32 rotation/scaling slots by one frame and
 * recomputes the slots that changed.
 */
void UpdateSpriteTransforms(void)
{
    s32 slot;
    s32 changed;
    u8 *base;
    struct SpriteTransform *transform;

    slot = 0;
    do
    {
        changed = 0;
        base = (u8 *)gSpriteTransforms;
        transform = (struct SpriteTransform *)((slot * 0x10) + base);
        if ((s16)transform->scaleFramesLeft != 0)
        {
            transform->scaleX =
                (s16)((u16)transform->scaleX
                      + (s32)(transform->targetScaleX - transform->scaleX) / (s16)transform->scaleFramesLeft);
            transform->scaleY =
                (s16)((u16)transform->scaleY
                      + (s32)(transform->targetScaleY - transform->scaleY) / (s16)transform->scaleFramesLeft);
            transform->scaleFramesLeft--;
            changed = 1;
        }
        if ((s16)transform->angleFramesLeft != 0)
        {
            transform->angle =
                (s16)((u16)transform->angle
                      + (s32)(transform->targetAngle - transform->angle) / (s16)transform->angleFramesLeft);
            transform->angleFramesLeft--;
            changed = 1;
        }
        if (changed != 0)
            UpdateSpriteTransformMatrix(slot);
        slot++;
    } while (slot < OAM_AFFINE_SLOT_COUNT);
}
