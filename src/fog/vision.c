/*
 * Vision and fog of war: filling the vision layers, deciding which players see what from their
 * controller and team, and marking fogged cells that a unit can attack.
 */

#include "map.h"
#include "unit.h"
#include "turn.h"
#include "battle.h"
#include "fog.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"

/* Vision flags given to the players by the controller of the active player. */
extern u16 gControllerVisionFlags[];

/* Stride of struct Player in gPlayers, in bytes. */
#define PLAYER_DATA_SIZE 0x68

/* Size of one CO entry of gCoData, in bytes. */
#define CO_DATA_SIZE 0x124

/* Offset from gCoData to effects[0].unitModifiers[0] (0x24 + 0x1c). */
#define CO_UNIT_MODIFIERS_OFFSET 0x40

/* Sets every cell of a map layer to one fillValue, for all the cells inside the map. */
void FillMapLayer(u8 *layer, u16 fillValue)
{
    s16 i;
    s16 j;

    for (i = 0; i < gMap->height; i++)
    {
        for (j = 0; j < gMap->width; j++)
        {
            layer[gMap->rowOffsets[i] + j] = fillValue;
        }
    }
}

/*
 * Fills a vision layer with 1 (visible), except wood and reef cells, which are hidden unless an
 * air unit is on them.
 */
void RevealMapExceptHidingPlaces(u8 *visionLayer)
{
    s16 i;
    s16 j;
    struct Unit *unit;

    for (i = 0; i < gMap->height; i++)
    {
        for (j = 0; j < gMap->width; j++)
        {
            s32 idx = gMap->rowOffsets[i] + j;
            u8 terrainType = TERRAIN_TYPE(gMap->terrain[idx]);

            if (terrainType == TERRAIN_WOOD || terrainType == TERRAIN_REEF)
            {
                if (gMap->drawnUnits[idx] != 0
                    && (unit = &gUnits[gMap->drawnUnits[idx]],
                        (u8)(unit->type - UNIT_FIGHTER) <= UNIT_TRANSPORT_COPTER - UNIT_FIGHTER))
                {
                    visionLayer[idx] = 1;
                }
                else
                {
                    visionLayer[gMap->rowOffsets[i] + j] = 0;
                }
            }
            else
            {
                visionLayer[idx] = 1;
            }
        }
    }
}

/*
 * Returns 0 if playerB is not in the game, 1 if the two players are enemies and 2 if they are
 * allies.
 */
u16 GetPlayerRelation(u16 playerA, u16 playerB)
{
    if (gPlayers[playerB].controller == CONTROLLER_NONE)
        return 0;
    if (gPlayers[playerA].team != gPlayers[playerB].team)
        return 1;
    return 2;
}

/*
 * Returns TRUE if another player is both an ally of player and controlled by a human.
 */
bool8 HasHumanAlly(u16 player)
{
    u16 i;

    for (i = 1; i <= 3; i++)
    {
        if (GetPlayerRelation(player, player + i <= 4 ? player + i : player + i - 4) == 2
            && gPlayers[player + i <= 4 ? player + i : player + i - 4].controller == CONTROLLER_HUMAN)
            return 1;
    }
    return 0;
}

/*
 * When the active player is a computer, returns 1 if player a has human enemies from at least two
 * different teams.
 */
s32 HasHumanEnemiesInTwoTeams(s32 a)
{
    s32 i;
    s32 found;
    u8 team;

    if (gPlayers[gActivePlayer].controller == CONTROLLER_HUMAN)
        return 0;

    found = 0;
    i = 1;
    do
    {
        if (i != a && IsPlayerInGame(i) != 0)
        {
            if (found != 0)
            {
                if (gPlayers[i].controller == CONTROLLER_HUMAN)
                {
                    if (team != gPlayers[i].team && gPlayers[a].team != gPlayers[i].team)
                        return 1;
                }
            }
            else
            {
                if (gPlayers[i].controller == CONTROLLER_HUMAN && gPlayers[i].team != gPlayers[a].team)
                {
                    team = gPlayers[i].team;
                    found = 1;
                }
            }
        }
        i++;
    } while (i <= 4);
    return 0;
}

/*
 * Rebuilds the vision flags of every player from controllers and teams, then resets the two fog
 * layers to the active and displayed layers.
 */
void UpdatePlayerVisionFlags(void)
{
    u16 i;
    u16 j;
    u16 k;
    u16 flags;

    gPlayers[0].viewFlags = 0;
    for (i = 1; i <= 4; i++)
        gPlayers[i].viewFlags = 0;
    flags = gControllerVisionFlags[gPlayers[gActivePlayer].controller];
    if (flags == 1 && HasHumanAlly(gActivePlayer))
        flags = 3;
    gPlayers[gActivePlayer].viewFlags = flags;
    for (i = 1; i <= 3; i++)
    {
        j = gActivePlayer + i <= 4 ? gActivePlayer + i : gActivePlayer + i - 4;
        if (GetPlayerRelation(gActivePlayer, j) == 2)
            gPlayers[j].viewFlags = flags;
    }
    if (!((u8 (*)(u16))HasHumanEnemiesInTwoTeams)(gActivePlayer))
    {
        for (i = 1; i <= 3; i++)
        {
            j = gActivePlayer + i <= 4 ? gActivePlayer + i : gActivePlayer + i - 4;
            if (GetPlayerRelation(gActivePlayer, j) == 1 && gPlayers[j].controller == CONTROLLER_HUMAN)
            {
                gPlayers[j].viewFlags = flags ^ 3;
                for (k = 1; k <= 3; k++)
                {
                    if (GetPlayerRelation(j, j + k <= 4 ? j + k : j + k - 4) == 2)
                        gPlayers[j + k <= 4 ? j + k : j + k - 4].viewFlags = flags ^ 3;
                }
            }
        }
    }
    for (i = 1; i <= 5; i++)
    {
        if (i > 4)
        {
            gPlayers[gActivePlayer].viewFlags |= 2;
            break;
        }
        if (IsPlayerInGame(i) && gPlayers[i].controller == CONTROLLER_HUMAN)
            break;
        if (IsPlayerInGame(i) && (gPlayers[i].viewFlags & 2))
            break;
    }
    gActiveVisionLayer = 0;
    gDisplayVisionLayer = 1;
}

