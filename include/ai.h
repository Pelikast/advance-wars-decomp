#ifndef AI_H
#define AI_H

/* Computer player. */

#include "constants.h"

struct AiUnitState;
struct CellPosition;
struct UnitByteState;

/*
 * One unit of the map (12 bytes, 64 places per army): type, state flags, position, HP, ammo, capture
 * points, fuel, carried units and data not fully understood, partly used by the AI.
 */
struct Unit
{
    /* 0x00 */ u8 type; /* unit type, 0 = free entry */
    /* 0x01 */ u8 flags; /* 1 = already acted, 2 = hidden from the map, 8 = probably carried by a transport, 0x20 = dived */
    /* 0x02 */ u8 x; /* map cell */
    /* 0x03 */ u8 y; /* map cell */
    /* 0x04 */ u16 hp:7; /* 0 to 100, shown as 1 to 10 */
    /* 0x04 */ u16 ammo:4; /* ammo of the main weapon */
    /* 0x04 */ u16 capturePoints:5; /* progress of the capture under way, 0 = none */
    /* 0x06 */ u8 fuel:7;
    /* 0x06 */ u8 damageDealt:1; /* displayed HP taken from enemies, probably experience; back to 1 above 99 */
    /* 0x07 */ u8 cargo[2]; /* unit numbers of the carried units, 0 = empty place */
    /* 0x09 */ u8 unk09Bit0:1; /* 0 when created; the widths in this byte are deduced from the first bits seen (0, 1, 2, 4, 6) and need checking */
    /* 0x09 */ u8 unk09Bit1:1; /* 0 when created */
    /* 0x09 */ u8 unk09Bit2:2; /* 0 when created; one function seems to read a field starting at bit 3 instead */
    /* 0x09 */ u8 unk09Bit4:2; /* 0 when created */
    /* 0x09 */ u8 aiReservedPlaces:2; /* computer player: on a transport, places already promised to other units */
    /* 0x0a */ u8 aiRoll; /* taken modulo 100 and compared with the percentages of struct AiUnitParameters */
    /* 0x0b */ u8 aiRole; /* role given by the computer player; 0 = default, by unit type */
};

/*
 * Action ordered by the computer player or received over the link, waiting to be carried out (0x14 bytes):
 * code, unit, destination, origin, parameters, random state, path and remaining fuel.
 */
struct PendingAction
{
    /* 0x00 */ u8 actionCode; /* 1 = buy, 2 = move, 3 = capture, 4 = attack, 5 = supply, 6 = load, 7 = unload, 9 = join, 0xA = dive, 0xB = surface; 0xC to 0x11 = other actions without a move */
    /* 0x01 */ u8 unitNumber; /* unit that acts; unit type when buying */
    /* 0x02 */ u8 destinationX; /* map cell; production site when buying */
    /* 0x03 */ u8 destinationY;
    /* 0x04 */ u8 originX; /* map cell of the unit before the move */
    /* 0x05 */ u8 originY;
    /* 0x06 */ u8 parameter1; /* depends on the action: target unit of an attack, role of a bought unit, player using a CO Power, value for unk2E of struct GameState at the end of a turn */
    /* 0x07 */ u8 parameter2; /* depends on the action; first byte of the weather data at the end of a turn */
    /* 0x08 */ u32 randomState; /* seeds the random numbers, so that every console gets the same result */
    /* 0x0c */ u8 packedPath[6]; /* packed move directions; the rest of the weather data at the end of a turn */
    /* 0x12 */ u8 fuel; /* fuel left after the move */
    /* 0x13 */ bool8 isOrdered; /* 1 once an action is ordered */
};

/* Entry of gTargetList (8 bytes): possible target of the current action */
struct Target
{
    /* 0x00 */ u16 unitNumber; /* 0 = end of the list, bit 0x8000 = second choice */
    /* 0x02 */ s16 score; /* computer player: score of the attack */
    /* 0x04 */ u16 x; /* map cell; for an attack, the cell to attack from */
    /* 0x06 */ u16 y; /* map cell, same meaning as x */
};

