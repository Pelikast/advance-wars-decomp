/*
 * AI influence maps: the map of cells threatened by enemy units, the 10 x 12 grid of sector
 * strengths and property ownership, and the uncountered HP of enemy units by type.
 */

#include "unit.h"
#include "turn.h"
#include "fog.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"

#define SECTOR_ROWS      10
#define SECTOR_COLUMNS   12
#define UNIT_CLASS_COUNT 5
#define UNITS_PER_ARMY   64
#define MAX_UNIT_TYPE    24

extern u8 gMainWeaponDamageOffsetBase[];

/* View of a unit's coordinate bytes as the game packs them: six bits after two unused bits. */
struct PackedUnitPosition
{
    u8 type;
    u8 flags;
    u8 unused1 : 2;
    u8 x : 6;
    u8 unused2 : 2;
    u8 y : 6;
};

/* View of one enemy HP counter, kept volatile like the table it comes from. */
struct HpCounter
{
    volatile s16 value;
};

/* HP of the active player's side by unit type, before the damage it can deal is subtracted. */
struct AllyHpTable
{
    u16 hp[25];
};

#define SECTOR_SIZE          4
#define PERCENT_DIVISOR      100
#define ENEMY_RATING_FLAG    0x8000
#define EXTENDED_RANGE_VALUE 0x79

#define UNIT_TYPE_COUNT        25
#define WEAPON_DAMAGE_ROW_SIZE 24

/*
 * Unless already done for this AI decision, builds the map of cells where enemies of the movement
 * movementPlayer could attack the selected unit, going through each enemy of that movementPlayer.
 */
void BuildThreatMap(void)
{
    s32 movementPlayer;
    u16 savedMovementPlayer;
    u8 threatClassMask;

    movementPlayer = gMovementPlayer;
    savedMovementPlayer = movementPlayer;
    if (!(1 & gAiDecisionFlags))
    {
        gAiDecisionFlags |= 1;
        SetRangeMapBuffer(gMap->rangeMap);
        FillMapLayer_AiUtil(gMap->threatMasks, 0);
        threatClassMask = gUnitStats[gSelectedUnit->type].threatClassMask;
        if (1 & gPlayers[movementPlayer].enemyMask)
        {
            AddPlayerThreatsToMap(1, threatClassMask);
        }
        if (2 & gPlayers[movementPlayer].enemyMask)
        {
            AddPlayerThreatsToMap(2, threatClassMask);
        }
        if (4 & gPlayers[movementPlayer].enemyMask)
        {
            AddPlayerThreatsToMap(3, threatClassMask);
        }
        if (8 & gPlayers[movementPlayer].enemyMask)
        {
            AddPlayerThreatsToMap(4, threatClassMask);
        }
        gMovementPlayer = savedMovementPlayer;
    }
}

/*
 * Marks on the threat map the cells that the given player's units can attack, keeping only visible
 * units that are near enough and able to hit the target classes in threatClassMask.
 */
void AddPlayerThreatsToMap(u16 player, u8 threatClassMask)
{
    s32 unitNumber;
    s32 cellY;
    s32 cellX;
    s32 cellIndex;
    struct Unit *unit;

    gMovementPlayer = player;

    for (unitNumber = (player - 1) * UNITS_PER_ARMY;
         unitNumber < (player - 1) * UNITS_PER_ARMY + UNITS_PER_ARMY; unitNumber++)
    {
        unit = &gUnits[unitNumber];

        if (unit->type == 0)
            continue;
        if ((threatClassMask & gUnitStats[unit->type].threatMask) == 0)
            continue;
        if (unit->flags == UNIT_FLAG_CARRIED)
            continue;
        if (!IsUnitNearEnoughToThreaten(gSelectedUnit, unit))
            continue;
        if (unit->type == UNIT_SUBMARINE && !IsUnitDetectedByActivePlayer((u16)unitNumber))
            continue;
        if (!IsCellVisibleToPlayer(*(u8 *)&gMovementPlayer, unit->x, unit->y))
            continue;

        if (gUnitStats[unit->type].maxRange == 1)
        {
            gMovementRangeFunction(unit->x, unit->y, unit->type, gUnitStats[unit->type].movementPoints, -1);
            ExtendRangeByOneCell(EXTENDED_RANGE_VALUE);
        }
        else
        {
            /* Indirect units ignore terrain: use the Fighter's movement type. */
            gMovementRangeFunction(unit->x, unit->y, UNIT_FIGHTER, gUnitStats[unit->type].maxRange, 0);
        }

        for (cellY = 0; cellY < gMap->height; cellY++)
        {
            for (cellX = 0; cellX < gMap->width; cellX++)
            {
                if (gRangeMap[cellY][cellX] < 0)
                    continue;

                cellIndex = gMap->rowOffsets[cellY] + cellX;
                gMap->threatMasks[cellIndex] |= gUnitStats[unit->type].threatMask;
            }
        }
    }
}

