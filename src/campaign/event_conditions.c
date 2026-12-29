/*
 * Script conditions of the Campaign: checks of the map cursor and of a player's army,
 * and conditions that always set the event-triggered flag.
 */

#include "map.h"
#include "turn.h"
#include "campaign.h"
#include "ai.h"

/* Both coordinates of a map cell packed into a 32-bit value, as compared by the script. */
#define PACKED_CELL(x, y) ((x) | ((y) << 16))

/* True when the map cursor is on the given map cell. */
#define CURSOR_AT(x, y) (gCursorPosition.value.packed == PACKED_CELL(x, y))

/* Unit slots per player in the unit table: the second player's are entries 64 to 127. */
#define UNITS_PER_PLAYER 64

/* Bit of the first one-time event flag byte: the first event has already happened. */
#define ONE_TIME_EVENT_FLAG_0 0x01

/* Bit of the second one-time event flag byte: the second event has already happened. */
#define ONE_TIME_EVENT_FLAG_1 0x02

/* Script condition that is always met: sets the event-triggered flag. */
void TriggerEventAlwaysA(void)
{
    gEventTriggered[0] = 1;
}

/*
 * Script condition: if the map cursor is at x=3, y=6, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (first of three copies).
 */
s32 TriggerEventIfCursorAtX3Y6A(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(3, 6))
    {
        return 0;
    }
    if (gCursorPosition.value.packed)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/*
 * Script condition: if the map cursor is at x=5, y=6, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (first of two versions).
 */
s32 TriggerEventIfCursorAtX5Y6A(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(5, 6))
    {
        if (gCursorPosition.value.packed)
        {
            return 0;
        }
        else
        {
            return 0;
        }
    }
    gEventTriggered[0] = 1;
    return 1;
}

/* Script condition that is always met: sets the event-triggered flag. */
void TriggerEventAlwaysB_EventConditions(void)
{
    gEventTriggered[0] = 1;
}

/*
 * Script condition: counts the Infantry of the second player and sets the event-triggered flag
 * when there are none.
 */
void TriggerEventIfSecondPlayerHasNoInfantry(void)
{
    u16 i;
    u16 infantryCount;

    infantryCount = 0;
    i = 1;
    do
    {
        if (gUnits[i | UNITS_PER_PLAYER].type == UNIT_INFANTRY)
        {
            infantryCount += 1;
        }
        i += 1;
    } while ((u32)i < UNITS_PER_PLAYER);
    if (infantryCount == 0)
    {
        gEventTriggered[0] = 1;
    }
}

/*
 * Script condition: if the map cursor is at x=1, y=3, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (first of three copies).
 */
s32 TriggerEventIfCursorAtX1Y3A(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(1, 3))
    {
        return 0;
    }
    if (gCursorPosition.value.packed)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/*
 * Script condition: if the map cursor is at x=4, y=3, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (first of two copies).
 */
s32 TriggerEventIfCursorAtX4Y3A(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(4, 3))
    {
        if (gCursorPosition.value.packed)
        {
            return 0;
        }
        else
        {
            return 0;
        }
    }
    gEventTriggered[0] = 1;
    return 1;
}

/*
 * Script condition: if the map cursor is at x=1, y=6, sets the event-triggered flag and returns 1,
 * otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX1Y6(void)
{
    int matched;

    if (gCursorPosition.value.packed != PACKED_CELL(1, 6))
    {
        matched = 0;
        return matched;
    }
    if (matched)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/*
 * Script condition: if the map cursor is at x=3, y=6, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (second of three copies).
 */
s32 TriggerEventIfCursorAtX3Y6B(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(3, 6))
    {
        return 0;
    }
    if (gCursorPosition.value.packed)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/*
 * Script condition: if the map cursor is at x=4, y=3, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (second of two copies, referenced from two places in the script data).
 */
s32 TriggerEventIfCursorAtX4Y3B(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(4, 3))
    {
        if (gCursorPosition.value.packed)
        {
            return 0;
        }
        else
        {
            return 0;
        }
    }
    gEventTriggered[0] = 1;
    return 1;
}

