/*
 * Unit upkeep and day-start tasks: supply and repair from APCs and properties, daily fuel
 * consumption, unit destruction and CO panel task handling.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "editor.h"
#include "ai.h"

/* Maximum unit number used by one army. */
#define MAX_UNITS_PER_ARMY 50

extern u8 gCoPanelTask;
extern u8 gDailySupplyTask;
extern u8 gDailyFuelTask;
extern volatile u8 gUnitDestructionTask;

/* Low bits of a unit index in the unit table select its army: 64 places per army. */
#define ARMY_UNIT_BASE_MASK 0xC0

/* Base index in the unit table of the army a unit belongs to. */
#define UNIT_ARMY_BASE(unit) (((unit) - gUnits) & ARMY_UNIT_BASE_MASK)

/* Number of the player who owns a unit. */
#define UNIT_OWNER(unit) ((((unit) - gUnits) >> 6) + 1)

/* Unit flags of campaign key units: losing such a unit loses the battle. */
#define UNIT_FLAG_DEFEAT_ON_LOSS      0x40 /* losing this unit ends the battle at once */
#define UNIT_FLAG_DEFEAT_ON_LAST_LOSS 0x80 /* losing the last unit with this flag ends the battle */

/* A cell position keeps its row in the high half of the packed value. */
#define CELL_ROW_SHIFT 16

/*
 * Returns 1 if map cell (x, y) holds a unit of the army in turn whose type can supply its
 * neighbours (APC).
 */
u8 IsSupplyUnitAt(s16 x, s16 y)
{
    struct Unit *unit;

    unit = &gUnits[gMap->units[gMap->rowOffsets[y] + x]];
    if (gActiveArmyUnitBase == ((unit - gUnits) & 0xc0))
    {
        if (CanUnitSupply(unit))
            return 1;
    }
    return 0;
}

/*
 * Returns 1 if the unit is of a type that can be supplied and one of the four neighbouring cells
 * holds a supply unit of the army in turn.
 */
u16 IsNextToSupplyUnit(struct Unit *unit)
{
    if (gUnitTypeCanBeSupplied[unit->type] != 0)
    {
        if (unit->x != 0 && (((s32 (*)(u32, u32))IsSupplyUnitAt)(unit->x - 1, unit->y) << 16) != 0)
            return 1;
        if (unit->y != 0 && (((s32 (*)(u32, u32))IsSupplyUnitAt)(unit->x, unit->y - 1) << 16) != 0)
            return 1;
        if ((s32)unit->x < (s32)gMap->width - 1
            && (((s32 (*)(u32, u32))IsSupplyUnitAt)(unit->x + 1, unit->y) << 16) != 0)
            return 1;
        if ((s32)unit->y < (s32)gMap->height - 1
            && (((s32 (*)(u32, u32))IsSupplyUnitAt)(unit->x, unit->y + 1) << 16) != 0)
            return 1;
    }
    return 0;
}

/*
 * Refills the ammo and fuel of a unit without charging the player; returns the total cost it would
 * have had, 0 if nothing was needed.
 */
s32 ResupplyUnit(struct Unit *unit)
{
    s32 ammoCost;

    ammoCost = RefillUnitAmmo(unit, 0);
    return ammoCost + RefillUnitFuel(unit, 0);
}

/*
 * Refills the ammo and fuel of every unit carried by a transport without charging the player;
 * returns the total cost it would have had.
 */
s32 ResupplyCargo(struct Unit *unit)
{
    s32 total = 0;
    u8 i;

    for (i = 0; i < gUnitStats[unit->type].transportRules->capacity; i++)
    {
        if (unit->cargo[i] != 0)
        {
            total += RefillUnitAmmo(&gUnits[unit->cargo[i]], 0);
            total += RefillUnitFuel(&gUnits[unit->cargo[i]], 0);
        }
    }
    return total;
}

/*
 * Calls refill function arg1 on a unit; if its cell is visible and something was refilled, starts
 * the supply effect there and returns 1, otherwise returns 0.
 */
u8 ResupplyUnitWithEffect(struct Unit *unit, s32 (*refill)(struct Unit *))
{
    s32 index;
    s32 cost;
    struct CellPosition position;
    u8 *player;

    index = gMap->rowOffsets[unit->y] + unit->x;
    if (gMap->drawnVision[index] != 0)
    {
        player = (u8 *)&gActivePlayer;
        cost = refill(unit);
        if (cost != 0)
        {
            position.value.packed = (unit->y << CELL_ROW_SHIFT) | unit->x;
            StartSupplyEffect(&position, *player, cost, 0);
            return 1;
        }
        return 0;
    }
    refill(unit);
    return 0;
}

/*
 * Task step that goes through the units of the army in turn, one supply effect at a time,
 * refilling a Cruiser's cargo and the units next to a supply unit.
 */
void UpdateDailySupply(void)
{
    u16 i;
    struct Unit *unit;

    if (FindTaskByScript(&gSupplyEffectTask) == -1)
    {
        i = gTasks[gCurrentTask].work.dailySupply.unitIndex;
        while ((u32)i <= MAX_UNITS_PER_ARMY)
        {
            unit = &gUnits[gActiveArmyUnitBase + i];
            if (unit->type != 0 && (unit->flags & (UNIT_FLAG_ACTED | UNIT_FLAG_CARRIED)) == 0)
            {
                if (unit->type == UNIT_CRUISER && ResupplyUnitWithEffect(unit, ResupplyCargo))
                {
                    gTasks[gCurrentTask].work.dailySupply.unitIndex = i + 1;
                    break;
                }
                if (IsNextToSupplyUnit(unit) && ResupplyUnitWithEffect(unit, ResupplyUnit))
                {
                    gTasks[gCurrentTask].work.dailySupply.unitIndex = i + 1;
                    break;
                }
            }
            i++;
        }
        if (i == MAX_UNITS_PER_ARMY + 1)
            ClearTaskUpdateFunction((u8)gCurrentTask);
    }
}

