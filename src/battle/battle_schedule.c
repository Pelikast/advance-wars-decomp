/*
 * Schedules the combat animation: prepares both sides and their figures, then plans the shots,
 * impacts, hits and losses.
 */

#include "turn.h"
#include "battle.h"
#include "ai.h"

enum
{
    BATTLE_UNIT_DIVED_SUBMARINE = 0x11,
    BATTLE_UNIT_SUBMARINE = 0x17
};

/* Figure number in a shot order table, followed by a value not used here. */
struct BattleFigureFireOrder
{
    u16 figure;
    u16 unk02;
};

extern u16 gBattleArmyGraphicsIds[];
extern u16 gBattleFinalHp[2];
extern u16 gBattleFireDelays2[];
extern u16 gBattleFireTimeRows[];
extern struct BattleFireOrder gBattleFireOrder[];
extern struct BattleFigureFireOrder gBattleFigureFireOrder[];
extern u16 gBattleSideWeapons[][8];

extern u16 gBattleRightFireOrder[];

extern u16 gBattleImpactDelays[][5];

/* Indexed access to a field of a battle side, as a plain u16 table. */
#define BATTLE_SIDE(side, index) (gBattleSides[side][index])

/*
 * Hit effect of each hit, by side. The two sides are one struct BattleHitSchedule apart: this is
 * probably the effectKinds field of gBattleHitSchedule.
 */
struct BattleHitEffectKinds
{
    struct
    {
        u16 values[5];
        u8 filler0A[sizeof(struct BattleHitSchedule) - 5 * sizeof(u16)];
    } sides[2];
};

#define HIT_EFFECT_KINDS ((struct BattleHitEffectKinds *)gBattleHitEffectKinds)

/* Order in which the figures of each side are struck. */
struct BattleFigureHitOrder
{
    s32 figures[2][5];
};

#define FIGURE_HIT_ORDER         ((struct BattleFigureHitOrder *)gBattleFigureHitOrder)
#define SPECIAL_FIGURE_HIT_ORDER ((struct BattleFigureHitOrder *)gBattleSpecialFigureHitOrder)

/*
 * Prepares the combat animation from the settings of both sides: terrain and its owner, army, unit
 * type, HP converted to 0-10, figures, then the timing of shots, impacts, hits and losses.
 */
