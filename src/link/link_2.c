/*
 * Link play: starting and closing a link session, sending the player name packet,
 * setting the controllers of the link players and recording the connected players.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "link.h"
#include "title.h"

#define INTERRUPT_SERIAL 7
#define INTERRUPT_TIMER3 6

/* Message sent to the other consoles with the local player number and the player's name. */
#define LINK_PACKET_PLAYER_NAME      0x2C
#define LINK_PACKET_PLAYER_NAME_SIZE 0x1A
#define PLAYER_NAME_PACKET_INTERVAL  16
#define PLAYER_NAME_LENGTH           13

/* Number of consoles in a link game, this one included. */
#define LINK_PLAYER_COUNT 4

struct LinkPlayerNamePacket
{
    u8 type;
    u8 localPlayer;
    u16 linkMode;
    u8 filler04[2];
    u8 name[PLAYER_NAME_LENGTH];
    u8 filler13[7];
};

extern u8 gLinkPlayerNamePacket;

/*
 * View of the link state used by SendLinkPlayerName: the local player number, at 0x06, and the
 * counter that spaces out the packets, at 0x1E.
 */
struct LinkNameState
{
    u8 linkMode; /* probably the link mode */
    u8 filler01[5];
    u8 localPlayer;
    u8 filler07[0x17];
    u8 packetCounter : 8;
};

/* View of the link state used to record the connected link players. */
struct LinkRecordedPlayers
{
    u8 filler00[6];
    u8 localPlayer;
    u8 filler07[0x1AA9];
    u16 frameCount;
    u8 connectedMask : 8;
    u8 connectedCount : 8;
    u8 recordedLocalPlayer : 8;
};

/* Volatile view of the link state used by RecordLinkPlayers. */
struct LinkStateHook
{
    u8 filler_0[6];
    volatile u8 localPlayer;
    u8 filler_7[0x1AA9];
    volatile u16 recordedFrameCount;
    volatile u8 connectedMask;
    volatile u8 connectedCount;
    volatile u8 recordedLocalPlayer;
};

/* ======== SendLinkPlayerName ======== */

/* ======== RecordLinkPlayers ======== */

/* ======== CloseLink ======== */

/*
 * Task step that puts the link state in step 5, sets the 'link match' flag of the game state,
 * sends a first word (the frame counter) over the cable, then lets the task script continue.
 */
void StartLinkSession(void)
{
    struct LinkState *linkState;
    struct GameState *gameState;

    linkState = gLinkState;
    linkState->step = (*(vu16 *)&linkState->step, 5);
    gameState = &gGameState;
    gameState->linkPlay = 1;
    ((s32 (*)(void *))SendLinkWord)(&gFrameCounter);
    ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * About every 16 calls, sends the other consoles a packet of type 0x2C with the local player
 * number and the 13 bytes of the player's name.
 */
void SendLinkPlayerName(void)
{
    s32 i;
    s32 zero;
    u16 linkMode;

    if (((volatile struct LinkNameState *)gLinkState)->packetCounter <= 0xF)
    {
        ((volatile struct LinkNameState *)gLinkState)->packetCounter++;
        return;
    }

    i = 0;
    do
    {
        *((u8 *)&gLinkPlayerNamePacket + 6 + i) = *((u8 *)&gPlayerProgress + i);
        i++;
    } while (i <= 0xC);

    ((struct LinkPlayerNamePacket *)&gLinkPlayerNamePacket)->type = 0x2C;
    ((struct LinkPlayerNamePacket *)&gLinkPlayerNamePacket)->localPlayer =
        ((volatile struct LinkNameState *)gLinkState)->localPlayer;
    linkMode = ((volatile struct LinkNameState *)gLinkState)->linkMode;
    zero = 0;
    ((struct LinkPlayerNamePacket *)&gLinkPlayerNamePacket)->linkMode = linkMode;

    QueueLinkPacket(&gLinkPlayerNamePacket, 0x1A);
    ((volatile struct LinkNameState *)gLinkState)->packetCounter = zero;
}

/*
 * Sets the controller of each player for a link game: 0 if not connected, player index + 3 if on
 * another console, 1 for the local player.
 */
void SetLinkPlayerControllers(void)
{
    s32 i;
    struct GameState *state;

    for (i = 0; i < 4; i++)
    {
        if (IsLinkPlayerConnected(i) == 1)
        {
            gPlayerControllers[i + 1] = i + 3;
            state = &gGameState;
        }
        else
        {
            gPlayerControllers[i + 1] = 0;
            state = &gGameState;
        }
    }
    state->controllers[(s8)gLinkState->localPlayer + 1] = 1;
}

/*
 * Stores the local player number, the number and bit mask of connected players, and the current
 * frame count in the link state.
 */
void RecordLinkPlayers(void)
{
    s32 player;
    u8 connected;

    ((volatile struct LinkRecordedPlayers *)gLinkState)->recordedLocalPlayer =
        ((volatile struct LinkRecordedPlayers *)gLinkState)->localPlayer;
    ((volatile struct LinkRecordedPlayers *)gLinkState)->connectedCount = 0;
    ((volatile struct LinkRecordedPlayers *)gLinkState)->connectedMask = 0;
    player = 0;
    do
    {
        connected = IsLinkPlayerConnected(player);
        if (connected == 1)
        {
            ((volatile struct LinkRecordedPlayers *)gLinkState)->connectedCount += 1;
            ((volatile struct LinkRecordedPlayers *)gLinkState)->connectedMask |= (connected << player);
        }
        player++;
    } while (player <= 3);
    ((volatile struct LinkRecordedPlayers *)gLinkState)->frameCount = (u16)gFrameCounter;
}

/*
 * Shuts down the link: resets the link state, clears the serial registers, removes the serial and
 * timer 3 interrupts, sets the local player number to -1 and clears the 'link match' flag.
 */
void CloseLink(void)
{
    s32 enable;
    s32 linkPlayOffset;

    InitLinkState();
    REG_RCNT = 0;
    REG_SIOCNT = 0;
    SetInterruptHandler_Interrupt(INTERRUPT_SERIAL, 0);
    enable = TRUE;
    SetInterruptHandler_Interrupt(INTERRUPT_TIMER3, 0);
    SetEnabledInterrupts(enable, ~0xC0);
    *(vu8 *)&gLinkState->localPlayer |= 0xFF;
    /* Offset of linkPlay, kept in a variable to match. */
    linkPlayOffset = 0x32;
    *((s8 *)&gGameState + linkPlayOffset) = 0;
}
