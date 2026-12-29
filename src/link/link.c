/*
 * Link cable play: connection state, packet queues, the key exchange between linked consoles, and
 * the messages that keep the linked game in step.
 */

#include "system.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "link.h"
#include "sound.h"
#include "lib.h"

#define LINK_PLAYER_COUNT        4
#define LINK_PLAYER_NAME_SIZE    13
#define OUTGOING_MESSAGE_COUNT   32
#define INCOMING_MESSAGE_COUNT   16
#define LINK_MESSAGE_DATA_SIZE   0x80
#define SMALL_MESSAGE_DATA_SIZE  0x14
#define LINK_SEND_QUEUE_SIZE     0x200 /* in 16-bit words */
#define LINK_RECEIVE_QUEUE_SIZE  0x400 /* in 16-bit words, for each player */
#define LINK_KEY_QUEUE_SIZE      64
#define LINK_PHASE_COUNT         8
#define DESIGN_MAPS_PER_PLAYER   3
#define SHARED_DESIGN_MAP_COUNT  (LINK_PLAYER_COUNT * DESIGN_MAPS_PER_PLAYER)
#define OWNED_MAP_FLAG_BYTES     23
#define DESIGN_MAP_NAME_SIZE     17
#define LINK_TIMEOUT             60  /* updates without an answer before the link error */
#define MAX_KEY_MISMATCHES       120 /* key reads out of step before the link error */
#define MAX_CABLE_CHECK_FAILURES 10
#define PACKET_MARKER            0x4FFF /* first word of each packet in the queues */
#define MAX_PACKET_WORDS         0x80

/* Words exchanged in shared key mode: keys in bits 0-9, phase in bits 10-12, bit 15 = valid */
#define LINK_NO_KEYS         0x5FFF
#define LINK_EMPTY_WORD      0x7FFF
#define LINK_KEYS_INVALID    0xFFFF
#define KEY_WORD_KEYS        0x3FF
#define KEY_WORD_PHASE       0x1C00
#define KEY_WORD_PHASE_SHIFT 10
#define KEY_WORD_VALID       0x8000

/* Serial control register */
#define SERIAL_ALL_READY         8
#define SERIAL_PLAYER_NUMBER     0x30
#define SERIAL_START_MULTIPLAYER 0x6080 /* multiplayer mode, interrupt at the end, start */

/* Bit of gSerialFlags: wait for a delay before each transfer */
#define SERIAL_FLAG_TRANSFER_DELAY 0x800

/* Values of transferDelay in the link settings */
#define PACKET_TRANSFER_DELAY       0x88
#define SHORT_PACKET_TRANSFER_DELAY 0x26

/* Modes of the link */
enum
{
    LINK_MODE_NONE,
    LINK_MODE_PACKETS,
    LINK_MODE_SHARED_KEYS,
    LINK_MODE_TRANSITION
};

/* Steps of the connection whose meaning is known */
enum
{
    LINK_STEP_ERROR = 2,
    LINK_STEP_NO_ERROR_CHECKS = 5,
    LINK_STEP_CONNECTED = 6
};

/* States of a link player whose meaning is known */
enum
{
    LINK_PLAYER_NONE = 0, /* nothing received yet, or connection lost */
    LINK_PLAYER_REFUSED = 2,
    LINK_PLAYER_ACCEPTED = 5
};

/* First byte of a packet */
enum
{
    PACKET_PLAYER_NAME = 0x2C,
    PACKET_REFUSE_PLAYER = 0x35, /* the match is already past the connection */
    PACKET_ACCEPT_PLAYER = 0x36,
    PACKET_REFUSE_MISMATCH = 0x37, /* the consoles do not have the same link mode */
    PACKET_PLAYER_LEFT = 0x38,
    PACKET_PLAYER_SOUND = 0x39,
    PACKET_MAP_INFO_CONFIRMED = 0x3A,
    PACKET_MAP_INFO = 0x3B,
    PACKET_ACKNOWLEDGE = 0x3E, /* value = number of the next message expected */
    PACKET_MESSAGE = 0x3F
};

/* Bytes of a received packet */
enum
{
    PACKET_SIZE_CONTROL = 4,
    PACKET_SIZE_MESSAGE = 0x1A,
    PACKET_SIZE_MAP_INFO = 0x84,
    PACKET_SIZE_LARGE_MESSAGE = 0x86
};

/* Default link settings, loaded when the link state is reset. */
extern struct LinkSettings gDefaultLinkSettings;

/* Sound effect played on the other consoles when a linked player acts, by link player. */
extern const u16 gLinkPlayerSounds[];

/* Position of the next word to read in the receive queue of each player. */
extern volatile u16 gLinkReceiveReadPos[];

/* Mask of players whose extra map information was confirmed. */
extern volatile u8 gLinkMapInfoUnusedMask;

/* The link state and the key exchange are changed by the serial interrupt: fields are volatile. */
#define LINK_STATE    ((volatile struct LinkState *)gLinkState)
#define LINK_KEY_SYNC ((volatile struct LinkKeySync *)gLinkKeySync)

/* The link state read again at each use, for the functions where the pointer itself is volatile. */
#define LINK_STATE_IO (*((volatile struct LinkState **)&gLinkState))

/* The key exchange is changed by the serial interrupt: its fields are read as volatile. */
struct LinkKeySyncVolatile
{
    vu16 phase;
    vu16 unk02;
    vu8 writeIndex;
    vu8 readIndex;
    vu16 outgoingKeys;
    u16 receivedKeys[64][4];
    vu16 currentKeys[4];
    vu16 combinedKeys;
    vu16 allPlayersReady;
};
#define KEY_SYNC ((struct LinkKeySyncVolatile *)gLinkKeySync)

/* Map information sent by one linked player: the flags and the summaries of that player's design maps. */
struct LinkPlayerMapInfo
{
    vu8 mapCategoryFlags[3];
    vu8 unlockedCoFlags[3];
    vu8 ownedMapFlags[OWNED_MAP_FLAG_BYTES];
    u8 filler1D[3];
    struct LinkDesignMapSummary summaries[DESIGN_MAPS_PER_PLAYER];
};

/* One byte of the shared link buffers, declared as a volatile bit field: needed to match. */
struct LinkFlagByte
{
    vu8 value : 8;
} __attribute__((packed));

/* View of the link state with the word buffer where a received packet is assembled. */
struct LinkStatePacketWordsView
{
    u8 filler0[0x2C];
    vu16 packetBuffer[128];
};

/* Flat view of the shared map information: the combined flags, then the 12 design map summaries. */
struct LinkSharedMapFlat
{
    u8 mapCategoryFlags[3];
    u8 unlockedCoFlags[3];
    u8 ownedMapFlags[OWNED_MAP_FLAG_BYTES];
    u8 filler1D[3];
    struct LinkDesignMapSummary summaries[SHARED_DESIGN_MAP_COUNT];
};
#define SHARED_SUMMARIES (((struct LinkSharedMapFlat *)gLinkSharedMapInfo)->summaries)

