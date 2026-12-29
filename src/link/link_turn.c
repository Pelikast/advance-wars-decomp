/*
 * Link turn handling: waiting for and carrying out actions received from another console,
 * packing and unpacking move paths, and sending unit, unload and end of turn messages.
 */

#include "map.h"
#include "co.h"
#include "menu.h"
#include "link.h"
#include "ai.h"

#define LINK_DIRECTION_MASK         0x0F
#define LINK_EMPTY_PACKED_DIRECTION 0x0F
#define LINK_EMPTY_DIRECTION        0xFF

enum
{
    REMOTE_TURN_WAIT_FOR_ACTION = 0,
    REMOTE_TURN_EXECUTE_ACTION = 4
};

enum
{
    REMOTE_AI_STATE_ACTION_DONE = 2,
    REMOTE_AI_STATE_ACTION_RECEIVED = 3
};

enum
{
    LINK_ACTION_UNLOAD = 7,
    LINK_ACTION_END_TURN = 0xC
};

/*
 * Turn state step while a player on another console is in turn: either waits for the next action
 * message or carries out the received action.
 */
void UpdateRemotePlayerTurn(void)
{
    gIsLinkMoveStored = 0;
    switch ((u16)gRemoteTurnStep)
    {
    case REMOTE_TURN_WAIT_FOR_ACTION:
        WaitForRemoteAction();
        return;
    case REMOTE_TURN_EXECUTE_ACTION:
        ExecuteRemoteAction();
        return;
    }
}

/*
 * Keeps the map view responsive and, when an action message arrives from the link, prepares its
 * execution.
 */
void WaitForRemoteAction(void)
{
    UpdateViewDuringRemoteTurn();
    if (ReceiveLinkMessage((u8 *)&gPendingAction) != -1)
    {
        gAiState = REMOTE_AI_STATE_ACTION_RECEIVED;
        gPendingActionStep = 0;
        gRemoteTurnStep = REMOTE_TURN_EXECUTE_ACTION;
    }
}

/*
 * Runs the received action for one frame while keeping the map view responsive, and goes back to
 * waiting for messages when it is finished.
 */
void ExecuteRemoteAction(void)
{
    UpdateViewDuringRemoteTurn();
    UpdatePendingAction();
    if ((u16)gAiState == REMOTE_AI_STATE_ACTION_DONE)
    {
        gRemoteTurnStep = REMOTE_TURN_WAIT_FOR_ACTION;
    }
}

/* Packs 12 movement steps into 6 bytes, two 4-bit steps per byte. */
void PackMoveDirections(u8 *directions, u8 *packed)
{
    u8 *source;
    u8 *destination;
    s32 i;
    s32 mask;
    u8 secondDirection;

    destination = packed;
    i = 0;
    mask = LINK_DIRECTION_MASK;
    source = directions;
    do
    {
        secondDirection = source[1];
        destination[i] = ((mask & *source) << 4) | (mask & secondDirection);
        source += 2;
        i += 1;
    } while (i <= 5);
}

/* Expands 6 packed bytes into 12 movement steps, turning the value 0xF into 0xFF. */
void UnpackMoveDirections(u8 *packed, u8 *directions)
{
    u8 *originalDirections;
    s32 i;
    s32 emptyDirection;
    u8 *source;
    s32 offset;
    u8 packedByte;
    u8 direction;

    originalDirections = directions;
    i = 0;
    emptyDirection = LINK_EMPTY_DIRECTION;
    source = packed;
loop:
    direction = *source >> 4;
    if (direction == LINK_EMPTY_PACKED_DIRECTION)
    {
        directions[0] = emptyDirection;
    }
    else
    {
        directions[0] = direction;
    }
    offset = i << 1;
    packedByte = *source;
    direction = packedByte & LINK_DIRECTION_MASK;
    if (direction == LINK_EMPTY_PACKED_DIRECTION)
    {
        *((u8 *)(offset + (s32)originalDirections) + 1) = emptyDirection;
    }
    else
    {
        *((u8 *)(offset + (s32)originalDirections) + 1) = direction;
    }
    directions += 2;
    source += 1;
    i += 1;
    if (i <= 5)
    {
        goto loop;
    }
}

