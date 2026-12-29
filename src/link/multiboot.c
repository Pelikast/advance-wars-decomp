/*
 * Multiboot transfer: sends a program to other consoles over the link port, with client
 * detection, header transfer, program transfer and final handshake.
 */

#include "link.h"
#include "lib.h"

/* serial port in multiplayer mode */
#define SIO_RECEIVED(slot) (*(vu16 *)(0x04000120 + (slot) * 2))

#define SIO_READY 0x0008

#define SIO_STATUS_MASK 0x00FC /* status bits checked before a step */

#define SIO_READY_MASK 0x008C /* status bits checked before sending */

#define SIO_IDLE 0x2003 /* multiplayer mode, 9600 baud, no transfer */

#define SIO_STARTED 0x2083 /* multiplayer mode, 9600 baud, transfer started */

#define SIO_NO_CLIENT 0xFFFF

/* first byte of the messages exchanged with the consoles */
#define MSG_CLIENTS_CHOSEN 0x61

#define MSG_CLIENT_LIST 0x62

#define MSG_PALETTE 0x63

#define MSG_HANDSHAKE 0x64

#define MSG_CLIENT 0x72

#define MSG_CLIENT_READY 0x73

#define MESSAGE(type, value) (((type) << 8) | (value))

#define MESSAGE_TYPE(message) ((message) >> 8)

#define MESSAGE_VALUE(message) ((message) & 0xFF)

/* number of header words still to come at a step: 0x60 at step 4, 0 at STEP_HEADER_DONE */
#define HEADER_WORDS_LEFT(step) (0x62 - ((step) >> 1))

/* steps: 4 to 0xC2 send the 0xC0 bytes of the header, two at a time */
#define STEP_DETECT 0

#define STEP_CHOOSE 1

#define STEP_CONFIRM 2

#define STEP_HEADER_DONE 0xC4

#define STEP_PALETTE 0xD0

#define STEP_TRANSFER 0xD1

#define STEP_HANDSHAKE 0xE0

#define STEP_HANDSHAKE_SEND_FINAL 0xE7

#define STEP_HANDSHAKE_CHECK_FINAL 0xE8

#define STEP_COMPLETE 0xE9

#define CLIENT_MASK 0x000E /* bits 1, 2 and 3 are the three consoles */

#define PROBE_DELAY 15

#define TRANSFER_RETRY_DELAY 30

#define TRANSFER_TIMEOUT 400 /* frames given to the handshake */

#define HANDSHAKE_BYTE_BASE 0x11

#define HANDSHAKE_COUNTER 0x100000

#define SERVER_TYPE_WAIT 1 /* waits for each send to finish before the next step */

/* error codes returned by UpdateMultiBoot and UpdateMultiBootHandshake */
#define MULTIBOOT_ERROR_NO_CLIENT 0x50

#define MULTIBOOT_ERROR_CLIENT 0x60

#define MULTIBOOT_ERROR_TRANSFER 0x70

#define MULTIBOOT_ERROR_HANDSHAKE 0x71

/* size of the program, rounded up to 16 bytes */
#define MIN_PROGRAM_SIZE 0x100

#define MAX_PROGRAM_SIZE 0x40000

/* palette setting of the logo shown by the clients during the transfer */
#define PALETTE_NO_ANIMATION 0x38

#define PALETTE_SETTING_MASK 0x3F

#define PALETTE_FIXED_BITS 0x81 /* bits always set in the value sent */

extern u16 gMultiBootClientReplies[3];

/* Part of the multiboot state read by the BIOS transfer: the data to send after the header. */
struct MultiBootDataRange
{
    u8 *start;
    u8 *end;
};

/* Cartridge header of the program; its game code ends the final handshake. */
struct MultiBootProgramHeader
{
    u8 filler00[0xAC];
    u8 gameCode[4];
};

#define GAME_CODE(state) (((struct MultiBootProgramHeader *)(state)->program)->gameCode)

/*
 * Forgets the clients, restarts the waiting counter before detection and puts the link port in
 * multiplayer mode.
 */
