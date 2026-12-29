/*
 * AI property groups: for each player, groups the properties that a unit type can reach from one
 * another, such as the properties of one island, measured from the player's HQ.
 */

#include "unit.h"
#include "turn.h"
#include "editor.h"
#include "ai.h"

#define PROPERTY_GROUP_SETS     3
#define PROPERTY_GROUPS_PER_SET 32
#define MAX_GROUP_ENTRY_INDEX   0x7A /* room is left for the end markers */
#define MAX_GROUP_INDEX         0x1E /* groupStarts[31] is the set end marker */

#define GROUP_END         0xFE
#define SET_END           0xFF
#define PROPERTY_LIST_END 0xFF
#define GROUPED_CELL      0xFF

#define TARGET_LIST_END (-1)
#define TARGET_UNUSED   0x7FFF

/* One property in the list sorted by distance from the HQ. */
struct HqPropertyDistance
{
    u8 x;
    u8 y;
    s16 distance; /* Manhattan distance to the HQ; 0x7FFF when used, -1 ends the list */
};

#define PROPERTY_GROUP_MOVE_POINTS 0x78 /* movement points given to a unit type when finding its properties */

/*
 * If the map has ports, builds the property groups of every player still in the battle who has an
 * HQ, then restores the active player.
 */
void BuildAllPropertyGroups(void)
{
    u16 savedActivePlayer;
    u32 player;

    savedActivePlayer = gActivePlayer;
    if (2 & gMapPropertyKinds)
    {
        player = 1;
        do
        {
            gMovementPlayer = (gActivePlayer = player);
            if (IsPlayerInGame((u8)player) && ((s32 (*)(s32))HasPlayerHq)(player))
            {
                BuildPlayerPropertyGroups();
            }
            player += 1;
        } while ((s32)player <= 4);
        gMovementPlayer = (gActivePlayer = savedActivePlayer);
    }
}

/*
 * Clears, then builds, the active player's three sets of property groups, for movement as unit
 * types 1, 6 and 5.
 */
void BuildPlayerPropertyGroups(void)
{
    ClearPropertyGroupStarts();
    BuildPropertyGroupsForUnitType(0, UNIT_INFANTRY);
    BuildPropertyGroupsForUnitType(1, UNIT_RECON);
    BuildPropertyGroupsForUnitType(2, UNIT_TANK);
}

/* Sets to 0 the group start indexes (3 sets of 32) of the active player's property groups. */
void ClearPropertyGroupStarts(void)
{
    s32 i;
    s32 j;

    for (i = 0; i < PROPERTY_GROUP_SETS; i++)
    {
        for (j = 0; j < PROPERTY_GROUPS_PER_SET; j++)
        {
            gPropertyGroups[gActivePlayer].groupStarts[i][j] = 0;
        }
    }
}

/*
 * Fills set groupSet with groups of properties that unitType can reach from one another, such as
 * those on one island, starting near the HQ; 0xFE ends a group and 0xFF ends the set.
 */
void BuildPropertyGroupsForUnitType(s32 groupSet, s32 unitType)
{
    s32 propertyX, propertyY;
    s32 i = 0;
    s32 entryIndex;
    s32 y, x;

    FillMapLayer_AiUtil((s32)gMap->threatMasks, 0);
    SetRangeMapBuffer((s32)gMap->rangeMap);
    ListPropertyDistancesFromHq();

    while (TakeNearestUngroupedProperty(&propertyX, &propertyY))
    {
        ((void (*)(s32, s32, s32, s32, s32))gMovementRangeFunction)(propertyX, propertyY, unitType,
                                                                    PROPERTY_GROUP_MOVE_POINTS, 0);
        entryIndex = gPropertyGroups[gActivePlayer].groupStarts[groupSet][i];
        for (y = 0; y < gMap->height; y++)
        {
            for (x = 0; x < gMap->width; x++)
            {
                if (gRangeMap[y][x] < 0)
                    continue;
                if (gIsPropertyTerrain[TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x])] == 0)
                    continue;
                if (gMap->threatMasks[gMap->rowOffsets[y] + x] != 0)
                    continue;
                gPropertyGroups[gActivePlayer].entries[groupSet][entryIndex].x = x;
                gPropertyGroups[gActivePlayer].entries[groupSet][entryIndex].y = y;
                gPropertyGroups[gActivePlayer].entries[groupSet][entryIndex].mapCell =
                    &gMap->propertyNumbers[gMap->rowOffsets[y] + x];
                gMap->threatMasks[gMap->rowOffsets[y] + x] = GROUPED_CELL;
                entryIndex++;
                if (entryIndex > MAX_GROUP_ENTRY_INDEX)
                    goto done;
            }
        }
done:
        gPropertyGroups[gActivePlayer].entries[groupSet][entryIndex].x = GROUP_END;
        i++;
        if (i > MAX_GROUP_INDEX)
            break;
        gPropertyGroups[gActivePlayer].groupStarts[groupSet][i] = entryIndex + 1;
    }

    gPropertyGroups[gActivePlayer].entries[groupSet][entryIndex].x |= SET_END;
    gPropertyGroups[gActivePlayer].groupStarts[groupSet][i] |= SET_END;
}

/*
 * Lists every property except reefs with its distance in cells from the active player's HQ;
 * -1 marks the end.
 */
void ListPropertyDistancesFromHq(void)
{
    s32 hqX, hqY;
    struct HqPropertyDistance *target;
    s32 propertyIndex, distanceX, distanceY;

    hqX = gPlayers[gActivePlayer].hqX;
    hqY = gPlayers[gActivePlayer].hqY;
    target = (struct HqPropertyDistance *)gAiTargetList;
    for (propertyIndex = 0; gProperties[propertyIndex].terrain != PROPERTY_LIST_END; propertyIndex++)
    {
        if (gProperties[propertyIndex].terrain != TERRAIN_REEF)
        {
            target->x = gProperties[propertyIndex].x;
            target->y = gProperties[propertyIndex].y;
            distanceX = target->x - (u8)hqX;
            if (distanceX < 0)
                distanceX = -distanceX;
            distanceY = target->y - (u8)hqY;
            if (distanceY < 0)
                distanceY = -distanceY;
            target->distance = distanceX + distanceY;
            target++;
        }
    }
    target->distance = TARGET_LIST_END;
}

/*
 * Finds the listed property nearest to the HQ that is not yet in a group, marks it used and gives
 * its x and y; returns 0 when none is left.
 */
u8 TakeNearestUngroupedProperty(u32 *outX, u32 *outY)
{
    struct HqPropertyDistance *current;
    struct HqPropertyDistance *best;
    s16 nearestDistance;
    int cellIndex;

    nearestDistance = TARGET_UNUSED;
    current = (struct HqPropertyDistance *)gAiTargetList;
    if (current->distance != TARGET_LIST_END)
    {
        do
        {
            cellIndex = gMap->rowOffsets[current->y] + current->x;
            if (gMap->threatMasks[cellIndex] != 0)
            {
                current->distance = TARGET_UNUSED;
            }
            else if (current->distance < nearestDistance)
            {
                nearestDistance = current->distance;
                best = current;
            }
            current++;
        } while (current->distance != TARGET_LIST_END);
    }
    if (nearestDistance == TARGET_UNUSED)
        return 0;
    best->distance = TARGET_UNUSED;
    *outX = best->x;
    *outY = best->y;
    return 1;
}
