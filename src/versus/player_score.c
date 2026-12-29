/*
 * Player scores: the speed, power and technique scores of each player, their total and rank,
 * capture and speed score additions, the per-turn destroyed unit counter, and small score
 * helpers.
 */

#include "system.h"
#include "map.h"
#include "co.h"
#include "turn.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "lib.h"

#define MAX_SCORE 999

extern u8 gSecondCampaignTargetDays[];
extern u8 gArmyUnitTileBases;

double __floatsidf();
double __adddf3();
double __muldf3();
u32 __fixunsdfsi();

#define SELECTABLE_CO_END            0xFF
#define SCORE_MAX_PERCENT            100
#define SCORE_MAX_PERCENT_U          100U
#define SECOND_CAMPAIGN_MAP_BASE     0x82
#define LAST_UNIT_TYPE               0x18
#define TECHNIQUE_MARGIN_CAMPAIGN    20
#define TECHNIQUE_MARGIN_NORMAL      10
#define POWER_SCORE_SCALE            1000
#define SPEED_SCORE_BASE             500
#define SPEED_SCORE_MAX              9999
#define SPEED_SCORE_PENALTY          150
#define SPEED_SCORE_EARLY_MULTIPLIER 1.2
#define CAPTURE_SCORE_NORMAL         5
#define CAPTURE_SCORE_SPECIAL        10

/* Returns a CO number picked at random from the list of selectable COs. */
u8 GetRandomSelectableCo(void)
{
    u8 count = 0;
    u8 firstCo = gSelectableCos[0];
    u8 *cosList = gSelectableCos;

    if (firstCo != SELECTABLE_CO_END)
    {
        u8 *cursor = cosList;
        do
        {
            count++;
        } while (*(u8 *)((u32)count + (u32)cursor) != SELECTABLE_CO_END);
    }
    return *(u8 *)((u32)(GetRandomNumber() % count) + (u32)cosList);
}

/*
 * Gives each player of the map without a controller to the computer, with a random CO that no
 * other player has.
 */
void FillEmptyPlayersWithComputer(void)
{
    u8 playerCount;
    u8 player;
    u8 other;
    u8 co;

    playerCount = GetMapPlayerCount(gGameState.mapNumber);
    for (player = 1; player <= playerCount; player++)
    {
        if (gGameState.controllers[player] == CONTROLLER_NONE)
        {
            gGameState.controllers[player] = CONTROLLER_COMPUTER;
            while (1)
            {
                co = GetRandomSelectableCo();
                for (other = 1; other < playerCount + 1; other++)
                {
                    if (player != other && gGameState.controllers[other] != CONTROLLER_NONE
                        && gGameState.cos[other] == co)
                        break;
                }
                if (other == playerCount + 1)
                {
                    gGameState.cos[player] = co;
                    break;
                }
            }
        }
    }
}

/* Returns how many of the 4 players have a controller set. */
u8 CountControlledPlayers(void)
{
    u8 i;
    u8 count;

    count = 0;
    i = 1;
    do
    {
        if (gPlayerControllers[i] != 0)
        {
            count += 1;
        }
        i += 1;
    } while ((u32)i <= 4U);
    return count;
}

/*
 * Returns the score of player arg0: 5 times speed, plus 2 times power, plus 3 times technique,
 * limited to 999.
 */
u16 CalculateBattleScore(u8 player)
{
    u32 battleScore;

    battleScore = gPlayers[player].speedScore * 5 + gPlayers[player].powerScore * 2
                  + gPlayers[player].techniqueScore * 3;
    if (battleScore > MAX_SCORE)
    {
        battleScore = MAX_SCORE;
    }
    return battleScore;
}

/*
 * Returns the speed score of player: 100 up to the map's target day, falling to 0 at four
 * times that day; 0 if the player is not in the battle or was defeated.
 */
