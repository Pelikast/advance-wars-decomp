/*
 * Choosing where a unit leaves its transport: the direction selection task, its input, cursor and
 * the action that sends the carried unit to the selected cell.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "link.h"
#include "ai.h"
#include "sound.h"

#define SOUND_UNLOAD_DIRECTION 0x6a /* played when the selected direction changes */
#define SOUND_INFANTRY_UNLOAD  0x50 /* played when Infantry or Mech leaves a transport */
#define UNLOAD_RESULT_BLOCKED  5    /* stored in gUnloadResults instead of direction + 1 */

/* Army index of a unit: each army has 64 places in the unit table, so the top bits of the index. */
#define UNIT_ARMY_INDEX(unit) ((((unit) - gUnits) & 0xC0) >> 6)

/* Layout of one entry of gUnloadDirectionTable, 5 bytes per direction. */
enum
{
    UNLOAD_DIRECTION_BIT = 0, /* bit of the direction in the allowed directions */
    UNLOAD_DIRECTION_OFFSET_X = 1,
    UNLOAD_DIRECTION_OFFSET_Y = 2,
    UNLOAD_DIRECTION_MOVE_X = 3,
    UNLOAD_DIRECTION_MOVE_Y = 4,
    UNLOAD_DIRECTION_SIZE = 5
};

extern s8 gUnloadDirectionTable[];
extern u8 gUnloadTask;

/* Selects the next allowed unload direction and plays a sound if the direction changed. */
void SelectNextUnloadDirection(void)
{
    u8 old;
    s8 *tab;
    s16 newDirection;

    old = gTasks[gCurrentTask].work.unload.direction;
    tab = gUnloadDirectionTable;
    while (1)
    {
        do
        {
            gTasks[gCurrentTask].work.unload.direction = (gTasks[gCurrentTask].work.unload.direction + 1) & 3;
            newDirection = gTasks[gCurrentTask].work.unload.direction;
        } while (0);
        if ((gTasks[gCurrentTask].work.unload.allowedDirections & tab[newDirection * 5]) != 0)
            break;
    }
    if (old != newDirection)
        PlaySoundEffect(0x6a);
}

/* Selects the previous allowed unload direction and plays a sound if the direction changed. */
void SelectPreviousUnloadDirection(void)
{
    u8 old = gTasks[gCurrentTask].work.unload.direction;
    s8 *tab = gUnloadDirectionTable;
    struct Task *base;

    do
    {
        base = gTasks;
    } while (0);

loop:
    base[gCurrentTask].work.unload.direction = (base[gCurrentTask].work.unload.direction - 1) & 3;
    if ((base[gCurrentTask].work.unload.allowedDirections & tab[base[gCurrentTask].work.unload.direction * 5])
        == 0)
        goto loop;

    if (old != base[gCurrentTask].work.unload.direction)
        PlaySoundEffect(0x6a);
}

/*
 * Begins the choice of an unload cell: finds the directions allowed for the carried unit, selects
 * the first one, and in a link game stores the transport's move.
 */
void InitUnloadDirectionSelection(void)
{
    gTasks[gCurrentTask].work.unload.allowedDirections =
        GetUnloadDirections(gMoveDestination.value.cell.x, gMoveDestination.value.cell.y,
                            gSelectedUnit->cargo[gTasks[gCurrentTask].work.unload.cargoSlot]);
    /* Direction 3 so that SelectNextUnloadDirection tries direction 0 first. */
    gTasks[gCurrentTask].work.unload.direction = 3;
    gTasks[gCurrentTask].work.unload.isBlocked = 0;
    if (gGameState.linkPlay != 0)
        StoreMoveInLinkAction();
    SelectNextUnloadDirection();
}

/*
 * Lets the player choose the unload direction: A sends the carried unit off to that cell, or marks
 * it as blocked by a hidden enemy, and B goes back to the action menu.
 */