/* Scrolls the map to the cursor position stored for the active player. */
void ScrollMapToActivePlayerPosition(void)
{
    ScrollMapToCell(gPlayers[gActivePlayer].cursorX, gPlayers[gActivePlayer].cursorY);
}

/*
 * Queues the CO panel in mode 0, where it slides away from the cursor; repeated by the CO panel
 * task.
 */
void QueueSlidingCoPanel(void)
{
    QueueCoPanel(0);
}

/* Starts the task that keeps the CO panel on screen. */
void StartCoPanelTask(void)
{
    CreateTaskGetIndex(&gCoPanelTask, 1);
}

/* Ends the task that keeps the CO panel on screen. */
void EndCoPanelTask(void)
{
    EndTaskByScript(&gCoPanelTask);
}

/* Starts the task script that shows the CO panel and supplies the units of the army in turn. */
void StartDailySupply(void)
{
    CreateTaskGetIndex(&gDailySupplyTask, 0);
}

/*
 * Script step that shows the explosion of the unit stored in the current task, removes it with its
 * cargo and refreshes the map; used when a defeated player's units are destroyed.
 */
void ExplodeDefeatedUnit(void)
{
    struct Unit *unit;

    unit = gTasks[gCurrentTask].data;
    CreateUnitExplosion(unit);
    RemoveUnitAndCargo(unit - gUnits);
    RefreshMapUnits();
}

/*
 * Destroys a unit of a defeated player: if it is on board a transport it is removed at once,
 * otherwise the map scrolls to it and the unit destruction task starts.
 */
void DestroyDefeatedUnit(struct Unit *unit)
{
    s16 taskIndex;

    if (unit->type != 0)
    {
        if (unit->flags & UNIT_FLAG_CARRIED)
        {
            RemoveUnitAndCargo(unit - gUnits);
            RefreshMapUnits();
        }
        else
        {
            ScrollMapToCell(unit->x, unit->y);
            taskIndex = CreateTaskGetIndex(&gDefeatedUnitDestructionScript, 0);
            gTasks[taskIndex].data = unit;
        }
    }
}

/*
 * Script step that shows the explosion of the unit stored in the current task, removes it with its
 * cargo and refreshes the map; used for ordinary unit losses.
 */
void ExplodeDestroyedUnit(void)
{
    struct Unit *unit;

    unit = gTasks[gCurrentTask].data;
    CreateUnitExplosion(unit);
    RemoveUnitAndCargo(unit - gUnits);
    RefreshMapUnits();
}

/* Scrolls the map to a unit and starts the task that makes it explode and removes it. */
void StartUnitDestruction(struct Unit *unit)
{
    s16 taskIndex;

    ScrollMapToCell(unit->x, unit->y);
    taskIndex = CreateTaskGetIndex(&gUnitDestructionTask, 0);
    gTasks[taskIndex].data = unit;
}

/*
 * When a unit is lost, marks its owner for defeat if the unit has the flag that loses the battle
 * at once, or if it has the last-unit flag and no other unit of that player with this flag is
 * left.
 */
void CheckDefeatByKeyUnitLoss(struct Unit *unit)
{
    s32 base;
    u16 i;
    struct Unit *other;

    if (unit->flags & UNIT_FLAG_DEFEAT_ON_LOSS)
    {
        gKeyUnitLossPlayer = UNIT_OWNER(unit);
    }
    if (unit->flags & UNIT_FLAG_DEFEAT_ON_LAST_LOSS)
    {
        base = UNIT_ARMY_BASE(unit);
        for (i = base + 1; i < base + MAX_UNITS_PER_ARMY + 1; i++)
        {
            other = &gUnits[i];
            if (other->type != 0 && other != unit && (other->flags & UNIT_FLAG_DEFEAT_ON_LAST_LOSS))
                return;
        }
        gKeyUnitLossPlayer = UNIT_OWNER(unit);
    }
}

/* Sets the unit index of the daily fuel task back to 0. */
void ResetDailyFuelUnitIndex(void)
{
    gTasks[gCurrentTask].work.dailyFuel.unitIndex = 0;
}

/*
 * Task step that takes the daily fuel from each unit of the army in turn and destroys, one at a
 * time, those lost by running out of fuel.
 */
void UpdateDailyFuel(void)
{
    struct Unit *unit;
    s32 lostHp;

    if (FindTaskByScript(&gUnitDestructionTask) == -1)
    {
        while (gTasks[gCurrentTask].work.dailyFuel.unitIndex <= MAX_UNITS_PER_ARMY)
        {
            unit = &gUnits[gTasks[gCurrentTask].work.dailyFuel.unitIndex + gActiveArmyUnitBase];
            if (unit->type != 0 && ConsumeDailyFuel(unit) != 0)
            {
                lostHp = DISPLAYED_HP(unit->hp);
                ((void (*)(void *, s32))ChargeCoPowerFromLostHp)(unit, lostHp);
                StartUnitDestruction(unit);
                return;
            }
            gTasks[gCurrentTask].work.dailyFuel.unitIndex++;
        }
        ClearTaskUpdateFunction((u8)gCurrentTask);
    }
}

/* Starts the task that takes the daily fuel from the units of the army in turn. */
void StartDailyFuelConsumption(void)
{
    CreateTaskGetIndex(&gDailyFuelTask, 0);
}
