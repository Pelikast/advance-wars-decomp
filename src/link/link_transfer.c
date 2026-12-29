/*
 * Link cable data transfer: sending and receiving a data block in 128-byte packets,
 * and starting the link screens (multi-pak, map trade, single-pak).
 */

#include "system.h"
#include "battle.h"
#include "link.h"
#include "title.h"

#define LINK_PACKET_SIZE       0x80
#define LINK_PACKET_SHIFT      7 /* log2 of LINK_PACKET_SIZE */
#define LINK_PACKET_MASK       0x7F
#define MAX_LINK_TRANSFER_SIZE 0x7FFF80
#define PERCENT_DONE_SCALE     100

/* Word indices in the link state accessed through a volatile halfword pointer. */
enum
{
    LINK_STATE_NEXT_SEQUENCE = 0x10,
    LINK_STATE_TRANSFER_SEQUENCE = 0x11,
    LINK_STATE_EXPECTED_SEQUENCE_0 = 0x12,
    LINK_STATE_EXPECTED_SEQUENCE_1 = 0x13,
    LINK_STATE_EXPECTED_SEQUENCE_2 = 0x14,
    LINK_STATE_EXPECTED_SEQUENCE_3 = 0x15,
};

/* View of the link state bytes and halfword touched by the data transfer. */
struct LinkStateTransferView
{
    u8 filler1C[0x1D];
    vu8 resendTimer;
    u8 filler1E[4];
    vu16 currentSequenceNumber;
};

/* View of the link message header, written and read byte by byte. */
struct LinkTransferHeaderView
{
    vu8 dataType;
    vu8 packetCountHigh;
    vu8 packetCountLow;
    vu8 lastPacketSize;
};

extern const u8 gLinkDataSendTask[];
extern const u8 gLinkDataReceiveTask[];
extern const u8 gMultiPakLinkTask[];
extern const u8 gMapTradeTask[];
extern const u8 gSinglePakLinkTask[];

/*
 * Sends the low 16 bits of the frame counter over the link cable; used as a step of several link
 * task scripts.
 */
void SendLinkFrameCounter(void)
{
    SendLinkWord((u16 *)&gFrameCounter, -1);
}

/*
 * First step of sending a data block: empties the link buffers and queues a message with the data
 * type, the number of 128-byte packets and the size of the last partial packet.
 */
void SendLinkTransferHeader(void)
{
    vu16 *state = (vu16 *)gLinkState;
    u16 sequence;
    u16 previousExpectedSequence;
    u16 previousTransferSequence;
    struct Task *task;
    struct LinkTransferHeaderView *header;

    gLinkMessageAwaitingAck = 0;

    sequence = state[LINK_STATE_NEXT_SEQUENCE];
    state[LINK_STATE_NEXT_SEQUENCE] = 0;
    sequence = state[LINK_STATE_NEXT_SEQUENCE];
    previousTransferSequence = state[LINK_STATE_TRANSFER_SEQUENCE];
    state[LINK_STATE_TRANSFER_SEQUENCE] = sequence;

    sequence = state[LINK_STATE_EXPECTED_SEQUENCE_3];
    state[LINK_STATE_EXPECTED_SEQUENCE_3] = 0;
    sequence = state[LINK_STATE_EXPECTED_SEQUENCE_3];
    previousExpectedSequence = state[LINK_STATE_EXPECTED_SEQUENCE_2];
    state[LINK_STATE_EXPECTED_SEQUENCE_2] = sequence;

    sequence = state[LINK_STATE_EXPECTED_SEQUENCE_2];
    previousExpectedSequence = state[LINK_STATE_EXPECTED_SEQUENCE_1];
    state[LINK_STATE_EXPECTED_SEQUENCE_1] = sequence;

    sequence = state[LINK_STATE_EXPECTED_SEQUENCE_1];
    previousExpectedSequence = state[LINK_STATE_EXPECTED_SEQUENCE_0];
    state[LINK_STATE_EXPECTED_SEQUENCE_0] = sequence;

    ((s32 (*)(void *, u16, u16, u16))ResetLinkBuffers)((void *)state, sequence, previousExpectedSequence,
                                                       previousTransferSequence);

    task = &gTasks[gCurrentTask];
    header = (struct LinkTransferHeaderView *)&gLinkMessageBuffer;
    header->dataType = task->work.linkData.dataType;
    header->packetCountHigh = task->work.linkData.packetCount >> 8;
    header->packetCountLow = task->work.linkData.packetCount;
    header->lastPacketSize = task->work.linkData.lastPacketSize;

    QueueLinkMessage((u8 *)&gLinkMessageBuffer);
    gLinkMessageAwaitingAck = 1;
}

