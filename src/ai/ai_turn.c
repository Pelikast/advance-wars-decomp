/*
 * Computer player turn: loading and combining the AI parameters of a player, advancing the AI
 * through its states, and the property, capture and supply data it relies on.
 */

#include "text.h"
#include "unit.h"
#include "turn.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "link.h"
#include "ai.h"
#include "lib.h"

#define LAST_BUILT_IN_MAP_NUMBER  0xA3
#define AI_PARAMETER_USE_ONLY_ROW 0xFF

/* AI view of a unit: the repair or supply state is the low 3 bits of the byte at 0x09. */
struct AiUnitState
{
    u8 type;
    u8 flags;
    u8 x;
    u8 y;
    u16 hp : 7;
    u16 ammo : 4;
    u16 capturePoints : 5;
    u8 fuel : 7;
    u8 damageDealt : 1;
    u8 cargo0;
    u8 cargo1;
    u8 state : 3;
    u8 unk09High : 5;
    u8 aiRoll;
    u8 unk0B;
};

/* Plain byte view of a unit for the checks that mask its HP, fuel and state. */
struct UnitByteState
{
    u8 type;
    u8 flags;
    u8 x;
    u8 y;
    u8 hp;
    u8 byte5;
    u8 fuel;
    u8 cargo[2];
    u8 state;
};

/* The three checks run on every unit of the active army, by its repair or supply state. */
struct UnitRepairSupplyChecks
{
    void (*checks[3])(struct AiUnitState *);
};

/*
 * The AI parameters of a unit type keep its HP and fuel limits in the bytes at 0x02 and 0x03.
 * The pointer is read as volatile because it is loaded again for each limit.
 */
#define AI_UNIT_LIMIT(index) ((u8 *)*(struct AiUnitParameters *volatile *)&gAiUnitParameters)[index]

/* Parameters loaded for the active player, and the working copy used by the AI. */
extern struct AiParameters gAiLoadedParameters;
extern struct AiParameters gAiParametersBuffer;

/* Tables of AI parameter sets and the rows that choose them. */
extern struct AiParameters gAiParameterSets[];
extern u8 gAiParameterSetIds[];
extern u8 gDefaultAiParameterRows[];

/* One bit for each kind of property found on the map. */
extern u8 gPropertyKindBits[];

/* Functions called for each step of an AI turn, without and with fog of war. */
extern void (*gAiSteps[])(void);
extern void (*gAiStepsInFog[])(void);

extern struct UnitRepairSupplyChecks gUnitRepairSupplyChecks;

#define BG3_TILEMAP_LAST_INDEX 0x3FF

/* Sizes of the AI parameter sets: 16-byte header, then 24 unit types of 12 bytes each. */
#define AI_PARAMETERS_HEADER_SIZE    0x10
#define AI_PARAMETER_UNIT_SIZE       12 /* bytes of struct AiUnitParameters */
#define AI_PARAMETER_UNIT_TYPE_COUNT 24
#define AI_PARAMETER_ROW_LENGTH      12 /* CO entries in one row of the parameter table */

/* The property list has 92 entries and ends with terrain 0xFF. */
#define PROPERTY_COUNT    92
#define PROPERTY_LIST_END 0xFF

/* Place on the screen where DrawAiDebugInfo prints its numbers, one line each. */
#define AI_DEBUG_X 8
enum
{
    AI_DEBUG_STATE_Y = 0x28,
    AI_DEBUG_STEP_Y = 0x30,
    AI_DEBUG_UNIT_TYPE_Y = 0x38,
    AI_DEBUG_UNIT_ROLE_Y = 0x40,
    AI_DEBUG_CARGO_ROLE_Y = 0x48,
    AI_DEBUG_UNIT_NUMBER_Y = 0x58
};

/* Sets to 0 the 0x400 entries of the background 3 tilemap in RAM. */
void ClearBg3TilemapBuffer(void)
{
    u16 i;

    for (i = 0; (u32)i <= BG3_TILEMAP_LAST_INDEX; i++)
    {
        gBg3TilemapBuffer[i] = 0;
    }
}

