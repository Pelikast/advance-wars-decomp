/*
 * Sprite drawing queue and sprite buffer (OAM buffer).
 *
 * During a frame, the game puts sprites and drawing functions in a queue sorted by priority.
 * FlushSpriteQueue then writes the queued sprites to the sprite buffer, which is copied to sprite
 * memory. A sprite template is a part count followed by three attributes for each part (hardware
 * sprite). The first 16 entries of the buffer are reserved for sprites written without the queue.
 */

#include "system.h"
#include "graphics.h"
#include "lib.h"

#define SPRITE_MEMORY 0x07000000

/* The sprite buffer: 128 entries of 4 halfwords (three attributes, and one that is left alone) */
#define OAM_ENTRY_COUNT      128
#define OAM_ENTRY_SIZE       8
#define OAM_ENTRY_HALFWORDS  4
#define RESERVED_ENTRY_COUNT 16
#define QUEUED_ENTRY_COUNT   (OAM_ENTRY_COUNT - RESERVED_ENTRY_COUNT)

/* Attribute 0 of a hardware sprite */
#define ATTR0_Y_MASK       0xFF
#define ATTR0_Y_SIGN       0x80
#define ATTR0_Y_VALUE_MASK 0x7F   /* y without its sign */
#define ATTR0_FLAGS_MASK   0xFF00 /* everything but y */
#define ATTR0_AFFINE       0x100
#define ATTR0_DOUBLE_SIZE  0x200
#define ATTR0_SHAPE_MASK   0xC000

/* Attribute 1 of a hardware sprite */
#define ATTR1_X_MASK              0x1FF
#define ATTR1_X_SIGN              0x100
#define ATTR1_X_VALUE_MASK        0xFF   /* x without its sign */
#define ATTR1_FLAGS_MASK          0xFE00 /* everything but x */
#define ATTR1_MATRIX_MASK         0x3E00
#define ATTR1_FLIP_X              0x1000
#define ATTR1_FLIP_Y              0x2000
#define ATTR1_FLIP_MASK           (ATTR1_FLIP_X | ATTR1_FLIP_Y)
#define ATTR1_NEITHER_X_NOR_FLIPS (ATTR1_FLAGS_MASK & ~ATTR1_FLIP_MASK)
#define ATTR1_SIZE_MASK           0xC000
#define ATTR1_SIZE_16             0x4000
#define ATTR1_SIZE_32             0x8000
#define ATTR1_SIZE_64             0xC000

/* Scale of a sprite animation shown at its normal size */
#define NORMAL_SCALE 0x100

/* Flags added to the address in a queue entry */
#define QUEUE_TRANSFORMED   0x40000000
#define QUEUE_DRAW_CALLBACK 0x80000000

/* The three attributes of one hardware sprite. */
struct SpritePart
{
    u16 attribute0; /* y, mode, shape */
    u16 attribute1; /* x, flips or matrix, size */
    u16 attribute2; /* tile, priority, palette */
};

/* The same attributes, packed in the 64-bit value that the drawing queue receives. */
struct QueuedAttributes
{
    u32 yAndMode : 12;
    u32 isMosaic : 1;
    u32 is256Colors : 1;
    u32 shapeAndAttribute1 : 18;
    u32 attribute2;
};

/* Width or height of the part being written, from its shape and its size */
#define CURRENT_PART_SIZE(table) \
    table[(gCurrentSpritePart.attribute0 & ATTR0_SHAPE_MASK) >> 14] \
         [(gCurrentSpritePart.attribute1 & ATTR1_SIZE_MASK) >> 14][0]

extern struct SpriteQueueEntry gSpriteQueue[];
extern u16 gAffineSlotAttributeBits[]; /* matrix number of each slot, in place for attribute 1 */
extern s16 gCurrentSpriteTask;         /* task of the sprite being written, -1 = none */
extern struct SpritePart gCurrentSpritePart;
extern void (*gSpritePartCallback)(s16 taskNumber, struct SpritePart *part);
extern s16 gSpritePartWidths[][4][2];  /* pixels, by shape and size */
extern s16 gSpritePartHeights[][4][2]; /* pixels, by shape and size */
extern u16 gQueuedSpriteOam[];         /* entry 16 of the sprite buffer */

/* Returns the number of hardware sprites a sprite template is made of. */
u16 GetSpriteTemplatePartCount(u16 *template)
{
    return *template;
}

/*
 * Adds a sprite to the drawing queue, with attributes to add to those of its template.
 * Returns 1 if the queue insertion fails, otherwise 0.
 */