/* Entry of gAiTargetList (4 bytes): a property, a unit or a landing site, depending on the function that fills the list */
struct AiTarget
{
    /* 0x00 */ u8 x; /* map cell */
    /* 0x01 */ u8 y; /* map cell */
    /* 0x02 */ s16 movementCost; /* cost to reach the cell, 0x7FFF = already used, -1 = end of the list */
};

/* Two views of the same 8 bytes; the two lists are separate objects */
union TargetListData
{
    struct Target target; /* gTargetList: one entry */
    struct AiTarget aiTargets[2]; /* gAiTargetList: two consecutive entries of 4 bytes */
};

struct TargetListEntry
{
    /* 0x00 */ union TargetListData data; /* the view depends on the list */
};

/*
 * Parameters of the computer player: limits for the production of foot soldiers and transports, then role
 * percentages and wanted share of the army for each unit type.
 */
struct AiUnitParameters
{
    /* 0x00 */ u8 attackPercent; /* chance to attack */
    /* 0x01 */ u8 cautionPercent; /* chance to avoid the cells under threat; 100 = may step back */
    /* 0x02 */ u8 filler02[2];
    /* 0x04 */ u8 rolePercentages[7]; /* cumulative percentages used to choose the role of a new unit */
    /* 0x0b */ u8 wantedShare; /* wanted share of the army, 0 = type not built to counter enemy units */
};

/* Limits read at fixed places that overlap the entries of the first two unit types */
struct AiProductionLimits
{
    /* 0x00 */ u8 filler00[0x11]; /* see unitTypes */
    /* 0x11 */ u8 maxRole4Percent; /* no more units of role 4 are chosen as counters above this percentage of the army */
    /* 0x12 */ u8 minGroundUnitsForLander; /* a Lander is built only with more ground units than this */
    /* 0x13 */ u8 maxCostPercent; /* highest price of a counter unit, in percent of the funds */
};

union AiUnitTypeData
{
    struct AiUnitParameters unitTypes[24]; /* index = unit type - 1 */
    struct AiProductionLimits limits; /* same bytes as the entries of Infantry and Mech */
};

struct AiParameters
{
    /* 0x00 */ u8 minFootSoldiers; /* below this number, foot soldiers are always wanted */
    /* 0x01 */ u8 footSoldierPropertyPercent; /* foot soldiers wanted, in percent of the number of neutral properties */
    /* 0x02 */ u8 footSoldierArmyPercent; /* foot soldiers wanted, in percent of the army */
    /* 0x03 */ u8 mechChancePerDay; /* chance of building a Mech instead of an Infantry, percent for each day */
    /* 0x04 */ u8 maxTransportCopterPercent; /* transport limit, probably that of the Transport Copter */
    /* 0x05 */ u8 maxApcPercentWithAirports; /* APCs in percent of the foot soldiers, map with airports */
    /* 0x06 */ u8 maxApcPercentWithoutAirports; /* APCs in percent of the foot soldiers, map without airports */
    /* 0x07 */ u8 maxLanderPercent; /* Landers in percent of the ground units */
    /* 0x08 */ u8 maxFillRate; /* no unit type is needed when the lowest fill rate is above this */
    /* 0x09 */ u8 captureTargetCount; /* properties the foot soldiers are spread over when they choose one to capture */
    /* 0x0a */ u8 distantCaptureTargetCount; /* same, when the property is several turns away */
    /* 0x0b */ u8 transportTargetCount; /* same, for a transport that carries a unit */
    /* 0x0c */ u8 attackerTargetCount; /* same, for the direct and indirect attackers that follow */
    /* 0x0d */ u8 filler0D[1];
    /* 0x0e */ u8 maxTravelTurns; /* limits the travel of ground units on maps with ports */
    /* 0x0f */ u8 maxRangeCost; /* highest movement cost looked at when planning a landing */
    /* 0x10 */ union AiUnitTypeData data; /* values of each unit type, and the limits that overlap them */
};

