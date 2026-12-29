/*
 * Fog of war vision: whether a cell is visible to a player, adding the vision of units and
 * properties in a diamond shape, unit vision bonuses, and rebuilding the vision layers.
 */

#include "unit.h"
#include "co.h"
#include "turn.h"
#include "fog.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"

#define ABSDIFF(a, b) ((a) - (b) >= 0 ? (a) - (b) : (b) - (a))

/* Terrain and unit at a map cell, read from the current map layers. */
#define MAP_TERRAIN_AT(x, y) (gMap->terrain[gMap->rowOffsets[y] + (x)] & 0x1F)
#define MAP_UNIT_AT(x, y)    (gMap->drawnUnits[gMap->rowOffsets[y] + (x)])

/* Vision of a unit: its type's base vision plus the CO's vision bonus for its type. */
#define VISION(unit) \
    (gUnitStats[(unit)->type].vision \
     + gCoData[gGameState.coPowerRule ? gPlayers[(((unit) - gUnits) >> 6) + 1].co : DEFAULT_CO] \
           .effects[gPlayers[(((unit) - gUnits) >> 6) + 1].coPowerState] \
           .unitModifiers[(unit)->type] \
           ->vision)

#define CO_DATA_ENTRY_SIZE      0x124
#define CO_EFFECTS_SIZE_SHIFT   7
#define CO_EFFECTS_UNK01_OFFSET 0x25
#define MAP_LAYER_SIZE          0x508
#define VISION_LAYER_OFFSET     0x1e42
#define LAST_UNIT_SLOT          50

/* One of the two vision layers of the map: 0 = first (vision), 1 = second (drawnVision). */
#define VISION_LAYER(layer) ((u8 *)gMap + ((layer) * MAP_LAYER_SIZE + VISION_LAYER_OFFSET))

/*
 * Returns 1 if the player can see the cell (x, y). Outside fog everything is visible. In fog,
 * a wood or reef cell is visible only with a CO that sees into hiding places, an adjacent
 * visible friendly unit, or an aircraft on it.
 */
u8 IsCellVisibleToPlayer(u8 player, u8 x, u8 y)
{
    u16 adjacentVisible;
    u8 terrain;
    u32 coPowerStateOffset;
    u32 coDataOffset;
    u8 *coData;
    struct GameState *gameState;
    struct Unit *unit;

    adjacentVisible = 0;
    gameState = &gGameState;
    if (gameState->fog == 0)
        return 1;
    if (gMap->vision[gMap->rowOffsets[y] + x] == 0)
        return 0;
    terrain = TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[y] + x]);
    if (terrain != TERRAIN_WOOD && terrain != TERRAIN_REEF)
        return 1;
    coData = (u8 *)gCoData;
    coPowerStateOffset = gPlayers[player].coPowerState << CO_EFFECTS_SIZE_SHIFT;
    if (gameState->coPowerRule != 0)
        coDataOffset = coPowerStateOffset + gPlayers[player].co * CO_DATA_ENTRY_SIZE;
    else
        coDataOffset = coPowerStateOffset + CO_DATA_ENTRY_SIZE;
    /* Whether the CO sees into hiding places. */
    if (*(coData + coDataOffset + CO_EFFECTS_UNK01_OFFSET) != 0)
        return 1;
    if (x != 0)
        adjacentVisible += IsVisibleAlliedUnitAt(x - 1, y);
    if (y != 0)
        adjacentVisible += IsVisibleAlliedUnitAt(x, y - 1);
    if (x < gMap->width - 1)
        adjacentVisible += IsVisibleAlliedUnitAt(x + 1, y);
    if (y < gMap->height - 1)
        adjacentVisible += IsVisibleAlliedUnitAt(x, y + 1);
    if (adjacentVisible != 0)
        return 1;
    if (gMap->units[gMap->rowOffsets[y] + x] == 0)
        return 0;
    unit = &gUnits[gMap->units[gMap->rowOffsets[y] + x]];
    if ((u8)(unit->type - UNIT_FIGHTER) <= UNIT_TRANSPORT_COPTER - UNIT_FIGHTER)
        return 1;
    return 0;
}

/*
 * Adds amount to the vision layer for every cell within radius of (centerX, centerY), skipping
 * woods and reefs more than one cell away unless the player's CO sees into hiding places or
 * they hold an aircraft.
 */
