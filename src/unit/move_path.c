/*
 * Movement path planning for the selected unit: the cells of the path and their remaining
 * movement points, the conversion between the path and the direction list, and the range
 * calculation and rebuilding used when the cursor moves.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "turn.h"
#include "menu.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"

enum
{
    DIRECTION_LEFT = 0,
    DIRECTION_RIGHT = 1,
    DIRECTION_DOWN = 2,
    DIRECTION_UP = 3,
    DIRECTION_END = 4
};

/* Player number of a unit by its index in gUnits: each army has 64 places. */
#define PLAYER_FROM_UNIT_ID(id) (((id) >> 6) + 1)

/*
 * The CO movement cost pointers of gCoMovementCostTables start at the movementCosts field of the
 * first CO, so step back to the CO data to use the normal structure.
 */
#define CO_EFFECTS_FROM_MOVEMENT_TABLE(player) \
    (((struct CoData *)(gCoMovementCostTables \
                        - 0x34))[gGameState.coPowerRule ? gPlayers[player].co : DEFAULT_CO] \
         .effects[gPlayers[player].coPowerState])

#define ABSD(a, b) ((a) - (b) >= 0 ? (a) - (b) : (b) - (a))

struct CoTable
{
    struct CoData co[2];
};

/* The path followed by the selected unit, from its cell to the cursor. */
struct UnitMovePath
{
    u8 filler00[0x1E];
    s8 cursorX; /* last cursor position handled, -1 before the first one */
    s8 cursorY;
    s8 x[0x0B]; /* the cells of the path, first cell included */
    s8 y[0x0B];
    u8 movement[0x0B]; /* movement points left at each cell of the path */
    u8 maxMovement;    /* movement points of the selected unit */
    s8 lastIndex;      /* index of the last cell of the path */
};

extern u8 gCoMovementCostTables[];
extern struct UnitMovePath *gMovePath;
extern u8 gMovePathArrowTiles[];
extern u16 gMovePathArrowTiles2[][5];

/* Number of terrain types in the movement cost tables. */
#define TERRAIN_COUNT 0x14

/* Offset of movementCosts in the effects of a CO. */
#define CO_EFFECTS_MOVEMENT_COSTS_OFFSET 0x34

#define MOVE_PATH_ARROW_PALETTE      0x260
#define MOVE_PATH_ARROW_PALETTE_SIZE 0x20
#define MOVE_PATH_ARROW_TILES_VRAM   0x060129A0
#define MOVE_PATH_ARROW_TILES_SIZE   0xA00

/* Values above DIRECTION_END in the direction list are not used; -1 ends it as well. */
#define DIRECTION_NONE          (-1)
#define DIRECTION_UNKNOWN_FIRST 5
#define DIRECTION_UNKNOWN_LAST  9

/* Number of terrain types in the movement cost tables. */
#define TERRAIN_COUNT 0x14

/* Offset of movementCosts in the effects of a CO. */
#define CO_EFFECTS_MOVEMENT_COSTS_OFFSET 0x34

/* Size of a player entry in gPlayers. */
#define PLAYER_ENTRY_SIZE 0x68

/* Stores in the movement path the last cursor position handled. */
void SetMovePathCursor(u16 x, u16 y)
{
    gMovePath->cursorX = x;
    gMovePath->cursorY = y;
}

/*
 * Keeps only the first cellCount cells of the planned movement path and recalculates the movement
 * points left at each step.
 */
void TruncateMovePath(s8 cellCount)
{
    s8 i;

    if (gMovePath->lastIndex < cellCount)
        return;
    gMovePath->lastIndex = cellCount - 1;
    gMovePath->movement[gMovePath->lastIndex] = gMovePath->maxMovement;
    for (i = 1; i <= gMovePath->lastIndex; i++)
    {
        u8 *costs;
        s32 movementOffset;

        gMovePath->movement[i] =
            gMovePath->movement[i - 1]
            - (costs = ((struct CoTable *)(gCoMovementCostTables - CO_EFFECTS_MOVEMENT_COSTS_OFFSET))
                           ->co[gGameState.coPowerRule ? gPlayers[(gSelectedUnitId >> 6) + 1].co : DEFAULT_CO]
                           .effects[gPlayers[(gSelectedUnitId >> 6) + 1].coPowerState]
                           .movementCosts[gGameState.weather])
                [TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[gMovePath->y[i]] + gMovePath->x[i]])
                 + (movementOffset = (gUnitStats + gSelectedUnit->type)->movementType * TERRAIN_COUNT)];
    }
}

