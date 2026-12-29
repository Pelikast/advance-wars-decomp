/*
 * CO Powers: power meter, readiness and activation, then the unit effects, map effect, tsunami
 * and meteor powers.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"
#include "sound.h"
#include "lib.h"

extern u8 gCoPowerUnitEffectsTask;
extern u8 gTsunamiHitTask;
extern struct CoPowerUnitEffect gCoPowerUnitEffects[];
extern u8 gTsunamiTiles[];
extern u16 gTsunamiTilemap[];
extern u16 gTsunamiPalette[];

extern u8 gTsunamiScreenEffectTask;
extern u8 gTsunamiPowerScript;

extern u8 gMeteorPowerScript;

/* Sets the CO Power meter of a player. */
void SetCoPowerMeter(u8 player, s32 value)
{
    gPlayers[player].coPowerMeter = value;
}

/*
 * Adds an amount to a player's power meter, up to the cost of the CO Power, if CO Powers are
 * allowed and the player's power is not active. A negative meter is disabled and stays unchanged.
 */
void AddToCoPowerMeter(u8 player, s32 amount)
{
    s32 meter;

    if (gGameState.coPowersEnabled != 0 && (IsCoPowerActive(player) << 0x10) == 0)
    {
        meter = gPlayers[player].coPowerMeter;
        if (meter >= 0)
        {
            if (meter + amount > GetCoPowerCost(player))
                gPlayers[player].coPowerMeter = GetCoPowerCost(player);
            else
                gPlayers[player].coPowerMeter = gPlayers[player].coPowerMeter + amount;
        }
    }
}

/* Returns nonzero if a player's CO Power is currently in effect. */
s32 IsCoPowerActive(u8 player)
{
    return gPlayers[player].coPowerState;
}

/* Ends a player's CO Power. */
void ClearCoPowerActive(u8 player)
{
    gPlayers[player].coPowerState = 0;
}

/* Returns the current value of a player's power meter. */
s32 GetCoPowerMeter(u8 player)
{
    return gPlayers[player].coPowerMeter;
}

/*
 * Returns the meter value a player needs for a CO Power: the CO's base cost plus 20% for each
 * previous use, or 200% from the tenth use on.
 */
s32 GetCoPowerCost(u8 player)
{
    u32 percent;
    u8 *coData;
    u32 offset;

    if ((u32)GetCoPowerUseCount(player) > 9U)
        percent = 0xC8;
    else
        percent = (u32)((GetCoPowerUseCount(player) * 0x140000) + 0x640000) >> 0x10;

    coData = (u8 *)gCoData;
    offset = gPlayers[player].co * sizeof(struct CoData);
    coData += 8;
    return Div(percent * *(u32 *)(coData + offset), 100);
}

/* Returns 1 if the power meter has reached the cost of the CO Power. */
s32 IsCoPowerReady(u8 player)
{
    s32 meter;

    meter = GetCoPowerMeter(player);
    if (!(meter < GetCoPowerCost(player)))
        return 1;
    return 0;
}

/*
 * Returns 1 the first time a player's meter is found full, setting a flag so that it is not
 * reported again until the power is used.
 */
u8 CheckCoPowerNewlyReady(u8 player)
{
    if (gPlayers[player].coPowerReadyReported == 0 && (IsCoPowerReady(player) << 0x18) != 0)
    {
        gPlayers[player].coPowerReadyReported = 1;
        return 1;
    }
    return 0;
}

/* Adds one to the number of CO Powers a player has used, up to 255. */
void IncrementCoPowerUseCount(u8 player)
{
    if (gPlayers[player].coPowerUseCount != 0xFF)
        gPlayers[player].coPowerUseCount++;
}

/* Returns the number of CO Powers a player has used. */
u8 GetCoPowerUseCount(u8 player)
{
    return gPlayers[player].coPowerUseCount;
}

/*
 * Makes a player use the CO Power: counts the use, clears the ready report flag and starts the
 * CO Power sequence.
 */
void UseCoPower(u8 player)
{
    IncrementCoPowerUseCount(player);
    gPlayers[player].coPowerReadyReported = 0;
    StartCoPowerSequence(player);
}

/*
 * Marks the active player's CO Power as in effect, resets the background 0 scroll and redraws
 * the map.
 */
