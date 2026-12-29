/*
 * Combat animation sprites: shots, muzzle flashes, projectiles and impacts.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "sound.h"
#include "lib.h"

#define NO_BATTLE_HIT_SOUND 0xFF

/* Unit numbers of the combat screen, from 0 */
#define BATTLE_UNIT_ANTI_AIR        0x0D
#define BATTLE_UNIT_DIVED_SUBMARINE 0x11
#define BATTLE_UNIT_SUBMARINE       0x17

#define IMPACT_SPREAD_COUNT 3 /* vertical offsets used in turn by the impacts of a side */

/* The two words of a sprite attribute, passed by value to SetSpriteTaskAttributes. */
struct BattleSpriteAttributes
{
    u32 attr0;
    u32 attr1;
};

/* One OAM entry of a battle sprite. */
struct OamData
{
    u32 y : 8;
    u32 affineEnable : 1;
    u32 doubleSize : 1;
    u32 objMode : 2;
    u32 mosaic : 1;
    u32 bpp : 1;
    u32 shape : 2;
    u32 x : 9;
    u32 matrixNum : 3;
    u32 hFlip : 1;
    u32 vFlip : 1;
    u32 size : 2;
    u32 tileNum : 10;
    s32 priority : 2;
    u16 paletteNum : 4;
    u16 affineParam;
};

/* One entry of the vertical spread table of impact sprites. */
struct BattleImpactSpreadEntry
{
    u16 unk00;
    u16 unk02;
    u16 y;
    u16 unk06;
};

extern s16 gBattleHitSounds[];
extern struct BattleShotOffset gBattleShotOffsets[][5];
extern u8 gMuzzleFlashScript[];
extern u8 gBattleProjectileScript[];
extern s16 gBattleProjectileX[][44];
extern void (*gMuzzleFlashPlacers[])(u16, u16);
extern u8 *gMuzzleFlashOffsetTables[];
extern s16 gLargeUnitSecondWeaponFlashX[];
extern u16 gBattleImpactScriptIndices[];
extern void *gBattleImpactScripts[];
extern u16 gBattleImpactPriorities[];
extern u16 gBattleImpactBaseX[];
extern u16 gBattleImpactUnitOffsetsX[][4];

/* View of gBattleProgressFlags as a 32-bit word, matching the original flags. */
struct BattleProgressFlags
{
    u32 attackerShotsDone : 1;
    u32 unk1 : 2;
    u32 defenderShotsDone : 1;
    u32 rest : 28;
};

/*
 * Stops sounds 0x3B and 0x3C, then plays the hit sound of the current hit of a side, or the given
 * default sound when the hit sound table has none.
 */
void PlayBattleHitSound(u16 side, u16 defaultSound)
{
    if (gBattleHitSounds[gBattleHitSchedule[side].effectKinds[gBattleHitSchedule[side].nextHit]]
        == NO_BATTLE_HIT_SOUND)
    {
        m4aSongNumStop(0x3B);
        m4aSongNumStop(0x3C);
        StartSoundEffect(defaultSound);
        return;
    }
    m4aSongNumStop(0x3B);
    m4aSongNumStop(0x3C);
    StartSoundEffect(
        gBattleHitSounds[gBattleHitSchedule[side].effectKinds[gBattleHitSchedule[side].nextHit]]);
}

/*
 * Places a sprite of a side at a position relative to the battle screen, removing the scroll of
 * the side. Horizontal scroll is ignored for some unit classes.
 */
void SetBattleEffectPosition(u16 side, s16 task, s16 x, s16 y)
{
    u16 *scrollX;
    u16 *scrollY;
    s16 screenX;
    struct BattleUnitInfo *unitInfo;
    struct BattleUnitInfo *unitInfoBase;

    scrollX = gBattleScrollXPointers[side];
    scrollY = gBattleScrollYPointers[side];
    screenX = *scrollX;
    unitInfoBase = gBattleUnitInfo;
    unitInfo = &unitInfoBase[gBattleSides[side][SIDE_UNIT_TYPE]];
    if (unitInfo->targetHitEffect == 3)
        screenX = 0;
    if (unitInfo->movementClass == 2)
        screenX = 0;
    SetSpriteTaskPosition(task, x - screenX, y - *scrollY);
}

/*
 * Creates the muzzle flash of a figure and, when its unit uses a projectile with weapon 1, the
 * projectile sprite.
 */