s32 QueueSpriteWithAttributes(s32 priority, s32 x, s32 y, s32 template, s64 attributes, s16 taskNumber)
{
    gSpriteQueue[gSpriteQueueCount].x = x;
    gSpriteQueue[gSpriteQueueCount].y = y;
    gSpriteQueue[gSpriteQueueCount].templateAndFlags = template;
    gSpriteQueue[gSpriteQueueCount].parameter = 0;
    gSpriteQueue[gSpriteQueueCount].attributes = attributes;
    gSpriteQueue[gSpriteQueueCount].taskNumber = taskNumber;
    if (InsertInSpriteQueue(&gSpriteQueue[gSpriteQueueCount], priority) == -1)
        return 1;
    gSpriteQueueCount++;
    return 0;
}

/*
 * Turns the top two bits of a sprite attribute into a size in pixels: 8, 16, 32 or 64.
 * Exact for the size bits of a square sprite.
 */
s32 GetSpriteSizeFromAttribute(s32 attribute)
{
    switch (attribute & ATTR1_SIZE_MASK)
    {
    case ATTR1_SIZE_16:
        return 16;
    case ATTR1_SIZE_32:
        return 32;
    case ATTR1_SIZE_64:
        return 64;
    default:
        return 8;
    }
}

/*
 * Writes all parts of a sprite template to the sprite buffer from a given entry, moved to x and y.
 * The parts that rotate or scale use the matrix of the given slot. Returns 1 if there is no room.
 */
s32 WriteSpriteToOamBuffer(s32 firstEntry, s32 x, s32 y, u16 *template, s32 slot)
{
    u16 *templateData;
    u16 *oam;
    s32 partCount;
    s32 i;
    s32 attribute;
    s32 position;

    templateData = template;
    partCount = *templateData++;
    if (firstEntry + partCount > OAM_ENTRY_COUNT)
        return 1;

    oam = gOamBuffer;
    oam += firstEntry * OAM_ENTRY_HALFWORDS;
    for (i = 0; i < partCount; i++)
    {
        attribute = *templateData++;
        position = (attribute & ATTR0_Y_MASK) + y;
        position &= ATTR0_Y_MASK;
        *oam++ = (attribute & ~ATTR0_Y_MASK) | position;

        if (attribute & ATTR0_AFFINE)
        {
            attribute = *templateData++;
            attribute &= (u16)~ATTR1_MATRIX_MASK;
            attribute |= gAffineSlotAttributeBits[slot];
        }
        else
        {
            attribute = *templateData++;
        }
        position = (attribute & ATTR1_X_MASK) + x;
        *oam++ = (attribute & ~ATTR1_X_MASK) | (position & ATTR1_X_MASK);

        *oam = *templateData++;
        oam += 2;
    }
    return 0;
}

/*
 * Adds a sprite marked as transformed to the drawing queue. The parameter is very likely its
 * rotation/scaling slot. Returns 1 if the queue insertion fails, otherwise 0.
 */
s32 QueueTransformedSprite(s32 priority, s32 x, s32 y, s32 template, u32 parameter)
{
    gSpriteQueue[gSpriteQueueCount].x = x;
    gSpriteQueue[gSpriteQueueCount].y = y;
    gSpriteQueue[gSpriteQueueCount].templateAndFlags = template | QUEUE_TRANSFORMED;
    gSpriteQueue[gSpriteQueueCount].parameter = parameter;
    if (InsertInSpriteQueue(&gSpriteQueue[gSpriteQueueCount], priority) == -1)
        return 1;
    gSpriteQueueCount++;
    return 0;
}

/*
 * Same as WriteSpriteToOamBuffer, but the position of each part is also rotated and scaled around
 * the origin of the sprite, with the angle and the scales of the slot.
 */