void PrepareBattleAnimation(void)
{
    u16 terrain0;
    u16 terrain1;

    terrain0 = gBattleSides[0][SIDE_TERRAIN];
    terrain1 = gBattleSides[1][SIDE_TERRAIN];
    gBattleSides[0][SIDE_TERRAIN] = TERRAIN_TYPE(terrain0);
    gBattleSides[1][SIDE_TERRAIN] = TERRAIN_TYPE(terrain1);

    gBattleTerrainOwnerColors[0] = TERRAIN_OWNER(terrain0) ? gPlayers[TERRAIN_OWNER(terrain0) >> 5].army : 0;
    gBattleTerrainOwnerColors[1] = TERRAIN_OWNER(terrain1) ? gPlayers[TERRAIN_OWNER(terrain1) >> 5].army : 0;

    gBattlePanelColors[0] = gBattleSides[0][SIDE_ARMY];
    gBattlePanelColors[1] = gBattleSides[1][SIDE_ARMY];
    gBattleSides[0][SIDE_ARMY] = gBattleArmyGraphicsIds[gBattleSides[0][SIDE_ARMY]];
    gBattleSides[1][SIDE_ARMY] = gBattleArmyGraphicsIds[gBattleSides[1][SIDE_ARMY]];

    if (gBattleStateFlags.isStaged)
    {
        if (gBattleSides[0][SIDE_UNIT_TYPE] == 0x12)
            gBattleSides[0][SIDE_UNIT_TYPE] = 3;
        if (gBattleSides[1][SIDE_UNIT_TYPE] == 0x12)
            gBattleSides[1][SIDE_UNIT_TYPE] = 3;
    }
    if (gBattleSides[0][SIDE_UNIT_TYPE] == BATTLE_UNIT_SUBMARINE
        && (gBattleUnits[0]->flags & UNIT_FLAG_DIVED))
        gBattleSides[0][SIDE_UNIT_TYPE] = BATTLE_UNIT_DIVED_SUBMARINE;
    if (gBattleSides[1][SIDE_UNIT_TYPE] == BATTLE_UNIT_SUBMARINE
        && (gBattleUnits[1]->flags & UNIT_FLAG_DIVED))
        gBattleSides[1][SIDE_UNIT_TYPE] = BATTLE_UNIT_DIVED_SUBMARINE;

    if (gBattleSides[0][SIDE_HP] != gBattleSides[0][SIDE_FINAL_HP])
        gBattleCoPortraits[0].isHpUnchanged = 0;
    if (gBattleSides[1][SIDE_HP] != gBattleSides[1][SIDE_FINAL_HP])
        gBattleCoPortraits[1].isHpUnchanged = 0;

    gBattleAttackKinds[0] =
        gBattleUnitInfo[gBattleSides[0][SIDE_UNIT_TYPE]].weaponKinds[gBattleSides[0][SIDE_WEAPON]];
    gBattleAttackKinds[1] =
        gBattleUnitInfo[gBattleSides[1][SIDE_UNIT_TYPE]].weaponKinds[gBattleSides[1][SIDE_WEAPON]];

    gBattleGaugeValues[0] = gBattleSides[0][SIDE_HP];
    gBattleGaugeValues[1] = gBattleSides[1][SIDE_HP];

    gBattleSides[0][SIDE_HP] = DISPLAYED_HP(gBattleSides[0][SIDE_HP]);
    gBattleSides[1][SIDE_HP] = DISPLAYED_HP(gBattleSides[1][SIDE_HP]);
    gBattleFinalHp[0] = gBattleSides[0][SIDE_FINAL_HP];
    gBattleFinalHp[1] = gBattleSides[1][SIDE_FINAL_HP];
    gBattleSides[0][SIDE_FINAL_HP] = DISPLAYED_HP(gBattleSides[0][SIDE_FINAL_HP]);
    gBattleSides[1][SIDE_FINAL_HP] = DISPLAYED_HP(gBattleSides[1][SIDE_FINAL_HP]);

    InitBattleFigures(gBattleSides[0][SIDE_HP], gBattleSides[0][SIDE_FINAL_HP], 0);
    InitBattleFigures(gBattleSides[1][SIDE_HP], gBattleSides[1][SIDE_FINAL_HP], 1);

    SetBattleTimingKind(0, gBattleAttackerSide);
    SetBattleTimingKind(1, gBattleAttackerSide);

    ScheduleBattleFire(gBattleAttackKinds[0], gBattleAttackKinds[1]);
    ScheduleBattleImpacts(gBattleAttackKinds[0], gBattleAttackKinds[1]);
    ScheduleBattleHitsAndLosses(gBattleAttackKinds[0], gBattleAttackKinds[1]);

    if (BATTLE_SIDE(gBattleAttackerSide ^ 1, 1) == 0x15 && BATTLE_SIDE(gBattleAttackerSide ^ 1, 2) == 1)
        gBattleFire[gBattleAttackerSide ^ 1].fireTimes[0] += 0x20;
}

/*
 * Chooses the timing kind (0 to 3) of a side from its unit type, its weapon's attack kind and
 * whether it is the attacker.
 */
void SetBattleTimingKind(u16 side, u16 attackerSide)
{
    gBattleTimingKinds[side] = 0;
    if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].usesTimingKind3 == 1)
        gBattleTimingKinds[side] = 3;
    if (gBattleAttackKinds[side] == 1)
        gBattleTimingKinds[side] = 1;
    if (gBattleAttackKinds[side] == 2 && attackerSide == side)
        gBattleTimingKinds[side] = 2;
}

/*
 * Counts the figures able to fire on each side (before the attack for the attacker, survivors for
 * the defender) and plans their shots. The arguments are the attack kinds of the two sides.
 */
