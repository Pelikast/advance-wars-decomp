/*
 * Graphics loading for the combat screen: backgrounds, units, HUD, tilemaps and the
 * weapon effects used by both sides of the animation.
 */

#include "battle.h"
#include "lib.h"

extern u8 gBattleBazookaTiles[];
extern u8 gBattleEffectPalette[];
extern u8 gBattleSmallArmsTiles[];
extern u8 gBattleUnit18FireTiles[];

/*
 * Loads the combat screen graphics: terrain backgrounds, unit graphics, the HUD when needed
 * and the tilemaps, then the effect sprites.
 */
void LoadBattleScreenGraphics(void)
{
    ((s32 (*)(u16, u16))LoadBattleBackgrounds)(gBattleSides[0][SIDE_TERRAIN], gBattleSides[1][SIDE_TERRAIN]);
    LoadBattleUnitGraphics();
    if (gBattleStateFlags.isStaged)
    {
        if (gBattleStateFlags.showsHud)
        {
            LoadBattleHud();
        }
    }
    else
    {
        LoadBattleHud();
    }
    CpuFastSet(&gBg0TilemapStaging, (void *)0x06002000, 0x200);
    CpuFastSet(&gBg1TilemapStaging, (void *)0x06002800, 0x200);
    LoadBattleEffectGraphics();
}

/*
 * Loads the effect palette and the sprites of shots, projectiles, impacts and hit effects for
 * both sides, sharing them when both sides use the same ones.
 */
void LoadBattleEffectGraphics(void)
{
    u16 graphicsIndex[2];
    u16 weapon[2];
    u16 weaponEffect[2];
    u16 hitEffect[2];
    u16 army[2];
    u16 attackerSide;
    u16 i;
    u16 tile;
    u16 loadedWeaponGraphics;

    attackerSide = gBattleAttackerSide;
    for (i = 0; i < 2; i++)
    {
        /* Row then column indexing needed to match the code the compiler emits. */
        weapon[i] = gBattleSides[i][SIDE_WEAPON];
        army[i] = gBattleSides[i][SIDE_ARMY];
        graphicsIndex[i] = gBattleUnitInfo[gBattleSideUnitTypes[i][0]].graphicsIndex;
        hitEffect[i] = gBattleHitSchedule[i].effectKinds[0];
        weaponEffect[i] = gBattleUnitInfo[gBattleSideUnitTypes[i][0]].weaponKinds[weapon[i]];
        tile = 0;
    }

    CpuFastSet(gBattleEffectPalette, (void *)0x05000300, 0x10);

    tile = LoadBattleHitEffectGraphics(graphicsIndex[attackerSide], weapon[attackerSide],
                                       weaponEffect[attackerSide], hitEffect[attackerSide ^ 1]);
    tile = LoadBattleMoveEffectGraphics(graphicsIndex[attackerSide], tile);
    tile = LoadBattleFireGraphics(attackerSide, graphicsIndex[attackerSide], weapon[attackerSide], tile);
    tile = LoadBattleProjectileGraphics(attackerSide, graphicsIndex[attackerSide], army[attackerSide],
                                        weapon[attackerSide], tile);
    tile = LoadBattleImpactGraphics(attackerSide, graphicsIndex[attackerSide], weapon[attackerSide], tile);

    gBattleFire[attackerSide ^ 1].muzzleFlashTile = gBattleFire[attackerSide].muzzleFlashTile;
    gBattleImpacts[attackerSide ^ 1].tile = gBattleImpacts[attackerSide].tile;
    gBattleProjectiles[attackerSide ^ 1].tile = gBattleProjectiles[attackerSide].tile;

    if (weaponEffect[attackerSide] != 2)
    {
        if (graphicsIndex[0] != graphicsIndex[1] || weaponEffect[0] != weaponEffect[1])
        {
            tile = LoadBattleFireGraphics(attackerSide ^ 1, graphicsIndex[attackerSide ^ 1],
                                          weapon[attackerSide ^ 1], tile);
            tile = LoadBattleProjectileGraphics(attackerSide ^ 1, graphicsIndex[attackerSide ^ 1],
                                                army[attackerSide ^ 1], weapon[attackerSide ^ 1], tile);
            tile = LoadBattleImpactGraphics(attackerSide ^ 1, graphicsIndex[attackerSide ^ 1],
                                            weapon[attackerSide ^ 1], tile);
        }
    }

    loadedWeaponGraphics = LoadBattleSideWeaponGraphics(0, graphicsIndex[0], weapon[0], 0);
    LoadBattleSideWeaponGraphics(1, graphicsIndex[1], weapon[1], loadedWeaponGraphics);
}

