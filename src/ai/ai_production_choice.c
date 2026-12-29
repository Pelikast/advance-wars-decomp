/*
 * AI production choices: chooses the type and role of the unit to build, lists and rates the free
 * production sites, then buys the chosen unit.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "turn.h"
#include "versus.h"
#include "link.h"
#include "ai.h"

#define UNITS_PER_ARMY  0x40
#define MAP_HAS_AIRPORT 0x01
#define MAP_HAS_PORT    0x02

enum
{
    PRODUCTION_SITE_BASE = 2,
    PRODUCTION_SITE_AIRPORT = 4,
    PRODUCTION_SITE_PORT = 6
};

extern s32 gAiUnitCount;
extern s32 gAiWantedSubmarineCount;

/* What a new unit should be built close to (targetKind of RateAiProductionSites) */
enum
{
    SITE_TARGET_PROPERTY,
    SITE_TARGET_EMPTY_COPTER,
    SITE_TARGET_LANDING_CELL,
    SITE_TARGET_FOOT_SOLDIER,
    SITE_TARGET_LANDER_CARGO
};

#define UNIT_TYPE_COUNT         24
#define UNIT_ARMY_MASK          0xC0
#define UNIT_ROLE_COUNT         7
#define ROLE_PERCENTAGE_NONE    0xFF
#define FILL_RATE_EXCLUDED      0xFF
#define MAX_REQUIRED_DAMAGE     40
#define SITE_SEARCH_MOVEMENT    120
#define LINK_ACTION_AI_PURCHASE 0xD
#define PROPERTY_LIST_END       0xFF
#define PRODUCTION_SITE_END     0xFF
#define PRODUCTION_SITE_USED    0xFE
#define PRODUCTION_SITE_UNRATED 0x7F
#define AI_UNIT_TYPE_NONE       0xFF
#define MECH_CHANCE_START_DAY   3
#define MAX_MECH_CHANCE         80
#define AI_COUNTER_DAMAGE(unitType, targetType) \
    (gMainWeaponDamage[(unitType) - 1][(targetType) - 1] \
         ? gMainWeaponDamage[(unitType) - 1][(targetType) - 1] \
               * CO_EFFECTS(gActivePlayer).unitModifiers[unitType]->attackPercent / 100 \
               * CO_EFFECTS(gActivePlayer).attackPercent / 100 \
         : 0)
/* Price for the active player; the costs in the tables are in tens of funds */
#define AI_UNIT_PRICE(unitType) \
    ((gUnitStats[unitType].cost + CO_EFFECTS(gActivePlayer).unitModifiers[unitType]->price) \
     * CO_EFFECTS(gActivePlayer).pricePercent / 100 * 10)
#define AI_POSITION_NONE 9999
#define TARGET_LIST_END  0xFFFF
#define TARGET_NOT_FOUND 0x7FFF

/* Last bytes of a unit: state flag cleared on creation, AI roll, and the role the AI assigned. */
struct UnitAiTail
{
    u8 pad[9];
    u8 state;
    u8 aiRoll;
    u8 role;
};

/*
 * If a base is free and foot soldiers are too few by number, by share of the army or compared
 * with the neutral properties, chooses a Mech with mechChance percent, otherwise an Infantry.
 */
void ChooseAiFootSoldierProduction(u16 mechChance)
{
    s32 propertyCount;
    s32 percent;

    percent = 0;
    if (CountAiFreeProductionSites(PRODUCTION_SITE_BASE) == 0)
        return;
    if (gAiUnitCount != 0)
        percent = (100 * gAiWorkValue) / gAiUnitCount;
    if (gAiWorkValue >= gAiParameters->minFootSoldiers)
    {
        if (percent > gAiParameters->footSoldierArmyPercent)
        {
            propertyCount = CountPlayerProperties(0);
            if (propertyCount == 0)
                return;
            percent = (gAiWorkValue * 100) / propertyCount;
            if (percent > gAiParameters->footSoldierPropertyPercent)
                return;
        }
    }
    if (GetRandomNumber() % 100 < (s16)mechChance)
        gPendingAction.parameter1 = UNIT_MECH;
    else
        gPendingAction.parameter1 = UNIT_INFANTRY;
}

/*
 * If no unit type is chosen yet, considers building a Transport Copter, an APC or a Lander,
 * depending on the kinds of property on the map.
 */
