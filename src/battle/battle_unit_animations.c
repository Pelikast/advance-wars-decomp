/*
 * Battle animation setup shared by both sides of the combat screen: unit sprites and
 * animations, firing, impact and projectile graphics, move effects and figure motion.
 */

#include "system.h"
#include "battle.h"

#define FOOT_UNIT_COUNT           2 /* battle unit numbers 0 and 1 are the foot units */
#define MOUNTAIN_FOOT_UNIT_OFFSET 0x18
#define RIVER_FOOT_UNIT_OFFSET    0x1A
#define SPECIAL_WEAPON_UNIT       0xD  /* its weapon variant depends on the aim variant */
#define HP_BASED_FIRE_UNIT        0x15 /* its firing animation is chosen from its HP */

/* Compressed tiles and the second pointer of one weapon variant of a battle unit. */
struct BattleUnitTileSet
{
    u8 *graphics;
    void *unk04;
};

/* Animations of one weapon variant of a battle unit sprite set. */
struct BattleUnitAnimationSet
{
    void *frameTable;
    void *idleAnimation;
    void *movingAnimation;
    void *stoppingAnimation;
    void *firingAnimations[3];
    void *destroyedAnimation;
};

/* Sprite set of one battle unit type for one army, by tile set and weapon variant. */
struct BattleUnitSpriteSet
{
    struct BattleUnitTileSet tileSets[3];
    void *unk18;
    struct BattleUnitAnimationSet animations[3];
};

extern u16 gBattleAimVariants[][4];
extern u16 gBattleFootUnitTerrainClass[];
extern struct BattleUnitSpriteSet *gBattleUnitSpriteSets[][5];
extern u8 *gBattleUnitTileBuffers[];
extern void *gHpBasedFireAnimations[][5];
extern u8 gHpToAnimationStep[];

#define BATTLE_SIDE_COUNT   2
#define BATTLE_FIGURE_COUNT 5

/* Pixel delta of a 16-bit value with 8 fractional bits, sign-extended. */
#define FIXED_POINT_TO_PIXELS(speed) (((s32)((speed) << 16)) >> 24)

/*
 * Chooses and unpacks the sprites, animations, projectile and effect data of both fighting
 * units from their battle type, weapon, terrain, army and CO.
 */
