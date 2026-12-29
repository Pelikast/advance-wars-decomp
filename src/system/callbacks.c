/*
 * Callbacks run from the vertical blank handler: one-time callbacks queued for the next update,
 * and repeated callbacks run at every update until removed.
 */

#include "system.h"

#define CALLBACK_SLOT_COUNT 16

/* One-time callbacks waiting for the next update and how many are waiting. */
extern volatile s16 gDeferredCallbackCount;
extern void (*gDeferredCallbacks[CALLBACK_SLOT_COUNT])(void);

/* Functions called at every vertical blank update until removed. */
extern volatile u32 gFrameCallbacks[CALLBACK_SLOT_COUNT];

/* Empties the list of 16 callbacks that are to be run once. */
void ClearDeferredCallbacks(void)
{
    u8 i;

    gDeferredCallbackCount = 0;
    i = 0;
    do
    {
        gDeferredCallbacks[i] = NULL;
        i += 1;
    } while ((u32)i <= CALLBACK_SLOT_COUNT - 1);
}

/*
 * Adds a function to the list of callbacks to be run once at the next vertical blank update;
 * ignored if 16 are already waiting.
 */
void QueueDeferredCallback(s32 callback)
{
    if (gDeferredCallbackCount != CALLBACK_SLOT_COUNT)
    {
        gDeferredCallbacks[(s16)(gDeferredCallbackCount++)] = (void (*)(void))callback;
    }
}

/*
 * Calls all waiting one-time callbacks in order, then empties the list; called by the vertical
 * blank updates.
 */
void RunDeferredCallbacks(void)
{
    u8 i;
    s32 count;

    count = (s32)gDeferredCallbackCount;
    i = 0;
    if (count > 0)
    {
        do
        {
            gDeferredCallbacks[i]();
            i += 1;
        } while ((s32)i < (s32)gDeferredCallbackCount);
    }
    ClearDeferredCallbacks();
}

/* Empties the 16 slots of callbacks that are called at every vertical blank update until removed. */
void ClearFrameCallbacks(void)
{
    u8 i;

    i = 0;
    do
    {
        gFrameCallbacks[i] = 0;
        i += 1;
    } while ((u32)i <= CALLBACK_SLOT_COUNT - 1);
}

/* Stores a function in the first free slot of the 16 repeated callbacks; ignored if none is free. */
void AddFrameCallback(s32 callback)
{
    s32 *slot = (s32 *)gFrameCallbacks;

    while (slot < (s32 *)(gFrameCallbacks + CALLBACK_SLOT_COUNT))
    {
        if (*slot == 0)
        {
            *slot = callback;
            break;
        }
        slot++;
    }
}

/* Removes the first occurrence of a function from the 16 repeated callbacks. */
void RemoveFrameCallback(s32 callback)
{
    s32 *slot;
    u8 i;

    i = 0;
    if (gFrameCallbacks[0] == callback)
    {
        gFrameCallbacks[0] = 0;
        return;
    }
loop:
    i += 1;
    if ((u32)i <= CALLBACK_SLOT_COUNT - 1)
    {
        slot = (s32 *)&gFrameCallbacks[i];
        if (*slot == callback)
        {
            *slot = 0;
        }
        else
        {
            goto loop;
        }
    }
}

/*
 * Calls every function registered in the 16 repeated callback slots, leaving them registered;
 * called by the vertical blank updates.
 */
void RunFrameCallbacks(void)
{
    u16 i;

    i = 0;
    do
    {
        if (gFrameCallbacks[i] != 0)
        {
            ((void (*)(void))gFrameCallbacks[i])();
        }
        i += 1;
    } while ((u32)i <= CALLBACK_SLOT_COUNT - 1);
}