s32 WriteTransformedSpriteToOamBuffer(s32 firstEntry, s32 x, s32 y, u16 *template, s32 slot)
{
    u16 *templateData;
    s32 partCount;
    s32 i;
    s32 attribute0;
    s32 attribute1;
    s32 partX;
    s32 partY;
    u16 *oam;
    s32 screenX;
    s32 screenY;

    templateData = template;
    partCount = *templateData++;
    if (firstEntry + partCount > OAM_ENTRY_COUNT)
        return 1;

    oam = gOamBuffer;
    oam += firstEntry * OAM_ENTRY_HALFWORDS;
    for (i = 0; i < partCount; i++)
    {
        attribute0 = *templateData++;
        partY = attribute0 & ATTR0_Y_MASK;
        if (partY & ATTR0_Y_SIGN)
            partY |= ~ATTR0_Y_MASK;

        if (attribute0 & ATTR0_AFFINE)
        {
            attribute1 = *templateData++;
            attribute1 &= (u16)~ATTR1_MATRIX_MASK;
            attribute1 |= gAffineSlotAttributeBits[slot];
        }
        else
        {
            attribute1 = *templateData++;
        }
        partX = attribute1 & ATTR1_X_MASK;
        if (partX & ATTR1_X_SIGN)
            partX |= ~ATTR1_X_MASK;

        /* The center of the part is what turns; a double-size part is drawn in a box twice as big */
        if ((attribute0 & (ATTR0_AFFINE | ATTR0_DOUBLE_SIZE)) == (ATTR0_AFFINE | ATTR0_DOUBLE_SIZE))
        {
            s32 width, height;
            f32 centerX, minusCenterX, centerY;
            f32 xFromX, xFromY, yFromX, yFromY;

            partX += GetSpriteSizeFromAttribute(attribute1);
            partY += GetSpriteSizeFromAttribute(attribute0);

            width = GetSpriteSizeFromAttribute(attribute1);
            centerX = partX;
            xFromX = centerX * CalcCosRadians(gSpriteTransforms[slot].angle) / gSpriteTransforms[slot].scaleX;
            centerY = partY;
            xFromY = centerY * CalcSinRadians(gSpriteTransforms[slot].angle) / gSpriteTransforms[slot].scaleX;
            screenX = xFromX + xFromY + x - width;

            height = GetSpriteSizeFromAttribute(attribute0);
            minusCenterX = -partX;
            yFromX =
                minusCenterX * CalcSinRadians(gSpriteTransforms[slot].angle) / gSpriteTransforms[slot].scaleY;
            yFromY = centerY * CalcCosRadians(gSpriteTransforms[slot].angle) / gSpriteTransforms[slot].scaleY;
            screenY = yFromX + yFromY + y - height;
        }
        else
        {
            s32 width, height;
            f32 centerX, minusCenterX, centerY;
            f32 xFromX, xFromY, yFromX, yFromY;

            partX += GetSpriteSizeFromAttribute(attribute1) / 2;
            partY += GetSpriteSizeFromAttribute(attribute0) / 2;

            width = GetSpriteSizeFromAttribute(attribute1);
            centerX = partX;
            xFromX = centerX * CalcCosRadians(gSpriteTransforms[slot].angle) / gSpriteTransforms[slot].scaleX;
            centerY = partY;
            xFromY = centerY * CalcSinRadians(gSpriteTransforms[slot].angle) / gSpriteTransforms[slot].scaleX;
            screenX = xFromX + xFromY + x - width / 2;

            height = GetSpriteSizeFromAttribute(attribute0);
            minusCenterX = -partX;
            yFromX =
                minusCenterX * CalcSinRadians(gSpriteTransforms[slot].angle) / gSpriteTransforms[slot].scaleY;
            yFromY = centerY * CalcCosRadians(gSpriteTransforms[slot].angle) / gSpriteTransforms[slot].scaleY;
            screenY = yFromX + yFromY + y - height / 2;
        }

        *oam++ = (attribute0 & ~ATTR0_Y_MASK) | (screenY & ATTR0_Y_MASK);
        *oam++ = (attribute1 & ~ATTR1_X_MASK) | (screenX & ATTR1_X_MASK);
        *oam = *templateData++;
        oam += 2;
    }
    return 0;
}

/*
 * Adds a drawing function to the drawing queue, with two values stored in place of x and y, and a
 * parameter. Returns 1 if the queue insertion fails, otherwise 0. Not called directly.
 */
s32 QueueDrawCallbackWithParam(s32 priority, s32 firstValue, s32 secondValue, s32 function, u32 parameter)
{
    gSpriteQueue[gSpriteQueueCount].x = firstValue;
    gSpriteQueue[gSpriteQueueCount].y = secondValue;
    gSpriteQueue[gSpriteQueueCount].templateAndFlags = function | QUEUE_DRAW_CALLBACK;
    gSpriteQueue[gSpriteQueueCount].parameter = parameter;
    if (InsertInSpriteQueue(&gSpriteQueue[gSpriteQueueCount], priority) == -1)
        return 1;
    gSpriteQueueCount++;
    return 0;
}

