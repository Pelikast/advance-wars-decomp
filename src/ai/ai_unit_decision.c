/*
 * AI unit decisions: moving a unit to repair or supply, joining damaged units, and moving a
 * transport to a loading cell.
 */

#include "map.h"
#include "unit.h"
#include "turn.h"
#include "editor.h"
#include "ai.h"

#define AI_NO_TARGET        0x270F
#define AI_FULL_CAUTION     100
#define MAX_UNIT_HP         100
#define AI_UNIT_COUNT       64
#define AI_DECISION_RETREAT 0x02
#define MAX_RANGE_MAP_VALUE 0x7FFF

/* Clears the low half (x) of a packed target position while keeping its high half (y). */
#define KEEP_TARGET_Y 0xFFFF0000

/* Both copter types have consecutive numbers. */
#define IS_COPTER_TYPE(type) ((u8)((type) - UNIT_BATTLE_COPTER) <= 1)

enum
{
    AI_NEED_NONE = 0,
    AI_NEED_SUPPLY = 1,
    AI_NEED_REPAIR = 2
};

enum
{
    AI_ACTION_REPAIR = 2,
    AI_ACTION_LOAD = 6,
    AI_ACTION_JOIN = 9
};

/*
 * The AI state byte of a unit: a need code, three unknown bits and the number of units loaded on
 * a Cruiser. struct Unit splits this byte differently.
 */
struct UnitAiStateBits
{
    u8 need : 3;
    u8 unknown : 3;
    u8 loadedUnits : 2;
};

union UnitAiState
{
    u8 raw;
    struct UnitAiStateBits bits;
};

/* The same AI state byte, with three bits for the need code and two for the units loaded. */
struct UnitAiStateSplits
{
    u8 filler0[9];
    u8 low3 : 3;
    u8 mid3 : 3;
    u8 hi2 : 2;
};

/* The AI state byte sits just before aiRoll in struct Unit. */
#define UNIT_AI_STATE(unit) ((union UnitAiState *)((u8 *)&(unit)->aiRoll - 1))

/* The same target position as an AiTargetPosition, as signed coordinates and as a CellPosition. */
struct SignedAiTargetPosition
{
    s16 x;
    s16 y;
};

union AiTargetPositionData
{
    struct AiTargetPosition target;
    struct SignedAiTargetPosition signedTarget;
    struct CellPosition cellPosition;
    s32 packed;
};

/* Table of the functions that move a unit to supply and to repair, indexed by need code - 1. */
union SupplyRepairFunctions
{
    void (*functions[2])(void);
    u64 packed;
};

/* One entry of the per-type transport table: the rules of that type, then data not used here. */
struct TransportRulesTableEntry
{
    struct TransportRules *rules;
    u8 filler[0x6C];
};

extern union SupplyRepairFunctions gSupplyRepairFunctions;

/*
 * Moves a computer unit that needs repair to the nearest friendly repair property. It tries twice,
 * first with full caution and then with none; if the property is in reach it goes there this turn,
 * otherwise it moves toward it.
 */
void MoveUnitToRepair(void)
{
    union AiTargetPositionData target;
    s32 attempt;
    void *targetList;
    s32 zero;
    s32 movementCost;
    u8 savedCaution;

    savedCaution = gAiUnitParameters->cautionPercent;
    targetList = (void *)gAiTargetList;
    gAiUnitParameters->cautionPercent = AI_FULL_CAUTION;
    for (attempt = 0; attempt <= 1; attempt++)
    {
        SetRangeMapBuffer((s32)gMap->rangeMap);
        gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, 0x78, 1);
        ListRepairPropertiesInRange(targetList);
        target.packed = (target.packed & KEEP_TARGET_Y) | AI_NO_TARGET;
        TakeNearestListEntry(targetList, &target.target);
        if (target.target.x == AI_NO_TARGET)
            break;
        gAiUnitParameters->cautionPercent = (zero = 0, savedCaution);
        movementCost = (s8)gRangeMap[target.target.y][target.target.x];
        if (movementCost <= GetMovementPointsLimitedByFuel(gSelectedUnit))
        {
            ((s32 (*)(s16, s16, s32, u8, s32))OrderAiUnitAction)(target.signedTarget.x, target.signedTarget.y,
                                                                 AI_ACTION_REPAIR, 0, zero);
        }
        else
        {
            MoveUnitTowardCell(&target.cellPosition);
        }
        gAiUnitParameters->cautionPercent = 0;
    }
    gAiUnitParameters->cautionPercent = savedCaution;
}

/*
 * Moves a computer unit that needs supply toward the nearest supplying unit in reach, or else
 * toward a supply source at any distance. A copter boards a Cruiser in reach.
 */