/*
 * Returns 1 if the Manhattan distance between target and enemy is within the distance the enemy
 * can threaten: for a direct attacker, the movement of both plus 1; for an indirect attacker, its
 * maximum range plus the target's movement.
 */
u8 IsUnitNearEnoughToThreaten(struct Unit *target, struct Unit *enemy)
{
    s32 deltaX;
    s32 deltaY;
    s32 distance;
    s32 reach;

    deltaX = target->x - enemy->x;
    if (deltaX < 0)
        deltaX = -deltaX;
    deltaY = target->y - enemy->y;
    if (deltaY < 0)
        deltaY = -deltaY;
    distance = deltaX + deltaY;
    if (gUnitStats[enemy->type].maxRange == 1)
        reach = GetMovementPointsLimitedByFuel(target) + GetMovementPointsLimitedByFuel(enemy) + 1;
    else
        reach = gUnitStats[enemy->type].maxRange + GetMovementPointsLimitedByFuel(target);
    if (distance > reach)
        return 0;
    return 1;
}

/*
 * Clears the 10 x 12 grid of map sectors: unit strengths of both sides, property ownership
 * rating and property count.
 */
void ClearSectorInfluenceMap(void)
{
    s32 sectorRow, sectorColumn, unitClass;

    for (sectorRow = 0; sectorRow < SECTOR_ROWS; sectorRow++)
    {
        for (sectorColumn = 0; sectorColumn < SECTOR_COLUMNS; sectorColumn++)
        {
            for (unitClass = 0; unitClass < UNIT_CLASS_COUNT; unitClass++)
            {
                gSectorInfluenceMap[sectorRow].sectors[sectorColumn].strengths[0][unitClass + 5] = 0;
                gSectorInfluenceMap[sectorRow].sectors[sectorColumn].strengths[0][unitClass] = 0;
            }
            gSectorInfluenceMap[sectorRow].sectors[sectorColumn].propertyRating = 0;
            gSectorInfluenceMap[sectorRow].sectors[sectorColumn].propertyCount = 0;
        }
    }
}

/*
 * Adds to each unit's sector and the four around it a strength based on its HP and on the main
 * weapon damage that every enemy unit type could deal to it, by side and unit class. sideFilter 0
 * takes only enemies of the active player, 1 only the active player and its allies, any other
 * value takes both.
 */
