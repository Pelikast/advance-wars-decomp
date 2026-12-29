/*
 * Player progress between battles: day counter, shop points, Field Training records and
 * War Room scores.
 */

#include "turn.h"
#include "menu.h"
#include "versus.h"

#define MAX_DAY              999
#define MAX_SPENDABLE_POINTS 999
#define MAX_TOTAL_POINTS     9999

#define WAR_ROOM_FIRST_MAP    0x60
#define WAR_ROOM_LAST_MAP     0x73
#define WAR_ROOM_RECORD_COUNT 5
#define WAR_ROOM_LAST_RECORD  (WAR_ROOM_RECORD_COUNT - 1)

#define FIELD_TRAINING_NO_RESULT 0xFF

/* The part of the player progress used here: points and the Field Training result of each map. */
struct PlayerProgress
{
    u8 filler00[0x10];
    s32 spendablePoints;
    s32 totalPoints;
    u8 filler18[0x138];
    u8 fieldTrainingBest[0x100]; /* indexed by map number */
};

#define PLAYER_PROGRESS ((struct PlayerProgress *)gPlayerProgress)

/* Offset of the Field Training results in the player progress, indexed by map number. */
#define FIELD_TRAINING_RESULTS_OFFSET 0x150

/* Empty function called when a unit finishes its move. */
void UnitMoveEndStub(void)
{
}

/* Adds 1 to the current day, up to a maximum of 999. */
void IncrementDay(void)
{
    if ((u32)gCurrentDay <= MAX_DAY - 1)
        gCurrentDay += 1;
}

/*
 * Adds points to both the points that can be spent in the shop (maximum 999) and the points
 * total (maximum 9999).
 */
void AddPoints(u32 points)
{
    if ((u32)(MAX_SPENDABLE_POINTS - PLAYER_PROGRESS->spendablePoints) < points)
        PLAYER_PROGRESS->spendablePoints = MAX_SPENDABLE_POINTS;
    else
        PLAYER_PROGRESS->spendablePoints += points;

    if ((u32)(MAX_TOTAL_POINTS - PLAYER_PROGRESS->totalPoints) < points)
        PLAYER_PROGRESS->totalPoints = MAX_TOTAL_POINTS;
    else
        PLAYER_PROGRESS->totalPoints += points;
}

/*
 * Takes points from the points that can be spent in the shop and returns what remains; returns 0
 * and changes nothing if there are not enough.
 */
u32 SpendPoints(u32 points)
{
    if (PLAYER_PROGRESS->spendablePoints >= points)
    {
        PLAYER_PROGRESS->spendablePoints -= points;
        return PLAYER_PROGRESS->spendablePoints;
    }
    return 0;
}

/* Returns the number of points that can be spent in the shop. */
s32 GetSpendablePoints(void)
{
    return PLAYER_PROGRESS->spendablePoints;
}

/*
 * Stores the bestResult for the current map in the player mapProgress data if there was none yet (0xFF)
 * or if it is higher than the stored one; the first argument is not used.
 */
void RecordBestFieldTrainingResult(s32 unused, s32 bestResult)
{
    u8 newBest = bestResult;
    u8 *base = gPlayerProgress;
    u8 *mapProgress = &base[gGameState.mapNumber];
    u8 storedBest = mapProgress[FIELD_TRAINING_RESULTS_OFFSET];

    if (storedBest == FIELD_TRAINING_NO_RESULT || (u32)storedBest < (u32)newBest)
        mapProgress[FIELD_TRAINING_RESULTS_OFFSET] = newBest;
}

/*
 * Inserts a score in the five best records of a War Room map after keeping a copy of the old list;
 * co is the CO, mapNumber the map, score the score and days the number of days taken.
 */
void RecordWarRoomScore(u8 co, u16 mapNumber, u16 score, u16 days)
{
    s8 i, j;

    gPreviousWarRoomRecords.places[0].score = 0;
    if ((u16)(mapNumber - WAR_ROOM_FIRST_MAP) <= WAR_ROOM_LAST_MAP - WAR_ROOM_FIRST_MAP)
    {
        for (i = 0; i <= WAR_ROOM_LAST_RECORD; i++)
        {
            if (gWarRoomRecords[mapNumber - WAR_ROOM_FIRST_MAP].places[i].score < score)
                break;
        }
        for (j = 0; j <= WAR_ROOM_LAST_RECORD; j++)
            gPreviousWarRoomRecords.places[j] = gWarRoomRecords[mapNumber - WAR_ROOM_FIRST_MAP].places[j];
        if (i != WAR_ROOM_RECORD_COUNT)
        {
            for (j = WAR_ROOM_LAST_RECORD - 1; j >= i; j--)
                gWarRoomRecords[mapNumber - WAR_ROOM_FIRST_MAP].places[j + 1] =
                    gWarRoomRecords[mapNumber - WAR_ROOM_FIRST_MAP].places[j];
            gWarRoomRecords[mapNumber - WAR_ROOM_FIRST_MAP].places[i].co = co;
            gWarRoomRecords[mapNumber - WAR_ROOM_FIRST_MAP].places[i].score = score;
            gWarRoomRecords[mapNumber - WAR_ROOM_FIRST_MAP].places[i].days = days;
        }
    }
}
