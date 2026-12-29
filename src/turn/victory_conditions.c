/*
 * Victory and defeat conditions of a battle: how a player loses (no units left, HQ taken,
 * surrendered or a key unit lost), the transfer of a defeated player's properties and the
 * destruction of its units, then the checks that end the match or a turn.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "fog.h"
#include "campaign.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"

/* Messages shown when the army of a player is defeated, by army number minus 1. */
extern s32 gArmyDefeatedMessages[];

/* Task script of the removal of a defeated player's properties and units. */
extern u8 gPlayerDefeatScript;

/* Size of one MapInfo entry. */
#define MAP_INFO_SIZE 0x3C

/* Size of one Player entry. */
#define PLAYER_RECORD_SIZE 0x68

/* Number of unit types, 1 to 24; Player.unitCounts has one entry per type, index 0 unused. */
#define UNIT_TYPE_COUNT 24

/* Active places in the unit table of one player, unit numbers 1 to 50. */
#define UNITS_PER_PLAYER 50

/* Bit masks of the defeat conditions in gGameState.defeatConditions. */
#define DEFEAT_CONDITION_NO_UNITS 0x01
#define DEFEAT_CONDITION_HQ_LOST  0x02

/* Reasons why a player is defeated. */
enum
{
    DEFEAT_REASON_NONE = 0,
    DEFEAT_REASON_NO_UNITS = 1,
    DEFEAT_REASON_HQ_LOST = 2,
    DEFEAT_REASON_SURRENDERED = 0x10,
    DEFEAT_REASON_KEY_UNIT_LOST = 0x20
};

/* Player.hqX bit 7 is set when the player has no HQ. */
#define HQ_X_MASK 0x7F

/* Last index of gBuildings (92 entries) and its end marker. */
#define BUILDING_LAST_INDEX 0x5B
#define BUILDING_END        0xFF

/* Player number 1 to 4 owning a unit number stored in the map (64 places per army). */
#define PLAYER_OF_UNIT(unitNumber) (((unitNumber) >> 6) + 1)

/* Reasons given to DeclareTeamVictory. */
enum
{
    VICTORY_REASON_PROPERTY_COUNT = 0x40
};

/*
 * Ends the match: in Field Training and Campaign starts the map opening event, if there is one,
 * then sets the turn state to 0xF (match over).
 */
void StartMatchEnd(void)
{
    u8 *state;
    u8 *mapInfos;
    int gameMode;
    int openingOffset;
    s32 *openingEvent;

    state = (u8 *)&gGameState;
    gameMode = state[1];
    if (gameMode <= GAME_MODE_CAMPAIGN)
    {
        if (gameMode >= GAME_MODE_FIELD_TRAINING)
        {
            mapInfos = (u8 *)gMapInfos;
            openingOffset = 0xC;
            openingEvent = *(s32 **)(((state[2]) * MAP_INFO_SIZE) + (mapInfos + openingOffset));
            if (openingEvent != NULL)
            {
                StartEvent(openingEvent);
            }
        }
    }
    gTurnState = 0xF;
}

/*
 * Shows a message for the defeated player's army, then gives its properties to the player who took
 * its HQ, or makes them neutral for other defeats; HQs become cities.
 */