void ScheduleBattleFire(u16 leftAttackKind, u16 rightAttackKind)
{
    u16 fireCounts[2];
    u16 i;
    u16 j;
    u16 attackerSide;
    u16 *attackerSidePtr;

    fireCounts[0] = 0;
    fireCounts[1] = 0;
    i = 0;
    attackerSidePtr = &gBattleAttackerSide;
    attackerSide = *attackerSidePtr;
    for (; i < 2; i++)
    {
        for (j = 0; j < 5; j++)
        {
            if (attackerSide == i)
            {
                if (gBattleFigures[i].figures[j].hpBefore != 0 && gBattleSideWeapons[i][0] != 0)
                    fireCounts[i]++;
            }
            else
            {
                if (gBattleFigures[i].figures[j].hpAfter != 0 && gBattleSideWeapons[i][0] != 0)
                    fireCounts[i]++;
            }
        }
    }
    if (leftAttackKind == 2 && *attackerSidePtr == 0)
        fireCounts[1] = 0;
    if (rightAttackKind == 2 && *attackerSidePtr == 1)
        fireCounts[0] = 0;
    if (leftAttackKind == 2 && *attackerSidePtr == 1)
        fireCounts[0] = 0;
    if (rightAttackKind == 2 && *attackerSidePtr == 0)
        fireCounts[1] = 0;
    ScheduleBattleSideFire(0, fireCounts[0]);
    ScheduleBattleSideFire(1, fireCounts[1]);
}

/* Plans which figures of a side fire and when, for a given number of shots. */
void ScheduleBattleSideFire(u16 side, u16 shotCount)
{
    u16 i;
    u16 count;
    u16 figure;
    u16 *timeTable;

    count = 0;
    i = 0;
    if (shotCount == 0)
        return;

    if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].formationKind == 1)
    {
        while (count != shotCount)
        {
            figure = gBattleFigureFireOrder[side * 5 + i].figure;
            if (gBattleFigures[side].figures[figure].hpBefore != 0)
            {
                gBattleFireOrder[side].firingFigures[count] = gBattleMainFigure[side];
                count++;
            }
            i++;
            if (i == 5)
                count = shotCount;
        }
    }
    else
    {
        while (count != shotCount)
        {
            figure = gBattleFigureFireOrder[side * 5 + i].figure;
            if (side == gBattleAttackerSide)
            {
                if (gBattleFigures[side].figures[figure].hpBefore != 0)
                {
                    gBattleFireOrder[side].firingFigures[count] = figure;
                    count++;
                }
            }
            else
            {
                if (gBattleFigures[side].figures[figure].hpBefore != 0
                    && gBattleFigures[side].figures[figure].hpAfter != 0)
                {
                    gBattleFireOrder[side].firingFigures[count] = figure;
                    count++;
                }
            }
            i++;
            if (i == 5)
                count = shotCount;
        }
    }

    timeTable = gBattleHitTimeTables[gBattleTimingKinds[gBattleAttackerSide]];
    for (i = 0; i < shotCount; i++)
        gBattleFireOrder[side].fireTimes[i] =
            timeTable[gBattleFireTimeRows[gBattleAttackerSide + side * 2] * 5 + i]
            + gBattleFireDelays2[gBattleTimingKinds[side] * 5];
}

/* Counts the planned shots of each side and plans the matching impacts on the opposite side. */
void ScheduleBattleImpacts(u16 leftAttackKind, u16 rightAttackKind)
{
    u16 impactCounts[2];
    u16 i;
    u16 *sides;
    u16 *counts;
    u16 *rightShots;
    u16 *leftShots;

    impactCounts[0] = 0;
    impactCounts[1] = 0;
    i = 0;
    sides = gBattleSides;
    counts = impactCounts;
    rightShots = gBattleRightFireOrder;
    leftShots = rightShots - 20;
    do
    {
        if (leftShots[i] != 0xff)
            counts[0]++;
        if (rightShots[i] != 0xff)
            counts[1]++;
        i++;
    } while (i <= 4);
    if (leftAttackKind == 2 && gBattleAttackerSide == 0)
        impactCounts[1] = gBattleAttackerSide;
    if (rightAttackKind == 2 && gBattleAttackerSide == 1)
        impactCounts[0] = 0;
    if (leftAttackKind == 2 && gBattleAttackerSide != 0)
        impactCounts[0] = 0;
    if (rightAttackKind == 2 && gBattleAttackerSide != 1)
        impactCounts[1] = 0;
    if (sides[1] == 9 || sides[1] == 0x14)
        impactCounts[0] = 0;
    if (sides[9] == 9 || sides[9] == 0x14)
        impactCounts[1] = 0;
    ScheduleBattleSideImpacts(impactCounts[0], 1);
    ScheduleBattleSideImpacts(impactCounts[1], 0);
}