void AddUnitInfluenceToSectors(u8 sideFilter)
{
    s32 enemyType;
    struct Unit *unit;
    s32 unitNumber;
    s32 playerIndex;
    s32 side;
    s32 unitClass;
    s32 sectorX;
    s32 sectorY;
    u32 unitHp;
    u32 strength;

    for (playerIndex = 0; playerIndex < 4; playerIndex++)
    {
        side = (gPlayers[gActivePlayer].enemyMask >> playerIndex) & 1;
        if (sideFilter == 1 && side == 1)
            continue;
        if (sideFilter == 0 && side == 0)
            continue;
        for (unitNumber = playerIndex * UNITS_PER_ARMY;
             unitNumber < playerIndex * UNITS_PER_ARMY + UNITS_PER_ARMY; unitNumber++)
        {
            unit = &gUnits[unitNumber];
            if (unit->type == 0)
                continue;
            for (enemyType = 1; enemyType <= MAX_UNIT_TYPE; enemyType++)
            {
                /* Classify the unit into one of the five AI unit classes. */
                switch (gUnitStats[unit->type].domain)
                {
                case 1:
                    unitClass = 0;
                    break;
                case 2:
                    unitClass = 1;
                    break;
                case 4:
                    unitClass = 2;
                    break;
                case DOMAIN_AIR:
                    unitClass = 3;
                    break;
                case DOMAIN_SEA:
                    unitClass = 4;
                    break;
                default:
                    continue;
                }
                if (gMainWeaponDamage[enemyType - 1][unit->type - 1] != 0)
                {
                    unitHp = unit->hp;
                    strength =
                        unitHp
                        * (gMainWeaponDamage[enemyType - 1][unit->type - 1]
                           * CO_EFFECTS(gActivePlayer).unitModifiers[enemyType]->attackPercent
                           / PERCENT_DIVISOR * CO_EFFECTS(gActivePlayer).attackPercent / PERCENT_DIVISOR);
                }
                else
                    strength = 0;
                /* Sector column and row: 4 x 4 cells each. */
                sectorX = unit->x >> 2;
                sectorY = unit->y >> 2;
                if (gUnitStats[unit->type].minRange == 1)
                {
                    gSectorInfluenceMap[sectorY].sectors[sectorX].strengths[side][unitClass] += strength;
                    if (sectorY > 0)
                        gSectorInfluenceMap[sectorY - 1].sectors[sectorX].strengths[side][unitClass] +=
                            strength / 2;
                    if (sectorY < SECTOR_ROWS - 1)
                        gSectorInfluenceMap[sectorY + 1].sectors[sectorX].strengths[side][unitClass] +=
                            strength / 2;
                    if (sectorX > 0)
                        gSectorInfluenceMap[sectorY].sectors[sectorX - 1].strengths[side][unitClass] +=
                            strength / 2;
                    if (sectorX < SECTOR_COLUMNS - 1)
                        gSectorInfluenceMap[sectorY].sectors[sectorX + 1].strengths[side][unitClass] +=
                            strength / 2;
                }
                else
                {
                    gSectorInfluenceMap[sectorY].sectors[sectorX].strengths[side][unitClass] += strength / 4;
                    if (sectorY > 0)
                        gSectorInfluenceMap[sectorY - 1].sectors[sectorX].strengths[side][unitClass] +=
                            strength;
                    if (sectorY < SECTOR_ROWS - 1)
                        gSectorInfluenceMap[sectorY + 1].sectors[sectorX].strengths[side][unitClass] +=
                            strength;
                    if (sectorX > 0)
                        gSectorInfluenceMap[sectorY].sectors[sectorX - 1].strengths[side][unitClass] +=
                            strength;
                    if (sectorX < SECTOR_COLUMNS - 1)
                        gSectorInfluenceMap[sectorY].sectors[sectorX + 1].strengths[side][unitClass] +=
                            strength;
                }
            }
        }
    }
}

/*
 * For each sector of 4 x 4 cells, counts the properties and rates which side owns more of them,
 * with bit 15 set when the enemy share is at least as large.
 */
