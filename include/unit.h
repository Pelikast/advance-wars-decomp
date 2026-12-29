#ifndef UNIT_H
#define UNIT_H

/* Units: their data, movement and actions. */

#include "constants.h"

struct CellPosition;
struct MusicPlayer;
struct SpritePiece;
struct Task;
struct Unit;

/*
 * Fixed characteristics of one unit type (0x70 bytes, indexed by the type of a unit): names, movement,
 * ammo, vision, range, fuel, cost, transport data and movement cost on each terrain.
 */
struct UnitStats
{
    /* 0x00 */ u8 *name; /* text */
    /* 0x04 */ u8 *mainWeaponName; /* text, very likely the main weapon */
    /* 0x08 */ u8 *secondWeaponName; /* text, very likely the second weapon */
    /* 0x0c */ u8 movementPoints;
    /* 0x0d */ u8 maxAmmo; /* ammo of the main weapon, 0 = no weapon that uses ammo */
    /* 0x0e */ u8 vision; /* cells seen in fog of war */
    /* 0x0f */ u8 aiClass; /* 0 to 5, weight of the unit when the computer player compares losses */
    /* 0x10 */ u8 minRange; /* cells; closer targets cannot be attacked */
    /* 0x11 */ u8 maxRange; /* cells, without the CO bonus; 1 = direct unit, more = indirect unit */
    /* 0x12 */ u8 maxFuel;
    /* 0x13 */ u8 unlimitedAmmoWeapon; /* 0 = none; otherwise the unit has a weapon that uses no ammo */
    /* 0x14 */ u8 domain; /* DOMAIN_GROUND, DOMAIN_AIR or DOMAIN_SEA */
    /* 0x15 */ u8 aiRole; /* role for the computer player: 1 = foot soldiers, 2 = transports, 5 = probably indirect fire */
    /* 0x16 */ u8 threatMask; /* bit mask of the unit classes this type can attack, added to threatMasks of struct MapData */
    /* 0x17 */ u8 threatClassMask; /* bit of threatMasks of struct MapData that makes a cell dangerous for this type */
    /* 0x18 */ u16 cost; /* price in funds, before the CO changes */
    /* 0x1a */ u16 ammoPrice; /* price of one round of ammo for each displayed HP */
    /* 0x1c */ u8 filler1C[4];
    /* 0x20 */ struct TransportRules *transportRules; /* what the unit can carry and where it unloads */
    /* 0x24 */ u8 isServicedOnTerrain[0x14]; /* by terrain type, 0 = no supply nor repair on this property */
    /* 0x38 */ u8 dailyFuelByTerrain[0x14]; /* fuel used at the start of each day, by terrain type */
    /* 0x4c */ s8 movementCosts[0x14]; /* by terrain type, negative = cannot enter */
    /* 0x60 */ u8 movementType; /* row of gMovementCosts */
    /* 0x61 */ u8 filler61[0xF];
};

/* What a CO changes for one type of unit */
struct CoUnitModifiers
{
    /* 0x00 */ s16 price; /* added to the price of the unit */
    /* 0x02 */ s16 repairPrice; /* added to the price of a repair */
    /* 0x04 */ s8 repairBonus; /* displayed HP added to a repair */
    /* 0x05 */ u8 attackPercent;
    /* 0x06 */ u8 defensePercent;
    /* 0x07 */ s8 movement; /* added to the movement points */
    /* 0x08 */ s8 vision;
    /* 0x09 */ s8 range; /* added to the maximum range */
    /* 0x0a */ u8 dailyFuelChange; /* added to the fuel used each day */
    /* 0x0b */ u8 terrainDefense; /* added to the defense given by the terrain */
};

