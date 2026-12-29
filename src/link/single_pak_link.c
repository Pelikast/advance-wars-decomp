/*
 * Single pak link: sends the game program to the consoles linked without a cartridge, showing
 * the state of each console and handling the start and cancel keys.
 */

#include "system.h"
#include "text.h"
#include "battle.h"
#include "menu.h"
#include "link.h"
#include "sound.h"

#define CARTRIDGE_HEADER_SIZE           0xc0 /* the program header, sent first to the clients */
#define MULTIBOOT_STATE_IDLE            0
#define MULTIBOOT_STATE_FINAL_HANDSHAKE 0xe0 /* 0xe0 to 0xe8: final handshake */
#define CLIENTS_MASK                    0x0e /* bits 1 to 3: the three consoles that can receive */

#define SINGLE_PAK_MESSAGE_X 3
#define SINGLE_PAK_MESSAGE_Y 0x11

/* States of the single pak link task. */
enum
{
    SINGLE_PAK_WAIT_INPUT = 0,
    SINGLE_PAK_START_TRANSFER = 1,
    SINGLE_PAK_TRANSFERRING = 2
};

/* Values written in the link player status to show the state of a console. */
enum
{
    SINGLE_PAK_PLAYER_NONE = 0,      /* the console did not answer the probe */
    SINGLE_PAK_PLAYER_RESPONDED = 1, /* the console answered but is not ready yet */
    SINGLE_PAK_PLAYER_READY = 3,     /* the console is ready to receive the program */
    SINGLE_PAK_PLAYER_SENDING = 4    /* this console, which sends the program */
};

/*
 * View of the link state pronounced volatile: the serial interrupt also writes these bytes, and
 * the game reads them back before writing them.
 */
struct LinkStateVolatile
{
    u8 filler00[6];
    volatile s8 localPlayer;
    u8 filler07[2];
    volatile u8 connectedMask;
    volatile u8 playerStatus[4];
};

#define LINK_STATE_VOLATILE ((struct LinkStateVolatile *)gLinkState)

extern u8 gMultiBootLoaderProgram;
extern u8 *gMultiBootProgramData;
extern s32 gMultiBootProgramSize;
extern struct MultiBootState gMultiBootState;
extern u8 gSinglePakGameProgram;
extern u8 gSinglePakRoutineCompressed;
extern void gSinglePakRoutine(void);

/*
 * Starts the single pak link: prepares the multiboot transfer with the loader program, marks
 * this console as the sender and shows the first link message.
 */
void InitSinglePakLink(struct Task *task)
{
    gMultiBootProgramData = &gMultiBootLoaderProgram;
    gMultiBootProgramSize = &gSinglePakGameProgram - &gMultiBootLoaderProgram;
    gMultiBootState.program = &gMultiBootLoaderProgram;
    gMultiBootState.serverType = 0;
    ResetMultiBootState(&gMultiBootState);
    LINK_STATE_VOLATILE->playerStatus[0] = SINGLE_PAK_PLAYER_SENDING;
    LINK_STATE_VOLATILE->localPlayer = 0;
    gLinkMenuState->message = ShowLinkMessage(gLinkMenuState->message, 1, 0);
    task->work.singlePakLink.state = SINGLE_PAK_WAIT_INPUT;
}

/*
 * Runs one frame of the single pak link: shows the state of each console, handles the start and
 * cancel keys and the transfer, and once the transfer is done starts the received program.
 */