/*
 * Task update that sends the data block in 128-byte packets, moving on after each acknowledgement,
 * updating the percentage done and calling the optional progress function.
 */
void SendLinkTransferPackets(void)
{
    struct Task *task = &gTasks[gCurrentTask];
    s32 (*progressCallback)(void *);
    s32 awaitingAck;
    u16 currentPacket;
    s32 percent;

    progressCallback = task->work.linkData.progressCallback;
    if (progressCallback != NULL)
        progressCallback(task);

    awaitingAck = *(volatile u8 *)&gLinkMessageAwaitingAck;
    if (awaitingAck == 0)
    {
        currentPacket = task->work.linkData.currentPacket;
        if (currentPacket != gLinkState->currentSequenceNumber - 1)
        {
            task->work.linkData.data += LINK_PACKET_SIZE;
            percent = (s32)(currentPacket * PERCENT_DONE_SCALE) / (s32)task->work.linkData.packetCount;
            task->work.linkData.progressPercent = (s8)percent;
            task->work.linkData.currentPacket = task->work.linkData.currentPacket + 1;
        }
        QueueLargeLinkMessage(task->work.linkData.data);
        ((struct LinkStateTransferView *)gLinkState)->resendTimer = awaitingAck;
        if ((u32)task->work.linkData.currentPacket >= (u32)task->work.linkData.packetCount)
        {
            ClearTaskUpdateFunction((u8)gCurrentTask);
        }
    }
}

/*
 * First step of receiving a data block: clears the acknowledgement flag, some link state counters
 * and all link buffers.
 */
void ResetLinkForTransferReceive(void)
{
    vu16 *state = (vu16 *)gLinkState;
    u16 sequence;
    u16 previousExpectedSequence;
    u16 previousTransferSequence;

    gLinkMessageAwaitingAck = 0;

    sequence = state[LINK_STATE_NEXT_SEQUENCE];
    state[LINK_STATE_NEXT_SEQUENCE] = 0;
    sequence = state[LINK_STATE_NEXT_SEQUENCE];
    previousTransferSequence = state[LINK_STATE_TRANSFER_SEQUENCE];
    state[LINK_STATE_TRANSFER_SEQUENCE] = sequence;

    sequence = state[LINK_STATE_EXPECTED_SEQUENCE_3];
    state[LINK_STATE_EXPECTED_SEQUENCE_3] = 0;
    sequence = state[LINK_STATE_EXPECTED_SEQUENCE_3];
    previousExpectedSequence = state[LINK_STATE_EXPECTED_SEQUENCE_2];
    state[LINK_STATE_EXPECTED_SEQUENCE_2] = sequence;

    sequence = state[LINK_STATE_EXPECTED_SEQUENCE_2];
    previousExpectedSequence = state[LINK_STATE_EXPECTED_SEQUENCE_1];
    state[LINK_STATE_EXPECTED_SEQUENCE_1] = sequence;

    sequence = state[LINK_STATE_EXPECTED_SEQUENCE_1];
    previousExpectedSequence = state[LINK_STATE_EXPECTED_SEQUENCE_0];
    state[LINK_STATE_EXPECTED_SEQUENCE_0] = sequence;

    ((s32 (*)(void *, u16, u16, u16))ResetLinkBuffers)((void *)state, sequence, previousExpectedSequence,
                                                       previousTransferSequence);
}

/*
 * Waits for the header message and stores the data type, packet count and last packet size in the
 * task; returns 1 while still waiting, 0 once received.
 */
s32 ReceiveLinkTransferHeader(void)
{
    struct Task *task = &gTasks[gCurrentTask];

    if (ReceiveLinkMessage((u8 *)&gLinkMessageBuffer) != -1)
    {
        task->work.linkData.dataType = *(volatile u8 *)&gLinkMessageBuffer.content.transferHeader.dataType;
        task->work.linkData.packetCount =
            (*(volatile u8 *)&gLinkMessageBuffer.content.transferHeader.packetCountHigh << 8)
            | *(volatile u8 *)&gLinkMessageBuffer.content.transferHeader.packetCountLow;
        task->work.linkData.lastPacketSize =
            *(volatile u8 *)&gLinkMessageBuffer.content.transferHeader.lastPacketSize;
        return 0;
    }
    return 1;
}

/*
 * Task update that receives the data block in 128-byte packets, copies only the needed bytes of
 * the last one, updates the percentage done and calls the optional progress function.
 */