/* Shared summary of one of the design maps of a link player */
#define SHARED_SUMMARY(player, slot) SHARED_SUMMARIES[(player) * DESIGN_MAPS_PER_PLAYER + (slot)]

/* View of the link state used by the update at each frame: its fields are changed by the interrupt. */
struct LinkStateUpdateView
{
    volatile u8 linkMode;
    volatile u8 mode;
    volatile u16 serialStatus;
    volatile u16 step;
    volatile s8 localPlayer;
    volatile u8 connectedPlayerCount;
    volatile u8 detectedMask;
    volatile u8 connectedMask;
    volatile u8 playerStatus[4];
    volatile u16 lastReceivedWords[4];
    volatile u8 timeoutCounters[4];
    volatile u8 updatesSinceInterrupt;
    volatile u8 keyMismatchCount;
    volatile u8 acknowledgedMask;
    volatile u8 resendTimer;
    volatile u8 sendCount;
    volatile u8 cableCheckFailures;
    volatile u16 nextSequenceNumber;
    volatile u16 currentSequenceNumber;
    volatile u16 expectedSequenceNumbers[4];
    u16 packetBuffer[128];
    struct LinkMessage outgoingMessages[32];
    struct LinkMessage incomingMessages[16];
    volatile u8 outgoingReadIndex;
    volatile u8 outgoingWriteIndex;
    volatile u8 incomingReadIndex;
    volatile u8 incomingWriteIndex;
};
#define UPDATE_STATE ((struct LinkStateUpdateView *)gLinkState)

/*
 * Empties all link buffers: send and receive queues, 32 outgoing and 16 incoming messages,
 * received keys, sequence numbers, player status and time-out counters.
 */
void ResetLinkBuffers(void)
{
    s32 i;
    s32 j;
    struct LinkMessage *outgoing;
    struct LinkMessage *incoming;

    gInSerialInterrupt = 0;
    LINK_STATE->nextSequenceNumber = 0;
    LINK_STATE->currentSequenceNumber = 0;
    LINK_STATE->outgoingReadIndex = 0;
    LINK_STATE->outgoingWriteIndex = 0;
    LINK_STATE->incomingReadIndex = 0;
    LINK_STATE->incomingWriteIndex = 0;
    LINK_STATE->updatesSinceInterrupt = 0;
    LINK_STATE->keyMismatchCount = 0;
    LINK_STATE->cableCheckFailures = 0;

    for (j = 0; j < LINK_PLAYER_COUNT; j++)
    {
        LINK_STATE->playerStatus[j] = LINK_PLAYER_NONE;
        LINK_STATE->timeoutCounters[j] = 0;
        LINK_STATE->lastReceivedWords[j] = 0;
        LINK_STATE->expectedSequenceNumbers[j] = 0;
        for (i = 0; i < LINK_KEY_QUEUE_SIZE; i++)
            LINK_KEY_SYNC->receivedKeys[i][j] = LINK_KEYS_INVALID;
        /* stored twice: needed to match */
        LINK_KEY_SYNC->currentKeys[j] = LINK_KEY_SYNC->currentKeys[j] = LINK_KEYS_INVALID;
        gLinkSelectableEntries[j] = 0;
    }
    for (j = 0; j < LINK_MESSAGE_DATA_SIZE; j++)
    {
        ((struct LinkFlagByte *)&gLinkMessageBuffer)[j].value = 0;
        ((struct LinkStatePacketWordsView *)gLinkState)->packetBuffer[j] = 0;
    }
    for (i = 0; i < OUTGOING_MESSAGE_COUNT; i++)
    {
        outgoing = &gLinkState->outgoingMessages[i];
        outgoing->type = 0;
        for (j = 0; j < LINK_MESSAGE_DATA_SIZE; j++)
            outgoing->data[j] = 0;
    }
    for (i = 0; i < INCOMING_MESSAGE_COUNT; i++)
    {
        incoming = &gLinkState->incomingMessages[i];
        incoming->type = 0;
        for (j = 0; j < LINK_MESSAGE_DATA_SIZE; j++)
            incoming->data[j] = 0;
    }
    gLinkSendReadPos = *(vu16 *)&gLinkSendWritePos = 0;
    for (j = 0; j < LINK_SEND_QUEUE_SIZE; j++)
        gLinkSendQueue[j] = 0;
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
    {
        gLinkReceiveReadPos[i] = gLinkReceiveWritePos[i] = 0;
        for (j = 0; j < LINK_RECEIVE_QUEUE_SIZE; j++)
            gLinkReceiveQueue[j][i] = 0;
    }
}

/*
 * Resets the shared key exchange: first phase, empty key queue, no keys to send and no valid
 * combined keys.
 */
void ResetLinkKeySync(void)
{
    LINK_KEY_SYNC->phase = 0;
    LINK_KEY_SYNC->unk02 = 0;
    LINK_KEY_SYNC->writeIndex = 1;
    LINK_KEY_SYNC->readIndex = 0;
    LINK_KEY_SYNC->outgoingKeys = LINK_NO_KEYS;
    LINK_KEY_SYNC->combinedKeys = LINK_KEYS_INVALID;
    LINK_KEY_SYNC->allPlayersReady = 0;
}

/*
 * Clears the map information gathered over the link (categories, unlocked COs, owned maps, 12
 * design map summaries) and the names of the four link players.
 */
void ClearLinkSharedMapInfo(void)
{
    s32 i;
    s32 j;

    for (j = 0; j < 3; j++)
        ((vu8 *)&gLinkSharedMapInfo)[j] &= 0;
    for (j = 0; j < 3; j++)
        ((vu8 *)&gLinkSharedUnlockedCos)[j] &= 0;
    for (j = 0; j < OWNED_MAP_FLAG_BYTES; j++)
        ((vu8 *)&gLinkSharedOwnedMaps)[j] &= 0;
    for (i = 0; i < SHARED_DESIGN_MAP_COUNT; i++)
    {
        SHARED_SUMMARIES[i].unk00 = SHARED_SUMMARIES[i].unk02 = 0;
        SHARED_SUMMARIES[i].propertyCount = SHARED_SUMMARIES[i].lowestCaptureLimit =
            SHARED_SUMMARIES[i].playerCount = 0;
        for (j = 0; j < DESIGN_MAP_NAME_SIZE; j++)
            SHARED_SUMMARIES[i].name[j] = 0;
        for (j = 0; j < 5; j++)
            SHARED_SUMMARIES[i].armies[j] = 0;
    }
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
    {
        for (j = 0; j < LINK_PLAYER_NAME_SIZE; j++)
            ((vu8(*)[LINK_PLAYER_NAME_SIZE])gLinkPlayerNames)[i][j] &= 0;
    }
}

/*
 * Puts the whole link state back to 'not connected' (local player -1), clears the buffers and
 * shared map information, and loads the default link settings.
 */
