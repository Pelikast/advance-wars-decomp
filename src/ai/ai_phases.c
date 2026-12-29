/*
 * AI turn phases: each starter fills the queue with the active army's units that the phase must
 * decide for, sorts it when needed, then gives the decision function and the AI state to run.
 */

#include "unit.h"
#include "link.h"
#include "ai.h"

#define AI_ARMY_SLOT_COUNT 0x40
#define AI_QUEUE_NO_UNIT   0x40 /* queue entry of phases that concern no particular unit */

/* gAiUnitQueue seen as a volatile array: needed to match in SortAiUnitQueue */
struct AiVolatileUnitQueue
{
    vu8 units[AI_ARMY_SLOT_COUNT];
};

#define VOLATILE_UNIT_QUEUE (((struct AiVolatileUnitQueue *)gAiUnitQueue)->units)

enum
{
    AI_ROLE_FOOT_SOLDIER = 1,
    AI_ROLE_TRANSPORT = 2,
    AI_ROLE_SUPPLY = 3,
    AI_ROLE_COMBAT = 4,
    AI_ROLE_INDIRECT = 5,
    AI_ROLE_LANDER = 6
};

enum
{
    AI_STATE_RUN_QUEUE = 2,
    AI_STATE_PRODUCTION = 5
};

/*
 * Lists the active army's units with role 3 that have not acted yet and sets the decision to
 * supply a unit in reach to run for each of them.
 */
void StartAiSupplyPhase(void)
{
    int i;

    gAiUnitQueuePosition = gAiUnitQueue;
    for (i = gActiveArmyUnitBase + 1; i < gActiveArmyUnitBase + AI_ARMY_SLOT_COUNT; i++)
    {
        if (gUnits[i].type != 0 && !(gUnits[i].flags & UNIT_FLAG_ACTED)
            && gUnitStats[gUnits[i].type].aiRole == AI_ROLE_SUPPLY)
        {
            *gAiUnitQueuePosition++ = i;
        }
    }
    *gAiUnitQueuePosition = 0;
    gAiUnitQueuePosition = gAiUnitQueue;
    gAiDecisionFunction = (void *)&TrySupplyUnitInReach;
    gAiState = AI_STATE_RUN_QUEUE;
}

/*
 * Lists and sorts the active army's units with role 4 (combat units) that have not acted yet, and
 * sets the attack-only decision to run for each; those that do not attack stay available for a
 * later phase.
 */
void StartAiCombatAttackPhase(void)
{
    int i;

    gAiUnitQueuePosition = gAiUnitQueue;
    for (i = gActiveArmyUnitBase + 1; i < gActiveArmyUnitBase + AI_ARMY_SLOT_COUNT; i++)
    {
        if (gUnits[i].type != 0 && !(gUnits[i].flags & UNIT_FLAG_ACTED)
            && gUnitStats[gUnits[i].type].aiRole == AI_ROLE_COMBAT)
        {
            *gAiUnitQueuePosition++ = i;
        }
    }
    *gAiUnitQueuePosition = 0;
    gAiUnitQueuePosition = gAiUnitQueue;
    SortAiUnitQueue(gReverseSort);
    gAiDecisionFunction = (void *)&TryAttackByChance;
    gAiState = AI_STATE_RUN_QUEUE;
}

/*
 * Lists and sorts the active army's Fighters and Bombers that have not acted yet, and sets the
 * decision that attacks when possible and otherwise follows the assigned role.
 */
void StartAiFighterBomberPhase(void)
{
    s32 i;

    gAiUnitQueuePosition = gAiUnitQueue;
    for (i = gActiveArmyUnitBase + 1; i < (s32)(gActiveArmyUnitBase + AI_ARMY_SLOT_COUNT); i++)
    {
        if (gUnits[i].type != 0 && !(gUnits[i].flags & UNIT_FLAG_ACTED)
            && (u32)(u8)(gUnits[i].type - UNIT_FIGHTER) <= 1U)
        {
            *gAiUnitQueuePosition++ = i;
        }
    }
    *gAiUnitQueuePosition = 0;
    gAiUnitQueuePosition = gAiUnitQueue;
    SortAiUnitQueue(gReverseSort);
    gAiDecisionFunction = (void *)&AttackOrRunAiUnitRole;
    gAiState = AI_STATE_RUN_QUEUE;
}

/*
 * Lists and sorts the active army's units with role 5 (probably indirect-fire units) that have
 * not acted yet, and sets the attack-else-role decision to run for each.
 */
void StartAiIndirectAttackPhase(void)
{
    int i;

    gAiUnitQueuePosition = gAiUnitQueue;
    for (i = gActiveArmyUnitBase + 1; i < gActiveArmyUnitBase + AI_ARMY_SLOT_COUNT; i++)
    {
        if (gUnits[i].type != 0 && !(gUnits[i].flags & UNIT_FLAG_ACTED)
            && gUnitStats[gUnits[i].type].aiRole == AI_ROLE_INDIRECT)
        {
            *gAiUnitQueuePosition++ = i;
        }
    }
    *gAiUnitQueuePosition = 0;
    gAiUnitQueuePosition = gAiUnitQueue;
    SortAiUnitQueue(gReverseSort);
    gAiDecisionFunction = (void *)&AttackOrRunAiUnitRole;
    gAiState = AI_STATE_RUN_QUEUE;
}