void UpdateUnloadDirectionSelection(void)
{
    struct Unit *cargoUnit;
    u8 blocked;

    if (gKeyState->repeated & (KEY_RIGHT | KEY_UP))
        SelectNextUnloadDirection();
    if (gKeyState->repeated & (KEY_LEFT | KEY_DOWN))
        SelectPreviousUnloadDirection();
    gCursorPosition.value.cell.x =
        gMoveDestination.value.cell.x
        + gUnloadDirectionTable[gTasks[gCurrentTask].work.unload.direction * UNLOAD_DIRECTION_SIZE
                                + UNLOAD_DIRECTION_OFFSET_X];
    gCursorPosition.value.cell.y =
        gMoveDestination.value.cell.y
        + gUnloadDirectionTable[gTasks[gCurrentTask].work.unload.direction * UNLOAD_DIRECTION_SIZE
                                + UNLOAD_DIRECTION_OFFSET_Y];
    DrawMapCursor(1);
    if (gKeyState->pressed & KEY_B)
    {
        EndTask(gCurrentTask);
        UnlockMapInput();
        OpenUnitActionMenu();
        gCursorPosition.value.cell.x = gMoveOrigin.value.cell.x;
        gCursorPosition.value.cell.y = gMoveOrigin.value.cell.y;
    }
    else if (gKeyState->pressed & KEY_A)
    {
        gActionTarget = gTasks[gCurrentTask].work.unload.direction;
        cargoUnit = &gUnits[gSelectedUnit->cargo[gTasks[gCurrentTask].work.unload.cargoSlot]];
        gUnloadResults[gUnloadSlot] = gTasks[gCurrentTask].work.unload.direction + 1;
        gMoveDirections[0] =
            gUnloadDirectionTable[gTasks[gCurrentTask].work.unload.direction * UNLOAD_DIRECTION_SIZE
                                  + UNLOAD_DIRECTION_MOVE_X];
        gMoveDirections[1] =
            gUnloadDirectionTable[gTasks[gCurrentTask].work.unload.direction * UNLOAD_DIRECTION_SIZE
                                  + UNLOAD_DIRECTION_MOVE_Y];
        /* The destination given to StopMovePathAtEnemy is read as two signed coordinates. */
        blocked = StopMovePathAtEnemy(((s16 *)&gMoveDestination)[0], ((s16 *)&gMoveDestination)[1],
                                      gMoveDirections, -1);
        if (blocked == 1)
        {
            gTasks[gCurrentTask].work.unload.isBlocked = blocked;
            gUnloadResults[gUnloadSlot] = UNLOAD_RESULT_BLOCKED;
        }
        CreateMovingUnitOnPath(gMoveDestination.value.cell.x, gMoveDestination.value.cell.y,
                               UNIT_ARMY_INDEX(gSelectedUnit), cargoUnit->type, (s32)gMoveDirections);
        ClearTaskUpdateFunction(gCurrentTask);
        PlayInfantryUnloadSound(cargoUnit->type);
    }
}

/* Plays the unload sound for Infantry and Mech, the only unit types that use it. */
void PlayInfantryUnloadSound(u8 unitType)
{
    switch (unitType)
    {
    case UNIT_INFANTRY:
    case UNIT_MECH:
        PlaySoundEffect(SOUND_INFANTRY_UNLOAD);
        break;
    }
}

/*
 * When the unloaded unit has stopped moving, places it on the map unless it was blocked, then
 * reopens the action menu if the transport can still unload, or else completes its move.
 */
void FinishUnitUnload(void)
{
    if (gIsUnitMoving == 0)
    {
        EndTask(gCurrentTask);
        if (gTasks[gCurrentTask].work.unload.isBlocked == 0)
            UnloadUnitFromTransport(gTasks[gCurrentTask].work.unload.cargoSlot);
        gUnitActionDone = 1;
        UnlockMapInput();
        if (gTasks[gCurrentTask].work.unload.isBlocked == 0)
        {
            RefreshMapUnits();
            if ((u8)GetUnloadFirstUnitCommandState() == 0)
            {
                gCursorPosition.value.cell.x = gMoveDestination.value.cell.x;
                gCursorPosition.value.cell.y = gMoveDestination.value.cell.y;
                OpenUnitActionMenu();
                gMapInputState = 5;
                return;
            }
        }
        gMapInputState = 0;
        FinishUnitMove();
        if (gGameState.linkPlay != 0)
            SendLinkUnloadAction(gSelectedUnitId, gUnloadResults[0], gUnloadResults[1]);
    }
}

/*
 * Starts the task that lets the player choose where to unload the unit in cargo slot arg0 (0 or
 * 1).
 */
void StartUnloadDirectionSelection(u16 cargoSlot)
{
    s16 taskIndex;

    taskIndex = CreateTaskGetIndex(&gUnloadTask, 0);
    gTasks[taskIndex].work.unload.cargoSlot = cargoSlot;
}
