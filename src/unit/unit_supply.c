/*
 * Supply and repair of units: refills of ammo and fuel, repairs, the effect that shows the cost
 * being counted down, the Supply action on adjacent units, and the service given to units
 * standing on their own properties.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "turn.h"
#include "battle.h"
#include "versus.h"
#include "link.h"
#include "ai.h"
#include "sound.h"
#include "lib.h"

#define MAX_HP                      100
#define HP_PER_POINT                10 /* one displayed HP */
#define BASE_REPAIR                 2  /* displayed HP repaired each turn, before the CO bonuses */
#define ADJACENT_CELL_COUNT         4
#define LAST_UNIT_INDEX             50 /* units of an army are numbered from 1 */
#define ADJACENT_VALUE(cell, value) gAdjacentCellTable[(cell) * ADJACENT_VALUE_COUNT + (value)]
#define SCREEN_COLUMNS              15
#define SCREEN_ROWS                 10
#define LINK_ACTION_SUPPLY          5
#define SOUND_SUPPLY_START          0x6B
#define SOUND_SUPPLY_END            0x6C

/* Values that describe each adjacent cell in gAdjacentCellTable */
enum
{
    ADJACENT_MASK, /* bit of the cell in gActionTarget */
    ADJACENT_X,    /* distance from the unit, in cells */
    ADJACENT_Y,
    ADJACENT_VALUE_COUNT
};

extern s16 gAdjacentCellTable[]; /* ADJACENT_VALUE_COUNT values for each cell */

/*
 * Refills the ammo of a unit and returns the total cost. If isPaid is set, the active player pays
 * for each round and the refill stops when the funds run out.
 */
s32 RefillUnitAmmo(struct Unit *unit, u8 isPaid)
{
    s32 totalCost = 0;
    u16 roundCost =
        (unit->hp != 0) ? (Div(unit->hp - 1, HP_PER_POINT) + 1) * gUnitStats[unit->type].ammoPrice : 0;

    while (unit->ammo != gUnitStats[unit->type].maxAmmo)
    {
        if (isPaid)
        {
            if (gPlayers[gActivePlayer].funds < roundCost)
                break;
            SpendFunds(gActivePlayer, roundCost);
        }
        totalCost += roundCost;
        unit->ammo++;
    }
    return totalCost;
}

/*
 * Refills the fuel of a unit and returns the total cost. If isPaid is set, the active player pays
 * for each point and the refill stops when the funds run out.
 */
s32 RefillUnitFuel(struct Unit *unit, u8 isPaid)
{
    s32 totalCost = 0;
    u16 pointCost = (unit->hp != 0) ? Div(unit->hp - 1, HP_PER_POINT) + 1 : 0;

    while (unit->fuel != gUnitStats[unit->type].maxFuel)
    {
        if (isPaid)
        {
            if (gPlayers[gActivePlayer].funds < pointCost)
                break;
            SpendFunds(gActivePlayer, pointCost);
        }
        totalCost += pointCost;
        unit->fuel++;
    }
    return totalCost;
}

/*
 * Repairs up to the given number of displayed HP and returns the total cost, at the prices of the
 * CO. If isPaid is set, the active player pays and the repair stops when the funds run out.
 */
s32 RepairUnit(struct Unit *unit, s16 points, u8 isPaid)
{
    s32 totalCost = 0;
    u16 pointCost =
        (gUnitStats[unit->type].cost + CO_EFFECTS(gActivePlayer).unitModifiers[unit->type]->repairPrice)
        * CO_EFFECTS(gActivePlayer).repairPricePercent / 100;

    while (points != 0 && (unit->hp == 0 || Div(unit->hp - 1, HP_PER_POINT) != 9))
    {
        if (isPaid)
        {
            if (gPlayers[gActivePlayer].funds < pointCost)
                break;
            SpendFunds(gActivePlayer, pointCost);
        }
        totalCost += pointCost;
        unit->hp += HP_PER_POINT;
        if (unit->hp > MAX_HP)
            unit->hp = MAX_HP;
        points--;
    }

    /* Round up to a whole number of displayed HP */
    unit->hp = (unit->hp != 0) ? (Div(unit->hp - 1, HP_PER_POINT) + 1) * HP_PER_POINT : 0;
    return totalCost;
}

/*
 * Begins the supply or repair effect on a unit: scrolls to its cell, chooses how fast the cost is
 * counted down and plays a sound.
 */
void InitSupplyEffect(struct Task *task)
{
    ScrollMapToCell(task->work.supplyEffect.x, task->work.supplyEffect.y);
    if (task->work.supplyEffect.cost >= 1000)
    {
        task->work.supplyEffect.costPerFrame = 50;
    }
    else
    {
        task->work.supplyEffect.costPerFrame = task->work.supplyEffect.cost >> 4;
        if (task->work.supplyEffect.costPerFrame == 0)
            task->work.supplyEffect.costPerFrame = 1;
    }
    PlaySoundEffect(SOUND_SUPPLY_START);
}