void InitLinkState(void)
{
    gGameState.linkPlay = 0;
    LINK_STATE->linkMode = 0;
    LINK_STATE->mode = LINK_MODE_NONE;
    LINK_STATE->step = 0;
    LINK_STATE->serialStatus = 0;
    gLinkMessageAwaitingAck = 0;
    LINK_STATE->localPlayer = -1;
    LINK_STATE->connectedPlayerCount = 0;
    LINK_STATE->detectedMask = 0;
    LINK_STATE->connectedMask = 0;
    LINK_STATE->acknowledgedMask = 0;
    LINK_STATE->resendTimer = 0;
    LINK_STATE->sendCount = 0;
    ResetLinkKeySync();
    ResetLinkBuffers();
    ClearLinkSharedMapInfo();
    LINK_STATE->recordedFrameCount = 0;
    LINK_STATE->connectedPlayerMask = 0;
    LINK_STATE->unk1AB3 = 0;
    LINK_STATE->recordedLocalPlayer = -1;
    gLinkSettings = gDefaultLinkSettings;
    gReverseSort = 0;
}

/*
 * Tests the 'all consoles ready' bit of the serial control register; returns 0 once it has been
 * missing for more than 10 checks in a row, otherwise 1.
 */
u8 IsLinkCableConnected(void)
{
    u16 serialStatus = LINK_STATE->serialStatus;

    LINK_STATE->serialStatus = 0;
    if (!(serialStatus & SERIAL_ALL_READY) && !(REG_SIOCNT & SERIAL_ALL_READY))
        LINK_STATE->cableCheckFailures++;
    else
        LINK_STATE->cableCheckFailures = 0;
    if (LINK_STATE->cableCheckFailures > MAX_CABLE_CHECK_FAILURES)
        return 0;
    return 1;
}

/* Returns 1 if link player playerNumber (0-3) is in the mask of connected players. */
u8 IsLinkPlayerConnected(s8 playerNumber)
{
    if ((LINK_STATE->connectedMask >> playerNumber) & 1)
        return 1;
    return 0;
}

/* Returns 1 if the console of link player playerNumber (0-3) was detected on the cable. */
u8 IsLinkPlayerDetected(s8 playerNumber)
{
    if ((LINK_STATE->detectedMask >> playerNumber) & 1)
        return 1;
    return 0;
}

/*
 * Returns 1 if the connected players are exactly the first 2, 3 or 4 and that same number of
 * players have been accepted.
 */
u8 AreAllLinkPlayersReady(void)
{
    s32 i, count = 0;

    for (i = 0; i < LINK_PLAYER_COUNT; i++)
    {
        if (gLinkState->playerStatus[i] == LINK_PLAYER_ACCEPTED)
            count++;
    }

    if ((LINK_STATE->connectedMask == 0x3 && count == 2) || (LINK_STATE->connectedMask == 0x7 && count == 3)
        || (LINK_STATE->connectedMask == 0xF && count == 4))
    {
        return 1;
    }

    return 0;
}

/* Returns the link player number of this console (0-3, or -1 if not known yet). */
s8 GetLocalLinkPlayer(void)
{
    return gLinkState->localPlayer;
}

/* Returns how many of the four consoles were detected on the cable. */
s8 CountDetectedLinkPlayers(void)
{
    s32 i;
    s8 count;

    count = 0;
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
    {
        if (IsLinkPlayerDetected(i) == 1)
            count++;
    }
    return count;
}

/* Counts the connected link players, keeps the number in the link state and returns it. */
s8 CountConnectedLinkPlayers(void)
{
    s32 i;

    LINK_STATE->connectedPlayerCount = 0;
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
    {
        if (IsLinkPlayerConnected(i) == 1)
            LINK_STATE->connectedPlayerCount++;
    }
    return LINK_STATE->connectedPlayerCount;
}

/* Returns the current step of the link connection. */
u16 GetLinkStep(void)
{
    return gLinkState->step;
}

/*
 * Adds a packet of length bytes to the send queue, preceded by a marker, its length and a
 * checksum; returns the number of 16-bit words or -1 if the queue is full.
 */
s16 QueueLinkPacket(u16 *packet, u16 length)
{
    u32 pos;
    u32 sum;
    u16 wordCount;
    s32 i;

    pos = *(vu16 *)&gLinkSendWritePos;
    wordCount = length >> 1;
    sum = wordCount + PACKET_MARKER;
    gLinkSendQueue[pos] = PACKET_MARKER;
    pos = (pos + 1) & (LINK_SEND_QUEUE_SIZE - 1);
    if (pos == *(vu16 *)&gLinkSendReadPos)
        return -1;
    gLinkSendQueue[pos] = wordCount;
    pos = (pos + 1) & (LINK_SEND_QUEUE_SIZE - 1);
    if (pos == *(vu16 *)&gLinkSendReadPos)
        return -1;
    for (i = 0; i < wordCount; i++)
        sum = (u16)(sum + ((i + 1) * packet[i]));

    gLinkSendQueue[pos] = sum;
    pos = (pos + 1) & (LINK_SEND_QUEUE_SIZE - 1);
    if (pos == *(vu16 *)&gLinkSendReadPos)
        return -1;
    for (i = 0; i < wordCount; i++)
    {
        sum = pos; /* needed to match */
        gLinkSendQueue[sum] = packet[i];
        pos = (pos + 1) & (LINK_SEND_QUEUE_SIZE - 1);
        if (pos == *(vu16 *)&gLinkSendReadPos)
            return -1;
    }

    gLinkSendWritePos = pos;
    return wordCount;
}

/*
 * Takes the next complete packet of player playerNumber from the receive queue into destination
 * and checks its checksum; returns its size in bytes, -2 if it is not complete yet, -3 if the
 * checksum is wrong or -4 if no valid packet was found.
 */
