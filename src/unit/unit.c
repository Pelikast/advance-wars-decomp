/*
 * Unit management: creating, hiding, showing and removing units, daily fuel and funds, map unit
 * layers, transport and join checks, and army reassignment.
 */

#include "system.h"
#include "unit.h"
#include "co.h"
#include "fog.h"
#include "editor.h"
#include "save.h"
#include "lib.h"

#define ARMY_UNIT_COUNT 50

extern u8 gUnitSupplyTerrain[];
extern s32 gUnitTypeTexts[];

#define UNITS_PER_PLAYER 64

#define MAP_CELL_SIZE       16
#define MAX_UNITS           256
#define UNIT_SIZE           12
#define PLAYER_SIZE         0x68
#define MAX_FUNDS           999999
#define NEW_UNIT_HP         100
#define MAX_UNITS_OF_TYPE   0xFE
#define MAX_LOST_UNITS      99
#define HP_PER_DISPLAYED_HP 10
#define FULL_PERCENT        100
#define UNIT_COST_SCALE     10
#define UNIT_ARMY_MASK      0xC0

#define UNITS_PER_PLAYER 64
#define FULL_HP_STEP     9

/* Returns how many of the 50 usable unit places of a player (from 1) hold a unit. */
s32 CountPlayerUnits(u32 player)
{
    u32 count;
    s32 offset;
    u8 *unitSlot;
    u32 base;
    int i;

    count = 0;
    base = (u32)gUnits;
    unitSlot = (u8 *)((player * 0x300) + base) + 0xC;
    offset = 0xFFFFFD00;
    for (i = ARMY_UNIT_COUNT - 1; i >= 0; i--)
    {
        if (unitSlot[offset] != 0)
            count++;
        unitSlot += 0xC;
    }
    return count;
}

/* Sets the flag that keeps unit unitId off the map and, in fog, removes its vision. */
void HideUnitFromMap(u8 unitId)
{
    struct Unit *unit = &gUnits[unitId];

    unit->flags |= UNIT_FLAG_HIDDEN;
    if (gGameState.fog)
        AddUnitVision(unitId, -1);
}

/*
 * Clears the flag that keeps unit unitId off the map and, in fog, adds its vision back.
 */
void ShowUnitOnMap(u8 unitId)
{
    struct Unit *unit = &gUnits[unitId];

    unit->flags &= (u8)~UNIT_FLAG_HIDDEN;
    if (gGameState.fog)
        AddUnitVision(unitId, 1);
}

/*
 * Takes the daily fuel of a unit (5 when dived, adjusted by the CO), except on its own supplying
 * property; returns 1 if a unit of certain classes (probably air and sea) has no fuel left.
 */
bool8 ConsumeDailyFuel(struct Unit *unit)
{
    struct MapData *map;
    u8 terrain;
    u8 fuelUse;
    struct CoUnitModifiers *modifiers;
    int adjustedFuel;

    map = gMap;
    terrain = map->terrain[map->rowOffsets[unit->y] + unit->x];
    fuelUse = gUnitStats[unit->type].dailyFuelByTerrain[TERRAIN_TYPE(terrain)];
    if (unit->flags & UNIT_FLAG_CARRIED)
        return 0;
    if (gActivePlayerOwnerBits == TERRAIN_OWNER(terrain)
        && gUnitSupplyTerrain[unit->type] == TERRAIN_TYPE(terrain))
        return 0;
    if (unit->flags & UNIT_FLAG_DIVED)
        fuelUse = 5;
    modifiers = CO_EFFECTS(gActivePlayer).unitModifiers[unit->type];
    adjustedFuel = modifiers->dailyFuelChange + fuelUse;
    fuelUse = adjustedFuel;
    if ((s8)adjustedFuel < 0)
        fuelUse = 0;
    if (unit->fuel <= (s8)fuelUse)
        unit->fuel = 0;
    else
        unit->fuel = unit->fuel - fuelUse;
    if (unit->fuel == 0 && (gUnitStats[unit->type].domain & (DOMAIN_AIR | DOMAIN_SEA)))
        return 1;
    return 0;
}

/*
 * Finds the next unit of the army in turn that has not acted yet, starting after the last one
 * found and wrapping around, remembers its place and returns it, or null.
 */
struct Unit *SelectNextReadyUnit(void)
{
    u16 i;

