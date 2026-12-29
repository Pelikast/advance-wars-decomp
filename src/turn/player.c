/*
 * Player and turn management: which players take part, turn order and day changes, player
 * setup, teams and alliances, properties and income.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "turn.h"
#include "fog.h"
#include "menu.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"

/* One bit for each player number, used to build the enemy masks. */
extern u8 gPlayerBits[5];

/* Bit 7 of a player's hqX, set when the player has no HQ. */
#define NO_HQ_FLAG 0x80

/* Unit numbers run from 1 to 255: 64 places for each of the four armies. */
#define LAST_UNIT_NUMBER 0xFF

/* Unit types run from 1 to 24. */
#define MAX_UNIT_TYPE 24

/* Width and height of one map cell in pixels. */
#define CELL_SIZE 16

/* Player number (1 to 4) of a unit: 64 unit places per army. */
#define UNIT_OWNER(unitNumber) (((s32)((unitNumber) << 16) >> 22) + 1)

/* Owner number (0 to 7) in the upper 3 bits of a terrain cell. */
#define TERRAIN_OWNER_INDEX(cell) ((u32)((cell) << 24) >> 29)

/* Bit 7 of a player's hqX, set when the player has no HQ. */
#define NO_HQ_FLAG 0x80

/* Width and height of one map cell in pixels. */
#define CELL_SIZE 16

/* Unit types run from 1 to 24. */
#define MAX_UNIT_TYPE 24

/* Unit numbers run from 1 to 255: 64 places for each of the four armies. */
#define LAST_UNIT_NUMBER 0xFF

/* Returns 1 when the player takes part in the battle and has not been defeated. */
u8 IsPlayerInGame(u8 player)
{
    if (gPlayers[player].controller != 0 && gPlayers[player].defeated == 0)
        return 1;
    return 0;
}

/* Returns the next player still in the game after the given one, wrapping from 4 back to 1. */
u16 GetNextPlayer(u16 player)
{
    do
    {
        player += 1;
        if (player == 5)
            player = 1;
    } while (!IsPlayerInGame((u8)player));
    return player;
}

/*
 * Returns 1 when the next player still in the game has a lower number than the active player,
 * meaning that a new day begins.
 */
s32 IsLastPlayerOfDay(void)
{
    u16 nextPlayer = gActivePlayer;

    do
    {
        nextPlayer += 1;
        if (nextPlayer == 5)
            nextPlayer = 1;
    } while (!IsPlayerInGame((u8)nextPlayer));

    if ((u32)nextPlayer < (u32)gActivePlayer)
        return 1;
    return 0;
}

/* Makes the next player still in the game active; after player 4, starts a new day and goes back to 1. */
void AdvanceToNextPlayer(void)
{
    do
    {
        if (++gActivePlayer == 5)
        {
            IncrementDay();
            gActivePlayer = 1;
        }
    } while (!IsPlayerInGame((u8)gActivePlayer));
}

/*
 * After a battle is loaded, restarts the search for ready units from the beginning and
 * recalculates the view flags of the players.
 */
void RestoreTurnStateAfterLoad(void)
{
    gLastReadyUnitSlot = 0;
    UpdatePlayerVisionFlags();
}

/*
 * Prepares the turn of the active player: unit base and owner bits, per-turn counters, view
 * flags, income, palettes and cursor position (HQ or screen centre on day 1, otherwise the saved
 * position).
 */
void SetUpPlayerTurn(void)
{
    s32 unitBase; /* needed to match */

    gActivePlayerOwnerBits = gActivePlayer << 5;
    gActiveArmyUnitBase = unitBase = (gActivePlayer - 1) << 6;
    gMovementPlayer = gActivePlayer;
    gLastReadyUnitSlot = 0;
    gPlayers[gActivePlayer].unitsDestroyedThisTurn = 0;
    gPlayers[gActivePlayer].coPowerReadyReported = 0;
    UpdatePlayerVisionFlags();
    CollectTurnIncome();
    LoadWindowPalette(gActivePlayer);
    LoadPlayerArmyPalette(gActivePlayer);
    if (gCurrentDay == 1)
    {
        if (((u8 (*)(u8))HasPlayerHq)((u8)gActivePlayer))
        {
            SetCursorPosition(gPlayers[gActivePlayer].hqX, gPlayers[gActivePlayer].hqY);
        }
        else
        {
            SetCursorPosition((s16)gMap->scrollX / CELL_SIZE + 7, (s16)gMap->scrollY / CELL_SIZE + 4);
        }
        gPlayers[gActivePlayer].cursorX = gCursorPosition.value.cell.x;
        gPlayers[gActivePlayer].cursorY = gCursorPosition.value.cell.y;
    }
    SetCursorPosition(gPlayers[gActivePlayer].cursorX, gPlayers[gActivePlayer].cursorY);
}

/* Begins the turn of the active player; the two parameters are ignored. */
void BeginPlayerTurn(void)
{
    SetUpPlayerTurn();
}

/* Puts each of the four players in a separate team (0 to 3) in the game settings. */
void ResetPlayerTeams(void)
{
    gGameState.teams[1] = 0;
    gGameState.teams[2] = 1;
    gGameState.teams[3] = 2;
    gGameState.teams[4] = 3;
}