/*
 * Starts a phase that concerns no unit (the queue holds only the marker 0x40) and sets the
 * decision that resets how many computer units have chosen each own unit as a target.
 */
void StartAiClearTargetCountsPhase(void)
{
    s8 *queue;

    gAiUnitQueuePosition = &gAiUnitQueue;
    queue = (s8 *)&gAiUnitQueue;
    queue[0] = AI_QUEUE_NO_UNIT;
    queue[1] = 0;
    gAiUnitQueuePosition = &gAiUnitQueue;
    gAiDecisionFunction = (void *)((u8 *)&RunAiClearTargetCounts + 1);
    gAiState = AI_STATE_RUN_QUEUE;
}

/*
 * Starts a phase that concerns no unit (the queue holds only the marker 0x40) and decides once
 * whether to use the CO Power.
 */
void StartAiCoPowerPhase(void)
{
    s8 *queue;

    gAiUnitQueuePosition = &gAiUnitQueue;
    queue = (s8 *)&gAiUnitQueue;
    queue[0] = AI_QUEUE_NO_UNIT;
    queue[1] = 0;
    gAiUnitQueuePosition = &gAiUnitQueue;
    gAiDecisionFunction = (void *)((u8 *)&DecideCoPowerUse + 1);
    gAiState = AI_STATE_RUN_QUEUE;
}

/*
 * Lists and sorts the active army's transports (role 2) that have not acted yet, and sets the
 * decision for transports without cargo to run for each.
 */
void StartAiEmptyTransportPhase(void)
{
    int i;

    gAiUnitQueuePosition = gAiUnitQueue;
    for (i = gActiveArmyUnitBase + 1; i < gActiveArmyUnitBase + AI_ARMY_SLOT_COUNT; i++)
    {
        if (gUnits[i].type != 0 && !(gUnits[i].flags & UNIT_FLAG_ACTED)
            && gUnitStats[gUnits[i].type].aiRole == AI_ROLE_TRANSPORT)
        {
            *gAiUnitQueuePosition++ = i;
        }
    }
    *gAiUnitQueuePosition = 0;
    gAiUnitQueuePosition = gAiUnitQueue;
    SortAiUnitQueue(gReverseSort);
    gAiDecisionFunction = (void *)&DecideEmptyTransportAction;
    gAiState = AI_STATE_RUN_QUEUE;
}

/*
 * Lists the active army's foot soldiers (role 1) that have not acted yet, and sets the foot
 * soldier decision to run for each.
 */
void StartAiFootSoldierPhase(void)
{
    int i;

    gAiUnitQueuePosition = gAiUnitQueue;
    for (i = gActiveArmyUnitBase + 1; i < gActiveArmyUnitBase + AI_ARMY_SLOT_COUNT; i++)
    {
        if (gUnits[i].type != 0 && !(gUnits[i].flags & UNIT_FLAG_ACTED)
            && gUnitStats[gUnits[i].type].aiRole == AI_ROLE_FOOT_SOLDIER)
        {
            *gAiUnitQueuePosition++ = i;
        }
    }
    *gAiUnitQueuePosition = 0;
    gAiUnitQueuePosition = gAiUnitQueue;
    gAiDecisionFunction = (void *)&DecideFootSoldierAction;
    gAiState = AI_STATE_RUN_QUEUE;
}

/*
 * Lists and sorts the active army's transports (role 2) that have not acted yet, and sets the
 * unloading decision to run for each.
 */
void StartAiUnloadPhase(void)
{
    int i;

    gAiUnitQueuePosition = gAiUnitQueue;
    for (i = gActiveArmyUnitBase + 1; i < gActiveArmyUnitBase + AI_ARMY_SLOT_COUNT; i++)
    {
        if (gUnits[i].type != 0 && !(gUnits[i].flags & UNIT_FLAG_ACTED)
            && gUnitStats[gUnits[i].type].aiRole == AI_ROLE_TRANSPORT)
        {
            *gAiUnitQueuePosition++ = i;
        }
    }
    *gAiUnitQueuePosition = 0;
    gAiUnitQueuePosition = gAiUnitQueue;
    SortAiUnitQueue(gReverseSort);
    gAiDecisionFunction = (void *)&TryUnloadTransport;
    gAiState = AI_STATE_RUN_QUEUE;
}

/*
 * Lists and sorts the active army's transports (role 2) that have not acted yet, and sets the
 * movement decision for transports with cargo to run for each.
 */