/*
 * Loads the special weapon sprites of a side for battle graphics indexes 0, 1 and 18,
 * depending on the weapon, and returns which set was loaded for the other side to reuse.
 */
u16 LoadBattleSideWeaponGraphics(u16 side, u16 unitGraphics, u16 weapon, u16 loaded)
{
    u16 result = loaded;

    switch (unitGraphics)
    {
    case 0:
        LoadBattleSmallArmsGraphics(side, loaded);
        result = 2;
        break;
    case 1:
        if (weapon == 1)
        {
            LoadBattleBazookaGraphics(side, loaded);
            result = 1;
        }
        else
        {
            LoadBattleSmallArmsGraphics(side, loaded);
            result = 2;
        }
        break;
    case 18:
        if (weapon == 1)
        {
            LoadBattleUnit18FireGraphics(side, loaded);
            result = 3;
        }
        break;
    }
    return result;
}

/*
 * Loads the firing sprites used by battle graphics index 0, and by index 1 without its main
 * weapon, for one side. Reuses the first side's sprites when loaded is 2.
 */
void LoadBattleSmallArmsGraphics(u16 side, u16 loaded)
{
    u16 tile;

    if (loaded != 2)
    {
        u16 vramOffset = (u16)((side << 13) + 0xA00);
        tile = (u16)((side << 8) + 0x50);
        CpuFastSet(&gBattleSmallArmsTiles, (void *)(0x06010000 + vramOffset), 0x288);
    }
    else
    {
        tile = 0x50;
    }
    gBattleMoveEffects[side].firstTile = tile;
    gBattleFire[side].muzzleFlashTile = tile;
    gBattleImpacts[side].tile = tile;
}

/*
 * Loads the main weapon effects and the army-specific projectile of battle graphics index 1
 * (probably Mech) for one side. Reuses the first side's graphics when loaded is 1.
 */
void LoadBattleBazookaGraphics(s32 sideNumber, s32 loaded)
{
    u16 vramOffset;
    u16 army;
    u16 side;
    u16 tile;

    side = sideNumber;
    if ((u16)loaded != 1)
    {
        army = gBattleSides[side][SIDE_ARMY];
        vramOffset = (side << 13) + 0xA00;
        tile = (side << 8) + 0x50;
        CpuFastSet(&gBattleBazookaTiles, (void *)(vramOffset + 0x06010000), 0x348);
        CpuFastSet(gBattleProjectileGraphics[1][army].tiles, (void *)(vramOffset + 0x06010D40), 0x88);
    }
    else
    {
        tile = 0x50;
    }
    gBattleMoveEffects[side].firstTile = tile;
    gBattleFire[side].muzzleFlashTile = tile;
    gBattleImpacts[side].tile = tile;
    gBattleProjectiles[side].tile = tile + 0x6A;
}

/*
 * Loads the main weapon firing sprites of the units with graphics index 18 for one side, or reuses
 * those already loaded when loaded is 3.
 */
void LoadBattleUnit18FireGraphics(u16 side, u16 loaded)
{
    u16 tile;
    u16 vramOffset;
    u16 destination;

    if (loaded != 3)
    {
        vramOffset = (u16)((side << 13) + (0xA0 << 5));
        tile = (u16)((side << 8) + 0xA0);
        destination = vramOffset;
        CpuFastSet(&gBattleUnit18FireTiles, (void *)(0x06010000 + destination), 0x2C8);
    }
    else
    {
        tile = 0x80;
    }
    gBattleFire[side].muzzleFlashTile = tile;
}

/*
 * Loads the hit effect sprites needed by both sides, records their first tile for each figure
 * and returns the next free tile.
 */
