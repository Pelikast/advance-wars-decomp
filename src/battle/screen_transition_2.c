/*
 * Screen transitions around battles: opening and closing the battle screen, and hiding and
 * showing the map during a turn handover.
 */

#include "system.h"
#include "battle.h"

/* Scripts of the four transitions. */
extern const u8 gBattleOpeningTransitionTask[];
extern const u8 gBattleClosingTransitionTask[];
extern const u8 gMapClosingTransitionTask[];
extern const u8 gMapOpeningTransitionTask[];

/*
 * Starts the transition that plays before the combat animation, as the first step after the move
 * in the animated battle script.
 */
void StartBattleOpeningTransition(void)
{
    CreateTask(gBattleOpeningTransitionTask, 0);
}

/*
 * Starts the transition that plays after the combat animation, once the map screen has been
 * restored.
 */
void StartBattleClosingTransition(void)
{
    CreateTask(gBattleClosingTransitionTask, 0);
}

/*
 * Starts the transition that hides the map when the turn is handed over; it uses the same first
 * effect as the transition into battle.
 */
void StartMapClosingTransition(void)
{
    CreateTask(gMapClosingTransitionTask, 0);
}

/*
 * Starts the transition that shows the map again during the turn handover; it uses the same effect
 * as the transition back from battle.
 */
void StartMapOpeningTransition(void)
{
    CreateTask(gMapOpeningTransitionTask, 0);
}
