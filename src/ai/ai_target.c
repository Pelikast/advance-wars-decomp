/*
 * AI targeting: fills the list of visible targets the selected unit can attack, scores each
 * forecast battle, and finds the best free cell next to a unit to act from.
 */

#include "unit.h"
#include "turn.h"
#include "battle.h"
#include "fog.h"
#include "editor.h"
#include "ai.h"
#include "lib.h"

#define TARGET_FLAG_SECONDARY 0x8000
#define NO_TARGET_CELL        0x270F
#define DESTROYED_UNIT_LOSS   50

/* Own losses of the computer player for each of the six unit classes, used to score a battle. */
struct AiLossWeights
{
    s32 weights[6];
};

extern struct AiLossWeights gAiOwnLossWeights;

/* Fill value of the range map for a cell the selected unit cannot reach. */
#define RANGE_MAP_UNREACHABLE 0xFF

/* Size in bytes of one entry of gUnitStats. */
#define UNIT_STATS_SIZE 0x70

/* Score added to a cell where no enemy matching the mask can threaten the selected unit. */
#define SAFE_CELL_BONUS 100

/* Unit number of a target list entry, low byte of its unitNumber field. */
#define TARGET_UNIT_NUMBER_MASK 0xFF

/* Target values used to score an attack in ScoreAttackForecast. */
#define DESTROYED_UNIT_LOSS        50
#define HQ_TARGET_VALUE            32
#define PROPERTY_TARGET_VALUE      8
#define UNIT_TARGET_VALUE          10
#define DIRECT_UNIT_TARGET_VALUE   10
#define INDIRECT_UNIT_TARGET_VALUE 15
#define PERCENT                    100

/* ======== CalculateSelectedUnitAttackRange ======== */

/* ======== SelectBestTarget ======== */

/* ======== ScoreAttackForecast ======== */

/* ======== ConsiderCellNextToUnit ======== */

/*
 * Fills the range map with the cells the selected unit can attack: movement range plus one cell
 * for direct units (returns 0), firing range from its current cell for indirect units (returns 1).
 */
s32 CalculateSelectedUnitAttackRange(void)
{
    s32 isIndirect = 0;
    u8 *base = (u8 *)gUnitStats;
    struct UnitStats *stats = (struct UnitStats *)(base + gSelectedUnit->type * UNIT_STATS_SIZE);

    if (stats->maxRange == 1)
    {
        if ((stats->unlimitedAmmoWeapon | stats->minRange) == 0)
        {
            /* A direct unit always has a weapon, so this is never reached. */
            for (;;)
            {
            }
        }
        CalculateUnitMovementRange(gSelectedUnit);
        ExtendRangeByOneCell(0x79);
    }
    else
    {
        FillRangeMap(RANGE_MAP_UNREACHABLE);
        CalculateUnitAttackRange(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit);
        isIndirect = 1;
    }
    return isIndirect;
}

/*
 * Returns the target list entry with the highest score, using entries marked as second choice
 * only if there is no other, or NULL if no entry has a positive score.
 */
struct TargetListEntry *SelectBestTarget(void)
{
    struct TargetListEntry *entry;
    struct TargetListEntry *bestPrimary;
    struct TargetListEntry *bestSecondary;
    s32 maxSecondaryScore;
    s32 maxPrimaryScore;

    entry = gTargetList;
    bestPrimary = NULL;
    bestSecondary = NULL;
    maxSecondaryScore = 0;
    maxPrimaryScore = 0;
    while (entry->data.target.unitNumber != 0)
    {
        if (entry->data.target.unitNumber & TARGET_FLAG_SECONDARY)
        {
            if ((s32)(u16)entry->data.target.score > maxSecondaryScore)
            {
                maxSecondaryScore = (u16)entry->data.target.score;
                bestSecondary = entry;
                bestSecondary->data.target.unitNumber =
                    entry->data.target.unitNumber & TARGET_UNIT_NUMBER_MASK;
            }
        }
        else
        {
            if ((s32)(u16)entry->data.target.score > maxPrimaryScore)
            {
                maxPrimaryScore = (u16)entry->data.target.score;
                bestPrimary = entry;
            }
        }
        entry++;
    }
    if (bestPrimary != NULL)
        return bestPrimary;
    if (bestSecondary != NULL)
        return bestSecondary;
    return NULL;
}