void SetCoPowerActive(void)
{
    gBg0ScrollX = 0;
    gBg0ScrollY = 0;
    gPlayers[gActivePlayer].coPowerState = 1;
    RedrawMap();
}

/*
 * Starts the task that goes through the active player's units and applies the CO Power to each;
 * used directly as the power of COs 2, 4, 5 and 6.
 */
void StartCoPowerUnitEffects(void)
{
    CreateTask(&gCoPowerUnitEffectsTask, 0);
}

/* Power of CO 3 (Olaf): plays a sound, changes the weather to snow and activates the power. */
void StartOlafPower(void)
{
    PlaySoundEffect(0x23);
    StartWeatherChange(1);
    SetCoPowerActive();
}

/* Power of CO 0 (probably Nell): plays a sound and starts the effect on all her units. */
void StartNellPower(void)
{
    PlaySoundEffect(0xC4);
    StartCoPowerUnitEffects();
}

/* Unit test for the powers of COs 0 and 6, which affect every unit; always returns 1. */
s32 IsUnitAffectedByArmyWidePower(void)
{
    return 1;
}

/* Unit test for the power of CO 1 (Andy), which repairs every unit; always returns 1. */
s32 IsUnitAffectedByAndyPower(void)
{
    return 1;
}

/*
 * Unit test for the power of CO 2 (Max): returns 1 unless the unit is carried, is a foot soldier
 * (Infantry or Mech) or is an indirect unit.
 */
s32 IsUnitAffectedByMaxPower(struct Unit *unit)
{
    long type;

    if ((unit->flags & UNIT_FLAG_CARRIED) || unit->type == UNIT_INFANTRY)
        return 0;
    if (unit->type == UNIT_MECH)
        return 0;
    if ((type = unit->type, unit->type != UNIT_ARTILLERY) && unit->type != UNIT_ROCKETS
        && unit->type != UNIT_MISSILES && unit->type != UNIT_BATTLESHIP)
    {
        if (unit)
            return 1;
        else
            return 1;
    }
    return 0;
}

/*
 * Unit test for the power of CO 5 (Grit): returns 1 if the unit is an indirect unit and is not
 * carried.
 */
s32 IsUnitAffectedByGritPower(struct Unit *unit)
{
    u8 type;

    if ((unit->flags & UNIT_FLAG_CARRIED)
        || ((type = unit->type, type != UNIT_ARTILLERY) && type != UNIT_ROCKETS && type != UNIT_MISSILES
            && type != UNIT_BATTLESHIP))
        return 0;
    return 1;
}

/*
 * Unit test for the power of CO 4 (Sami): returns 1 if the unit is a foot soldier and is not
 * carried.
 */
s32 IsUnitAffectedBySamiPower(struct Unit *unit)
{
    if ((unit->flags & UNIT_FLAG_CARRIED) || (u32)unit->type > 2U)
        return 0;
    return 1;
}

/*
 * Unit test for the power of CO 8 (Eagle): returns 1 if the unit is not a foot soldier, has
 * already acted and is not carried.
 */
s32 IsUnitAffectedByEaglePower(struct Unit *unit)
{
    u8 flags;

    if (!((unit->flags & UNIT_FLAG_CARRIED) || (u32)unit->type <= 2U
          || !(UNIT_FLAG_ACTED & (flags = unit->flags))))
        return 1;
    return 0;
}

/*
 * Unit effect of Andy's power: repairs the unit by 2 displayed HP plus the repair bonuses of the
 * CO and of the unit type, with the player's funds set to 999999 during the call and restored
 * afterwards so that it costs nothing.
 */
void RepairUnitForFree(struct Unit *unit)
{
    u32 savedFunds;
    s8 unitRepairBonus;

    savedFunds = gPlayers[gActivePlayer].funds;
    gPlayers[gActivePlayer].funds = 999999;
    unitRepairBonus = CO_EFFECTS(gActivePlayer).unitModifiers[unit->type]->repairBonus;
    RepairUnit(unit, unitRepairBonus + (CO_EFFECTS(gActivePlayer).repairBonus + 2), 0);
    gPlayers[gActivePlayer].funds = savedFunds;
}

/* Unit effect of Eagle's power: clears the acted flag of a unit so that it can act again. */
void ClearUnitActedFlag(struct Unit *unit)
{
    unit->flags = (u8)(0xFE & unit->flags);
}

