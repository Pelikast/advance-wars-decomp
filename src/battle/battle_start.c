/*
 * Starting and finishing battles: attack target selection, map battles without animation, the
 * combat screen settings and the CO power meter charge.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "versus.h"
#include "link.h"
#include "ai.h"

#define MAP_CELL_SIZE            16
#define MAP_BATTLE_HP_TILE_BASE  0x14D
#define MAP_BATTLE_HP_PALETTE    2
#define MAP_BATTLE_HP_LONG_DELAY 30
#define MAP_BATTLE_HP_STEP_DELAY 10

#define LINK_ACTION_ATTACK 4

/* Packed data passed to QueueSprite for one displayed HP digit. */
struct BattleHpSpriteData
{
    u32 unused;
    u16 tile : 10;
    u16 priority : 2;
    u16 palette : 4;
    u16 filler;
};

extern u8 gAttackingUnitSide;
extern u8 gDefendingUnitSide;
extern u8 gBattleSceneTerrainByMapTerrain[];
extern u8 gBattleSceneTerrainByUnitType[];
extern u8 gBattleSceneUnitByUnitType[];
extern u8 gBattleSceneWeaponByWeaponUsed[];
extern s32 gFaceUpPath[];
extern s32 gFaceRightPath[];
extern s32 gFaceDownPath[];
extern s32 gFaceLeftPath[];
extern u8 gMapBattleHpSprite[];

/* Price of a unit for a player, with the CO bonuses of its current power state. */
#define UNIT_COST(unit, player) \
    ((gUnitStats[(unit)->type].cost + CO_EFFECTS(player).unitModifiers[(unit)->type]->price) \
     * CO_EFFECTS(player).pricePercent / 100)

/* Lists the enemy units the selected unit can attack and starts the task for choosing one. */
void StartAttackTargetSelection(void)
{
    ListAttackTargetsInRange();
    CreateTaskGetIndex((s32)gAttackTargetSelectionTask, 0);
}

/*
 * Lists the targets in range, then starts the second task for choosing a target; its script is not
 * in the C code.
 */
void StartAlternateTargetSelection(void)
{
    ListAttackTargetsInRange();
    CreateTaskGetIndex((s32)&gAlternateTargetSelectionTask, 0);
}

/* Rebuilds the map screen and reinstalls its callbacks after the combat animation. */
void RestoreMapScreenAfterBattle(void)
{
    InitMapScreen();
    SetMapScreenCallbacks();
}

/*
 * Applies the battle results to the units, refreshes the map, marks the unit's action as done and
 * unlocks map input.
 */
void FinishBattle(void)
{
    ApplyBattleResults();
    RefreshMapUnits();
    gUnitActionDone = 1;
    UnlockMapInput();
}

/* Sends the attack to the other consoles when the task asks for it and link play is on. */
void FinishAttackerMove(void)
{
    SaveMoveOrigin();
    FinishUnitMove();
    RestoreMoveOrigin();
    if ((gTasks[gCurrentTask].work.mapBattle.attackerHp != 0) && (gGameState.linkPlay != 0))
        SendLinkUnitAction(LINK_ACTION_ATTACK, gSelectedUnitId, (u8)gActionTarget, 0);
}

/*
 * Returns the short move command list that turns the first unit toward the second, along the axis
 * where they are farther apart. The fields are reread after the branch, as in the original.
 */
s32 *GetFacingPathTowardUnit(struct Unit *unit, struct Unit *other)
{
    s32 dx;
    s32 dy;
    u8 unitX;
    u8 otherX;
    u8 unitY;
    u8 otherY;

    unitX = unit->x;
    otherX = other->x;
    dx = unitX - otherX;
    if (dx < 0)
        dx = otherX - unitX;
    unitY = unit->y;
    otherY = other->y;
    dy = unitY - otherY;
    if (dy >= 0)
    {
        if (dx < dy)
            goto block_6;
        goto block_9;
    }
    if (dx < ((s32)(otherY - unitY)))
    {
block_6:
        if ((u32)unit->y < (u32)other->y)
            return gFaceDownPath;
        return gFaceUpPath;
    }
block_9:
    if (!((u32)unit->x >= (u32)other->x))
        return gFaceRightPath;
    return gFaceLeftPath;
}