/*
 * Adds a cell to the end of the planned movement path and subtracts its terrain cost from the
 * movement points left.
 */
void AppendMovePathCell(s8 x, s8 y)
{
    u8 *current;
    u8 *previous;
    u8 *costs;
    u8 *movement;
    s32 index;
    s32 terrainIndex;

    gMovePath->lastIndex++;
    gMovePath->x[gMovePath->lastIndex] = x;
    gMovePath->y[gMovePath->lastIndex] = y;
    index = gMovePath->lastIndex;
    movement = gMovePath->movement;
    current = movement + index;
    previous = movement + (index - 1);
    costs = CO_EFFECTS(PLAYER_FROM_UNIT_ID(gSelectedUnitId)).movementCosts[gGameState.weather];
    terrainIndex = TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]);
    terrainIndex += gUnitStats[gSelectedUnit->type].movementType * TERRAIN_COUNT;
    *current = *previous - costs[terrainIndex];
}

/*
 * Returns the step at which the planned movement path goes through cell x, y, or -1 if it does
 * not.
 */
s8 FindMovePathCell(s8 x, s8 y)
{
    s8 i;

    for (i = 0; i <= gMovePath->lastIndex; i++)
    {
        if (gMovePath->x[i] == x && gMovePath->y[i] == y)
            return i;
    }
    return -1;
}

/* Follows the list of move directions and adds each cell reached to the planned movement path. */
void AppendMoveDirectionsToPath(void)
{
    s8 i = 0;
    s8 lastIndex;

    while (1)
    {
        switch (gMoveDirections[i++] + 1)
        {
        case DIRECTION_LEFT + 1:
            lastIndex = gMovePath->lastIndex;
            AppendMovePathCell(gMovePath->x[lastIndex] - 1, gMovePath->y[lastIndex]);
            break;
        case DIRECTION_RIGHT + 1:
            lastIndex = gMovePath->lastIndex;
            AppendMovePathCell(gMovePath->x[lastIndex] + 1, gMovePath->y[lastIndex]);
            break;
        case DIRECTION_UP + 1:
            lastIndex = gMovePath->lastIndex;
            AppendMovePathCell(gMovePath->x[lastIndex], gMovePath->y[lastIndex] - 1);
            break;
        case DIRECTION_DOWN + 1:
            lastIndex = gMovePath->lastIndex;
            AppendMovePathCell(gMovePath->x[lastIndex], gMovePath->y[lastIndex] + 1);
            break;
        case DIRECTION_NONE + 1:
        case DIRECTION_END + 1:
            return;
        case DIRECTION_UNKNOWN_FIRST + 1:
        case DIRECTION_UNKNOWN_FIRST + 2:
        case DIRECTION_UNKNOWN_FIRST + 3:
        case DIRECTION_UNKNOWN_FIRST + 4:
        case DIRECTION_UNKNOWN_LAST + 1:
            break;
        }
    }
}

/* Turns the cells of the planned movement path into the list of directions ended by 4. */
void ConvertMovePathToDirections(void)
{
    s8 i;
    s32 step;
    s32 previousStep;
    s32 end;
    s8 stepX;
    s8 previousStepX;
    s8 stepY;
    s8 previousStepY;
    struct UnitMovePath *path;
    s8 *x;
    s8 *y;

    for (i = 1; i <= gMovePath->lastIndex; i++)
    {
        path = gMovePath;
        step = i;
        x = path->x;
        stepX = x[step];
        previousStep = step - 1;
        previousStepX = x[previousStep];
        if (stepX < previousStepX)
        {
            gMoveDirections[previousStep] = DIRECTION_LEFT;
        }
        else if (stepX > previousStepX)
        {
            gMoveDirections[previousStep] = DIRECTION_RIGHT;
        }
        else
        {
            y = path->y;
            stepY = y[step];
            previousStepY = y[previousStep];
            if (stepY < previousStepY)
            {
                gMoveDirections[previousStep] = DIRECTION_UP;
            }
            else
            {
                gMoveDirections[previousStep] = DIRECTION_DOWN;
            }
        }
    }
    end = i - 1;
    gMoveDirections[end] = DIRECTION_END;
}