void TransferDefeatedPlayerProperties(struct Task *task)
{
    u16 i;
    int hqOwner;
    u8 unit;

    StartCoDialogue(gArmyDefeatedMessages[gPlayers[task->work.playerDefeat.player].army - 1], 0, 0);

    if (task->work.playerDefeat.defeatReason == DEFEAT_REASON_HQ_LOST)
    {
        hqOwner = gMap->terrain[gMap->rowOffsets[gPlayers[task->work.playerDefeat.player].hqY]
                                + (gPlayers[task->work.playerDefeat.player].hqX & HQ_X_MASK)]
                  >> 5;
        gMap->terrain[gMap->rowOffsets[gPlayers[task->work.playerDefeat.player].hqY]
                      + (gPlayers[task->work.playerDefeat.player].hqX & HQ_X_MASK)] =
            TERRAIN_HQ | gPlayerOwnerBits[task->work.playerDefeat.player];
        SetPropertyTileOwner(gPlayers[task->work.playerDefeat.player].hqX & HQ_X_MASK,
                             gPlayers[task->work.playerDefeat.player].hqY,
                             gPlayerOwnerBits[task->work.playerDefeat.player]);
        BuildPropertyLists();
    }
    else
    {
        hqOwner = 0;
    }

    for (i = 0; i <= BUILDING_LAST_INDEX && gBuildings[i].terrain != BUILDING_END; i++)
    {
        if (TERRAIN_OWNER(gBuildings[i].terrain) == gPlayerOwnerBits[task->work.playerDefeat.player])
        {
            unit = gMap->units[gMap->rowOffsets[gBuildings[i].y] + gBuildings[i].x];
            if (unit != 0)
            {
                if (gPlayers[PLAYER_OF_UNIT(unit)].team == gPlayers[hqOwner].team)
                {
                    struct Unit *occupant = &gUnits[unit];

                    /* clear the capture progress of the unit on the property */
                    ((u8 *)occupant)[5] = ((u8 *)occupant)[5] & 7;
                }
            }
            if (TERRAIN_TYPE(gBuildings[i].terrain) == TERRAIN_HQ)
            {
                gMap->terrain[gMap->rowOffsets[gBuildings[i].y] + gBuildings[i].x] =
                    TERRAIN_CITY | gPlayerOwnerBits[hqOwner];
                ReplaceHqTileWithCity(gBuildings[i].x, gBuildings[i].y, 0);
                SetPropertyTileOwner(gBuildings[i].x, gBuildings[i].y, gPlayerOwnerBits[hqOwner]);
            }
            else
            {
                gMap->terrain[gMap->rowOffsets[gBuildings[i].y] + gBuildings[i].x] =
                    TERRAIN_TYPE(gBuildings[i].terrain) | gPlayerOwnerBits[hqOwner];
                SetPropertyTileOwner(gBuildings[i].x, gBuildings[i].y, gPlayerOwnerBits[hqOwner]);
            }
        }
    }

    RedrawMap();
    BuildPropertyLists();
    RecountPlayerProperties();
    task->work.playerDefeat.unitIndex = 1;
}

/*
 * Task update that destroys the remaining units of a defeated player one by one, waiting for each
 * destruction to finish; not needed when the player lost by having no units left.
 */
void DestroyDefeatedPlayerUnits(struct Task *task)
{
    u32 nextIndex;
    struct Unit *unit;
    struct Unit **unitTable;

    if (task->work.playerDefeat.defeatReason == DEFEAT_REASON_NO_UNITS)
    {
        ClearTaskUpdateFunction((u8)gCurrentTask);
    }
    if (FindTaskByScript(&gDefeatedUnitDestructionScript) == -1)
    {
        if (task->work.playerDefeat.unitIndex <= UNITS_PER_PLAYER)
        {
            unitTable = &gUnits;
            do
            {
                unit =
                    *unitTable
                    + (task->work.playerDefeat.unitIndex + gPlayerUnitBase[task->work.playerDefeat.player]);
                nextIndex = (u16)task->work.playerDefeat.unitIndex + 1;
                task->work.playerDefeat.unitIndex = nextIndex;
                if (unit->type != 0)
                {
                    DestroyDefeatedUnit(unit);
                    return;
                }
            } while ((s16)nextIndex <= UNITS_PER_PLAYER);
        }
        ClearTaskUpdateFunction((u8)gCurrentTask);
    }
}

/*
 * Starts the task that removes the properties and units of defeated player; defeatReason is why
 * the player lost.
 */
void StartPlayerDefeatSequence(u16 player, u16 defeatReason)
{
    struct Task *task;

    task = CreateTask(&gPlayerDefeatScript, 0);
    task->work.playerDefeat.player = player;
    task->work.playerDefeat.defeatReason = defeatReason;
}

/*
 * Marks playerNumber as defeated: stores the current day and the defeat reason.
 */
s32 SetPlayerDefeated(u16 playerNumber, u8 reason)
{
    s32 playersBase;
    struct Player *player;

    playersBase = (s32)gPlayers;
    player = (struct Player *)(PLAYER_RECORD_SIZE * playerNumber + playersBase);
    player->defeated = gCurrentDay;
    player->defeatReason = reason;
}

/*
 * Defeats player for reason: starts the defeat task, marks the player, and changes the turn state
 * if it was that player's turn; an HQ loss also pauses the turn.
 */
void DefeatPlayer(u16 player, s16 reason)
{
    u16 playerNumber;
    u16 defeatReason;

    playerNumber = player;
    defeatReason = reason;
    ((s32 (*)(u16))StartPlayerDefeatSequence)(playerNumber);
    SetPlayerDefeated(playerNumber, (s8)defeatReason);
    if (gActivePlayer == playerNumber)
    {
        gTurnState = 1;
        ReadyActiveArmyUnits();
    }
    if (defeatReason == DEFEAT_REASON_HQ_LOST)
    {
        PauseTurn();
    }
}