void StartAiLoadedTransportPhase(void)
{
    int i;

    gAiUnitQueuePosition = gAiUnitQueue;
    for (i = gActiveArmyUnitBase + 1; i < gActiveArmyUnitBase + AI_ARMY_SLOT_COUNT; i++)
    {
        if (gUnits[i].type != 0 && !(gUnits[i].flags & UNIT_FLAG_ACTED)
            && gUnitStats[gUnits[i].type].aiRole == AI_ROLE_TRANSPORT)
        {
            *gAiUnitQueuePosition++ = i;
        }
    }
    *gAiUnitQueuePosition = 0;
    gAiUnitQueuePosition = gAiUnitQueue;
    SortAiUnitQueue(gReverseSort);
    gAiDecisionFunction = (void *)&DecideLoadedTransportAction;
    gAiState = AI_STATE_RUN_QUEUE;
}

/*
 * Lists and sorts the active army's units with role 4 (combat units) that have not acted yet, and
 * sets the decision that follows each unit's assigned role to run for each.
 */
void StartAiCombatMovePhase(void)
{
    int i;

    gAiUnitQueuePosition = gAiUnitQueue;
    for (i = gActiveArmyUnitBase + 1; i < gActiveArmyUnitBase + AI_ARMY_SLOT_COUNT; i++)
    {
        if (gUnits[i].type != 0 && !(gUnits[i].flags & UNIT_FLAG_ACTED)
            && gUnitStats[gUnits[i].type].aiRole == AI_ROLE_COMBAT)
        {
            *gAiUnitQueuePosition++ = i;
        }
    }
    *gAiUnitQueuePosition = 0;
    gAiUnitQueuePosition = gAiUnitQueue;
    SortAiUnitQueue(gReverseSort);
    gAiDecisionFunction = (void *)&DecideActionByUnitRole;
    gAiState = AI_STATE_RUN_QUEUE;
}

/*
 * Lists the active army's Landers (role 6) that have not acted yet, and sets the Lander decision
 * to run for each.
 */
void StartAiLanderPhase(void)
{
    int i;

    gAiUnitQueuePosition = gAiUnitQueue;
    for (i = gActiveArmyUnitBase + 1; i < gActiveArmyUnitBase + AI_ARMY_SLOT_COUNT; i++)
    {
        if (gUnits[i].type != 0 && !(gUnits[i].flags & UNIT_FLAG_ACTED)
            && gUnitStats[gUnits[i].type].aiRole == AI_ROLE_LANDER)
        {
            *gAiUnitQueuePosition++ = i;
        }
    }
    *gAiUnitQueuePosition = 0;
    gAiUnitQueuePosition = gAiUnitQueue;
    gAiDecisionFunction = (void *)&DecideLanderAction;
    gAiState = AI_STATE_RUN_QUEUE;
}

/*
 * Lists the active army's APCs that have not acted yet, and sets the decision to supply a unit or
 * move toward one to run for each.
 */
void StartAiApcSupplyPhase(void)
{
    s32 i;

    gAiUnitQueuePosition = gAiUnitQueue;
    for (i = gActiveArmyUnitBase + 1; i < (s32)(gActiveArmyUnitBase + AI_ARMY_SLOT_COUNT); i++)
    {
        if (gUnits[i].type != 0)
        {
            if (!(gUnits[i].flags & UNIT_FLAG_ACTED))
            {
                if (gUnits[i].type == UNIT_APC)
                {
                    *gAiUnitQueuePosition++ = i;
                }
            }
        }
    }
    *gAiUnitQueuePosition = 0;
    gAiUnitQueuePosition = gAiUnitQueue;
    gAiDecisionFunction = (void *)&DecideApcSupplyAction;
    gAiState = AI_STATE_RUN_QUEUE;
}

/* Sets the computer player state to production of units. */
void StartAiProductionPhase(void)
{
    gAiState = AI_STATE_PRODUCTION;
}

/*
 * Sorts the computer player's list of units to decide for by the movement points of their unit
 * type, highest first if sortOrder is 0, otherwise lowest first.
 */
void SortAiUnitQueue(s32 sortOrder)
{
    int i, k, n;
    u8 scratchValue;
    u8 queuedUnit;
    struct Unit *unit;

    for (i = 0; VOLATILE_UNIT_QUEUE[i] != 0; i++)
    {
        unit = &gUnits[VOLATILE_UNIT_QUEUE[i]];
        gAiScratchList[i] = gUnitStats[unit->type].movementPoints;
    }
    if (i > 1)
    {
        n = i;
        for (i = 0; i <= n - 2; i++)
        {
            for (k = n - 2; k >= i; k--)
            {
                if (sortOrder == 0 ? gAiScratchList[k] < gAiScratchList[k + 1]
                                   : gAiScratchList[k] > gAiScratchList[k + 1])
                {
                    scratchValue = gAiScratchList[k];
                    gAiScratchList[k] = gAiScratchList[k + 1];
                    gAiScratchList[k + 1] = scratchValue;
                    queuedUnit = VOLATILE_UNIT_QUEUE[k];
                    VOLATILE_UNIT_QUEUE[k] = VOLATILE_UNIT_QUEUE[k + 1];
                    VOLATILE_UNIT_QUEUE[k + 1] = queuedUnit;
                }
            }
        }
    }
}