/* Bonuses of a CO in one CO Power state (0x80 bytes) */
struct CoEffects
{
    /* 0x00 */ u8 hidesUnitHp; /* not 0 = the other teams cannot see the HP of the units */
    /* 0x01 */ u8 seesHidingPlaces; /* 1 = sees into woods and reefs */
    /* 0x02 */ s16 startingFundsBonus; /* added to the income on day 1 only */
    /* 0x04 */ s16 dailyFundsBonus; /* added to the income each turn */
    /* 0x06 */ u8 luckBonus; /* the random luck added to the damage goes from 0 to luckBonus + 9 */
    /* 0x07 */ u8 luckReduction; /* subtracted from the damage after the random luck */
    /* 0x08 */ u8 pricePercent; /* price of units, 100 = normal */
    /* 0x09 */ u8 repairPricePercent; /* 100 = normal */
    /* 0x0a */ u8 repairBonus; /* displayed HP added to the 2 HP of a repair */
    /* 0x0b */ u8 attackPercent; /* attack of all the units */
    /* 0x0c */ u8 defensePercent; /* defense of all the units */
    /* 0x0d */ u8 captureBonus; /* raises the capture progress, in proportion to the HP */
    /* 0x0e */ u8 filler0E[2];
    /* 0x10 */ u8 *movementCosts[3]; /* by weather, 0 = clear; each table has 20 terrain costs per movement type */
    /* 0x1c */ struct CoUnitModifiers *unitModifiers[0x19]; /* by unit type */
};

struct CoData
{
    /* 0x00 */ u32 name; /* text */
    /* 0x04 */ u8 weather2Chance; /* added to entry 2 of gWeatherState; snow or rain, which one is not known */
    /* 0x05 */ u8 weather1Chance; /* added to entry 1 of gWeatherState; the other of snow and rain */
    /* 0x06 */ u8 filler06[6];
    /* 0x0c */ u16 musicNumber; /* music of the CO */
    /* 0x0e */ u8 filler0E[6];
    /* 0x14 */ void (*shouldUseCoPower)(); /* returns 1 when the computer player should use the CO Power */
    /* 0x18 */ u8 bandDirection; /* bands behind the portrait during the CO Power: 0 and 1 = horizontal, 2 and 3 = vertical */
    /* 0x19 */ u8 filler19[7];
    /* 0x20 */ void *dialogueTexts; /* texts said by the CO */
    /* 0x24 */ struct CoEffects effects[2]; /* by coPowerState of struct Player, 0 = normal */
};

/*
 * One of the three units that can be moving on the map at the same time (0x20 bytes): map unit, path,
 * state, type, owner, direction, speed, position in pixels and graphics buffer.
 */
struct MovingUnit
{
    /* 0x00 */ struct Unit *unit; /* unit of the map, 0 when created */
    /* 0x04 */ s8 *path; /* next move command: 0-3 = move one cell, 4 = halt and stay, 5-8 = turn only, 9 = wait (time in the next byte), 10 = halt with a bubble, -1 = halt and remove */
    /* 0x08 */ u8 state; /* 1 = just created, 2 = moving to the next cell, 3 = waiting, 5 = halted with a bubble */
    /* 0x09 */ u8 unitType;
    /* 0x0a */ u8 owner; /* player number - 1 */
    /* 0x0b */ s8 direction; /* 0 to 3, same values as the move commands; also the animation number */
    /* 0x0c */ u8 stepCount; /* move commands read so far, one per cell */
    /* 0x0d */ u8 filler0D[1];
    /* 0x0e */ u16 progress; /* state 2: pixels moved in the cell, 0 to 15; state 3: wait counter */
    /* 0x10 */ s16 speed; /* pixels per frame */
    /* 0x12 */ s8 index; /* number of this entry in gMovingUnits, selects the sprite tiles */
    /* 0x13 */ u8 filler13[1];
    /* 0x14 */ s16 x; /* map position, pixels */
    /* 0x16 */ s16 y; /* map position, pixels */
    /* 0x18 */ s16 unk18; /* 0x100 when created */
    /* 0x1a */ u8 filler1A[2];
    /* 0x1c */ u8 *graphics; /* buffer that receives the decompressed tiles of the unit */
};

/*
 * Bonuses that a CO gives to one unit type (0xC bytes): price, repair, attack, defense, movement, vision,
 * range and terrain defense.
 */