void ReceiveLinkTransferPackets(void)
{
    struct Task *task = &gTasks[gCurrentTask];
    s32 (*progressCallback)(void *);
    s32 i;
    s32 percent;

    if ((s32)task->work.linkData.currentPacket < (s32)(task->work.linkData.packetCount - 1))
    {
        if (ReceiveLargeLinkMessage(task->work.linkData.data) != -1)
        {
            task->work.linkData.data += LINK_PACKET_SIZE;
            percent = (s32)(task->work.linkData.currentPacket * PERCENT_DONE_SCALE)
                      / (s32)task->work.linkData.packetCount;
            task->work.linkData.progressPercent = (s8)percent;
            goto incrementPacket; /* needed to match */
        }
    }
    else if (ReceiveLargeLinkMessage((u8 *)&gLinkMessageBuffer) != -1)
    {
        i = 0;
        while (i < (s32)task->work.linkData.lastPacketSize)
        {
            *task->work.linkData.data = ((u8 *)&gLinkMessageBuffer)[i];
            task->work.linkData.data++;
            i++;
        }
        percent = (s32)(task->work.linkData.currentPacket * PERCENT_DONE_SCALE)
                  / (s32)task->work.linkData.packetCount;
        task->work.linkData.progressPercent = (s8)percent;
incrementPacket:
        task->work.linkData.currentPacket = (u16)(task->work.linkData.currentPacket + 1);
    }
    progressCallback = task->work.linkData.progressCallback;
    if (progressCallback != NULL)
        progressCallback(task);
    if ((u32)task->work.linkData.currentPacket >= (u32)task->work.linkData.packetCount)
    {
        ClearTaskUpdateFunction((u8)gCurrentTask);
    }
}

/*
 * Starts the task that sends size bytes from source over the link, with the given progress
 * function and data type; returns -1 if the size is too large, otherwise 0.
 */
s32 StartLinkDataSend(u8 *source, u32 size, s32 progressCallback, u8 dataType)
{
    u16 packetCount;
    s32 lastPacketSize;
    struct Task *task;

    if (size > MAX_LINK_TRANSFER_SIZE)
        return -1;
    packetCount = (size >> LINK_PACKET_SHIFT) + 1;
    do
    {
        lastPacketSize = LINK_PACKET_MASK & size; /* needed to match */
    } while (0);
    if (lastPacketSize != 0)
        packetCount++;
    task = CreateTask(gLinkDataSendTask, 0);
    task->work.linkData.data = source;
    task->work.linkData.dataType = dataType;
    task->work.linkData.progressCallback = (s32 (*)(void *))progressCallback;
    task->work.linkData.packetCount = packetCount;
    task->work.linkData.lastPacketSize = lastPacketSize;
    task->work.linkData.progressPercent = 0;
    task->work.linkData.currentPacket = 0;
    return 0;
}

/*
 * Starts the task that receives a data block over the link into destination, with the given
 * progress function.
 */
void StartLinkDataReceive(u8 *destination, s32 progressCallback)
{
    struct Task *task;

    task = CreateTask(gLinkDataReceiveTask, 0);
    task->work.linkData.progressCallback = (s32 (*)(void *))progressCallback;
    task->work.linkData.data = destination;
    task->work.linkData.currentPacket = task->work.linkData.progressPercent = 0;
}

/* Starts the task script of the multi-pak link screen, whose first step is InitMultiPakLinkScreen. */
void StartMultiPakLinkScreen(void)
{
    CreateTask(gMultiPakLinkTask, 0);
}

/* Returns 1 while the multi-pak link screen task exists, otherwise 0. */
u32 IsMultiPakLinkScreenActive(void)
{
    s32 taskNumber;

    taskNumber = ~FindTaskByScript((s32)&gMultiPakLinkTask);
    return (u32)((0 - taskNumber) | taskNumber) >> 31;
}

/* Starts the task script of the map trade screen, whose first step is InitMapTradeScreen. */
void StartMapTradeScreen(void)
{
    CreateTask(gMapTradeTask, 0);
}

/* Returns 1 while the map trade screen task exists, otherwise 0. */
u32 IsMapTradeScreenActive(void)
{
    s32 taskNumber;

    taskNumber = ~FindTaskByScript((s32)&gMapTradeTask);
    return (u32)((0 - taskNumber) | taskNumber) >> 31;
}

/* Starts the task script of the single-pak link screen. */
void StartSinglePakLinkScreen(void)
{
    CreateTask(gSinglePakLinkTask, 0);
}

/* Returns 1 while the single-pak link screen task exists, otherwise 0. */
u32 IsSinglePakLinkScreenActive(void)
{
    s32 taskNumber;

    taskNumber = ~FindTaskByScript((s32)&gSinglePakLinkTask);
    return (u32)((0 - taskNumber) | taskNumber) >> 31;
}

/*
 * Starts the multi-pak link screen task again, for example after the player count choice is
 * cancelled; same code as StartMultiPakLinkScreen.
 */
void ReopenMultiPakLinkScreen(void)
{
    CreateTask(gMultiPakLinkTask, 0);
}