u8 CalculateSpeedScore(u8 player)
{
    struct MapInfo *mapInfo;
    u8 mapNumber;
    u16 targetDay;

    mapInfo = gMapInfos;
    mapNumber = gGameState.mapNumber;
    targetDay = mapInfo[mapNumber].targetDays;

    if (gGameState.gameMode == GAME_MODE_CAMPAIGN && gPlayerProgress[0x21] != 0)
    {
        u8 *targetDays;
        s32 index;

        targetDays = gSecondCampaignTargetDays;
        index = mapNumber - SECOND_CAMPAIGN_MAP_BASE;
        targetDay = targetDays[index];
    }

    if (IsPlayerInGame(player))
    {
        if ((u32)gCurrentDay <= (u32)targetDay)
        {
            return SCORE_MAX_PERCENT;
        }
        if ((s32)gCurrentDay < (s32)(targetDay * 4))
        {
            return (u8)(SCORE_MAX_PERCENT
                        - ((s32)((gCurrentDay - targetDay) * SCORE_MAX_PERCENT) / (s32)(targetDay * 3)));
        }
    }
    return 0;
}

/*
 * Returns the power score (0 to 100) of player: ten times the percentage of its best per-turn
 * count (probably units destroyed) over the units built by the other teams; always 100 on map
 * 0x81 and in the second campaign, 0 if the player is out.
 */
u8 CalculatePowerScore(u8 player)
{
    u32 sum;
    u16 i;
    u16 k;

    if ((IsPlayerInGame(player) << 0x18) == 0)
    {
        return 0;
    }
    if (gGameState.mapNumber == 0x81)
    {
        return SCORE_MAX_PERCENT;
    }
    if (gGameState.gameMode == GAME_MODE_CAMPAIGN && gPlayerProgress[0x21] != 0)
    {
        return SCORE_MAX_PERCENT;
    }

    sum = 0;
    i = 1;
    do
    {
        if (gPlayers[i].controller != 0 && gPlayers[player].team != gPlayers[i].team)
        {
            k = 1;
            do
            {
                sum += gPlayers[i].unitCounts[k];
                k++;
            } while ((u32)k <= LAST_UNIT_TYPE);
        }
        i++;
    } while ((u32)i <= 4U);

    if (sum == 0)
    {
        return 0;
    }

    sum = Div(gPlayers[player].maxUnitsDestroyedInTurn * POWER_SCORE_SCALE, sum);
    if (sum > SCORE_MAX_PERCENT_U)
    {
        sum = SCORE_MAX_PERCENT_U;
    }
    return (u8)sum;
}

/*
 * Returns the technique score (0 to 100) of player, from the share of its built units that
 * were lost, with a margin of 20% in the campaign and 10% elsewhere; always 100 in the second
 * campaign, 0 if the player is out.
 */
s32 CalculateTechniqueScore(u8 player)
{
    s32 units;
    s32 unitsLost;
    s32 margin;
    s32 ratio;
    u8 i;
    u8 *players;
    u8 *playerPtr;
    u8 *unk4FPtr;
    u8 *unitCountsPtr;

    if ((IsPlayerInGame(player) << 0x18) == 0)
        return 0;
    if (gGameState.gameMode == GAME_MODE_CAMPAIGN)
    {
        if (gPlayerProgress[0x21] != 0)
            return SCORE_MAX_PERCENT;
        margin = TECHNIQUE_MARGIN_CAMPAIGN;
    }
    else
    {
        margin = TECHNIQUE_MARGIN_NORMAL;
    }
    units = 0;
    unitsLost = 0;
    i = 1;
    players = (u8 *)gPlayers;
    playerPtr = (u8 *)(player * 0x68 + (s32)players);
    unk4FPtr = playerPtr + 0x4f;
    unitCountsPtr = playerPtr + 0x36;
    do
    {
        units += unitCountsPtr[i];
        unitsLost += unk4FPtr[i];
        i++;
    } while (i <= LAST_UNIT_TYPE);
    if (units == 0)
        return 0;
    if (units < unitsLost)
        return 0;
    ratio = unitsLost * SCORE_MAX_PERCENT / units;
    ratio -= SCORE_MAX_PERCENT;
    units = margin - ratio;
    if (units > SCORE_MAX_PERCENT - 1)
        return SCORE_MAX_PERCENT;
    if (units < 0)
        return 0;
    return (u8)units;
}

/*
 * Computes the speed, power and technique scores of the 4 players, adds the result to their total
 * score and sets their rank.
 */