void CreateBattleShotSprites(u16 side, u16 figure)
{
    u16 priority;
    int projectilePriority;

    gBattleSpriteSide = side;
    gBattleSpriteFigure = figure;
    priority = gBattleFigureDrawOrder[side][figure] * 7 + 2;
    if (gBattleFire[side].muzzleFlashTile != 0)
    {
        gBattleFire[side].muzzleFlashTasks[figure] =
            CreateSpriteTask(gMuzzleFlashScript, 1, gMuzzleFlashAnimations[side].animationScript,
                             gMuzzleFlashAnimations[side].frameTable, priority);
    }
    if (gBattleProjectileKinds[gBattleSides[side][SIDE_UNIT_TYPE]] != 0
        && gBattleSides[side][SIDE_WEAPON] == 1)
    {
        projectilePriority = gBattleFigureDrawOrder[side][figure] * 7 + 5;
        gBattleProjectiles[side].spriteTasks[figure] =
            CreateSpriteTask(gBattleProjectileScript, 1, gBattleProjectiles[side].animation,
                             gBattleProjectiles[side].frameTable, projectilePriority);
    }
}

/*
 * Setup of a projectile sprite: flip, palette, tile, transparency for submarines, and starting
 * position relative to its firing figure.
 */
void InitBattleProjectileSprite(void)
{
    struct OamData oam;
    s16 shotX;
    s16 shotY;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.battleSprite.counter = 0;
    gTasks[gCurrentTask].work.battleSprite.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.battleSprite.figure = gBattleSpriteFigure;
    oam.hFlip = gBattleSpriteSide ^ 1;
    oam.paletteNum = 8;
    oam.tileNum = gBattleProjectiles[gBattleSpriteSide].tile;
    oam.objMode = 0;
    if (gBattleUnitInfo[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]].movementClass == 2)
    {
        if (gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE] == BATTLE_UNIT_SUBMARINE
            || gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE] == BATTLE_UNIT_DIVED_SUBMARINE)
        {
            ResetBlendRegisters();
            gBlendCnt.effect = 1;
            gBlendCnt.secondTargetSprites = 1;
            gBlendCnt.secondTargetBg2 = 1;
            gBlendCnt.secondTargetBg3 = 1;
            gBlendWeightA = 0xf;
            gBlendWeightB = 0xa;
            oam.objMode = 1;
        }
    }
    ((u8 *)&oam)[5] |= 0xc;
    ((void (*)(s16, struct BattleSpriteAttributes))SetSpriteTaskAttributes)(
        gCurrentTask, *(struct BattleSpriteAttributes *)&oam);

    shotX = gBattleShotOffsets[gBattleSideUnitTypes[gBattleSpriteSide][0]]
                              [gBattleFire[gBattleSpriteSide].currentShot]
                                  .x[gBattleSpriteSide];
    if (gBattleSpriteSide != 0)
        shotX = -shotX;
    shotY = gBattleShotOffsets[gBattleSideUnitTypes[gBattleSpriteSide][0]]
                              [gBattleFire[gBattleSpriteSide].currentShot]
                                  .y;
    gBattleProjectiles[gBattleSpriteSide].x[gBattleSpriteFigure] =
        shotX
        + (gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x
           + gBattleProjectileStats
                 [gBattleProjectileKinds[gBattleUnitInfo[gBattleSideUnitTypes[gBattleSpriteSide][0]]
                                             .graphicsIndex]]
                     .startOffsetX[gBattleSpriteSide]);
    gBattleProjectiles[gBattleSpriteSide].y[gBattleSpriteFigure] =
        shotY
        + (gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y
           + gBattleProjectileStats
                 [gBattleProjectileKinds[gBattleUnitInfo[gBattleSideUnitTypes[gBattleSpriteSide][0]]
                                             .graphicsIndex]]
                     .startOffsetY);
    SetBattleEffectPosition(gBattleSpriteSide, gCurrentTask,
                            gBattleProjectiles[gBattleSpriteSide].x[gBattleSpriteFigure],
                            gBattleProjectiles[gBattleSpriteSide].y[gBattleSpriteFigure]);
}

/*
 * After a start delay, accelerates and moves a projectile each frame, and ends it once it passes
 * its horizontal or vertical limit.
 */