void ChooseAiTransportProduction(void)
{
    if (gPendingAction.parameter1 == 0)
    {
        if (gMapPropertyKinds & MAP_HAS_AIRPORT)
            ChooseAiTransportCopterProduction();

        ChooseAiApcProduction();
        if (gMapPropertyKinds & MAP_HAS_PORT)
            ChooseAiLanderProduction();
    }
}

/*
 * Chooses a Transport Copter if an airport is free and their number, as a percentage of the foot
 * soldiers, is below the limit in the parameters.
 */
void ChooseAiTransportCopterProduction(void)
{
    s32 unitCount;
    s32 percent;

    if (CountAiFreeProductionSites(PRODUCTION_SITE_AIRPORT) != 0)
    {
        unitCount = CountOwnUnitsOfType(UNIT_TRANSPORT_COPTER);
        if (gAiWorkValue == 0)
            percent = 100;
        else
            percent = (unitCount * 100) / gAiWorkValue;

        if (percent < gAiParameters->maxTransportCopterPercent)
            gPendingAction.parameter1 = UNIT_TRANSPORT_COPTER;
    }
}

/*
 * Chooses an APC if a base is free and their number, as a percentage of the foot soldiers, is
 * below a limit that depends on whether the map has airports.
 */
void ChooseAiApcProduction(void)
{
    s32 unitCount;
    s32 percent;
    u8 limit;

    if (CountAiFreeProductionSites(PRODUCTION_SITE_BASE) != 0)
    {
        unitCount = CountOwnUnitsOfType(UNIT_APC);
        if (gAiWorkValue == 0)
            percent = 100;
        else
            percent = (unitCount * 100) / gAiWorkValue;

        if (gMapPropertyKinds & MAP_HAS_AIRPORT)
            limit = gAiParameters->maxApcPercentWithAirports;
        else
            limit = gAiParameters->maxApcPercentWithoutAirports;

        if (percent < limit)
            gPendingAction.parameter1 = UNIT_APC;
    }
}

/*
 * Chooses a Lander if a port is free, the army has enough ground units, and the number of Landers
 * as a percentage of the ground units is below the limit.
 */
void ChooseAiLanderProduction(void)
{
    s32 groundCount;
    s32 landerCount;
    s32 percent;

    if (CountAiFreeProductionSites(PRODUCTION_SITE_PORT) != 0)
    {
        landerCount = CountOwnUnitsOfType(UNIT_LANDER);
        groundCount = CountOwnUnitsByDomain(DOMAIN_GROUND);
        if (groundCount == 0)
            percent = 100;
        else
            percent = (landerCount * 100) / groundCount;

        if (groundCount > gAiParameters->data.limits.minGroundUnitsForLander
            && percent < gAiParameters->maxLanderPercent)
        {
            gPendingAction.parameter1 = UNIT_LANDER;
        }
    }
}

/*
 * If no type is chosen yet, chooses a Submarine when a port is free and their number is below the
 * wanted count.
 */
void ChooseAiSubmarineProduction(void)
{
    s32 submarineCount;

    if (gPendingAction.parameter1 == 0)
    {
        submarineCount = CountOwnUnitsOfType(UNIT_SUBMARINE);
        if (gAiWantedSubmarineCount > submarineCount)
        {
            if (CountAiFreeProductionSites(PRODUCTION_SITE_PORT) != 0)
                gPendingAction.parameter1 = UNIT_SUBMARINE;
        }
    }
}

/*
 * Finds the enemy unit type with the most HP left uncountered and chooses the affordable unit type
 * that deals it the most damage, within limits on cost and on the share of units of role 4.
 */