    for (i = gLastReadyUnitSlot + 1; i <= ARMY_UNIT_COUNT; i++)
    {
        if (gUnits[gActiveArmyUnitBase + i].type != 0
            && (gUnits[gActiveArmyUnitBase + i].flags & UNIT_FLAG_ACTED) == 0)
        {
            gLastReadyUnitSlot = i;
            if (gLastReadyUnitSlot > ARMY_UNIT_COUNT - 1)
                gLastReadyUnitSlot = 0;
            return &gUnits[gActiveArmyUnitBase + i];
        }
    }
    for (i = 1; i < gLastReadyUnitSlot + 1; i++)
    {
        if (gUnits[gActiveArmyUnitBase + i].type != 0
            && (gUnits[gActiveArmyUnitBase + i].flags & UNIT_FLAG_ACTED) == 0)
        {
            gLastReadyUnitSlot = i;
            if (gLastReadyUnitSlot > ARMY_UNIT_COUNT - 1)
                gLastReadyUnitSlot = 0;
            return &gUnits[gActiveArmyUnitBase + i];
        }
    }
    return NULL;
}

/*
 * Looks for the next unit that has not acted without changing the remembered place; the unit found
 * is probably the return value.
 */
s32 PeekNextReadyUnit(void)
{
    u16 lastSlot;

    lastSlot = gLastReadyUnitSlot;
    SelectNextReadyUnit();
    gLastReadyUnitSlot = lastSlot;
}

/*
 * Returns 1 if the cell x, y holds a unit whose player is marked as being on the viewing side.
 */
u8 IsViewingSideUnitAt(s16 x, s16 y)
{
    u8 unitId;
    u32 playerNumber;

    unitId = gMap->drawnUnits[gMap->rowOffsets[y] + x];
    playerNumber = unitId << 16;
    if (playerNumber == 0)
        return 0;
    playerNumber >>= 22;
    if (gPlayers[playerNumber + 1].viewFlags & 2)
        return 1;
    return 0;
}

/*
 * Tells whether unit can be shown at x, y: always if not dived, otherwise only if it or the
 * property there belongs to the viewing side, or a unit of that side is adjacent.
 */
u8 IsUnitDetectedAt(struct Unit *unit, s32 x, s32 y)
{
    s16 cellX;
    s16 cellY;
    u32 offset;
    s32 unitNumber;
    u32 army;
    u8 terrain;
    u16 sum;

    cellX = (s16)x;
    cellY = (s16)y;
    sum = 0;

    /* Unit number from the address of the unit. */
    offset = (u32)((s8 *)unit - (s8 *)gUnits);
    offset *= 0x55555555u;
    unitNumber = -(s32)offset;
    unitNumber >>= 2;
    army = (u32)unitNumber << 16;

    if (unit == NULL)
        return 1;
    if ((unit->flags & UNIT_FLAG_DIVED) == 0)
        return 1;

    army >>= 22;
    if (gPlayers[army + 1].viewFlags & 2)
        return 1;

    terrain = gMap->terrain[gMap->rowOffsets[cellY] + cellX];
    if (gPlayers[terrain >> 5].viewFlags & 2)
        return 1;

    if (cellX > 0)
        sum = IsViewingSideUnitAt((s16)(cellX - 1), cellY);
    if (cellY > 0)
        sum = (u16)(sum + IsViewingSideUnitAt(cellX, (s16)(cellY - 1)));
    if (cellX < (s32)(gMap->width - 1))
        sum = (u16)(sum + IsViewingSideUnitAt((s16)(cellX + 1), cellY));
    if (cellY < (s32)(gMap->height - 1))
        sum = (u16)(sum + IsViewingSideUnitAt(cellX, (s16)(cellY + 1)));

    if (sum != 0)
        return 1;
    return 0;
}

/* Tells whether unit number unitId can be shown at its own position, taking diving into account. */
u8 IsUnitDetected(u16 unitId)
{
    struct Unit *unit = &gUnits[unitId];

    return IsUnitDetectedAt(unit, unit->x, unit->y);
}

/*
 * Returns nonzero if the cell x, y is visible and holds a unit of the same team as the active
 * player.
 */