/*
 * One property of the map (8 bytes, 92 entries): terrain type with its owner, map cell, and values used by
 * the computer player.
 */
struct Property
{
    /* 0x00 */ u8 terrain; /* low 5 bits = terrain type, high 3 bits = owner; 0 = removed, 0xFF = end of the list */
    /* 0x01 */ u8 x; /* map cell */
    /* 0x02 */ u8 y; /* map cell */
    /* 0x03 */ u8 aiClaimCount; /* AI: number of times the computer player has chosen this property */
    /* 0x04 */ u8 unk04; /* AI: cleared together with aiClaimCount */
    /* 0x05 */ u8 unk05; /* AI: cleared together with aiClaimCount */
    /* 0x06 */ u8 filler06[2];
};

/*
 * Map cell chosen by the computer player (4 bytes), filled by the functions that look for a target, a
 * landing site or a production site.
 */
struct AiTargetPosition
{
    /* 0x00 */ u16 x; /* map cell, 0x270F (9999) = none found */
    /* 0x02 */ u16 y; /* map cell */
};

/* One free production site listed by the computer player (4 bytes): map cell, kind and rating. */
struct AiProductionSite
{
    /* 0x00 */ u8 x; /* map cell, 0xFF = end of the list */
    /* 0x01 */ u8 y; /* map cell */
    /* 0x02 */ u8 kind; /* 2 = base, 4 = airport, 6 = port */
    /* 0x03 */ u8 rating; /* distance to the nearest target, lowest is best; 0x7F when listed, 0xFE = already used */
};

/*
 * AI: the three sets of property groups of one player (0xC00 bytes per player); a group holds the
 * properties that a unit type can reach from one another, such as those on one island.
 */
struct PropertyGroupEntry
{
    /* 0x00 */ u8 x; /* map cell, 0xFE = end of the group, 0xFF = end of the set */
    /* 0x01 */ u8 y; /* map cell */
    /* 0x02 */ u8 filler02[2];
    /* 0x04 */ s8 *mapCell; /* address of the cell in a map layer, probably propertyNumbers of struct MapData */
};

struct PropertyGroupSets
{
    /* 0x00 */ u8 groupStarts[3][32]; /* by set, then group: index in entries of the first property, 0xFF = no more groups */
    /* 0x60 */ struct PropertyGroupEntry entries[3][124]; /* by set: properties of all the groups, one group after the other */
};

/* One sector of 4 x 4 map cells */
struct InfluenceSector
{
    /* 0x00 */ u32 strengths[2][5]; /* [side][unit class]: side 0 = own side, 1 = enemies; class 3 = aircraft, 4 = ships */
    /* 0x28 */ u16 propertyRating; /* which side owns more of the properties; bit 15 set when the enemy share is at least as large */
    /* 0x2a */ s16 propertyCount; /* properties in the sector */
};

struct InfluenceSectorRow
{
    /* 0x00 */ struct InfluenceSector sectors[12]; /* from left to right, index = map cell x / 4 */
};

/* ---- variables ---- */