/*
 * Draws debug numbers on the left of the screen: computer player's state and step, then type, role
 * and number of the selected unit, and the role of a Lander's first cargo.
 */
void DrawAiDebugInfo(void)
{
    DrawDebugNumber(AI_DEBUG_X, AI_DEBUG_STATE_Y, (s16)(*(volatile u16 *)&gAiState));
    DrawDebugNumber(AI_DEBUG_X, AI_DEBUG_STEP_Y, gAiStepIndex);
    DrawDebugNumber(AI_DEBUG_X, AI_DEBUG_UNIT_TYPE_Y, (s16)gSelectedUnit->type);
    DrawDebugNumber(AI_DEBUG_X, AI_DEBUG_UNIT_ROLE_Y, (s16)gSelectedUnit->aiRole);
    if (gSelectedUnit->type == UNIT_LANDER)
    {
        DrawDebugNumber(AI_DEBUG_X, AI_DEBUG_CARGO_ROLE_Y, (s16)gUnits[gSelectedUnit->cargo[0]].aiRole);
    }
    DrawDebugNumber(AI_DEBUG_X, AI_DEBUG_UNIT_NUMBER_Y, (s16)gSelectedUnitId);
}

/*
 * Runs the computer player according to its state: 0 start of turn, 1 next step, 2 decide for the
 * next unit, 3 carry out an action, 5 production, 4 end of turn.
 */
void UpdateAiTurn(void)
{
    s16 state;

    state = (s16)(*(volatile u16 *)&gAiState);
    switch (state)
    {
    case 0:
        StartAiTurn();
        return;
    case 1:
        RunNextAiStep();
        return;
    case 2:
        DecideNextAiUnitAction();
        return;
    case 3:
        UpdatePendingAction();
        return;
    case 5:
        RunAiProduction();
        return;
    case 4:
        EndAiTurn();

    default:
        return;
    }
}

/*
 * Loads the computer player parameters of a player according to the map and the player's CO,
 * then makes the working copy.
 */
void LoadAiParameters(u16 player)
{
    struct MapInfo *mapInfo;
    u8 idx;

    if (gGameState.mapNumber <= LAST_BUILT_IN_MAP_NUMBER)
    {
        struct MapInfo *base;

        base = gMapInfos;
        mapInfo = base + gGameState.mapNumber;
        if (mapInfo->aiParameterCombination == AI_PARAMETER_USE_ONLY_ROW)
        {
            CopyAiParameters(
                &gAiLoadedParameters,
                &gAiParameterSets[gAiParameterSetIds[gPlayers[player].co
                                                     + mapInfo->aiParameterRow * AI_PARAMETER_ROW_LENGTH]]);
        }
        else
        {
            CombineAiParameters(&gAiLoadedParameters, mapInfo->aiParameterCombination,
                                mapInfo->aiParameterRow, player);
        }
    }
    else
    {
        if (gMapPropertyKinds <= 3)
            idx = gDefaultAiParameterRows[gMapPropertyKinds];
        else
            idx = 4;
        CopyAiParameters(
            &gAiLoadedParameters,
            &gAiParameterSets[gAiParameterSetIds[gPlayers[player].co + idx * AI_PARAMETER_ROW_LENGTH]]);
    }
    CopyAiParameters(&gAiParametersBuffer, &gAiLoadedParameters);
}

/*
 * Prepares the computer player's turn: property data, parameters, capture and influence maps,
 * repair and supply states, then goes to state 1.
 */
void StartAiTurn(void)
{
    ClearPropertyAiData();
    CountEnemyProperties();
    DetectMapPropertyKinds();
    LoadAiParameters(gActivePlayer);
    InitAiCaptureMapAndTargetCounts();
    ClearSectorInfluenceMap();
    UpdateUnitRepairSupplyStates();
    gAiState = 1;
    gLinkMessageAwaitingAck = (gAiStepIndex = 0);
}

/*
 * Builds parameters in destination from set baseId: copies its header and adds to its per-unit
 * values those of the set chosen by the table row and the CO of the player.
 */