/*
 * Returns 1 if player is still in the game and is not the player recorded as having lost a key
 * unit, which is a defeat with reason 0x20.
 */
u8 HasPlayerKeptKeyUnits(u16 player)
{
    u16 playerNumber;

    playerNumber = player;
    if (IsPlayerInGame((u8)playerNumber) && gKeyUnitLossPlayer != playerNumber)
    {
        return 1;
    }
    return 0;
}

/*
 * Returns 0 if player arg0 is out of the game or has the flag at 0x2D set, very likely the mark of
 * a surrender (defeat reason 0x10); otherwise 1.
 */
u8 HasPlayerNotSurrendered(u16 player)
{
    if (!IsPlayerInGame(player))
        return 0;
    if (gPlayers[player].defeated == 0 && gPlayers[player].surrendered != 0)
        return 0;
    return 1;
}

/*
 * Returns 1 if player still owns its HQ, or if losing the HQ is not a defeat condition in this
 * game.
 */
u8 HasPlayerKeptHq(u16 player)
{
    u8 id;

    if ((gGameState.defeatConditions & DEFEAT_CONDITION_HQ_LOST) == 0)
        return 1;

    id = player;

    if (!IsPlayerInGame(id))
        return 0;

    /* Shift and comparison needed to match: tests only the low byte of the result. */
    if ((HasPlayerHq(id) << 0x18) == 0)
        return 0;

    if (gPlayerOwnerBits[player]
        == TERRAIN_OWNER(gMap->terrain[gMap->rowOffsets[gPlayers[player].hqY] + gPlayers[player].hqX]))
        return 1;

    return 0;
}

/*
 * Returns 0 if player is out, or has had units but none remain; always 1 if losing all units is
 * not a defeat condition in this game.
 */
u8 HasPlayerUnitsLeft(u16 player)
{
    s16 i;
    struct Unit *unit;

    if (gGameState.defeatConditions & DEFEAT_CONDITION_NO_UNITS)
    {
        if (!IsPlayerInGame(player))
            return 0;
        for (i = 1; i <= UNIT_TYPE_COUNT; i++)
        {
            if (gPlayers[player].unitCounts[i] != 0)
                break;
        }
        if (i != UNIT_TYPE_COUNT + 1)
        {
            for (i = 1; i <= UNITS_PER_PLAYER; i++)
            {
                unit = &gUnits[i + gPlayerUnitBase[player]];
                if (unit->type != 0)
                    break;
            }
            if (i == UNITS_PER_PLAYER + 1)
                return 0;
        }
    }
    return 1;
}

/*
 * Checks each player still in the game against the defeat conditions and starts the full defeat
 * sequence for those who have lost.
 */
void DefeatEliminatedPlayers(void)
{
    s16 player;

    player = 1;
    do
    {
        if (IsPlayerInGame(player))
        {
            if (HasPlayerKeptKeyUnits(player) == 0)
            {
                DefeatPlayer(player, DEFEAT_REASON_KEY_UNIT_LOST);
            }
            else if (HasPlayerNotSurrendered(player) == 0)
            {
                DefeatPlayer(player, DEFEAT_REASON_SURRENDERED);
            }
            else if (HasPlayerUnitsLeft(player) == 0)
            {
                DefeatPlayer(player, DEFEAT_REASON_NO_UNITS);
            }
            else if (HasPlayerKeptHq(player) == 0)
            {
                DefeatPlayer(player, DEFEAT_REASON_HQ_LOST);
            }
        }
        player++;
    } while (player <= 4);
}

/*
 * Checks each player still in the game against the defeat conditions and only marks those who have
 * lost, without the defeat sequence; used when the match is over.
 */
void MarkEliminatedPlayers(void)
{
    s16 player;

    player = 1;
    do
    {
        if (IsPlayerInGame(player))
        {
            if (HasPlayerKeptKeyUnits(player) == 0)
            {
                SetPlayerDefeated(player, DEFEAT_REASON_KEY_UNIT_LOST);
            }
            else if (HasPlayerNotSurrendered(player) == 0)
            {
                SetPlayerDefeated(player, DEFEAT_REASON_SURRENDERED);
            }
            else if (HasPlayerUnitsLeft(player) == 0)
            {
                SetPlayerDefeated(player, DEFEAT_REASON_NO_UNITS);
            }
            else if (HasPlayerKeptHq(player) == 0)
            {
                SetPlayerDefeated(player, DEFEAT_REASON_HQ_LOST);
            }
        }
        player++;
    } while (player <= 4);
}