u8 IsVisibleAlliedUnitAt(s16 x, s16 y)
{
    int idx;
    u8 unitId;

    idx = gMap->rowOffsets[y] + x;
    unitId = gMap->drawnUnits[idx];
    if (unitId == 0)
        return 0;
    if (gMap->vision[idx] == 0)
        return 0;
    if (gMap->units[idx] == 0 && !(gUnits[unitId].flags & 4))
        return 0;
    return IsUnitAlliedWithActivePlayer(unitId);
}

/*
 * Returns 0 only if unit number unitId is dived and is not allied with the active player, not on an
 * allied property and not next to a visible allied unit.
 */
u8 IsUnitDetectedByActivePlayer(u16 unitId)
{
    struct Unit *unit;
    u16 sum;
    s16 x;
    s16 y;

    unit = &gUnits[unitId];
    sum = 0;
    x = unit->x;
    y = unit->y;

    if (unit != NULL && (unit->flags & UNIT_FLAG_DIVED))
    {
        if (IsUnitAlliedWithActivePlayer((s16)(unit - gUnits)) != 0)
            return 1;
        if (IsPropertyAlliedWithUnit(gPlayerUnitBase[gActivePlayer], gMap->terrain[gMap->rowOffsets[y] + x])
            != 0)
            return 1;
        if (x > 0)
            sum = IsVisibleAlliedUnitAt(x - 1, y);
        if (y > 0)
            sum = sum + IsVisibleAlliedUnitAt(x, y - 1);
        if (x < gMap->width - 1)
            sum = sum + IsVisibleAlliedUnitAt(x + 1, y);
        if (y < gMap->height - 1)
            sum = sum + IsVisibleAlliedUnitAt(x, y + 1);
        if (sum == 0)
            return 0;
    }
    return 1;
}

/*
 * Rebuilds the vision maps and both unit layers from the unit array, leaving out units hidden by
 * fog or diving, then redraws terrain, units and supply warnings.
 */
void RefreshMapUnits(void)
{
    int i;
    int x;
    int y;
    u8 unitId;
    s32 hidden;

    gMap->scrollCellX = (s16)gMap->scrollX / MAP_CELL_SIZE;
    gMap->scrollCellY = (s16)gMap->scrollY / MAP_CELL_SIZE;
    gMap->previousScrollX = gMap->scrollX;
    gMap->previousScrollY = gMap->scrollY;
    UpdateMapBackgroundScroll();
    RebuildVisionMaps();

    for (y = 0; y < gMap->height; y++)
    {
        for (x = 0; x < gMap->width; x++)
        {
            gMap->units[gMap->rowOffsets[y] + x] = 0;
            gMap->drawnUnits[gMap->rowOffsets[y] + x] = 0;
        }
    }

    for (i = 1; i < MAX_UNITS; i++)
    {
        if (gUnits[i].type != 0 && (gUnits[i].flags & (UNIT_FLAG_HIDDEN | 4)) != UNIT_FLAG_HIDDEN)
        {
            unitId = gMap->drawnUnits[gMap->rowOffsets[gUnits[i].y] + gUnits[i].x];
            if (unitId == 0 || (gUnits[unitId].flags & 4) != 0)
            {
                gMap->drawnUnits[gMap->rowOffsets[gUnits[i].y] + gUnits[i].x] = i;
                if ((gUnits[i].flags & UNIT_FLAG_HIDDEN) == 0)
                {
                    if (gPlayers[gActivePlayer].controller == CONTROLLER_COMPUTER
                        || gMap->vision[gMap->rowOffsets[gUnits[i].y] + gUnits[i].x] != 0)
                    {
                        gMap->units[gMap->rowOffsets[gUnits[i].y] + gUnits[i].x] = i;
                    }
                }
            }
        }
    }

    for (i = 1; i < MAX_UNITS; i++)
    {
        if (gUnits[i].type != 0)
        {
            hidden = gUnits[i].flags & UNIT_FLAG_HIDDEN;
            if (hidden == 0 && gPlayers[gActivePlayer].controller != CONTROLLER_COMPUTER)
            {
                if (IsUnitDetected((u16)i) == 0
                    || gMap->vision[gMap->rowOffsets[gUnits[i].y] + gUnits[i].x] == 0)
                {
                    gMap->units[gMap->rowOffsets[gUnits[i].y] + gUnits[i].x] = hidden;
                }
            }
        }
    }

    DrawVisibleTerrain();
    DrawVisibleUnits();
    DrawVisibleSupplyWarnings();
}