/* Adds a sprite to the drawing queue with no extra attributes and no task. */
s32 QueueSpriteWithDefaultAttributes(s32 priority, s32 x, s32 y, s32 template)
{
    return QueueSpriteWithAttributes(priority, x, y, template, 0, NO_TASK);
}

/* Hides as many sprite buffer entries, from a given entry, as a sprite template has parts. */
void HideSpriteTemplateParts(s32 firstEntry, u16 *template)
{
    /* The cast is needed to match */
    HideOamBufferEntries(firstEntry, ((s32 (*)(u16 *))GetSpriteTemplatePartCount)(template));
}

/*
 * Calls the function attached to the animation of the sprite being drawn, giving it the task
 * number and the hardware sprite being built so that it can change it.
 */
void CallSpritePartCallback(void)
{
    gSpritePartCallback = gSpriteAnimations[gTasks[gCurrentSpriteTask].work.sprite.animationNumber].callback;
    gSpritePartCallback(gCurrentSpriteTask, &gCurrentSpritePart);
}

/*
 * Writes a sprite template to the sprite buffer from a given entry, moved to x and y. Adds the given
 * attributes to each part, applies the flips and the scale of the animation of the task, and lets
 * the callback of the animation change the part. Returns 1 if there is no room.
 */
s32 WriteAnimatedSpriteToOamBuffer(s16 firstEntry, s16 x, s16 y, u16 *template, struct SpritePart added,
                                   s16 taskNumber)
{
    s16 partCount;
    s16 i;
    u16 *oam;
    struct SpritePart *addedAttributes;
    u16 added0, added1, added2;
    s16 scaleX, scaleY;
    s32 isAffine;
    u16 attribute0, attribute1, attribute2;
    u16 flip;
    s32 partX, partY;

    isAffine = FALSE;
    partCount = *template++;
    if (firstEntry + partCount > OAM_ENTRY_COUNT)
        return 1;

    gCurrentSpriteTask = taskNumber;
    if (taskNumber != NO_TASK)
    {
        scaleX = gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber].scaleX;
        scaleY = gSpriteAnimations[gTasks[taskNumber].work.sprite.animationNumber].scaleY;
    }

    addedAttributes = &added; /* needed to match */
    added0 = addedAttributes->attribute0;
    added1 = addedAttributes->attribute1;
    added2 = addedAttributes->attribute2;
    oam = &gOamBuffer[firstEntry * OAM_ENTRY_HALFWORDS];
    for (i = 0; i < partCount; i++)
    {
        attribute0 = template[0];
        attribute1 = template[1];
        attribute2 = template[2];

        /* Positions are added without overflowing into the other bits; two flips cancel out */
        gCurrentSpritePart.attribute0 =
            ((attribute0 & ATTR0_FLAGS_MASK) + (added0 & ATTR0_FLAGS_MASK))
            | (((attribute0 & ATTR0_Y_MASK) + (added0 & ATTR0_Y_MASK)) & ATTR0_Y_MASK);
        gCurrentSpritePart.attribute1 =
            ((attribute1 & ATTR1_NEITHER_X_NOR_FLIPS) + (added1 & ATTR1_NEITHER_X_NOR_FLIPS))
            | (((attribute1 & ATTR1_X_MASK) + (added1 & ATTR1_X_MASK)) & ATTR1_X_MASK)
            | ((attribute1 & ATTR1_FLIP_MASK) ^ (added1 & ATTR1_FLIP_MASK));
        gCurrentSpritePart.attribute2 = attribute2 + added2;

        flip = gCurrentSpritePart.attribute1 & ATTR1_FLIP_MASK;
        if (added0 & ATTR0_AFFINE)
        {
            flip = 0;
            isAffine = TRUE;
        }

        partY = gCurrentSpritePart.attribute0 & ATTR0_Y_VALUE_MASK;
        if (gCurrentSpritePart.attribute0 & ATTR0_Y_SIGN)
            partY |= ~ATTR0_Y_VALUE_MASK;
        if (!isAffine && (added1 & ATTR1_FLIP_Y))
            partY = -(partY + CURRENT_PART_SIZE(gSpritePartHeights));

        partX = gCurrentSpritePart.attribute1 & ATTR1_X_VALUE_MASK;
        if (gCurrentSpritePart.attribute1 & ATTR1_X_SIGN)
            partX |= ~ATTR1_X_VALUE_MASK;
        if (!isAffine && (added1 & ATTR1_FLIP_X))
            partX = -(partX + CURRENT_PART_SIZE(gSpritePartWidths));

        if (isAffine)
        {
            /* Scale the position of the center; a double-size part is drawn in a box twice as big */
            if (added0 & ATTR0_DOUBLE_SIZE)
            {
                s32 width, height;

                width = CURRENT_PART_SIZE(gSpritePartWidths);
                partX += width;
                height = CURRENT_PART_SIZE(gSpritePartHeights);
                partY += height;
                partX = partX * scaleX / NORMAL_SCALE;
                partY = partY * scaleY / NORMAL_SCALE;
                partX = partX + x - width;
                partY = partY + y - height;
            }
            else
            {
                s32 halfWidth, halfHeight;

                halfWidth = CURRENT_PART_SIZE(gSpritePartWidths) / 2;
                partX += halfWidth;
                halfHeight = CURRENT_PART_SIZE(gSpritePartHeights) / 2;
                partY += halfHeight;
                partX = partX * scaleX / NORMAL_SCALE;
                partY = partY * scaleY / NORMAL_SCALE;
                partX = partX + x - halfWidth;
                partY = partY + y - halfHeight;
            }
        }
        else
        {
            partY += y;
            partX += x;
        }

        gCurrentSpritePart.attribute0 =
            (gCurrentSpritePart.attribute0 & ATTR0_FLAGS_MASK) | (partY & ATTR0_Y_MASK);
        gCurrentSpritePart.attribute1 =
            (gCurrentSpritePart.attribute1 & ATTR1_FLAGS_MASK) | (partX & ATTR1_X_MASK) | flip;
        CallSpriteAnimationCallback(taskNumber, &gCurrentSpritePart.attribute0);

        *oam++ = gCurrentSpritePart.attribute0;
        *oam++ = gCurrentSpritePart.attribute1;
        *oam = gCurrentSpritePart.attribute2;
        template += 3;
        oam += 2;
    }
    return 0;
}

