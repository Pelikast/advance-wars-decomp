/*
 * Movement range: the breadth-first search that fills the range map with the cost of reaching
 * each cell for one unit type, using the movement costs given by the CO, CO Power and weather,
 * with the helpers around it.
 */

#include "system.h"
#include "unit.h"
#include "turn.h"
#include "campaign.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"

#define TERRAIN_COST_COUNT    20
#define MAX_MOVEMENT_CELLS    0x15C
#define RANGE_MAP_UNREACHABLE 0xFF
#define RANGE_MAP_ATTACK_FLAG 0x40

/* Work area of the movement range calculation. */
struct MovementRangeWork
{
    u8 movementCosts[TERRAIN_COST_COUNT]; /* terrain movement costs of the unit type */
    u8 filler14[4];
    u16 maxMovement;  /* maximum cost allowed */
    s16 blockEnemies; /* nonzero = enemy units block the way */
    u8 playerBits[4]; /* 1, 2, 4, 8 for players 1 to 4 */
    u8 width;
    u8 height;
    u8 enemyMask; /* bit of every enemy player */
    u8 filler23;
    u8 nextCells[0x578];    /* first list buffer, 4 bytes per cell */
    u8 currentCells[0x578]; /* second list buffer */
};

extern struct MovementRangeWork *gMovementWork;
extern u8 *gMovementNextCell;
extern u8 *gMovementCurrentCell;
extern s32 gMovementNextCellCount;
extern u8 gMovementListToggle;

#define LONG_MOVEMENT_COST  120   /* movement points given to CalculateUnitLongMovementRange */
#define PATH_BUFFER_SIZE    20    /* longest path ReverseMovementPath can hold */
#define PATH_END            4     /* last entry of a movement path */
#define RANGE_COST_INIT     0x100 /* above every reachable cost */
#define RANDOM_CHOICE_SHIFT 14    /* bit of the random number used to choose between two ways */

#define MAP_INFO_DATA_OFFSET 4    /* where the data pointer of struct MapInfo sits */
#define MAP_INFO_SIZE        0x3C /* size of one entry of the map table */
#define MAX_BUILT_IN_MAP     0xAF /* last built-in map number */
#define MAP_NUMBER_NONE      0xB0 /* returned when no map matches */

/* Sets the movement range function pointer to CalculateMovementRange. */
void InitMovementRangeFunction(void)
{
    gMovementRangeFunction = (s32 (*)(u8, u8, u8, s32, s32))CalculateMovementRange;
}

/*
 * Fills the range map with the cost to reach each cell from (x, y) for unit type unitType with
 * at most movementPoints; if blockEnemies is nonzero, enemy units block the way.
 */