void CombineAiParameters(struct AiParameters *destination, u8 baseId, u8 row, u16 player)
{
    struct AiParameters *base;
    struct AiParameters *delta;
    u8 *out;
    u8 *add;
    u8 *in;
    s32 i;

    base = &gAiParameterSets[baseId];
    delta = &gAiParameterSets[gAiParameterSetIds[gPlayers[player].co + row * AI_PARAMETER_ROW_LENGTH]];

    destination->minFootSoldiers = base->minFootSoldiers;
    destination->footSoldierPropertyPercent = base->footSoldierPropertyPercent;
    destination->footSoldierArmyPercent = base->footSoldierArmyPercent;
    destination->mechChancePerDay = base->mechChancePerDay;
    destination->maxTransportCopterPercent = base->maxTransportCopterPercent;
    destination->maxApcPercentWithAirports = base->maxApcPercentWithAirports;
    destination->maxApcPercentWithoutAirports = base->maxApcPercentWithoutAirports;
    destination->maxLanderPercent = base->maxLanderPercent;
    destination->maxFillRate = base->maxFillRate;
    destination->captureTargetCount = base->captureTargetCount;
    destination->distantCaptureTargetCount = base->distantCaptureTargetCount;
    destination->transportTargetCount = base->transportTargetCount;
    destination->attackerTargetCount = base->attackerTargetCount;
    destination->filler0D[0] = base->filler0D[0];
    destination->maxTravelTurns = base->maxTravelTurns;
    destination->maxRangeCost = base->maxRangeCost;

    out = (u8 *)destination + AI_PARAMETERS_HEADER_SIZE;
    add = (u8 *)delta + AI_PARAMETERS_HEADER_SIZE;
    in = (u8 *)base + AI_PARAMETERS_HEADER_SIZE;
    for (i = 0; i < AI_PARAMETER_UNIT_TYPE_COUNT; i++)
    {
        out[0] = in[0] + add[0];
        out[1] = in[1] + add[1];
        out[2] = in[2] + add[2];
        out[3] = in[3] + add[3];
        out[4] = in[4] + add[4];
        out[5] = in[5] + add[5];
        out[6] = in[6] + add[6];
        out[7] = in[7] + add[7];
        out[8] = in[8] + add[8];
        out[9] = in[9] + add[9];
        out[10] = in[10] + add[10];
        out[11] = in[11] + add[11];
        out += AI_PARAMETER_UNIT_SIZE;
        add += AI_PARAMETER_UNIT_SIZE;
        in += AI_PARAMETER_UNIT_SIZE;
    }
}

/*
 * Copies a block of computer player parameters from source to destination: a 16-byte header, then
 * 12 bytes for each of the 24 unit types.
 */
void CopyAiParameters(struct AiParameters *destination, struct AiParameters *source)
{
    s32 i;
    u8 *sourceData;
    u8 *destinationData;

    destination->minFootSoldiers = source->minFootSoldiers;
    destination->footSoldierPropertyPercent = source->footSoldierPropertyPercent;
    destination->footSoldierArmyPercent = source->footSoldierArmyPercent;
    destination->mechChancePerDay = source->mechChancePerDay;
    destination->maxTransportCopterPercent = source->maxTransportCopterPercent;
    destination->maxApcPercentWithAirports = source->maxApcPercentWithAirports;
    destination->maxApcPercentWithoutAirports = source->maxApcPercentWithoutAirports;
    destination->maxLanderPercent = source->maxLanderPercent;
    destination->maxFillRate = source->maxFillRate;
    destination->captureTargetCount = source->captureTargetCount;
    destination->distantCaptureTargetCount = source->distantCaptureTargetCount;
    destination->transportTargetCount = source->transportTargetCount;
    destination->attackerTargetCount = source->attackerTargetCount;
    destination->filler0D[0] = source->filler0D[0];
    destination->maxTravelTurns = source->maxTravelTurns;
    destination->maxRangeCost = source->maxRangeCost;

    destinationData = (u8 *)destination + AI_PARAMETERS_HEADER_SIZE;
    sourceData = (u8 *)source + AI_PARAMETERS_HEADER_SIZE;
    for (i = AI_PARAMETER_UNIT_TYPE_COUNT - 1; i >= 0; i--)
    {
        destinationData[0] = sourceData[0];
        destinationData[1] = sourceData[1];
        destinationData[2] = sourceData[2];
        destinationData[3] = sourceData[3];
        destinationData[4] = sourceData[4];
        destinationData[5] = sourceData[5];
        destinationData[6] = sourceData[6];
        destinationData[7] = sourceData[7];
        destinationData[8] = sourceData[8];
        destinationData[9] = sourceData[9];
        destinationData[10] = sourceData[10];
        destinationData[11] = sourceData[11];
        destinationData += AI_PARAMETER_UNIT_SIZE;
        sourceData += AI_PARAMETER_UNIT_SIZE;
    }
}

