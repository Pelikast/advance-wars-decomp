/*
 * Battle damage helpers: an empty hook called on the attacker's and then the defender's battle
 * record once a battle is applied.
 */

#include "battle.h"

/* Empty hook; it receives the battle record of a unit after a battle is applied and does nothing. */
void BattleResultStub(struct Combatant *combatant)
{
}

/*
 * Calls the empty hook on the attacker's and then the defender's battle record, so it has no
 * effect; no direct caller.
 */
void RunBattleResultStubs(void)
{
    BattleResultStub(&gBattleAttacker);
    BattleResultStub(&gBattleDefender);
}