/*
 * If a property count goal is set, looks for a player who has reached it and declares that
 * player's team the winner; returns 1 if there is one.
 */
s32 CheckPropertyCountVictory(void)
{
    u8 goal;
    u8 player;

    goal = gGameState.captureLimit;
    if (goal == 0)
        return 0;
    for (player = 1; player <= 4; player++)
    {
        if (gPlayers[player].propertyCount >= goal)
        {
            DeclareTeamVictory(player, VICTORY_REASON_PROPERTY_COUNT);
            return 1;
        }
    }
    return 0;
}

/* Returns 1 if a player who has not lost has no opponent left on another team. */
u8 IsOnlyOneTeamLeft(void)
{
    u8 isAlive[5];
    s16 i;
    s16 j;
    u16 enemyCount;

    i = 1;
    do
    {
        isAlive[i] = 0;
        if (IsPlayerInGame(i) && HasPlayerKeptKeyUnits(i) && HasPlayerNotSurrendered(i)
            && HasPlayerUnitsLeft(i) && HasPlayerKeptHq(i))
        {
            isAlive[i] = 1;
        }
        i++;
    } while (i <= 4);

    i = 1;
    do
    {
        if (isAlive[i] != 0)
        {
            enemyCount = 0;
            j = 1;
            do
            {
                if (i != j && isAlive[j] != 0 && gPlayers[i].team != gPlayers[j].team)
                    enemyCount++;
                j++;
            } while (j <= 4);
            if (enemyCount == 0)
                return 1;
        }
        i++;
    } while (i <= 4);
    return 0;
}

/*
 * Saves the turn state and sets it to 0xD, a waiting state used while an event or animation plays;
 * does nothing if it is already set.
 */
void PauseTurn(void)
{
    u16 state = gTurnState;

    if (state != 0xD)
    {
        gSavedTurnState = state;
        gTurnState = 0xD;
    }
}

/*
 * Ends the match if only one team is left or a player has reached the property goal; otherwise
 * removes the players who have just lost.
 */
void CheckVictoryConditions(void)
{
    if (IsOnlyOneTeamLeft())
    {
        MarkEliminatedPlayers();
        ClearDefeatOfSurvivingTeams();
        StartMatchEnd();
        return;
    }
    /* Shift needed to match: tests only the low byte of the result. */
    if ((CheckPropertyCountVictory() << 0x18) != 0)
    {
        ClearDefeatOfSurvivingTeams();
        return;
    }
    DefeatEliminatedPlayers();
}

/*
 * Returns why player has lost under the rules in use: 1 no units left, 2 HQ lost, or 0 if not
 * beaten.
 */
s32 GetPlayerDefeatReason(u16 player)
{
    s16 i;
    struct Unit **unitTable;
    struct Unit *unit;

    if (gGameState.defeatConditions & DEFEAT_CONDITION_NO_UNITS)
    {
        for (i = 1; i <= UNIT_TYPE_COUNT; i++)
        {
            if (gPlayers[(s16)player].unitCounts[i] != 0)
                break;
        }

        if (i != UNIT_TYPE_COUNT + 1)
        {
            for (i = 1; i <= UNITS_PER_PLAYER; i++)
            {
                unitTable = &gUnits;
                unit = &(*unitTable)[i + gPlayerUnitBase[(s16)player]];
                if (unit->type != 0)
                    break;
            }

            if (i == UNITS_PER_PLAYER + 1)
                return DEFEAT_REASON_NO_UNITS;
        }
    }

    if (gGameState.defeatConditions & DEFEAT_CONDITION_HQ_LOST)
    {
        /* Shift needed to match: tests only the low byte of the result. */
        if ((HasPlayerHq((u8)player) << 0x18) == 0)
            return DEFEAT_REASON_HQ_LOST;

        if (gPlayerOwnerBits[(s16)player]
            != TERRAIN_OWNER(
                gMap->terrain[gMap->rowOffsets[gPlayers[(s16)player].hqY] + gPlayers[(s16)player].hqX]))
            return DEFEAT_REASON_HQ_LOST;
    }

    if (gGameState.defeatConditions & 8)
    {
        for (i = 1; i <= UNIT_TYPE_COUNT; i++)
        {
            if (gPlayers[(s16)player].lostUnitCounts[i] != 0)
                return 8;
        }
    }

    return 0;
}
