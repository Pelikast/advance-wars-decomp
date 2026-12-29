/*
 * Unit actions: finishing a move, attacking from the destination, capturing a property, loading
 * and unloading transports, joining units, the supply task, and ending the turn.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "turn.h"
#include "battle.h"
#include "campaign.h"
#include "versus.h"
#include "link.h"
#include "ai.h"
#include "sound.h"

#define MAX_CAPTURE_POINTS   20
#define MAX_DISPLAYED_HP     10
#define HP_PER_DISPLAYED_HP  10  /* internal HP for one displayed HP */
#define NORMAL_PRICE_PERCENT 100 /* pricePercent of a CO with no price change */

#define UNIT_FLAG_CARRYING 0x10 /* the transport holds at least one unit */
#define SOUND_UNIT_LOAD    0x4F /* played when Infantry or Mech boards a transport */

/* Number of the player who owns a unit: each army has 64 places in the unit table. */
#define UNIT_OWNER(unit) ((((unit) - gUnits) >> 6) + 1)

extern u8 gSupplyTaskScript;
extern u8 gUnloadDirectionOffsets[];

/* Clears the capture progress of the selected unit if its destination differs from its starting cell. */
void ResetCaptureIfUnitMoved(void)
{
    s32 origin = gMoveOrigin.value.packed;
    s32 destination = gMoveDestination.value.packed;

    if (origin != destination)
        gSelectedUnit->capturePoints = 0;
}

/* Copies the destination cell over the starting cell of the move. */
void SetMoveOriginToDestination(void)
{
    gMoveOrigin.value.cell.x = gMoveDestination.value.cell.x;
    gMoveOrigin.value.cell.y = gMoveDestination.value.cell.y;
}

/*
 * Completes the selected unit's move: places it at the destination, spends the fuel of the path
 * when fog is off, marks it as having acted, hides it when it is inside a transport, and refreshes
 * the map.
 */
void FinishUnitMove(void)
{
    ResetCaptureIfUnitMoved();
    UnitMoveEndStub();
    gSelectedUnit->x = gMoveDestination.value.cell.x;
    gSelectedUnit->y = gMoveDestination.value.cell.y;
    if (gGameState.fog == 0)
        ConsumeUnitFuel(gSelectedUnit, gMovementPathCost);
    RemoveFirstMovingUnit();
    gSelectedUnit->flags |= UNIT_FLAG_ACTED;
    if (gSelectedUnit->flags & UNIT_FLAG_CARRIED)
        gSelectedUnit->flags |= UNIT_FLAG_HIDDEN;
    RefreshMapUnits();
    CallUnitMoveEndFunction();
}

/*
 * Places the selected unit at its destination and marks it as having acted, without spending fuel
 * or refreshing the map; used by the sell command.
 */
void FinishUnitMoveWithoutFuel(void)
{
    ResetCaptureIfUnitMoved();
    UnitMoveEndStub();
    gSelectedUnit->x = gMoveDestination.value.cell.x;
    gSelectedUnit->y = gMoveDestination.value.cell.y;
    RemoveFirstMovingUnit();
    gSelectedUnit->flags |= UNIT_FLAG_ACTED;
    if (gSelectedUnit->flags & UNIT_FLAG_CARRIED)
        gSelectedUnit->flags |= UNIT_FLAG_HIDDEN;
}

/*
 * Sets the selected unit's position to the destination, resets its capture progress if it moved,
 * and refreshes the map, without marking it as having acted.
 */
void PlaceUnitAtDestination(void)
{
    ResetCaptureIfUnitMoved();
    gSelectedUnit->x = gMoveDestination.value.cell.x;
    gSelectedUnit->y = gMoveDestination.value.cell.y;
    RefreshMapUnits();
}

/*
 * Places the selected unit at its destination, then starts its battle against unit targetUnit,
 * with 1 as second battle parameter; used for a target chosen by the player.
 */
void PlaceUnitAndAttack(u8 targetUnit)
{
    PlaceUnitAtDestination();
    StartBattle(targetUnit, 1);
}

