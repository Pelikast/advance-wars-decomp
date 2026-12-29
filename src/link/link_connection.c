/*
 * Link play connection: starts packet mode on the serial port, waits for this console to get its
 * player number, then marks the link as active.
 */

#include "system.h"
#include "battle.h"
#include "versus.h"
#include "link.h"
#include "title.h"

/* Modes of struct LinkState. */
enum
{
    LINK_MODE_NONE = 0,
    LINK_MODE_PACKETS = 1,
    LINK_MODE_SHARED_KEYS = 2,
    LINK_MODE_TRANSITION = 3
};

/* Connection steps of struct LinkState. */
enum
{
    LINK_STEP_DISCONNECTED = 0,
    LINK_STEP_WAIT_PLAYER_NUMBER = 3,
    LINK_STEP_START_EXCHANGE = 4,
    LINK_STEP_ACTIVE = 5
};

/* Delay between transfers when the link is opened. */
#define LINK_OPEN_DELAY 0x66

/*
 * Starts the link: applies the link settings to the serial port, selects packet mode and goes to
 * step 3, waiting for a player number.
 */
void OpenLink(void)
{
    struct LinkSettings *settings = &gLinkSettings;

    settings->unk06 = LINK_OPEN_DELAY;
    settings->transferDelay = LINK_OPEN_DELAY;
    /* needed to match: the field is read before it is written */
    *(volatile u8 *)&gLinkState->mode;
    gLinkState->mode = LINK_MODE_PACKETS;
    InitSerialPort(settings);
    ResetLinkHandshake();
    *(volatile u16 *)&gLinkState->step;
    gLinkState->step = LINK_STEP_WAIT_PLAYER_NUMBER;
}

/*
 * Task update: waits until this console has its link player number, then marks the link as
 * active, sends a first word and lets the task script continue.
 */
void WaitForLinkPlayerNumber(void)
{
    u8 hasPlayerNumber;

    hasPlayerNumber = UpdateLocalLinkPlayer();
    if (hasPlayerNumber == 1)
    {
        /* needed to match: the fields are read before they are written */
        *(volatile u8 *)&gLinkState->sendCount;
        gLinkState->sendCount = 0;
        *(volatile u16 *)&gLinkState->step;
        gLinkState->step = LINK_STEP_START_EXCHANGE;
        *(volatile u16 *)&gLinkState->step;
        gLinkState->step = LINK_STEP_ACTIVE;
        gGameState.linkPlay = hasPlayerNumber;
        SendLinkWord((u16 *)&gFrameCounter, 1);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Advances the link handshake, stores the resulting player number of this console in the link
 * state and returns 1 if it is valid, 0 if it is still -1.
 */
s32 UpdateLocalLinkPlayer(void)
{
    s32 playerNumber;

    playerNumber = UpdateLinkHandshake();
    /* needed to match: the field is read before it is written */
    *(volatile u8 *)&gLinkState->localPlayer;
    gLinkState->localPlayer = playerNumber;
    if ((s8) * (volatile u8 *)&gLinkState->localPlayer == -1)
        return 0;
    return 1;
}