/*
 * Finds the first empty unit place of the army in turn, or null if its 50 places are all taken.
 */
struct Unit *FindFreeUnitSlot(void)
{
    s32 i;
    s32 end;
    struct Unit *unit;
    s32 base;

    i = gActiveArmyUnitBase + 1;
    end = gActiveArmyUnitBase + ARMY_UNIT_COUNT + 1;
    if (i < end)
    {
        base = (s32)gUnits;
        unit = (struct Unit *)((i * UNIT_SIZE) + base);
        do
        {
            if (unit->type == 0)
                return unit;
            unit++;
            i++;
        } while (i < end);
    }
    return NULL;
}

/* Empty function; called with a unit and its HP on the 1 to 10 scale when that unit is removed. */
void ChargeCoPowerFromLostHp(void)
{
}

/*
 * Takes amount from the funds of a player and adds it to the total spent, which is limited to
 * 999999.
 */
void SpendFunds(u16 player, s32 amount)
{
    struct Player *playerPtr;
    s32 base;

    base = (s32)gPlayers;
    playerPtr = (struct Player *)((PLAYER_SIZE * player) + base);
    playerPtr->funds -= amount;
    playerPtr->totalSpent += amount;
    if (playerPtr->totalSpent > MAX_FUNDS)
        playerPtr->totalSpent = MAX_FUNDS;
}

/* Adds amount to the funds of a player, limited to 999999. */
void AddFunds(u16 player, s32 amount)
{
    struct Player *playerPtr;
    s32 base;

    base = (s32)gPlayers;
    playerPtr = (struct Player *)((PLAYER_SIZE * player) + base);
    playerPtr->funds += amount;
    if (playerPtr->funds > MAX_FUNDS)
        playerPtr->funds = MAX_FUNDS;
}

/* Takes amount from the fuel of a unit, not going below 0. */
void ConsumeUnitFuel(struct Unit *unit, u8 amount)
{
    if (unit->fuel >= amount)
        unit->fuel = unit->fuel - amount;
    else
        unit->fuel = 0;
}

/*
 * Sets the moving unit off along its path and, in fog, immediately takes the path's cost from the
 * selected unit's fuel.
 */
void StartSelectedUnitMove(void)
{
    ((s32 (*)())StartFirstMovingUnitOnPath)();
    if (gGameState.fog != 0)
        ConsumeUnitFuel(gSelectedUnit, gMovementPathCost);
}

/*
 * Fills a unit as a new unit of the given type: 100 HP, full fuel and ammo, no cargo, marked as
 * having already acted.
 */
void InitUnit(struct Unit *unit, u8 unitType)
{
    unit->type = unitType;
    unit->flags = UNIT_FLAG_ACTED;
    unit->damageDealt = 0;
    unit->hp = NEW_UNIT_HP;
    unit->fuel = gUnitStats[unitType].maxFuel;
    unit->ammo = gUnitStats[unitType].maxAmmo;
    unit->capturePoints = 0;
    unit->cargo[0] = 0;
    unit->cargo[1] = 0;
    unit->unk09Bit0 = 0;
    unit->unk09Bit1 = 0;
    unit->unk09Bit2 = 0;
    unit->unk09Bit4 = 0;
    unit->aiReservedPlaces = 0;
    unit->aiRoll = 0;
    unit->aiRole = 1;
    switch (unitType)
    {
    case UNIT_INFANTRY:
    case UNIT_MECH:
        unit->aiRole = 0;
        break;
    default:
        unit->aiRole = 4;
        break;
    }
}

/*
 * Creates a unit of the given type at x, y for the player in turn and counts it as built; returns
 * the unit, or null if there is no free place.
 */
struct Unit *CreateUnit(s16 x, s16 y, s16 unitType)
{
    struct Unit *unit;
    u16 *activePlayerPtr;
    s32 base;
    struct Player *player;
    u8 *count;
    s32 index;

    unit = FindFreeUnitSlot();
    if (unit == NULL)
        return NULL;
    InitUnit(unit, (u8)unitType);
    unit->x = (u8)x;
    unit->y = (u8)y;
    activePlayerPtr = &gActivePlayer;
    base = (s32)gPlayers;
    player = (struct Player *)((0x68 * (*activePlayerPtr)) + base);
    index = (s16)unitType;
    count = (u8 *)player + 0x36;
    count += index;
    if (*count <= 0xFE)
        (*count)++;
    return unit;
}