void UpdateBattleProjectileSprite(void)
{
    struct BattleSpriteAttributes p;
    u16 sideCopy, figureCopy, side, figure;

    side = gTasks[gCurrentTask].work.battleSprite.side;
    sideCopy = side;
    figure = gTasks[gCurrentTask].work.battleSprite.figure;
    figureCopy = figure;

    gCurrentBattleProjectile[0] = gTasks[gCurrentTask].work.battleSprite.side;
    gCurrentBattleProjectile[1] = gTasks[gCurrentTask].work.battleSprite.figure;

    gTasks[gCurrentTask].work.battleSprite.counter++;

    if (gTasks[gCurrentTask].work.battleSprite.counter > gBattleProjectiles[side].startDelay)
    {
        if (gCurrentBattleProjectile[1] == 1)
            gCurrentBattleProjectile[1] = 1;

        ReadSpriteTaskAttributes(gCurrentTask, &p);
        ((u8 *)&p)[5] |= 0xC;
        ((void (*)(s16, struct BattleSpriteAttributes))SetSpriteTaskAttributes)(gCurrentTask, p);

        gBattleProjectiles[side].speedX[figure] += gBattleProjectiles[side].accelerationX[figure];
        gBattleProjectileX[side][figure] += gBattleProjectiles[side].speedX[figure] >> 8;
        gBattleProjectiles[side].speedY[figure] += gBattleProjectiles[side].accelerationY[figure];
        gBattleProjectiles[side].y[figure] += gBattleProjectiles[side].speedY[figure] >> 8;

        SetBattleEffectPosition(side, gCurrentTask, gBattleProjectileX[side][figure],
                                gBattleProjectiles[side].y[figure]);

        if (side == 0)
        {
            if (gBattleProjectileX[0][figure] < gBattleProjectiles[0].limitX
                && gBattleProjectiles[0].y[figure] < gBattleProjectiles[0].limitY)
                return;
            FinishBattleProjectile(0, figure, gCurrentTask);
        }
        else
        {
            if (gBattleProjectileX[side][figure] > gBattleProjectiles[side].limitX
                && gBattleProjectiles[side].y[figure] < gBattleProjectiles[side].limitY)
                return;
            FinishBattleProjectile(sideCopy, figureCopy, gCurrentTask);
        }
    }
}

/*
 * Ends the projectile of a figure of a side: raises the attacker's or defender's shots-done flag
 * if the figure's field 0x1A is zero, and ends the given sprite task if it is active.
 */
void FinishBattleProjectile(u16 side, u16 figure, s16 task)
{
    if (gBattleFigures[side].figures[figure].finishOrder == 0)
    {
        if (side == gBattleAttackerSide)
            gBattleProgressFlags |= 1;
        else
            gBattleProgressFlags |= 8;
    }
    if (task != -1 && (IsTaskActive(task) << 0x18) != 0)
        EndTask(task);
}

/* Returns the 16-bit sum of its two arguments. */
u16 AddHalfwords(u16 a, u16 b)
{
    return a + b;
}

/*
 * Setup of a muzzle flash sprite: side, figure, flip, palette, tiles and priority, then places it
 * with the function for the unit's formation kind.
 */
void InitMuzzleFlashSprite(void)
{
    struct OamData oam;
    void (*callback)(u16, u16);

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.battleSprite.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.battleSprite.figure = gBattleSpriteFigure;
    oam.hFlip = gBattleSpriteSide ^ 1;
    oam.paletteNum = 8;
    oam.tileNum = gBattleFire[gBattleSpriteSide].muzzleFlashTile;
    oam.priority = gBattleSpritePrioritiesBySide[gBattleSpriteSide * 2 + gBattleAttackerSide];
    ((void (*)(s16, struct BattleSpriteAttributes))SetSpriteTaskAttributes)(
        gCurrentTask, *(struct BattleSpriteAttributes *)&oam);
    callback =
        gMuzzleFlashPlacers[gBattleUnitInfo[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]].formationKind];
    callback(gBattleSpriteSide, gBattleSpriteFigure);
}

/*
 * Follows the muzzle flash animation: triggers the side's recoil at cue 2, increments a counter of
 * the side at cue 3, and at cue 1 raises the shots-done flag if the side has no projectile and the
 * figure's field 0x1A is zero.
 */
