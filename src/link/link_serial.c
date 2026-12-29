/*
 * Link cable serial driver: opens the serial port, performs the first contact handshake between
 * consoles, selects the transfer delay, and handles the serial and timer 3 interrupts that
 * exchange packets and keys between linked players.
 */

#include "system.h"
#include "link.h"

extern volatile u16 gLastSerialControl;
extern s32 gLinkHandshakeStep;

/* Volatile views of the link state and key sync, as used by the serial interrupt. */
typedef volatile struct LinkState VolatileLinkState;
typedef volatile struct LinkKeySync VolatileLinkKeySync;

/* Value of gSerialPlayerNumber while this console has no player number yet. */
#define LINK_PLAYER_NONE 0xF0

/* Words exchanged on the link when a player has nothing to send. */
#define LINK_WORD_EMPTY        0xFFFF /* received word: the player sent nothing */
#define LINK_WORD_IDLE         0x7FFF /* sent word: nothing to send yet */
#define LINK_WORD_NO_KEYS      0x5FFF /* key word: the player holds no keys */
#define LINK_WORD_WAITING_KEYS 0x5678 /* key word: waiting for the other consoles */

/* Bits of the serial control register used to run a multiplayer transfer. */
#define SIOCNT_START        0x0080 /* start the transfer */
#define SIOCNT_MULTI        0x2000 /* multiplayer mode */
#define SIOCNT_IRQ          0x4000 /* interrupt when the transfer ends */
#define SIOCNT_PLAYER_MASK  0x0030 /* player number, in bits 4-5 */
#define LINK_TRANSFER       (SIOCNT_MULTI | SIOCNT_IRQ)
#define LINK_TRANSFER_START (LINK_TRANSFER | SIOCNT_START)

/* Bits of gSerialFlags set once the consoles are connected. */
#define LINK_FLAGS_CONNECTED 0xC000

/* Masks of the circular queue indexes. */
#define SEND_QUEUE_MASK    0x1FF
#define RECEIVE_QUEUE_MASK 0x3FF
#define KEY_QUEUE_MASK     0x3F

/* Interrupt flags given to SetEnabledInterrupts for the serial and timer 3 handlers. */
#define LINK_INTERRUPTS 0x100C0

/* Timer 3 control: enable it, interrupt on overflow, tick every 1024 cycles. */
#define LINK_TIMER_CONTROL 0xC3

/*
 * Opens the serial port for link play with the given settings and installs the serial and timer 3
 * interrupt handlers.
 */
void InitSerialPort(struct LinkSettings *settings)
{
    gSerialTransferDone = 0;
    gActiveLinkSettings = settings;
    gLinkTransferDelayIndex = 0;
    gLinkReceiveState = 0;
    gSerialControlBase = 3 & settings->transferSpeed;
    gSerialFlags = settings->flags;
    if (settings->unk06 == 0)
    {
        settings->unk06 = 0xA;
    }
    REG_RCNT = 0;
    REG_SIOCNT = gSerialControlBase | SIOCNT_MULTI;
    *(s16 *)0x0400010E = 0;
    SetInterruptHandler_Interrupt(7, (u8 *)&HandleSerialInterrupt + 1);
    SetInterruptHandler_Interrupt(6, (u8 *)&HandleLinkTimerInterrupt + 1);
    SetEnabledInterrupts(2, LINK_INTERRUPTS);
    gSerialPlayerNumber = LINK_PLAYER_NONE;
}

/*
 * Sets the first contact between linked consoles back to its first step and clears the transfer
 * flags.
 */
void ResetLinkHandshake(void)
{
    gLinkReceiveState = 0;
    gSerialFlags &= ~3;
    gLinkTransferStarted = 0;
    gLinkHandshakeStep = 0;
}

/*
 * Advances the first contact between linked consoles; returns -1 while waiting, then the player
 * number given by the serial port.
 */
