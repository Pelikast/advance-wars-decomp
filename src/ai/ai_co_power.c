/*
 * AI use of CO Powers: conditions to activate a power at the start of the turn, after moving, or
 * to repair units, and the choice of the target for a meteor strike.
 */

#include "system.h"
#include "unit.h"
#include "turn.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"

#define REPAIR_HP_LIMIT      90 /* units at or below this HP trigger the repair power */
#define METEOR_RADIUS        2
#define METEOR_TARGET_MIN_HP 10 /* internal HP above one displayed HP */

#define MAX_PLAYERS         4    /* players 1 to 4, one bit each in Player.enemyMask */
#define UNIT_COUNT_PER_ARMY 64   /* places in the unit table of each army */
#define HP_PER_DISPLAYED_HP 10   /* internal HP behind one HP shown on screen */
#define RANGE_MAP_NONE      0xFF /* what a cell of gRangeMap holds when it is out of range */
#define MAX_PLAYERS         4    /* players 1 to 4, one bit each in Player.enemyMask */

#define UNIT_STRUCT_SIZE 12 /* sizeof(struct Unit) */

/*
 * Condition stored in the data of several COs: returns 1 while the computer player is at the very
 * start of its steps (index 0 or 1), which seems to be when it may use the CO Power.
 */
s32 ShouldUsePowerAtTurnStart(void)
{
    if (!((u32)gAiStepIndex > 1U))
        return 1;
    return 0;
}

/*
 * Condition stored in the data of one CO: once the computer player is past step 15, sets the step
 * index back to 1 so that the steps run again and returns 1, which suits a power that lets units
 * act a second time.
 */
s32 ShouldUsePowerAfterMoves(void)
{
    if ((u32)gAiStepIndex > 0xFU)
    {
        gAiStepIndex = 1;
        return 1;
    }
    return 0;
}

/*
 * Condition stored in the data of one CO: at the start of the computer player's steps, returns 1
 * if at least one active unit of the army in turn has 90 HP or less.
 */
s32 ShouldUsePowerToRepair(void)
{
    s32 damagedUnits;
    s32 unitNumber;
    s32 end;
    struct Unit *units;
    struct Unit *unit;
    s32 remaining;

    damagedUnits = 0;
    if ((u32)gAiStepIndex <= 1U)
    {
        unitNumber = gActiveArmyUnitBase + 1;
        end = gActiveArmyUnitBase + UNIT_COUNT_PER_ARMY;
        if (unitNumber < end)
        {
            units = gUnits;
            unit = (struct Unit *)((unitNumber * UNIT_STRUCT_SIZE) + (s32)units);
            remaining = end - unitNumber;
            do
            {
                if (unit->type != 0 && unit->hp <= REPAIR_HP_LIMIT)
                    damagedUnits++;
                unit++;
                remaining--;
            } while (remaining != 0);
        }
        if (damagedUnits != 0)
            return 1;
    }
    return 0;
}

/*
 * Condition stored in the data of one CO, probably Olaf: returns 1 at the start of the computer
 * player's steps if it is not snowing yet, or if the weather mode is fixed or chosen in the rules.
 */
s16 ShouldAiUseSnowPower(void)
{
    if ((u32)gAiStepIndex <= 1U && (gGameState.weather != 1 || (u32)(u8)(gGameState.weatherMode - 2) <= 1U))
        return 1;
    return 0;
}

/*
 * Picks at random one of three ways to choose the meteor target for a player and returns the
 * number of the enemy unit to aim at.
 */
u8 PickMeteorTargetUnit(u16 player)
{
    u8 target;

    target = 0;
    switch (GetRandomNumber() % 3U)
    {
    case 0:
        target = PickMeteorTargetByValue(player);
        break;
    case 1:
        target = PickMeteorTargetByHp(player);
        break;
    case 2:
        target = PickMeteorTargetFavoringIndirectUnits(player);
        break;
    }
    return target;
}

/*
 * Returns the enemy unit of a player around which (2 cells) the units above one displayed HP are
 * worth most, counting HP times cost, with allied units subtracted.
 */
s32 PickMeteorTargetByValue(u16 player)
{
    s32 unitNumber;
    s32 enemyIndex;
    s32 x;
    s32 y;
    u32 targetNumber;
    s32 score;
    s32 bestScore;
    u8 best;
    struct Unit *unit;

    bestScore = 0;
    best = 0;

    for (enemyIndex = 0; enemyIndex < MAX_PLAYERS; enemyIndex++)
    {
        if (!((gPlayers[player].enemyMask >> enemyIndex) & 1))
            continue;

        for (unitNumber = enemyIndex * UNIT_COUNT_PER_ARMY;
             unitNumber < enemyIndex * UNIT_COUNT_PER_ARMY + UNIT_COUNT_PER_ARMY; unitNumber++)
        {
            unit = &gUnits[unitNumber];
            if (unit->type == 0)
                continue;

            score = 0;
            FillRangeMap(RANGE_MAP_NONE);
            FillRangeDiamond(unit->x, unit->y, METEOR_RADIUS, 0);

            for (y = 0; y < gMap->height; y++)
            {
                for (x = 0; x < gMap->width; x++)
                {
                    if (gRangeMap[y][x] < 0)
                        continue;

                    if (gMap->drawnUnits[gMap->rowOffsets[y] + x] == 0)
                        continue;

                    targetNumber = gMap->drawnUnits[gMap->rowOffsets[y] + x];
                    unit = &gUnits[targetNumber];
                    if (unit->hp <= METEOR_TARGET_MIN_HP)
                        continue;

                    /* Cost of the unit per displayed HP. */
                    if (ArePlayersAllied(player, (targetNumber >> 6) + 1) == 1)
                        score -= unit->hp * (u16)((u32)gUnitStats[unit->type].cost / HP_PER_DISPLAYED_HP);
                    else
                        score += unit->hp * (u16)((u32)gUnitStats[unit->type].cost / HP_PER_DISPLAYED_HP);
                }
            }

            if (score > bestScore)
            {
                best = unitNumber;
                bestScore = score;
            }
        }
    }

    return best;
}