/*
 * Calculates the range the selected unit can still reach from the last cell of the planned path
 * with the movement points left.
 */
void CalculateRangeFromMovePathEnd(void)
{
    u16 player;
    struct UnitMovePath *path;
    s8 lastIndex;

    player = (gSelectedUnitId >> 6) + 1;
    path = gMovePath;
    lastIndex = path->lastIndex;
    CalculateMovementRangeForPlayer(player, path->x[lastIndex], path->y[lastIndex], gSelectedUnit->type,
                                    (s8)path->movement[lastIndex], 1);
}

/* Drops the planned path except its starting cell and builds a new lowest-cost path to the cursor. */
void RebuildMovePathToCursor(void)
{
    TruncateMovePath(1);
    CalculateRangeFromMovePathEnd();
    BuildMovementPath(gCursorPosition.value.cell.x, gCursorPosition.value.cell.y, gMoveDirections);
    AppendMoveDirectionsToPath();
}

/* Returns 1 if the planned movement path never goes through the same cell twice, otherwise 0. */
u8 IsMovePathLoopFree(void)
{
    s8 laterStep;
    s8 earlierStep;

    for (laterStep = gMovePath->lastIndex; laterStep > 0; laterStep--)
    {
        for (earlierStep = laterStep - 1; earlierStep >= 0; earlierStep--)
        {
            if (gMovePath->x[laterStep] == gMovePath->x[earlierStep]
                && gMovePath->y[laterStep] == gMovePath->y[earlierStep])
                return 0;
        }
    }
    return 1;
}

/* Starts path planning for the selected unit: loads the arrow graphics, sets the movement points
 * (limited by the unit's remaining fuel) and puts the unit's cell first in the path. */
void InitMovePath(void)
{
    LoadPalette((s32)&gMapIconPalette, 0x260, 0x20);
    QueueCopy(gMovePathArrowTiles, 0x060129A0, 0xA00);
    if (gSelectedUnit->fuel
        < gUnitStats[gSelectedUnit->type].movementPoints
              + CO_EFFECTS(((gSelectedUnit - gUnits) >> 6) + 1).unitModifiers[gSelectedUnit->type]->movement)
        gMovePath->maxMovement = gSelectedUnit->fuel;
    else
        gMovePath->maxMovement =
            gUnitStats[gSelectedUnit->type].movementPoints
            + CO_EFFECTS(((gSelectedUnit - gUnits) >> 6) + 1).unitModifiers[gSelectedUnit->type]->movement;
    TruncateMovePath(0);
    AppendMovePathCell(gSelectedUnit->x, gSelectedUnit->y);
    gMovePath->movement[0] = gMovePath->maxMovement;
    SetMovePathCursor(-1, -1);
    UpdateMovePath();
}

/*
 * Adapts the planned coEffects path when the cursor moves: shortens it, adds the next cell or finds
 * a new way; the path cost is updated in the first two cases.
 */