/* Shows the bubble beside the cell of the unit being supplied or repaired. */
void ShowSupplyBubble(struct Task *task)
{
    ShowMapBubble(task->work.supplyEffect.x, task->work.supplyEffect.y);
}

/*
 * Counts the cost down each frame, lowering the funds of the active player if they pay. At the end,
 * sets the exact funds, closes the bubble and plays a sound.
 */
void UpdateSupplyEffect(struct Task *task)
{
    s32 cost = task->work.supplyEffect.cost;
    s32 costPerFrame = task->work.supplyEffect.costPerFrame;

    task->work.supplyEffect.cost = cost - costPerFrame;
    if (task->work.supplyEffect.cost > 0)
    {
        if (task->work.supplyEffect.isPaid == 1)
            gPlayers[gActivePlayer].funds -= costPerFrame;
    }
    else
    {
        if (task->work.supplyEffect.isPaid == 1)
            gPlayers[gActivePlayer].funds = task->work.supplyEffect.finalFunds;
        CloseMapBubble();
        EndTask(gCurrentTask);
        PlaySoundEffect(SOUND_SUPPLY_END);
    }
}

/*
 * Starts the supply or repair effect on the unit at a position. The active player pays the cost if
 * isPaid is 1, unless repairs are free in this game. The player number is not used.
 */
void StartSupplyEffect(struct CellPosition *position, u8 player, s32 cost, u8 isPaid)
{
    struct Task *task = CreateTask(&gSupplyEffectTask, 0);

    task->work.supplyEffect.cost = cost;
    task->work.supplyEffect.finalFunds = gPlayers[gActivePlayer].funds - cost;
    task->work.supplyEffect.x = position->value.cell.x;
    task->work.supplyEffect.y = position->value.cell.y;
    if (gGameState.noRepairProperty != 0)
        task->work.supplyEffect.isPaid = 0;
    else
        task->work.supplyEffect.isPaid = isPaid;
}

/*
 * Refills the ammo and fuel of a unit for free. Returns what they would have cost, 0 if nothing was
 * needed.
 */
s32 SupplyUnit(struct Unit *unit)
{
    s32 cost = RefillUnitAmmo(unit, 0);

    return cost + RefillUnitFuel(unit, 0);
}

/* Begins the Supply action: marks which of the four adjacent cells hold a unit to supply. */
void InitSupplyAdjacentUnits(struct Task *task)
{
    u16 i;

    gActionTarget = 0;
    for (i = 0; i < ADJACENT_CELL_COUNT; i++)
    {
        gActionTarget |= ADJACENT_VALUE(i, ADJACENT_MASK)
                         * NeedsSupplyAt(gMoveDestination.value.cell.x + ADJACENT_VALUE(i, ADJACENT_X),
                                         gMoveDestination.value.cell.y + ADJACENT_VALUE(i, ADJACENT_Y));
    }
    task->work.supplyAdjacent.cellIndex = 0;
}

/* Returns 1 if a map cell is inside the 15 by 10 cells now shown on screen, otherwise 0. */
u8 IsMapCellOnScreen(s32 x, s32 y)
{
    s32 left = (s16)gMap->scrollX >> 4;
    s32 top;

    if (x < left || (top = (s16)gMap->scrollY >> 4, y < top) || x > left + SCREEN_COLUMNS - 1
        || y > top + SCREEN_ROWS - 1)
        return 0;
    return 1;
}

/*
 * Supplies the marked adjacent units one after another, with an effect for those that are visible
 * and needed it, then completes the move of the selected unit.
 */