struct CoUnitBonus
{
    /* 0x00 */ s16 costBonus; /* added to the cost of the unit type, in tens of funds, before the price rate of the CO */
    /* 0x02 */ s16 unk02;
    /* 0x04 */ u8 repairBonus; /* probably displayed HP added to each repair */
    /* 0x05 */ u8 attack; /* applied to the damage dealt, probably in percent */
    /* 0x06 */ u8 defense; /* probably applied to the damage received */
    /* 0x07 */ s8 movementBonus; /* added to the movement points */
    /* 0x08 */ s8 visionBonus; /* added to the vision, in cells */
    /* 0x09 */ s8 rangeBonus; /* added to the maximum range of ranged units, in cells */
    /* 0x0a */ u8 filler0A[1];
    /* 0x0b */ u8 terrainDefenseBonus; /* percent added to the terrain defense, total limited to 50 */
};

/*
 * Planned movement path of the selected unit (0x44 bytes): last cursor position, cells of the path and
 * movement points left at each step.
 */
struct MovePath
{
    /* 0x00 */ u8 filler00[0x1E];
    /* 0x1e */ s8 cursorX; /* last cursor position handled, map cell */
    /* 0x1f */ s8 cursorY;
    /* 0x20 */ s8 x[0xB]; /* map cell of each step, entry 0 = first cell of the path */
    /* 0x2b */ s8 y[0xB]; /* the u8 reads at its last byte are movementPointsLeft[i - 1] with i from 1, not a cell */
    /* 0x36 */ s8 movementPointsLeft[0xB]; /* movement points left at each step; read as u8 when a terrain cost is subtracted */
    /* 0x41 */ u8 startingMovementPoints; /* movement points at the first cell */
    /* 0x42 */ s8 lastStep; /* index of the last step in the lists above */
};

/*
 * Working data of the capture animation (0x20 bytes): current step, capture points shown and to reach,
 * owner and capturing player, map cell, then the sprite tasks and screen positions of the window, building,
 * soldier and completion sprite.
 */
struct CaptureAnimation
{
    /* 0x00 */ u16 step; /* step counter of the current phase, 0 at the start */
    /* 0x02 */ u8 filler02[2];
    /* 0x04 */ s8 shownPoints; /* capture points left as shown, 20 = untouched property; also reused as the step counter once the capture is complete */
    /* 0x05 */ s8 targetPoints; /* capture points left after this capture, 0 = captured */
    /* 0x06 */ s8 propertyOwner; /* player who owns the property before the capture, 0 = neutral */
    /* 0x07 */ s8 capturingPlayer; /* player number */
    /* 0x08 */ s8 windowTask; /* sprite task number */
    /* 0x09 */ s8 buildingTask; /* sprite task number */
    /* 0x0a */ s8 soldierTask; /* sprite task number */
    /* 0x0b */ s8 completeTask; /* sprite task number of the completion sprite, -1 (0xFF) = not created */
    /* 0x0c */ u16 cellX; /* map cell of the property */
    /* 0x0e */ u16 cellY; /* map cell of the property */
    /* 0x10 */ s16 windowX; /* screen position in pixels, kept inside the screen, like all the positions below */
    /* 0x12 */ s16 windowY;
    /* 0x14 */ s16 buildingX;
    /* 0x16 */ s16 buildingY; /* windowY + 14 */
    /* 0x18 */ s16 soldierX;
    /* 0x1a */ s16 soldierY; /* 2 pixels higher than buildingY for each capture point left */
    /* 0x1c */ s16 completeX;
    /* 0x1e */ s16 completeY;
};

/*
 * What a transport unit type can carry: number of places, unit types accepted on board and terrain where
 * loading and unloading are allowed; reached through a pointer of struct UnitStats, 0 for units that carry
 * nothing.
 */
struct TransportRules
{
    /* 0x00 */ u8 capacity; /* number of units carried at once, 1 or 2 */
    /* 0x01 */ u8 canCarryType[0x19]; /* by unit type, 0 = not accepted on board */
    /* 0x1a */ u8 canUnloadOnTerrain[0x20]; /* by terrain type (low 5 bits of the terrain layer), 0 = loading and unloading not allowed; the length is the most the index allows, the real table may be shorter */
};

/*
 * Graphics, speed and sounds of one unit type moving on the map (0x24 bytes, indexed by the type of a
 * unit).
 */