/* Empty unit effect, for CO Powers that change nothing directly on each unit. */
void ApplyNoUnitEffect(void)
{
}

/*
 * Prepares the CO Power unit effect task: loads the effect picture and palette of the active CO
 * and starts at the first unit. Unlocks the map input and ends the task if this CO has no unit
 * test.
 */
void InitCoPowerUnitEffects(struct Task *task)
{
    if (gCoPowerUnitEffects[gPlayers[gActivePlayer].co].isUnitAffected == 0)
    {
        UnlockMapInput();
        gScriptCancelRequested = 0;
        EndTaskByPointer(task);
        return;
    }
    LoadCoPowerMapEffectGraphicsDefault(gCoPowerUnitEffects[gPlayers[gActivePlayer].co].pictureNumber,
                                        gCoPowerUnitEffects[gPlayers[gActivePlayer].co].paletteNumber);
    task->work.coPowerUnitEffects.unitIndex = 1;
    task->work.coPowerUnitEffects.delay = 0;
}

/*
 * Applies the CO Power to the active player's affected units one after the other, moving the view
 * to each visible unit and showing the effect on it.
 */
void UpdateCoPowerUnitEffects(struct Task *task)
{
    struct Unit *unit;

    task->work.coPowerUnitEffects.delay++;
    if (FindTaskByScript(&gMapScrollTask) == -1 && task->work.coPowerUnitEffects.delay > 4)
    {
        task->work.coPowerUnitEffects.delay = 0;
        for (; task->work.coPowerUnitEffects.unitIndex <= 50; task->work.coPowerUnitEffects.unitIndex++)
        {
            unit = &gUnits[gActiveArmyUnitBase + task->work.coPowerUnitEffects.unitIndex];
            if (unit->type != 0 && (u8)gCoPowerUnitEffects[gPlayers[gActivePlayer].co].isUnitAffected(unit))
            {
                if (gMap->drawnVision[gMap->rowOffsets[unit->y] + unit->x] == 0
                    || (unit->flags & UNIT_FLAG_CARRIED))
                {
                    gCoPowerUnitEffects[gPlayers[gActivePlayer].co].applyToUnit(unit);
                }
                else
                {
                    ScrollMapToCell(unit->x, unit->y);
                    if (FindTaskByScript(&gMapScrollTask) != -1)
                        return;
                    gCoPowerUnitEffects[gPlayers[gActivePlayer].co].applyToUnit(unit);
                    StartCoPowerMapEffectDefault(unit->x, unit->y);
                }
                task->work.coPowerUnitEffects.unitIndex++;
                break;
            }
        }
        if (task->work.coPowerUnitEffects.unitIndex == 51)
            ClearTaskUpdateFunction(gCurrentTask);
        RedrawMap();
    }
}

/* Power of CO 8 (Eagle): starts the unit effect task, which lets the units act again. */
void StartEaglePower(char *dst, const char *src)
{
    ((void *(*)(void *, void *))StartCoPowerUnitEffects)(dst, src);
}

/* Power of CO 1 (Andy): starts the unit effect task, which repairs all the units. */
void StartAndyPower(char *dst, const char *src)
{
    ((void *(*)(void *, void *))StartCoPowerUnitEffects)(dst, src);
}

/*
 * Loads the tiles, tilemap and palette of the full-screen background 0 picture shown during the
 * power that damages all enemies, probably Drake's wave.
 */
void LoadTsunamiGraphics(void)
{
    QueueCopy(gTsunamiTiles, (void *)((gBg0Cnt.tilesetBlock << 0xE) + 0x06004E40), 0x800);
    DrawTilemapRect(gBg0TilemapBuffer, gTsunamiTilemap, 0, 0, 0x8272);
    LoadPalette(gTsunamiPalette, 0x100, 0x20);
    RequestBg0TilemapUpdate();
}

/*
 * Changes the background 0 scroll each frame (10 pixels horizontally, 12 vertically) to move the
 * wave picture diagonally.
 */
void ScrollTsunamiBackground(void)
{
    gBg0ScrollY -= 0xC;
    gBg0ScrollX += 0xA;
}

/* Task step that moves the view to the cell of the unit hit by the wave. */
void ScrollToTsunamiHitUnit(struct Task *task)
{
    ScrollMapToCell(task->work.tsunamiHit.x, task->work.tsunamiHit.y);
}