/*
 * Places the selected unit at its destination, then starts its battle against unit targetUnit,
 * with 0 as second battle parameter; used for the pending attacks of the computer player.
 */
void PlaceUnitAndAttackForAi(u8 targetUnit)
{
    PlaceUnitAtDestination();
    StartBattle(targetUnit, 0);
}

/*
 * Adds the selected unit's displayed HP plus its CO bonus to its capture progress, starts the
 * capture animation if it should be seen, and gives the property to the active player when the
 * progress reaches 20.
 */
void CaptureProperty(void)
{
    u8 captureAmount;
    s8 coCaptureBonus;

    captureAmount = DISPLAYED_HP(gSelectedUnit->hp);
    coCaptureBonus = CO_EFFECTS(gActivePlayer).captureBonus;
    captureAmount += captureAmount >> (8 - coCaptureBonus);
    ResetCaptureIfUnitMoved();
    SetMoveOriginToDestination();

    if ((gGameState.animationOption == 1
         || TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[gMoveDestination.value.cell.y]
                                       + gMoveDestination.value.cell.x])
                == TERRAIN_HQ)
        && (gGameState.fog == 0 || (gPlayers[gActivePlayer].viewFlags & 2)
            || gMap->drawnVision[gMap->rowOffsets[gMoveDestination.value.cell.y]
                                 + gMoveDestination.value.cell.x]
                   != 0))
    {
        StartCaptureAnimation(
            gMoveDestination.value.cell.x, gMoveDestination.value.cell.y, gSelectedUnit->capturePoints,
            (u16)(gSelectedUnit->capturePoints + captureAmount),
            (u32)(((((s32)(0 - (((u8 *)gSelectedUnit - (u8 *)gUnits) * 0x55555555)) >> 2) & 0xC0) << 10)
                  + 0x10000)
                >> 16);
    }

    captureAmount += gSelectedUnit->capturePoints;
    if (captureAmount >= MAX_CAPTURE_POINTS)
        captureAmount = MAX_CAPTURE_POINTS;
    gSelectedUnit->capturePoints = captureAmount;

    if (gSelectedUnit->capturePoints >= MAX_CAPTURE_POINTS)
    {
        AddCaptureScore(
            UNIT_OWNER(gSelectedUnit),
            gMap->terrain[gMap->rowOffsets[gMoveDestination.value.cell.y] + gMoveDestination.value.cell.x]
                >> 5);
        gSelectedUnit->capturePoints = 0;
        GivePropertyToActivePlayer(gMoveDestination.value.cell.x, gMoveDestination.value.cell.y);
    }
    PauseTurn();
}

/*
 * Stores the selected unit in a free cargo slot of the transport at the destination, sets the
 * loaded and carrying flags, and plays the boarding sound for Infantry and Mech.
 */
void LoadUnitIntoTransport(void)
{
    struct Unit *transport =
        &gUnits[gMap->units[gMap->rowOffsets[gMoveDestination.value.cell.y] + gMoveDestination.value.cell.x]];

    ResetCaptureIfUnitMoved();
    if (transport->cargo[0] != 0)
        transport->cargo[1] = gSelectedUnitId;
    else
        transport->cargo[0] = gSelectedUnitId;
    gSelectedUnit->flags |= UNIT_FLAG_CARRIED;
    transport->flags |= UNIT_FLAG_CARRYING;
    switch (gSelectedUnit->type)
    {
    case UNIT_INFANTRY:
    case UNIT_MECH:
        PlaySoundEffect(SOUND_UNIT_LOAD);
        break;
    }
}

/*
 * Drops the unit in cargo slot cargoSlot (0 or 1) of the selected transport on the adjacent cell
 * in the chosen direction, and updates the cargo slots and flags.
 */
