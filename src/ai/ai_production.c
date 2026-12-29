/*
 * AI production: runs the building phase of the computer player and decides what to produce for each
 * unit it builds. The choices themselves are in ai_production_choice.c.
 */

#include "ai.h"

#define UNITS_PER_ARMY 0x40

enum
{
    AI_STATE_END_TURN = 4,
    AI_ROLE_FOOT_SOLDIER = 1
};

extern s32 gAiUnitCount;
extern s32 gAiCombatVehicleCount;
extern s32 gAiWantedSubmarineCount;
extern u8 gIsCombatVehicleType[];

/*
 * Production phase of the computer player: lists its free production sites, tries to buy one unit
 * for each, then goes to the state that ends the turn.
 */
void RunAiProduction(void)
{
    s16 mechChance;
    s32 siteCount;
    s32 sitesLeft;

    mechChance = 0;
    CalculateAiMechChance((u16 *)&mechChance);
    siteCount = ListAiFreeProductionSites();
    gAiWantedSubmarineCount = CountEnemyUnitsOfType(UNIT_BATTLESHIP);
    sitesLeft = siteCount;
    if (sitesLeft > 0)
    {
        do
        {
            ((s32 (*)(s32))ProduceAiUnit)(mechChance);
            sitesLeft -= 1;
        } while (sitesLeft != 0);
    }
    gAiState = AI_STATE_END_TURN;
}

/*
 * Counts the army of the active player, chooses the next unit type by trying several criteria in
 * order, and buys it. mechChance is the percent chance of a Mech instead of an Infantry.
 */
void ProduceAiUnit(u16 mechChance)
{
    s32 i;

    gPendingAction.parameter1 = 0;
    gAiUnitCount = gAiCombatVehicleCount = 0;

    for (i = gActiveArmyUnitBase; i < gActiveArmyUnitBase + UNITS_PER_ARMY; i++)
    {
        if (gUnits[i].type != 0)
            gAiUnitCount++;

        if (gIsCombatVehicleType[gUnits[i].type] != 0)
            gAiCombatVehicleCount++;
    }

    gAiWorkValue = CountOwnUnitsByRole(AI_ROLE_FOOT_SOLDIER);
    ((s32 (*)(s32))ChooseAiFootSoldierProduction)((s16)mechChance);
    ChooseAiTransportProduction();
    ChooseAiCounterProduction();
    ChooseAiSubmarineProduction();
    ChooseAiBalancedProduction();

    if (gPendingAction.parameter1 != 0)
        BuyChosenAiUnit();
}