s16 ReadLinkPacket(s8 playerNumber, u16 *destination)
{
    s16 sum;
    s16 receivedSum;
    s16 availableWords;
    s16 wordCount;
    u16 lengthPos;
    s32 i;
    s32 baseSum;

    sum = 0;
    if (gLinkReceiveReadPos[playerNumber] == gLinkReceiveWritePos[playerNumber])
        return -2;
    if (gLinkReceiveQueue[gLinkReceiveReadPos[playerNumber]][playerNumber] != PACKET_MARKER)
    {
        /* skip everything up to the start of the next packet */
        while (gLinkReceiveReadPos[playerNumber] != gLinkReceiveWritePos[playerNumber])
        {
            do
            {
                gLinkReceiveReadPos[playerNumber]++;
                gLinkReceiveReadPos[playerNumber] &= LINK_RECEIVE_QUEUE_SIZE - 1;
                if (gLinkReceiveQueue[gLinkReceiveReadPos[playerNumber]][playerNumber] == PACKET_MARKER
                    && gLinkReceiveReadPos[playerNumber] != gLinkReceiveWritePos[playerNumber])
                    goto found;
            } while (0); /* needed to match */
        }
        return -4;
    }
found:
    do
    {
        if (gLinkReceiveWritePos[playerNumber] < gLinkReceiveReadPos[playerNumber])
        {
            availableWords = gLinkReceiveWritePos[playerNumber]
                             - (gLinkReceiveReadPos[playerNumber] - LINK_RECEIVE_QUEUE_SIZE);
            goto counted;
        }
    } while (0); /* needed to match, with the goto */
    availableWords = gLinkReceiveWritePos[playerNumber] - gLinkReceiveReadPos[playerNumber];
counted:
    if (availableWords <= 1)
        return -4;
    if (gLinkReceiveReadPos[playerNumber] + 1 < LINK_RECEIVE_QUEUE_SIZE)
        lengthPos = gLinkReceiveReadPos[playerNumber] + 1;
    else
        lengthPos = 0;
    wordCount = gLinkReceiveQueue[lengthPos][playerNumber];
    if (wordCount > MAX_PACKET_WORDS)
    {
        gLinkReceiveReadPos[playerNumber]++;
        gLinkReceiveReadPos[playerNumber] &= LINK_RECEIVE_QUEUE_SIZE - 1;
        return -4;
    }
    /* the marker, the length and the checksum come before the data */
    if (wordCount + 3 > availableWords)
        return -2;
    gLinkReceiveReadPos[playerNumber] += 2;
    gLinkReceiveReadPos[playerNumber] &= LINK_RECEIVE_QUEUE_SIZE - 1;
    receivedSum = gLinkReceiveQueue[gLinkReceiveReadPos[playerNumber]][playerNumber];
    gLinkReceiveReadPos[playerNumber]++;
    gLinkReceiveReadPos[playerNumber] &= LINK_RECEIVE_QUEUE_SIZE - 1;
    baseSum = wordCount + PACKET_MARKER;
    sum += baseSum;
    for (i = 0; i < wordCount; i++)
    {
        do
        {
            sum += (u16)(gLinkReceiveQueue[gLinkReceiveReadPos[playerNumber]][playerNumber] * (i + 1));
            destination[i] = gLinkReceiveQueue[gLinkReceiveReadPos[playerNumber]][playerNumber];
            gLinkReceiveReadPos[playerNumber]++;
            gLinkReceiveReadPos[playerNumber] &= LINK_RECEIVE_QUEUE_SIZE - 1;
        } while (0); /* needed to match */
    }
    if (sum != receivedSum)
        return -3;
    return wordCount * 2;
}

/*
 * Writes the 16-bit word at word to the serial send register; on the first console it may also
 * start the transfer, at once or after a delay, depending on startTransfer and the link settings.
 */
s32 SendLinkWord(u16 *word, s32 startTransfer)
{
    s32 delay;

    if (gSerialPlayerNumber >= LINK_PLAYER_COUNT)
        return -4;

    do
    {
        REG_SIOMLT_SEND = *word;
    } while (REG_SIOMLT_SEND != *word);

    if (gSerialPlayerNumber == 0)
    {
        /* delay first tells whether the transfer must start now: needed to match */
        delay = FALSE;
        if (gActiveLinkSettings->transferDelay != 0)
        {
            if (gLinkTransferStarted == 0 || startTransfer < 0)
                delay = TRUE;
        }
        else
        {
            delay = TRUE;
        }
        if (delay)
        {
            if (gSerialFlags & SERIAL_FLAG_TRANSFER_DELAY)
                delay = gLinkTransferDelays[gLinkTransferDelayIndex];
            else
                delay = 0;
            if (delay != 0)
                StartLinkTransferTimer(delay);
            else
                REG_SIOCNT = gSerialControlBase | SERIAL_START_MULTIPLAYER;
        }
    }

    gLinkTransferStarted = 1;
    return 5;
}

/*
 * Takes one received 16-bit word per player from the receive queues into words; gives four empty
 * words and returns -1 if a player's queue is empty.
 */
s32 ReadLinkWords(s32 player, u16 *words)
{
    s32 i;

    if (gLinkReceiveState == 1)
    {
        *words++ = LINK_EMPTY_WORD;
        *words++ = LINK_EMPTY_WORD;
        *words++ = LINK_EMPTY_WORD;
        *words++ = LINK_EMPTY_WORD;
        return 5;
    }
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
    {
        if (gLinkReceiveReadPos[i] == gLinkReceiveWritePos[i])
        {
            *words++ = LINK_EMPTY_WORD;
            *words++ = LINK_EMPTY_WORD;
            *words++ = LINK_EMPTY_WORD;
            *words++ = LINK_EMPTY_WORD;
            return -1;
        }
    }
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
    {
        *words++ = gLinkReceiveQueue[gLinkReceiveReadPos[i]][i];
        gLinkReceiveReadPos[i]++;
        gLinkReceiveReadPos[i] &= LINK_RECEIVE_QUEUE_SIZE - 1;
    }
    return 5;
}

/*
 * Sends a packet with the local player number and CO, which makes the receiving consoles play that
 * player's sound effect during a match.
 */
void SendLinkPlayerSound(void)
{
    gLinkControlPacket.type = PACKET_PLAYER_SOUND;
    gLinkControlPacket.sender = LINK_STATE->localPlayer;
    gLinkControlPacket.value = gGameState.cos[LINK_STATE->localPlayer + 1];
    QueueLinkPacket((u16 *)&gLinkControlPacket, sizeof(gLinkControlPacket));
}

/* Plays the sound effect assigned to a link player (0-3). */
void PlayLinkPlayerSound(u8 player)
{
    u16 sounds[LINK_PLAYER_COUNT];

    CopyMemory_StringMemory((u8 *)sounds, (u8 *)gLinkPlayerSounds, sizeof(sounds));
    PlaySoundEffect(sounds[player]);
}

/*
 * Run at each vertical blank: checks for lost connections, handles the packets received from each
 * player, resends the current message until all players acknowledge it, and in shared key mode
 * sends the local keys.
 */
