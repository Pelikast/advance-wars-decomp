/*
 * Range map: marks the cells a unit can attack from a position, including the CO range bonus
 * of indirect units.
 */

#include "unit.h"
#include "turn.h"
#include "fog.h"
#include "versus.h"
#include "ai.h"

/*
 * Marks on the range map the cells that the unit at (x, y) can attack: everything up to its
 * maximum range, including the CO range bonus for indirect units, then unmarks the cells closer
 * than its minimum range.
 */
void MarkAttackableUnitsInRange(s16 x, s16 y, struct Unit *unit)
{
    s32 originX = x;
    s32 originY = y;
    struct UnitStats *unitStatsTable;
    struct UnitStats *maxRangeStats;
    struct UnitStats *minRangeStatsTable;
    struct UnitStats *minRangeStats;
    s32 unitType;
    struct Player *player;
    u8 *coData;
    u8 *unitModifiersBase;
    struct CoUnitModifiers *modifier;
    s32 modifierOffset;
    s32 armyIndex;
    s32 playersAddress;
    u8 maxRangeValue;
    s32 baseRange;
    s32 range;

    unitStatsTable = gUnitStats;
    modifierOffset = unit->type;
    maxRangeStats = &unitStatsTable[modifierOffset];
    if (maxRangeStats->maxRange > 1)
    {
        maxRangeValue = *(vu8 *)&maxRangeStats->maxRange; /* needed to match */
        baseRange = maxRangeValue;
        coData = (u8 *)gCoData;
        modifierOffset <<= 2;
        armyIndex = (s32)(unit - gUnits) >> 6;
        playersAddress = (s32)gPlayers;
        player =
            (struct Player *)(armyIndex * sizeof(struct Player) + playersAddress + sizeof(struct Player));
        modifierOffset += player->coPowerState << 7;
        if (gGameState.coPowerRule != 0)
            modifierOffset += player->co * sizeof(struct CoData);
        else
            modifierOffset += sizeof(struct CoData);
        unitModifiersBase = (u8 *)&((struct CoData *)coData)->effects[0].unitModifiers[0];
        modifier = *(struct CoUnitModifiers **)(unitModifiersBase + modifierOffset);
        range = baseRange + modifier->range;
    }
    else
    {
        range = maxRangeStats->maxRange;
    }
    /* Cast needed to match: the callee takes s32 arguments. */
    ((void (*)(s32, s32, s32, s32))MarkAttackableUnitsInDiamond)(originX, originY, range, 0);
    minRangeStatsTable = gUnitStats;
    unitType = unit->type;
    minRangeStats = &minRangeStatsTable[unitType];
    if (minRangeStats->maxRange != 1)
    {
        MarkAttackableUnitsInDiamond(x, y, minRangeStats->minRange - 1, -1);
    }
}