/*
 * Plans a number of impacts on a side: which figures are struck, when, and a count for each
 * figure that depends on the attack kind of the opponent.
 */
void ScheduleBattleSideImpacts(u16 impactCount, u16 side)
{
    u16 n = 0;
    u16 i = 0;
    u16 figure;
    u16 j;
    u16 *timeTable;
    s32 k;

    if (impactCount == 0)
    {
        gBattleImpacts[side].struckFigures[0] = 0xFF;
        return;
    }
    if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].formationKind == 1)
    {
        for (i = 0; i < 5; i++)
        {
            figure = SPECIAL_FIGURE_HIT_ORDER->figures[side][i];
            gBattleImpacts[side].struckFigures[n] = figure;
            n++;
            if (n == impactCount)
            {
                gBattleImpacts[side].struckFigures[impactCount - 1] = gBattleMainFigure[side];
                gBattleImpacts[side].struckFigures[impactCount] = 0xFF;
                break;
            }
        }
    }
    else
    {
        while (n != impactCount)
        {
            figure = FIGURE_HIT_ORDER->figures[side][i];
            if (gBattleFigures[side].figures[figure].hpBefore != 0)
            {
                gBattleImpacts[side].struckFigures[n] = figure;
                n++;
                gBattleImpacts[side].struckFigures[n] = 0xFF;
            }
            i++;
            if (i == 5)
                i = 0;
        }
    }
    j = 0;
    for (i = 0; i < 5; i++)
    {
        if (gBattleFigures[side].figures[i].hpBefore != 0)
            j++;
    }
    if (impactCount < j)
    {
        for (i = 0; i < 5; i++)
        {
            if (gBattleFigures[side].figures[i].hpAfter == 1)
                gBattleImpacts[side].struckFigures[0] = i;
        }
    }
    i = 0;
    timeTable = gBattleHitTimeTables[gBattleTimingKinds[gBattleAttackerSide]];
    while (gBattleImpacts[side].struckFigures[i] != 0xFF)
    {
        k = i + gBattleHitTimeRows[side * 2 + gBattleAttackerSide] * 5;
        gBattleImpacts[side].impactTimes[i] =
            timeTable[k] + gBattleImpactDelays[gBattleTimingKinds[side ^ 1]][0];
        gBattleImpacts[side].flashCount[i]++;
        i++;
    }
    if (gBattleAttackKinds[side ^ 1] != 1)
    {
        for (i = 0; gBattleImpacts[side].struckFigures[i] != 0xFF; i++)
        {
            for (j = 0; j < 5; j++)
            {
                if (gBattleImpacts[side].struckFigures[i] == j)
                    gBattleImpacts[side].flashCount[j]++;
            }
        }
    }
    else
    {
        for (i = 0; gBattleImpacts[side].struckFigures[i] != 0xFF; i++)
        {
            for (j = 0; j < 5; j++)
            {
                if (gBattleImpacts[side].struckFigures[i] == j)
                    gBattleImpacts[side].flashCount[j] = 12;
            }
        }
    }
}

/*
 * Counts shots and destroyed figures on both sides, chooses the hit effects and plans the hits
 * and losses of the combat animation. The arguments are the attack kinds of the two sides.
 */