void UnloadUnitFromTransport(s16 cargoSlot)
{
    struct Unit *unit;
    u8 *destination;

    unit = &gUnits[gSelectedUnit->cargo[cargoSlot]];
    unit->flags &= ~UNIT_FLAG_CARRIED;
    unit->flags &= ~UNIT_FLAG_HIDDEN;
    destination = (u8 *)&gMoveDestination;
    unit->x = destination[0] + gUnloadDirectionOffsets[gActionTarget * 4];
    unit->y = destination[2] + gUnloadDirectionOffsets[(gActionTarget * 2 + 1) * 2];
    gSelectedUnit->cargo[cargoSlot] = 0;
    if (cargoSlot == 0)
    {
        if (gSelectedUnit->cargo[1] != 0)
        {
            gSelectedUnit->cargo[0] = gSelectedUnit->cargo[1];
            gSelectedUnit->cargo[1] = 0;
        }
    }
    if (gSelectedUnit->cargo[0] == 0)
        gSelectedUnit->flags &= ~UNIT_FLAG_CARRYING;
}

/*
 * Merges the unit already at the destination into the selected unit: adds HP, ammo and fuel up to
 * their maximums, keeps the capture progress, refunds displayed HP above 10 as funds, and removes
 * the other unit.
 */
void JoinUnits(void)
{
    struct Unit *other;
    u8 displayedHp;
    u8 total;

    other = &gUnits[gMap->drawnUnits[gMap->rowOffsets[gMoveDestination.value.cell.y]
                                     + gMoveDestination.value.cell.x]];
    displayedHp = DISPLAYED_HP(other->hp) + DISPLAYED_HP(gSelectedUnit->hp);
    if (displayedHp > MAX_DISPLAYED_HP)
    {
        AddFunds(gActivePlayer, (gUnitStats[gSelectedUnit->type].cost
                                 + CO_EFFECTS(gActivePlayer).unitModifiers[gSelectedUnit->type]->price)
                                    * CO_EFFECTS(gActivePlayer).pricePercent / NORMAL_PRICE_PERCENT
                                    * (displayedHp - MAX_DISPLAYED_HP));
        displayedHp = MAX_DISPLAYED_HP;
    }
    gSelectedUnit->hp = displayedHp * HP_PER_DISPLAYED_HP;
    gSelectedUnit->capturePoints = other->capturePoints;
    if (gSelectedUnit->damageDealt < other->damageDealt)
        gSelectedUnit->damageDealt = other->damageDealt;
    total = gSelectedUnit->ammo + other->ammo;
    if (total > gUnitStats[gSelectedUnit->type].maxAmmo)
        gSelectedUnit->ammo = gUnitStats[gSelectedUnit->type].maxAmmo;
    else
        gSelectedUnit->ammo = total;
    if (gGameState.linkPlay == 0 && gGameState.fog == 0)
    {
        ConsumeUnitFuel(gSelectedUnit, gMovementPathCost);
        gMovementPathCost = 0;
    }
    total = gSelectedUnit->fuel + other->fuel;
    if (total > gUnitStats[gSelectedUnit->type].maxFuel)
        gSelectedUnit->fuel = gUnitStats[gSelectedUnit->type].maxFuel;
    else
        gSelectedUnit->fuel = total;
    other->type = 0;
    SetMoveOriginToDestination();
}

/* Starts the task script that carries out the supply action, after the player's Supply command. */
void StartSupplyTask(void)
{
    CreateTask(&gSupplyTaskScript, 0);
}

/*
 * Starts the same supply task script for the computer player, with its work value set to 1; called
 * when the pending action of the computer player is performed.
 */
void StartSupplyTaskForAi(void)
{
    struct Task *task = CreateTask(&gSupplyTaskScript, 0);

    task->work.supply.unk04 = 1;
}

/*
 * Ends the active player's turn: chooses the next weather, records the random state for the link
 * message, saves the cursor position in the player's data, sets the turn state to 1 and makes the
 * army's units ready again.
 */
void EndTurn(void)
{
    gGameState.nextWeather = ChooseNextWeather();
    gLinkActionMessage.randomState = gRandomState;
    if (gGameState.linkPlay == 0)
    {
        gPlayers[gActivePlayer].cursorX = gCursorPosition.value.cell.x;
        gPlayers[gActivePlayer].cursorY = gCursorPosition.value.cell.y;
    }
    gTurnState = 1;
    ReadyActiveArmyUnits();
}
