/*
 * Scripted battle scenes shown in the opening and credits: starts and stops the demo battle and
 * installs the menu callbacks when the credits are not running.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "ai.h"
#include "title.h"

/* Script and data symbols used only by this file. */
extern u8 gBattleSceneTaskScript;
extern u8 gDemoBattleTaskScript;
extern u8 gDemoBattleUnit[8];

/*
 * Starts a staged combat animation of the opening or credits. The parameters give, for the left
 * side then the right side, the CO, the army, the terrain, the unit and the weapon (all unit,
 * army and terrain numbers counted from 1), then the HP before and after the attack; finally come
 * the attacking side, the weather and the time at which the animation timer stops.
 */
void StartDemoBattle(u8 leftCo, u8 leftArmy, u8 leftTerrain, u8 leftUnit, u8 leftWeapon, u8 leftHp,
                     u8 leftFinalHp, u8 rightCo, u8 rightArmy, u8 rightTerrain, u8 rightUnit, u8 rightWeapon,
                     u8 rightHp, u8 rightFinalHp, u8 attackerSide, u8 weather, u16 timerStopTime)
{
    gIsScreenHidden = 0;
    gBattleAttackerSide = attackerSide;
    gBattleSides[0][SIDE_ARMY] = leftArmy - 1;
    gBattleSides[1][SIDE_ARMY] = rightArmy - 1;
    gBattleSides[0][SIDE_UNIT_TYPE] = leftUnit - 1;
    gBattleSides[1][SIDE_UNIT_TYPE] = rightUnit - 1;
    gBattleSides[0][SIDE_WEAPON] = leftWeapon;
    gBattleSides[1][SIDE_WEAPON] = rightWeapon;
    gBattleSides[0][SIDE_TERRAIN] = leftTerrain;
    gBattleSides[1][SIDE_TERRAIN] = rightTerrain;
    gBattleSides[0][SIDE_CO] = leftCo;
    gBattleSides[1][SIDE_CO] = rightCo;
    gBattleSides[0][SIDE_HP] = leftHp;
    gBattleSides[1][SIDE_HP] = rightHp;
    gBattleSides[0][SIDE_FINAL_HP] = leftFinalHp;
    gBattleSides[1][SIDE_FINAL_HP] = rightFinalHp;
    gBattleSides[0][SIDE_TERRAIN_DEFENSE] = gTerrainInfo[leftTerrain].defense;
    gBattleSides[1][SIDE_TERRAIN_DEFENSE] = gTerrainInfo[rightTerrain].defense;

    gDemoBattleUnit[1] = 0;
    gBattleUnits[0] = (struct Unit *)gDemoBattleUnit;
    gBattleUnits[1] = (struct Unit *)gDemoBattleUnit;
    gBattleWeather = weather;

    InitBattleStateFlags();

    gBattleStateFlags.isStaged = 1;
    gBattleStateFlags.showsHud = 0;
    gBattleStateFlags.showsOneSide = 0;
    gBattleStateFlags.showsLeftSide = 0;
    gBattleStateFlags.scrollsLeftSide = 0;
    gBattleStateFlags.scrollsRightSide = 0;
    gBattleStateFlags.playsAdvance = 0;
    gBattleStateFlags.timerStopTime = timerStopTime;

    CreateTask(&gDemoBattleTaskScript, 0);
}

/*
 * First step of the demo battle script (opening and credits): installs the standard menu main and
 * vertical blank callbacks, unless the credits script is running.
 */
void SetMenuCallbacksOutsideCredits(void)
{
    if (FindTaskByScript(&gCreditsTaskScript) == -1)
    {
        SetVBlankCallback((s32)&UpdateMenuVBlank + 1);
        SetMainCallback((s32)&UpdateMenuFrame + 1);
    }
}

/*
 * Returns 1 if the task script of the staged battles of the opening and credits is running,
 * otherwise 0.
 */
u8 IsDemoBattleRunning(void)
{
    s32 notRunning;

    notRunning = ~FindTaskByScript(&gDemoBattleTaskScript);
    return (u32)((0 - notRunning) | notRunning) >> 31;
}

/*
 * Stops the staged battle of the opening or credits: ends all sprite animations and its sound,
 * scene and main task scripts, then resets the frame skip.
 */
void StopDemoBattle(void)
{
    EndAllSpriteAnimations();
    EndTaskByScript(&gBattleSoundTaskScript);
    EndTaskByScript(&gBattleSceneTaskScript);
    EndTaskByScript(&gDemoBattleTaskScript);
    ResetFrameSkip();
}