void UpdateSinglePakLink(struct Task *task)
{
    vu32 *dma;
    s16 state;
    u32 zero;
    s32 copyWordCount;
    int i;

    if (task->work.singlePakLink.state == SINGLE_PAK_WAIT_INPUT)
    {
        for (i = 1; i <= 3; i++)
        {
            if (((gMultiBootState.respondingClients >> i) & 1) == 0)
            {
                LINK_STATE_VOLATILE->playerStatus[i] = SINGLE_PAK_PLAYER_NONE;
            }
            else if (((gMultiBootState.readyClients >> i) & 1) == 0)
            {
                LINK_STATE_VOLATILE->playerStatus[i] = SINGLE_PAK_PLAYER_RESPONDED;
            }
            else
            {
                LINK_STATE_VOLATILE->playerStatus[i] = SINGLE_PAK_PLAYER_READY;
            }
        }
        LINK_STATE_VOLATILE->connectedMask = gMultiBootState.readyClients;
        if (CLIENTS_MASK & gMultiBootState.readyClients)
        {
            switch (gMultiBootState.state)
            {
            default:
                gLinkMenuState->message = ShowLinkMessage(gLinkMenuState->message, 0, 0);
                break;
            case MULTIBOOT_STATE_IDLE:
                gLinkMenuState->message = ShowLinkMessage(gLinkMenuState->message, 2, 0);
                break;
            case 0xd1:
                gLinkMenuState->message = ShowLinkMessage(gLinkMenuState->message, 0xe, 0);
                break;
            }
            if ((u32)gMultiBootState.state >= MULTIBOOT_STATE_FINAL_HANDSHAKE)
            {
                gLinkMenuState->message = ShowLinkMessage(gLinkMenuState->message, 0xe, 0);
            }
        }
        else
        {
            gLinkMenuState->message = ShowLinkMessage(gLinkMenuState->message, 0, 0);
        }
        if ((task->work.singlePakLink.state == SINGLE_PAK_WAIT_INPUT) && (KEY_B & gKeyState->pressed))
        {
            ResumeSoundOutput();
            gScriptCancelRequested = 1;
            ClearTaskUpdateFunction((u8)gCurrentTask);
        }
    }
    state = task->work.singlePakLink.state;
    if (state == SINGLE_PAK_START_TRANSFER)
    {
        ((s32 (*)(void *, s32, s32, s32, s32))StartMultiBootTransfer)(
            &gMultiBootState, (s32)(gMultiBootProgramData + CARTRIDGE_HEADER_SIZE),
            gMultiBootProgramSize - CARTRIDGE_HEADER_SIZE, 4, state);
        task->work.singlePakLink.state = SINGLE_PAK_TRANSFERRING;
    }
    if (((KEY_A | KEY_START) & gKeyState->pressed)
        && (task->work.singlePakLink.state == SINGLE_PAK_WAIT_INPUT)
        && (gMultiBootState.state == MULTIBOOT_STATE_IDLE) && (gMultiBootState.readyClients != 0))
    {
        /* message box rectangle where the text is shown */
        FillTilemapRect(&gBg0TilemapBuffer, SINGLE_PAK_MESSAGE_X, SINGLE_PAK_MESSAGE_Y, 0x1a, 2, 0x174);
        EndTextTasks();
        StartInstantText(SINGLE_PAK_MESSAGE_X, SINGLE_PAK_MESSAGE_Y, (s32)&gBg0TilemapBuffer,
                         (s32)gLinkMessages[14], 0x3000, 0x130);
        task->work.singlePakLink.state = SINGLE_PAK_START_TRANSFER;
    }
    if ((u16)task->work.singlePakLink.state != SINGLE_PAK_START_TRANSFER) /* needed to match */
    {
        UpdateMultiBoot(&gMultiBootState);
    }
    if (IsMultiBootComplete(&gMultiBootState) != 0)
    {
        REG_IME = 0;
        REG_IF = 0xFFFF;    /* acknowledge all interrupts */
        REG_DISPCNT = 0x80; /* force blank */
        zero = 0;
        dma = (vu32 *)0x040000D4;
        dma[0] = (u32)&zero;
        dma[1] = 0x02000000; /* start of the game RAM */
        dma[2] = 0x85010000; /* fill it with zero */
        (void)dma[2];
        zero = 0;
        dma[0] = (u32)&zero;
        dma[1] = 0x06000000; /* video memory */
        dma[2] = 0x85006000; /* fill it with zero */
        (void)dma[2];
        dma[0] = (u32)&gSinglePakGameProgram;
        dma[1] = 0x02000000; /* copy the game program to the game RAM */
        copyWordCount = (&gNextGlobalDestructor - &gSinglePakGameProgram) / 4;
        dma[2] = copyWordCount | 0x84000000;
        (void)dma[2];
        Decompress(&gSinglePakRoutineCompressed, (s32)gSinglePakRoutine);
        gSinglePakRoutine();
        ClearTaskUpdateFunction((u8)gCurrentTask);
    }
}