void UpdateSupplyAdjacentUnits(struct Task *task)
{
    struct CellPosition position;
    struct Unit *unit;
    s32 cost;

    if (FindTaskByScript((s32)&gSupplyEffectTask) != NO_TASK)
        return;

    while (1)
    {
        if (task->work.supplyAdjacent.cellIndex >= ADJACENT_CELL_COUNT)
        {
            if (task->work.supplyAdjacent.isAutomatic == 0)
            {
                gCursorPosition.value.cell.x = gMoveDestination.value.cell.x;
                gCursorPosition.value.cell.y = gMoveDestination.value.cell.y;
            }
            EndTask(gCurrentTask);
            FinishUnitMove();
            if (task->work.supplyAdjacent.isAutomatic == 0 && gGameState.linkPlay != 0)
                SendLinkUnitAction(LINK_ACTION_SUPPLY, gSelectedUnitId, 0, 0);
            gUnitActionDone = 1;
            UnlockMapInput();
            return;
        }

        if (gActionTarget & ADJACENT_VALUE(task->work.supplyAdjacent.cellIndex, ADJACENT_MASK))
        {
            unit =
                &gUnits
                    [gMap->drawnUnits[gMap->rowOffsets[gMoveDestination.value.cell.y
                                                       + ADJACENT_VALUE(task->work.supplyAdjacent.cellIndex,
                                                                        ADJACENT_Y)]
                                      + (gMoveDestination.value.cell.x
                                         + ADJACENT_VALUE(task->work.supplyAdjacent.cellIndex, ADJACENT_X))]];
            if (gMap->drawnVision[gMap->rowOffsets[unit->y] + unit->x] == 0
                || !IsMapCellOnScreen(unit->x, unit->y))
            {
                SupplyUnit(unit);
            }
            else
            {
                u8 *activePlayer = (u8 *)&gActivePlayer; /* needed to match */

                cost = SupplyUnit(unit);
                if (cost != 0)
                {
                    position.value.cell.x = gMoveDestination.value.cell.x
                                            + ADJACENT_VALUE(task->work.supplyAdjacent.cellIndex, ADJACENT_X);
                    position.value.cell.y = gMoveDestination.value.cell.y
                                            + ADJACENT_VALUE(task->work.supplyAdjacent.cellIndex, ADJACENT_Y);
                    StartSupplyEffect(&position, *activePlayer, cost, 0);
                    task->work.supplyAdjacent.cellIndex++;
                    return;
                }
            }
        }
        task->work.supplyAdjacent.cellIndex++;
    }
}

/* Sets the unit index of the property repair task back to 1, the first unit of the army. */
void ResetPropertyRepairIndex(void)
{
    gTasks[gCurrentTask].work.propertyRepair.unitIndex = 1;
}

/*
 * Goes through the units of the active player standing on their own properties that can service
 * them. Resupplies them for free and repairs 2 HP plus the CO bonuses for a price, with an effect
 * for each visible unit that needed it.
 */
void RepairUnitsOnProperties(void)
{
    struct CellPosition position;
    struct Unit *unit;
    u16 i;
    u32 initialFunds;
    s32 supplyCost;
    s32 repairCost;
    s8 repairBonus;
    u8 isPaid;

    if (FindTaskByScript((s32)&gSupplyEffectTask) != NO_TASK)
        return;

    for (i = gTasks[gCurrentTask].work.propertyRepair.unitIndex; i <= LAST_UNIT_INDEX; i++)
    {
        unit = &gUnits[gActiveArmyUnitBase + i];
        if (unit->type == 0)
            continue;
        if (unit->flags & (UNIT_FLAG_ACTED | UNIT_FLAG_CARRIED))
            continue;
        if (TERRAIN_OWNER(gMap->terrain[gMap->rowOffsets[unit->y] + unit->x]) != gActivePlayerOwnerBits)
            continue;
        /* Can this terrain service this type of unit? */
        if (gUnitStats[unit->type]
                .isServicedOnTerrain[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[unit->y] + unit->x])]
            == 0)
            continue;

        if (gMap->drawnVision[gMap->rowOffsets[unit->y] + unit->x] == 0)
        {
            RefillUnitAmmo(unit, 0);
            RefillUnitFuel(unit, 0);
            repairBonus = CO_EFFECTS(gActivePlayer).unitModifiers[unit->type]->repairBonus;
            RepairUnit(unit, repairBonus + (CO_EFFECTS(gActivePlayer).repairBonus + BASE_REPAIR),
                       1 - gGameState.noRepairProperty);
        }
        else
        {
            initialFunds = gPlayers[gActivePlayer].funds;
            supplyCost = RefillUnitAmmo(unit, 0);
            supplyCost += RefillUnitFuel(unit, 0);
            repairBonus = CO_EFFECTS(gActivePlayer).unitModifiers[unit->type]->repairBonus;
            repairCost = RepairUnit(unit, repairBonus + (CO_EFFECTS(gActivePlayer).repairBonus + BASE_REPAIR),
                                    1 - gGameState.noRepairProperty);
            if (supplyCost != 0 || repairCost != 0)
            {
                isPaid = 0;
                if (repairCost != 0)
                {
                    /* The effect takes the price from the funds again, little by little */
                    isPaid = 1;
                    gPlayers[gActivePlayer].funds = initialFunds;
                    supplyCost = 0;
                }
                position.value.cell.x = unit->x;
                position.value.cell.y = unit->y;
                StartSupplyEffect(&position, gActivePlayer, repairCost + supplyCost, isPaid);
                gTasks[gCurrentTask].work.propertyRepair.unitIndex = i + 1;
                break;
            }
        }
    }

    if (i == LAST_UNIT_INDEX + 1)
    {
        ResetPropertyRepairIndex();
        ClearTaskUpdateFunction(gCurrentTask);
    }
}