void LoadBattleUnitAnimations(void)
{
    u16 graphicsIndex[BATTLE_SIDE_COUNT];
    u16 weaponVariant[BATTLE_SIDE_COUNT];
    u16 army[BATTLE_SIDE_COUNT];
    u16 unitType[BATTLE_SIDE_COUNT];
    u16 terrainClass[BATTLE_SIDE_COUNT];
    u16 aimVariant[BATTLE_SIDE_COUNT];
    u16 terrain[BATTLE_SIDE_COUNT];
    u16 co[BATTLE_SIDE_COUNT];
    u16 i, j;
    struct BattleUnitSpriteSet *spriteSet;
    u8 *tileBuffer;

    for (i = 0; i < BATTLE_SIDE_COUNT; i++)
    {
        graphicsIndex[i] = gBattleUnitInfo[gBattleSides[i][SIDE_UNIT_TYPE]].graphicsIndex;
        weaponVariant[i] = gBattleSides[i][SIDE_WEAPON];
        army[i] = gBattleSides[i][SIDE_ARMY];
        unitType[i] = gBattleSides[i][SIDE_UNIT_TYPE];
        terrain[i] = gBattleSides[i][SIDE_TERRAIN];
        co[i] = gBattleSides[i][SIDE_CO];
        terrainClass[i] = gBattleUnitInfo[unitType[i]].movementClass;
        if (unitType[i] < FOOT_UNIT_COUNT)
        {
            terrainClass[i] = gBattleFootUnitTerrainClass[terrain[i]];
            if (terrain[i] == TERRAIN_MOUNTAIN)
                unitType[i] += MOUNTAIN_FOOT_UNIT_OFFSET;
            if (terrain[i] == TERRAIN_RIVER)
                unitType[i] += RIVER_FOOT_UNIT_OFFSET;
        }
    }
    aimVariant[0] = gBattleAimVariants[terrainClass[0]][terrainClass[1]];
    aimVariant[1] = gBattleAimVariants[terrainClass[1]][terrainClass[0]];
    gBattleFire[0].aimVariant = aimVariant[0];
    gBattleFire[1].aimVariant = aimVariant[1];
    weaponVariant[0] = GetBattleWeaponVariant(unitType[0], aimVariant[0], weaponVariant[0]);
    weaponVariant[1] = GetBattleWeaponVariant(unitType[1], aimVariant[1], weaponVariant[1]);
    for (i = 0; i < BATTLE_SIDE_COUNT; i++)
    {
        spriteSet = gBattleUnitSpriteSets[unitType[i]][gCoBattleSpriteStyle[co[i]]];
        gBattleUnitAnimations[i].frameTable = spriteSet->animations[weaponVariant[i]].frameTable;
        gBattleUnitAnimations[i].idleAnimation = spriteSet->animations[weaponVariant[i]].idleAnimation;
        gBattleUnitAnimations[i].movingAnimation = spriteSet->animations[weaponVariant[i]].movingAnimation;
        gBattleUnitAnimations[i].stoppingAnimation =
            spriteSet->animations[weaponVariant[i]].stoppingAnimation;
        gBattleUnitAnimations[i].firingAnimation =
            spriteSet->animations[weaponVariant[i]].firingAnimations[aimVariant[i]];
        gBattleUnitAnimations[i].destroyedAnimation =
            spriteSet->animations[weaponVariant[i]].destroyedAnimation;
        Decompress(spriteSet->tileSets[weaponVariant[i]].graphics, gBattleUnitTileBuffers[i]);
        tileBuffer = gBattleUnitTileBuffers[i];
        gBattleUnitAnimations[i].tiles[0] = tileBuffer;
        gBattleUnitAnimations[i].tiles[1] = gBattleUnitTileBuffers[i];
        gMuzzleFlashAnimations[i].animationScript =
            gBattleFireGraphics[graphicsIndex[i]][weaponVariant[i]].animations[aimVariant[i]];
        gMuzzleFlashAnimations[i].frameTable =
            gBattleFireGraphics[graphicsIndex[i]][weaponVariant[i]].frameTable;
        gBattleImpactAnimations[i].animation =
            gBattleImpactGraphics[graphicsIndex[i]][weaponVariant[i]].animations[aimVariant[i]];
        gBattleImpactAnimations[i].frameTable =
            gBattleImpactGraphics[graphicsIndex[i]][weaponVariant[i]].frameTable;
        gBattleProjectiles[i].animation =
            gBattleProjectileGraphics[gBattleProjectileKinds[graphicsIndex[i]]][army[i]].animation;
        gBattleProjectiles[i].frameTable =
            gBattleProjectileGraphics[gBattleProjectileKinds[graphicsIndex[i]]][army[i]].frameTable;
        gBattleProjectiles[i].startDelay =
            gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[i]]].startDelay;
        gBattleProjectiles[i].limitX =
            gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[i]]].limitX[i];
        gBattleProjectiles[i].limitY =
            gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[i]]].limitY;
        gBattleMoveEffects[i].firstAnimation = gBattleMoveEffectGraphics[graphicsIndex[i]].firstAnimation;
        gBattleMoveEffects[i].secondAnimation = gBattleMoveEffectGraphics[graphicsIndex[i]].secondAnimation;
        gBattleMoveEffects[i].frameTable = gBattleMoveEffectGraphics[graphicsIndex[i]].frameTable;
    }
    for (j = 0; j < BATTLE_FIGURE_COUNT; j++)
    {
        gBattleProjectiles[0].speedX[j] =
            gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[0]]].speedX;
        gBattleProjectiles[0].accelerationX[j] =
            gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[0]]].accelerationX;
        gBattleProjectiles[0].speedY[j] =
            gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[0]]].speedY;
        gBattleProjectiles[0].accelerationY[j] =
            gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[0]]].accelerationY;
        gBattleProjectiles[1].speedX[j] =
            -gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[1]]].speedX;
        gBattleProjectiles[1].accelerationX[j] =
            -gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[1]]].accelerationX;
        gBattleProjectiles[1].speedY[j] =
            gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[1]]].speedY;
        gBattleProjectiles[1].accelerationY[j] =
            gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[1]]].accelerationY;
        gBattleImpacts[1].speedX[j] =
            gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[0]]].impactSpeedX;
        gBattleImpacts[1].accelerationX[j] =
            gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[0]]].impactAccelerationX;
        gBattleImpacts[1].speedY[j] =
            gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[0]]].impactSpeedY;
        gBattleImpacts[1].accelerationY[j] =
            gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[0]]].impactAccelerationY;
        gBattleImpacts[0].speedX[j] =
            -gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[1]]].impactSpeedX;
        gBattleImpacts[0].accelerationX[j] =
            -gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[1]]].impactAccelerationX;
        gBattleImpacts[0].speedY[j] =
            gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[1]]].impactSpeedY;
        gBattleImpacts[0].accelerationY[j] =
            gBattleProjectileStats[gBattleProjectileKinds[graphicsIndex[1]]].impactAccelerationY;
    }
    SetHpBasedFireAnimation(0, unitType[0], weaponVariant[0]);
    SetHpBasedFireAnimation(1, unitType[1], weaponVariant[1]);
}