void ResetMultiBootState(struct MultiBootState *state)
{
    state->readyClients = 0;
    state->state = STEP_DETECT;
    state->respondingClients = 0;
    state->probeDelay = PROBE_DELAY;
    state->isSending = FALSE;
    state->timeoutFrames = 0;
    REG_RCNT = 0;
    REG_SIOCNT = SIO_IDLE;
    REG_SIOMLT_SEND = 0;
}

/*
 * Runs one step of sending a program to other consoles: detects clients, sends the header and
 * palette data, transfers the program and does the final handshake; returns 0 or an error code.
 */
s32 UpdateMultiBoot(struct MultiBootState *sender)
{
    int slot;
    int reply;
    int clientMask;
    int error;

    if (IsMultiBootComplete(sender))
        return 0;
    if (sender->probeDelay > PROBE_DELAY)
    {
        sender->probeDelay--;
        return 0;
    }

nextStep:
    if (sender->isSending)
    {
        sender->isSending = FALSE;
        error = REG_SIOCNT & SIO_STATUS_MASK;
        if (error != SIO_READY)
        {
            ResetMultiBootState(sender);
            return error ^ SIO_READY;
        }
    }

    if (sender->state >= STEP_HANDSHAKE)
    {
        error = UpdateMultiBootHandshake(sender);
        if (error != 0)
            return error;
        if (sender->serverType == SERVER_TYPE_WAIT && sender->state > STEP_HANDSHAKE + 1
            && !IsMultiBootComplete(sender))
        {
            WaitMultiBootSendDone();
            goto nextStep;
        }
        if (!IsMultiBootComplete(sender))
        {
            if (sender->timeoutFrames == 0)
            {
                ResetMultiBootState(sender);
                return MULTIBOOT_ERROR_HANDSHAKE;
            }
            sender->timeoutFrames--;
        }
        return 0;
    }

    switch (sender->state)
    {
    case STEP_DETECT:
        /* one bit per console that answers */
        clientMask = CLIENT_MASK;
        for (slot = 3; slot != 0; slot--)
        {
            if (SIO_RECEIVED(slot) != SIO_NO_CLIENT)
            {
                break; /* the braces matter to the compiler */
            }
            clientMask >>= 1;
        }
        clientMask &= CLIENT_MASK;
        sender->respondingClients = clientMask;
        for (slot = 3; slot != 0; slot--)
        {
            reply = SIO_RECEIVED(slot);
            if ((sender->readyClients & (1 << slot)) && reply != MESSAGE(MSG_CLIENT, 1 << slot))
            {
                clientMask = 0;
                break;
            }
        }
        sender->readyClients &= clientMask;
        if (clientMask == 0)
            sender->probeDelay = PROBE_DELAY;
        if (sender->probeDelay != 0)
        {
            sender->probeDelay--;
        }
        else if (sender->respondingClients != sender->readyClients)
        {
            StartMultiBootProbe(sender);
            goto chooseClients;
        }
sendClientList:
        return SendMultiBootData(sender, MESSAGE(MSG_CLIENT_LIST, sender->readyClients));

chooseClients:
    case STEP_CHOOSE:
        sender->candidateClients = 0;
        for (slot = 3; slot != 0; slot--)
        {
            reply = SIO_RECEIVED(slot);
            if (MESSAGE_TYPE(reply) == MSG_CLIENT)
            {
                gMultiBootClientReplies[slot - 1] = reply;
                reply = MESSAGE_VALUE(reply);
                if (reply == 1 << slot)
                    sender->candidateClients |= reply;
            }
        }
        if (sender->respondingClients != sender->candidateClients)
            goto sendClientList;
        sender->state = STEP_CONFIRM;
        return SendMultiBootData(sender, MESSAGE(MSG_CLIENTS_CHOSEN, sender->candidateClients));

    case STEP_CONFIRM:
        for (slot = 3; slot != 0; slot--)
        {
            if (sender->candidateClients & (1 << slot))
            {
                reply = SIO_RECEIVED(slot);
                if (reply != gMultiBootClientReplies[slot - 1])
                    sender->candidateClients ^= 1 << slot;
            }
        }
        goto sendHeader;

    case STEP_PALETTE:
        clientMask = 1; /* needed to match: becomes 0 if a client is not ready */
        for (slot = 3; slot != 0; slot--)
        {
            reply = SIO_RECEIVED(slot);
            sender->clientData[slot - 1] = reply;
            if (sender->candidateClients & (1 << slot))
            {
                if (MESSAGE_TYPE(reply) != MSG_CLIENT && MESSAGE_TYPE(reply) != MSG_CLIENT_READY)
                {
                    ResetMultiBootState(sender);
                    return MULTIBOOT_ERROR_CLIENT;
                }
                if (reply == gMultiBootClientReplies[slot - 1])
                    clientMask = 0;
            }
        }
        if (clientMask == 0)
            return SendMultiBootData(sender, MESSAGE(MSG_PALETTE, sender->paletteData));

        sender->state = STEP_TRANSFER;
        /* here the variable is the sum of the clients' bytes, also needed to match */
        clientMask = HANDSHAKE_BYTE_BASE;
        for (slot = 3; slot != 0; slot--)
            clientMask += sender->clientData[slot - 1];
        sender->handshakeData = clientMask;
        return SendMultiBootData(sender, MESSAGE(MSG_HANDSHAKE, MESSAGE_VALUE(clientMask)));

    case STEP_TRANSFER:
        for (slot = 3; slot != 0; slot--)
        {
            reply = SIO_RECEIVED(slot);
            if ((sender->candidateClients & (1 << slot)) && MESSAGE_TYPE(reply) != MSG_CLIENT_READY)
            {
                ResetMultiBootState(sender);
                return MULTIBOOT_ERROR_CLIENT;
            }
        }
        error = MultiBoot(sender);
        if (error == 0)
        {
            sender->state = STEP_HANDSHAKE;
            sender->timeoutFrames = TRANSFER_TIMEOUT;
            return 0;
        }
        ResetMultiBootState(sender);
        sender->probeDelay = TRANSFER_RETRY_DELAY;
        return MULTIBOOT_ERROR_TRANSFER;

    default:
        /* each client answers with the number of header words still to come */
        for (slot = 3; slot != 0; slot--)
        {
            if (sender->candidateClients & (1 << slot))
            {
                reply = SIO_RECEIVED(slot);
                if (MESSAGE_TYPE(reply) != HEADER_WORDS_LEFT(sender->state)
                    || MESSAGE_VALUE(reply) != 1 << slot)
                    sender->candidateClients ^= 1 << slot;
            }
        }
        if (sender->state == STEP_HEADER_DONE)
        {
            sender->readyClients = sender->candidateClients & CLIENT_MASK;
            sender->state = STEP_DETECT;
            goto sendClientList;
        }
sendHeader:
        if (sender->candidateClients == 0)
        {
            ResetMultiBootState(sender);
            return MULTIBOOT_ERROR_NO_CLIENT;
        }
        sender->state += 2;
        if (sender->state == STEP_HEADER_DONE)
            goto sendClientList;
        error = SendMultiBootData(sender, MESSAGE(((u8 *)sender->program)[sender->state - 3],
                                                  ((u8 *)sender->program)[sender->state - 4]));
        if (error != 0)
            return error;
        if (sender->serverType == SERVER_TYPE_WAIT)
        {
            WaitMultiBootSendDone();
            goto nextStep;
        }
        return 0;
    }
}