/* Task step that starts the wave effect on the cell of the unit that was hit. */
void StartTsunamiHitEffect(struct Task *task)
{
    StartCoPowerMapEffectDefault(task->work.tsunamiHit.x, task->work.tsunamiHit.y);
}

/*
 * Prepares the wave damage task to start at player 1 and unit 1, and loads the effect picture and
 * palette of the active CO.
 */
void InitTsunamiDamage(struct Task *task)
{
    task->work.tsunamiDamage.unitIndex = 1;
    task->work.tsunamiDamage.player = 1;
    task->work.tsunamiDamage.delay = 0;
    LoadCoPowerMapEffectGraphicsDefault(gCoPowerUnitEffects[gPlayers[gActivePlayer].co].pictureNumber,
                                        gCoPowerUnitEffects[gPlayers[gActivePlayer].co].paletteNumber);
}

/*
 * Goes through the units of all the enemy teams one after the other, removing 10 internal HP
 * (never below 1) from each and showing the wave effect on it; probably Drake's power.
 */
void UpdateTsunamiDamage(struct Task *task)
{
    u8 i;
    u16 j;
    struct Unit *unit;
    struct Task *hitTask;

    task->work.tsunamiDamage.delay++;
    if (FindTaskByScript(&gMapScrollTask) == -1 && task->work.tsunamiDamage.delay > 4)
    {
        task->work.tsunamiDamage.delay = 0;
        i = task->work.tsunamiDamage.player;
        while (1)
        {
            if (i > 4)
            {
                ClearTaskUpdateFunction(gCurrentTask);
                return;
            }
            if (IsPlayerInGame(i) && gPlayers[i].team != gPlayers[gActivePlayer].team)
                break;
            i++;
        }
        task->work.tsunamiDamage.player = i;
        for (j = task->work.tsunamiDamage.unitIndex; j <= 50; j++)
        {
            unit = &gUnits[gPlayerUnitBase[task->work.tsunamiDamage.player] + j];
            if (unit->type != 0 && (unit->flags & UNIT_FLAG_CARRIED) == 0)
            {
                if (unit->hp <= 10)
                    unit->hp = 1;
                else
                    unit->hp -= 10;
                DrawVisibleUnits();
                ScrollMapToCell(unit->x, unit->y);
                hitTask = CreateTask(&gTsunamiHitTask, 0);
                hitTask->work.tsunamiHit.x = unit->x;
                hitTask->work.tsunamiHit.y = unit->y;
                break;
            }
        }
        task->work.tsunamiDamage.unitIndex = j + 1;
        if (task->work.tsunamiDamage.unitIndex > 50)
        {
            task->work.tsunamiDamage.unitIndex = 1;
            task->work.tsunamiDamage.player++;
        }
    }
}

/*
 * Version without animation of the wave damage: removes 10 internal HP (never below 1) from all
 * enemy units, then marks the power as active.
 */
void ApplyTsunamiDamageAtOnce(void)
{
    u8 player;
    u16 i;
    struct Unit *unit;

    player = 1;
    do
    {
        if (gActivePlayer != player && gPlayers[player].team != gPlayers[gActivePlayer].team)
        {
            i = 1;
            do
            {
                unit = &gUnits[gPlayerUnitBase[player] + i];
                if (unit->type != 0 && (unit->flags & UNIT_FLAG_CARRIED) == 0)
                {
                    if (unit->hp <= 10)
                        unit->hp = 1;
                    else
                        unit->hp -= 10;
                }
                i++;
            } while (i <= 50);
        }
        player++;
    } while (player <= 4);
    SetCoPowerActive();
}

/*
 * Sets up transparency of background 0 over the other backgrounds and sprites, starting fully
 * invisible, for the wave picture.
 */
void InitTsunamiBlend(void)
{
    u8 newVar;

    ResetBlendRegisters();
    *(u8 *)&gBlendCnt = (0x3F & *(u8 *)&gBlendCnt) | 0x40;
    *(u8 *)&gBlendCnt = *(u8 *)&gBlendCnt | 1;
    newVar = 2;
    *((u8 *)&gBlendCnt + 1) = newVar | *((u8 *)&gBlendCnt + 1);
    *((u8 *)&gBlendCnt + 1) = *((u8 *)&gBlendCnt + 1) | 4;
    *((u8 *)&gBlendCnt + 1) = *((u8 *)&gBlendCnt + 1) | 8;
    *((u8 *)&gBlendCnt + 1) = *((u8 *)&gBlendCnt + 1) | 0x10;
    gBlendWeightA = 0;
    gBlendWeightB = 0x10;
}