/*
 * Returns the weapon animation index given, except for the special unit, which uses 1 or 2
 * depending on the aim variant.
 */
u16 GetBattleWeaponVariant(u16 unitType, u16 aimVariant, u16 weaponVariant)
{
    u16 weaponAnimation;

    weaponAnimation = weaponVariant;
    if (unitType == SPECIAL_WEAPON_UNIT)
    {
        weaponAnimation = 2;
        if (aimVariant == 1)
        {
            weaponAnimation = 1;
        }
    }
    return weaponAnimation;
}

/*
 * For the unit with an HP-dependent firing animation using weapon 1, replaces the firing
 * animation of the given side with one chosen from its HP: current HP for the attacker,
 * HP after the attack for the other side.
 */
void SetHpBasedFireAnimation(u16 side, u16 unitType, u16 weapon)
{
    if (unitType == HP_BASED_FIRE_UNIT && weapon == 1)
    {
        if (side == gBattleAttackerSide)
            gBattleUnitAnimations[side].firingAnimation =
                gHpBasedFireAnimations[0][gHpToAnimationStep[gBattleSides[side][SIDE_HP]]];
        else
            gBattleUnitAnimations[side].firingAnimation =
                gHpBasedFireAnimations[gBattleSides[side][SIDE_ARMY]]
                                      [gHpToAnimationStep[gBattleSides[side][SIDE_FINAL_HP]]];
    }
}

/*
 * Sets the speed, acceleration and duration of one figure; the motion holds the side,
 * figure, speed, acceleration and number of frames.
 */
void SetBattleFigureMotion(struct BattleFigureMotion *motion)
{
    u16 duration;

    gBattleFigures[motion->side].figures[motion->figure].speedX = motion->speedX;
    gBattleFigures[motion->side].figures[motion->figure].accelerationX = motion->accelerationX;
    gBattleFigures[motion->side].figures[motion->figure].speedY = motion->speedY;
    gBattleFigures[motion->side].figures[motion->figure].accelerationY = motion->accelerationY;
    duration = motion->frameCount;
    gBattleFigures[motion->side].figures[motion->figure].motionDuration = duration;
}

/*
 * Advances the given figure of the given side by one frame: applies acceleration to speed
 * and speed to position, until its duration is over.
 */
void MoveBattleFigure(u16 side, u16 figure)
{
    u8 *figures;
    u32 figureOffset;
    struct BattleFigure *battleFigure;
    u16 frame;
    u32 speed;

    figures = (u8 *)gBattleFigures;
    figureOffset = figure * sizeof(struct BattleFigure) + side * sizeof(struct BattleSideFigures);
    battleFigure = (struct BattleFigure *)(figures + figureOffset);
    frame = battleFigure->motionFrame;
    if (frame != battleFigure->motionDuration)
    {
        battleFigure->motionFrame = (u16)(frame + 1);
        speed = battleFigure->accelerationX;
        speed = battleFigure->speedX + speed;
        battleFigure->speedX = speed;
        speed = (s16)FIXED_POINT_TO_PIXELS(speed);
        speed = battleFigure->x + speed;
        battleFigure->x = speed;
        speed = battleFigure->accelerationY;
        speed = battleFigure->speedY + speed;
        battleFigure->speedY = speed;
        speed = FIXED_POINT_TO_PIXELS(speed);
        speed = battleFigure->y + speed;
        battleFigure->y = speed;
    }
}