/*
 * Sends one 16-bit message over the link port in multiplayer mode as the parent; if the port is not
 * ready, resets the multiboot state and returns the error bits.
 */
s32 SendMultiBootData(struct MultiBootState *state, u16 message)
{
    u16 status;

    status = REG_SIOCNT & SIO_READY_MASK;
    if (status != SIO_READY)
    {
        ResetMultiBootState(state);
        return status ^ SIO_READY;
    }
    REG_SIOMLT_SEND = message;
    REG_SIOCNT = SIO_STARTED;
    state->isSending = TRUE;
    return 0;
}

/*
 * If the multiboot state is idle, clears the known clients and moves to the client choice;
 * otherwise resets the multiboot state.
 */
void StartMultiBootProbe(struct MultiBootState *state)
{
    u8 currentState;

    currentState = state->state;
    if (currentState != 0)
    {
        ResetMultiBootState(state);
        return;
    }
    state->probeDelay = currentState;
    state->readyClients = currentState;
    state->state = STEP_CHOOSE;
}

/*
 * Starts sending the program data (0x100 to 0x40000 bytes) to the ready clients. The colour and the
 * animation speed (-4 to 4, 0 = still, negative = backwards) are for the logo that they show.
 */
void StartMultiBootTransfer(struct MultiBootState *state, u8 *data, u32 size, u8 paletteColor,
                            s8 paletteSpeed)
{
    s32 paletteSetting;

    if (state->state != STEP_DETECT || state->readyClients == 0 || state->probeDelay != 0)
    {
        ResetMultiBootState(state);
        return;
    }
    ((struct MultiBootDataRange *)state->filler20)->start = data;
    size = (size + 0xF) & ~0xF;
    if (size < MIN_PROGRAM_SIZE || size > MAX_PROGRAM_SIZE)
    {
        ResetMultiBootState(state);
        return;
    }
    ((struct MultiBootDataRange *)state->filler20)->end = data + size;
    switch (paletteSpeed)
    {
    case -4:
    case -3:
    case -2:
    case -1:
        paletteSetting = (paletteColor << 3) | (3 - paletteSpeed);
        break;
    case 0:
        paletteSetting = paletteColor | PALETTE_NO_ANIMATION;
        break;
    case 1:
    case 2:
    case 3:
    case 4:
        paletteSetting = (paletteColor << 3) | (paletteSpeed - 1);
        break;
    }
    state->paletteData = ((paletteSetting & PALETTE_SETTING_MASK) << 1) | PALETTE_FIXED_BITS;
    state->state = STEP_PALETTE;
}