/*
 * Returns the enemy unit of a player around which (2 cells) the units above one displayed HP have
 * the highest total HP, with allied units subtracted.
 */
s32 PickMeteorTargetByHp(u16 player)
{
    s32 unitNumber;
    s32 enemyIndex;
    s32 y;
    s32 x;
    s32 score;
    s32 bestScore;
    s32 bestUnitNumber;
    struct Unit *unit;
    struct Unit *target;
    u8 targetNumber;

    bestScore = 0;
    bestUnitNumber = 0;

    for (enemyIndex = 0; enemyIndex < MAX_PLAYERS; enemyIndex++)
    {
        if (!((gPlayers[player].enemyMask >> enemyIndex) & 1))
            continue;

        for (unitNumber = enemyIndex * UNIT_COUNT_PER_ARMY;
             unitNumber < enemyIndex * UNIT_COUNT_PER_ARMY + UNIT_COUNT_PER_ARMY; unitNumber++)
        {
            unit = &gUnits[unitNumber];
            if (unit->type == 0)
                continue;

            score = 0;
            FillRangeMap(RANGE_MAP_NONE);
            FillRangeDiamond(unit->x, unit->y, METEOR_RADIUS, 0);

            for (y = 0; y < gMap->height; y++)
            {
                for (x = 0; x < gMap->width; x++)
                {
                    if (gRangeMap[y][x] < 0)
                        continue;

                    if (gMap->drawnUnits[gMap->rowOffsets[y] + x] == 0)
                        continue;

                    targetNumber = gMap->drawnUnits[gMap->rowOffsets[y] + x];

                    target = &gUnits[targetNumber];
                    if (target->hp <= METEOR_TARGET_MIN_HP)
                        continue;

                    if (((u8 (*)(u16, s32))ArePlayersAllied)(player, (targetNumber >> 6) + 1) == 1)
                        score -= target->hp;
                    else
                        score += target->hp;
                }
            }

            if (score > bestScore)
            {
                bestUnitNumber = (u8)unitNumber;
                bestScore = score;
            }
        }
    }

    return bestUnitNumber;
}

/*
 * Same choice as by value (HP times cost within 2 cells, allies subtracted), but units that can
 * fire from a distance count double.
 */
s32 PickMeteorTargetFavoringIndirectUnits(u16 player)
{
    s32 unitNumber;
    s32 enemyIndex;
    s32 y;
    s32 x;
    s32 bestScore = 0;
    s32 bestUnitNumber = 0;
    s32 score;
    u8 targetNumber;
    s32 multiplier;
    struct Unit *unit;

    for (enemyIndex = 0; enemyIndex < MAX_PLAYERS; enemyIndex++)
    {
        if (((gPlayers[player].enemyMask >> enemyIndex) & 1) == 0)
            continue;

        for (unitNumber = enemyIndex * UNIT_COUNT_PER_ARMY;
             unitNumber < enemyIndex * UNIT_COUNT_PER_ARMY + UNIT_COUNT_PER_ARMY; unitNumber++)
        {
            unit = &gUnits[unitNumber];
            if (unit->type == 0)
                continue;

            score = 0;
            FillRangeMap(RANGE_MAP_NONE);
            FillRangeDiamond(unit->x, unit->y, METEOR_RADIUS, 0);

            for (y = 0; y < gMap->height; y++)
            {
                for (x = 0; x < gMap->width; x++)
                {
                    if (gRangeMap[y][x] < 0)
                        continue;

                    if (gMap->drawnUnits[gMap->rowOffsets[y] + x] == 0)
                        continue;
                    targetNumber = gMap->drawnUnits[gMap->rowOffsets[y] + x];

                    unit = &gUnits[targetNumber];
                    if (unit->hp <= METEOR_TARGET_MIN_HP)
                        continue;

                    /* Indirect units are the targets worth the most. */
                    multiplier = 1;
                    if (gUnitStats[unit->type].minRange > 1)
                        multiplier = 2;

                    if (((u8 (*)(u16, s32))ArePlayersAllied)(player, (targetNumber >> 6) + 1) == 1)
                        score -= multiplier
                                 * (unit->hp * (u16)(gUnitStats[unit->type].cost / HP_PER_DISPLAYED_HP));
                    else
                        score += multiplier
                                 * (unit->hp * (u16)(gUnitStats[unit->type].cost / HP_PER_DISPLAYED_HP));
                }
            }

            if (score > bestScore)
            {
                bestUnitNumber = (u8)unitNumber;
                bestScore = score;
            }
        }
    }

    return bestUnitNumber;
}