/*
 * Script condition: if the map cursor is at x=3, y=6, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (third of three copies).
 */
s32 TriggerEventIfCursorAtX3Y6C(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(3, 6))
    {
        return 0;
    }
    if (gCursorPosition.value.packed)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/*
 * Script condition: the map cursor at x=5, y=6 or at x=4, y=6 sets the event-triggered flag; the
 * condition itself is never met.
 */
s32 TriggerEventIfCursorAtX5Y6OrX4Y6(void)
{
    if (CURSOR_AT(5, 6))
        gEventTriggered[0] = 1;
    if (CURSOR_AT(4, 6))
        gEventTriggered[0] = 1;
    return 0;
}

/*
 * Script condition: the map cursor at x=5, y=6 sets the event-triggered flag; the condition
 * itself is never met.
 */
s32 TriggerEventIfCursorAtX5Y6B(void)
{
    if (CURSOR_AT(5, 6))
        gEventTriggered[0] = 1;
    return 0;
}

/*
 * Script condition: if the map cursor is at x=7, y=4, sets the event-triggered flag and returns 1,
 * otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX7Y4(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(7, 4))
    {
        if (gCursorPosition.value.packed)
        {
            return 0;
        }
        else
        {
            return 0;
        }
    }
    gEventTriggered[0] = 1;
    return 1;
}

/*
 * Script condition: if the map cursor is at x=3, y=3, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (first of two copies).
 */
s32 TriggerEventIfCursorAtX3Y3A(void)
{
    int matched;

    if (PACKED_CELL(3, 3) != gCursorPosition.value.packed)
    {
        if (matched)
        {
            return 0;
        }
        else
        {
            return 0;
        }
    }
    gEventTriggered[0] = 1;
    matched = 1;
    return matched;
}

/*
 * Script condition: if the map cursor is at x=10, y=4, sets the event-triggered flag and returns
 * 1, otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX10Y4_EventConditions(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(10, 4))
    {
        return 0;
    }
    if (gCursorPosition.value.packed)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/*
 * Script condition: if the map cursor is at x=5, y=4, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (first of two copies).
 */
s32 TriggerEventIfCursorAtX5Y4A(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(5, 4))
    {
        if (gCursorPosition.value.packed)
        {
            return 0;
        }
        else
        {
            return 0;
        }
    }
    gEventTriggered[0] = 1;
    return 1;
}

/*
 * Script condition: the map cursor at x=4, y=4 sets the event-triggered flag. The function
 * returns 0 when the cursor is elsewhere, and no value when it is there.
 */
s32 TriggerEventIfCursorAtX4Y4(void)
{
    if (!CURSOR_AT(4, 4))
        return 0;
    gEventTriggered[0] = 1;
}

/*
 * Script condition: if the map cursor is at x=6, y=4, sets the event-triggered flag and returns 1,
 * otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX6Y4(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(6, 4))
    {
        if (gCursorPosition.value.packed)
        {
            return 0;
        }
        else
        {
            return 0;
        }
    }
    gEventTriggered[0] = 1;
    return 1;
}

/*
 * Script condition: if the map cursor is at x=5, y=4, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (second of two copies).
 */
s32 TriggerEventIfCursorAtX5Y4B(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(5, 4))
    {
        if (gCursorPosition.value.packed)
        {
            return 0;
        }
        else
        {
            return 0;
        }
    }
    gEventTriggered[0] = 1;
    return 1;
}

/*
 * Script condition: if the map cursor is at x=3, y=3, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (second of two copies).
 */
s32 TriggerEventIfCursorAtX3Y3B(void)
{
    int matched;

    if (PACKED_CELL(3, 3) != gCursorPosition.value.packed)
    {
        if (matched)
        {
            return 0;
        }
        else
        {
            return 0;
        }
    }
    gEventTriggered[0] = 1;
    matched = 1;
    return matched;
}

/*
 * Script condition: the map cursor at x=2, y=2 sets the event-triggered flag. The function
 * returns 0 when the cursor is elsewhere, and no value when it is there.
 */
s32 TriggerEventIfCursorAtX2Y2(void)
{
    if (!CURSOR_AT(2, 2))
        return 0;
    gEventTriggered[0] = 1;
}