void UpdateLink(void)
{
    s32 dataSize;
    s32 i;
    s32 j;
    s32 refusal;
    s16 packetSize;
    struct LinkMessage *message;
    struct LinkMessage *mapInfoPacket;
    struct LinkControlPacket *control;

    if (UPDATE_STATE->step <= 4)
        return;
    if (UPDATE_STATE->mode == LINK_MODE_NONE)
        return;
    UPDATE_STATE->updatesSinceInterrupt++;
    if (UPDATE_STATE->step == LINK_STEP_CONNECTED)
    {
        if (UPDATE_STATE->updatesSinceInterrupt > LINK_TIMEOUT)
        {
            UPDATE_STATE->playerStatus[UPDATE_STATE->localPlayer] = LINK_PLAYER_NONE;
            goto error;
        }
        if (UPDATE_STATE->mode != LINK_MODE_NONE && IsLinkCableConnected() == 0)
        {
            UPDATE_STATE->playerStatus[UPDATE_STATE->localPlayer] = LINK_PLAYER_NONE;
            goto error;
        }
        if (UPDATE_STATE->mode == LINK_MODE_SHARED_KEYS
            && (UPDATE_STATE->keyMismatchCount > MAX_KEY_MISMATCHES
                || KEY_SYNC->writeIndex == KEY_SYNC->readIndex))
        {
            UPDATE_STATE->playerStatus[UPDATE_STATE->localPlayer] = LINK_PLAYER_NONE;
            goto error;
        }
        for (i = 0; i < LINK_PLAYER_COUNT; i++)
        {
            if (UPDATE_STATE->timeoutCounters[i] > LINK_TIMEOUT)
            {
                UPDATE_STATE->playerStatus[i] = LINK_PLAYER_NONE;
                goto error;
            }
        }
    }
    if (UPDATE_STATE->mode == LINK_MODE_PACKETS)
    {
        /* acknowledgedMask: mask of the players who have the current message, this console included */
        UPDATE_STATE->acknowledgedMask |= 1 << UPDATE_STATE->localPlayer;
        for (i = 0; i < LINK_PLAYER_COUNT; i++)
        {
retry:
            packetSize = ReadLinkPacket(i, UPDATE_STATE->packetBuffer);
            if (packetSize <= 0)
                continue;
            switch (packetSize)
            {
            case PACKET_SIZE_MESSAGE:
            case PACKET_SIZE_LARGE_MESSAGE:
                message = (struct LinkMessage *)UPDATE_STATE->packetBuffer;
                switch (message->type)
                {
                case PACKET_MESSAGE:
                    if (message->sender == UPDATE_STATE->localPlayer)
                        break;
                    if (message->sequenceNumber != UPDATE_STATE->expectedSequenceNumbers[message->sender])
                    {
                        gLinkControlPacket.type = PACKET_ACKNOWLEDGE;
                        gLinkControlPacket.sender = UPDATE_STATE->localPlayer;
                        gLinkControlPacket.value = UPDATE_STATE->expectedSequenceNumbers[message->sender];
                        QueueLinkPacket((u16 *)&gLinkControlPacket, sizeof(gLinkControlPacket));
                        goto retry;
                    }
                    StoreReceivedLinkMessage(message);
                    gLinkControlPacket.type = PACKET_ACKNOWLEDGE;
                    gLinkControlPacket.sender = UPDATE_STATE->localPlayer;
                    gLinkControlPacket.value = UPDATE_STATE->expectedSequenceNumbers[message->sender] + 1;
                    QueueLinkPacket((u16 *)&gLinkControlPacket, sizeof(gLinkControlPacket));
                    break;
                case PACKET_PLAYER_NAME:
                    for (j = 0; j < LINK_PLAYER_NAME_SIZE; j++)
                    {
                        ((struct LinkFlagByte(*)[LINK_PLAYER_NAME_SIZE])gLinkPlayerNames)[i][j].value =
                            message->data[j];
                    }
                    /* This packet has the link mode of the sender in place of a sequence number.
                       Only the first console answers. */
                    if ((IsLinkPlayerConnected(i) == 0
                         && UPDATE_STATE->linkMode == (u8)message->sequenceNumber
                         && UPDATE_STATE->step <= LINK_STEP_NO_ERROR_CHECKS)
                        || IsLinkPlayerConnected(i) == 1)
                    {
                        if (UPDATE_STATE->localPlayer == 0)
                        {
                            gLinkControlPacket.type = PACKET_ACCEPT_PLAYER;
                            gLinkControlPacket.sender = UPDATE_STATE->localPlayer;
                            gLinkControlPacket.value = i;
                            QueueLinkPacket((u16 *)&gLinkControlPacket, sizeof(gLinkControlPacket));
                        }
                    }
                    else
                    {
                        if (UPDATE_STATE->localPlayer == 0)
                        {
                            if (UPDATE_STATE->linkMode != (u8)message->sequenceNumber)
                                refusal = PACKET_REFUSE_MISMATCH;
                            else
                                refusal = PACKET_REFUSE_PLAYER;
                            gLinkControlPacket.type = refusal;
                            gLinkControlPacket.sender = UPDATE_STATE->localPlayer;
                            gLinkControlPacket.value = i;
                            QueueLinkPacket((u16 *)&gLinkControlPacket, sizeof(gLinkControlPacket));
                        }
                    }
                    break;
                }
                break;
            case PACKET_SIZE_MAP_INFO:
                mapInfoPacket = (struct LinkMessage *)UPDATE_STATE->packetBuffer;
                if (mapInfoPacket->type == PACKET_MAP_INFO)
                {
                    MergeLinkMapInfo(i, &UPDATE_STATE->packetBuffer[2]);
                    gLinkMapInfoReceivedMask |= 1 << mapInfoPacket->sender;
                }
                break;
            case PACKET_SIZE_CONTROL:
                control = (struct LinkControlPacket *)UPDATE_STATE->packetBuffer;
                switch (control->type)
                {
                case PACKET_PLAYER_SOUND:
                    if (gTurnState == 5)
                        PlayLinkPlayerSound(control->sender);
                    break;
                case PACKET_ACKNOWLEDGE:
                    if (gLinkMessageAwaitingAck != 0 && control->sender != UPDATE_STATE->localPlayer
                        && control->value == (u16)(UPDATE_STATE->currentSequenceNumber + 1))
                        UPDATE_STATE->acknowledgedMask |= 1 << i;
                    else if (control->sender == UPDATE_STATE->localPlayer)
                        goto retry;
                    break;
                case PACKET_MAP_INFO_CONFIRMED:
                    gLinkMapInfoConfirmedMask |= 1 << i;
                    break;
                case PACKET_PLAYER_LEFT:
                    gLinkSendWritePos = gLinkSendReadPos;
                    UPDATE_STATE->playerStatus[control->sender] = LINK_PLAYER_NONE;
                    UPDATE_STATE->connectedMask &= ~(1 << control->sender);
                    break;
                case PACKET_REFUSE_MISMATCH:
                    if (IsLinkPlayerConnected(control->value) == 0)
                    {
                        UPDATE_STATE->playerStatus[(UPDATE_STATE->serialStatus & SERIAL_PLAYER_NUMBER) >> 4] =
                            LINK_PLAYER_REFUSED;
                        UPDATE_STATE->playerStatus[control->value] = LINK_PLAYER_REFUSED;
                        UPDATE_STATE->step; /* needed to match */
                    }
                    break;
                case PACKET_REFUSE_PLAYER:
                    if (IsLinkPlayerConnected(control->value) == 0)
                    {
                        UPDATE_STATE->playerStatus[control->value] = LINK_PLAYER_REFUSED;
                        UPDATE_STATE->step; /* needed to match */
                    }
                    break;
                case PACKET_ACCEPT_PLAYER:
                    UPDATE_STATE->playerStatus[control->value] = LINK_PLAYER_ACCEPTED;
                    UPDATE_STATE->connectedMask |= 1 << control->value;
                    UPDATE_STATE->timeoutCounters[control->value] = 0;
                    break;
                }
                break;
            }
        }
        /* resendTimer: updates since the message was last sent, from 0 to 15; sendCount: number of times it was sent */
        if (UPDATE_STATE->resendTimer == 0)
        {
            if (UPDATE_STATE->sendCount > LINK_TIMEOUT)
            {
                CreateTaskGetIndex(&gLinkErrorTask, 0);
                UPDATE_STATE->step = LINK_STEP_ERROR;
                return;
            }
            message = GetNextOutgoingLinkMessage(&dataSize);
            if (message != NULL)
            {
                /* the 6 bytes before the data are sent too */
                if (QueueLinkPacket((u16 *)message, dataSize + 6) > 0)
                {
                    UPDATE_STATE->resendTimer = 0;
                    UPDATE_STATE->sendCount++;
                    gLinkMessageAwaitingAck = 1;
                }
                else
                {
                    UPDATE_STATE->resendTimer = 0;
                    UPDATE_STATE->sendCount++;
                }
            }
        }
        if (gLinkMessageAwaitingAck != 0
            && (UPDATE_STATE->acknowledgedMask & UPDATE_STATE->connectedMask) == UPDATE_STATE->connectedMask)
        {
            UPDATE_STATE->currentSequenceNumber++;
            UPDATE_STATE->outgoingMessages[UPDATE_STATE->outgoingReadIndex].type = 0;
            UPDATE_STATE->outgoingReadIndex++;
            UPDATE_STATE->outgoingReadIndex &= OUTGOING_MESSAGE_COUNT - 1;
            gLinkMessageAwaitingAck = 0;
            UPDATE_STATE->resendTimer = UPDATE_STATE->sendCount = UPDATE_STATE->acknowledgedMask = 0;
        }
        else
        {
            UPDATE_STATE->resendTimer++;
            UPDATE_STATE->resendTimer &= 0xF;
        }
    }
    else if (UPDATE_STATE->mode == LINK_MODE_SHARED_KEYS || UPDATE_STATE->mode == LINK_MODE_TRANSITION)
    {
        if (UPDATE_STATE->localPlayer == 0)
        {
            SendLinkWord((u16 *)&KEY_SYNC->outgoingKeys, 1);
            KEY_SYNC->outgoingKeys = LINK_NO_KEYS;
        }
    }
    return;

error:
    CreateTaskGetIndex(&gLinkErrorTask, 0);
    UPDATE_STATE->step = LINK_STEP_ERROR;
}

