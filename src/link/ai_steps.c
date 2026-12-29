/*
 * Link AI helpers: check whether the selected unit's move is already stored,
 * and queue the active army's idle units that can try to capture a property.
 */

#include "unit.h"
#include "link.h"
#include "ai.h"

#define UNITS_PER_ARMY   64
#define AI_STATE_CAPTURE 2

/* Returns 1 if the selected unit's move has already been written in the action message. */
s32 IsLinkMoveStored(void)
{
    if (gIsLinkMoveStored == 1)
        return 1;
    return 0;
}

/*
 * Step of the computer player: lists the units of the active army that can still act and whose
 * type data has aiRole equal to 1, sorts the list and sets property capture as the decision.
 */
void QueueUnitsForCapture(void)
{
    int unitNumber;

    gAiUnitQueuePosition = gAiUnitQueue;
    for (unitNumber = gActiveArmyUnitBase + 1; unitNumber < gActiveArmyUnitBase + UNITS_PER_ARMY;
         unitNumber++)
    {
        if (gUnits[unitNumber].type != 0 && !(gUnits[unitNumber].flags & UNIT_FLAG_ACTED)
            && gUnitStats[gUnits[unitNumber].type].aiRole == 1)
        {
            *gAiUnitQueuePosition++ = unitNumber;
        }
    }
    *gAiUnitQueuePosition = 0;
    gAiUnitQueuePosition = gAiUnitQueue;
    SortAiUnitQueue(gReverseSort);
    /* The low bit marks the Thumb entry point of the decision function. */
    gAiDecisionFunction = (u8 *)&TryCaptureProperty + 1;
    gAiState = AI_STATE_CAPTURE;
}
