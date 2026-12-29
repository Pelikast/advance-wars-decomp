/*
 * Battle calculation: weapon choice, damage with the CO bonuses, luck and terrain defense,
 * counterattack, then the result written into the two units.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"
#include "lib.h"

#define MAX_TERRAIN_DEFENSE 50

#define BASE_LUCK  10
#define FIXED_LUCK 5 /* used when there is no random luck */

enum
{
    WEAPON_NONE = 0,
    WEAPON_MAIN = 1,
    WEAPON_SECONDARY = 5
};

/* Damage of the main weapon against a dived submarine, by type of the attacker minus 1. */
extern u8 gDamageAgainstDivedUnits[];

/* Number of the player who owns a unit: each army has 64 places in the unit table. */
#define UNIT_OWNER(unit) ((((unit) - gUnits) >> 6) + 1)

/* Damage raised or lowered by the attack bonuses of the attacker's CO. */
#define APPLY_ATTACK(damage) \
    ((damage) ? (damage) * CO_EFFECTS(attackingPlayer).unitModifiers[attacker->unit->type]->attackPercent \
                    / 100 * CO_EFFECTS(attackingPlayer).attackPercent / 100 \
              : 0)

/* Damage raised or lowered by the defense bonuses of the defender's CO. */
#define APPLY_DEFENSE(damage) \
    Div((damage) \
            * Div(CO_EFFECTS(defendingPlayer).defensePercent \
                      * CO_EFFECTS(defendingPlayer).unitModifiers[defender->unit->type]->defensePercent, \
                  100), \
        100)

/*
 * Returns the defense in percent that a terrain gives to a unit type of a player, with the CO bonus
 * and a maximum of 50. It is 0 for air units.
 */
s8 GetTerrainDefense(u16 player, s8 terrain, u8 unitType)
{
    if (gUnitStats[unitType].domain == DOMAIN_AIR)
        return 0;
    if (gTerrainInfo[terrain].defense + CO_EFFECTS(player).unitModifiers[unitType]->terrainDefense
        < MAX_TERRAIN_DEFENSE)
        return gTerrainInfo[terrain].defense + CO_EFFECTS(player).unitModifiers[unitType]->terrainDefense;
    return MAX_TERRAIN_DEFENSE;
}

/* Fills the battle record of a unit: terrain, HP and ammo, with no weapon chosen and no damage yet. */
void InitCombatant(struct Combatant *combatant, s16 unitNumber)
{
    struct Unit *unit = &gUnits[unitNumber];
    u16 terrain;

    combatant->unit = unit;
    terrain = TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[unit->y] + unit->x]);
    combatant->terrain = terrain;
    combatant->terrainDefense = GetTerrainDefense(UNIT_OWNER(unit), terrain, unit->type);
    combatant->remainingHp = combatant->unit->hp;
    combatant->ammo = combatant->unit->ammo;
    combatant->weapon = WEAPON_NONE;
    combatant->baseDamage = 0;
    combatant->damageReceived = 0;
}

/*
 * Computes the damage of both weapons at a distance, with the CO attack and defense bonuses, and
 * keeps the stronger weapon. Ranged fire is allowed only to the unit that starts the battle, not
 * in a counterattack.
 */
void ChooseWeaponAndDamage(struct Combatant *attacker, struct Combatant *defender, s16 distance,
                           u8 isFirstStrike)
{
    u16 attackingPlayer = UNIT_OWNER(attacker->unit);
    u16 defendingPlayer = UNIT_OWNER(defender->unit);
    u16 mainDamage = 0;
    u16 secondaryDamage = 0;
    u16 secondaryBaseDamage = 0;
    struct UnitStats *stats = &gUnitStats[attacker->unit->type];

    if (distance == 1)
    {
        secondaryBaseDamage = gSecondaryWeaponDamage[attacker->unit->type - 1][defender->unit->type - 1];
        if (secondaryBaseDamage)
        {
            secondaryDamage =
                APPLY_ATTACK(gSecondaryWeaponDamage[attacker->unit->type - 1][defender->unit->type - 1]);
            secondaryDamage = APPLY_DEFENSE(secondaryDamage);
        }
        if (stats->minRange == 1 && attacker->unit->ammo)
        {
            if (defender->unit->flags & UNIT_FLAG_DIVED)
                mainDamage = APPLY_ATTACK(gDamageAgainstDivedUnits[attacker->unit->type - 1]);
            else
                mainDamage =
                    APPLY_ATTACK(gMainWeaponDamage[attacker->unit->type - 1][defender->unit->type - 1]);
            mainDamage = APPLY_DEFENSE(mainDamage);
        }
    }
    else if (stats->minRange <= distance
             && distance
                    <= (stats->maxRange > 1
                            ? stats->maxRange
                                  + CO_EFFECTS(attackingPlayer).unitModifiers[attacker->unit->type]->range
                            : stats->maxRange)
             && attacker->unit->ammo && isFirstStrike == TRUE)
    {
        if (defender->unit->flags & UNIT_FLAG_DIVED)
            mainDamage = APPLY_ATTACK(gDamageAgainstDivedUnits[attacker->unit->type - 1]);
        else
            mainDamage = APPLY_ATTACK(gMainWeaponDamage[attacker->unit->type - 1][defender->unit->type - 1]);
        mainDamage = APPLY_DEFENSE(mainDamage);
    }

    if (mainDamage <= secondaryDamage)
    {
        if (secondaryBaseDamage)
        {
            attacker->weapon = WEAPON_SECONDARY;
            attacker->baseDamage = secondaryDamage;
        }
    }
    else
    {
        attacker->weapon = WEAPON_MAIN;
        attacker->baseDamage = mainDamage;
        attacker->ammo--;
    }
}