/*
 * Adds the map information received from player playerNumber to the shared one: combines the flags
 * of maps and COs, and copies that player's 3 design map summaries.
 */
void MergeLinkMapInfo(s16 playerNumber, struct LinkPlayerMapInfo *info)
{
    s32 i;
    s32 j;

    for (j = 0; j < 3; j++)
        ((struct LinkFlagByte *)gLinkSharedMapInfo)[j].value |= info->mapCategoryFlags[j];
    for (j = 0; j < 3; j++)
        ((struct LinkFlagByte *)gLinkSharedUnlockedCos)[j].value |= info->unlockedCoFlags[j];
    for (j = 0; j < OWNED_MAP_FLAG_BYTES; j++)
        ((struct LinkFlagByte *)gLinkSharedOwnedMaps)[j].value |= info->ownedMapFlags[j];
    for (i = 0; i < DESIGN_MAPS_PER_PLAYER; i++)
    {
        SHARED_SUMMARY(playerNumber, i).unk00 = info->summaries[i].unk00;
        SHARED_SUMMARY(playerNumber, i).unk02 = info->summaries[i].unk02;
        SHARED_SUMMARY(playerNumber, i).playerCount = info->summaries[i].playerCount;
        SHARED_SUMMARY(playerNumber, i).propertyCount = info->summaries[i].propertyCount;
        SHARED_SUMMARY(playerNumber, i).lowestCaptureLimit = info->summaries[i].lowestCaptureLimit;
        for (j = 0; j < DESIGN_MAP_NAME_SIZE; j++)
            SHARED_SUMMARY(playerNumber, i).name[j] = info->summaries[i].name[j];
        for (j = 0; j < 5; j++)
            SHARED_SUMMARY(playerNumber, i).armies[j] = info->summaries[i].armies[j];
    }
}

/*
 * Moves the shared key exchange to its next phase number (0-7) and clears all key states and
 * pending keys, so that keys of the previous phase are not used.
 */
void ResyncLinkKeys(void)
{
    s32 i;

    KEY_SYNC->phase++;
    KEY_SYNC->phase &= LINK_PHASE_COUNT - 1;
    InitKeyStates();
    REG_IME = 0;
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
        KEY_SYNC->receivedKeys[0][i] |= LINK_KEYS_INVALID;
    KEY_SYNC->outgoingKeys = LINK_NO_KEYS;
    KEY_SYNC->readIndex = 0;
    KEY_SYNC->writeIndex = 1;
    REG_IME = 1;
}

/*
 * Takes the next set of key words of the four players from the receive queue and makes it the
 * current one.
 */
void FetchLinkKeys(void)
{
    s32 i;

    for (i = 0; i < LINK_PLAYER_COUNT; i++)
        KEY_SYNC->currentKeys[i] = KEY_SYNC->receivedKeys[KEY_SYNC->readIndex][i];
    KEY_SYNC->readIndex++;
    KEY_SYNC->readIndex &= LINK_KEY_QUEUE_SIZE - 1;
}

/*
 * Updates the key state of each of the four players from the key words received; keeps the
 * previous keys if a word is invalid and uses no keys if the phases differ.
 */
void UpdateLinkPlayerKeyStates(void)
{
    u16 keys[LINK_PLAYER_COUNT];
    s32 i;
    s32 invalidCount = 0;
    s32 mismatchCount = 0;
    s32 localPhase;

    localPhase = (KEY_SYNC->currentKeys[LINK_STATE->localPlayer] & KEY_WORD_PHASE) >> KEY_WORD_PHASE_SHIFT;
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
    {
        keys[i] = 0;
        if (IsLinkPlayerConnected(i))
        {
            if (KEY_SYNC->currentKeys[i] == LINK_KEYS_INVALID || KEY_SYNC->currentKeys[i] == LINK_NO_KEYS
                || KEY_SYNC->currentKeys[i] == LINK_EMPTY_WORD
                || (KEY_SYNC->currentKeys[i] & KEY_WORD_VALID) == 0)
                invalidCount++;
            if (((KEY_SYNC->currentKeys[i] & KEY_WORD_PHASE) >> KEY_WORD_PHASE_SHIFT) != localPhase)
                mismatchCount++;
        }
    }
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
    {
        if (IsLinkPlayerConnected(i))
        {
            if (invalidCount == 0 && mismatchCount == 0)
                keys[i] = KEY_SYNC->currentKeys[i] & KEY_WORD_KEYS;
            else if (mismatchCount != 0)
                keys[i] = 0;
            else
                keys[i] = gKeyStates[i].previousHeld;
        }
    }
    if (mismatchCount != 0)
        LINK_STATE->keyMismatchCount++;
    else
        LINK_STATE->keyMismatchCount = 0;
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
        ((void (*)(struct KeyState *, u16))UpdateKeyState)(&gKeyStates[i], keys[i]);
}