void RateSectorPropertyOwnership(void)
{
    s32 sectorColumn;
    s32 sectorRow;
    s32 cellY;
    s32 cellX;
    s32 alliedCount;
    s32 enemyCount;
    s32 rating;

    for (sectorRow = 0; sectorRow < SECTOR_ROWS; sectorRow++)
    {
        for (sectorColumn = 0; sectorColumn < SECTOR_COLUMNS; sectorColumn++)
        {
            alliedCount = 0;
            enemyCount = 0;
            for (cellY = sectorRow * SECTOR_SIZE; cellY < sectorRow * SECTOR_SIZE + SECTOR_SIZE; cellY++)
            {
                for (cellX = sectorColumn * SECTOR_SIZE; cellX < sectorColumn * SECTOR_SIZE + SECTOR_SIZE;
                     cellX++)
                {
                    if (gIsPropertyTerrain[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[cellY] + cellX])] != 0)
                    {
                        gSectorInfluenceMap[sectorRow].sectors[sectorColumn].propertyCount++;
                        if (IsPropertyAlliedWithUnit(gActiveArmyUnitBase,
                                                     gMap->terrain[gMap->rowOffsets[cellY] + cellX])
                            == 1)
                            alliedCount++;
                        else if (TERRAIN_OWNER(gMap->terrain[gMap->rowOffsets[cellY] + cellX]) != 0)
                            enemyCount++;
                    }
                }
            }
            if ((s16)gSectorInfluenceMap[sectorRow].sectors[sectorColumn].propertyCount != 0
                && alliedCount + enemyCount != 0)
            {
                if (alliedCount > enemyCount)
                    rating = alliedCount * PERCENT_DIVISOR
                                 / (s16)gSectorInfluenceMap[sectorRow].sectors[sectorColumn].propertyCount / 6
                             - 1;
                else
                    rating =
                        (enemyCount * PERCENT_DIVISOR
                             / (s16)gSectorInfluenceMap[sectorRow].sectors[sectorColumn].propertyCount / 6
                         - 1)
                        | ENEMY_RATING_FLAG;
                gSectorInfluenceMap[sectorRow].sectors[sectorColumn].propertyRating = rating;
            }
        }
    }
}

/*
 * Rates property ownership in each sector, then adds the influence of the units on the side chosen
 * by sideFilter; no direct caller is known.
 */
void BuildSectorInfluenceMap(u8 sideFilter)
{
    RateSectorPropertyOwnership();
    AddUnitInfluenceToSectors(sideFilter);
}

/*
 * For each unit type, sums the hit points of the active player's enemies into gUncounteredEnemyHp,
 * then subtracts the damage that the active player's side could deal to them, scaled by the CO
 * attack bonuses.
 */
void CalculateUncounteredEnemyHp(void)
{
    struct AllyHpTable allyHp;
    int i, j;
    u8 *damageTable;

    for (i = 0; i < UNIT_TYPE_COUNT; i++)
    {
        allyHp.hp[i] = (gUncounteredEnemyHp[i] = 0, 0);
    }

    for (j = 0; j < 4; j++)
    {
        if ((((gPlayers[gActivePlayer].enemyMask) >> j) & 1) == 0)
        {
            for (i = j * UNITS_PER_ARMY; i < j * UNITS_PER_ARMY + UNITS_PER_ARMY; i++)
            {
                if (gUnits[i].type != 0)
                    allyHp.hp[gUnits[i].type] += gUnits[i].hp;
            }
        }
        else
        {
            for (i = j * UNITS_PER_ARMY; i < j * UNITS_PER_ARMY + UNITS_PER_ARMY; i++)
            {
                if (gUnits[i].type != 0)
                    gUncounteredEnemyHp[gUnits[i].type] += gUnits[i].hp;
            }
        }
    }

    for (i = 1; i <= MAX_UNIT_TYPE; i++)
    {
        damageTable = gMainWeaponDamageOffsetBase;
        if (gUncounteredEnemyHp[i] != 0)
        {
            struct HpCounter *enemyHp;
            s32 k;
            j = 1;
            enemyHp = (struct HpCounter *)&gUncounteredEnemyHp[i];
            for (k = WEAPON_DAMAGE_ROW_SIZE; j <= MAX_UNIT_TYPE; k += WEAPON_DAMAGE_ROW_SIZE, j++)
            {
                s32 hp = enemyHp->value;
                if (damageTable[k + i] != 0)
                {
                    hp -= allyHp.hp[j]
                          * (damageTable[k + i] * CO_EFFECTS(gActivePlayer).unitModifiers[j]->attackPercent
                             / PERCENT_DIVISOR * CO_EFFECTS(gActivePlayer).attackPercent / PERCENT_DIVISOR);
                }
                enemyHp->value = hp;
            }
        }
    }
}