struct UnitMoveGraphics
{
    /* 0x00 */ u8 *graphics[5]; /* tiles of the moving unit, one entry per army */
    /* 0x14 */ void *animationSet; /* animations used while the unit moves */
    /* 0x18 */ s16 speed; /* pixels per frame, doubled unless the animation option is 1 */
    /* 0x1a */ u16 moveSound; /* sound effect played while moving, 0 = none; Infantry and Mech use footsteps chosen by terrain instead */
    /* 0x1c */ u8 filler1C[2];
    /* 0x1e */ u16 stopSound; /* sound effect played when stopping; 0 = none, 0x4000 = wind-down task, 0x8000 = repeated step sounds */
    /* 0x20 */ void *windDownData; /* given to the wind-down task as its data when stopSound is 0x4000 */
};

/* One cell reached by the movement range search */
struct MovementCell
{
    /* 0x00 */ u8 x; /* map cell */
    /* 0x01 */ u8 y; /* map cell */
    /* 0x02 */ u8 direction; /* step that led to the cell: 0 = end of the list, 1 = starting cell, 2 = up, 3 = down, 4 = left, 5 = right */
    /* 0x03 */ u8 cost; /* movement points used to reach the cell */
};

struct MovementWork
{
    /* 0x00 */ u8 terrainCosts[0x14]; /* movement cost of each terrain type for the moving unit */
    /* 0x14 */ u8 filler14[4];
    /* 0x18 */ u16 movementPoints; /* highest total cost allowed */
    /* 0x1a */ s16 enemiesBlock; /* 0 = enemy units do not block the way */
    /* 0x1c */ u8 playerBits[4]; /* 1, 2, 4, 8: bit of each player, indexed by unit number / 64 */
    /* 0x20 */ u8 mapWidth; /* cells */
    /* 0x21 */ u8 mapHeight; /* cells */
    /* 0x22 */ u8 enemyMask; /* player bits of the enemies of the moving player */
    /* 0x23 */ u8 filler23[1];
    /* 0x24 */ struct MovementCell firstCells[0x15E]; /* the two lists swap roles (current, next) at each step of the search */
    /* 0x59c */ struct MovementCell secondCells[0x15E]; /* length supposed equal to that of firstCells */
};

/*
 * One cell in the lists of the movement range search (4 bytes): position, direction of the step that
 * reached it and cost; a list ends with direction 0.
 */
struct MovementSearchCell
{
    /* 0x00 */ u8 x; /* map cell */
    /* 0x01 */ u8 y; /* map cell */
    /* 0x02 */ u8 direction; /* step that reached the cell: 1 = starting cell, 2 = up, 3 = down, 4 = left, 5 = right; 0 = end of the list */
    /* 0x03 */ u8 cost; /* movement points used to reach the cell */
};

/* ---- variables ---- */

extern u8 gUnloadSlot;
extern s16 gLastReadyUnitSlot;
extern s8 gUnitActionDone;
extern s16 gActionTarget;
extern u8 gMovementPathCost;
extern s16 gIsUnitMoving;
extern u8 gUnitTypeCanBeSupplied[];
extern struct UnitStats gUnitStats[];
extern struct TransportRules *gUnitTransportData;
extern struct CoData gCoData[];
extern u8 gSupplyEffectTask;

/* ---- functions ---- */

/* unit/movement_range.c */
void InitMovementRangeFunction(void);
void CalculateMovementRange(s32 x, s32 y, s32 unitType, s32 movementPoints, s32 blockEnemies);
void ExpandMovementRangeToCell(u8 id, u8 x, u8 y);
void FillRangeMap(u8 rangeValue);
void LoadMovementCosts(s32 unitType);
void SetRangeMapBuffer(s32 cellOffset);
void ScanMapWithoutEffect(void);
void FillRangeDiamond(u16 centerX, u16 centerY, u16 radius, u8 rangeValue);
void ExtendRangeByOneCell(u8 rangeValue);
void MarkDirectAttackRange(void);
void ClearLastMapLayer(void);
void ExtendRangeByOneCellWithOne(void);
void FillAttackRangeDiamond(s16 centerX, s16 centerY, s16 radius, s16 rangeValue);
void MarkUnitAttackRange(s16 x, s16 y, struct Unit *unit);
void CalculateMovementRangeForPlayer(u16 player, s32 x, s32 y, s32 unitType, s32 movementPoints,
                                     s32 blockEnemies);