void ChooseAiCounterProduction(void)
{
    u8 score[UNIT_TYPE_COUNT];
    u8 target;
    u8 minDamage;
    s32 role4Percent;
    s32 i;
    s16 max;
    u8 best;
    s32 siteKind;
    u16 cost;

    max = 0;
    if (gPendingAction.parameter1 != 0)
        return;
    if (gAiUnitCount == 0)
        role4Percent = 100;
    else
        role4Percent = CountOwnUnitsByRole(4) * 100 / gAiUnitCount;
    CalculateUncounteredEnemyHp();

    /* gotos instead of loops: needed to match */
nextTarget:
    target = 0;
    for (i = 1; i <= UNIT_TYPE_COUNT; i++)
    {
        if (max < gUncounteredEnemyHp[i])
        {
            max = gUncounteredEnemyHp[i];
            target = i;
        }
    }
    if (target == 0)
        return;
    /* a counter must deal at least a third of the HP left */
    if (max > 100)
        minDamage = MAX_REQUIRED_DAMAGE;
    else
        minDamage = max / 3;

    for (i = 1; i <= UNIT_TYPE_COUNT; i++)
    {
        if (gAiParameters->data.unitTypes[i - 1].wantedShare != 0
            && AI_COUNTER_DAMAGE(i, target) >= minDamage)
            score[i - 1] = AI_COUNTER_DAMAGE(i, target);
        else
            score[i - 1] = 0;
    }

    /* tries the unit types from the highest score to the lowest */
nextUnitType:
    best = 0;
    max = 0;
    for (i = 1; i <= UNIT_TYPE_COUNT; i++)
    {
        if (max < score[i - 1])
        {
            max = score[i - 1];
            best = i;
        }
    }
    if (best == 0)
        goto noUnitType;
    score[best - 1] = 0;
    switch (gUnitStats[best].domain)
    {
    case DOMAIN_AIR:
        siteKind = PRODUCTION_SITE_AIRPORT;
        break;
    case DOMAIN_SEA:
        siteKind = PRODUCTION_SITE_PORT;
        break;
    default:
        siteKind = PRODUCTION_SITE_BASE;
        break;
    }
    cost = AI_UNIT_PRICE(best);
    if (CountAiFreeProductionSites(siteKind) == 0 || cost > gPlayers[gActivePlayer].funds)
        goto nextUnitType;
    if ((gUnitStats[best].aiRole == 4 && role4Percent > gAiParameters->data.limits.maxRole4Percent)
        || cost * 100 / gPlayers[gActivePlayer].funds > gAiParameters->data.limits.maxCostPercent)
    {
        gUncounteredEnemyHp[target] = 0;
        goto nextTarget;
    }
    gPendingAction.parameter1 = best;
    return;

noUnitType:
    gUncounteredEnemyHp[target] = 0;
    goto nextTarget;
}

/*
 * If no type is chosen yet, chooses the affordable unit type that is most lacking compared with
 * the army composition wanted by the parameters.
 */
void ChooseAiBalancedProduction(void)
{
    u8 unitType;

    if (gPendingAction.parameter1 == 0)
    {
        CalculateAiUnitTypeFillRates();
        ExcludeUnbuildableAiUnitTypes();
        unitType = FindMostNeededAiUnitType();
        if (unitType != AI_UNIT_TYPE_NONE)
        {
            gPendingAction.parameter1 = unitType;
        }
    }
}

/*
 * Updates the percent chance of building a Mech instead of an Infantry: 0 up to day 3, then
 * increased by the day times a parameter, 80 at most.
 */
void CalculateAiMechChance(u16 *chance)
{
    if (gCurrentDay <= MECH_CHANCE_START_DAY)
    {
        *chance = 0;
    }
    else
    {
        *chance += gCurrentDay * gAiParameters->mechChancePerDay;
        if ((s16)*chance > MAX_MECH_CHANCE)
            *chance = MAX_MECH_CHANCE;
    }
}

/*
 * Lists the active player's bases, airports and ports that have no unit on them (x, y, kind,
 * rating 0x7F) and returns their number.
 */
s32 ListAiFreeProductionSites(void)
{
    s32 i;
    s32 count;
    s32 total;

    count = 0;
    total = 0;
    gAiSharedWorkByte = 0;

    for (i = 0; gProperties[i].terrain != PROPERTY_LIST_END; i++)
    {
        if ((u8)IsActivePlayerProductionSiteAt(gProperties[i].x, gProperties[i].y) == 1)
        {
            if (gMap->units[gMap->rowOffsets[gProperties[i].y] + gProperties[i].x] == 0
                && gTerrainProductionSiteKinds[TERRAIN_TYPE(
                       gMap->terrain[gMap->rowOffsets[gProperties[i].y] + gProperties[i].x])]
                       != 0)
            {
                gAiProductionSites[count].x = gProperties[i].x;
                gAiProductionSites[count].y = gProperties[i].y;
                gAiProductionSites[count].kind = gTerrainProductionSiteKinds[TERRAIN_TYPE(
                    gMap->terrain[gMap->rowOffsets[gProperties[i].y] + gProperties[i].x])];
                gAiProductionSites[count].rating = PRODUCTION_SITE_UNRATED;
                count++;
                total++;
            }
        }
    }
    gAiProductionSites[count].x = PRODUCTION_SITE_END;
    return total;
}

/*
 * Returns how many listed production sites of the given kind (2 base, 4 airport, 6 port) have not
 * been used yet.
 */