/*
 * Copies controller, army, CO and team of each player from the game settings to the player
 * structures, builds the enemy masks and counts the units of each type on the map.
 */
void InitPlayersFromGameSettings(void)
{
    s16 i;

    for (i = 4 - GetCurrentMapPlayerCount(); i > 0; i--)
    {
        s32 player = 5 - i;
        gPlayerControllers[player] = 0;
    }

    gPlayers[1].controller = gGameState.controllers[1];
    gPlayers[2].controller = gGameState.controllers[2];
    gPlayers[3].controller = gGameState.controllers[3];
    gPlayers[4].controller = gGameState.controllers[4];

    for (i = 1; i <= 4; i++)
    {
        gPlayers[i].army = gGameState.armies[i];
        gPlayers[i].co = gGameState.cos[i];
        gPlayers[i].team = gGameState.teams[i];
        gPlayers[i].enemyMask = 0;
    }

    if (gGameState.coPowerRule == 0)
        gGameState.coPowersEnabled = 0;

    BuildPlayerEnemyMasks();

    for (i = 1; i <= LAST_UNIT_NUMBER; i++)
    {
        if (gUnits[i].type != 0)
            gPlayers[(i >> 6) + 1].unitCounts[gUnits[i].type]++;
    }
}

/*
 * For each player in use, sets the enemy mask to the bits of all players that belong to a
 * different team.
 */
void BuildPlayerEnemyMasks(void)
{
    u8 i;
    u8 j;

    i = 1;
    do
    {
        if (gPlayers[i].controller != 0)
        {
            j = 1;
            do
            {
                if (i != j)
                {
                    if (gPlayers[i].team != gPlayers[j].team)
                        gPlayers[i].enemyMask |= gPlayerBits[j];
                }
                j += 1;
            } while ((u32)j <= 4U);
        }
        i += 1;
    } while ((u32)i <= 4U);
}

/*
 * Resets the five player structures (funds, army, controller, counters, CO meter, units per
 * type), gives each a separate team and sets the player bits 1, 2, 4 and 8.
 */
void ClearPlayers(void)
{
    s32 player;
    s32 unitType;

    player = 0;
    do
    {
        gPlayers[player].funds = 0;
        gPlayers[player].army = 0;
        gPlayers[player].totalSpent = 0;
        gPlayers[player].unk11 = 0;
        gPlayers[player].defeatReason = 0;
        gPlayers[player].defeated = 0;
        gPlayers[player].controller = 0;
        gPlayers[player].unitsDestroyedThisTurn = 0;
        gPlayers[player].maxUnitsDestroyedInTurn = 0;
        gPlayers[player].coPowerMeter = 0;
        gPlayers[player].coPowerUseCount = 0;
        gPlayers[player].coPowerState = 0;
        gPlayers[player].coPowerReadyReported = 0;
        gPlayers[player].surrendered = 0;
        gPlayers[player].team = player;
        gPlayers[player].totalScore = 0;
        gPlayers[player].unusedCounter = 0;
        gPlayers[player].propertyCount = 0;
        unitType = 0;
        do
        {
            gPlayers[player].unitCounts[unitType] = 0;
            gPlayers[player].lostUnitCounts[unitType] = 0;
            unitType++;
        } while (unitType <= MAX_UNIT_TYPE);
        player++;
    } while (player <= 4);

    gPlayers[1].playerBit = 1;
    gPlayers[2].playerBit = 2;
    gPlayers[3].playerBit = 4;
    gPlayers[4].playerBit = 8;
}

/*
 * Returns the funds that a terrain type gives per day: the funds-per-property setting for
 * properties, 0 for any other terrain.
 */
s32 GetTerrainIncome(u8 terrain)
{
    switch (terrain)
    {
    case TERRAIN_CITY:
    case TERRAIN_HQ:
    case TERRAIN_AIRPORT:
    case TERRAIN_PORT:
    case TERRAIN_BASE:
    case 17:
    case 18:
        return gGameState.propertyFunds;

    default:
        return 0;
    }
}

/* Tells whether a player owns an HQ, that is whether bit 7 of the HQ x position is clear. */
s32 HasPlayerHq(u8 player)
{
    if (gPlayers[player].hqX & NO_HQ_FLAG)
        return 0;
    return 1;
}

/*
 * Goes through the whole map and recalculates for each player the income, the number of bases,
 * cities, airports and ports, and the HQ position.
 */