void CalculateMovementRange(s32 x, s32 y, s32 unitType, s32 movementPoints, s32 blockEnemies)
{
    gMovementNextCellCount = 0;
    gMovementListToggle = 0;

    gMovementNextCell = gMovementWork->nextCells;
    gMovementCurrentCell = gMovementWork->currentCells;

    gMovementWork->maxMovement = movementPoints;
    gMovementWork->blockEnemies = blockEnemies;
    gMovementWork->playerBits[0] = 1;
    gMovementWork->playerBits[1] = 2;
    gMovementWork->playerBits[2] = 4;
    gMovementWork->playerBits[3] = 8;
    gMovementWork->enemyMask = gPlayers[gMovementPlayer].enemyMask;

    FillRangeMap(RANGE_MAP_UNREACHABLE);
    LoadMovementCosts(unitType);

    gMovementNextCell[0] = x;
    gMovementNextCell[1] = y;
    gMovementNextCell[2] = 1;
    gMovementNextCell[3] = 0;

    gRangeMap[y][x] = 0;

    gMovementNextCell += 4;
    gMovementNextCell[2] = 0;

    while (1)
    {
        if (gMovementListToggle == 0)
        {
            gMovementNextCell = gMovementWork->currentCells;
            gMovementCurrentCell = gMovementWork->nextCells;
            gMovementListToggle = 1;
            gMovementNextCellCount = 0;
        }
        else
        {
            gMovementNextCell = gMovementWork->nextCells;
            gMovementCurrentCell = gMovementWork->currentCells;
            gMovementListToggle = 0;
            gMovementNextCellCount = 0;
        }

        if (gMovementCurrentCell[2] == 0)
            return;

        while (gMovementCurrentCell[2] != 0)
        {
            switch (gMovementCurrentCell[2] - 1)
            {
            case 0:
                ExpandMovementRangeToCell(2, 0, 0xFF);
                ExpandMovementRangeToCell(3, 0, 1);
                ExpandMovementRangeToCell(4, 0xFF, 0);
                ExpandMovementRangeToCell(5, 1, 0);
                break;
            case 1:
                ExpandMovementRangeToCell(2, 0, 0xFF);
                ExpandMovementRangeToCell(4, 0xFF, 0);
                ExpandMovementRangeToCell(5, 1, 0);
                break;
            case 2:
                ExpandMovementRangeToCell(3, 0, 1);
                ExpandMovementRangeToCell(4, 0xFF, 0);
                ExpandMovementRangeToCell(5, 1, 0);
                break;
            case 3:
                ExpandMovementRangeToCell(2, 0, 0xFF);
                ExpandMovementRangeToCell(3, 0, 1);
                ExpandMovementRangeToCell(4, 0xFF, 0);
                break;
            case 4:
                ExpandMovementRangeToCell(2, 0, 0xFF);
                ExpandMovementRangeToCell(3, 0, 1);
                ExpandMovementRangeToCell(5, 1, 0);
                break;
            }

            gMovementNextCell[2] = 0;
            gMovementCurrentCell += 4;
        }
    }
}

/*
 * Tries to step from the current cell by (x, y) to a neighbour with the given id; if the new cell
 * is reachable at a lower cost, writes the cost in the range map and adds the cell to the next
 * list.
 */
void ExpandMovementRangeToCell(u8 id, u8 x, u8 y)
{
    u8 *cell;
    struct MapData *map;
    struct MovementRangeWork *work;
    s8 unit;
    u16 score;
    u32 idx;

    cell = gMovementCurrentCell;
    x += cell[0];
    y += cell[1];
    work = gMovementWork;
    map = gMap;
    idx = map->rowOffsets[y] + x;
    score = (u16)(work->movementCosts[TERRAIN_TYPE(map->terrain[idx])] + gRangeMap[cell[1]][cell[0]]);

    if ((s16)score >= (u8)gRangeMap[y][x])
        return;

    if (work->blockEnemies != 0)
    {
        unit = map->units[idx];
        if (unit != 0)
        {
            if ((work->enemyMask & work->playerBits[(u8)unit >> 6]) != 0)
                return;
        }
    }

    if ((s16)score > (s16)gMovementWork->maxMovement)
        return;
    if (x >= gMovementWork->width)
        return;
    if (y >= gMovementWork->height)
        return;
    if (gMovementNextCellCount > MAX_MOVEMENT_CELLS)
        return;

    gMovementNextCellCount++;
    gMovementNextCell[0] = x;
    gMovementNextCell[1] = y;
    gMovementNextCell[2] = id;
    gMovementNextCell[3] = (u8)score;
    gMovementNextCell += 4;
    gRangeMap[y][x] = (u8)score;
}

/* Sets every cell of the range map to rangeValue (RANGE_MAP_UNREACHABLE = out of range). */
void FillRangeMap(u8 rangeValue)
{
    s32 y;
    s32 x;

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            gRangeMap[y][x] = rangeValue;
        }
    }
}

/*
 * Copies the 20 terrain movement costs of unit type unitType into the movement work area, according
 * to the player's CO, CO Power state and the weather.
 */
void LoadMovementCosts(s32 unitType)
{
    s32 i;
    s32 costOffset;
    u8 *src;

    for (i = 0; i < TERRAIN_COST_COUNT; i++)
    {
        gMovementWork->movementCosts[i] =
            (src = CO_EFFECTS(gMovementPlayer).movementCosts[gGameState.weather])
                [i + (costOffset = gUnitStats[unitType].movementType * TERRAIN_COST_COUNT)];
    }
}