s32 UpdateLinkHandshake(void)
{
    s32 serialControl;

    switch (gLinkHandshakeStep)
    {
    case 0:
        REG_RCNT = gLinkHandshakeStep;
        REG_SIOMLT_SEND = ~gActiveLinkSettings->handshakeWord;
        REG_SIOCNT = gSerialControlBase | LINK_TRANSFER;
        serialControl = REG_SIOCNT;
        if (8 & serialControl)
        {
            *(volatile s32 *)&gSerialPlayerNumber = serialControl & 4;
            if (*(volatile s32 *)&gSerialPlayerNumber != 0)
            {
                *(volatile s32 *)&gSerialPlayerNumber = LINK_PLAYER_NONE;
            }
            gSerialTransferDone = gLinkHandshakeStep;
            gLinkHandshakeStep = 1;
        }
        return -1;
    case 1:
        serialControl = REG_SIOCNT;
        if (gSerialTransferDone != 0 && !(0x40 & serialControl))
        {
            *(volatile s32 *)&gSerialPlayerNumber = (serialControl & SIOCNT_PLAYER_MASK) / 16;
            *(volatile s32 *)&gSerialFlags &= ~3;
            *(volatile s32 *)&gSerialFlags |= 2;
            if ((*(volatile s32 *)&gSerialFlags & LINK_FLAGS_CONNECTED) == LINK_FLAGS_CONNECTED)
            {
                gLinkReceiveState = 2;
            }
            gLinkHandshakeStep = 2;
            return *(volatile s32 *)&gSerialPlayerNumber;
        }
        REG_SIOMLT_SEND = ~gActiveLinkSettings->handshakeWord;
        if (*(volatile s32 *)&gSerialPlayerNumber != 0)
        {
            REG_SIOCNT = gSerialControlBase | LINK_TRANSFER;
        }
        else
        {
            REG_SIOCNT = gSerialControlBase | LINK_TRANSFER_START;
        }
        return -1;
    default:
        return *(volatile s32 *)&gSerialPlayerNumber;
    }
}

/*
 * Moves to the next entry in the table of transfer delays, going back to the first at the end of
 * the table.
 */
void SelectNextLinkTransferDelay(void)
{
    s32 nextDelay;

    *(volatile s32 *)&gLinkTransferDelayIndex += 1;
    nextDelay = gLinkTransferDelays[*(volatile s32 *)&gLinkTransferDelayIndex];
    if (nextDelay == 0)
    {
        *(volatile s32 *)&gLinkTransferDelayIndex = nextDelay;
    }
}

/*
 * Takes the four words received from the players and selects the next transfer delay when one of
 * them is idle (0x7FFF) or when the first player's word holds no keys (0x5FFF).
 */
void ChangeLinkDelayOnEmptyWords(u16 firstWord, u16 secondWord, u16 thirdWord, u16 fourthWord)
{
    s32 count;

    count = 0;
    if (firstWord == LINK_WORD_IDLE || firstWord == LINK_WORD_NO_KEYS)
        count++;
    if (secondWord == LINK_WORD_IDLE || firstWord == LINK_WORD_NO_KEYS)
        count++;
    if (thirdWord == LINK_WORD_IDLE || firstWord == LINK_WORD_NO_KEYS)
        count++;
    if (fourthWord == LINK_WORD_IDLE || firstWord == LINK_WORD_NO_KEYS)
        count++;
    if (count > 0)
        SelectNextLinkTransferDelay();
}

/*
 * Starts timer 3 so that it interrupts after the given number of 1024-cycle ticks; the interrupt
 * then starts the next serial transfer.
 */
void StartLinkTransferTimer(s32 ticks)
{
    volatile s16 *timer = (volatile s16 *)0x0400010C;

    timer[0] = (s16)(0 - ticks);
    timer++; /* needed to match */
    timer[0] = LINK_TIMER_CONTROL;
}

/* Timer 3 interrupt handler: stops the timer and starts a serial transfer if the link is ready. */
void HandleLinkTimerInterrupt(void)
{
    *(s16 *)0x0400010E = 0;
    if ((gLinkReceiveState != 0) || ((gSerialFlags & 3) == 2))
    {
        REG_SIOCNT = gSerialControlBase | LINK_TRANSFER_START;
    }
}

/*
 * Serial interrupt handler: reads the words of the four players, updates who is connected, stores
 * the words in the receive queue and sends the next packet word or key word depending on the link
 * mode.
 */
