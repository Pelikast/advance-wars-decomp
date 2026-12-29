/*
 * Field Training event script conditions: one-time event flags, cursor position checks,
 * and CO power meter checks.
 */

#include "map.h"
#include "co.h"
#include "campaign.h"

/* Packed cursor position: column x and row y, as compared by script conditions. */
#define CURSOR_PACKED(x, y) (((y) << 16) | (x))

/* Event scripts and flag used by the CO power checks. */
extern u8 gCoPowerReadyAfterMoveEventScript;
extern u8 gCoPowerReadyEventScript;

/* Third one-time event flag byte. */
extern u8 *gOneTimeEventFlagsPtr3;

/* Unknown event script ended by EndFieldTrainingEvent. */
extern u8 gFieldTrainingEventScript;

/* Bit masks of a one-time event flag byte. */
#define EVENT_FLAG_BIT_0    0x01
#define EVENT_FLAG_BIT_1    0x02
#define EVENT_FLAG_BIT_2    0x04
#define EVENT_FLAG_BIT_3    0x08
#define EVENT_FLAG_BITS_0_1 0x03
#define EVENT_FLAG_BITS_0_2 0x07
#define EVENT_FLAG_BITS_2_7 0xFC
#define EVENT_FLAG_BITS_3_7 0xF8

/*
 * Script condition that triggers its event only once, using bit 2 of the second one-time event
 * flag byte; always returns 0.
 */
s32 TriggerOneTimeEventSet2Bit2(void)
{
    if (!(EVENT_FLAG_BIT_2 & *gOneTimeEventFlagsPtr2))
    {
        *gOneTimeEventFlagsPtr2 = EVENT_FLAG_BIT_2 | *gOneTimeEventFlagsPtr2;
        gEventTriggered[0] = 1;
    }
    return 0;
}

/*
 * Script condition that triggers its event only while bits 3 to 7 of the second one-time event
 * flag byte are all zero, then sets bit 3; always returns 0.
 */
s32 TriggerOneTimeEventSet2Bit3(void)
{
    if (!(EVENT_FLAG_BITS_3_7 & *gOneTimeEventFlagsPtr2))
    {
        *gOneTimeEventFlagsPtr2 = (EVENT_FLAG_BITS_0_2 & *gOneTimeEventFlagsPtr2) | EVENT_FLAG_BIT_3;
        gEventTriggered[0] = 1;
    }
    return 0;
}

/*
 * Script condition that triggers the event and returns 1 when the map cursor is at x 3, y 7,
 * otherwise returns 0.
 */