/*
 * Writes the destination, origin and packed path of the selected unit into the action message,
 * only once until the flag is cleared, so that later unloads keep the original move.
 */
void StoreMoveInLinkAction(void)
{
    if (gIsLinkMoveStored != 1)
    {
        gLinkActionMessage.destinationX = gMoveDestination.value.cell.x;
        gLinkActionMessage.destinationY = gMoveDestination.value.cell.y;
        gLinkActionMessage.originX = gMoveOrigin.value.cell.x;
        gLinkActionMessage.originY = gMoveOrigin.value.cell.y;
        PackMoveDirections(gMoveDirections, gLinkActionMessage.pathOrWeather);
        gIsLinkMoveStored = 1;
    }
}

/*
 * Sends an unload action message for a unit with its two parameters and remaining fuel, using the
 * move stored earlier in the message.
 */
void SendLinkUnloadAction(u8 unitNumber, u8 actionParameter1, u8 actionParameter2)
{
    struct Unit *unit;
    u8 unitIndex;

    unitIndex = unitNumber;
    unit = &gUnits[unitIndex];
    gLinkActionMessage.code = LINK_ACTION_UNLOAD;
    gLinkActionMessage.unitNumber = unitIndex;
    gLinkActionMessage.parameter1 = actionParameter1;
    gLinkActionMessage.parameter2 = actionParameter2;
    gLinkActionMessage.fuel = unit->fuel;
    QueueLinkMessage((u8 *)&gLinkActionMessage);
}

/*
 * Sends the end of turn message with a parameter and the weather data, so that all consoles keep
 * the same weather.
 */
void SendLinkEndTurnAction(s32 value)
{
    s32 i;
    u8 *source;
    u8 *destination;

    gLinkActionMessage.code = LINK_ACTION_END_TURN;
    gLinkActionMessage.parameter1 = value;
    do
    {
        gLinkActionMessage.parameter2 = gWeatherState.unk00;
        gLinkActionMessage.pathOrWeather[0] = gWeatherState.rainChance;
        gLinkActionMessage.pathOrWeather[1] = gWeatherState.snowChance;
        i = 0;
    } while (0);
    source = &gWeatherState.turnCounts[1];
    destination = &gLinkActionMessage.pathOrWeather[2];
copy:
    *destination = *source;
    source++;
    destination++;
    i++;
    if (i <= 3)
    {
        goto copy;
    }
    QueueLinkMessage((u8 *)&gLinkActionMessage);
}

/*
 * Sends an action message of the given kind for a unit, with two parameters and the unit's
 * destination, origin, packed path and remaining fuel.
 */
void SendLinkUnitAction(s32 actionCode, u8 unitNumber, s32 actionParameter1, s32 actionParameter2)
{
    struct Unit *unit;
    s32 unitIndex;

    unitIndex = unitNumber;
    unit = &gUnits[unitIndex];
    gLinkActionMessage.code = actionCode;
    gLinkActionMessage.destinationX = gMoveDestination.value.cell.x;
    gLinkActionMessage.destinationY = gMoveDestination.value.cell.y;
    gLinkActionMessage.originX = gMoveOrigin.value.cell.x;
    gLinkActionMessage.originY = gMoveOrigin.value.cell.y;
    gLinkActionMessage.unitNumber = unitIndex;
    gLinkActionMessage.parameter1 = actionParameter1;
    gLinkActionMessage.parameter2 = actionParameter2;
    gLinkActionMessage.fuel = unit->fuel;
    PackMoveDirections(gMoveDirections, gLinkActionMessage.pathOrWeather);
    QueueLinkMessage((u8 *)&gLinkActionMessage);
}

/*
 * While another console's player is in turn, lets the local player scroll the map, sends the local
 * player's sound when B is pressed and draws the CO panel.
 */
void UpdateViewDuringRemoteTurn(void)
{
    UpdateCursorDriftOffset();
    ScrollMapWithHeldKeys();
    ScrollMapToCursor();
    if (KEY_B & gKeyState->pressed)
    {
        SendLinkPlayerSound();
    }
    QueueCoPanel(3);
}