void ScheduleBattleHitsAndLosses(u16 leftAttackKind, u16 rightAttackKind)
{
    u16 effectKinds[2]; /* by side struck */
    u16 lossCounts[2];
    u16 shotCounts[2];
    u16 attackKinds[2];
    int i;
    int j;
    int isScheduled;
    int attackerSide;

    attackKinds[0] = leftAttackKind;
    attackKinds[1] = rightAttackKind;
    isScheduled = FALSE;
    attackerSide = gBattleAttackerSide;
    do /* needed to match */
    {
        for (i = 0; i < 2; i++)
        {
            shotCounts[i] = 0;
            lossCounts[i] = 0;
        }
    } while (0);
    effectKinds[1] = GetBattleHitEffectKind(0);
    effectKinds[0] = GetBattleHitEffectKind(1);

    for (i = 0; i < 2; i++)
    {
        for (j = 0; j < 5; j++)
        {
            struct BattleFigure *figures = gBattleFigures[i].figures;
            int value; /* one variable for the three tests: needed to match */
            int side = i;

            value = figures[j].hpBefore;
            if (value != 0)
            {
                value = figures[j].hpAfter;
                if (value == 0)
                    lossCounts[i]++;
            }
            value = gBattleFireOrder[i].firingFigures[j];
            if (value != 0xFF)
                shotCounts[i]++;
            HIT_EFFECT_KINDS->sides[side].values[j] = effectKinds[i];
        }
    }
    for (i = 0; i < 2; i++)
    {
        for (j = 0; j < 5; j++)
        {
            gBattleHitSchedule[i].animations[j] = gBattleHitEffects[effectKinds[i]].animations[i];
            gBattleHitSchedule[i].secondAnimations[j] = gBattleHitEffects[effectKinds[i]].secondAnimations[i];
        }
    }

    if (attackKinds[attackerSide] == 2)
    {
        isScheduled = TRUE;
        lossCounts[attackerSide] = 0;
        ((void (*)(u16, u16, u16, u16, u16))ScheduleBattleHits)(shotCounts[attackerSide], attackerSide ^ 1,
                                                                lossCounts[attackerSide ^ 1], 2,
                                                                effectKinds[attackerSide]);
    }
    if (!isScheduled)
    {
        ScheduleBattleSideHitsOrLosses(0, shotCounts[0], lossCounts[1], effectKinds[1]);
        ScheduleBattleSideHitsOrLosses(1, shotCounts[1], lossCounts[0], effectKinds[0]);
    }
    if (attackKinds[attackerSide] == 2)
        lossCounts[attackerSide] = 0;
    if (attackKinds[attackerSide ^ 1] == 2)
        lossCounts[attackerSide] = 0;
}

/*
 * Returns the index of the hit effect caused by one side, from its weapon and unit type and from
 * the opponent's terrain and unit type.
 */
u16 GetBattleHitEffectKind(u16 arg0)
{
    u16 unitType;
    u16 off = 0;

    if (BATTLE_SIDE(arg0, 2) == 1 && gBattleUnitInfo[BATTLE_SIDE(arg0, 1)].weapon1HitEffect != 0)
    {
        if (BATTLE_SIDE(arg0 ^ 1, 3) == 2 || gBattleUnitInfo[BATTLE_SIDE(arg0 ^ 1, 1)].movementClass == 2)
        {
            off = 0xC;
        }
        else
        {
            off = 4;
        }
        unitType = BATTLE_SIDE(arg0, 1);
        return gBattleUnitInfo[unitType].weapon1HitEffect + off;
    }
    unitType = BATTLE_SIDE(arg0 ^ 1, 1);
    return gBattleUnitInfo[unitType].targetHitEffect + off;
}

/*
 * Plans the effects of one side's shots on the opponent, which loses some figures: hit by hit for
 * certain main weapons, otherwise only the destruction of figures.
 */
void ScheduleBattleSideHitsOrLosses(u16 arg0, u16 arg1, u16 arg2, u16 arg3)
{
    if (BATTLE_SIDE(arg0, 2) == 1)
    {
        if (gBattleUnitInfo[BATTLE_SIDE(arg0, 1)].weapon1HitEffect == 4
            || gBattleUnitInfo[BATTLE_SIDE(arg0, 1)].weapon1HitEffect == 6
            || gBattleUnitInfo[BATTLE_SIDE(arg0, 1)].weapon1HitEffect == 1
            || gBattleUnitInfo[BATTLE_SIDE(arg0, 1)].weapon1HitEffect == 7)
        {
            ((void (*)(u16, u16, u16, u16, u16))ScheduleBattleHits)(arg1, arg0 ^ 1, arg2, 2, arg3);
            return;
        }
        ScheduleBattleLosses(arg1, arg0 ^ 1, arg2);
        return;
    }
    ScheduleBattleLosses(arg1, arg0 ^ 1, arg2);
}