void CalculateUnitMovementRange(struct Unit *unit);
void CalculateUnitLongMovementRange(struct Unit *unit);
void CalculateUnitAttackRange(s32 x, s32 y, struct Unit *unit);
void MarkAdjacentCells(s32 x, s32 y);
void BuildMovementPath(s32 x, s32 y, u8 *out);
void ReverseMovementPath(u8 *pathStart, u8 *pathEnd);
void ScanMovementPathWithoutEffect(s32 unused1, s32 unused2, u8 *path);
u16 FindMapNumberByData(s32 dataPointer);

/* unit/range_map.c */
void MarkAttackableUnitsInRange(s16 x, s16 y, struct Unit *unit);

/* unit/unit.c */
s32 CountPlayerUnits(u32 player);
void HideUnitFromMap(u8 unitId);
void ShowUnitOnMap(u8 unitId);
bool8 ConsumeDailyFuel(struct Unit *unit);
struct Unit *SelectNextReadyUnit(void);
s32 PeekNextReadyUnit(void);
u8 IsViewingSideUnitAt(s16 x, s16 y);
u8 IsUnitDetectedAt(struct Unit *unit, s32 x, s32 y);
u8 IsUnitDetected(u16 unitId);
u8 IsVisibleAlliedUnitAt(s16 x, s16 y);
u8 IsUnitDetectedByActivePlayer(u16 unitId);
void RefreshMapUnits(void);
struct Unit *FindFreeUnitSlot(void);
void ChargeCoPowerFromLostHp(void);
void SpendFunds(u16 player, s32 amount);
void AddFunds(u16 player, s32 amount);
void ConsumeUnitFuel(struct Unit *unit, u8 amount);
void StartSelectedUnitMove(void);
void InitUnit(struct Unit *unit, u8 unitType);
struct Unit *CreateUnit(s16 x, s16 y, s16 unitType);
s32 CreateUnitAndRefreshMap(s16 x, s16 y, s16 unitType);
u8 CreateReadyUnit(s16 x, s16 y, s16 unitType);
void RemoveUnitAndCargo(s32 unitId);
s32 BuyUnit(s32 x, s32 y, s32 unitType);
void ClearAllUnits(void);
s32 GetUnitTypeText(s32 index);
void UnusedDelayLoop(void);
void ReadyActiveArmyUnits(void);
s32 CanTransportLoadUnit(s32 transportId, s32 cargoId);
u8 CanTransportLoadUnitType(struct Unit *unit, u8 unitType);
u8 CanJoinUnits(struct Unit *unit, struct Unit *otherUnit);
void ReassignArmyUnits(s32 army1NewPlayer, s32 army2NewPlayer, s32 army3NewPlayer, s32 army4NewPlayer);
void CopyUnitsToPlayer(struct Unit *source, s32 player);

/* unit/unit_action_checks.c */
u8 IsCellFreeForUnitType(s16 x, s16 y, s32 unitType);
u8 GetUnloadDirections(s32 x, s32 y, u32 unitNumber);
s32 CanUnitAttackDirectly(struct Unit *unit);
s32 CanUnitAttackIndirectly(struct Unit *unit);
u8 CanUnitSupply(struct Unit *unit);
u8 NeedsSupplyAt(s16 x, s16 y);
u8 CanUnloadAnyUnitAt(struct Unit *unit, s32 x, s32 y);
u8 CanUnloadFirstUnitAt(struct Unit *unit, s32 x, s32 y);
u8 CanUnloadSecondUnitAt(struct Unit *unit, s32 x, s32 y);
u8 CanSelectedUnitLoadAt(s32 x, s32 y);
u8 IsCapturablePropertyAt(s16 x, s16 y);
s8 IsActivePlayerProductionSiteAt(s16 x, s16 y);
s32 ListAttackTargetsInRange(void);
s32 ListFreeCellsInRange(void);
s32 ListCapturablePropertiesInRange(void);
s32 ListTransportsInRange(void);
s32 ListUnitsToSupplyInRange(void);