void UpdateMovePath(void)
{
    s8 rangeAtCursor;
    s8 pathStep;
    s8 keptCount;
    s32 movementLeft;
    s32 terrainIndex;
    s32 coEffectsOffset;
    u8 *movementCosts;
    u8 *coEffects;
    u8 *coDataPtr;

    rangeAtCursor = gRangeMap[gCursorPosition.value.cell.y][gCursorPosition.value.cell.x];
    if (gMovePath->cursorX == gCursorPosition.value.cell.x
        && gMovePath->cursorY == gCursorPosition.value.cell.y)
        return;
    SetMovePathCursor(gCursorPosition.value.cell.x, gCursorPosition.value.cell.y);
    if (rangeAtCursor == -1)
        return;
    pathStep = FindMovePathCell(gCursorPosition.value.cell.x, gCursorPosition.value.cell.y);
    keptCount = pathStep;
    if (pathStep != -1)
    {
        TruncateMovePath((s8)(keptCount + 1));
        gMovementPathCost = gMovePath->maxMovement - gMovePath->movement[gMovePath->lastIndex];
        return;
    }
    movementLeft = (s8)gMovePath->movement[gMovePath->lastIndex];
    coDataPtr = (u8 *)gCoData;
    coEffectsOffset = gGameState.weather * 4;
    coEffectsOffset += gPlayers[(gSelectedUnitId >> 6) + 1].coPowerState << 7;
    if (gGameState.coPowerRule != 0)
        coEffectsOffset += gPlayers[(gSelectedUnitId >> 6) + 1].co * 0x124;
    else
        coEffectsOffset += 0x124;
    coEffects = coDataPtr + 0x34;
    movementCosts = *(u8 **)(coEffects + coEffectsOffset);
    terrainIndex =
        gMap->terrain[gMap->rowOffsets[gCursorPosition.value.cell.y] + gCursorPosition.value.cell.x] & 0x1F;
    terrainIndex += gUnitStats[gSelectedUnit->type].movementType * 0x14;
    if (movementLeft >= movementCosts[terrainIndex]
        && ((ABSD(gMovePath->x[gMovePath->lastIndex], gCursorPosition.value.cell.x) == 1
             && gMovePath->y[gMovePath->lastIndex] == gCursorPosition.value.cell.y)
            || (ABSD(gMovePath->y[gMovePath->lastIndex], gCursorPosition.value.cell.y) == 1
                && gMovePath->x[gMovePath->lastIndex] == gCursorPosition.value.cell.x)))
    {
        AppendMovePathCell(gCursorPosition.value.cell.x, gCursorPosition.value.cell.y);
        gMovementPathCost = gMovePath->maxMovement - gMovePath->movement[gMovePath->lastIndex];
        return;
    }
    if ((s8)gMovePath->movement[gMovePath->lastIndex] == 0)
        TruncateMovePath(1);
    SetRangeMapBuffer(gMap->distanceMap);
    CalculateRangeFromMovePathEnd();
    if ((s8)gRangeMap[gCursorPosition.value.cell.y][gCursorPosition.value.cell.x] == -1)
    {
        RebuildMovePathToCursor();
    }
    else
    {
        BuildMovementPath(gCursorPosition.value.cell.x, gCursorPosition.value.cell.y, &gMoveDirections);
        AppendMoveDirectionsToPath();
        if (IsMovePathLoopFree() == 0)
            RebuildMovePathToCursor();
    }
    SetRangeMapBuffer(gMap->rangeMap);
}

/*
 * Returns the side on which the previousStep cell lies for pathData stepNumber pathStep: 1 right, 2 down, 3 left,
 * 4 up, 0 for the first stepNumber.
 */
s32 GetMovePathPreviousSide(s32 pathStep)
{
    s32 stepNumber;
    struct UnitMovePath *pathData;
    s32 previousStep;
    s8 *pathX;
    s8 *pathY;
    s8 stepX;
    s8 previousStepX;
    s8 stepY;
    s8 previousStepY;

    stepNumber = (u8)pathStep;
    if (stepNumber == 0)
        return 0;
    pathData = gMovePath;
    previousStep = stepNumber - 1;
    pathX = pathData->x;
    previousStepX = pathX[previousStep];
    stepX = pathX[stepNumber];
    if (previousStepX < stepX)
        return 3;
    if (previousStepX > stepX)
        return 1;
    pathY = pathData->y;
    previousStepY = pathY[previousStep];
    stepY = pathY[stepNumber];
    if (previousStepY < stepY)
        return 4;
    if (previousStepY > stepY)
        return 2;
    return stepY;
}