void UpdatePlayerScores(void)
{
    u8 i;

    i = 1;
    do
    {
        gPlayers[i].speedScore = CalculateSpeedScore(i);
        gPlayers[i].powerScore = CalculatePowerScore(i);
        gPlayers[i].techniqueScore = CalculateTechniqueScore(i);
        gPlayers[i].totalScore += CalculateBattleScore(i);
        gPlayers[i].rank = GetRankFromScore((s16)gPlayers[i].totalScore);
        i++;
    } while (i <= 4);
}

/* Empty placeholder called when a capture or speed score is added; it ignores its arguments. */
void AddScoreStub(u8 player, u16 score)
{
}

/* Adds an amount to a counter of a player, limited to 999; nothing reads the counter. */
void AddToUnusedPlayerCounter(u8 player, u16 amount)
{
    s32 players;
    u8 *playerPtr;
    u16 *counter;
    u16 current;

    players = (s32)gPlayers;
    playerPtr = (u8 *)(0x68 * player + players);
    counter = (u16 *)(playerPtr + 0x34);
    current = *counter;
    if ((s32)(MAX_SCORE - current) < (s32)amount)
    {
        *counter = MAX_SCORE;
        return;
    }
    *counter = amount + current;
}

/*
 * Adds 1 to the per-turn counter of a player, probably enemy units destroyed this turn, and keeps
 * the best value reached in one turn.
 */
void CountUnitDestroyedThisTurn(u8 player)
{
    s32 playersBase;
    u32 destroyedThisTurn;
    u8 *playerData;

    playersBase = (s32)gPlayers;
    playerData = (u8 *)(0x68 * player + playersBase);
    destroyedThisTurn = *(u16 *)(playerData + 0x16) + 1;
    *(u16 *)(playerData + 0x16) = destroyedThisTurn;
    if ((u32)(u16)destroyedThisTurn > (u32)(*(u16 *)(playerData + 0x18)))
    {
        *(u16 *)(playerData + 0x18) = destroyedThisTurn;
    }
}

/*
 * Passes a score of 5 (isHeadquarters = 0) or 10 (otherwise) for a player to the empty score function
 * when a property is captured.
 */
void AddCaptureScore(u8 playerNumber, s32 isHeadquarters)
{
    u8 player;

    player = playerNumber;
    if ((u8)isHeadquarters == 0)
    {
        AddScoreStub(player, CAPTURE_SCORE_NORMAL);
        return;
    }
    AddScoreStub(player, CAPTURE_SCORE_SPECIAL);
}

/*
 * Computes a score for player from the current day and the target day of map mapNumber: 500
 * on the day, 20% more per day early (up to 9999), 150 less per day late; the score function
 * that receives it is empty.
 */
void AddSpeedScore(u8 player, u8 mapNumber)
{
    u32 score;
    s16 day;

    if (gCurrentDay < gMapInfos[mapNumber].targetDays)
    {
        score = SPEED_SCORE_BASE;
        for (day = 0; day < gMapInfos[mapNumber].targetDays - gCurrentDay; day++)
        {
            if (score > SPEED_SCORE_MAX)
            {
                score = SPEED_SCORE_MAX;
                break;
            }
            score = (double)score * SPEED_SCORE_EARLY_MULTIPLIER;
        }
    }
    if (gCurrentDay == gMapInfos[mapNumber].targetDays)
    {
        score = SPEED_SCORE_BASE;
    }
    if (gCurrentDay > gMapInfos[mapNumber].targetDays)
    {
        score = SPEED_SCORE_BASE;
        for (day = 0; day < gCurrentDay - gMapInfos[mapNumber].targetDays; day++)
        {
            if (score <= SPEED_SCORE_PENALTY - 1)
            {
                score = 0;
                break;
            }
            score -= SPEED_SCORE_PENALTY;
        }
    }
    AddScoreStub(player, (u16)score);
}

/*
 * Returns the address of the unit tiles of an army; used when drawing the unit icon of the map
 * information panel.
 */
s32 GetArmyUnitTileBase(s32 index)
{
    u8 *iconEntries = &gArmyUnitTileBases;
    return *((s32 *)(iconEntries + ((index << 0x10) >> 0xE)));
}