extern struct PropertyGroupSets gPropertyGroups[];
extern struct InfluenceSectorRow gSectorInfluenceMap[];
extern s32 (*gMovementRangeFunction)(u8, u8, u8, s32, s32);
extern u8 gMoveDirections[];
extern struct TargetListEntry *gTargetList;
extern s8 *gRangeMap[];
extern u16 gActivePlayer;
extern s32 gAiTargetList;
extern u16 gActiveArmyUnitBase;
extern u8 gSelectedUnitId;
extern u16 gActivePlayerOwnerBits;
extern struct Unit *gSelectedUnit;
extern u16 gMovementPlayer;
extern struct Unit *gBattleUnits[2];
extern s32 gAiSharedWorkByte;
extern u8 gAiDecisionFlags;
extern s16 gPendingActionStep;
extern volatile s16 gUncounteredEnemyHp[];
extern s32 gAiDecisionJumpBuffer[];
extern u8 gAllowedStopPropertyKind;
extern u8 *gAiUnitQueuePosition;
extern u8 gMapPropertyKinds;
extern struct PendingAction gPendingAction;
extern u8 gPendingActionPath;
extern volatile s32 gAiWorkValue;
extern vu8 gAiScratchList[];
extern vu8 gAiUnitTargetCounts[];
extern u32 gAiStepIndex;
extern s32 gUnloadedUnitCount;
extern void *gAiDecisionFunction;
extern s16 gAiState;
extern struct AiUnitParameters *gAiUnitParameters;
extern s32 gEnemyPropertyCount;
extern struct Unit *gUnits;
extern struct Property *gProperties;
extern u8 gMainWeaponDamage[][24];
extern s8 gTerrainDefense[];
extern struct AiParameters *gAiParameters;
extern struct AiProductionSite *gAiProductionSites;
extern bool8 gIsLanderCargoType[];
extern u8 gKeepClearPropertyKinds[];
extern u8 gIsPropertyTerrain[];
extern u8 gTerrainProductionSiteKinds[];
extern u8 gUnitProductionSiteKinds[];

/* ---- functions ---- */

/* ai/ai_util.c */
void FindReachableCellNearestTo(s16 *px, s16 *py);
struct AiTarget *TakeNearestListedProperty(void);
s32 CountOwnUnitsByRole(s32 role);
s32 CountOwnUnitsByDomain(s32 mask);
s32 CountOwnUnitsOfType(s32 unitType);
s32 CountEnemyUnitsOfType(s32 unitType);
struct Property *ClaimNearestPropertyBelowLimit(s32 limit, s32 offset);
void FillMapLayer_AiUtil(s32 layer, u8 fillValue);
s32 GetMovementPointsLimitedByFuel(struct Unit *unit);
s32 CountAlliedFootSoldiersWithAmmoInRange(void);
s32 CountAlliedGroundUnitsWithAmmoInRange(void);
s32 CountEnemyGroundUnitsInRange(void);
s32 CountAlliedFootSoldiersInRange(void);
s32 CountEnemyFootSoldiersInRange(void);
s32 ScoreCapturablePropertiesInRange(void);
s32 CountMarkedGroundUnitsInRange(void);

/* ai/ai_target.c */
s32 CalculateSelectedUnitAttackRange(void);
struct TargetListEntry *SelectBestTarget(void);
s32 BuildAiTargetList(s32 useCurrentCell);
s32 ScoreAttackForecast(s32 *scoreOut);
s32 FindBestCellNextToUnit(u16 unitId, struct AiTargetPosition *out);
void ConsiderCellNextToUnit(s32 x, s32 y, u32 mask, s32 *best, struct AiTargetPosition *out);

/* ai/ai_move.c */
s32 FindUnloadingCellNextTo(s32 x, s32 y, struct AiTargetPosition *out);
void ConsiderUnloadingCell(s32 x, s32 y, struct AiTargetPosition *out);
void GetAiTravelCostLimit(u8 *limit);
s32 FindNearestEnemyHq(struct AiTargetPosition *out);
void ConsiderPlayerHq(u8 playerNumber, s16 *bestCost, struct AiTargetPosition *out);
void MoveUnitToShoalOrPortNear(struct AiTargetPosition *position);
void MoveUnitTowardCell(struct AiTargetPosition *target);
void MoveUnitAlongDistanceMap(void);
u8 CanAiUnitStopAtCell(s16 x, s16 y);
void MoveTransportToPickupOrAttack(void);
void MoveTransportToPickupOrLoadingCell(void);
void MoveLoadedTransportTowardProperty(void);