void MoveUnitToSupply(void)
{
    void *targetList;
    struct Unit *supplier;
    union AiTargetPositionData target;
    s32 attempt;
    s8 movementCost;
    u16 row;

    targetList = (void *)gAiTargetList;
    CalculateUnitMovementRange(gSelectedUnit);
    ExtendRangeByOneCell(0x79);
    ListSupplyUnitsInRange(targetList);

    for (attempt = 0; attempt < 2; attempt++)
    {
        target.packed = (target.packed & KEEP_TARGET_Y) | AI_NO_TARGET;
        TakeNearestListEntry(targetList, &target.target);
        if (target.target.x == AI_NO_TARGET)
        {
            gMovementRangeFunction(gSelectedUnit->x, gSelectedUnit->y, gSelectedUnit->type, 0x78, 1);
            targetList = (void *)gAiTargetList;
            ((s32 (*)())ListSupplySourcesInRange)();
        }
        else
        {
            if (gMap->units[gMap->rowOffsets[(row = target.target.y)] + target.target.x] != 0)
            {
                supplier = &gUnits[gMap->units[gMap->rowOffsets[row] + target.target.x]];
                movementCost = gRangeMap[row][target.target.x];
                if (movementCost <= GetMovementPointsLimitedByFuel(gSelectedUnit))
                {
                    if (supplier->type == UNIT_CRUISER)
                    {
                        if (IS_COPTER_TYPE(gSelectedUnit->type))
                        {
                            ((struct UnitAiStateSplits *)supplier)->hi2++;
                            ((struct UnitAiStateSplits *)gSelectedUnit)->mid3 = 0;
                            ((struct UnitAiStateSplits *)gSelectedUnit)->low3 = 0;
                            ((s32 (*)(s16, s16, s32, s32, s32))OrderAiUnitAction)(
                                target.signedTarget.x, target.signedTarget.y, AI_ACTION_LOAD, 0, 0);
                        }
                    }
                }
            }
            MoveUnitTowardCell(&target.cellPosition);
        }
    }
}

/*
 * If the selected unit needs supply or repair and is not capturing, marks it as retreating, tries
 * to join it with another unit, then runs the matching supply or repair function.
 */
void TryRetreatForSupplyOrRepair(void)
{
    u32 table[2];
    u8 state;
    u32 offset;

    *(u64 *)table = gSupplyRepairFunctions.packed;
    SetRangeMapBuffer((s32)gMap->rangeMap);
    if (gSelectedUnit->capturePoints == 0)
    {
        state = UNIT_AI_STATE(gSelectedUnit)->raw;
        if ((7 & state) && ((u32)((u32)(state << 0x1D) >> 0x1D) <= (u32)AI_NEED_REPAIR))
        {
            gAiDecisionFlags |= AI_DECISION_RETREAT;
            TryJoinDamagedUnit();
            offset = ((u32)(UNIT_AI_STATE(gSelectedUnit)->raw << 0x1D) >> 0x1B) - 4;
            ((void (*)(void))(*(u32 *)((u8 *)table + offset)))();
        }
    }
}

/*
 * If the selected unit has 50 HP or less, orders it to join the reachable unit of the same type
 * and army with the most HP, provided the total is at most 100 and neither has cargo.
 */
void TryJoinDamagedUnit(void)
{
    s32 bestHp = 0;
    s32 bestX = -1;
    s16 bestY;
    s32 i;

    if (gSelectedUnit->hp > MAX_UNIT_HP / 2)
        return;
    CalculateUnitMovementRange(gSelectedUnit);

    for (i = gActiveArmyUnitBase; i < gActiveArmyUnitBase + AI_UNIT_COUNT; i++)
    {
        struct Unit *other = &gUnits[i];
        if (gSelectedUnit->type == other->type && gSelectedUnit->hp + other->hp <= MAX_UNIT_HP
            && gSelectedUnit->cargo[0] + other->cargo[0] == 0 && gSelectedUnit != &gUnits[i]
            && other->flags != UNIT_FLAG_CARRIED && other->hp > bestHp
            && (s8)gRangeMap[other->y][other->x] > 0)
        {
            bestX = other->x;
            bestY = other->y;
            bestHp = other->hp;
        }
    }

    if (bestX != -1)
    {
        UNIT_AI_STATE(gSelectedUnit)->bits.need = 0;
        ((s32 (*)(s16, s32, s32, s32, s32))OrderAiUnitAction)(bestX, bestY, AI_ACTION_JOIN, 0, 0);
    }
}

/*
 * Moves the selected transport to the nearest reachable empty cell whose terrain allows loading
 * and is not a property of its own team; ends the unit's decision if there is none.
 */
void MoveTransportToNearestLoadingCell(void)
{
    struct AiTargetPosition pos;
    s32 row;
    s32 column;
    s16 bestRange;
    struct TransportRulesTableEntry *info;

    bestRange = MAX_RANGE_MAP_VALUE;
    info = (struct TransportRulesTableEntry *)&gUnitTransportData;
    SetRangeMapBuffer((s32)gMap->rangeMap);
    CalculateUnitMovementRange(gSelectedUnit);
    pos.x = AI_NO_TARGET;

    for (row = 0; row < gMap->height; row++)
    {
        for (column = 0; column < gMap->width; column++)
        {
            if (gRangeMap[row][column] < 0)
                continue;
            if (gMap->units[gMap->rowOffsets[row] + column] != 0)
                continue;
            if (IsPropertyAlliedWithUnit(gSelectedUnitId, gMap->terrain[gMap->rowOffsets[row] + column]) == 1)
                continue;
            if (info[gSelectedUnit->type]
                    .rules->canUnloadOnTerrain[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[row] + column])]
                == 0)
                continue;
            if (gRangeMap[row][column] <= bestRange)
            {
                pos = (struct AiTargetPosition){column, row};
                bestRange = gRangeMap[row][column];
            }
        }
    }

    if (pos.x != AI_NO_TARGET)
        MoveUnitTowardCell((struct CellPosition *)&pos);
    else
        EndAiUnitDecision();
}