/* Returns 1 if the multiboot transfer and its handshake are finished. */
s32 IsMultiBootComplete(struct MultiBootState *state)
{
    if (state->state == STEP_COMPLETE)
        return 1;
    return 0;
}

/*
 * Runs one step of the final handshake after a multiboot transfer, checking each client's reply
 * and sending the next message. A wrong reply restarts the handshake, or is an error in the last
 * two steps.
 */
s32 UpdateMultiBootHandshake(struct MultiBootState *link)
{
    s32 slot;
    u16 received;
    u16 message;

    switch (link->state)
    {
    case STEP_HANDSHAKE:
restartHandshake:
        message = 0;
        link->state = STEP_HANDSHAKE + 1;
        link->expectedReply = message;
        link->handshakeValue = HANDSHAKE_COUNTER;
        return SendMultiBootData(link, message);
    default:
        for (slot = 3; slot != 0; slot--)
        {
            received = SIO_RECEIVED(slot);
            if (((link->readyClients >> slot) & 1) && received != link->expectedReply)
                goto restartHandshake;
        }
        link->state++;
        link->expectedReply = (u16)link->handshakeValue;
        if (link->handshakeValue == 0)
        {
            /* the counter is used up: send the first half of the game code */
            link->expectedReply = GAME_CODE(link)[0] | (GAME_CODE(link)[1] << 8);
            link->handshakeValue = link->expectedReply << 5;
        }
        link->handshakeValue >>= 5;
sendHandshake: /* shared, needed to match */
        return SendMultiBootData(link, *(u16 *)&link->handshakeValue);
    case STEP_HANDSHAKE_SEND_FINAL:
    case STEP_HANDSHAKE_CHECK_FINAL:
        for (slot = 3; slot != 0; slot--)
        {
            received = SIO_RECEIVED(slot);
            if (((link->readyClients >> slot) & 1) && received != link->expectedReply)
            {
                ResetMultiBootState(link);
                return MULTIBOOT_ERROR_HANDSHAKE;
            }
        }
        link->state++;
        if (link->state == STEP_COMPLETE)
            return 0;
        link->handshakeValue = GAME_CODE(link)[2] | (GAME_CODE(link)[3] << 8);
        link->expectedReply = link->handshakeValue;
        goto sendHandshake;
    }
}