/*
 * Scales the damage and the terrain defense of a unit by its displayed HP, then adds the luck:
 * random within the limits of the CO, or fixed when one of the game settings asks for it.
 */
void ApplyHpAndLuckToDamage(struct Combatant *combatant)
{
    s32 luck;

    combatant->damage = Div(
        combatant->unit->hp != 0 ? (s16)combatant->baseDamage * (Div(combatant->unit->hp - 1, 10) + 1) : 0,
        10);
    combatant->scaledTerrainDefense =
        Div(combatant->unit->hp != 0 ? combatant->terrainDefense * (Div(combatant->unit->hp - 1, 10) + 1) : 0,
            10);
    combatant->damageWithoutLuck = combatant->damage;
    if (combatant->damageWithoutLuck != 0)
    {
        if ((u8)gGameState.fixedLuck == 0)
        {
            luck = GetRandomNumber();
            luck = DivRem(luck, CO_EFFECTS(UNIT_OWNER(combatant->unit)).luckBonus + BASE_LUCK);
            combatant->damage += luck - CO_EFFECTS(UNIT_OWNER(combatant->unit)).luckReduction;
            if (combatant->damage < 0)
                combatant->damage = 0;
            combatant->maxDamage = combatant->damageWithoutLuck
                                   + (CO_EFFECTS(UNIT_OWNER(combatant->unit)).luckBonus + BASE_LUCK);
        }
        else
        {
            combatant->maxDamage = combatant->damage = combatant->damageWithoutLuck + FIXED_LUCK;
        }
    }
}

/* Computes the damage a unit takes from its enemy after terrain defense, and the HP it has left. */
void CalculateDamageTaken(struct Combatant *target, struct Combatant *enemy)
{
    s32 damage = Div((100 - target->scaledTerrainDefense) * enemy->damage, 100);

    target->damageReceived = damage;
    target->remainingHp = target->unit->hp - damage;
}

/*
 * Computes the damage done by the attacker, then the counterattack, scaled by the HP the defender
 * has left.
 */
void CalculateAttackAndCounter(struct Combatant *attacker, struct Combatant *defender)
{
    s16 defenderHp;
    s32 remainingHp; /* needed to match */

    CalculateDamageTaken(defender, attacker);
    remainingHp = defender->remainingHp;
    defenderHp = 0;
    if (remainingHp >= 0)
        defenderHp = defender->remainingHp;
    defender->damage = Div((s16)defender->baseDamage * defenderHp, 100);
    CalculateDamageTaken(attacker, defender);
}

/*
 * Raises negative remaining HP to 0. If both units would be destroyed, the one that was hit less
 * hard keeps 1 HP.
 */
void PreventMutualDestruction(struct Combatant *attacker, struct Combatant *defender)
{
    if (attacker->remainingHp <= 0 && defender->remainingHp <= 0)
    {
        if (attacker->remainingHp < defender->remainingHp)
        {
            defender->remainingHp = 1;
            attacker->remainingHp = 0;
        }
        else
        {
            attacker->remainingHp = 1;
            defender->remainingHp = 0;
        }
        return;
    }
    if (attacker->remainingHp < 0)
        attacker->remainingHp = 0;
    if (defender->remainingHp < 0)
        defender->remainingHp = 0;
}

/*
 * Computes the whole result of one unit attacking another from a given position, and stores it in
 * the two battle records. The attacker is moved there only during the calculation.
 */