/*
 * Returns the side on which the nextStep cell lies for pathData stepNumber pathStep: 1 right, 2 down, 3 left, 4 up,
 * 0 for the last stepNumber.
 */
s32 GetMovePathNextSide(s32 pathStep)
{
    s32 stepNumber;
    struct UnitMovePath *pathData;
    s8 *pathX;
    s8 *pathY;
    s8 stepX;
    s8 nextStepX;
    s8 stepY;
    s8 nextStepY;
    s32 nextStep;

    stepNumber = (u8)pathStep;
    pathData = gMovePath;
    if (stepNumber == pathData->lastIndex)
        return 0;
    pathX = pathData->x;
    stepX = pathX[stepNumber];
    nextStep = stepNumber + 1;
    nextStepX = pathX[nextStep];
    if (stepX < nextStepX)
        return 1;
    if (stepX > nextStepX)
        return 3;
    pathY = pathData->y;
    stepY = pathY[stepNumber];
    nextStepY = pathY[nextStep];
    if (stepY < nextStepY)
        return 2;
    if (stepY > nextStepY)
        return 4;
    return nextStepY;
}

/*
 * Returns 1 if a rectangle at map pixel position pixelX, pixelY with the given areaWidth and areaHeight is
 * at least partly visible on the screen. The bounds are the top-left pixel of the screen plus the
 * extent of the area minus one.
 */
s32 IsMapAreaOnScreen(u16 x, s16 y, u8 areaWidth, u8 areaHeight)
{
    s32 dx;
    s32 dy;

    dy = y - (s16)gMap->scrollY;
    if (dy > -areaHeight && dy <= 0x9F)
    {
        dx = (s16)x - (s16)gMap->scrollX;
        if (dx > -areaWidth && dx <= 0xEF)
            return 1;
    }
    return 0;
}

/*
 * Draws, at the first cell of the planned path, the movement points left at its last step, if not
 * zero and the cell is on screen; nothing seems to call it.
 */
void DrawMovePathPointsLeft(void)
{
    if ((s8)gMovePath->movement[gMovePath->lastIndex] != 0)
    {
        if (((u8 (*)(s32, s32, s32, s32))IsMapAreaOnScreen)(gMovePath->x[0] * 0x10 + 4,
                                                            gMovePath->y[0] * 0x10 + 4, 8, 8))
        {
            DrawNumberSecondFont((gMovePath->x[0] * 0x10 - gMap->scrollX + 4) & 0x1FF,
                                 (gMovePath->y[0] * 0x10 - gMap->scrollY + 4) & 0xFF,
                                 (s8)gMovePath->movement[gMovePath->lastIndex]);
        }
    }
}

/*
 * Draws the arrow of the planned movement path, one 16x16 sprite per visible cell, with the tile
 * chosen from the sides of the previous and next cells.
 */
void DrawMovePathArrow(void)
{
    s8 pathStep;
    s32 cellX, cellY;

    if (gMovePath->lastIndex != 0)
    {
        for (pathStep = gMovePath->lastIndex; pathStep >= 0; pathStep--)
        {
            cellX = gMovePath->x[pathStep];
            cellY = gMovePath->y[pathStep];
            if (((u8 (*)(s32, s32, s32, s32))IsMapAreaOnScreen)(cellX * 16, cellY * 16, 16, 16))
            {
                DrawSprite((cellX * 16 - gMap->scrollX) & 0x1FF, (cellY * 16 - gMap->scrollY) & 0xFF,
                           (s32 *)&gSprite16x16,
                           gMovePathArrowTiles2[(u8)GetMovePathNextSide((u8)pathStep)]
                                               [(u8)GetMovePathPreviousSide((u8)pathStep)]
                               | 0x3000);
            }
        }
    }
}

/* Adapts the planned movement path to the cursor and queues the drawing of its arrow. */
void UpdateMovePathArrow(void)
{
    UpdateMovePath();
    QueueDrawCallback(&DrawMovePathArrow + 1, 2);
}