/*
 * Makes the wave picture on background 0 appear gradually, one blend step every few frames, until
 * its weight reaches 10.
 */
void FadeInTsunami(struct Task *task)
{
    u16 delay;

    delay = task->work.fadeBlend.delay;
    task->work.fadeBlend.delay = delay + 1;
    if ((s16)delay > 1)
    {
        gBlendWeightA += 1;
        gBlendWeightB -= 1;
        task->work.fadeBlend.delay = 0;
    }
    if (*(vu16 *)&gBlendWeightA == 10) /* volatile read needed to match */
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Makes the wave picture on background 0 disappear gradually, one blend step every few frames,
 * until its weight reaches 0.
 */
void FadeOutTsunami(struct Task *task)
{
    u16 delay;

    delay = task->work.fadeBlend.delay;
    task->work.fadeBlend.delay = (u16)(delay + 1);
    if ((s32)(s16)delay > 1)
    {
        gBlendWeightA -= 1;
        gBlendWeightB += 1;
        task->work.fadeBlend.delay = 0U;
    }
    if (gBlendWeightA == 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Clears the background 0 tilemap and ends the screen effect task of the CO Power of entry 9 of
 * the CO table; called from that power's script.
 */
void EndTsunamiScreenEffect(void)
{
    ClearBg0TilemapBuffer();
    RequestBg0TilemapUpdate();
    EndTaskByScript(&gTsunamiScreenEffectTask);
}

/* CO Power function of entry 9 of the CO table: starts the script that plays this power. */
void StartCo9Power(void)
{
    CreateTask(&gTsunamiPowerScript, 0);
}

/*
 * CO Power function of entry 7 of the CO table: plays a sound and marks the power as active, with
 * no other immediate effect.
 */
void StartCo7Power(void)
{
    PlaySoundEffect(0xC4);
    SetCoPowerActive();
}

/*
 * Removes HP (0-100 scale) from the unit on a map cell, leaving at least 1 HP; ignores cells
 * outside the map, empty cells and carried units.
 */
void DamageUnitAt(s32 x, s32 y, s32 val)
{
    struct MapData *map;
    struct Unit *unit;

    if (x < 0)
        return;
    if (y < 0)
        return;
    map = gMap;
    if (x >= map->width)
        return;
    if (y >= map->height)
        return;
    unit = &gUnits[map->drawnUnits[map->rowOffsets[y] + x]];
    if (unit->type == 0)
        return;
    if (unit->flags & UNIT_FLAG_CARRIED)
        return;
    if (unit->hp < val + 1)
        unit->hp = 1;
    else
        unit->hp = unit->hp - val;
}

/*
 * Picks the target unit of the meteor for the active player, stores its number in the task and,
 * if there is one, scrolls the map to it.
 */
void ChooseMeteorTarget(struct Task *task)
{
    u8 target;
    struct Unit *unit;

    target = PickMeteorTargetUnit(gActivePlayer);
    task->work.halfwords[2] = (s16)target;
    if (target != 0)
    {
        unit = &gUnits[task->work.halfwords[2]];
        ScrollMapToCell(unit->x, unit->y);
    }
}

/*
 * Removes the two repeated callbacks that animate the building sprites and pulse the army
 * palettes, before the meteor effect.
 */
void StopMapPaletteAnimations(void)
{
    RemoveFrameCallback((s32)&AnimateBuildingSprites + 1);
    RemoveFrameCallback((s32)&PulseCoPowerArmyPalettes + 1);
}

/*
 * Restarts the building and army palette animations and reloads the army, building, weather,
 * cursor and window graphics and palettes after the meteor effect.
 */
void RestoreMapPalettes(void)
{
    AddFrameCallback((s32)&AnimateBuildingSprites + 1);
    AddFrameCallback((s32)&PulseCoPowerArmyPalettes + 1);
    LoadPalette((((gPlayers[1].army - 1) << 5) + &gArmyPalettes), 0x180, 0x20);
    LoadPalette((((gPlayers[2].army - 1) << 5) + &gArmyPalettes), 0x1A0, 0x20);
    LoadPalette((((gPlayers[3].army - 1) << 5) + &gArmyPalettes), 0x1C0, 0x20);
    LoadPalette((((gPlayers[4].army - 1) << 5) + &gArmyPalettes), 0x1E0, 0x20);
    LoadPalette(((gPlayers[0].army << 5) + &gBuildingPalettes), 0x300, 0x20);
    LoadPalette(((gPlayers[1].army << 5) + &gBuildingPalettes), 0x320, 0x20);
    LoadPalette(((gPlayers[2].army << 5) + &gBuildingPalettes), 0x340, 0x20);
    LoadPalette(((gPlayers[3].army << 5) + &gBuildingPalettes), 0x360, 0x20);
    LoadPalette(((gPlayers[4].army << 5) + &gBuildingPalettes), 0x380, 0x20);
    LoadPalette(&gBuildingPalettes + 0xC0, 0x3A0, 0x20);
    LoadPalette(&gMapIconPalette, 0x140, 0x20);
    LoadPalette(&gMapSpritePalette2, 0x240, 0x20);
    LoadWeatherGraphics(gGameState.weather);
    LoadCursorGraphics();
    LoadWindowGraphics(gActivePlayer);
    LoadPlayerArmyPalette(gActivePlayer);
}

/*
 * Starts the map impact effect on the position of the target unit stored in the task, if there
 * is one.
 */
void StartMeteorImpact(struct Task *task)
{
    if (task->work.halfwords[2] != 0)
    {
        struct Unit *unit = &gUnits[task->work.halfwords[2]];

        StartMapImpactEffect(unit->x, unit->y);
    }
}

/*
 * Damages every unit within 2 cells of the target unit by the amount stored in the task, then
 * marks the CO Power as active.
 */
void ApplyMeteorDamage(struct Task *task)
{
    struct Unit *target;
    u8 x;
    u8 y;

    if (task->work.halfwords[2] > 0)
    {
        target = &gUnits[task->work.halfwords[2]];
        x = target->x;
        y = target->y;

        DamageUnitAt(x, y - 2, task->work.halfwords[1]);
        DamageUnitAt(x - 1, y - 1, task->work.halfwords[1]);
        DamageUnitAt(x, y - 1, task->work.halfwords[1]);
        DamageUnitAt(x + 1, y - 1, task->work.halfwords[1]);
        DamageUnitAt(x - 2, y, task->work.halfwords[1]);
        DamageUnitAt(x - 1, y, task->work.halfwords[1]);
        DamageUnitAt(x, y, task->work.halfwords[1]);
        DamageUnitAt(x + 1, y, task->work.halfwords[1]);
        DamageUnitAt(x + 2, y, task->work.halfwords[1]);
        DamageUnitAt(x - 1, y + 1, task->work.halfwords[1]);
        DamageUnitAt(x, y + 1, task->work.halfwords[1]);
        DamageUnitAt(x + 1, y + 1, task->work.halfwords[1]);
        DamageUnitAt(x, y + 2, task->work.halfwords[1]);
    }
    SetCoPowerActive();
}

/* CO Power function of entry 10 of the CO table: starts the meteor script with 80 HP of damage. */
void StartStrongMeteorPower(void)
{
    struct Task *task = CreateTask(&gMeteorPowerScript, 0);

    task->work.halfwords[1] = 0x50;
}

/* CO Power function of entry 11 of the CO table: starts the meteor script with 40 HP of damage. */
void StartWeakMeteorPower(void)
{
    struct Task *task = CreateTask(&gMeteorPowerScript, 0);

    task->work.halfwords[1] = 0x28;
}

/*
 * Loads the CO Power map effect picture and palette at the usual place: sprite tile 0x14D and
 * sprite palette 5.
 */
void LoadCoPowerMapEffectGraphicsDefault(u8 pictureNumber, u8 paletteNumber)
{
    LoadCoPowerMapEffectGraphics(pictureNumber, paletteNumber, 0x14D, 5);
}

/*
 * Starts the CO Power effect on a map cell with the usual sprite tile 0x14D and palette 5.
 */
void StartCoPowerMapEffectDefault(u8 x, u8 y)
{
    StartCoPowerMapEffect(x, y, 0x14D, 5);
}
