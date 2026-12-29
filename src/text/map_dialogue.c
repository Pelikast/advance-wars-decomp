/*
 * Map dialogue helpers: leaving a battle for the mode select menu, the surrender and battle save
 * dialogue scripts, and showing the dialogue tilemaps on the map.
 */

#include "system.h"
#include "text.h"
#include "menu.h"
#include "link.h"
#include "save.h"

#define FIELD_TRAINING_MAP_BASE 0x74
#define DIALOGUE_TILEMAP_SIZE   0x180 /* six rows of 32 two-byte tilemap entries */
#define LINK_ACTION_SURRENDER   0x11

/* Buffers of backgrounds 0 and 2 under the dialogue window on the map. */
extern u16 gBg0TilemapBuffer2[];
extern u16 gBg2TilemapBuffer2[];

/* Task and dialogue script of this file. */
extern const u8 gExitMapTask[];
extern u8 gSaveBattleDialogueScript;

/* Offset in gPlayerProgress of the field training map the player reached. */
#define PLAYER_PROGRESS_TRAINING_MAP 0x1F

/*
 * Opens the mode select menu after leaving a battle, first storing the training position (mode 0)
 * or restoring the saved campaign progress (mode 1).
 */
void ReturnToModeSelectMenu(void)
{
    switch (gGameState.gameMode)
    {
    case GAME_MODE_FIELD_TRAINING:
        gPlayerProgress[PLAYER_PROGRESS_TRAINING_MAP] = (s8)(gGameState.mapNumber - FIELD_TRAINING_MAP_BASE);
        /* falls through */
    case GAME_MODE_WAR_ROOM:
openModeSelect:
        OpenModeSelectMenu();
        return;
    case GAME_MODE_CAMPAIGN:
        RestoreCampaignProgress();
        goto openModeSelect;
    case GAME_MODE_VERSUS:
        OpenModeSelectMenu();
        return;
    }
}

/* Replaces the map screen callbacks with the menu ones, then returns to the mode select menu. */
void ExitMapToModeSelectMenu(void)
{
    SetMenuScreenCallbacks();
    ((s32 (*)(u8))ReturnToModeSelectMenu)((u8)gActivePlayer);
}

/* Starts the task that locks map input, waits and leaves the battle for the mode select menu. */
void StartExitMapTask(void)
{
    CreateTask(gExitMapTask, 0);
}

/* Starts the first of two dialogue scripts that can make the active player surrender. */
void StartSurrenderDialogue(void)
{
    StartEvent((s32)&gSurrenderDialogueScript);
}

/* Marks the given player as having surrendered. */
void SetPlayerSurrendered(u8 player)
{
    gPlayers[player].surrendered = 1;
}

/*
 * Marks the active player as having surrendered and pauses the turn, without sending a link
 * command; used when a pending action is carried out.
 */
void SurrenderActivePlayerAndPause(void)
{
    SetPlayerSurrendered((u8)gActivePlayer);
    PauseTurn();
}

/*
 * Marks the active player as having surrendered and, when the game is a link battle, sends the
 * surrender action to the other consoles.
 */
void SurrenderActivePlayer(void)
{
    SetPlayerSurrendered((u8)gActivePlayer);
    if (gGameState.linkPlay != 0)
    {
        SendLinkUnitAction(LINK_ACTION_SURRENDER, 0, 0, 0);
    }
}

/* Starts the second of two dialogue scripts that can make the active player surrender. */
void StartAlternateSurrenderDialogue(void)
{
    StartEvent((s32)&gAlternateSurrenderDialogueScript);
}

/* Starts the dialogue script during which the battle in progress is saved. */
void StartSaveBattleDialogue(void)
{
    StartEvent((s32)&gSaveBattleDialogueScript);
}

/* Saves the battle in progress to the slot that belongs to the current game mode. */
void SaveCurrentBattle(void)
{
    /* the slot number is a signed byte, sign extension needed to match */
    SaveBattle((u16)(s8)GetBattleSaveSlot(gGameState.gameMode), 0);
}

/* Copies count bytes from source to destination, one at a time. */
void CopyBytes_MapDialogue(u8 *source, u8 *destination, s32 count)
{
    s32 remainingBytes;
    u8 *destinationPointer;
    u8 *sourcePointer;

    destinationPointer = destination;
    sourcePointer = source;
    remainingBytes = count - 1;
    if (remainingBytes != -1)
    {
        do
        {
            *destinationPointer = *sourcePointer;
            sourcePointer += 1;
            destinationPointer += 1;
            remainingBytes -= 1;
        } while (remainingBytes != -1);
    }
}

/*
 * Copies the first six rows of the dialogue text and window frame tilemaps into the buffers of
 * backgrounds 0 and 2 and requests their update.
 */
void ShowDialogueTilemapsOnMap(void)
{
    CopyBytes_MapDialogue((u8 *)gDialogueTilemapBuffer, (u8 *)gBg0TilemapBuffer2, DIALOGUE_TILEMAP_SIZE);
    CopyBytes_MapDialogue((u8 *)gDialogueWindowTilemapBuffer, (u8 *)gBg2TilemapBuffer2,
                          DIALOGUE_TILEMAP_SIZE);
    RequestBgTilemapUpdate(0);
    RequestBgTilemapUpdate(2);
}

/* Queues SuspendDialogueWindowDisplay to be run once later. */
void QueueSuspendDialogueWindowDisplay(void)
{
    QueueDeferredCallback((s32)SuspendDialogueWindowDisplay);
}

/* Queues ResumeDialogueWindowDisplay to be run once later. */
void QueueResumeDialogueWindowDisplay(void)
{
    QueueDeferredCallback((s32)ResumeDialogueWindowDisplay);
}

/* Starts the event that saves the battle from the map menu. */
void StartSaveEvent(void)
{
    StartEvent((s32)&gSaveEventScript);
}

/* Ends the event that saves the battle, if it is running. */
void EndSaveEvent(void)
{
    EndEventByScript((u32)&gSaveEventScript);
}

/*
 * Returns 1 if the given script is the event that saves the battle: it must not be written in the
 * save itself.
 */
u8 IsSaveEventScript(s32 script)
{
    if (script == (s32)&gSaveEventScript)
    {
        return 1;
    }
    return 0;
}
