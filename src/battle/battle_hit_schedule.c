/*
 * Battle hit schedule: which figures of the combat animation are struck, how many hits each
 * group of hits stands for, when each group lands, and sorting the hits by time.
 */

#include "battle.h"

#define FIGURES_PER_SIDE  5
#define FORMATION_SPECIAL 1    /* formationKind of the units that use their own table of figures */
#define NO_FIGURE         0xFF /* entry of struckFigures not used yet */

/*
 * Layout of the hit order tables: the figures of each side, in the order in which they are struck.
 * The loops set their pointer to a table at each turn: needed to match.
 */
struct FigureHitOrder
{
    s32 figures[2][FIGURES_PER_SIDE];
};

/* Size in bytes of one side of the battle hit schedule. */
#define BATTLE_HIT_SCHEDULE_SIZE 0x6C

/* One side of the planned losses, as seen through gBattleHitTargets. */
struct BattleLossSide
{
    u16 unk0;
    u16 targets[12];
    u16 times[41];
};

struct BattleLossWork
{
    struct BattleLossSide side[2];
};

#define HIT_TARGETS ((struct BattleLossWork *)((u8 *)gBattleHitTargets - 2))

/* Impact of a hit on a figure. */
struct BattleImpactFigure
{
    u16 times[7];
    u16 ids[65];
};

/* Number of hits of each group for each side. */
extern u16 gBattleHitCounts[];

/* Delay added to each group of hits, by timing kind. */
extern u16 gBattleHitDelays[][5];

/* Positions on the combat screen: x then y of the five figures of side 0, then those of side 1. */
extern u16 gBattleFigurePositions[];

/* Targets and times of the planned losses of each side: 54 u16 per side. */
extern u16 gBattleHitTargets[][54];

/* Times at which the impacts on figures are shown. */
extern struct BattleImpactFigure gBattleImpactFigures[];

/* Offsets applied to the hits of a side, by timing kind. */
extern u16 gBattleTimingOffsets[][5];

/* One side of the planned losses, seen as an array of 54 u16. */
struct BattleLossEntry
{
    u16 unk0;
    u16 a[12];
    u16 b[41];
};

struct BattleLossEntryArray
{
    struct BattleLossEntry e[4];
};

#define ARR ((struct BattleLossEntryArray *)((u8 *)gBattleHitTargets - 2))

/*
 * Plans the groups of hits that one side receives in the combat animation: which of its five
 * figures are struck, how many hits each group stands for, and when each one lands.
 */
void ScheduleBattleHits(u16 groupCount, u16 side)
{
    u16 struckCount = 0;
    u16 i;
    u16 j;
    u16 figure;
    u16 *hitTimes;
    struct FigureHitOrder *hitOrder;
    struct FigureHitOrder *specialHitOrder;

    if (groupCount == 0)
        return;

    switch (gBattleUnitInfo[figure = gBattleSides[side][SIDE_UNIT_TYPE]].formationKind)
    {
    case FORMATION_SPECIAL:
        /* without effect, needed to match */
        if (side > 5)
            j = 1;
        else
            i = 2;
        i = struckCount;
        do
        {
            specialHitOrder = (struct FigureHitOrder *)gBattleSpecialFigureHitOrder;
            figure = specialHitOrder->figures[side][i];
            gBattleHitSchedule[side].struckFigures[struckCount] = figure;
            struckCount++;
            if (struckCount == groupCount)
            {
                /* the last group always strikes the main figure */
                gBattleHitSchedule[side].struckFigures[groupCount - 1] = gBattleMainFigure[side];
                goto figuresChosen; /* needed to match */
            }
            i++;
        } while (i < FIGURES_PER_SIDE);
        break;
    default:
        /* first the figures that lose HP */
        for (i = 0; i < FIGURES_PER_SIDE; i++)
        {
            hitOrder = (struct FigureHitOrder *)gBattleFigureHitOrder;
            figure = hitOrder->figures[side][i];
            if (gBattleFigures[side].figures[figure].hpAfter != gBattleFigures[side].figures[figure].hpBefore)
            {
                gBattleHitSchedule[side].struckFigures[struckCount] = figure;
                do
                {
                    struckCount++;
                } while (0); /* needed to match */
            }
        }
        /* then others, until every group has its figure */
        if (groupCount > struckCount)
        {
            for (j = 0; j < FIGURES_PER_SIDE; j++)
            {
                figure = gBattleFigureHitOrder[side * FIGURES_PER_SIDE + j];
                if (gBattleHitSchedule[side].struckFigures[figure] == NO_FIGURE)
                {
                    gBattleFigures[side].figures[figure].x =
                        gBattleFigurePositions[side * FIGURES_PER_SIDE * 2 + figure * 2];
                    gBattleFigures[side].figures[figure].y =
                        gBattleFigurePositions[side * FIGURES_PER_SIDE * 2 + figure * 2 + 1];
                    gBattleHitSchedule[side].struckFigures[struckCount] = figure;
                    struckCount++;
                    if (struckCount == groupCount)
                        break;
                }
            }
        }
        break;
    }

figuresChosen:
    if (struckCount > groupCount)
    {
        /* one hit for each group, the last one takes the rest */
        for (i = 0; i < groupCount; i++)
            gBattleHitSchedule[side].groupHitCounts[i] = 1;
        i--;
        gBattleHitSchedule[side].groupHitCounts[i] += struckCount - groupCount;
    }
    else
    {
        for (i = 0; i < groupCount; i++)
            gBattleHitSchedule[side].groupHitCounts[i] = 1;
    }

    hitTimes = gBattleHitTimeTables[gBattleTimingKinds[gBattleAttackerSide]];
    for (j = 0; j < groupCount; j++)
    {
        gBattleHitSchedule[side].groupTimes[j] =
            hitTimes[gBattleHitTimeRows[side * 2 + gBattleAttackerSide] * 5 + j]
            + gBattleHitDelays[gBattleTimingKinds[side ^ 1]][0];
    }
    SortBattleHitsByTime(side);
}