/*
 * Adds a sprite to the drawing queue after clearing the mosaic and 256-color bits of its attributes,
 * which sprite animations use as their "hidden" and "blinking" flags.
 * Returns 1 if the queue insertion fails, otherwise 0.
 */
s32 QueueSpriteForTask(s32 priority, s32 x, s32 y, s32 template, struct QueuedAttributes attributes,
                       s16 taskNumber)
{
    gSpriteQueue[gSpriteQueueCount].x = x;
    gSpriteQueue[gSpriteQueueCount].y = y;
    gSpriteQueue[gSpriteQueueCount].templateAndFlags = template;
    gSpriteQueue[gSpriteQueueCount].parameter = 0;
    attributes.is256Colors = 0;
    attributes.isMosaic = 0;
    gSpriteQueue[gSpriteQueueCount].attributes = *(s64 *)&attributes;
    gSpriteQueue[gSpriteQueueCount].taskNumber = taskNumber;
    if (InsertInSpriteQueue(&gSpriteQueue[gSpriteQueueCount], priority) == -1)
        return 1;
    gSpriteQueueCount++;
    return 0;
}

/* Adds a sprite that belongs to no task to the drawing queue. Returns 0, or -1 on failure. */
s32 QueueSprite(s32 x, s32 y, s32 template, struct QueuedAttributes attributes, s16 priority)
{
    if (QueueSpriteForTask(priority, x, y, template, attributes, NO_TASK) != 0)
        return -1;
    else
        return 0;
}

/*
 * Adds a function to the drawing queue, to be called when the queue is drawn.
 * Returns 0, or -1 on failure.
 */
s32 QueueDrawCallback(s32 function, s16 priority)
{
    s64 noAttributes = 0;

    /* The cast passes the attributes as one 64-bit value */
    if (((s32 (*)(s32, s32, s32, s32, s64, s16))QueueSpriteForTask)(
            priority, 0, 0, function | QUEUE_DRAW_CALLBACK, noAttributes, NO_TASK)
        != 0)
        return -1;
    else
        return 0;
}

/* Adds a sprite with no extra attributes and no task to the drawing queue. */
s32 QueuePlainSprite(s32 x, s32 y, s32 template, s16 priority)
{
    /* The cast passes the attributes as one 64-bit value */
    return ((s32 (*)(s32, s32, s32, s64, s16))QueueSprite)(x, y, template, 0, priority);
}

/*
 * Goes through the drawing queue in priority order, calling the queued functions and writing the
 * queued sprites to the sprite buffer, then empties the queue. Used by every frame update.
 */