/*
 * Prepares a battle shown directly on the map: stores the displayed HP before and after for both
 * units, gets their moving sprites and turns them toward each other.
 */
void InitMapBattle(void)
{
    struct Unit *attacker;
    struct Unit *defender;

    gTasks[gCurrentTask].work.mapBattle.attackerHp = DISPLAYED_HP(gBattleSides[gAttackingUnitSide][SIDE_HP]);
    gTasks[gCurrentTask].work.mapBattle.defenderHp = DISPLAYED_HP(gBattleSides[gDefendingUnitSide][SIDE_HP]);
    gTasks[gCurrentTask].work.mapBattle.attackerFinalHp =
        DISPLAYED_HP(gBattleSides[gAttackingUnitSide][SIDE_FINAL_HP]);
    gTasks[gCurrentTask].work.mapBattle.defenderFinalHp =
        DISPLAYED_HP(gBattleSides[gDefendingUnitSide][SIDE_FINAL_HP]);

    gTasks[gCurrentTask].work.mapBattle.countdown = MAP_BATTLE_HP_LONG_DELAY;

    attacker = gUnits + gTasks[gCurrentTask].work.mapBattle.unitNumbers[gAttackingUnitSide];
    defender = gUnits + gTasks[gCurrentTask].work.mapBattle.unitNumbers[gDefendingUnitSide];

    gTasks[gCurrentTask].work.mapBattle.unitNumbers[gAttackingUnitSide + 2] =
        FindTaskByScript((s32)&gMovingUnitTask);
    gTasks[gCurrentTask].work.mapBattle.unitNumbers[gDefendingUnitSide + 2] =
        CreateMovingUnitFromUnit(defender);
    RefreshMapUnits();

    StartMovingUnitOnPath(gTasks[gCurrentTask].work.mapBattle.unitNumbers[gAttackingUnitSide + 2],
                          GetFacingPathTowardUnit(attacker, defender));
    StartMovingUnitOnPath(gTasks[gCurrentTask].work.mapBattle.unitNumbers[gDefendingUnitSide + 2],
                          GetFacingPathTowardUnit(defender, attacker));
}

/*
 * Draws the current displayed HP number of each of the two fighting units above its cell; the
 * sprite data is packed into 64 bits for QueueSprite.
 */
void DrawMapBattleHp(void)
{
    s64 spriteData;
    struct Unit *attacker;
    struct Unit *defender;

    attacker = &gUnits[gTasks[gCurrentTask].work.mapBattle.unitNumbers[gAttackingUnitSide]];
    defender = &gUnits[gTasks[gCurrentTask].work.mapBattle.unitNumbers[gDefendingUnitSide]];
    spriteData = 0;
    ((struct BattleHpSpriteData *)&spriteData)->tile =
        gTasks[gCurrentTask].work.mapBattle.attackerHp * 4 + MAP_BATTLE_HP_TILE_BASE;
    ((struct BattleHpSpriteData *)&spriteData)->palette = MAP_BATTLE_HP_PALETTE;
    ((s32 (*)(s32, s32, s32, s64, s16))QueueSprite)(
        (attacker->x * 2 + 1) * (MAP_CELL_SIZE / 2) - (s16)gMap->scrollX,
        attacker->y * MAP_CELL_SIZE - (s16)gMap->scrollY, (s32)gMapBattleHpSprite, spriteData, 0);
    ((struct BattleHpSpriteData *)&spriteData)->tile =
        gTasks[gCurrentTask].work.mapBattle.defenderHp * 4 + MAP_BATTLE_HP_TILE_BASE;
    ((struct BattleHpSpriteData *)&spriteData)->palette = MAP_BATTLE_HP_PALETTE;
    ((s32 (*)(s32, s32, s32, s64, s16))QueueSprite)(
        (defender->x * 2 + 1) * (MAP_CELL_SIZE / 2) - (s16)gMap->scrollX,
        defender->y * MAP_CELL_SIZE - (s16)gMap->scrollY, (s32)gMapBattleHpSprite, spriteData, 0);
}

/*
 * Counts the displayed HP of both units down one step at a time to their values after the battle,
 * then lets the script continue.
 */