/*
 * Script condition: if the map cursor is at x=5, y=2, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (first of three copies).
 */
s32 TriggerEventIfCursorAtX5Y2A(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(5, 2))
    {
        if (gCursorPosition.value.packed)
        {
            return 0;
        }
        else
        {
            return 0;
        }
    }
    gEventTriggered[0] = 1;
    return 1;
}

/*
 * Script condition: the map cursor at x=5, y=3 sets the event-triggered flag; the function
 * returns 0 when the cursor is elsewhere, and no value when it is there (referenced from two
 * places in the script data).
 */
s32 TriggerEventIfCursorAtX5Y3_EventConditions(void)
{
    if (!CURSOR_AT(5, 3))
        return 0;
    gEventTriggered[0] = 1;
}

/* Script condition that is always met: sets the event-triggered flag. */
void TriggerEventAlwaysC_EventConditions(void)
{
    gEventTriggered[0] = 1;
}

/*
 * Script condition: if the map cursor is at x=2, y=1, sets the event-triggered flag and returns 1,
 * otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX2Y1(void)
{
    unsigned int result;

    if (PACKED_CELL(2, 1) != gCursorPosition.value.packed)
    {
        if (gCursorPosition.value.packed || result)
        {
            result = 0;
            return result;
        }
        else
        {
            result = 0;
            return result;
        }
    }
    gEventTriggered[0] = 1;
    return 1;
}

/*
 * Script condition: if the map cursor is at x=8, y=1, sets the event-triggered flag and returns 1,
 * otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX8Y1(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(8, 1))
    {
        if (gCursorPosition.value.packed)
        {
            return 0;
        }
        else
        {
            return 0;
        }
    }
    gEventTriggered[0] = 1;
    return 1;
}

/*
 * Script condition: if the map cursor is at x=1, y=2, sets the event-triggered flag and returns 1,
 * otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX1Y2(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(1, 2))
    {
        return 0;
    }
    if (gCursorPosition.value.packed)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/*
 * Script condition: if the map cursor is at x=3, y=2, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (first of two copies).
 */
s32 TriggerEventIfCursorAtX3Y2A(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(3, 2))
    {
        return 0;
    }
    if (gCursorPosition.value.packed)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/*
 * Script condition: if the map cursor is at x=3, y=2, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (second of two copies).
 */
s32 TriggerEventIfCursorAtX3Y2B(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(3, 2))
    {
        return 0;
    }
    if (gCursorPosition.value.packed)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/*
 * Script condition: if the map cursor is at x=5, y=2, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (second of three copies).
 */
s32 TriggerEventIfCursorAtX5Y2B(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(5, 2))
    {
        if (gCursorPosition.value.packed)
        {
            return 0;
        }
        else
        {
            return 0;
        }
    }
    gEventTriggered[0] = 1;
    return 1;
}

/*
 * Script condition: if the map cursor is at x=5, y=2, sets the event-triggered flag and returns 1,
 * otherwise returns 0 (third of three copies).
 */
s32 TriggerEventIfCursorAtX5Y2C(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(5, 2))
    {
        if (gCursorPosition.value.packed)
        {
            return 0;
        }
        else
        {
            return 0;
        }
    }
    gEventTriggered[0] = 1;
    return 1;
}