/* unit/unit_actions.c */
void ResetCaptureIfUnitMoved(void);
void SetMoveOriginToDestination(void);
void FinishUnitMove(void);
void FinishUnitMoveWithoutFuel(void);
void PlaceUnitAtDestination(void);
void PlaceUnitAndAttack(u8 targetUnit);
void PlaceUnitAndAttackForAi(u8 targetUnit);
void CaptureProperty(void);
void LoadUnitIntoTransport(void);
void UnloadUnitFromTransport(s16 cargoSlot);
void JoinUnits(void);
void StartSupplyTask(void);
void StartSupplyTaskForAi(void);
void EndTurn(void);

/* unit/capture_animation.c */
s8 CreateCaptureWindowSprite(s16 x, s16 y);
s8 CreateCaptureBuildingSprite(s16 x, s16 y);
s8 CreateCaptureSoldierSprite(s16 x, s16 y);
s8 CreateCaptureCompleteSprite(s16 x, s16 y);
void InitCaptureAnimation(void);
void OpenCaptureAnimation(struct Task *task);
s16 ShrinkAndEndSpriteTask(s16 task);
void CloseCaptureAnimation(struct Task *task);
void DrawCapturePoints();
void UpdateCaptureJump(struct Task *task);
void StartCaptureJump(struct Task *task);
void LowerCapturedBuilding(struct Task *task);
void WaitAfterCaptureComplete(struct Task *task);
void UpdateCaptureCompleteAnimation(struct Task *task);
void StartCaptureCompleteAnimation(struct Task *task);
void StartCaptureAnimation(u16 cellX, u16 cellY, u16 progressBefore, u16 progressAfter, u16 capturingPlayer);
void GrowCaptureSprite(void);
void ShrinkCaptureSprite(void);

/* unit/unit_explosion.c */
void UpdateUnitExplosionPosition(void);
void CreateUnitExplosion(struct Unit *unit);

/* unit/unit_unload.c */
void SelectNextUnloadDirection(void);
void SelectPreviousUnloadDirection(void);
void InitUnloadDirectionSelection(void);
void UpdateUnloadDirectionSelection(void);
void PlayInfantryUnloadSound(u8 unitType);
void FinishUnitUnload(void);
void StartUnloadDirectionSelection(u16 cargoSlot);

/* unit/unit_supply.c */
s32 RefillUnitAmmo(struct Unit *unit, u8 isPaid);
s32 RefillUnitFuel(struct Unit *unit, u8 isPaid);
s32 RepairUnit(struct Unit *unit, s16 points, u8 isPaid);
void InitSupplyEffect(struct Task *task);
void ShowSupplyBubble(struct Task *task);
void UpdateSupplyEffect(struct Task *task);
void StartSupplyEffect(struct CellPosition *position, u8 player, s32 cost, u8 isPaid);
s32 SupplyUnit(struct Unit *unit);
void InitSupplyAdjacentUnits(struct Task *task);
u8 IsMapCellOnScreen(s32 x, s32 y);
void UpdateSupplyAdjacentUnits(struct Task *task);
void ResetPropertyRepairIndex(void);
void RepairUnitsOnProperties(void);

/* unit/unit_upkeep.c */
u8 IsSupplyUnitAt(s16 x, s16 y);
u16 IsNextToSupplyUnit(struct Unit *unit);
s32 ResupplyUnit(struct Unit *unit);
s32 ResupplyCargo(struct Unit *unit);
u8 ResupplyUnitWithEffect(struct Unit *unit, s32 (*refill)(struct Unit *));
void UpdateDailySupply(void);
void ScrollMapToActivePlayerPosition(void);
void QueueSlidingCoPanel(void);
void StartCoPanelTask(void);
void EndCoPanelTask(void);
void StartDailySupply(void);
void ExplodeDefeatedUnit(void);
void DestroyDefeatedUnit(struct Unit *unit);
void ExplodeDestroyedUnit(void);
void StartUnitDestruction(struct Unit *unit);
void CheckDefeatByKeyUnitLoss(struct Unit *unit);
void ResetDailyFuelUnitIndex(void);
void UpdateDailyFuel(void);
void StartDailyFuelConsumption(void);