void UpdateMapBattleHpCountdown(void)
{
    DrawMapBattleHp();

    if (--gTasks[gCurrentTask].work.mapBattle.countdown == -1)
    {
        gTasks[gCurrentTask].work.mapBattle.countdown = MAP_BATTLE_HP_STEP_DELAY;

        if (gTasks[gCurrentTask].work.mapBattle.attackerHp
            != gTasks[gCurrentTask].work.mapBattle.attackerFinalHp)
            gTasks[gCurrentTask].work.mapBattle.attackerHp--;

        if (gTasks[gCurrentTask].work.mapBattle.defenderHp
            != gTasks[gCurrentTask].work.mapBattle.defenderFinalHp)
            gTasks[gCurrentTask].work.mapBattle.defenderHp--;

        if (gTasks[gCurrentTask].work.mapBattle.attackerHp
                == gTasks[gCurrentTask].work.mapBattle.attackerFinalHp
            && gTasks[gCurrentTask].work.mapBattle.defenderHp
                   == gTasks[gCurrentTask].work.mapBattle.defenderFinalHp)
        {
            gTasks[gCurrentTask].work.mapBattle.countdown = MAP_BATTLE_HP_LONG_DELAY;
            ClearTaskUpdateFunction(gCurrentTask);
        }
    }
}

/*
 * Keeps the final HP on screen for a moment, then removes the defender's moving sprite, finishes
 * the move, applies the results and unlocks map input.
 */