/*
 * Lists the visible enemy units the selected unit can attack, with the cell to attack from and a
 * score, and returns their number. A nonzero useCurrentCell attacks from the selected unit's own
 * cell, otherwise from the best cell next to the target.
 */
s32 BuildAiTargetList(s32 useCurrentCell)
{
    struct TargetListEntry *entry;
    s32 row;
    s32 column;
    u8 enemyUnitId;
    struct AiTargetPosition pos;
    s32 extra;
    struct Unit *unit;

    entry = gTargetList;

    for (row = 0; row < gMap->height; row++)
    {
        for (column = 0; column < gMap->width; column++)
        {
            if (gRangeMap[row][column] < 0)
                continue;

            enemyUnitId = gMap->units[gMap->rowOffsets[row] + column];
            if (enemyUnitId == 0)
                continue;

            if (AreUnitsAllied(gSelectedUnitId, enemyUnitId) == 1)
                continue;

            unit = &gUnits[enemyUnitId];
            if (unit->type == UNIT_SUBMARINE && IsUnitDetectedByActivePlayer(enemyUnitId) == 0)
                continue;

            if (IsCellVisibleToPlayer(gActivePlayer, column, row) == 0)
                continue;

            if (useCurrentCell == 0)
            {
                if (FindBestCellNextToUnit(enemyUnitId, &pos) == -1)
                    continue;
            }
            else
            {
                pos.x = gSelectedUnit->x;
                pos.y = gSelectedUnit->y;
            }

            ((void (*)(u8, u8, void *))CalculateBattleForecast)(gSelectedUnitId, enemyUnitId, &pos);
            if (gBattleAttacker.weapon != 0)
            {
                if (ScoreAttackForecast(&extra) == -1)
                    extra = 0;
                entry->data.target.unitNumber = enemyUnitId;
                entry->data.target.x = pos.x;
                entry->data.target.y = pos.y;
                entry->data.target.score = extra;
                entry++;
            }
        }
    }

    entry->data.target.unitNumber = 0;
    return entry - gTargetList;
}

/*
 * Scores the forecast battle into *scoreOut from the damage dealt, the target's value (more if it
 * is capturing a property, adjusted if it is a transport) and the damage received; returns -1 if
 * the loss is too high or the score is negative.
 */