s32 CountAiFreeProductionSites(s32 siteKind)
{
    s32 i;
    s32 count;

    count = 0;
    for (i = 0; gAiProductionSites[i].x < PRODUCTION_SITE_END; i++)
    {
        if (gAiProductionSites[i].kind == siteKind && gAiProductionSites[i].rating != PRODUCTION_SITE_USED)
            count++;
    }
    return count;
}

/*
 * For each unit type, calculates its share of the army as a percentage of the share wanted in the
 * parameters; 0xFF if the type is not wanted. The rates reuse the array of uncountered HP.
 */
void CalculateAiUnitTypeFillRates(void)
{
    s32 i;
    u8 wantedShare;

    for (i = 1; i <= UNIT_TYPE_COUNT; i++)
    {
        wantedShare = gAiParameters->data.unitTypes[i - 1].wantedShare;
        if (wantedShare == 0)
        {
            gUncounteredEnemyHp[i] = FILL_RATE_EXCLUDED;
        }
        else
        {
            gUncounteredEnemyHp[i] = (CountOwnUnitsOfType(i) * 1000 / gAiUnitCount) * 10 / wantedShare;
        }
    }
}

/*
 * Sets to 0xFF the fill rate of every unit type that has no free production site or costs more
 * than the funds of the active player.
 */
void ExcludeUnbuildableAiUnitTypes(void)
{
    s32 i;

    for (i = 1; i <= UNIT_TYPE_COUNT; i++)
    {
        if (CountAiFreeProductionSites(gUnitProductionSiteKinds[i]) == 0
            || AI_UNIT_PRICE(i) > gPlayers[gActivePlayer].funds)
        {
            gUncounteredEnemyHp[i] = FILL_RATE_EXCLUDED;
        }
    }
}

/*
 * Returns the unit type with the lowest fill rate, ties going to the largest wanted share, or
 * 0xFF if the lowest rate exceeds the limit in the parameters.
 */
u8 FindMostNeededAiUnitType(void)
{
    s32 best;
    u8 count;
    u8 i;
    u8 unitType;

    best = FILL_RATE_EXCLUDED;
    count = 0;
    for (i = 1; i <= UNIT_TYPE_COUNT; i++)
    {
        if (gUncounteredEnemyHp[i] < best)
        {
            best = gUncounteredEnemyHp[i];
            unitType = i;
        }
    }
    if (best > gAiParameters->maxFillRate)
        return AI_UNIT_TYPE_NONE;
    for (i = 1; i <= UNIT_TYPE_COUNT; i++)
    {
        if (best == gUncounteredEnemyHp[i])
        {
            gAiScratchList[count] = i;
            count++;
        }
    }
    if (count <= 1)
        return gAiScratchList[0];
    best = 0;
    for (i = 0; i < count; i++)
    {
        if (gAiParameters->data.unitTypes[gAiScratchList[i] - 1].wantedShare > best)
        {
            unitType = gAiScratchList[i];
            best = gAiParameters->data.unitTypes[gAiScratchList[i] - 1].wantedShare;
        }
    }
    return unitType;
}

/*
 * If funds allow and the army has fewer than 64 units, picks a role and a production site for the
 * chosen unit type, buys it, sets its computer player data and, if linked, sends the purchase.
 */
void BuyChosenAiUnit(void)
{
    struct AiTargetPosition position;
    struct UnitAiTail *unit;

    if (AI_UNIT_PRICE(gPendingAction.parameter1) <= gPlayers[gActivePlayer].funds
        && gAiUnitCount < UNITS_PER_ARMY)
    {
        /* do ... while (0): needed to match */
        do
        {
            gPendingAction.parameter2 = ChooseAiUnitRole(gPendingAction.parameter1 - 1);
        } while (0);
        if (ChooseAiProductionSite(&position) != 0)
        {
            BuyUnit(position.x, position.y, gPendingAction.parameter1);
            unit = (struct UnitAiTail *)&gUnits[gMap->units[gMap->rowOffsets[position.y] + position.x]];
            unit->state = 0;
            unit->aiRoll = 0;
            unit->role = gPendingAction.parameter2;
            gMoveDestination.value.cell.x = position.x;
            gMoveDestination.value.cell.y = position.y;
            if (gGameState.linkPlay != 0)
                SendLinkUnitAction(LINK_ACTION_AI_PURCHASE, gPendingAction.parameter1,
                                   gPendingAction.parameter2, 0);
        }
    }
}