void FinishMapBattle(void)
{
    DrawMapBattleHp();

    if ((s16)--gTasks[gCurrentTask].work.mapBattle.countdown == -1)
    {
        RemoveMovingUnit(gTasks[gCurrentTask].work.mapBattle.unitNumbers[gDefendingUnitSide + 2]);
        ShowUnitOnMap(gTasks[gCurrentTask].work.mapBattle.unitNumbers[gDefendingUnitSide]);
        FinishUnitMove();
        ApplyBattleResults();
        RefreshMapUnits();
        gUnitActionDone = 1;
        UnlockMapInput();
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Returns 1 if unit a should be on the right of the combat screen against unit b: the larger
 * column, or on the same column the player whose HQ is farther right.
 */
s32 IsUnitOnRightBattleSide(struct Unit *unit, struct Unit *other)
{
    if (unit->x > other->x)
        return 1;
    if (unit->x != other->x)
        return 0;
    if (gPlayers[((unit - gUnits) >> 6) + 1].hqX <= gPlayers[((other - gUnits) >> 6) + 1].hqX)
        return 0;
    return 1;
}

/*
 * Returns the combat screen terrain for a battle record: the one imposed by the unit type if any,
 * otherwise the one that matches the map terrain.
 */
u8 GetBattleSceneTerrain(struct Combatant *combatant)
{
    if (gBattleSceneTerrainByUnitType[combatant->unit->type] != 0)
        return gBattleSceneTerrainByUnitType[combatant->unit->type];
    return gBattleSceneTerrainByMapTerrain[TERRAIN_TYPE(combatant->terrain)];
}

/*
 * Makes the selected unit attack unit targetId: calculates the battle, fills the combat screen
 * settings, charges both CO power meters and starts the battle with or without animation.
 * sendOverLink tells whether to send the attack over the link; a target of 0 only uses one ammo
 * and ends the unit's move.
 */
void StartBattle(u8 targetId, u8 sendOverLink)
{
    struct Unit *target;
    u8 attackerPlayer;
    u8 defenderPlayer;
    s32 hpA;
    s32 hpB;
    s32 costA;
    s32 costB;
    s32 hpA2;
    s32 hpB2;
    s32 costA2;
    s32 costB2;
    s16 idx;
    s32 mode;

    target = &gUnits[targetId];
    attackerPlayer = ((gSelectedUnit - gUnits) >> 6) + 1;
    defenderPlayer = ((target - gUnits) >> 6) + 1;
    if (targetId == 0)
    {
        gSelectedUnit->ammo--;
        gUnitActionDone = 1;
        FinishUnitMove();
        return;
    }
    gLinkActionMessage.randomState = gRandomState;
    ((void (*)(s16, s32, void *))CalculateActualBattle)(gSelectedUnitId, targetId, &gMoveDestination);
    gAttackingUnitSide = IsUnitOnRightBattleSide(gSelectedUnit, target);
    gDefendingUnitSide = 1 - gAttackingUnitSide;
    gBattleAttackerSide = gAttackingUnitSide;
    gBattleSides[gAttackingUnitSide][SIDE_ARMY] = gPlayers[attackerPlayer].army - 1;
    ((u16 *)gBattleSides)[gDefendingUnitSide * 8] = gPlayers[defenderPlayer].army - 1;
    ((u16 *)gBattleSides + 1)[gAttackingUnitSide * 8] = gBattleSceneUnitByUnitType[gSelectedUnit->type];
    ((u16 *)gBattleSides + 1)[gDefendingUnitSide * 8] = gBattleSceneUnitByUnitType[target->type];
    ((u16 *)gBattleSides + 2)[gAttackingUnitSide * 8] =
        gBattleSceneWeaponByWeaponUsed[gBattleAttacker.weapon];
    ((u16 *)gBattleSides + 2)[gDefendingUnitSide * 8] =
        gBattleSceneWeaponByWeaponUsed[gBattleDefender.weapon];
    ((u16 *)gBattleSides + 3)[gAttackingUnitSide * 8] = gBattleAttacker.terrain;
    ((u16 *)gBattleSides + 3)[gDefendingUnitSide * 8] = gBattleDefender.terrain;
    ((u16 *)gBattleSides + 4)[gAttackingUnitSide * 8] = gPlayers[((gSelectedUnit - gUnits) >> 6) + 1].co;
    ((u16 *)gBattleSides + 4)[gDefendingUnitSide * 8] = gPlayers[((target - gUnits) >> 6) + 1].co;
    ((u16 *)gBattleSides + 5)[gAttackingUnitSide * 8] = gSelectedUnit->hp;
    ((u16 *)gBattleSides + 5)[gDefendingUnitSide * 8] = target->hp;
    ((u16 *)gBattleSides + 6)[gAttackingUnitSide * 8] = gBattleAttacker.remainingHp;
    ((u16 *)gBattleSides + 6)[gDefendingUnitSide * 8] = gBattleDefender.remainingHp;
    ((u16 *)gBattleSides + 7)[gAttackingUnitSide * 8] = gBattleAttacker.terrainDefense;
    ((u16 *)gBattleSides + 7)[gDefendingUnitSide * 8] = gBattleDefender.terrainDefense;
    gBattleUnits[gAttackingUnitSide] = gSelectedUnit;
    gBattleUnits[gDefendingUnitSide] = target;
    gBattleWeather = gGameState.weather;

    hpB = DISPLAYED_HP(target->hp);
    costB = UNIT_COST(target, defenderPlayer);
    hpA = DISPLAYED_HP(gSelectedUnit->hp);
    costA = UNIT_COST(gSelectedUnit, attackerPlayer);
    AddToCoPowerMeter(attackerPlayer, (hpA - DISPLAYED_HP(gBattleAttacker.remainingHp)) * costA
                                          + (hpB - DISPLAYED_HP(gBattleDefender.remainingHp)) * costB / 4);

    hpA2 = DISPLAYED_HP(gSelectedUnit->hp);
    costA2 = UNIT_COST(gSelectedUnit, attackerPlayer);
    hpB2 = DISPLAYED_HP(target->hp);
    costB2 = UNIT_COST(target, defenderPlayer);
    AddToCoPowerMeter(defenderPlayer, (hpB2 - DISPLAYED_HP(gBattleDefender.remainingHp)) * costB2
                                          + (hpA2 - DISPLAYED_HP(gBattleAttacker.remainingHp)) * costA2 / 4);

    mode = gGameState.animationOption;
    if (mode == 3)
        mode = gPlayers[gActivePlayer].controller == 1 ? 2 : 0;
    if (mode != 0)
    {
        ResetBlendAndWindows();
        idx = CreateTaskGetIndex((s32)&gAnimatedBattleTask, 0);
        gTasks[idx].work.mapBattle.attackerHp = sendOverLink;
    }
    else
    {
        ResetBlendAndWindows();
        idx = CreateTaskGetIndex((s32)&gUnanimatedBattleTask, 0);
        gTasks[idx].work.mapBattle.attackerHp = sendOverLink;
    }
    LockMapInput();
}