/* ai/ai_targets.c */
void MoveTowardPropertyToCapture(void);
s32 ListCapturablePropertiesInRange_AiTargets(struct AiTarget *entry);
void ExtendRangeByAttackRange(void);
void ChooseNearestPropertyTarget(s32 unitCount, s32 propertyCount, u8 claimKind, struct AiTarget *targetList,
                                 struct AiTargetPosition *outPosition);
s16 TakeNearestListEntry(struct AiTarget *entry, struct AiTargetPosition *position);
void ListEnemyUnitsWorthAttacking(struct AiTarget *entry);
u8 GetDamageWeightIndex(u16 value);
void ListOwnPropertiesNearCaptures(struct AiTarget *entry);
void ListUntargetedFootSoldiersInRange(struct AiTarget *entry);
void ListUntargetedLandersInRange(struct AiTarget *entry);
void ListRepairPropertiesInRange(struct AiTarget *entry);
void ListSupplyUnitsInRange(struct AiTarget *entry);
void ListSupplySourcesInRange(struct AiTarget *entry);
void ListUnitsAwaitingLanderInRange(struct AiTarget *entry);
void FindUnitMostInNeedOfSupply(s32 *outUnitId);
s32 ListAvailableLanders(struct AiTarget *entry);
void CalculateLanderCostToLandingSites(struct AiTarget *lander);
bool8 FindFreeAdjacentCell(struct CellPosition *pos);
s32 IsCellNearEnemyHq(u16 x, u16 y);
void SetAllowedStopPropertyKind(void);
void FindFootSoldierPickupCell(s32 requestGroup, struct CellPosition *out);
void ClearAiUnitTargetCounts(void);
s32 FindLandingSiteNextToCell(s32 x, s32 y, struct AiTargetPosition *out);
void SetCellIfFreeLandingSite(s32 x, s32 y, struct AiTargetPosition *out);

/* ai/ai_landing.c */
void PlanNoLanding(void);
void PlanLandingNearEnemyHq(void);
void PlanLandingToSupportFootSoldiers(void);
void PlanLandingNearPropertiesToCapture(void);
void PlanLandingAgainstEnemyGroundUnits(void);
void PlanLandingForCapture(void);
void PlanLandingNearMarkedGroundUnits(void);
void PlanLandingForCargo(void);
s32 GetCargoPropertyGroupSet(void);
bool8 FindEnemyHqInPropertySet(s32 groupSet, s32 *hqX, s32 *hqY);
u8 FindNextGroupWithPropertyToCapture(s32 *groupSet, s32 *groupIndex, s32 *targetX, s32 *targetY);
bool8 FindNextPropertyGroup(s32 *groupSet, s32 *groupIndex, s32 *targetX, s32 *targetY);
void MoveToMarkedLandingSite(void);
void MoveTowardDistantLandingSite(void);
void OrderUnloadAtLandingSite(struct AiTargetPosition *pos);
u8 FindReachableLandingSite(struct AiTargetPosition *out);
void ListLandingSitesInRange(void);
u8 FindFirstCargoUnloadCell(s32 x, s32 y, struct AiTargetPosition *out);
void SetUnloadCellIfFree(s32 x, s32 y, s32 type, struct AiTargetPosition *out);
s32 CanUnloadInfantryAroundCell(s32 x, s32 y);
s32 IsCellFreeForInfantry(s32 x, s32 y);
u8 FindSecondCargoUnloadCell(s32 x, s32 y, struct AiTargetPosition *out);
s32 SetSecondUnloadCellIfFree(s32 x, s32 y, s32 type, s32 direction, struct AiTargetPosition *out);
void RejectSecondUnload(void);
void AcceptUnloadIfEnemyHqListed(s32 x, s32 y, struct AiTargetPosition *out);
void AcceptUnloadToSupportFootSoldiers(s32 x, s32 y, struct AiTargetPosition *best);
void AcceptUnloadNearPropertiesToCapture(s32 x, s32 y, struct AiTargetPosition *pos);
void AcceptUnloadAgainstEnemyGroundUnits(s32 x, s32 y, struct AiTargetPosition *out);
void AcceptUnloadForCapture(s32 x, s32 y, struct AiTargetPosition *pos);
void CheckSecondCargoUnload(s32 x, s32 y, struct AiTargetPosition *out);
void RequestTransportIfFaster(s32 targetX, s32 targetY, s32 transportType, s32 requestRole);
void FindEmptyTransportCopterInRange(struct AiTargetPosition *out);
void WaitForBattleKeys(u16 keyMask);
void SetCellIfFreeOfUnitAndProperty(s32 x, s32 y, struct AiTargetPosition *out);