void HandleSerialInterrupt(void)
{
    u16 receivedWords[4];
    u16 sendWord;
    u16 notReadyCount;
    int player;
    volatile s32 *receiveRegs;
    s32 secondWord;
    s32 firstWord;

    notReadyCount = 0;
    gSerialTransferDone = 1;
    ((VolatileLinkState *)gLinkState)->updatesSinceInterrupt = 0;
    gInSerialInterrupt = 1;
    *(volatile u16 *)0x0400010E = 0;
    ((VolatileLinkState *)gLinkState)->serialStatus = gLastSerialControl = REG_SIOCNT;
    if (((VolatileLinkState *)gLinkState)->step != 6)
    {
        ((VolatileLinkState *)gLinkState)->localPlayer =
            (s8)((((VolatileLinkState *)gLinkState)->serialStatus >> 4) & 3);
    }

    receiveRegs = (volatile s32 *)0x04000120;
    secondWord = receiveRegs[1];
    firstWord = receiveRegs[0];
    ((s32 *)receivedWords)[0] = firstWord;
    ((s32 *)receivedWords)[1] = secondWord;

    REG_SIOCNT = (u16)(gSerialControlBase | LINK_TRANSFER);
    REG_SIOMLT_SEND = LINK_WORD_IDLE;

    if (gLinkReceiveState != 0)
    {
        gLinkReceiveState = 2;
        ((VolatileLinkState *)gLinkState)->detectedMask =
            (u8)(1 << ((VolatileLinkState *)gLinkState)->localPlayer);

        for (player = 0; player <= 3; player++)
        {
            if (receivedWords[player] != LINK_WORD_EMPTY)
            {
                if (((VolatileLinkState *)gLinkState)->playerStatus[player] == 0)
                    ((VolatileLinkState *)gLinkState)->playerStatus[player] = 1;
                ((VolatileLinkState *)gLinkState)->detectedMask |= (u8)(1 << player);
            }
            if (IsLinkPlayerConnected((s8)player) == 1)
            {
                if (((VolatileLinkState *)gLinkState)->lastReceivedWords[player] == LINK_WORD_EMPTY)
                {
                    ((VolatileLinkState *)gLinkState)->timeoutCounters[player] =
                        ((VolatileLinkState *)gLinkState)->timeoutCounters[player] + 1;
                }
                else
                {
                    ((VolatileLinkState *)gLinkState)->timeoutCounters[player] = 0;
                }
            }
            ((VolatileLinkState *)gLinkState)->lastReceivedWords[player] = receivedWords[player];
            gLinkReceiveQueue[gLinkReceiveWritePos[player]][player] = receivedWords[player];
            gLinkReceiveWritePos[player] += 1;
            gLinkReceiveWritePos[player] &= RECEIVE_QUEUE_MASK;
        }

        if (((VolatileLinkState *)gLinkState)->step > 4)
        {
            switch (((VolatileLinkState *)gLinkState)->mode)
            {
            case 1:
                if (*(volatile u16 *)&gLinkSendWritePos != *(volatile u16 *)&gLinkSendReadPos)
                {
                    sendWord = gLinkSendQueue[*(volatile u16 *)&gLinkSendReadPos];
                    *(volatile u16 *)&gLinkSendReadPos += 1;
                    *(volatile u16 *)&gLinkSendReadPos &= SEND_QUEUE_MASK;
                    SendLinkWord(&sendWord, 1);
                }
                if ((gSerialFlags & LINK_FLAGS_CONNECTED) == LINK_FLAGS_CONNECTED && gSerialPlayerNumber == 0
                    && gActiveLinkSettings->transferDelay != 0)
                {
                    StartLinkTransferTimer(gActiveLinkSettings->transferDelay);
                }
                break;
            case 2:
                if (((VolatileLinkState *)gLinkState)->localPlayer != 0)
                {
                    SendLinkWord((u16 *)&((VolatileLinkKeySync *)gLinkKeySync)->outgoingKeys, 1);
                    ((VolatileLinkKeySync *)gLinkKeySync)->outgoingKeys = LINK_WORD_NO_KEYS;
                }
                for (player = 0; player <= 3; player++)
                {
                    ((VolatileLinkKeySync *)gLinkKeySync)
                        ->receivedKeys[((VolatileLinkKeySync *)gLinkKeySync)->writeIndex][player] =
                        receivedWords[player];
                }
                ((VolatileLinkKeySync *)gLinkKeySync)->writeIndex += 1;
                ((VolatileLinkKeySync *)gLinkKeySync)->writeIndex &= KEY_QUEUE_MASK;
                break;
            case 3:
                if (((VolatileLinkState *)gLinkState)->localPlayer != 0)
                {
                    SendLinkWord((u16 *)&((VolatileLinkKeySync *)gLinkKeySync)->outgoingKeys, 1);
                    ((VolatileLinkKeySync *)gLinkKeySync)->outgoingKeys = LINK_WORD_NO_KEYS;
                }
                for (player = 0; player <= 3; player++)
                {
                    if (IsLinkPlayerConnected((s8)player) != 0
                        && receivedWords[player] != LINK_WORD_WAITING_KEYS)
                        notReadyCount += 1;
                }
                if (notReadyCount == 0)
                    ((VolatileLinkKeySync *)gLinkKeySync)->allPlayersReady = 1;
                break;
            }
        }
    }

    gInSerialInterrupt = 0;
}