/*
 * Draws at random the computer player role (1 to 7, kept in the unit) of a new unit of the given
 * type (unit type - 1) from the cumulative percentages in the parameters; without percentages,
 * returns 0 for Infantry and Mech and 1 for the others.
 */
u8 ChooseAiUnitRole(u8 unitTypeIndex)
{
    u8 randomValue;
    s32 i;

    randomValue = GetRandomNumber() % 100;
    if (gAiParameters->data.unitTypes[unitTypeIndex].rolePercentages[0] == ROLE_PERCENTAGE_NONE)
    {
        if (gPendingAction.parameter1 > UNIT_MECH)
            return 1;
        return 0;
    }
    for (i = 0; i < UNIT_ROLE_COUNT; i++)
    {
        if (gAiParameters->data.unitTypes[unitTypeIndex].rolePercentages[i] != ROLE_PERCENTAGE_NONE
            && gAiParameters->data.unitTypes[unitTypeIndex].rolePercentages[i] > randomValue)
            return i + 1;
    }
    return 1;
}

/*
 * Writes to position the position of the production site to use for the chosen unit, preferably
 * the one closest to a useful target, marks it as used, and returns 1 if one was found.
 */
u8 ChooseAiProductionSite(struct AiTargetPosition *position)
{
    s32 i = 0;
    s32 found;
    u8 domain;

    position->x = AI_POSITION_NONE;
    if (gPendingAction.parameter2 != 5)
    {
        domain = gUnitStats[gPendingAction.parameter1].domain;
        if ((gPendingAction.parameter1 == UNIT_TRANSPORT_COPTER
             && (u8)RateAiProductionSites(domain, SITE_TARGET_FOOT_SOLDIER, position) == 1)
            || (gPendingAction.parameter1 == UNIT_LANDER
                && (u8)RateAiProductionSites(domain, SITE_TARGET_LANDER_CARGO, position) == 1)
            || (u8)RateAiProductionSites(domain, SITE_TARGET_PROPERTY, position) == 1
            || (gPendingAction.parameter1 <= UNIT_MECH
                && (u8)RateAiProductionSites(DOMAIN_AIR, SITE_TARGET_EMPTY_COPTER, position) == 1)
            || (gUnitProductionSiteKinds[gPendingAction.parameter1] != PRODUCTION_SITE_BASE
                && (u8)RateAiProductionSites(domain, SITE_TARGET_LANDING_CELL, position) == 1))
        {
            goto takeBestSite; /* needed to match */
        }
    }

    /* no useful target: takes the first suitable site */
    while (gAiProductionSites[i].x != PRODUCTION_SITE_END)
    {
        if (gAiProductionSites[i].rating < PRODUCTION_SITE_USED
            && gUnitProductionSiteKinds[gPendingAction.parameter1] == gAiProductionSites[i].kind)
        {
            position->x = gAiProductionSites[i].x;
            position->y = gAiProductionSites[i].y;
            found = i;
            break;
        }
        i++;
    }

    if (position->x == AI_POSITION_NONE)
        return 0;
    gAiProductionSites[found].rating = PRODUCTION_SITE_USED;
    return 1;

takeBestSite:
    if (TakeBestAiProductionSite(position) != 0)
    {
        /* useless test: needed to match */
        if (position != 0)
            return 1;
        else
            return 1;
    }
    return 0;
}

/*
 * Rates each suitable free production site by its distance to the nearest target of the given
 * kind (SITE_TARGET_...); returns 0 if a site reaches no target. Overwrites position.
 */