/* ai/ai_co_power.c */
s32 ShouldUsePowerAtTurnStart(void);
s32 ShouldUsePowerAfterMoves(void);
s32 ShouldUsePowerToRepair(void);
s16 ShouldAiUseSnowPower(void);
u8 PickMeteorTargetUnit(u16 player);
s32 PickMeteorTargetByValue(u16 player);
s32 PickMeteorTargetByHp(u16 player);
s32 PickMeteorTargetFavoringIndirectUnits(u16 player);

/* ai/ai_phases.c */
void StartAiSupplyPhase(void);
void StartAiCombatAttackPhase(void);
void StartAiFighterBomberPhase(void);
void StartAiIndirectAttackPhase(void);
void StartAiClearTargetCountsPhase(void);
void StartAiCoPowerPhase(void);
void StartAiEmptyTransportPhase(void);
void StartAiFootSoldierPhase(void);
void StartAiUnloadPhase(void);
void StartAiLoadedTransportPhase(void);
void StartAiCombatMovePhase(void);
void StartAiLanderPhase(void);
void StartAiApcSupplyPhase(void);
void StartAiProductionPhase(void);
void SortAiUnitQueue(s32 sortOrder);

/* ai/ai_unit_decisions.c */
void DecideNextAiUnitAction(void);
void SendLinkPendingAction(void);
void OrderAiUnitAction(u16 x, u16 y, u8 actionCode, u8 parameter1, u8 parameter2);
void TryCaptureProperty(void);
void TrySupplyUnitInReach(void);
void TryAttackByChance(void);
void AttackOrRunAiUnitRole(void);
void RunAiClearTargetCounts(void *unused1, void *unused2);
void DecideCoPowerUse(void);
void DecideEmptyTransportAction(void);
void TryUnloadTransport(void);
void DecideLoadedTransportAction(void);
void DecideActionByUnitRole(void *unused1, void *unused2);
void DecideFootSoldierAction(void);
void DecideLanderAction(void);
void MoveLanderToNearestFreePort(void);
void DecideApcSupplyAction(void);
void TryJoinUnitOnProperty(void);
void TryHoldPropertyAgainstInfantry(void);
void TryAttackBestTarget(void);

/* ai/ai_unit_decision.c */
void MoveUnitToRepair(void);
void MoveUnitToSupply(void);
void TryRetreatForSupplyOrRepair(void);
void TryJoinDamagedUnit(void);
void MoveTransportToNearestLoadingCell(void);

/* ai/ai_unit_roles.c */
void DoNothingForAiRole(void);
void MoveTowardEnemyHq(void);
void MoveToEscortFootSoldierOrLander(void);
void MoveTowardCapturableProperty(void);
void MoveTowardCapturablePropertyInRange(void);
void MoveTowardEnemyWorthAttacking(void);
void MoveTowardMarkedOwnProperty(void);
void MoveTowardStrongestEnemySector(void);
void MoveToDefendHq(void);
void RunAiUnitRole(void);
void MoveToLanderPickupPoint(void);
void EndAiUnitDecision(void);
void MoveUnitOutOfThreat(void);
void TryBoardReachableTransport(void);
void FindReachableTransport(u8 a, struct AiTargetPosition *out);

/* ai/pending_action.c */
void UpdatePendingAction(void);
void StartPendingAction(void);
void StartPendingActionMove(void);
void PerformPendingAction(void);
void BuyPendingUnit(void);
void BuyPendingUnitWithRole(void);
void EndTurnFromPendingAction(void);
void UsePendingCoPower(void);