/*
 * Script condition: if the map cursor is at x=11, y=2, sets the event-triggered flag and returns
 * 1, otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX11Y2(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(11, 2))
    {
        if (gCursorPosition.value.packed)
        {
            return 0;
        }
        else
        {
            return 0;
        }
    }
    gEventTriggered[0] = 1;
    return 1;
}

/*
 * Script condition: if the map cursor is at x=12, y=2, sets the event-triggered flag and returns
 * 1, otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX12Y2(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(12, 2))
    {
        return 0;
    }
    if (gCursorPosition.value.packed)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/*
 * Script condition: the map cursor at x=12, y=8 sets the event-triggered flag and meets the
 * condition, otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX12Y8(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(12, 8))
    {
        return 0;
    }
    /* The test is always true here: the form is needed to match. */
    if (gCursorPosition.value.packed)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/*
 * Script condition: the map cursor at x=1, y=4 sets the event-triggered flag and meets the
 * condition, otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX1Y4(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(1, 4))
    {
        return 0;
    }
    /* The test is always true here: the form is needed to match. */
    if (gCursorPosition.value.packed)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/*
 * Script condition: the map cursor at x=1, y=3 sets the event-triggered flag and meets the
 * condition (second of three copies), otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX1Y3B(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(1, 3))
    {
        return 0;
    }
    /* The test is always true here: the form is needed to match. */
    if (gCursorPosition.value.packed)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/*
 * Script condition: the map cursor at x=1, y=3 sets the event-triggered flag and meets the
 * condition (third of three copies), otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX1Y3C(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(1, 3))
    {
        return 0;
    }
    /* The test is always true here: the form is needed to match. */
    if (gCursorPosition.value.packed)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/*
 * Script condition: the map cursor at x=1, y=9 sets the event-triggered flag and meets the
 * condition, otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX1Y9(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(1, 9))
    {
        return 0;
    }
    /* The test is always true here: the form is needed to match. */
    if (gCursorPosition.value.packed)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/* Script condition that is always met: sets the event-triggered flag. */
void TriggerEventAlwaysD_EventConditions(void)
{
    gEventTriggered[0] = 1;
}

/*
 * Script condition: the map cursor at x=2, y=3 sets the event-triggered flag and meets the
 * condition, otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX2Y3(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(2, 3))
    {
        return 0;
    }
    /* The test is always true here: the form is needed to match. */
    if (gCursorPosition.value.packed)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    else
    {
        gEventTriggered[0] = 1;
        return 1;
    }
}

/*
 * Script condition: if the map cursor is at x=6, y=5 or at x=5, y=6, sets the event-triggered flag
 * and returns 1, otherwise returns 0.
 */
s32 TriggerEventIfCursorAtX6Y5OrX5Y6(void)
{
    if ((gCursorPosition.value.packed != PACKED_CELL(6, 5))
        && (gCursorPosition.value.packed != PACKED_CELL(5, 6)))
    {
        return 0;
    }
    gEventTriggered[0] = 1;
    return 1;
}

/* Script condition that is always met: sets the event-triggered flag. */
void TriggerEventAlwaysE(void)
{
    gEventTriggered[0] = 1;
}

/* Script condition: triggers the event when player 2 lost by having no units left. */
void TriggerEventIfPlayer2HasNoUnits(void)
{
    if (gPlayers[2].defeatReason & 1)
    {
        gEventTriggered[0] = 1;
    }
}

/*
 * Function referenced from the script data: sets to 0 the second set of counters per unit type of
 * player 1; what they count is not shown here.
 */
