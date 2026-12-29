/*
 * Script conditions used by the campaign event scripts. Most of them trigger the current event
 * only when the map cursor is on one or two given cells; the others trigger it unconditionally.
 * Every condition sets the first entry of gEventTriggered when it succeeds.
 */

#include "map.h"
#include "campaign.h"

/* Map cell coordinates as one packed value, x in the low half and y in the high half. */
#define PACKED_CELL_POSITION(x, y) ((x) + ((y) << 16))

/* Script condition: triggers the event when the map cursor is at x 3, y 5. */
s32 TriggerEventIfCursorAtX3Y5(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL_POSITION(3, 5))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        return 0;
    }
}

/* Script condition: triggers the event when the map cursor is at x 6, y 5. */
s32 TriggerEventIfCursorAtX6Y5(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL_POSITION(6, 5))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        return 0;
    }
}

/* Script condition: triggers the event when the map cursor is at x 5, y 3. */
s32 TriggerEventIfCursorAtX5Y3(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL_POSITION(5, 3))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        return 0;
    }
}

/* Script condition: triggers the event when the map cursor is at x 8, y 3 or at x 7, y 4. */
s32 TriggerEventIfCursorAtX8Y3OrX7Y4(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL_POSITION(8, 3)
        && gCursorPosition.value.packed != PACKED_CELL_POSITION(7, 4))
        return 0;
    gEventTriggered[0] = 1;
    return 1;
}

/*
 * Script condition: triggers the event when the map cursor is at x 6, y 5; second copy,
 * referenced from another place in the script data.
 */
s32 TriggerEventIfCursorAtX6Y5B(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL_POSITION(6, 5))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        return 0;
    }
}

/* Script condition: triggers the event when the map cursor is at x 9, y 5. */
s32 TriggerEventIfCursorAtX9Y5(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL_POSITION(9, 5))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        return 0;
    }
}

/* Script condition that is always met: triggers the event at once. */
void TriggerEventAlways(void)
{
    gEventTriggered[0] = 1;
}

/*
 * Script condition that is always met: triggers the event at once; second copy, referenced from
 * another place in the script data.
 */
void TriggerEventAlwaysB(void)
{
    gEventTriggered[0] = 1;
}

/* Script condition: triggers the event when the map cursor is at x 10, y 4. */
s32 TriggerEventIfCursorAtX10Y4(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL_POSITION(10, 4))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        return 0;
    }
}

/* Script condition: triggers the event when the map cursor is at x 11, y 6 or at x 10, y 7. */
s32 TriggerEventIfCursorAtX11Y6OrX10Y7(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL_POSITION(11, 6)
        && gCursorPosition.value.packed != PACKED_CELL_POSITION(10, 7))
        return 0;
    gEventTriggered[0] = 1;
    return 1;
}

/*
 * Script condition: triggers the event when the map cursor is at x 9, y 5; second copy,
 * referenced from another place in the script data.
 */
s32 TriggerEventIfCursorAtX9Y5B(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL_POSITION(9, 5))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        return 0;
    }
}

/*
 * Script condition that is always met: triggers the event at once; third copy, referenced from
 * another place in the script data.
 */
void TriggerEventAlwaysC(void)
{
    gEventTriggered[0] = 1;
}

/*
 * Script condition that is always met: triggers the event at once; fourth copy, referenced from
 * another place in the script data.
 */
void TriggerEventAlwaysD(void)
{
    gEventTriggered[0] = 1;
}

/* Script condition: triggers the event when the map cursor is at x 3, y 3. */
s32 TriggerEventIfCursorAtX3Y3(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL_POSITION(3, 3))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        return 0;
    }
}

/* Script condition: triggers the event when the map cursor is at x 6, y 3. */
s32 TriggerEventIfCursorAtX6Y3(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL_POSITION(6, 3))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        return 0;
    }
}