void UpdateMuzzleFlashSprite(void)
{
    u16 side = gTasks[gCurrentTask].work.battleSprite.side;
    u16 figure = gTasks[gCurrentTask].work.battleSprite.figure;
    u16 result = TakeSpriteTaskAnimationSignal(gCurrentTask);
    u16 flag = result;

    if (result == 2)
        gBattleRecoil[side].isActive = 1;
    if (result == 3)
        gBattleFire[side].shotsSinceSound++;
    if (gBattleProjectiles[side].tile == 0 && flag == 1)
    {
        if (gBattleFigures[side].figures[figure].finishOrder == 0)
        {
            if (side == gBattleAttackerSide)
                gBattleProgressFlags |= 1;
            else
                gBattleProgressFlags |= 8;
        }
    }
}

/*
 * Places the muzzle flash of a figure of a side at its gun, using offsets by unit type, weapon
 * and CO sprite style.
 */
void PlaceFigureMuzzleFlash(u16 side, u16 figure)
{
    u8 *base;
    u16 *p;
    s16 x, y;

    base = gMuzzleFlashOffsetTables[gBattleFire[side].aimVariant];
    p = (u16 *)((gBattleSides[side][SIDE_UNIT_TYPE] * 0x30 + (u32)base)
                + (gCoBattleSpriteStyle[gBattleSides[gBattleSpriteSide][SIDE_CO]] * 4
                   + gBattleSides[side][SIDE_WEAPON] * 0x10));
    x = p[0];
    y = p[1];
    if (side != 0)
        x = -x;
    SetBattleEffectPosition(side, gCurrentTask, x + (s16)gBattleFigures[side].figures[figure].x,
                            (s16)(y + (s16)gBattleFigures[side].figures[figure].y));
}

/*
 * Places the muzzle flash of a unit of formation kind 1 (shown as one large figure) relative to
 * figure 0 of a side, adding the offset of the current shot, or a fixed horizontal offset for
 * weapon 2.
 */
void PlaceLargeUnitMuzzleFlash(u16 side)
{
    u8 *base;
    u16 *p;
    s16 x, y, dx, dy;

    base = gMuzzleFlashOffsetTables[gBattleFire[side].aimVariant];
    dx = gBattleShotOffsets[gBattleSides[side][SIDE_UNIT_TYPE]][gBattleFire[side].currentShot].x[side];
    dy = gBattleShotOffsets[gBattleSides[side][SIDE_UNIT_TYPE]][gBattleFire[side].currentShot].y;
    p = (u16 *)((gBattleSides[side][SIDE_UNIT_TYPE] * 0x30 + (u32)base)
                + (gCoBattleSpriteStyle[gBattleSides[gBattleSpriteSide][SIDE_CO]] * 4
                   + gBattleSides[side][SIDE_WEAPON] * 0x10));
    x = p[0];
    y = p[1];
    if (gBattleSides[side][SIDE_WEAPON] == 2)
    {
        x += gLargeUnitSecondWeaponFlashX[side];
    }
    else
    {
        x += dx;
        y += dy;
    }
    SetBattleEffectPosition(side, gCurrentTask, x + (s16)gBattleFigures[side].figures[0].x,
                            (s16)(y + (s16)gBattleFigures[side].figures[0].y));
}

/*
 * Creates the impact sprite on a figure of a side, with the kind chosen by the opposing unit and
 * its weapon.
 */
void CreateBattleImpactSprite(u16 side, u16 figure)
{
    u16 priority;
    u16 index;

    gBattleSpriteSide = side;
    gBattleSpriteFigure = figure;
    priority = gBattleFigureDrawOrder[side][figure] * 7 + 1;
    index =
        gBattleImpactScriptIndices[gBattleSides[side ^ 1][SIDE_WEAPON]
                                   * gBattleUnitInfo[gBattleSides[side ^ 1][SIDE_UNIT_TYPE]].usesTimingKind3];
    gBattleImpacts[side].tasks[gBattleImpacts[side].nextImpact - 1] =
        CreateSpriteTask(gBattleImpactScripts[index], 1, gBattleImpactAnimations[side ^ 1].animation,
                         gBattleImpactAnimations[side ^ 1].frameTable, priority);
}

/*
 * Setup of an impact sprite: palette, tiles and priority, marks the struck figure, plays the
 * impact sound for weapon 1 and places the sprite with a varying vertical offset.
 */