/* unit/action_effect.c */
void ShowActionEffectAtDestination(u8 effect);
void ShowSurfaceEffect(void);
void ShowDiveEffect(void);
void ShowUnusedActionEffect(void);

/* unit/moving_unit.c */
void PlayUnitMoveSoundAt(s32 x, s32 y, s32 unitType);
void StartUnitMoveSoundFromTask(struct Task *task);
void StopUnitMoveSoundFromTask(struct Task *task);
void ScrollMapToFollow(s16 x, s16 y);
void UpdateMovingUnitSpritePosition(u16 taskId);
s16 GetMovingUnitPalette(s16 index);
s16 GetUnitMoveAnimationSpeed(u16 unitType);
s32 GetMovingUnitGraphics(struct MovingUnit *movingUnit);
u32 GetUnitMoveAnimationSet(u16 unitType);
void UpdateMoveTrailPosition(void);
void CreateMoveTrail(s16 x, s16 y, u16 direction);
u8 IsMovingUnitOnRiver(struct MovingUnit *movingUnit);
s32 IsSnowing(void);
s32 GetFootstepSound(struct MovingUnit *movingUnit);
void FadeOutMoveSound(struct MusicPlayer *player);
void StartMoveSoundWindDown(struct Task *task);
void LowerMoveSoundPitch(struct Task *task);
void ResetMoveSoundPitch(void);
void PlayUnitMoveSound(struct MovingUnit *movingUnit);
void StartUnitMoveSound(struct MovingUnit *movingUnit);
void StopUnitMoveSound(struct MovingUnit *movingUnit);
void PlayUnitArrivalSound(struct MovingUnit *movingUnit);
void PlayUnitStepSound(struct MovingUnit *movingUnit);
void ReadNextMoveCommand(void);
void WaitForMovingUnitBubble(void);
void WaitForMapScrollBeforeMove(void);
void CountDownMovingUnitWait(void);
void nullsub_8036240(void);
void nullsub_8036244(void);
void AdvanceMovingUnit(void);
void UpdateMovingUnit(void);
void AllocateMovingUnitGraphics(struct MovingUnit *movingUnit);
void FreeMovingUnitGraphics(void);
void InitMovingUnits(void);
void LoadMovingUnitFrameTiles(s16 id, struct SpritePiece *oam);
s16 CreateMovingUnitFromUnit(struct Unit *unit);
s16 CreateMovingUnit(u16 x, u16 y, u16 owner, u16 unitType);
void StartFirstMovingUnitOnPath(s32 path);
void StartMovingUnitOnPath(s16 taskId, s32 path);
s16 CreateMovingUnitOnPath(u16 x, u16 y, u16 owner, u16 unitType, s32 path);
void RemoveFirstMovingUnit(void);
void RemoveMovingUnit(s16 taskId);
void EndMovingUnitTask(s16 taskId);
void HaltMovingUnit(s16 taskId);
s32 FindFreeMovingUnit(void);

/* unit/move_path.c */
void SetMovePathCursor(u16 x, u16 y);
void TruncateMovePath(s8 cellCount);
void AppendMovePathCell(s8 x, s8 y);
s8 FindMovePathCell(s8 x, s8 y);
void AppendMoveDirectionsToPath(void);
void ConvertMovePathToDirections(void);
void CalculateRangeFromMovePathEnd(void);
void RebuildMovePathToCursor(void);
u8 IsMovePathLoopFree(void);
void InitMovePath(void);
void UpdateMovePath(void);
s32 GetMovePathPreviousSide(s32 pathStep);
s32 GetMovePathNextSide(s32 pathStep);
s32 IsMapAreaOnScreen(u16 x, s16 y, u8 areaWidth, u8 areaHeight);
void DrawMovePathPointsLeft(void);
void DrawMovePathArrow(void);
void UpdateMovePathArrow(void);

#endif /* UNIT_H */