/* ai/ai_pending_action.c */
void StartPendingAttackTargetDisplay(void);
void ShowPendingAttackTarget(void);
void ExecutePendingAttack(void);
void ExecutePendingAttackInTask(void);
void ReloadMapScreenWithFadeIn(void);
void FinishPendingActionInTask(void);
void FinishPendingUnload(void);
void FinishPendingAction(void);
void UnloadPendingCargo(u8 cargoSlot);
void DiveSelectedUnit(void);
void SurfaceSelectedUnit(void);
void DestroySelectedUnit(void);

/* ai/ai_production.c */
void RunAiProduction(void);
void ProduceAiUnit(u16 mechChance);

/* ai/ai_production_choice.c */
void ChooseAiFootSoldierProduction(u16 mechChance);
void ChooseAiTransportProduction(void);
void ChooseAiTransportCopterProduction(void);
void ChooseAiApcProduction(void);
void ChooseAiLanderProduction(void);
void ChooseAiSubmarineProduction(void);
void ChooseAiCounterProduction(void);
void ChooseAiBalancedProduction(void);
void CalculateAiMechChance(u16 *chance);
s32 ListAiFreeProductionSites(void);
s32 CountAiFreeProductionSites(s32 siteKind);
void CalculateAiUnitTypeFillRates(void);
void ExcludeUnbuildableAiUnitTypes(void);
u8 FindMostNeededAiUnitType(void);
void BuyChosenAiUnit(void);
u8 ChooseAiUnitRole(u8 unitTypeIndex);
u8 ChooseAiProductionSite(struct AiTargetPosition *position);
s32 RateAiProductionSites(u8 domain, u8 targetKind, struct AiTargetPosition *position);
u8 TakeBestAiProductionSite(struct AiTargetPosition *position);

/* ai/ai_turn.c */
void ClearBg3TilemapBuffer(void);
void DrawAiDebugInfo(void);
void UpdateAiTurn(void);
void LoadAiParameters(u16 player);
void StartAiTurn(void);
void CombineAiParameters(struct AiParameters *destination, u8 baseId, u8 row, u16 player);
void CopyAiParameters(struct AiParameters *destination, struct AiParameters *source);
void EndAiTurn(void);
void RunNextAiStep(void);
void BuildCaptureOpportunityMap(void);
void ClearPropertyAiData(void);
void CountEnemyProperties(void);
s32 CountPlayerProperties(u8 player);
void CheckUnitNeedsRepairOrSupply(struct AiUnitState *unit);
void CheckUnitSupplyDone(struct UnitByteState *unit);
void CheckUnitRepairDone(struct UnitByteState *unit);
void UpdateUnitRepairSupplyStates(void);
void DetectMapPropertyKinds(void);
void InitAiCaptureMapAndTargetCounts(void);

/* ai/ai_property_groups.c */
void BuildAllPropertyGroups(void);
void BuildPlayerPropertyGroups(void);
void ClearPropertyGroupStarts(void);
void BuildPropertyGroupsForUnitType(s32 groupSet, s32 unitType);
void ListPropertyDistancesFromHq(void);
u8 TakeNearestUngroupedProperty(u32 *outX, u32 *outY);

/* ai/ai_influence_maps.c */
void BuildThreatMap(void);
void AddPlayerThreatsToMap(u16 player, u8 threatClassMask);
u8 IsUnitNearEnoughToThreaten(struct Unit *target, struct Unit *enemy);
void ClearSectorInfluenceMap(void);
void AddUnitInfluenceToSectors(u8 sideFilter);
void RateSectorPropertyOwnership(void);
void BuildSectorInfluenceMap(u8 sideFilter);
void CalculateUncounteredEnemyHp(void);

/* ai/ai_debug.c */
void UpdateAiUnitDebugView(void);

#endif /* AI_H */