s32 ScoreAttackForecast(s32 *scoreOut)
{
    struct AiLossWeights lossWeights;
    struct Unit *defender;
    struct Unit *attacker;
    s32 multiplier;
    s32 ownLoss;
    s32 damageDealt;
    s32 targetFactor;
    s32 capturePoints;
    s32 score;

    multiplier = 1;
    attacker = gBattleAttacker.unit;
    defender = gBattleDefender.unit;
    lossWeights = gAiOwnLossWeights;

    ownLoss = gBattleAttacker.damageReceived;
    if (gBattleAttacker.remainingHp == 0)
        ownLoss += DESTROYED_UNIT_LOSS;

    if (ownLoss >= gAiUnitParameters->attackPercent)
        return -1;

    if (defender->type <= UNIT_MECH
        && gMap->propertyNumbers[gMap->rowOffsets[defender->y] + defender->x] != -1
        && IsPropertyAlliedWithUnit(gMap->units[gMap->rowOffsets[defender->y] + defender->x],
                                    gMap->terrain[gMap->rowOffsets[defender->y] + defender->x])
               == 0)
    {
        s32 terrainType;

        terrainType = TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[defender->y] + defender->x]);

        if (terrainType == TERRAIN_HQ)
            multiplier = HQ_TARGET_VALUE;
        if (terrainType == TERRAIN_BASE || terrainType == TERRAIN_AIRPORT || terrainType == TERRAIN_PORT)
            multiplier *= PROPERTY_TARGET_VALUE;

        capturePoints = defender->capturePoints;
        if (defender->hp != 0)
        {
            s32 capturePlusOne;
            s32 hpSteps;

            hpSteps = Div(defender->hp - 1, 10);
            capturePlusOne = capturePoints + 1;
            targetFactor = capturePlusOne + hpSteps;
        }
        else
            targetFactor = capturePoints;

        multiplier *= targetFactor / 5 + 1;
        multiplier *= PERCENT;
    }
    else
    {
        multiplier *= UNIT_TARGET_VALUE;
        multiplier *= gUnitStats[defender->type].aiClass + 9;

        if (gUnitStats[defender->type].maxRange == 1)
            multiplier *= DIRECT_UNIT_TARGET_VALUE;
        else
            multiplier *= INDIRECT_UNIT_TARGET_VALUE;
    }

    damageDealt = gBattleDefender.damageReceived;
    if (gBattleDefender.remainingHp == 0 && damageDealt < DESTROYED_UNIT_LOSS)
        damageDealt = DESTROYED_UNIT_LOSS;

    if (gUnitStats[defender->type].aiRole == 2)
    {
        if (defender->cargo[1] == 0)
            multiplier *= 2;
        else if (defender->cargo[0] == 0)
            multiplier >>= 3;
    }

    damageDealt *= multiplier >> 4;
    ownLoss *= lossWeights.weights[gUnitStats[attacker->type].aiClass];
    score = damageDealt - ownLoss;
    *scoreOut = score;

    if (score < 0)
        return -1;
    return 0;
}

/*
 * Finds the best cell next to unitId that the selected unit can reach, to attack or supply it,
 * writes x and y to out and returns the cell's score, or -1 if there is none.
 */
s32 FindBestCellNextToUnit(u16 unitId, struct AiTargetPosition *out)
{
    struct Unit *targetUnit;
    s32 best;
    u32 mask;
    s32 none;

    targetUnit = &gUnits[unitId];
    best = 0;
    mask = gUnitStats[gSelectedUnit->type].threatClassMask;
    none = NO_TARGET_CELL;
    out->x = none;
    ConsiderCellNextToUnit(targetUnit->x - 1, targetUnit->y, mask, &best, out);
    ConsiderCellNextToUnit(targetUnit->x + 1, targetUnit->y, mask, &best, out);
    ConsiderCellNextToUnit(targetUnit->x, targetUnit->y - 1, mask, &best, out);
    ConsiderCellNextToUnit(targetUnit->x, targetUnit->y + 1, mask, &best, out);
    if (out->x == none)
        return -1;
    return best;
}

/*
 * Scores the free reachable cell (x, y) as a place to act from (terrain defense except for air
 * units, plus a bonus if no enemy matching the mask threatens it) and keeps it in best and out if
 * it is at least as good.
 */
void ConsiderCellNextToUnit(s32 x, s32 y, u32 mask, s32 *best, struct AiTargetPosition *out)
{
    struct MapData *map;
    s32 idx;
    s32 score;

    score = 0;
    if (x < 0)
        return;
    if (y < 0)
        return;
    map = gMap;
    if (x >= map->width)
        return;
    if (y >= map->height)
        return;

    idx = map->rowOffsets[y] + x;

    if (map->units[idx] != gSelectedUnitId && map->units[idx] != 0)
        return;
    if (gRangeMap[y][x] > 0x78U)
        return;

    if (gUnitStats[gSelectedUnit->type].domain != DOMAIN_AIR)
        score = (s8)gTerrainDefense[TERRAIN_TYPE(map->terrain[idx])];

    if ((mask & map->threatMasks[idx]) == 0)
        score += SAFE_CELL_BONUS;

    if (score >= *best)
    {
        *best = score;
        out->x = x;
        out->y = y;
    }
}