/* Returns 1 if the link is in the mode where the consoles share their keys at each frame. */
s32 IsLinkKeySyncActive(void)
{
    if (gLinkState->mode != LINK_MODE_SHARED_KEYS)
        return 0;
    return 1;
}

/*
 * Waits for the keys of the other consoles, prepares the local keys for sending, and returns the
 * keys of all connected players combined (previous keys if the data is invalid, none if the phases
 * differ).
 */
s32 ReadLinkKeys(void)
{
    s32 i;
    u16 combinedKeys;
    u16 phaseBits;

    combinedKeys = 0;
    if (gGameState.linkPlay != 0 && LINK_STATE->mode == LINK_MODE_SHARED_KEYS)
    {
        if (LINK_STATE->localPlayer != 0 && *(volatile s32 *)&gSerialTransferDone == 0)
        {
            while (*(volatile s32 *)&gSerialTransferDone == 0)
            {
                if (LINK_STATE->step == LINK_STEP_ERROR)
                    break;
            }
        }
        REG_IME = 0;
        *(volatile s32 *)&gSerialTransferDone = 0;
        REG_IME = 1;
        FetchLinkKeys();
        KEY_SYNC->outgoingKeys = (KEY_WORD_KEYS & ~REG_KEYINPUT)
                                 | (phaseBits = (u16)(KEY_SYNC->phase << KEY_WORD_PHASE_SHIFT)
                                                | KEY_WORD_VALID) /* needed to match */
                                 | (KEY_SYNC->unk02 << 13);
        for (i = 0; i < LINK_PLAYER_COUNT; i++)
        {
            if (IsLinkPlayerConnected(i))
            {
                if (KEY_SYNC->currentKeys[i] == LINK_KEYS_INVALID || KEY_SYNC->currentKeys[i] == LINK_NO_KEYS
                    || KEY_SYNC->currentKeys[i] == LINK_EMPTY_WORD
                    || (KEY_SYNC->currentKeys[i] & KEY_WORD_VALID) == 0)
                {
                    KEY_SYNC->combinedKeys = LINK_KEYS_INVALID;
                    return gKeyState->previousHeld;
                }
                if (((KEY_SYNC->currentKeys[i] & KEY_WORD_PHASE) >> KEY_WORD_PHASE_SHIFT) == KEY_SYNC->phase)
                {
                    combinedKeys |= KEY_SYNC->currentKeys[i] & KEY_WORD_KEYS;
                }
                else
                {
                    LINK_STATE->keyMismatchCount++;
                    KEY_SYNC->combinedKeys = LINK_KEYS_INVALID;
                    return 0;
                }
            }
        }
        KEY_SYNC->combinedKeys = combinedKeys;
        LINK_STATE->keyMismatchCount = 0;
        return KEY_SYNC->combinedKeys;
    }
    LINK_STATE->keyMismatchCount = 0;
    return gKeyState->previousHeld;
}

/*
 * Moves the link to a step where it still works, but where lost connections and time-outs no
 * longer cause an error.
 */
void StopLinkErrorChecks(void)
{
    LINK_STATE->step = LINK_STEP_NO_ERROR_CHECKS;
}

/* Switches the link to shared key mode, empties the queues, and starts music 0xCE. */
void StartLinkKeySync(void)
{
    struct LinkSettings *settings;
    s32 i;

    LINK_STATE_IO->mode = LINK_STATE_IO->step = 0;
    ResetLinkKeySync();
    settings = &gLinkSettings;
    settings->unk06 = 0xA;
    settings->transferDelay = 0;
    gLinkSendWritePos = gLinkSendReadPos;
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
        gLinkReceiveWritePos[i] = gLinkReceiveReadPos[i];
    LINK_STATE_IO->mode = LINK_MODE_SHARED_KEYS;
    LINK_STATE_IO->step = LINK_STEP_CONNECTED;
    StopAllSound();
    PlayMusic(0xCE);
}

/*
 * Switches the link to packet mode with empty buffers and the normal delay between transfers.
 */
void StartLinkPacketMode(void)
{
    struct LinkSettings *settings;
    s32 i;

    LINK_STATE_IO->mode = LINK_STATE_IO->step = 0;
    ResetLinkBuffers();
    settings = &gLinkSettings;
    settings->transferDelay = PACKET_TRANSFER_DELAY;
    settings->unk06 = PACKET_TRANSFER_DELAY;
    gLinkSendWritePos = gLinkSendReadPos;
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
        gLinkReceiveWritePos[i] = gLinkReceiveReadPos[i];
    LINK_STATE_IO->mode = LINK_MODE_PACKETS;
    LINK_STATE_IO->step = LINK_STEP_CONNECTED;
}

/*
 * Fades out the music and switches the link to packet mode with empty buffers and a shorter delay
 * between transfers.
 */
void FadeMusicAndStartLinkPacketMode(void)
{
    struct LinkSettings *settings;
    s32 i;

    LINK_STATE->step = 0;
    LINK_STATE->mode = LINK_MODE_NONE;
    ResetLinkBuffers();
    FadeOutMusic();
    settings = &gLinkSettings;
    settings->transferDelay = SHORT_PACKET_TRANSFER_DELAY;
    settings->unk06 = SHORT_PACKET_TRANSFER_DELAY;
    gLinkSendWritePos = gLinkSendReadPos;
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
        gLinkReceiveWritePos[i] = gLinkReceiveReadPos[i];
    LINK_STATE->mode = LINK_MODE_PACKETS;
    LINK_STATE->step = LINK_STEP_CONNECTED;
}

/*
 * Puts the link in the transition before shared key mode: resets the key exchange, sends
 * an empty word, empties the queues and clears the all-ready flag of the key exchange.
 */
void PrepareLinkKeySync(void)
{
    struct LinkSettings *settings;
    u16 emptyWord;
    s32 i;

    emptyWord = LINK_EMPTY_WORD;
    LINK_STATE_IO->mode = LINK_MODE_TRANSITION;
    ResetLinkKeySync();
    settings = &gLinkSettings;
    settings->unk06 = 0xA;
    settings->transferDelay = 0;
    SendLinkWord(&emptyWord, 1);
    gLinkSendWritePos = gLinkSendReadPos;
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
        gLinkReceiveWritePos[i] = gLinkReceiveReadPos[i];
    KEY_SYNC->allPlayersReady = 0;
}

/*
 * Leaves the current link mode, sends an empty word, empties the queues and clears the masks of
 * players whose map information was received and confirmed.
 */
void ResetLinkMapInfoExchange(void)
{
    u16 emptyWord;
    s32 i;

    emptyWord = LINK_EMPTY_WORD;
    LINK_STATE_IO->mode = LINK_MODE_NONE;
    SendLinkWord(&emptyWord, 1);
    gLinkSendWritePos = gLinkSendReadPos;
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
        gLinkReceiveWritePos[i] = gLinkReceiveReadPos[i];
    gLinkMapInfoReceivedMask = gLinkMapInfoConfirmedMask = gLinkMapInfoUnusedMask = 0;
}