void InitBattleImpactSprite(void)
{
    struct OamData oam;
    u16 x;
    u16 y;
    struct BattleImpactSpreadEntry *spread;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gBattleImpacts[gBattleSpriteSide].isStruck[gBattleImpacts[gBattleSpriteSide].nextImpact - 1] = 1;
    gTasks[gCurrentTask].work.battleSprite.impactIndex = gBattleImpacts[gBattleSpriteSide].nextImpact - 1;
    gTasks[gCurrentTask].work.battleSprite.counter = 0;
    gTasks[gCurrentTask].work.battleSprite.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.battleSprite.figure = gBattleSpriteFigure;
    oam.priority =
        gBattleImpactPriorities[((struct BattleProgressFlags *)&gBattleProgressFlags)->attackerShotsDone
                                + ((struct BattleProgressFlags *)&gBattleProgressFlags)->defenderShotsDone];
    oam.hFlip = gBattleSpriteSide;
    oam.paletteNum = 8;
    oam.tileNum = gBattleImpacts[gBattleSpriteSide ^ 1].tile;
    ((void (*)(s16, struct BattleSpriteAttributes))SetSpriteTaskAttributes)(
        gCurrentTask, *(struct BattleSpriteAttributes *)&oam);
    if (gBattleUnitInfo[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]].formationKind == 0)
        gBattleImpacts[gBattleSpriteSide].isStruck[gBattleSpriteFigure] = 1;
    else
        gBattleImpacts[gBattleSpriteSide].isStruck[gBattleMainFigure[gBattleSpriteSide]] = 1;
    if (gBattleSides[gBattleSpriteSide ^ 1][SIDE_WEAPON] == 1)
    {
        if (gBattleSides[gBattleSpriteSide ^ 1][SIDE_UNIT_TYPE] == BATTLE_UNIT_ANTI_AIR)
            StartSoundEffect(gBattleImpactSounds[1][gBattleImpacts[gBattleSpriteSide].impactSoundCount & 1]);
        else
            StartSoundEffect(gBattleImpactSounds[gBattleSides[gBattleSpriteSide ^ 1][SIDE_WEAPON] - 1]
                                                [gBattleImpacts[gBattleSpriteSide].impactSoundCount & 1]);
        gBattleImpacts[gBattleSpriteSide].impactSoundCount++;
    }
    x = gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x
        + gBattleImpactBaseX[gBattleSpriteSide]
        + gBattleImpactUnitOffsetsX[gBattleUnitInfo[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]]
                                        .targetHitEffect][gBattleSpriteSide];
    spread = (struct BattleImpactSpreadEntry *)gBattleImpactSpread;
    y = gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y
        + spread[gBattleImpacts[gBattleSpriteSide].spreadStep].y - 8;
    gBattleImpacts[gBattleSpriteSide].spreadStep++;
    if (gBattleImpacts[gBattleSpriteSide].spreadStep == IMPACT_SPREAD_COUNT)
        gBattleImpacts[gBattleSpriteSide].spreadStep = 0;
    SetBattleEffectPosition(gBattleSpriteSide, gCurrentTask, x, y);
}

/*
 * Per-frame task of an impact sprite: advances a counter every four frames when the firing weapon
 * is 2, removes the sprite if the figure is destroyed and its unit is of movement class 1, and
 * checks for the end of the animation.
 */
void UpdateBattleImpactSprite(void)
{
    u16 side;
    u16 figure;

    side = gTasks[gCurrentTask].work.battleSprite.side;
    figure = gTasks[gCurrentTask].work.battleSprite.figure;
    gTasks[gCurrentTask].work.battleSprite.counter++;
    if (gBattleSides[side ^ 1][SIDE_WEAPON] == 2)
    {
        if (gTasks[gCurrentTask].work.battleSprite.counter > 3)
        {
            gTasks[gCurrentTask].work.battleSprite.counter = 0;
            gBattleImpacts[gBattleSpriteSide].impactsSinceSound++;
        }
    }
    if (gBattleFigures[side].figures[figure].hpBefore == 0)
    {
        if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].movementClass == 1)
            EndTask(gCurrentTask);
    }
    CheckAttackerImpactFinished(side, figure, gCurrentTask);
}

/*
 * When the impact animation of a sprite task signals its end on a figure of a side, sets the
 * attacker's hits-done flag if that side is the attacker and the figure's field 0x1A is zero.
 */
void CheckAttackerImpactFinished(u16 side, u16 figure, s16 task)
{
    if (((u16 (*)(s16))TakeSpriteTaskAnimationSignal)(task) == 1)
    {
        if (gBattleFigures[side].figures[figure].finishOrder == 0)
        {
            if (side == gBattleAttackerSide)
                gBattleProgressFlags |= 0x40;
        }
    }
}