/*
 * Makes the range map row pointers point into the map layer at cellOffset and stores the map width
 * and height in the movement work area.
 */
void SetRangeMapBuffer(s32 cellOffset)
{
    s32 i;
    struct MapData *map;

    i = 0;
    if (i < gMap->height)
    {
        do
        {
            map = gMap;
            gRangeMap[i] = (s8 *)(map->rowOffsets[i] + cellOffset);
            i++;
        } while (i < map->height);
    }
    gMovementWork->width = gMap->width;
    gMovementWork->height = gMap->height;
}

/*
 * Goes through all map cells without doing anything; probably what is left of removed code, and no
 * caller was found.
 */
void ScanMapWithoutEffect(void)
{
    int y;
    int x;

    for (y = 0; y < gMap->height; y++)
    {
        x = 0;
        while (x < gMap->width)
        {
            x++;
        }
    }
}

/*
 * Writes rangeValue in every range map cell within radius cells of (centerX, centerY).
 */
void FillRangeDiamond(u16 centerX, u16 centerY, u16 radius, u8 rangeValue)
{
    s32 y;
    s32 rowHalfWidth;
    s32 left;
    s32 span;
    s32 right;
    s32 i;

    rowHalfWidth = radius;
    for (y = centerY; y <= centerY + radius && y <= gMap->height; y++)
    {
        left = centerX - rowHalfWidth;
        span = rowHalfWidth * 2 + 1;
        if (left < 0)
        {
            span += left;
            left = 0;
        }
        right = left + span;
        if (right > gMap->width)
            right = gMap->width;
        rowHalfWidth--;
        if (left < right)
        {
            for (i = left; i < right; i++)
                gRangeMap[y][i] = rangeValue;
        }
    }

    rowHalfWidth = radius - 1;
    for (y = centerY - 1; y >= centerY - radius && y >= 0; y--)
    {
        left = centerX - rowHalfWidth;
        span = rowHalfWidth * 2 + 1;
        if (left < 0)
        {
            span += left;
            left = 0;
        }
        right = left + span;
        if (right > gMap->width)
            right = gMap->width;
        rowHalfWidth--;
        if (left < right)
        {
            for (i = left; i < right; i++)
                gRangeMap[y][i] = rangeValue;
        }
    }
}

/*
 * Writes rangeValue in every out-of-range cell next to a cell of the range map that is in range,
 * which widens the range by one cell.
 */
void ExtendRangeByOneCell(u8 rangeValue)
{
    s32 y;
    s32 x;

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] >= 0 && gRangeMap[y][x] != rangeValue)
            {
                if (gRangeMap[y][x - 1] < 0 && x != 0)
                {
                    gRangeMap[y][x - 1] = rangeValue;
                }
                if (gRangeMap[y][x + 1] < 0 && x != gMap->width - 1)
                {
                    gRangeMap[y][x + 1] = rangeValue;
                }
                if (gRangeMap[y - 1][x] < 0 && y != 0)
                {
                    gRangeMap[y - 1][x] = rangeValue;
                }
                if (gRangeMap[y + 1][x] < 0 && y != gMap->height - 1)
                {
                    gRangeMap[y + 1][x] = rangeValue;
                }
            }
        }
    }
}

/*
 * Turns a movement range into a direct attack range: marks with RANGE_MAP_ATTACK_FLAG the
 * neighbours of every reachable cell that is free or is the starting cell, and sets all other cells
 * to -1.
 */