void AddVisionInDiamond(s16 centerX, s16 centerY, s16 radius, u8 *visionLayer, u8 amount, u8 player)
{
    s16 row;
    s16 column;
    s16 rowDelta;
    struct Unit *unit;

    if (radius == 0)
    {
        visionLayer[gMap->rowOffsets[centerY] + centerX] += amount;
        return;
    }
    rowDelta = -radius;
    for (row = centerY - radius; row <= centerY + radius; row++, rowDelta++)
    {
        if (row < 0 || row >= gMap->height)
            continue;
        for (column = centerX - radius + abs(rowDelta); column <= centerX + radius - abs(rowDelta); column++)
        {
            if (column < 0 || column >= gMap->width)
                continue;
            if (gCoData[gGameState.coPowerRule ? gPlayers[player].co : DEFAULT_CO]
                        .effects[gPlayers[player].coPowerState]
                        .seesHidingPlaces
                    == 0
                && ABSDIFF(column, centerX) + ABSDIFF(row, centerY) > 1
                && (MAP_TERRAIN_AT(column, row) == TERRAIN_WOOD
                    || MAP_TERRAIN_AT(column, row) == TERRAIN_REEF))
            {
                if (MAP_UNIT_AT(column, row) == 0)
                    continue;
                unit = &gUnits[MAP_UNIT_AT(column, row)];
                if (unit->type < UNIT_FIGHTER || unit->type > UNIT_TRANSPORT_COPTER)
                    continue;
            }
            visionLayer[gMap->rowOffsets[row] + column] += amount;
        }
    }
}

/*
 * Adds amount to the vision around (x, y) within radius for the player, in the active vision
 * layer and/or the drawn vision layer according to the player's view flags.
 */
void AddVisionForPlayer(s16 x, s16 y, s16 radius, s16 player, u8 amount)
{
    s32 state;

    state = gPlayers[player].viewFlags;
    switch (state)
    {
    case 0:
    default:
        return;
    case 1:
        ((s32 (*)(s16, s16, s16, void *, s8, u8))AddVisionInDiamond)(
            x, y, radius, VISION_LAYER(gActiveVisionLayer), (s8)amount, player);
        return;
    case 3:
        ((s32 (*)(s16, s16, s16, void *, s8, u8))AddVisionInDiamond)(
            x, y, radius, VISION_LAYER(gActiveVisionLayer), (s8)amount, player);
        /* Also update the drawn vision layer. */
        /* Fall through. */
    case 2:
        ((s32 (*)(s16, s16, s16, void *, s8, u8))AddVisionInDiamond)(
            x, y, radius, VISION_LAYER(gDisplayVisionLayer), (s8)amount, player);
        return;
    }
}

/*
 * Adds delta (1 or -1) to the cells seen by the unit with the given unit index, using its
 * vision with the CO bonus, 1 less in weather 2, and 3 more for foot soldiers on a mountain.
 */
void AddUnitVision(u8 unitIndex, s8 delta)
{
    struct Unit *unit = &gUnits[unitIndex];
    u8 terrainBonus = 0;

    if (unit->type == 0 || (unit->flags & 6) == 2)
        return;
    if (unit->type <= UNIT_MECH && MAP_TERRAIN_AT(unit->x, unit->y) == TERRAIN_MOUNTAIN)
        terrainBonus = 3;
    {
        s32 unitX = unit->x;
        s32 unitY = unit->y;
        s32 bonus = terrainBonus;

        /* The cast passes 32-bit arguments; needed to match. */
        ((void (*)(s32, s32, s32, s32, s32))AddVisionForPlayer)(
            unitX, unitY,
            VISION(unit) - (gGameState.weather == 2 ? 1 : 0) != 0
                ? VISION(unit) - (gGameState.weather == 2 ? 1 : 0) + bonus
                : bonus + 1,
            (unitIndex >> 6) + 1, delta);
    }
}

/*
 * Adds the cells seen by all units and properties of a player to the vision layers, if the
 * player is in the match and uses at least one layer.
 */
void AddPlayerVision(u16 player)
{
    s16 i;
    s16 j;

    if (gPlayers[player].controller != 0 && gPlayers[player].viewFlags != 0)
    {
        for (j = 0; j <= LAST_UNIT_SLOT; j++)
        {
            AddUnitVision((u8)(gPlayerUnitBase[player] + j), 1);
        }

        for (i = 0; i < gMap->height; i++)
        {
            for (j = 0; j < gMap->width; j++)
            {
                if (TERRAIN_OWNER(gMap->terrain[gMap->rowOffsets[i] + j]) == gPlayerOwnerBits[player])
                {
                    AddVisionForPlayer(j, i, 0, (s16)player, 1);
                }
            }
        }
    }
}

/*
 * Resets both vision layers (all visible without fog) and, in fog, adds the vision of the four
 * players. When the active player is a computer player, its layer starts with everything
 * visible except hiding places.
 */
void RebuildVisionMaps(void)
{
    if (gGameState.fog != 0 && gPlayers[gActivePlayer].controller == CONTROLLER_COMPUTER)
    {
        RevealMapExceptHidingPlaces(VISION_LAYER(gActiveVisionLayer));
    }
    else
    {
        /* The cast passes 32-bit arguments to this shared function; needed to match. */
        ((s32 (*)(s32, s32))FillMapLayer)((s32)VISION_LAYER(gActiveVisionLayer), 1 - gGameState.fog);
    }
    ((s32 (*)(s32, s32))FillMapLayer)((s32)VISION_LAYER(gDisplayVisionLayer), 1 - gGameState.fog);
    if (gGameState.fog != 0)
    {
        AddPlayerVision(1);
        AddPlayerVision(2);
        AddPlayerVision(3);
        AddPlayerVision(4);
    }
}