u16 LoadBattleHitEffectGraphics(s32 unitGraphics, s32 weapon, u16 weaponEffect, u16 hitEffectKind)
{
    u16 effectKind[2];
    u16 attackerSide, i, j, tile, size, vram;

    attackerSide = gBattleAttackerSide;
    effectKind[0] = gBattleHitSchedule[0].effectKinds[0];
    effectKind[1] = gBattleHitSchedule[1].effectKinds[0];
    for (j = 0; j <= 4; j++)
    {
        gBattleHitSchedule[attackerSide].hitSpriteTileNumbers[j] = 0x200;
        gBattleHitSchedule[attackerSide ^ 1].hitSpriteTileNumbers[j] = 0x200;
    }
    vram = 0x4000;
    size = gBattleHitEffects[effectKind[attackerSide ^ 1]].tilesSize;
    if (size != 0)
        CpuFastSet(gBattleHitEffects[effectKind[attackerSide ^ 1]].tiles, (void *)0x06014000, size >> 2);
    tile = (size >> 5) + 0x200;
    if (weaponEffect == 2)
    {
        vram += size;
        tile = vram >> 5;
        size = gBattleHitEffects[hitEffectKind].tilesSize;
        if (size != 0)
            CpuFastSet(gBattleHitEffects[hitEffectKind].tiles, (void *)(0x06010000 + vram), size >> 2);
        for (i = 0; i <= 1; i++)
        {
            for (j = 0; j <= 4; j++)
            {
                if (gBattleHitSchedule[i].effectKinds[j] == 2)
                    gBattleHitSchedule[i].hitSpriteTileNumbers[j] = 0x200;
                else
                    gBattleHitSchedule[i].hitSpriteTileNumbers[j] = tile;
            }
        }
        tile = (vram >> 5) + (size >> 5);
    }
    else if (effectKind[attackerSide] != effectKind[attackerSide ^ 1])
    {
        vram += size;
        size = gBattleHitEffects[effectKind[attackerSide]].tilesSize;
        if (size != 0)
            CpuFastSet(gBattleHitEffects[effectKind[attackerSide]].tiles, (void *)(0x06010000 + vram),
                       size >> 2);
        for (j = 0; j <= 4; j++)
            gBattleHitSchedule[attackerSide].hitSpriteTileNumbers[j] = tile;
        tile = (vram >> 5) + (size >> 5);
    }
    return tile;
}

/*
 * Loads the firing effect sprites of a side from its unit graphics index and weapon at the given
 * tile, and returns the next free tile.
 */
u16 LoadBattleFireGraphics(u16 side, u16 unitGraphics, u16 weapon, u16 tile)
{
    u16 vramOffset;
    u16 size;
    void *tiles;

    gBattleFire[side].muzzleFlashTile = tile;
    vramOffset = tile * 32;
    size = gBattleFireGraphics[unitGraphics][weapon].size;
    tiles = gBattleFireGraphics[unitGraphics][weapon].tiles;
    if (size != 0)
        CpuFastSet(tiles, (void *)(0x06010000 + vramOffset), size / 4);
    else
        gBattleFire[side].muzzleFlashTile = size;
    tile += size / 32;
    return tile;
}

/*
 * Loads the projectile sprites of a side in its army's version, if its unit has a projectile and
 * uses its main weapon, and returns the next free tile.
 */
u16 LoadBattleProjectileGraphics(u16 side, u16 unitGraphics, u16 army, u16 weapon, u16 tile)
{
    u16 offset;
    u32 size;
    void *tiles;

    if (gBattleProjectileKinds[unitGraphics] != 0 && weapon == 1)
    {
        gBattleProjectiles[side].tile = tile;
        offset = tile * 32;
        size = gBattleProjectileGraphics[gBattleProjectileKinds[unitGraphics]][army].size;
        tiles = gBattleProjectileGraphics[gBattleProjectileKinds[unitGraphics]][army].tiles;
        if (size != 0)
            CpuFastSet(tiles, (void *)(0x06010000 + offset), size / 4);
        tile += size / 32;
    }
    return tile;
}

/*
 * Loads the impact sprites that go with a unit graphics index and weapon at the given tile, and
 * returns the next free tile.
 */
u16 LoadBattleImpactGraphics(u16 side, u16 unitGraphics, u16 weapon, u16 tile)
{
    u16 vramOffset;
    u16 size;
    void *tiles;

    gBattleImpacts[side].tile = tile;
    vramOffset = tile << 5;
    size = gBattleImpactGraphics[unitGraphics][weapon].size;
    tiles = gBattleImpactGraphics[unitGraphics][weapon].tiles;
    if (size != 0)
        CpuFastSet(tiles, (void *)(0x06010000 + vramOffset), size >> 2);
    tile += size >> 5;
    return tile;
}

/*
 * Loads the sprites of the effect that accompanies moving figures, chosen by the attacker's unit
 * graphics index and shared by both sides, at the given tile; returns the next free tile.
 */
u16 LoadBattleMoveEffectGraphics(u16 unitGraphics, u16 tile)
{
    u16 size;
    s32 offset;
    void *tiles;
    void *dest;

    offset = (s32)gBattleMoveEffects;
    ((struct BattleSideMoveEffects *)offset)[0].firstTile = tile;
    ((struct BattleSideMoveEffects *)offset)[1].firstTile = tile;
    size = gBattleMoveEffectGraphics[unitGraphics].size;
    offset = tile;
    if (offset < 0)
        offset = 0;
    offset = (u16)(offset << 5);
    if (size != 0)
    {
        tiles = gBattleMoveEffectGraphics[unitGraphics].tiles;
        dest = (void *)(0x06010000 + offset);
        offset = size >> 2;
        CpuFastSet(tiles, dest, offset);
    }
    tile += size >> 5;
    return tile;
}