void MarkDirectAttackRange(void)
{
    u8 row;
    u8 col;
    s8 rangeValue;

    for (row = 0; row < gMap->height; row++)
    {
        for (col = 0; col < gMap->width; col++)
        {
            rangeValue = gRangeMap[row][col];
            if (rangeValue >= 0 && rangeValue != RANGE_MAP_ATTACK_FLAG)
            {
                if (rangeValue == 0 || gMap->units[gMap->rowOffsets[row] + col] == 0)
                {
                    if (col != 0)
                    {
                        if (gRangeMap[row][col - 1] != RANGE_MAP_ATTACK_FLAG)
                        {
                            gRangeMap[row][col - 1]++;
                            gRangeMap[row][col - 1] |= RANGE_MAP_ATTACK_FLAG;
                        }
                    }
                    if (col != gMap->width - 1)
                    {
                        if (gRangeMap[row][col + 1] != RANGE_MAP_ATTACK_FLAG)
                        {
                            gRangeMap[row][col + 1]++;
                            gRangeMap[row][col + 1] |= RANGE_MAP_ATTACK_FLAG;
                        }
                    }
                    if (row != 0)
                    {
                        if (gRangeMap[row - 1][col] != RANGE_MAP_ATTACK_FLAG)
                        {
                            gRangeMap[row - 1][col]++;
                            gRangeMap[row - 1][col] |= RANGE_MAP_ATTACK_FLAG;
                        }
                    }
                    if (row != gMap->height - 1)
                    {
                        if (gRangeMap[row + 1][col] != RANGE_MAP_ATTACK_FLAG)
                        {
                            gRangeMap[row + 1][col]++;
                            gRangeMap[row + 1][col] |= RANGE_MAP_ATTACK_FLAG;
                        }
                    }
                }
            }
        }
    }

    for (row = 0; row < gMap->height; row++)
    {
        for (col = 0; col < gMap->width; col++)
        {
            if ((gRangeMap[row][col] & RANGE_MAP_ATTACK_FLAG) == 0)
                gRangeMap[row][col] = -1;
        }
    }
}

/*
 * Sets to 0 all cells of the last map layer, whose use is not visible here; no caller found.
 */
void ClearLastMapLayer(void)
{
    s16 i;
    s16 j;

    for (i = 0; i < gMap->height; i++)
    {
        for (j = 0; j < gMap->width; j++)
        {
            gMap->unk417A[gMap->rowOffsets[i] + j] = 0;
        }
    }
}

/* Same as ExtendRangeByOneCell with the written value fixed to 1; no caller found. */
void ExtendRangeByOneCellWithOne(void)
{
    s32 y;
    s32 x;

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            if (gRangeMap[y][x] >= 0 && gRangeMap[y][x] != 1)
            {
                if (gRangeMap[y][x - 1] < 0 && x != 0)
                {
                    gRangeMap[y][x - 1] = 1;
                }
                if (gRangeMap[y][x + 1] < 0 && x != gMap->width - 1)
                {
                    gRangeMap[y][x + 1] = 1;
                }
                if (gRangeMap[y - 1][x] < 0 && y != 0)
                {
                    gRangeMap[y - 1][x] = 1;
                }
                if (gRangeMap[y + 1][x] < 0 && y != gMap->height - 1)
                {
                    gRangeMap[y + 1][x] = 1;
                }
            }
        }
    }
}

/*
 * Writes rangeValue in every range map cell within radius cells of (centerX, centerY); used to
 * mark the attack range shown to the player.
 */
void FillAttackRangeDiamond(s16 centerX, s16 centerY, s16 radius, s16 rangeValue)
{
    s16 i, j, rowDistance;

    rowDistance = -radius;
    for (i = centerY - radius; i <= centerY + radius; i++, rowDistance++)
    {
        if (i >= 0 && i < gMap->height)
        {
            for (j = centerX - radius + abs(rowDistance); j <= centerX + radius - abs(rowDistance); j++)
            {
                if (j >= 0 && j < gMap->width)
                    gRangeMap[i][j] = rangeValue;
            }
        }
    }
}

/*
 * Marks with 1 the cells that the unit can fire at from (x, y), including the CO range bonus, and
 * with -1 those closer than its minimum range.
 */