void CalculateBattle(s16 attackerNumber, u16 defenderNumber, struct CellPosition *attackPosition)
{
    struct CellPosition savedPosition;
    s32 distance;
    s32 rowDistance;

    savedPosition.value.cell.x = gUnits[attackerNumber].x;
    gUnits[attackerNumber].x = attackPosition->value.cell.x;
    savedPosition.value.cell.y = gUnits[attackerNumber].y;
    gUnits[attackerNumber].y = attackPosition->value.cell.y;

    InitCombatant(&gBattleAttacker, attackerNumber);
    InitCombatant(&gBattleDefender, defenderNumber);

    distance = gBattleAttacker.unit->x - gBattleDefender.unit->x;
    if (distance < 0)
        distance = -distance;
    rowDistance = gBattleAttacker.unit->y - gBattleDefender.unit->y;
    if (rowDistance < 0)
        rowDistance = -rowDistance;
    distance += rowDistance;

    ((void (*)(struct Combatant *, struct Combatant *, s32, s32))ChooseWeaponAndDamage)(
        &gBattleAttacker, &gBattleDefender, distance, TRUE);
    ((void (*)(struct Combatant *, struct Combatant *, s32, s32))ChooseWeaponAndDamage)(
        &gBattleDefender, &gBattleAttacker, distance, FALSE);
    /* The second argument, attacker or defender, is ignored by the function. */
    ((void (*)(struct Combatant *, s32))ApplyHpAndLuckToDamage)(&gBattleAttacker, 0);
    ((void (*)(struct Combatant *, s32))ApplyHpAndLuckToDamage)(&gBattleDefender, 1);
    CalculateAttackAndCounter(&gBattleAttacker, &gBattleDefender);

    gBattleAttacker.damageWithoutLuck =
        Div((100 - gBattleDefender.scaledTerrainDefense) * gBattleAttacker.damageWithoutLuck, 100);
    gBattleDefender.damageWithoutLuck =
        Div((100 - gBattleAttacker.scaledTerrainDefense) * gBattleDefender.damageWithoutLuck, 100);

    PreventMutualDestruction(&gBattleAttacker, &gBattleDefender);

    gUnits[attackerNumber].x = savedPosition.value.cell.x;
    gUnits[attackerNumber].y = savedPosition.value.cell.y;
}

/*
 * Adds the displayed HP lost by each unit to a counter of its enemy, set back to 1 above 99. The
 * counter has only one bit left: probably the remains of an experience system.
 */
void AddBattleExperience(struct Combatant *attacker, struct Combatant *defender)
{
    attacker->unit->damageDealt += DISPLAYED_HP(defender->unit->hp) - DISPLAYED_HP(defender->remainingHp);
    defender->unit->damageDealt += DISPLAYED_HP(attacker->unit->hp) - DISPLAYED_HP(attacker->remainingHp);

    if (attacker->unit->damageDealt > 99)
        attacker->unit->damageDealt = 1;
    if (defender->unit->damageDealt > 99)
        defender->unit->damageDealt = 1;
}

/*
 * Writes the remaining HP and ammo of a battle record into its unit, and starts the destruction of
 * the unit if no HP is left.
 */
void ApplyBattleResultToUnit(struct Combatant *combatant)
{
    s32 oldHp = DISPLAYED_HP(combatant->unit->hp);
    u16 lostHp;

    if (combatant->remainingHp != 0)
        lostHp = oldHp - 1 - Div(combatant->remainingHp - 1, 10);
    else
        lostHp = oldHp;
    ((void (*)(struct Unit *, u16))ChargeCoPowerFromLostHp)(combatant->unit, lostHp);
    combatant->unit->hp = combatant->remainingHp;
    combatant->unit->ammo = combatant->ammo;
    if (combatant->unit->hp == 0)
        StartUnitDestruction(combatant->unit);
}

/*
 * Applies the computed battle to both units and counts each destroyed unit for the player who
 * destroyed it.
 */
void ApplyBattleResults(void)
{
    struct Combatant *attacker = &gBattleAttacker;
    struct Combatant *defender = &gBattleDefender;

    AddBattleExperience(&gBattleAttacker, &gBattleDefender);
    if (attacker->remainingHp <= 0)
    {
        ((void (*)(u8, u8, u8))CountUnitDestroyedThisTurn)(UNIT_OWNER(defender->unit),
                                                           UNIT_OWNER(attacker->unit), attacker->unit->type);
    }
    if (defender->remainingHp <= 0)
    {
        ((void (*)(u8, u8, u8))CountUnitDestroyedThisTurn)(UNIT_OWNER(attacker->unit),
                                                           UNIT_OWNER(defender->unit), defender->unit->type);
    }
    ApplyBattleResultToUnit(attacker);
    ApplyBattleResultToUnit(defender);
}

/*
 * Computes a battle without applying it, for the damage forecast, the list of targets and the
 * computer player. The attack position is a third argument given by the callers: it is not declared
 * here, but reaches CalculateBattle untouched.
 */
void CalculateBattleForecast(s16 attackerNumber, s16 defenderNumber)
{
    ((void (*)(s16, s16))CalculateBattle)(attackerNumber, defenderNumber);
}

/* Same as CalculateBattleForecast, but called only when a battle really starts. */
void CalculateActualBattle(s16 attackerNumber, s16 defenderNumber)
{
    ((void (*)(s16, s16))CalculateBattle)(attackerNumber, defenderNumber);
}