/*
 * Returns the next message waiting to be sent and stores its data size in size, or returns NULL if
 * there is none.
 */
void *GetNextOutgoingLinkMessage(s32 *size)
{
    struct LinkState *state = gLinkState;

    if (state->outgoingMessages[*(vu8 *)&state->outgoingReadIndex].type != PACKET_MESSAGE)
        return NULL;
    *size = state->outgoingMessages[*(vu8 *)&state->outgoingReadIndex].size;
    return &state->outgoingMessages[*(vu8 *)&state->outgoingReadIndex];
}

/*
 * Copies a received message (type, sender, sequence number, size, data) into the queue of incoming
 * messages.
 */
void StoreReceivedLinkMessage(struct LinkMessage *message)
{
    struct LinkMessage *entry;
    s32 i;

    entry = &LINK_STATE->incomingMessages[LINK_STATE->incomingWriteIndex];
    entry->type = message->type;
    entry->sender = message->sender;
    entry->sequenceNumber = message->sequenceNumber;
    entry->size = message->size;

    for (i = 0; i < message->size; i++)
        entry->data[i] = message->data[i];

    LINK_STATE->incomingWriteIndex++;
    LINK_STATE->incomingWriteIndex &= INCOMING_MESSAGE_COUNT - 1;
}

/*
 * Adds the 20 bytes at message to the queue of outgoing messages, with the local player number and
 * a sequence number.
 */
void QueueLinkMessage(u8 *message)
{
    struct LinkMessage *entry;
    u8 i;

    entry = &LINK_STATE->outgoingMessages[LINK_STATE->outgoingWriteIndex];
    entry->type = PACKET_MESSAGE;
    entry->sender = LINK_STATE->localPlayer;
    entry->sequenceNumber = LINK_STATE->nextSequenceNumber;
    entry->size = SMALL_MESSAGE_DATA_SIZE;
    LINK_STATE->nextSequenceNumber++;
    for (i = 0; i < SMALL_MESSAGE_DATA_SIZE; i++)
        entry->data[i] = message[i];
    LINK_STATE->outgoingWriteIndex++;
    LINK_STATE->outgoingWriteIndex &= OUTGOING_MESSAGE_COUNT - 1;
}

/*
 * Adds the 128 bytes at message to the queue of outgoing messages, with the local player number and
 * a sequence number.
 */
void QueueLargeLinkMessage(u8 *message)
{
    struct LinkMessage *entry;
    u8 i;

    entry = &LINK_STATE->outgoingMessages[LINK_STATE->outgoingWriteIndex];
    entry->type = PACKET_MESSAGE;
    entry->sender = LINK_STATE->localPlayer;
    entry->sequenceNumber = LINK_STATE->nextSequenceNumber;
    entry->size = LINK_MESSAGE_DATA_SIZE;
    LINK_STATE->nextSequenceNumber++;
    for (i = 0; i < LINK_MESSAGE_DATA_SIZE; i++)
        entry->data[i] = message[i];
    LINK_STATE->outgoingWriteIndex++;
    LINK_STATE->outgoingWriteIndex &= OUTGOING_MESSAGE_COUNT - 1;
}

/*
 * Takes the next incoming message (20 bytes) into message and returns the sender's number, or -1
 * if there is none; messages out of sequence are dropped and the expected number is sent back.
 */
s16 ReceiveLinkMessage(u8 *message)
{
    struct LinkMessage *entry;
    u8 i;
    u8 sender;

retry:
    entry = &LINK_STATE->incomingMessages[LINK_STATE->incomingReadIndex];
    if (entry->type != PACKET_MESSAGE || entry->sender == LINK_STATE->localPlayer)
        return -1;
    if (entry->sequenceNumber != LINK_STATE->expectedSequenceNumbers[entry->sender])
    {
        gLinkControlPacket.type = PACKET_ACKNOWLEDGE;
        gLinkControlPacket.sender = LINK_STATE->localPlayer;
        gLinkControlPacket.value = LINK_STATE->expectedSequenceNumbers[entry->sender];
        QueueLinkPacket((u16 *)&gLinkControlPacket, sizeof(gLinkControlPacket));
        entry->type = 0;
        LINK_STATE->incomingReadIndex++;
        LINK_STATE->incomingReadIndex &= INCOMING_MESSAGE_COUNT - 1;
        goto retry;
    }
    for (i = 0; i < SMALL_MESSAGE_DATA_SIZE; i++)
        message[i] = entry->data[i];
    entry->type = 0;
    sender = entry->sender;
    LINK_STATE->expectedSequenceNumbers[sender]++;
    LINK_STATE->incomingReadIndex++;
    LINK_STATE->incomingReadIndex &= INCOMING_MESSAGE_COUNT - 1;
    return sender;
}

/*
 * Takes the next incoming message (128 bytes) into message and returns the sender's number, or -1
 * if there is none; messages out of sequence are dropped and the expected number is sent back.
 */
s16 ReceiveLargeLinkMessage(u8 *message)
{
    struct LinkMessage *entry;
    u8 i;
    u8 sender;

retry:
    entry = &LINK_STATE->incomingMessages[LINK_STATE->incomingReadIndex];
    if (entry->type != PACKET_MESSAGE || entry->sender == LINK_STATE->localPlayer)
        return -1;
    if (entry->sequenceNumber != LINK_STATE->expectedSequenceNumbers[entry->sender])
    {
        gLinkControlPacket.type = PACKET_ACKNOWLEDGE;
        gLinkControlPacket.sender = LINK_STATE->localPlayer;
        gLinkControlPacket.value = LINK_STATE->expectedSequenceNumbers[entry->sender];
        QueueLinkPacket((u16 *)&gLinkControlPacket, sizeof(gLinkControlPacket));
        entry->type = 0;
        LINK_STATE->incomingReadIndex++;
        LINK_STATE->incomingReadIndex &= INCOMING_MESSAGE_COUNT - 1;
        goto retry;
    }
    for (i = 0; i < LINK_MESSAGE_DATA_SIZE; i++)
        message[i] = entry->data[i];
    entry->type = 0;
    sender = entry->sender;
    LINK_STATE->expectedSequenceNumbers[sender]++;
    LINK_STATE->incomingReadIndex++;
    LINK_STATE->incomingReadIndex &= INCOMING_MESSAGE_COUNT - 1;
    return sender;
}

/*
 * Shows the time-out counters of the four link players and the key mismatch counter as numbers on
 * the link error screen, probably for debugging.
 */
void DrawLinkErrorCounters(void)
{
    s8 i;

    for (i = 0; i < LINK_PLAYER_COUNT; i++)
        ((void (*)(s16, u16, u32))DrawNumberSecondFont)(20 * 8, (10 + i) * 8, gLinkState->timeoutCounters[i]);
    DrawNumberSecondFont(20 * 8, 15 * 8, gLinkState->keyMismatchCount);
}