void RecountPlayerProperties(void)
{
    s32 i;
    s32 y;
    s32 x;
    u8 cell;
    s32 terrainType;
    u32 owner;
    struct Player *player;

    for (i = 0; i < 5; i++)
    {
        gPlayers[i].income = 0;
        gPlayers[i].baseCount = 0;
        gPlayers[i].cityCount = 0;
        gPlayers[i].airportCount = 0;
        gPlayers[i].portCount = 0;
        gPlayers[i].hqX |= NO_HQ_FLAG;
    }

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            cell = gMap->terrain[gMap->rowOffsets[y] + x];
            owner = TERRAIN_OWNER(cell);
            if (owner != 0)
            {
                player = &gPlayers[owner >> 5];
                terrainType = TERRAIN_TYPE(cell);
                switch (terrainType)
                {
                case TERRAIN_HQ:
                    player->income += GetTerrainIncome(terrainType);
                    player->hqX = x;
                    player->hqY = y;
                    break;
                case TERRAIN_BASE:
                    player->income += GetTerrainIncome(terrainType);
                    player->baseCount++;
                    break;
                case TERRAIN_CITY:
                    player->income += GetTerrainIncome(terrainType);
                    player->cityCount++;
                    break;
                case TERRAIN_AIRPORT:
                    player->income += GetTerrainIncome(terrainType);
                    player->airportCount++;
                    break;
                case TERRAIN_PORT:
                    player->income += GetTerrainIncome(terrainType);
                    player->portCount++;
                    break;
                }
            }
        }
    }
}

/*
 * Adds to the funds of the active player the property income plus the CO's daily bonus, and on
 * day 1 the CO's starting bonus.
 */
void CollectTurnIncome(void)
{
    s32 total;
    u16 player = gActivePlayer;
    s32 income = gPlayers[player].income;
    s32 bonus = CO_EFFECTS(player).dailyFundsBonus;

    if (gCurrentDay == 1)
        total = income + CO_EFFECTS(gActivePlayer).startingFundsBonus + bonus;
    else
        total = income + bonus;
    AddFunds(player, total);
}

/* Returns 1 when the player is not in the enemy mask of the other player, otherwise 0. */
u8 ArePlayersAllied(u16 player, u16 otherPlayer)
{
    if (gPlayers[player].playerBit & gPlayers[otherPlayer].enemyMask)
        return 0;
    return 1;
}

/* Tells whether the owner of a unit is in the same team as the active player. */
u8 IsUnitAlliedWithActivePlayer(s16 unitNumber)
{
    if (!(gPlayers[gActivePlayer].team != gPlayers[UNIT_OWNER(unitNumber)].team))
        return 1;
    return 0;
}

/* Tells whether the owners of two units are in the same team. */
u8 AreUnitsAllied(u16 unitNumber, s32 otherUnitNumber)
{
    if (!(gPlayers[UNIT_OWNER(unitNumber)].team != gPlayers[UNIT_OWNER(otherUnitNumber)].team))
        return 1;
    return 0;
}

/*
 * Tells whether the property described by a terrain byte (owner in the upper 3 bits) belongs to
 * the team of a unit; a neutral property gives 0.
 */
u8 IsPropertyAlliedWithUnit(s16 unitNumber, u8 terrain)
{
    s32 owner = (u32)(terrain << 24) >> 29;

    if (owner == 0 || gPlayers[((s32)(unitNumber << 16) >> 22) + 1].team != gPlayers[owner].team)
        return 0;
    return 1;
}

/*
 * Returns 1 when fog is on, the player is not the one whose view is shown and the unit type is a
 * transport, probably so that its cargo is not revealed.
 */
u8 ShouldHideTransportCargo(u8 unitType, u16 unused, u16 player)
{
    if (gGameState.fog != 0 && !(2 & gPlayers[player].viewFlags) && gUnitStats[unitType].transportRules != 0)
        return 1;
    return 0;
}

/*
 * Returns 1 if a player lost on the number of properties (goal reached by the enemy, or day limit);
 * the victory screen then counts the properties.
 */
s32 HasPlayerLostByProperties(void)
{
    s32 player;

    for (player = 1; player <= 4; player++)
    {
        if (gPlayers[player].controller != 0 && (gPlayers[player].defeatReason & 0x40) != 0)
            return 1;
    }
    return 0;
}

/* Returns the number of the first player controlled by a local human, or 0 if there is none. */
u8 GetFirstHumanPlayer(void)
{
    s32 player;

    for (player = 1; player <= 4; player++)
    {
        if (gPlayers[player].controller == CONTROLLER_HUMAN)
            return player;
    }
    return 0;
}

/*
 * Clears the defeated mark of every player whose team still has a player in the game, so that
 * allies share the victory.
 */
void ClearDefeatOfSurvivingTeams(void)
{
    s32 i;
    s32 j;

    i = 1;
    do
    {
        if (IsPlayerInGame(i) != 0)
        {
            j = 1;
            do
            {
                if (j != i)
                {
                    if (gPlayers[j].controller != 0 && gPlayers[j].team == gPlayers[i].team)
                    {
                        gPlayers[j].defeated = 0;
                    }
                }
                j += 1;
            } while (j <= 4);
        }
        i += 1;
    } while (i <= 4);
}

/*
 * Sets to 0 the second set of counters per unit type (types 1 to 24) of a player; what they
 * count is not shown here.
 */
void ClearPlayerUnitTypeCounters(s32 player)
{
    s32 unitType;

    unitType = 1;
    do
    {
        gPlayers[player].lostUnitCounts[unitType] = 0;
        unitType += 1;
    } while (unitType <= MAX_UNIT_TYPE);
}