/*
 * Once no link message is awaiting acknowledgement, ends the turn, sets the computer player's
 * state to 0 and, if link play is on, sends the end of turn message to the other consoles.
 */
void EndAiTurn(void)
{
    if (gLinkMessageAwaitingAck != 1)
    {
        EndTurn();
        gAiState = 0;
        if (gGameState.linkPlay != 0)
        {
            SendLinkEndTurnAction(gGameState.nextWeather);
        }
    }
}

/*
 * Calls the next function in the computer player's step list and advances the step index; one list
 * is used without fog and another with fog.
 */
void RunNextAiStep(void)
{
    if (gGameState.fog == 0)
    {
        gAiSteps[gAiStepIndex++]();
    }
    else
    {
        gAiStepsInFog[gAiStepIndex++]();
    }
}

/*
 * Counts, for each map cell, how many properties still to be captured are within 3 infantry
 * movement points, skipping allied properties and those already occupied by an allied foot
 * soldier.
 */
void BuildCaptureOpportunityMap(void)
{
    s32 i;
    s32 j;
    s32 k;
    u8 unitNumber;

    SetRangeMapBuffer((s32)gMap->rangeMap);
    FillMapLayer_AiUtil(gMap->captureOpportunities, 0);

    for (i = 0; gProperties[i].terrain != PROPERTY_LIST_END; i++)
    {
        if (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[gProperties[i].y] + gProperties[i].x])
            == TERRAIN_REEF)
            continue;
        if (IsPropertyAlliedWithUnit(gActiveArmyUnitBase,
                                     gMap->terrain[gMap->rowOffsets[gProperties[i].y] + gProperties[i].x])
            == 1)
            continue;
        unitNumber = gMap->units[gMap->rowOffsets[gProperties[i].y] + gProperties[i].x];
        /* needed to match: the shared prototype of AreUnitsAllied takes a s32 unit number */
        if (unitNumber != 0 && ((u8 (*)(s16, u8))AreUnitsAllied)(gActiveArmyUnitBase, unitNumber) == 1)
        {
            struct Unit *unit = &gUnits[unitNumber];

            /* a foot soldier already standing on the property leaves no place to capture */
            if (unit->type <= UNIT_MECH)
                continue;
        }
        gMovementRangeFunction(gProperties[i].x, gProperties[i].y, 1, 3, 0);
        for (j = 0; j < gMap->height; j++)
        {
            for (k = 0; k < gMap->width; k++)
            {
                if (gRangeMap[j][k] >= 0)
                    gMap->captureOpportunities[gMap->rowOffsets[j] + k]++;
            }
        }
    }
}

/*
 * Clears the AI bookkeeping of all 92 entries of the property list; aiClaimCount counts how often
 * the computer player has chosen the property.
 */
void ClearPropertyAiData(void)
{
    struct Property *property;
    s32 i;
    u8 zero;

    property = gProperties;
    zero = 0;
    for (i = PROPERTY_COUNT - 1; i >= 0; i--)
    {
        property->unk05 = zero;
        property->unk04 = zero;
        property->aiClaimCount = zero;
        property++;
    }
}

/*
 * Adds up the property counts of all enemies of the active player, taken from the enemy mask of
 * the player, and stores the total.
 */