s32 RateAiProductionSites(u8 domain, u8 targetKind, struct AiTargetPosition *position)
{
    s32 i;
    s32 x;
    s32 y;
    struct AiTarget *target;
    struct Unit *unit;
    s16 nearest;

    i = 0;
    target = (struct AiTarget *)gAiTargetList;
    if (gAiSharedWorkByte == domain)
        return 1;
    for (; gAiProductionSites[i].x != PRODUCTION_SITE_END; i++)
    {
        if (gUnitProductionSiteKinds[gPendingAction.parameter1] != gAiProductionSites[i].kind)
            continue;
        if (gMap->units[gMap->rowOffsets[gAiProductionSites[i].y] + gAiProductionSites[i].x] != 0)
            continue;
        SetRangeMapBuffer(gMap->rangeMap);
        /* measured with the movement of a Transport Copter, since a Lander cannot reach units on land */
        if (targetKind == SITE_TARGET_LANDER_CARGO)
            gMovementRangeFunction(gAiProductionSites[i].x, gAiProductionSites[i].y, UNIT_TRANSPORT_COPTER,
                                   SITE_SEARCH_MOVEMENT, 0);
        else
            gMovementRangeFunction(gAiProductionSites[i].x, gAiProductionSites[i].y,
                                   gPendingAction.parameter1, SITE_SEARCH_MOVEMENT, 0);
        for (y = 0; y < gMap->height; y++)
        {
            for (x = 0; x < gMap->width; x++)
            {
                if (gRangeMap[y][x] < 0)
                    continue;
                switch (targetKind)
                {
                case SITE_TARGET_PROPERTY:
                    if (gIsPropertyTerrain[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])] == 1
                        && TERRAIN_OWNER(gMap->terrain[gMap->rowOffsets[y] + x]) != gActivePlayerOwnerBits)
                    {
                        target->x = x;
                        target->y = y;
                        target->movementCost = gRangeMap[y][x];
                        target++;
                    }
                    break;
                case SITE_TARGET_EMPTY_COPTER:
                    if (gMap->units[gMap->rowOffsets[y] + x] != 0
                        && (gMap->units[gMap->rowOffsets[y] + x] & UNIT_ARMY_MASK) == gActiveArmyUnitBase)
                    {
                        unit = &gUnits[gMap->units[gMap->rowOffsets[y] + x]];
                        if (unit->type == UNIT_TRANSPORT_COPTER && unit->cargo[0] == 0)
                        {
                            target->x = x;
                            target->y = y;
                            target->movementCost = gRangeMap[y][x];
                            target++;
                        }
                    }
                    break;
                case SITE_TARGET_LANDING_CELL:
                    if (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]) == TERRAIN_SHOAL
                        || TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]) == TERRAIN_PORT)
                    {
                        target->x = x;
                        target->y = y;
                        target->movementCost = gRangeMap[y][x];
                        target++;
                    }
                    break;
                case SITE_TARGET_FOOT_SOLDIER:
                    if (gMap->units[gMap->rowOffsets[y] + x] != 0
                        && (gMap->units[gMap->rowOffsets[y] + x] & UNIT_ARMY_MASK) == gActiveArmyUnitBase)
                    {
                        unit = &gUnits[gMap->units[gMap->rowOffsets[y] + x]];
                        if (unit->type <= UNIT_MECH && unit->flags != UNIT_FLAG_CARRIED)
                        {
                            target->x = x;
                            target->y = y;
                            target->movementCost = gRangeMap[y][x];
                            target++;
                        }
                    }
                    break;
                case SITE_TARGET_LANDER_CARGO:
                    if (gMap->units[gMap->rowOffsets[y] + x] != 0
                        && (gMap->units[gMap->rowOffsets[y] + x] & UNIT_ARMY_MASK) == gActiveArmyUnitBase)
                    {
                        unit = &gUnits[gMap->units[gMap->rowOffsets[y] + x]];
                        if (gIsLanderCargoType[unit->type] != 0 && unit->flags != UNIT_FLAG_CARRIED)
                        {
                            target->x = x;
                            target->y = y;
                            target->movementCost = gRangeMap[y][x];
                            target++;
                        }
                    }
                    break;
                }
            }
        }
        target->movementCost = TARGET_LIST_END;
        target = (struct AiTarget *)gAiTargetList;
        nearest = TakeNearestListEntry(target, position);
        if (nearest == TARGET_NOT_FOUND)
            return 0;
        gAiProductionSites[i].rating = nearest;
    }
    return 1;
}

/*
 * Writes to position the position of the suitable production site with the lowest rating (the
 * nearest to its target), marks it as used, and returns whether one was found.
 */
u8 TakeBestAiProductionSite(struct AiTargetPosition *position)
{
    s32 i;
    s32 bestIndex;
    u32 best;

    i = 0;
    best = PRODUCTION_SITE_USED;
    position->x = AI_POSITION_NONE;
    for (; gAiProductionSites[i].x != PRODUCTION_SITE_END; i++)
    {
        if (gAiProductionSites[i].rating < best
            && gUnitProductionSiteKinds[gPendingAction.parameter1] == gAiProductionSites[i].kind)
        {
            position->x = gAiProductionSites[i].x;
            position->y = gAiProductionSites[i].y;
            best = gAiProductionSites[i].rating;
            bestIndex = i;
        }
    }
    if (position->x == AI_POSITION_NONE)
        return FALSE;
    gAiProductionSites[bestIndex].rating = PRODUCTION_SITE_USED;
    return TRUE;
}