/*
 * Plans the destruction of figures on side a1 in the combat animation, from the number of hits
 * (a0) and of losses (a2), and sets the time of each one, matched to the impact on the same
 * figure.
 */
void ScheduleBattleLosses(u16 hitCount, u16 side, u16 lossCount)
{
    u16 i, k;
    u16 *sb;

    if (lossCount == 0)
        return;
    lossCount = ((u16 (*)(u16))SelectDestroyedFigures)(lossCount);
    SpreadLossesOverHits(hitCount, side, lossCount);
    sb = gBattleHitTimeTables[gBattleTimingKinds[gBattleAttackerSide]];
    for (i = 0; i < lossCount; i++)
        HIT_TARGETS->side[side].times[i] = sb[gBattleHitTimeRows[side * 2 + gBattleAttackerSide] * 5 + i]
                                           + gBattleTimingOffsets[gBattleTimingKinds[side ^ 1]][4];
    for (i = 0; i < lossCount; i++)
        for (k = 0; k < 5; k++)
            if (HIT_TARGETS->side[side].targets[i] == gBattleImpactFigures[side].ids[k])
                HIT_TARGETS->side[side].times[i] = gBattleImpactFigures[side].times[k]
                                                   - gBattleTimingOffsets[gBattleTimingKinds[side ^ 1]][3]
                                                   + gBattleTimingOffsets[gBattleTimingKinds[side ^ 1]][4];
    SortBattleHitsByTime(side);
}

/*
 * Gives one loss to each hit on side arg1 and adds any excess of losses (arg2) over hits (arg0) to
 * the last one.
 */
void SpreadLossesOverHits(u16 hitCount, u16 side, u16 lossCount)
{
    u16 i;
    u16 j;
    s32 off;

    if (lossCount > hitCount)
    {
        for (i = 0; i < hitCount; i++)
        {
            gBattleHitSchedule[side].groupHitCounts[i] = 1;
        }
        j = i - 1;
        gBattleHitSchedule[side].groupHitCounts[j] += lossCount - hitCount;
    }
    else
    {
        for (i = 0; i < lossCount; i++)
        {
            off = side * BATTLE_HIT_SCHEDULE_SIZE;
            *(u16 *)(((s32)gBattleHitCounts + off) + i * 2) = 1;
        }
    }
}

/*
 * Lists the figures of a side that are present before the attack and gone after it, up to
 * lossCount of them. Returns lossCount, or 0 or 1 for units whose only figure is the main one.
 */
u16 SelectDestroyedFigures(u16 lossCount, u16 side)
{
    u16 count = 0;
    u16 i = 0;
    u16 figure;
    struct FigureHitOrder *hitOrder;

    if (gBattleUnitInfo[figure = gBattleSides[side][SIDE_UNIT_TYPE]].formationKind == FORMATION_SPECIAL)
    {
        figure = gBattleMainFigure[side];
        lossCount = 0;
        if (gBattleFigures[side].figures[figure].hpAfter == 0
            && gBattleFigures[side].figures[figure].hpBefore != 0)
        {
            gBattleHitSchedule[side].struckFigures[count] = figure;
            lossCount = 1;
        }
    }
    else
    {
        while (count != lossCount)
        {
            hitOrder = (struct FigureHitOrder *)gBattleFigureHitOrder;
            figure = hitOrder->figures[side][i];
            if (gBattleFigures[side].figures[figure].hpAfter == 0
                && gBattleFigures[side].figures[figure].hpBefore != 0)
            {
                gBattleHitTargets[side][count] = figure;
                count++;
            }
            i++;
            if (i == FIGURES_PER_SIDE)
                count = lossCount; /* no figure left: ends the loop */
        }
    }
    return lossCount;
}

/*
 * Sorts the planned hits of side arg0 by time, moving equal times apart by one and keeping the
 * target figures matched.
 */
void SortBattleHitsByTime(u16 side)
{
    u16 i, j;
    u16 a, b;

    for (i = 0; i < 4; i++)
    {
        for (j = 0; j < 4; j++)
        {
            a = ARR->e[side].b[j];
            b = ARR->e[side].b[j + 1];
            if (a != 0xFF && b != 0xFF)
            {
                if (a == b)
                {
                    ARR->e[side].b[j + 1] = b + 1;
                    b = ARR->e[side].b[j + 1];
                }
                if (a > b)
                {
                    ARR->e[side].b[j + 1] = a;
                    ARR->e[side].b[j] = b;
                    a = ARR->e[side].a[j];
                    b = ARR->e[side].a[j + 1];
                    ARR->e[side].a[j + 1] = a;
                    ARR->e[side].a[j] = b;
                }
            }
        }
    }
}