void ClearFirstPlayerUnitTypeCounters(void)
{
    ClearPlayerUnitTypeCounters(1);
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=3, y=6. */
s32 TriggerEventWhenCursorAtX3Y6(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(3, 6))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=3, y=2. */
s32 TriggerEventWhenCursorAtX3Y2(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(3, 2))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition that is always met: sets the event flag without any test. */
void TriggerEventAlways_EventConditions(void)
{
    gEventTriggered[0] = 1;
}

/*
 * Script condition: sets the event flag when the second army has neither a Fighter nor a Bomber.
 */
void TriggerEventWhenArmy2LacksTypes16And17(void)
{
    u16 i;
    u16 bomberCount;
    u16 fighterCount;

    bomberCount = 0;
    fighterCount = 0;
    for (i = 1; i < UNITS_PER_PLAYER; i++)
    {
        if (gUnits[i | UNITS_PER_PLAYER].type == UNIT_FIGHTER)
        {
            fighterCount++;
        }
    }
    for (i = 1; i < UNITS_PER_PLAYER; i++)
    {
        if (gUnits[i | UNITS_PER_PLAYER].type == UNIT_BOMBER)
        {
            bomberCount++;
        }
    }
    if (bomberCount == 0 && fighterCount == 0)
    {
        gEventTriggered[0] = 1;
    }
}

/* Script condition: sets the event flag when the second army has no Battle Copter. */
void TriggerEventWhenArmy2LacksType19(void)
{
    u16 i;
    u16 count;

    count = 0;
    for (i = 1; i < UNITS_PER_PLAYER; i++)
    {
        if (gUnits[i | UNITS_PER_PLAYER].type == UNIT_BATTLE_COPTER)
        {
            count++;
        }
    }
    if (count == 0)
    {
        gEventTriggered[0] = 1;
    }
}

/* Script condition: sets the event flag when the map cursor is at x=4, y=4. */
s32 TriggerEventWhenCursorAtX4Y4(void)
{
    if (!CURSOR_AT(4, 4))
    {
        return 0;
    }
    gEventTriggered[0] = 1;
}

/* Script condition that is always met: sets the event flag; used by another script. */
void TriggerEventAlwaysB2(void)
{
    gEventTriggered[0] = 1;
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=5, y=4. */
s32 TriggerEventWhenCursorAtX5Y4(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(5, 4))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition that is always met: sets the event flag; used by another script. */
void TriggerEventAlwaysC2(void)
{
    gEventTriggered[0] = 1;
}

/* Script condition: sets the event flag and returns 1 when the current day is 4 or earlier. */
s32 TriggerEventUpToDay4(void)
{
    if ((u32)gCurrentDay <= 4U)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition: sets the event flag and returns 1 when the current day is 10 or earlier. */
s32 TriggerEventUpToDay10(void)
{
    if ((u32)gCurrentDay <= 10U)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition: sets the event flag and returns 1 when the current day is 10 or later. */
s32 TriggerEventFromDay10(void)
{
    if ((u32)gCurrentDay > 9U)
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition: sets the event flag when the current day is 2. */
void TriggerEventOnDay2(void)
{
    if (gCurrentDay == 2)
    {
        gEventTriggered[0] = 1;
    }
}

/* Script condition: sets the event flag when the current day is 3. */
void TriggerEventOnDay3(void)
{
    if (gCurrentDay == 3)
    {
        gEventTriggered[0] = 1;
    }
}

/* Script condition: sets the event flag when the current day is 10 or earlier. */
void TriggerEventUpToDay10B(void)
{
    if ((u32)gCurrentDay <= 10U)
    {
        gEventTriggered[0] = 1;
    }
}

/* Script condition: sets the event flag when the current day is 10 or later. */
void TriggerEventFromDay10B(void)
{
    if ((u32)gCurrentDay > 9U)
    {
        gEventTriggered[0] = 1;
    }
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=11, y=2. */
s32 TriggerEventWhenCursorAtX11Y2(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(11, 2))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=6, y=1. */
s32 TriggerEventWhenCursorAtX6Y1(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(6, 1))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/*
 * Script condition: sets the event flag and returns 1 when the map cursor is at x=6, y=1;
 * duplicate used by another script.
 */
s32 TriggerEventWhenCursorAtX6Y1B(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(6, 1))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition: sets the event flag when the map cursor is at x=9, y=1. */
s32 TriggerEventWhenCursorAtX9Y1(void)
{
    if (!CURSOR_AT(9, 1))
    {
        return 0;
    }
    gEventTriggered[0] = 1;
}

/* Script condition that is always met: sets the event flag; used by another script. */
void TriggerEventAlwaysD2(void)
{
    gEventTriggered[0] = 1;
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=1, y=4. */
s32 TriggerEventWhenCursorAtX1Y4(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(1, 4))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition that is always met: sets the event flag; used by another script. */
void TriggerEventAlwaysE_EventConditions(void)
{
    gEventTriggered[0] = 1;
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=6, y=8. */
s32 TriggerEventWhenCursorAtX6Y8(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(6, 8))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=10, y=8. */
s32 TriggerEventWhenCursorAtX10Y8(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(10, 8))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition that is always met: sets the event flag; used by another script. */
void TriggerEventAlwaysF(void)
{
    gEventTriggered[0] = 1;
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=3, y=7. */
s32 TriggerEventWhenCursorAtX3Y7(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(3, 7))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=5, y=7. */
s32 TriggerEventWhenCursorAtX5Y7(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(5, 7))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition: sets the event flag when the map cursor is at x=2, y=7. */
s32 TriggerEventWhenCursorAtX2Y7(void)
{
    if (!CURSOR_AT(2, 7))
    {
        return 0;
    }
    gEventTriggered[0] = 1;
}

/*
 * Script condition: sets the event flag and returns 1 when the map cursor is at x=5, y=7;
 * duplicate used by another script.
 */
s32 TriggerEventWhenCursorAtX5Y7B(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(5, 7))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/*
 * Script condition: sets the event flag and returns 1 when the map cursor is at x=5, y=7;
 * second duplicate used by another script.
 */
s32 TriggerEventWhenCursorAtX5Y7C(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(5, 7))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=6, y=4. */
s32 TriggerEventWhenCursorAtX6Y4(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(6, 4))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=6, y=3. */
s32 TriggerEventWhenCursorAtX6Y3(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(6, 3))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=6, y=5. */
s32 TriggerEventWhenCursorAtX6Y5(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(6, 5))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition that is always met: sets the event flag; used by another script. */
void TriggerEventAlwaysG(void)
{
    gEventTriggered[0] = 1;
}

/*
 * Script condition: sets the event flag and returns 1 when the map cursor is at x=10, y=8;
 * duplicate used by another script.
 */
s32 TriggerEventWhenCursorAtX10Y8B(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(10, 8))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition that is always met: sets the event flag; used by another script. */
void TriggerEventAlwaysH(void)
{
    gEventTriggered[0] = 1;
}

/* Script condition: sets the event flag when the map cursor is at x=4, y=7. */
s32 TriggerEventWhenCursorAtX4Y7(void)
{
    if (!CURSOR_AT(4, 7))
    {
        return 0;
    }
    gEventTriggered[0] = 1;
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=7, y=7. */
s32 TriggerEventWhenCursorAtX7Y7(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(7, 7))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/*
 * Script condition: sets the event flag and returns 1 when the map cursor is at x=3, y=2;
 * duplicate used by another script.
 */
s32 TriggerEventWhenCursorAtX3Y2B(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(3, 2))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=5, y=2. */
s32 TriggerEventWhenCursorAtX5Y2(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(5, 2))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/* Script condition: sets the event flag and returns 1 when the map cursor is at x=2, y=0. */
s32 TriggerEventWhenCursorAtX2Y0(void)
{
    if (gCursorPosition.value.packed == PACKED_CELL(2, 0))
    {
        gEventTriggered[0] = 1;
        return 1;
    }
    return 0;
}

/*
 * Script condition: sets the event flag and returns 1 when the map cursor is at x=7, y=2 or at
 * x=8, y=1; otherwise returns 0.
 */
s32 TriggerEventWhenCursorAtX7Y2OrX8Y1(void)
{
    if (gCursorPosition.value.packed != PACKED_CELL(7, 2)
        && gCursorPosition.value.packed != PACKED_CELL(8, 1))
    {
        return 0;
    }
    gEventTriggered[0] = 1;
    return 1;
}

/*
 * Script condition met only once: if bit 0 of the first one-time event flag byte is clear, sets
 * that bit and the event flag; always returns 0.
 */
s32 TriggerEventOnce(void)
{
    if (!(*gOneTimeEventFlagsPtr & ONE_TIME_EVENT_FLAG_0))
    {
        *gOneTimeEventFlagsPtr |= ONE_TIME_EVENT_FLAG_0;
        gEventTriggered[0] = 1;
    }
    return 0;
}

/*
 * Script condition met only once: if bit 1 of the second one-time event flag byte is clear, sets
 * that bit and the event flag; always returns 0.
 */
s32 TriggerEventOnceB(void)
{
    if (!(*gOneTimeEventFlagsPtr2 & ONE_TIME_EVENT_FLAG_1))
    {
        *gOneTimeEventFlagsPtr2 |= ONE_TIME_EVENT_FLAG_1;
        gEventTriggered[0] = 1;
    }
    return 0;
}