void CountEnemyProperties(void)
{
    gEnemyPropertyCount = 0;
    if (gPlayers[gActivePlayer].enemyMask & 1)
        gEnemyPropertyCount += CountPlayerProperties(1);
    if (gPlayers[gActivePlayer].enemyMask & 2)
        gEnemyPropertyCount += CountPlayerProperties(2);
    if (gPlayers[gActivePlayer].enemyMask & 4)
        gEnemyPropertyCount += CountPlayerProperties(3);
    if (gPlayers[gActivePlayer].enemyMask & 8)
        gEnemyPropertyCount += CountPlayerProperties(4);
}

/*
 * Returns the number of bases, cities, airports and ports of a player, plus 1, probably for the
 * HQ.
 */
s32 CountPlayerProperties(u8 player)
{
    struct Player *playerData = &gPlayers[player];

    return playerData->baseCount + playerData->cityCount + playerData->airportCount + playerData->portCount
           + 1;
}

/*
 * For a unit in normal state, sets its state to 2 (needs repair) if its HP is below the limit for
 * its type, or to 1 (needs supply) if it has no ammo left or its fuel percentage is too low.
 */
void CheckUnitNeedsRepairOrSupply(struct AiUnitState *unit)
{
    if (unit->hp < AI_UNIT_LIMIT(3))
    {
        unit->state = 2;
    }
    else if (gUnitStats[unit->type].maxAmmo != 0 && unit->ammo == 0)
    {
        unit->state = 1;
    }
    else
    {
        u8 percent = unit->fuel * 100 / gUnitStats[unit->type].maxFuel;

        if (percent < AI_UNIT_LIMIT(2))
            unit->state = 1;
    }
}

/*
 * Returns a unit waiting for supply to the normal state (0) once its fuel is less than 5 below the
 * maximum.
 */
void CheckUnitSupplyDone(struct UnitByteState *unit)
{
    if ((s32)(gUnitStats[unit->type].maxFuel - 5) < (s32)((u32)(unit->fuel << 0x19) >> 0x19))
    {
        *(u8 *)&unit->state = (u8)(-8 & *(s32 *)&unit->state);
    }
}

/* Returns a unit waiting for repair to the normal state (0) once its HP is above 91. */
void CheckUnitRepairDone(struct UnitByteState *unit)
{
    if (((u32)(unit->hp << 0x19) >> 0x19) > 0x5B)
    {
        *(u8 *)&unit->state = (u8)(-8 & *(s32 *)&unit->state);
    }
}

/*
 * For every unit of the active army, selects the computer player parameters of its type and runs
 * the check matching its state: normal, needs supply or needs repair.
 */
void UpdateUnitRepairSupplyStates(void)
{
    struct UnitRepairSupplyChecks table;
    s32 i;
    struct AiUnitState *unit;

    table = gUnitRepairSupplyChecks;
    i = gActiveArmyUnitBase;
    if (i < gActiveArmyUnitBase + 0x40)
    {
        do
        {
            unit = (struct AiUnitState *)&gUnits[i];
            if (unit->type != 0)
            {
                gAiUnitParameters = (struct AiUnitParameters *)((u8 *)gAiParameters + (unit->type * 12 + 4));
                if (unit->state > 2)
                {
                    unit->state = 0;
                }
                table.checks[unit->state](unit);
            }
            i++;
        } while (i < gActiveArmyUnitBase + 0x40);
    }
}

/*
 * Scans the whole map and records, as bits, whether it has airports (bit 0), ports (bit 1) or
 * terrain 0x12 (bit 2).
 */
void DetectMapPropertyKinds(void)
{
    u8 buf[8];
    s32 i;
    s32 j;

    CopyMemory_StringMemory(buf, gPropertyKindBits, 5);
    gMapPropertyKinds = 0;

    for (i = 0; i < gMap->height; i++)
    {
        for (j = 0; j < gMap->width; j++)
        {
            gMapPropertyKinds |=
                buf[gTerrainProductionSiteKinds[gMap->terrain[gMap->rowOffsets[i] + j] & 0x1F] >> 1];
        }
    }
}

/*
 * At the start of the computer player's turn, builds the capture opportunity map and clears the
 * counts of how many units have chosen each own unit as target.
 */
void InitAiCaptureMapAndTargetCounts(void)
{
    BuildCaptureOpportunityMap();
    ClearAiUnitTargetCounts();
}