/*
 * Creates a unit of the given type at x, y and refreshes the map; returns 1 on success, 0
 * otherwise.
 */
s32 CreateUnitAndRefreshMap(s16 x, s16 y, s16 unitType)
{
    if (CreateUnit(x, y, unitType) == NULL)
        return 0;
    RefreshMapUnits();
    return 1;
}

/*
 * Creates a unit of the given type at x, y that can act at once, and refreshes the map; returns 1
 * on success, 0 otherwise.
 */
u8 CreateReadyUnit(s16 x, s16 y, s16 unitType)
{
    struct Unit *unit;

    unit = CreateUnit(x, y, unitType);
    if (unit == NULL)
        return 0;
    unit->flags &= ~UNIT_FLAG_ACTED;
    RefreshMapUnits();
    return 1;
}

/*
 * Removes unit number unitId and the units it carries, counting each as lost by its player (at most
 * 99 per type) and checking whether the loss defeats that player.
 */
void RemoveUnitAndCargo(s32 unitId)
{
    struct Unit *unit = &gUnits[unitId];
    struct Unit *cargoUnit;
    s32 displayedHp;

    CheckDefeatByKeyUnitLoss(unit);

    gPlayers[(unitId >> 6) + 1].lostUnitCounts[unit->type]++;
    if (gPlayers[(unitId >> 6) + 1].lostUnitCounts[unit->type] > 99)
        gPlayers[(unitId >> 6) + 1].lostUnitCounts[unit->type] = 99;

    if (unit->cargo[0] != 0)
    {
        cargoUnit = &gUnits[unit->cargo[0]];
        if (cargoUnit->hp != 0)
            displayedHp = Div(cargoUnit->hp - 1, 10) + 1;
        else
            displayedHp = 0;
        ((s32 (*)(void *, s32))ChargeCoPowerFromLostHp)(cargoUnit, displayedHp);
        RemoveUnitAndCargo(unit->cargo[0]);
    }

    if (unit->cargo[1] != 0)
    {
        cargoUnit = &gUnits[unit->cargo[1]];
        if (cargoUnit->hp != 0)
            displayedHp = Div(cargoUnit->hp - 1, 10) + 1;
        else
            displayedHp = 0;
        ((s32 (*)(void *, s32))ChargeCoPowerFromLostHp)(cargoUnit, displayedHp);
        RemoveUnitAndCargo(unit->cargo[1]);
    }

    unit->type = 0;
}

/*
 * Creates a unit of the given type at x, y if the player in turn can pay the price, adjusted by the
 * CO; returns the price paid, or 0.
 */
s32 BuyUnit(s32 x, s32 y, s32 unitType)
{
    s32 cost;
    s32 price;

    cost = (gUnitStats[unitType].cost + CO_EFFECTS(gActivePlayer).unitModifiers[unitType]->price)
           * CO_EFFECTS(gActivePlayer).pricePercent / FULL_PERCENT * UNIT_COST_SCALE;
    price = cost;
    if (gPlayers[gActivePlayer].funds >= (u32)cost)
    {
        if (unitType < 0)
            cost = 0;
        if ((u8)CreateUnitAndRefreshMap(x, y, unitType))
        {
            SpendFunds(gActivePlayer, price);
            return price;
        }
    }
    cost = 0;
    return cost;
}

/*
 * Empties the 256 unit places and resets the place remembered by the search for the next ready
 * unit.
 */
void ClearAllUnits(void)
{
    s32 i;

    for (i = 0; i < 256; i++)
        gUnits[i].type = 0;
    gLastReadyUnitSlot = 0;
}

/*
 * Returns entry index of a table of 25 pointers, probably texts for the unit types; no direct
 * caller.
 */
s32 GetUnitTypeText(s32 index)
{
    return gUnitTypeTexts[index];
}

/* Counts down without doing anything; no direct caller. */
void UnusedDelayLoop(void)
{
    s32 i;

    i = ARMY_UNIT_COUNT;
    do
    {
        i -= 1;
    } while (i >= 0);
}

/* Clears the already acted flag of all units of the army in turn, except those with flag bit 3. */
void ReadyActiveArmyUnits(void)
{
    struct Unit *unit;
    s32 i;

    for (i = gActiveArmyUnitBase; i < (gActiveArmyUnitBase + ARMY_UNIT_COUNT + 1); i++)
    {
        unit = &gUnits[i];
        if (unit->type != 0)
        {
            if (!(8 & unit->flags))
                unit->flags &= 0xFE;
        }
    }
}