/*
 * Writes markValue in the range map cells within distance radius of (centerX, centerY) that are
 * hidden by fog, that is, whose cell in the vision layer is 0.
 */
void FillFoggedCellsInDiamond(s16 centerX, s16 centerY, s16 radius, s16 markValue)
{
    s16 y, x, rowDelta;

    rowDelta = -radius;
    for (y = centerY - radius; y <= centerY + radius; y++, rowDelta++)
    {
        if (y >= 0 && y < gMap->height)
        {
            for (x = centerX - radius + abs(rowDelta); x <= centerX + radius - abs(rowDelta); x++)
            {
                if (x >= 0 && x < gMap->width && gMap->vision[gMap->rowOffsets[y] + x] == 0)
                    gRangeMap[y][x] = markValue;
            }
        }
    }
}

/*
 * Writes markValue in the range map cells within distance radius of (centerX, centerY) that hold
 * a non-allied unit the selected unit can attack.
 */
void MarkAttackableUnitsInDiamond(s16 centerX, s16 centerY, s16 radius, s16 markValue)
{
    s16 rowDelta = -radius;
    s16 y = centerY - radius;
    s16 x;
    u8 unitNumber;

    for (; y <= centerY + radius; y++, rowDelta++)
    {
        if (y < 0 || y >= gMap->height)
            continue;

        for (x = centerX - radius + (rowDelta < 0 ? -rowDelta : rowDelta);
             x <= centerX + radius - (rowDelta < 0 ? -rowDelta : rowDelta); x++)
        {
            if (x < 0 || x >= gMap->width)
                continue;

            unitNumber = gMap->units[gMap->rowOffsets[y] + x];
            if (unitNumber == 0)
                continue;

            if (AreUnitsAllied(gSelectedUnitId, unitNumber) == 1)
                continue;

            ((void (*)(u8, u8, void *))CalculateBattleForecast)(gSelectedUnitId, unitNumber,
                                                                &gMoveDestination);
            if (gBattleAttacker.weapon != 0)
                gRangeMap[y][x] = markValue;
        }
    }
}

/*
 * Writes 0 in the fogged cells the unit can fire at from (x, y) and -1 in those closer than its
 * minimum range. Indirect units get the range bonus of their CO.
 */
void MarkFoggedCellsInAttackRange(s16 x, s16 y, struct Unit *unit)
{
    s32 cellX = x;
    s32 cellY = y;
    struct UnitStats *allStats;
    struct UnitStats *unitStats;
    struct UnitStats *minRangeStatsTable;
    struct UnitStats *minRangeStats;
    s32 unitType;
    struct Player *owner;
    u8 *coDataBase;
    u8 *modifiersBase;
    struct CoUnitModifiers *unitModifiers;
    s32 coOffset;
    s32 armyIndex;
    s32 playersBase;
    u8 maxRangeByte;
    s32 maxRange;
    s32 attackRange;

    allStats = gUnitStats;
    coOffset = unit->type;
    unitStats = &allStats[coOffset];
    if (unitStats->maxRange > 1)
    {
        maxRangeByte = *(vu8 *)&unitStats->maxRange; /* volatile read needed to match */
        maxRange = maxRangeByte;
        coDataBase = (u8 *)gCoData;
        coOffset <<= 2; /* unitModifiers is an array of 4-byte pointers */
        armyIndex = (s32)(unit - gUnits) >> 6;
        playersBase = (s32)gPlayers;
        /* the extra PLAYER_DATA_SIZE turns the zero-based army into the player number */
        owner = (struct Player *)(armyIndex * PLAYER_DATA_SIZE + playersBase + PLAYER_DATA_SIZE);
        coOffset += owner->coPowerState << 7; /* effects[coPowerState], 0x80 bytes each */
        if (gGameState.coPowerRule != 0)
            coOffset += owner->co * CO_DATA_SIZE;
        else
            coOffset += CO_DATA_SIZE; /* DEFAULT_CO (1) when CO Powers are off */
        /* effects[0].unitModifiers[0] starts CO_UNIT_MODIFIERS_OFFSET into gCoData */
        modifiersBase = coDataBase + CO_UNIT_MODIFIERS_OFFSET;
        unitModifiers = *(struct CoUnitModifiers **)(modifiersBase + coOffset);
        attackRange = maxRange + unitModifiers->range;
    }
    else
    {
        attackRange = unitStats->maxRange;
    }
    /* the first call passes the wide coordinates (needed to match) */
    ((void (*)(s32, s32, s32, s32))FillFoggedCellsInDiamond)(cellX, cellY, attackRange, 0);
    minRangeStatsTable = gUnitStats;
    unitType = unit->type;
    minRangeStats = &minRangeStatsTable[unitType];
    if (minRangeStats->maxRange != 1)
        FillFoggedCellsInDiamond(x, y, minRangeStats->minRange - 1, -1);
}