s32 TriggerIfCursorAtX3Y7(void)
{
    if (gCursorPosition.value.packed == CURSOR_PACKED(3, 7))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/*
 * Script condition that triggers the event and returns 1 when the map cursor is at x 4, y 7,
 * otherwise returns 0.
 */
s32 TriggerIfCursorAtX4Y7(void)
{
    if (gCursorPosition.value.packed == CURSOR_PACKED(4, 7))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/*
 * Script condition that triggers the event and returns 1 when the map cursor is at x 2, y 7,
 * otherwise returns 0.
 */
s32 TriggerIfCursorAtX2Y7(void)
{
    if (gCursorPosition.value.packed == CURSOR_PACKED(2, 7))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/*
 * Script condition that triggers its event only once, using bit 0 of the third one-time event flag
 * byte; returns 1 when it triggers, otherwise 0.
 */
s32 TriggerOneTimeEventSet3Bit0(void)
{
    if ((*gOneTimeEventFlagsPtr3 & EVENT_FLAG_BIT_0) == 0)
    {
        *gOneTimeEventFlagsPtr3 = EVENT_FLAG_BIT_0 | *gOneTimeEventFlagsPtr3;
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/*
 * Script condition that triggers its event only once, using bit 1 of the third one-time event flag
 * byte; returns 1 when it triggers, otherwise 0.
 */
s32 TriggerOneTimeEventSet3Bit1(void)
{
    if ((*gOneTimeEventFlagsPtr3 & EVENT_FLAG_BIT_1) == 0)
    {
        *gOneTimeEventFlagsPtr3 = EVENT_FLAG_BIT_1 | *gOneTimeEventFlagsPtr3;
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/*
 * Script condition that triggers its event only while bits 2 to 7 of the third one-time event flag
 * byte are all zero, then sets bit 2; returns 1 when it triggers, otherwise 0.
 */
s32 TriggerOneTimeEventSet3Bit2(void)
{
    if ((EVENT_FLAG_BITS_2_7 & *gOneTimeEventFlagsPtr3) == 0)
    {
        *gOneTimeEventFlagsPtr3 = (EVENT_FLAG_BITS_0_1 & *gOneTimeEventFlagsPtr3) | EVENT_FLAG_BIT_2;
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/*
 * Script condition that triggers its event only once, using bit 0 of the second one-time event
 * flag byte; always returns 0.
 */
s32 TriggerOneTimeEventSet2Bit0(void)
{
    if (!(EVENT_FLAG_BIT_0 & *gOneTimeEventFlagsPtr2))
    {
        *gOneTimeEventFlagsPtr2 = EVENT_FLAG_BIT_0 | *gOneTimeEventFlagsPtr2;
        gEventTriggered[0] = 1;
    }
    return 0;
}

/*
 * Script condition that triggers the event and returns 1 when the map cursor is at x 9, y 6,
 * otherwise returns 0.
 */
s32 TriggerIfCursorAtX9Y6(void)
{
    if (gCursorPosition.value.packed == CURSOR_PACKED(9, 6))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/*
 * Script condition that triggers its event only once, using bit 1 of the first one-time event flag
 * byte; always returns 0.
 */
s32 TriggerOneTimeEventSet1Bit1(void)
{
    if (!(EVENT_FLAG_BIT_1 & *gOneTimeEventFlagsPtr))
    {
        *gOneTimeEventFlagsPtr = EVENT_FLAG_BIT_1 | *gOneTimeEventFlagsPtr;
        gEventTriggered[0] = 1;
    }
    return 0;
}

/*
 * Script condition that triggers its event only once, using bit 2 of the first one-time event flag
 * byte; always returns 0.
 */
s32 TriggerOneTimeEventSet1Bit2(void)
{
    if (!(EVENT_FLAG_BIT_2 & *gOneTimeEventFlagsPtr))
    {
        *gOneTimeEventFlagsPtr = EVENT_FLAG_BIT_2 | *gOneTimeEventFlagsPtr;
        gEventTriggered[0] = 1;
    }
    return 0;
}

/*
 * Script condition that triggers its event only once, using bit 3 of the first one-time event flag
 * byte; always returns 0.
 */
s32 TriggerOneTimeEventSet1Bit3(void)
{
    if (!(EVENT_FLAG_BIT_3 & *gOneTimeEventFlagsPtr))
    {
        *gOneTimeEventFlagsPtr = EVENT_FLAG_BIT_3 | *gOneTimeEventFlagsPtr;
        gEventTriggered[0] = 1;
    }
    return 0;
}

/*
 * Starts the event script that waits for player 1's power meter to be full at the end of a unit's
 * move.
 */
u16 StartCoPowerReadyAfterMoveEvent(void)
{
    StartEvent(&gCoPowerReadyAfterMoveEventScript);
}

/*
 * Installs the check of player 1's power meter as the function called when a unit finishes its
 * move.
 */
s32 SetCoPowerReadyMoveEndCheck(void)
{
    SetUnitMoveEndFunction(TriggerIfCoPowerReadyAfterMove);
}

/*
 * Called at the end of a unit's move: if player 1's power meter is full, triggers the event, ends
 * the other script watching the meter, removes itself and returns 1; otherwise returns 0.
 */
s32 TriggerIfCoPowerReadyAfterMove(void)
{
    if ((u8)IsCoPowerReady(1) != 0)
    {
        gEventTriggered[0] = 1;
        EndEventByScript((u32)&gCoPowerReadyEventScript);
        ClearUnitMoveEndFunction();
        return 1;
    }
    return 0;
}

/*
 * Starts the event script that checks directly, without waiting for a unit's move, whether player
 * 1's power meter is full.
 */
u16 StartCoPowerReadyEvent(void)
{
    StartEvent(&gCoPowerReadyEventScript);
}

/*
 * Script condition that, if player 1's power meter is full, triggers the event and ends the other
 * script that checks the meter after unit moves.
 */
s32 TriggerIfCoPowerReady(void)
{
    if ((u8)IsCoPowerReady(1) != 0)
    {
        EndEventByScript((u32)&gCoPowerReadyAfterMoveEventScript);
        gEventTriggered[0] = 1;
    }
}

/* Ends the event script gFieldTrainingEventScript, which is not in the C code. */
u16 EndFieldTrainingEvent(void)
{
    EndEventByScript(&gFieldTrainingEventScript);
}