/*
 * Tells whether unit number transportId can take unit number cargoId on board: same army, type
 * accepted and room left.
 */
s32 CanTransportLoadUnit(s32 transportId, s32 cargoId)
{
    struct TransportRules *rules;

    if ((transportId & UNIT_ARMY_MASK) != (cargoId & UNIT_ARMY_MASK))
        return 0;
    rules = gUnitStats[gUnits[transportId].type].transportRules;
    if (rules == NULL)
        return 0;
    if (rules->canCarryType[gUnits[cargoId].type] == 0)
        return 0;
    if (rules->capacity == 1 && gUnits[transportId].cargo[0] != 0)
        return 0;
    if (rules->capacity == 2 && gUnits[transportId].cargo[1] != 0)
        return 0;
    return 1;
}

/*
 * Tells whether unit accepts units of type unitType on board and has room left.
 */
u8 CanTransportLoadUnitType(struct Unit *unit, u8 unitType)
{
    struct TransportRules *rules;

    rules = gUnitStats[unit->type].transportRules;
    if (rules == NULL)
        return 0;
    if (rules->canCarryType[unitType] == 0)
        return 0;
    if (rules->capacity == 2 && unit->cargo[1] != 0)
        return 0;
    if (rules->capacity == 1 && unit->cargo[0] != 0)
        return 0;
    return 1;
}

/*
 * Tells whether unit can join otherUnit: same type and army, neither carrying a unit, and
 * otherUnit not at full displayed HP (FULL_HP_STEP is the value Div(hp - 1, 10) has at 10 HP).
 */
u8 CanJoinUnits(struct Unit *unit, struct Unit *otherUnit)
{
    if (unit->type != otherUnit->type)
        return 0;
    if (((unit - gUnits) & UNIT_ARMY_MASK) != ((otherUnit - gUnits) & UNIT_ARMY_MASK))
        return 0;
    if (unit->cargo[0] != 0)
        return 0;
    if (otherUnit->cargo[0] != 0)
        return 0;
    if (otherUnit->hp != 0 && Div(otherUnit->hp - 1, HP_PER_DISPLAYED_HP) == FULL_HP_STEP)
        return 0;
    return 1;
}

/*
 * Moves the units of armies 1 to 4 to the players given by army1NewPlayer to army4NewPlayer, through a temporary
 * copy; does nothing if the order is unchanged.
 */
void ReassignArmyUnits(s32 army1NewPlayer, s32 army2NewPlayer, s32 army3NewPlayer, s32 army4NewPlayer)
{
    u8 *buffer;
    struct Unit *source;
    struct Unit *destination;
    s32 i;

    if (army1NewPlayer != 1 || army2NewPlayer != 2 || army3NewPlayer != 3 || army4NewPlayer != 4)
    {
        buffer = AllocateMemory(MAX_UNITS * UNIT_SIZE);
        source = (struct Unit *)gUnitData;
        destination = (struct Unit *)buffer;
        i = MAX_UNITS - 1;
        do
        {
            *destination = *source;
            source++;
            destination++;
            i--;
        } while (i >= 0);
        CopyUnitsToPlayer((struct Unit *)buffer, army1NewPlayer);
        CopyUnitsToPlayer((struct Unit *)(buffer + UNITS_PER_PLAYER * UNIT_SIZE), army2NewPlayer);
        CopyUnitsToPlayer((struct Unit *)(buffer + 2 * UNITS_PER_PLAYER * UNIT_SIZE), army3NewPlayer);
        CopyUnitsToPlayer((struct Unit *)(buffer + 3 * UNITS_PER_PLAYER * UNIT_SIZE), army4NewPlayer);
        FreeMemory((s32)buffer);
    }
}

/* Copies the unit places of one army at source into the places of the given player (from 1). */
void CopyUnitsToPlayer(struct Unit *source, s32 player)
{
    struct Unit *destination;
    s32 i;

    destination = &gUnits[(player - 1) * UNITS_PER_PLAYER];
    i = UNITS_PER_PLAYER - 1;
    do
    {
        *destination = *source;
        source++;
        destination++;
        i--;
    } while (i >= 0);
}