void MarkUnitAttackRange(s16 x, s16 y, struct Unit *unit)
{
    s32 centerX = x;
    s32 centerY = y;
    struct UnitStats *statsBase;
    struct UnitStats *stats;
    struct UnitStats *statsBase2;
    struct UnitStats *stats2;
    s32 unitType;
    s32 unitType2;
    u8 maxRangeByte;
    s32 maxRange1;
    s32 range;
    s32 maxRange2;
    s32 range2;

    statsBase = gUnitStats;
    unitType = unit->type;
    stats = &statsBase[unitType];
    if (stats->maxRange > 1)
    {
        maxRangeByte = *(vu8 *)&stats->maxRange;
        maxRange1 = maxRangeByte;
        range = maxRange1 + CO_EFFECTS(((unit - gUnits) >> 6) + 1).unitModifiers[unit->type]->range;
    }
    else
    {
        range = stats->maxRange;
    }
    ((void (*)(s32, s32, s32, s32))FillAttackRangeDiamond)(centerX, centerY, range, 1);

    statsBase2 = gUnitStats;
    unitType2 = unit->type;
    stats2 = &statsBase2[unitType2];
    if (stats2->maxRange > 1)
    {
        maxRange2 = stats2->maxRange;
        range2 = maxRange2 + CO_EFFECTS(((unit - gUnits) >> 6) + 1).unitModifiers[unit->type]->range;
    }
    else
    {
        range2 = stats2->maxRange;
    }
    if (range2 != 1)
        ((void (*)(s32, s32, s32, s32))FillAttackRangeDiamond)(x, y, gUnitStats[unit->type].minRange - 1, -1);
}

/*
 * Calculates a movement range as player, then goes back to the active player; the other arguments
 * are x, y, unit type, movement points and whether enemy units block.
 */
void CalculateMovementRangeForPlayer(u16 player, s32 x, s32 y, s32 unitType, s32 movementPoints,
                                     s32 blockEnemies)
{
    gMovementPlayer = player;
    ((s32 (*)(s32, s32, s32, s32, s32))gMovementRangeFunction)(x, y, unitType, movementPoints, blockEnemies);
    gMovementPlayer = gActivePlayer;
}

/*
 * Calculates the movement range of a unit from its position, with its movement points plus the CO
 * bonus, limited by its fuel; enemy units block the way.
 */
void CalculateUnitMovementRange(struct Unit *unit)
{
    s16 movement;

    if (unit->fuel < gUnitStats[unit->type].movementPoints
                         + CO_EFFECTS(((unit - gUnits) >> 6) + 1).unitModifiers[unit->type]->movement)
        movement = unit->fuel;
    else
        movement = gUnitStats[unit->type].movementPoints
                   + CO_EFFECTS(((unit - gUnits) >> 6) + 1).unitModifiers[unit->type]->movement;
    gMovementRangeFunction(unit->x, unit->y, unit->type, movement, 1);
}

/*
 * Calculates the movement costs for a unit with LONG_MOVEMENT_COST movement points, not blocked by
 * enemy units; no caller found.
 */
void CalculateUnitLongMovementRange(struct Unit *unit)
{
    gMovementRangeFunction(unit->x, unit->y, unit->type, LONG_MOVEMENT_COST, 0);
}

/*
 * Writes 0 in the range map cells that the unit can fire at from (x, y), including the CO range
 * bonus, and RANGE_MAP_UNREACHABLE in those closer than its minimum range.
 */
void CalculateUnitAttackRange(s32 x, s32 y, struct Unit *unit)
{
    FillRangeDiamond(x, y,
                     gUnitStats[unit->type].maxRange > 1
                         ? gUnitStats[unit->type].maxRange
                               + CO_EFFECTS(((unit - gUnits) >> 6) + 1).unitModifiers[unit->type]->range
                         : gUnitStats[unit->type].maxRange,
                     0);
    FillRangeDiamond(x, y, gUnitStats[unit->type].minRange - 1, RANGE_MAP_UNREACHABLE);
}

/*
 * Writes 0 (in range) in the four range map cells next to (x, y); used to look for units to
 * supply.
 */
void MarkAdjacentCells(s32 x, s32 y)
{
    if (x > 0)
    {
        gRangeMap[y][x - 1] = 0;
    }
    if (x <= gMap->width)
    {
        gRangeMap[y][x + 1] = 0;
    }
    if (y > 0)
    {
        gRangeMap[y - 1][x] = 0;
    }
    if (y <= gMap->height)
    {
        gRangeMap[y + 1][x] = 0;
    }
}

/*
 * Follows the lowest costs of the range map from destination (x, y) back to the start, choosing at
 * random between equal ways, and writes the path steps in out in order from the start, ended by
 * PATH_END.
 */