void FlushSpriteQueue(void)
{
    struct SpriteQueueEntry *entry;
    s32 template;

    entry = (struct SpriteQueueEntry *)TakeNextQueuedSprite();
    while (entry != NULL)
    {
        template = entry->templateAndFlags;
        if (template < 0) /* QUEUE_DRAW_CALLBACK is set */
        {
            ((void (*)(void))(template & ~QUEUE_DRAW_CALLBACK))();
        }
        /* The cast passes the attributes as the 64-bit value of the queue entry */
        else if (((s32 (*)(s16, s16, s16, u16 *, s64, s16))WriteAnimatedSpriteToOamBuffer)(
                     *(vu16 *)&gQueuedSpriteOamEnd, entry->x, entry->y, (u16 *)template, entry->attributes,
                     entry->taskNumber)
                 == 0)
        {
            *(vu16 *)&gQueuedSpriteOamEnd += *(u16 *)template; /* the part count */
        }
        entry = (struct SpriteQueueEntry *)TakeNextQueuedSprite();
    }
    gSpriteQueueCount = 0;
    ResetSpriteQueue();
}

/*
 * Writes a sprite template directly into the 16 reserved first entries of the sprite buffer, with a
 * value added to the tile and palette attribute. Does nothing if there is no room.
 * Used for snow and rain.
 */
void AddReservedSprite(u16 x, u16 y, u16 *template, u16 addedAttribute2)
{
    s16 signedX;
    s16 signedY;
    s16 signedAttribute2;
    s16 partsLeft;
    u16 *oam;

    signedX = x;
    signedY = y;
    signedAttribute2 = addedAttribute2;

    partsLeft = template[0];
    if (*(vu16 *)&gReservedSpriteCount + partsLeft > RESERVED_ENTRY_COUNT)
        return;

    oam = &gOamBuffer[*(vu16 *)&gReservedSpriteCount * OAM_ENTRY_HALFWORDS];
    template++;

    while (partsLeft != 0)
    {
        *oam = (template[0] & ATTR0_FLAGS_MASK)
               | (((template[0] & ATTR0_Y_MASK) + (signedY & ATTR0_Y_MASK)) & ATTR0_Y_MASK)
               | (signedY & ~ATTR0_Y_MASK);
        oam++;
        *oam = (template[1] & ATTR1_FLAGS_MASK)
               | (((template[1] & ATTR1_X_MASK) + (signedX & ATTR1_X_MASK)) & ATTR1_X_MASK)
               | (signedX & ~ATTR1_X_MASK);
        oam++;
        *oam = template[2] + signedAttribute2;
        oam += 2;
        (gReservedSpriteCount)++;
        template += 3;
        partsLeft--;
    }
}

/* Hides all 128 sprite buffer entries and resets the counters of queued and reserved sprites. */
void ResetOamBuffer(void)
{
    HideOamBufferEntries(0, OAM_ENTRY_COUNT);
    gQueuedSpriteOamEnd = RESERVED_ENTRY_COUNT;
    gReservedSpriteCount = 0;
}

/* Hides sprite buffer entries 16 to 127, used by queued sprites, and resets their counter to 16. */
void ResetQueuedSpriteOam(void)
{
    HideOamBufferEntries(RESERVED_ENTRY_COUNT, QUEUED_ENTRY_COUNT);
    gQueuedSpriteOamEnd = RESERVED_ENTRY_COUNT;
}

/* Hides the 16 reserved first entries of the sprite buffer and resets their counter to 0. */
void ResetReservedSpriteOam(void)
{
    HideOamBufferEntries(0, RESERVED_ENTRY_COUNT);
    gReservedSpriteCount = 0;
}

/* Copies the whole sprite buffer to sprite memory. */
void CopyOamBuffer(void)
{
    CopyMemoryFast((s32)gOamBuffer, SPRITE_MEMORY, OAM_ENTRY_COUNT * OAM_ENTRY_SIZE);
}

/* Copies sprite buffer entries 16 to 127 to sprite memory. */
void CopyQueuedSpriteOam(void)
{
    CopyMemoryFast((s32)gQueuedSpriteOam, SPRITE_MEMORY + RESERVED_ENTRY_COUNT * OAM_ENTRY_SIZE,
                   QUEUED_ENTRY_COUNT * OAM_ENTRY_SIZE);
}

/* Copies the 16 reserved first entries of the sprite buffer to sprite memory. */
void CopyReservedSpriteOam(void)
{
    CopyMemoryFast((s32)gOamBuffer, SPRITE_MEMORY, RESERVED_ENTRY_COUNT * OAM_ENTRY_SIZE);
}