void BuildMovementPath(s32 x, s32 y, u8 *out)
{
    u16 candidateDirections[4];
    s16 neighbourCosts[4];
    u8 *start = out;
    s16 lowestCost;
    s16 candidateCount;
    s16 direction;
    s8 currentCost;
    s32 i;

    gMovementPathCost = gRangeMap[y][x];

    while ((currentCost = gRangeMap[y][x]) != 0)
    {
        if (x + 1 == gMap->width)
            neighbourCosts[0] = RANGE_MAP_UNREACHABLE;
        else
            neighbourCosts[0] = (u8)gRangeMap[y][x + 1];

        if (x == 0)
            neighbourCosts[1] = RANGE_MAP_UNREACHABLE;
        else
            neighbourCosts[1] = (u8)gRangeMap[y][x - 1];

        if (y + 1 == gMap->height)
            neighbourCosts[3] = RANGE_MAP_UNREACHABLE;
        else
            neighbourCosts[3] = (u8)gRangeMap[y + 1][x];

        if (y == 0)
            neighbourCosts[2] = RANGE_MAP_UNREACHABLE;
        else
            neighbourCosts[2] = (u8)gRangeMap[y - 1][x];

        lowestCost = RANGE_COST_INIT;
        candidateCount = 0;
        for (i = 0; i < 4; i++)
        {
            if (lowestCost > neighbourCosts[i])
                lowestCost = neighbourCosts[i];
        }
        for (i = 0; i < 4; i++)
        {
            if (lowestCost == neighbourCosts[i])
                candidateDirections[candidateCount++] = i;
        }

        switch (candidateCount)
        {
        case 1:
            direction = candidateDirections[0];
            break;
        case 2:
            direction = candidateDirections[(GetRandomNumber() >> RANDOM_CHOICE_SHIFT) & 1];
            break;
        case 3:
            direction = candidateDirections[GetRandomNumber() % 3];
            break;
        case 4:
            direction = candidateDirections[GetRandomNumber() & 3];
            break;
        }

        *out++ = direction;
        switch (direction)
        {
        case 0:
            x++;
            break;
        case 1:
            x--;
            break;
        case 3:
            y++;
            break;
        case 2:
            y--;
            break;
        }
    }
    ReverseMovementPath(start, out);
}

/*
 * Reverses in place the order of the path steps from pathStart up to pathEnd (excluded) and adds the
 * end mark PATH_END.
 */
void ReverseMovementPath(u8 *pathStart, u8 *pathEnd)
{
    u8 buffer[PATH_BUFFER_SIZE];
    s32 step;
    s32 length = 0;

    while (pathEnd != pathStart)
    {
        buffer[length] = *--pathEnd;
        length++;
    }
    buffer[length] = PATH_END;
    step = *pathStart = buffer[0];
    length = 1;
    while ((u8)step != PATH_END)
    {
        pathStart++;
        step = *pathStart = buffer[length];
        length++;
    }
}

/*
 * Reads the movement path until its end mark PATH_END without doing anything; the first two
 * arguments are unused and no caller was found.
 */
void ScanMovementPathWithoutEffect(s32 unused1, s32 unused2, u8 *path)
{
    while (1)
    {
        switch (*path++)
        {
        case 0:
            break;
        case 1:
            continue;
        case 2:
            break;
        case 3:
            continue;
        case PATH_END:
            return;
        }
    }
}

/*
 * Returns the number of the map whose data pointer (field +4 of the map table) is dataPointer, or
 * MAP_NUMBER_NONE if none matches.
 */
u16 FindMapNumberByData(s32 dataPointer)
{
    u16 i;
    u8 *entry;

    i = 0;
    entry = (u8 *)gMapInfos;
    if (*(s32 *)(entry + MAP_INFO_DATA_OFFSET) != dataPointer)
    {
        entry += MAP_INFO_DATA_OFFSET;
        while (1)
        {
            i++;
            if (i > MAX_BUILT_IN_MAP)
                break;
            if (*(s32 *)(entry + i * MAP_INFO_SIZE) == dataPointer)
                break;
        }
    }
    return i;
}
