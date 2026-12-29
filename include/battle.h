#ifndef BATTLE_H
#define BATTLE_H

/* Battles: damage calculation and the combat animation. */

#include "constants.h"

struct BattleOamRawAttributes;
struct BattleSpriteEntry;
struct CellPosition;
struct TaskCommand;
struct Unit;

/*
 * Settings of one side of the combat screen (0x10 bytes, entry 0 = left, entry 1 = right): army, unit,
 * weapon, terrain, CO, HP before and after the attack, terrain defense.
 */
struct BattleSide
{
    /* 0x00 */ u16 army; /* 0 = first army; replaced by the number of the army graphics when the animation is prepared */
    /* 0x02 */ u16 unitType; /* unit number of the combat screen, from 0, not the type of struct Unit; 0x11 = dived Submarine, 0x15 = probably Cruiser, 0x17 = Submarine */
    /* 0x04 */ u16 weapon; /* weapon number of the combat screen, index in the attack kinds of the unit */
    /* 0x06 */ u16 terrain; /* low 5 bits = terrain type, high 3 bits = owner; the owner is removed when the animation is prepared */
    /* 0x08 */ u16 co; /* CO number */
    /* 0x0a */ u16 hp; /* current HP, 0 to 100, converted to 0 to 10 when the animation is prepared */
    /* 0x0c */ u16 finalHp; /* HP after the attack, converted like hp */
    /* 0x0e */ u16 terrainDefense; /* defense given by the terrain */
};

/* One figure of a combat side */
struct BattleFigure
{
    /* 0x00 */ u8 hpBefore; /* HP of the figure before the attack, 0 to 2 */
    /* 0x01 */ u8 hpAfter; /* HP of the figure after the attack, 0 to 2 */
    /* 0x02 */ u8 unk02; /* 0 at the start */
    /* 0x03 */ u8 filler03[1];
    /* 0x04 */ u16 baseX; /* position before scrolling, from the figure position table */
    /* 0x06 */ u16 baseY; /* 0 at the start */
    /* 0x08 */ u16 x; /* pixels; sometimes read as s16 */
    /* 0x0a */ u16 y; /* pixels; sometimes read as s16 */
    /* 0x0c */ u16 speedX; /* pixels per frame, signed value with 8 fractional bits */
    /* 0x0e */ u16 speedY; /* pixels per frame, signed value with 8 fractional bits */
    /* 0x10 */ u16 accelerationX; /* added to speedX each frame */
    /* 0x12 */ u16 accelerationY; /* added to speedY each frame */
    /* 0x14 */ u16 motionFrame; /* frames of the motion already done */
    /* 0x16 */ u16 motionDuration; /* the motion stops when motionFrame reaches it */
    /* 0x18 */ s16 spriteTask; /* number of the sprite task of the figure, -1 = none */
    /* 0x1a */ u16 finishOrder; /* from a table by unit HP, side and figure; 0 = the figure whose shot or impact ends the phase */
    /* 0x1c */ u16 willBeDestroyed; /* 1 = destroyed by the hit in progress, 0 at the start */
    /* 0x1e */ u16 shotsFired; /* 0 at the start */
    /* 0x20 */ u16 destructionTimer; /* large units only */
    /* 0x22 */ u16 destructionEffectIndex; /* index of the next explosion of a large unit */
};

struct BattleSideFigures
{
    /* 0x00 */ struct BattleFigure figures[5]; /* large units use figure 0 for their main sprite */
};

/*
 * Combat animation properties of one unit type (0x14 bytes, indexed by the type of a unit): graphics,
 * movement class, formation, hit effects and sprite size.
 */
struct BattleUnitInfo
{
    /* 0x00 */ u16 graphicsIndex; /* index in the tables of combat graphics, projectiles and figure positions */
    /* 0x02 */ u16 movementClass; /* 2 = always shown on battle terrain 7, without horizontal scroll for its effects (probably ships) */
    /* 0x04 */ u16 formationKind; /* 1 = the figures use their own table, read with the HP before the attack for the attacker and after it for the defender */
    /* 0x06 */ u16 weapon1HitEffect; /* hit effect caused by this unit with weapon 1, 0 = use targetHitEffect of the opponent */
    /* 0x08 */ u16 targetHitEffect; /* hit effect shown when this unit is struck; 3 = also always shown on battle terrain 0x14 (probably aircraft) */
    /* 0x0a */ u16 weaponKinds[3]; /* by weapon number, selects the hit effect graphics; 2 = the effects of the opponent are not loaded; length deduced from the space available */
    /* 0x10 */ u16 usesTimingKind3; /* 1 = the attack follows timing kind 3 and another table of figures, when formationKind is not 1 */
    /* 0x12 */ u16 tilesPerFigure; /* distance between the first sprite tiles of two figures */
};

/*
 * Shots of one side of the combat animation (0x28 bytes, two sides): muzzle flash sprites, order in which
 * the figures fire, and progress of the shots and their sounds.
 */
struct BattleFire
{
    /* 0x00 */ u16 muzzleFlashTile; /* first tile of the muzzle flash, 0 = no muzzle flash */
    /* 0x02 */ s16 muzzleFlashTasks[5]; /* sprite task of the muzzle flash of each figure, -1 = none */
    /* 0x0c */ u16 firingOrder[6]; /* figure that fires each shot, 0xFF = no shot */
    /* 0x18 */ u16 currentShot; /* number of the current shot, index in firingOrder */
    /* 0x1a */ u8 fireSoundCount; /* fire sounds already played */
    /* 0x1b */ u8 shotsSinceSound; /* 0 at the start, a sound is played when it is high enough */
    /* 0x1c */ u8 aimVariant; /* depends on the classes of both units; selects the muzzle flash offset table */
    /* 0x1d */ u8 filler1D[1];
    /* 0x1e */ u16 fireTimes[5]; /* one per figure, 0xFF at the start */
};

/*
 * Hits planned on one side of the combat animation (0x6C bytes, two sides): figures struck, size and time
 * of each group of hits, hit sprite tasks, and effect of each hit.
 */
struct BattleHitSchedule
{
    /* 0x00 */ u16 nextGroup; /* number of the next group of hits to apply */
    /* 0x02 */ u16 struckFigures[6]; /* figure (0 to 4) struck by each hit, read from entry nextGroup */
    /* 0x0e */ u16 groupHitCounts[6]; /* number of hits in each group */
    /* 0x1a */ u16 groupTimes[5]; /* value of gBattleAnimationTimer at which each group is applied */
    /* 0x24 */ s16 hitSpriteTasks[5]; /* task of the hit sprite shown on each figure, -1 = none */
    /* 0x2e */ u16 nextHit; /* number of the next hit, index in the arrays below */
    /* 0x30 */ u16 effectKinds[5]; /* by hit, index in gBattleHitEffectHandlers */
    /* 0x3a */ u16 hitSpriteTileNumbers[5];
    /* 0x44 */ u32 animations[5]; /* by hit, probably a pointer given to the hit sprite task when it is created */
    /* 0x58 */ u32 secondAnimations[5]; /* by hit, probably a pointer given to the hit sprite task when it is created */
};

/*
 * Animations and unpacked tiles of the unit shown on one side of the combat screen (0x20 bytes, entry 0 =
 * left, entry 1 = right).
 */
struct BattleUnitAnimations
{
    /* 0x00 */ void *frameTable; /* sprite data given to the sprite task together with the animation */
    /* 0x04 */ void *idleAnimation; /* probably idle; animation given to the figures when they are created */
    /* 0x08 */ void *movingAnimation; /* probably moving */
    /* 0x0c */ void *stoppingAnimation; /* probably stopping */
    /* 0x10 */ void *firingAnimation; /* probably firing; chosen from the aim variant */
    /* 0x14 */ void *destroyedAnimation; /* probably destroyed */
    /* 0x18 */ u8 *tiles[2]; /* unpacked tiles of the unit sprite, one pointer per tile set; both start at the same buffer */
};

/*
 * Impacts received by one side of the combat animation (0x90 bytes, two sides): sprites, figures struck,
 * then position, speed and travel time of up to five moving impacts.
 */
struct BattleSideImpacts
{
    /* 0x00 */ u16 tile; /* first tile of the impact sprites fired by this side; read through the opposite side */
    /* 0x02 */ s16 tasks[5]; /* probably the sprite task of each impact, -1 when reset */
    /* 0x0c */ u16 impactTimes[5]; /* time of each impact */
    /* 0x16 */ u16 nextImpact; /* number of the next impact; an impact sprite uses entry nextImpact - 1 */
    /* 0x18 */ u16 spreadStep; /* entry of the vertical spread table for the next impact, goes back to 0 after 2 */
    /* 0x1a */ u16 struckFigures[6]; /* figure struck by each impact, the list ends with 0xFF */
    /* 0x26 */ u16 isStruck[5]; /* by figure, 1 = struck by an impact */
    /* 0x30 */ u16 flashStep[5]; /* step of the hit flash of each figure */
    /* 0x3a */ u16 flashCount[5]; /* hit flashes left for each figure */
    /* 0x44 */ u16 x[5]; /* pixels, by impact; read as signed when the sprite is placed */
    /* 0x4e */ u16 y[5]; /* pixels, by impact; read as signed when the sprite is placed */
    /* 0x58 */ u16 speedX[5]; /* 1/256 pixel per frame, signed value; only the high byte is added to x */
    /* 0x62 */ u16 accelerationX[5]; /* added to speedX each frame */
    /* 0x6c */ u16 speedY[5]; /* 1/256 pixel per frame, signed value; only the high byte is added to y */
    /* 0x76 */ u16 accelerationY[5]; /* added to speedY each frame */
    /* 0x80 */ u16 frameCounts[5]; /* frames since each impact sprite was created */
    /* 0x8a */ u16 travelTime; /* frames before an impact reaches its figure */
    /* 0x8c */ u8 impactSoundCount; /* bit 0 alternates between two impact sounds */
    /* 0x8d */ u8 impactsSinceSound; /* 0 when reset, a sound is played when it is high enough */
    /* 0x8e */ u8 filler8E[2];
};

/*
 * Flags of the combat screen (4 bytes): staged battle or not, display and movement options, and the time at
 * which the timer of a staged battle stops.
 */
struct BattleStateFlags
{
    /* 0x00 */ u8 isStaged:1; /* staged battle: the timer stops at timerStopTime */
    /* 0x00 */ u8 showsHud:1; /* staged battle: HP gauges and CO portraits are shown; 1 by default */
    /* 0x00 */ u8 showsOneSide:1; /* staged battle: only one side is shown; 0 by default */
    /* 0x00 */ u8 showsLeftSide:1; /* which side is shown then; 0 by default */
    /* 0x00 */ u8 scrollsLeftSide:1; /* staged battle: the left background scrolls; 1 by default */
    /* 0x00 */ u8 scrollsRightSide:1; /* staged battle: the right background scrolls; 1 by default */
    /* 0x00 */ u8 playsAdvance:1; /* 1 by default, 0 = staged battle without the movement phase */
    /* 0x00 */ u8 keepsSceneryScroll:1; /* staged battle: 0 = the scenery is moved sideways at the start */
    /* 0x01 */ u8 filler01[1];
    /* 0x02 */ u16 timerStopTime; /* frame at which the animation timer stops in a staged battle, 0xFFFF = none */
};

/*
 * Battle record of one of the two units of a combat, attacker or defender: unit, terrain, HP, ammo, weapon
 * used, damage done and damage received.
 */
struct Combatant
{
    /* 0x00 */ struct Unit *unit;
    /* 0x04 */ u16 terrain; /* terrain type under the unit */
    /* 0x06 */ s16 terrainDefense; /* defense given by the terrain, before the effect of the HP */
    /* 0x08 */ s16 remainingHp; /* 0 to 100, HP left after the damage received */
    /* 0x0a */ u16 ammo; /* ammo of the main weapon */
    /* 0x0c */ s16 damage; /* damage done, scaled by the HP and with luck */
    /* 0x0e */ s16 scaledTerrainDefense; /* terrainDefense scaled by the displayed HP, percentage taken off the damage */
    /* 0x10 */ u16 baseDamage; /* damage of the chosen weapon with the CO bonuses, before the effect of the HP; also read as s16 */
    /* 0x12 */ s16 damageReceived; /* after terrain defense */
    /* 0x14 */ s16 damageWithoutLuck; /* damage scaled by the HP, before luck */
    /* 0x16 */ s16 maxDamage; /* damage with the best possible luck */
    /* 0x18 */ s16 weapon; /* 0 = cannot attack, 1 = main weapon, 5 = secondary weapon */
};

/*
 * Recoil of one side of the combat animation (4 bytes, two sides): active flag set by the muzzle flash and
 * current step in the recoil offset table.
 */
struct BattleRecoil
{
    /* 0x00 */ u16 isActive; /* 1 = recoil under way, set by the muzzle flash animation; back to 0 after the last step */
    /* 0x02 */ u16 step; /* index in the recoil offset tables, 0 to 5, 0 = at rest */
};

/*
 * Projectiles fired by one side of the combat animation (0x58 bytes, two sides): graphics, sprite tasks,
 * start delay and limits, then position, speed and acceleration of the projectile of each of the five
 * figures.
 */
struct BattleSideProjectiles
{
    /* 0x00 */ u16 tile; /* first sprite tile number */
    /* 0x02 */ u8 filler02[2];
    /* 0x04 */ void *animation; /* animation pointer, third argument of CreateSpriteTask */
    /* 0x08 */ void *frameTable; /* sprite data, fourth argument of CreateSpriteTask */
    /* 0x0c */ u16 spriteTasks[5]; /* sprite task number, by figure */
    /* 0x16 */ u16 startDelay; /* frames before the projectile appears and moves */
    /* 0x18 */ u16 limitX; /* pixels; the projectile ends when it reaches it, going right for side 0 and left for side 1 */
    /* 0x1a */ u16 limitY; /* pixels; the projectile ends when it goes down to it */
    /* 0x1c */ s16 x[5]; /* pixels, by figure like the arrays below */
    /* 0x26 */ s16 speedX[5]; /* 1/256 pixel per frame, sign reversed for side 1 */
    /* 0x30 */ s16 accelerationX[5]; /* added to speedX each frame; signed because its sign is reversed for side 1, though often accessed as u16 */
    /* 0x3a */ s16 y[5]; /* pixels */
    /* 0x44 */ s16 speedY[5]; /* 1/256 pixel per frame, positive = down */
    /* 0x4e */ s16 accelerationY[5]; /* added to speedY each frame; signed like speedY, though often accessed as u16 */
};

/*
 * Sound effects of one unit type in the combat animation (0x18 bytes, indexed by the type of a unit):
 * movement, stopping and firing.
 */
struct BattleUnitSounds
{
    /* 0x00 */ u16 moveSounds[2][2]; /* [1 if the combat terrain is 2, else 0][two alternating sounds]; 0 = no sound */
    /* 0x08 */ s16 stopSounds[2]; /* [1 if the combat terrain is 2, else 0] */
    /* 0x0c */ s16 fireSounds[2][2]; /* [weapon - 1][two alternating sounds] */
    /* 0x14 */ u8 filler14[4];
};

/*
 * One of the 20 hit effects of the combat animation (0x1C bytes): size and address of its sprite tiles,
 * offsets from the struck figure and two animations for each side.
 */
struct BattleHitEffect
{
    /* 0x00 */ u16 tilesSize; /* bytes, 0 = no graphics to load */
    /* 0x02 */ u16 offsetX[2]; /* pixels, by side (0 = left, 1 = right), added to the position of the figure; the sum is used as s16 */
    /* 0x06 */ u16 offsetY; /* pixels, same for both sides; the sum is used as s16 */
    /* 0x08 */ void *tiles; /* sprite tiles copied to video memory */
    /* 0x0c */ u32 animations[2]; /* first animation, by side; copied to the hit schedule for each figure */
    /* 0x14 */ u32 secondAnimations[2]; /* second animation, by side; copied to the hit schedule for each figure */
};

/*
 * Effects that accompany the moving figures of one side of the combat animation (0x24 bytes, two sides):
 * tiles, sprite task of each figure and the two animations.
 */
struct BattleSideMoveEffects
{
    /* 0x00 */ u16 firstTile; /* first tile number of the effect sprites */
    /* 0x02 */ u16 spriteTasks[5]; /* task number of the effect sprite of each figure */
    /* 0x0c */ u16 switchAnimation[5]; /* by figure: 1 = change to secondAnimation, back to 0 once done */
    /* 0x16 */ u8 filler16[2];
    /* 0x18 */ void *firstAnimation; /* animation script used when the sprite is created */
    /* 0x1c */ void *secondAnimation; /* animation script used after switchAnimation is set */
    /* 0x20 */ void *frameTable;
};

/*
 * Position of one figure of the combat animation (4 bytes); a set holds the five figures of the left side,
 * then the five of the right side.
 */
struct BattleFigurePosition
{
    /* 0x00 */ u16 x; /* pixels */
    /* 0x02 */ u16 y; /* pixels */
};

/*
 * Sprite scripts and functions of one unit in the combat animation (0x24 bytes, indexed by unit graphics
 * index), one set for each weapon.
 */
struct BattleWeaponSpriteScript
{
    /* 0x00 */ struct TaskCommand *script; /* script of the figure's sprite task */
    /* 0x04 */ void (*loadFrameTiles)(); /* loads the tiles of a frame; receives the side, the figure and the frame */
    /* 0x08 */ void (*spriteCallback)(); /* installed on the sprite task at setup */
};

struct BattleUnitSpriteScripts
{
    /* 0x00 */ struct BattleWeaponSpriteScript weapons[3]; /* by weapon of the side, 0 to 2 */
};

/*
 * Portrait of the CO of one side of the combat screen (8 bytes, two sides): animation frame, expression and
 * flags that tell when to choose the expression again.
 */
struct BattleCoPortrait
{
    /* 0x00 */ u16 frame; /* progress of the portrait animation, back to 0 when the expression changes */
    /* 0x02 */ u16 expression; /* 0 = neutral, 1 = ahead, 2 = behind, 3 = opponent destroyed, 4 = own side destroyed */
    /* 0x04 */ u8 isExpressionChosen; /* set to 1 when the expression has been chosen from the HP of both sides */
    /* 0x05 */ u8 isHpUnchanged; /* 0 = this side loses HP in the battle; the expressions are chosen again when this and isExpressionChosen are both 0 on one side */
    /* 0x06 */ u8 filler06[2];
};

/*
 * Background scroll of one side of the combat animation (0x10 bytes, two sides): mode, scroll path, end
 * flag, drift direction and frame counter.
 */
struct BattleBackgroundScroll
{
    /* 0x00 */ u16 mode; /* 1 = path only, 2 = path and slow continuous horizontal drift */
    /* 0x02 */ u8 filler02[2];
    /* 0x04 */ void *path; /* 16-bit steps added to the scroll each frame: 40 for x, then 40 for y */
    /* 0x08 */ u16 isFinished; /* 1 = the 40 frames of the path are over */
    /* 0x0a */ u16 driftDirection; /* one value per side, set when the drift is turned on, 0 = no drift */
    /* 0x0c */ u16 unk0C; /* 0 at the start */
    /* 0x0e */ u16 frameCount; /* frames since the start; its lowest bit times the drift */
};

/*
 * Description of a rectangle of consecutive tiles to write to the background 1 tilemap (0xC bytes), built
 * on the stack by the functions that draw the panels of the combat screen.
 */
struct TileBlock
{
    /* 0x00 */ u16 firstTile; /* number of the first tile, the others follow */
    /* 0x02 */ u16 width; /* tiles */
    /* 0x04 */ u16 height; /* tiles */
    /* 0x06 */ u16 mapPosition; /* index in the tilemap of the top left tile */
    /* 0x08 */ u16 paletteNumber; /* background palette */
    /* 0x0a */ u16 isFlipped; /* horizontal flip, 0 = none */
};

/*
 * Motion to give to one figure of the combat animation (0x10 bytes), built on the stack for
 * SetBattleFigureMotion: side, figure, speed, acceleration and duration.
 */
struct BattleFigureMotion
{
    /* 0x00 */ u16 side; /* 0 = left, 1 = right */
    /* 0x02 */ u16 figure; /* figure number, 0 to 4 */
    /* 0x04 */ u16 speedX;
    /* 0x06 */ u16 accelerationX; /* added to speedX each frame */
    /* 0x08 */ u16 speedY;
    /* 0x0a */ u16 accelerationY; /* added to speedY each frame */
    /* 0x0c */ u16 frameCount; /* duration of the motion */
};

/*
 * One background of the combat screen (0x18 bytes): kind of layout, compressed tiles and tilemap, and
 * palettes by weather.
 */
struct BattleBackground
{
    /* 0x00 */ u8 layoutKind; /* with the kind of the other side, selects the scroll path; 1 and 2 = mirrored over 32 columns, other = over 17 columns */
    /* 0x01 */ u8 filler01[3];
    /* 0x04 */ void *tiles; /* LZ77 compressed */
    /* 0x08 */ void *tilemap; /* LZ77 compressed */
    /* 0x0c */ void *palettes[3]; /* palette variants, by weather */
};

/*
 * Offsets of the hit sprites for one unit type (0x28 bytes, indexed by the type of a unit), one entry for
 * each of the five figures.
 */
struct BattleHitFigureOffset
{
    /* 0x00 */ u16 x[2]; /* pixels, added to the x of the figure; 0 = left side, 1 = right side; the sum is used as s16 */
    /* 0x04 */ u16 y; /* pixels, added to the y of the figure; the sum is used as s16 */
    /* 0x06 */ u8 filler06[2];
};

struct BattleUnitHitOffsets
{
    /* 0x00 */ struct BattleHitFigureOffset figures[5]; /* by figure number */
};

/*
 * Graphics of the effect that accompanies the moving figures of one unit in the combat animation (0x14
 * bytes, indexed by unit graphics index).
 */
struct BattleMoveEffectGraphics
{
    /* 0x00 */ u16 size; /* size of the tiles in bytes, 0 = the unit has no such effect */
    /* 0x02 */ u8 filler02[2];
    /* 0x04 */ void *tiles; /* sprite tiles, copied to video memory */
    /* 0x08 */ void *frameTable; /* sprite data given as fourth argument to CreateSpriteTask */
    /* 0x0c */ void *firstAnimation; /* given as third argument to CreateSpriteTask */
    /* 0x10 */ void *secondAnimation; /* copied to struct BattleSideMoveEffects with the two others, probably another animation */
};

/*
 * Projectile sprites of one projectile kind (0x50 bytes, indexed by projectile kind): one version of 0x14
 * bytes for each army graphics number.
 */
struct BattleProjectileSprite
{
    /* 0x00 */ u16 size; /* bytes of tiles to copy, 0 = nothing to load */
    /* 0x02 */ u8 filler02[2];
    /* 0x04 */ void *tiles; /* uncompressed sprite tiles */
    /* 0x08 */ void *frameTable; /* copied to the projectile data of the side when the battle is prepared */
    /* 0x0c */ void *animation; /* copied to the projectile data of the side when the battle is prepared */
    /* 0x10 */ u8 filler10[4];
};

struct BattleProjectileGraphics
{
    /* 0x00 */ struct BattleProjectileSprite armies[4]; /* by army graphics number, as stored in the army of the battle side */
};

/*
 * Properties of one projectile kind of the combat animation (0x24 bytes, indexed by projectile kind):
 * delay, limits, starting offsets and motion of the shot, then starting offsets and motion of its impact on
 * the other side.
 */
struct BattleProjectileStats
{
    /* 0x00 */ u16 startDelay; /* probably the frames to wait before the projectile starts */
    /* 0x02 */ u16 limitX[2]; /* probably the x position where the projectile ends, by firing side (0 = left, 1 = right) */
    /* 0x06 */ u16 limitY; /* probably the y position where the projectile ends */
    /* 0x08 */ u16 startOffsetX[2]; /* pixels from the firing figure, by firing side; signed value read as u16 */
    /* 0x0c */ u16 speedX; /* negated when the right side fires; signed value read as u16 */
    /* 0x0e */ u16 accelerationX; /* probably added to speedX, negated when the right side fires */
    /* 0x10 */ u16 startOffsetY; /* pixels from the firing figure; signed value read as u16 */
    /* 0x12 */ u16 speedY; /* same for both sides; signed value read as u16 */
    /* 0x14 */ u16 accelerationY; /* probably added to speedY, same for both sides */
    /* 0x16 */ u16 impactOffsetX; /* pixels from the target figure where the impact sprite starts, negated when the target is on the left */
    /* 0x18 */ u16 impactSpeedX; /* negated when the target is on the left; signed value read as u16 */
    /* 0x1a */ u16 impactAccelerationX; /* probably added to impactSpeedX, negated when the target is on the left */
    /* 0x1c */ u16 impactOffsetY; /* pixels from the target figure where the impact sprite starts; signed value read as u16 */
    /* 0x1e */ u16 impactSpeedY; /* same for both sides; signed value read as u16 */
    /* 0x20 */ u16 impactAccelerationY; /* probably added to impactSpeedY, same for both sides */
    /* 0x22 */ u8 filler22[2];
};

/*
 * Portrait graphics of one CO for the combat screen (8 bytes, indexed by CO portrait number): compressed
 * tiles and palette.
 */
struct BattleCoPortraitGraphics
{
    /* 0x00 */ void *tiles; /* LZ77 compressed for the combat screen; DrawActiveCoPortrait copies from this address without unpacking */
    /* 0x04 */ void *palette; /* 16 colors */
};

/*
 * Firing effect sprites of one unit in the combat animation (0x48 bytes, indexed by unit graphics index),
 * one entry of 0x18 bytes for each weapon variant.
 */
struct BattleFireWeaponGraphics
{
    /* 0x00 */ u16 size; /* bytes of tiles, 0 = no firing effect */
    /* 0x02 */ u8 filler02[2];
    /* 0x04 */ void *tiles; /* uncompressed sprite tiles */
    /* 0x08 */ void *frameTable; /* sprite data of the muzzle flash, the same for every aim variant */
    /* 0x0c */ void *animations[3]; /* first animation data pointer of the muzzle flash, by aim variant */
};

struct BattleFireGraphics
{
    /* 0x00 */ struct BattleFireWeaponGraphics weapons[3]; /* by weapon variant */
};

/*
 * Firing plan of one side of the combat animation, seen from the list of firing figures inside the shot
 * data (elements 0x28 bytes apart, like struct BattleFire): figures that fire and time of each shot.
 */
struct BattleFireOrder
{
    /* 0x00 */ u16 firingFigures[5]; /* figure number (0 to 4) that fires each shot, 0xFF = none */
    /* 0x0a */ u8 filler0A[8]; /* other shot data, not accessed through this variable */
    /* 0x12 */ u16 fireTimes[5]; /* time of each shot, same order as firingFigures */
    /* 0x1c */ u8 filler1C[0xC]; /* not accessed through this variable */
};

/*
 * Animation data of the impacts caused by one firing side (8 bytes, two sides), given to the impact sprites
 * created on the other side.
 */
struct BattleImpactAnimation
{
    /* 0x00 */ void *animation; /* first animation data pointer, chosen by unit, weapon and aim variant */
    /* 0x04 */ void *frameTable; /* sprite data, chosen by unit and weapon only */
};

/*
 * Impact sprites caused by one unit in the combat animation (0x48 bytes, indexed by unit graphics index),
 * one entry of 0x18 bytes for each weapon variant.
 */
struct BattleImpactWeaponGraphics
{
    /* 0x00 */ u16 size; /* bytes of tiles, 0 = nothing to load */
    /* 0x02 */ u8 filler02[2];
    /* 0x04 */ void *tiles; /* uncompressed sprite tiles */
    /* 0x08 */ void *frameTable; /* sprite data of the impact, the same for every aim variant */
    /* 0x0c */ void *animations[3]; /* first animation data pointer of the impact, by aim variant */
};

struct BattleImpactGraphics
{
    /* 0x00 */ struct BattleImpactWeaponGraphics weapons[3]; /* by weapon variant */
};

/* Offset of one shot from the figure that fires it */
struct BattleShotOffset
{
    /* 0x00 */ s16 x[2]; /* pixels, by side: 0 = left, 1 = right; projectiles use the opposite value on the right side */
    /* 0x04 */ s16 y; /* pixels, same for both sides */
    /* 0x06 */ u8 filler06[2];
};

struct BattleUnitShotOffsets
{
    /* 0x00 */ struct BattleShotOffset shots[5]; /* by shot number */
};

/*
 * Sprite attached to one combat background (0x14 bytes, indexed by background number): tiles, palette,
 * animation script and frame table.
 */
struct BattleTerrainSprite
{
    /* 0x00 */ u16 unk00; /* 0xFFFF = this background has no sprite */
    /* 0x02 */ u8 filler02[2];
    /* 0x04 */ void *tiles; /* uncompressed, 0x200 bytes are copied */
    /* 0x08 */ u16 *palette; /* 16 colors */
    /* 0x0c */ void *animationScript; /* given to the sprite task when it is created */
    /* 0x10 */ void *frameTable; /* given to the sprite task when it is created */
};

/*
 * Animation data of the muzzle flash of one firing side (8 bytes, two sides), given to the muzzle flash
 * sprites when they are created.
 */
struct BattleMuzzleFlashAnimation
{
    /* 0x00 */ void *animationScript; /* chosen by unit, weapon and aim variant */
    /* 0x04 */ void *frameTable; /* chosen by unit and weapon, shared by the aim variants */
};

/*
 * Buffered 16-bit value kept next to the display control and status buffers, cleared with them and never
 * written to the hardware by the known code; only bits 0 and 15 are ever set.
 */
struct UnusedDisplayControlBits
{
    /* 0x00 */ u16 unk00Bit0:1; /* set together with the vertical blank interrupt */
    /* 0x00 */ u16 unk00Bit1:14; /* never accessed separately */
    /* 0x00 */ u16 unk00Bit15:1; /* set together with the vertical blank interrupt */
};

union UnusedDisplayControlValue
{
    u16 value; /* whole value, 0 after a reset */
    struct UnusedDisplayControlBits bits;
};

struct UnusedDisplayControl
{
    /* 0x00 */ union UnusedDisplayControlValue control; /* only 2 bytes are used */
};

/* Place of the muzzle flash relative to the figure that fires */
struct MuzzleFlashOffset
{
    /* 0x00 */ u16 x; /* pixels, signed value read as u16 then converted to s16; negated for the right side */
    /* 0x02 */ u16 y; /* pixels, signed value read as u16 then converted to s16 */
};

struct BattleUnitMuzzleFlashOffsets
{
    /* 0x00 */ struct MuzzleFlashOffset offsets[3][4]; /* by weapon number (2 = second weapon), then by CO sprite style */
};

/* ---- variables ---- */

extern u16 gBattleTilemapBuffer[0x800];
extern u16 gBg0TilemapStaging[];
extern u16 gBg1TilemapStaging[];
extern struct Combatant gBattleDefender;
extern struct Combatant gBattleAttacker;
extern s16 gCurrentTask;
extern struct UnusedDisplayControl gUnusedDisplayControl;
extern u16 gBattleExtraSpriteY[];
extern u8 gBattlePanelColors[2];
extern struct BattleStateFlags gBattleStateFlags;
extern u16 gBattleAnimationTimer;
extern struct BattleCoPortrait gBattleCoPortraits[];
extern struct BattleHitSchedule gBattleHitSchedule[];
extern u16 gBattleHitEffectKinds[];
extern u16 gBattleAttackerSide;
extern struct BattleSideImpacts gBattleImpacts[];
extern u16 gLargeUnitDestructionStarted[][5];
extern u8 gBattleProgressFlags;
extern u16 gBattleAttackKinds[2];
extern u16 gBattleDebugCursorSide;
extern u16 gBattleKeysHeld;
extern u16 gBattleNextMoveStart[];
extern u16 gBattleSpriteFigure;
extern struct BattleUnitAnimations gBattleUnitAnimations[];
extern u16 gBattleWeather;
extern u16 gBattleFigureMoving[][5];
extern u16 gBattleDebugCursorRow;
extern u16 gBattleMoveSoundCount[];
extern u16 gBattleNextMoveStop[];
extern s16 gBattleHudTilemapDirty;
extern u16 gBattleKeysPressed;
extern struct BattleRecoil gBattleRecoil[];
extern struct BattleSideProjectiles gBattleProjectiles[];
extern struct BattleSideFigures gBattleFigures[];
extern u16 gLargeUnitDestructionTimerStep[][5];
extern u16 gBattleSpriteSide;
extern u16 gBattleDebugWeather;
extern u16 gBattleGaugeValues[2];
extern u16 gBattleFootstepCount;
extern u16 gBattleHpNumberDirty[];
extern u16 gCurrentBattleProjectile[2];
extern u16 gBattleDebugSides[2][8];
extern struct BattleFire gBattleFire[];
extern u16 gBattleExtraSpriteX[];
extern u16 gBattleSides[][SIDE_FIELD_COUNT];
extern u16 gBattleSideUnitTypes[][8];
extern struct BattleMuzzleFlashAnimation gMuzzleFlashAnimations[];
extern u16 gBattleTimingKinds[];
extern u16 gBattleTerrainOwnerColors[2];
extern u16 gBattleDebugAttackerSide;
extern struct BattleSideMoveEffects gBattleMoveEffects[];
extern s16 gBattleFigureEffectTasks[][5];
extern s16 gBattleExtraSpriteTasks[2][5];
extern struct BattleImpactAnimation gBattleImpactAnimations[];
extern u16 gBattleDefenderInFront;
extern u8 gSecondaryWeaponDamage[][24];
extern const u8 gAttackTargetSelectionTask[];
extern u8 gAlternateTargetSelectionTask;
extern u8 gAnimatedBattleTask;
extern u8 gUnanimatedBattleTask;
extern u8 gMovingUnitTask;
extern s16 gBattleImpactSounds[][2];
extern struct BattleUnitSounds gBattleUnitSounds[];
extern u16 gBattleRecoilOffsets2[];
extern u16 *gBattleScrollXPointers[];
extern u16 *gBattleScrollYPointers[];
extern struct BattleCoPortraitGraphics gBattleCoPortraitGraphics[];
extern struct BattleHitEffect gBattleHitEffects[];
extern u16 gBattleHitEnlargedScales[];
extern struct BattleMoveEffectGraphics gBattleMoveEffectGraphics[];
extern struct BattleFireWeaponGraphics gBattleFireGraphics[][3];
extern struct BattleImpactWeaponGraphics gBattleImpactGraphics[][3];
extern u16 gBattleHitShakeOffsets[][6];
extern u16 gBattleHitFlashPalettes[][6];
extern u16 gBattleImpactSpread[];
extern u16 gBattleProjectileKinds[];
extern struct BattleProjectileStats gBattleProjectileStats[];
extern struct BattleProjectileSprite gBattleProjectileGraphics[][4];
extern struct BattleFigurePosition *gBattleFigurePositions2[];
extern u16 gBattleSpritePalettes[][3];
extern u16 gBattleFigureTileSetByHp[];
extern u16 *gBattleHitTimeTables[];
extern u16 gBattleHitTimeRows[];
extern struct BattleUnitInfo gBattleUnitInfo[];
extern u8 gCoBattleSpriteStyle[];
extern u16 gBattleMainFigure[];
extern u16 gBattleFigureDrawOrder[][5];
extern s32 gBattleFigureHitOrder[];
extern s32 gBattleSpecialFigureHitOrder[];
extern u16 gBattleSpritePrioritiesBySide[];
extern u16 gBattleSpritePriorities[];
extern u16 gBattleSidePriorities[];
extern u16 gTwoPartFigureFrameByTile[];
extern u16 gTwoPartFigureTileSlots[];
extern void *gBattleUnitSpriteScripts[][3][SPRITE_FUNCTION_COUNT];

/* ---- functions ---- */

/* battle/battle_calculation.c */
s8 GetTerrainDefense(u16 player, s8 terrain, u8 unitType);
void InitCombatant(struct Combatant *combatant, s16 unitNumber);
void ChooseWeaponAndDamage(struct Combatant *attacker, struct Combatant *defender, s16 distance,
                           u8 isFirstStrike);
void ApplyHpAndLuckToDamage(struct Combatant *combatant);
void CalculateDamageTaken(struct Combatant *target, struct Combatant *enemy);
void CalculateAttackAndCounter(struct Combatant *attacker, struct Combatant *defender);
void PreventMutualDestruction(struct Combatant *attacker, struct Combatant *defender);
void CalculateBattle(s16 attackerNumber, u16 defenderNumber, struct CellPosition *attackPosition);
void AddBattleExperience(struct Combatant *attacker, struct Combatant *defender);
void ApplyBattleResultToUnit(struct Combatant *combatant);
void ApplyBattleResults(void);
void CalculateBattleForecast(s16 attackerNumber, s16 defenderNumber);
void CalculateActualBattle(s16 attackerNumber, s16 defenderNumber);

/* battle/battle_damage.c */
void BattleResultStub(struct Combatant *combatant);
void RunBattleResultStubs(void);

/* battle/target_selection.c */
void Unused_TargetSelection(void);
void InitTargetSelection(void);
void UpdateTargetSelection(void);
void InitFreeTargetSelection(void);
u8 CanTargetCursorCell(void);
void UpdateFreeTargetSelection(void);

/* battle/screen_transition_2.c */
void StartBattleOpeningTransition(void);
void StartBattleClosingTransition(void);
void StartMapClosingTransition(void);
void StartMapOpeningTransition(void);

/* battle/battle_start.c */
void StartAttackTargetSelection(void);
void StartAlternateTargetSelection(void);
void RestoreMapScreenAfterBattle(void);
void FinishBattle(void);
void FinishAttackerMove(void);
s32 *GetFacingPathTowardUnit(struct Unit *unit, struct Unit *other);
void InitMapBattle(void);
void DrawMapBattleHp(void);
void UpdateMapBattleHpCountdown(void);
void FinishMapBattle(void);
s32 IsUnitOnRightBattleSide(struct Unit *unit, struct Unit *other);
u8 GetBattleSceneTerrain(struct Combatant *combatant);
void StartBattle(u8 targetId, u8 sendOverLink);

/* battle/battle_sequence.c */
void ApplyActionTargetChoice(void);
u8 IsBattleRunning(void);
void SaveMoveOrigin(void);
void RestoreMoveOrigin(void);

/* battle/battle_background.c */
void CreateBattleTerrainSprite(u16 side, u16 figure);
void InitBattleTerrainSprite(void);
void UpdateBattleTerrainSprite(void);
void UpdateBattleBackgroundScroll(u16 side);
void UpdateBattleRecoils(void);
void UpdateBattleRecoil(u16 side);
void LoadBattleBackgrounds(u16 leftTerrain, s16 rightTerrain);
u16 GetOwnedTerrainBattleBackground(u16 index, u16 value);
void LoadBattleBackground(u16 side, u16 background, s32 tilesVram, s32 tilemapVram, s32 paletteVram,
                          s32 spriteTilesVram, s32 spritePaletteVram);
void InitBattleBackgroundScroll(u16 leftBackground, u16 rightBackground);
void BattleBackgroundNoOp(void);
void SetBattleBackgroundDrift(u16 index, u16 mode);
void nullsub_80529F8(void);
void nullsub_80529FC(void);
void CopyBattleTilemapBuffer(s32 unused, void *dest, u32 size, s32 isNarrow);
void LoadBattleBackgroundTiles(s32 background, s32 dest);
void LoadBattleBackgroundPalette(s32 background, s32 dest, s32 size);
void LoadBattleBackgroundTilemap(s32 background, void *dest, u32 size, s32 side);

/* battle/battle_unit_sprites.c */
void StartAttackerFigureAdvance(u16 side, u16 figure, s32 requestedSpeed, s32 requestedFrames);
void LoadBattleUnitPalettes(u16 army, u16 unitType, s32 dest, s32 whitenedDest);
void LoadWhitenedPalette(u16 *source, void *destination);
u16 UpdateBattleFigureHitFlash(u16 side, u16 figure, s16 task);
s32 UpdateLargeUnitHitFlash(u16 side, u16 figure, s16 task);
void SetBattleFigureSpriteAttributes(u16 side, u16 tileBlock, s16 task);
void SkipBattleFigureTileLoad(void);
void CopyBattleUnitTilesToVram(u16 side);
void CreateAttackerExtraSpriteOnBothSides(void);
void CreateBattleUnitSprites(u16 side);
void CreateBattleFigureSprite(u16 side, u16 figure);

/* battle/battle_large_units.c */
void CreateBattleMainFigureSprite(u16 side);
void SetUpLargeBattleUnit(u16 side);
void SetUpBattleApc(u16 side);
void SetUpBattleFighter(u16 side);
void SetUpBattleSubmarine(u16 side);
void SetUpBattleBomber(u16 side);
void UpdateLargeUnitTimedFire(void);
void InitSubmarineExtraSprite(void);
void UpdateSubmarineExtraSprite(void);
void StreamSubmarineExtraSpriteFrame(s16 task, u16 *oam);
void SetUpBattleLander(u16 side);
void UpdateLargeUnitWithoutFire(void);
void UpdateLargeUnitDestruction(u16 side, u16 figure, s16 task);
void InitLanderExtraSprite(void);
void UpdateLanderExtraSprite(void);
void StreamLanderExtraSpriteFrame(s16 task, u16 *oam);
void SetUpBattleCruiser(u16 side);
void UpdateLargeUnitAnimatedFire(void);
void StreamBattleFigureFrame(s16 index, void *dest);
void QueueBattleFigureFrameTiles(u16 side, s32 figure, u16 frame);
void InitLargeUnitSprite(void);
void UpdateLargeUnitSequentialFire(void);
void StreamLargeUnitFrame32Tiles(u16 task, s16 *oam);
void LoadLargeUnitFrame32Tiles(u32 sideArg, s32 figure, u32 frameArg);
void LoadLargeUnitFrame32TilesSecondBlock(u16 side, u16 figure, u16 frame);
void InitLargeUnitExtraSpriteTile16(void);
void InitLargeUnitExtraSpriteTile64(void);
void UpdateLargeUnitExtraSpritePosition(void);
void InitLargeUnitStreamedExtraSprite56(void);
void StreamExtraSpriteFrame56Tiles(s16 task, struct BattleOamRawAttributes *oam);
void CreateLargeUnitWithCoStyleSprite(u16 side);
void UpdateBattleFigureSpritePosition(u16 side, u16 figureNumber, s16 task);
void InitLargeUnitSpriteForFireThenIdle(void);
void UpdateLargeUnitSequentialFireThenIdle(void);
void StreamLargeUnitFrame64Tiles(s16 task, struct BattleOamRawAttributes *oam);
void LoadLargeUnitFrame64Tiles(u16 side, s32 unused, u16 frame);
void InitLargeUnitCoStyleSprite(void);
void InitLargeUnitFixedTileExtraSprite(void);
void UpdateCoStyleUnitExtraSpritePosition(void);
void KeepExtraSpriteOnFirstTile(s16 task, struct BattleOamRawAttributes *oam);
void InitLargeUnitStreamedExtraSprite64(void);
void StreamExtraSpriteFrame64Tiles(s16 a, u16 *p);

/* battle/battle_unit_figures.c */
void InitAdvancingBattleFigureSprite(void);
void UpdateBattleFigureWithFireSound(void);
void RemapTwoPartFigureTiles(u16 taskNumber, u16 *spriteEntry);
void LoadTwoPartFigureTiles(u16 side, u16 figure, u16 frame);
void LoadTwoPartFigureMainTiles(u16 side, u16 figure, u16 frame);
void LoadTwoPartFigureSecondTiles(u16 side, u16 figure, s32 frame);
void UpdateLargeHoveringUnit(void);
void ApplyBattleFigureHover(u16 side, u16 figure, s16 taskNumber);
void UpdateLargeAttackerHoverOrFall(u16 side, u16 figure, s16 taskNumber);
void SetupLargeUnitSprite(void);
void UpdateLargeUnitSprite(void);
void SetupLargeAttackerSprite(void);
void UpdateLargeHoveringAttacker(void);
void SetupAdvancingHoveringFigure(void);
void UpdateHoveringFigure(void);
void SetupStationaryBattleFigure(void);

/* battle/battle_figures.c */
void UpdateBattleFigureWithTwoFireSounds(void);
void StreamTwoPartBattleFigureTiles(u16 taskId, u16 *sprite);
void CreateBattleAttackerExtraSprite(u16 player);
void InitBattleAttackerExtraSprite(void);
void UpdateBattleAttackerExtraSprite(void);
void StreamBattleFigureTilesUnused(s16 taskId, struct BattleSpriteEntry *sprite);
void UpdateBattleFigureWithRecoil(void);
void StreamBattleFigureTiles(s16 taskId, struct BattleSpriteEntry *sprite);
void LoadBattleFigureFrameTiles(u16 side, u16 figureIndex, u16 animationFrame);
void QueueBattleFigureFrameTiles_BattleFigures(u16 side, u16 figureIndex, u32 animationFrame);

/* battle/battle_shot_effects.c */
void PlayBattleHitSound(u16 side, u16 defaultSound);
void SetBattleEffectPosition(u16 side, s16 task, s16 x, s16 y);
void CreateBattleShotSprites(u16 side, u16 figure);
void InitBattleProjectileSprite(void);
void UpdateBattleProjectileSprite(void);
void FinishBattleProjectile(u16 side, u16 figure, s16 task);
u16 AddHalfwords(u16 a, u16 b);
void InitMuzzleFlashSprite(void);
void UpdateMuzzleFlashSprite(void);
void PlaceFigureMuzzleFlash(u16 side, u16 figure);
void PlaceLargeUnitMuzzleFlash(u16 side);
void CreateBattleImpactSprite(u16 side, u16 figure);
void InitBattleImpactSprite(void);
void UpdateBattleImpactSprite(void);
void CheckAttackerImpactFinished(u16 side, u16 figure, s16 task);

/* battle/battle_effects.c */
void InitBattleImpactSprite_BattleEffects(void);
void UpdateBattleImpactSprite_BattleEffects(void);
void EndBattleImpactSprite(u16 side, u16 figure, s16 spriteTask);
void CreateBattleMoveEffectSprite(u16 side, u16 figure);
void InitBattleMoveEffectSprite(void);
void UpdateBattleMoveEffectSprite(void);
void CreateEnlargedBattleHitSprite(u16 side, u16 figure);
void StartLargeUnitDestruction(u16 side, u16 figure);
void InitEnlargedBattleHitSprite(void);
void UpdateEnlargedBattleHitSprite(void);
void CreateSlidingBattleHitSprite(u16 side, u16 figure);
void CreateBattleHitSpriteWithoutDamage(u16 side, u16 figure);
void InitSlidingBattleHitSprite(void);
void UpdateSlidingBattleHitSprite(void);
void UpdateBattleHitSpriteWithoutDamage(void);
void CreateArmyColoredBattleHitSprite(u16 side, u16 figure);
void InitArmyColoredBattleHitSprite(void);
void UpdateArmyColoredBattleHitSprite(void);
void CreateRearBattleHitSprite(u16 side, u16 figure);
void ApplyBattleFigureHit(u16 side, u16 figure);
void InitRearBattleHitSprite(void);

/* battle/battle_hit_effects.c */
void UpdateDelayedBattleHitSprite(void);
void CreateEnlargedBattleHitSprite_BattleHitEffects(u16 side, u16 figure);
void InitEnlargedBattleHitSprite_BattleHitEffects(void);
void UpdateEnlargedBattleHitSprite_BattleHitEffects(void);
void DestroyBattleFigure(u16 side, u16 figure);

/* battle/battle_debug.c */
void SkewBackgroundsByScanline(void);
void RunBattleDebugProgram(void);
void EnableVBlankInterrupt_BattleDebug(void);
void InitBattleDebugSettings(void);
void InitBattleDebugMenu(void);
void ResetBattleDebugSettings(void);
void UpdateBattleDebugMenu(void);

/* battle/battle_animation.c */
void FinishBattleAnimation(char *unused1, const char *unused2);
void PrepareBattleScene(void);
void UpdateBattleAnimationBasic(void);
void InitBattleSceneFlags(void);
void StartBattleAnimation(void);
void UpdateBattleAnimation(void);
void EndBattleAnimationTasks(void);
void InitBattleSoundTask(void);
void UpdateBattleSoundTask(void);
void PlayBattleShotAndImpactSounds(u16 side);
void UpdateBattleInfoDisplay(void);
void UpdateBattleHpGauges(void);
void SetSpriteTaskPriority(s16 task, u16 priority);
void UpdateBattleHits(u16 side);
void CheckScheduledBattleHits(u16 side);
void ApplyBattleHits(u16 side, s32 unused, u16 hitCount);
void UpdateBattleSideLayering(void);
void BringBattleAttackerToFront(void);
void BringBattleDefenderToFront(void);

/* battle/battle_timeline.c */
void UpdateBattleTimeline(void);
void UpdateBattleTimelineWithMovement(void);
void UpdateBattleTimelineWithoutMovement(void);
void StartNextBattleFigureMove(u16 side);
void StartBattleFigureMove(u16 side, s16 figureNumber);
void StopNextBattleFigureMove(u16 a);
void StopBattleFigureMove(s32 sideArg, s32 figureArg);
void UpdateBattleShots(u16 arg0);
void FireBattleFigure(u16 side, s16 figureNumber);
void FireLargeBattleUnit(u16 side, u16 figure);
void UpdateBattleImpacts(u16 arg0);

/* battle/battle_impact.c */
void ApplyBattleFigureImpact(u16 side, s16 figure);
void ApplyBattleMainFigureImpact(u16 side, u16 figure);

/* battle/battle_setup.c */
void InitBattleStateFlags(void);
void ResetBattleScreen(void);
void ClearBattleSides(void);
void EnableVBlankAndTimerInterrupts(void);
void ReadBattleKeys(void);
void MoveBattleDebugCursor(void);

/* battle/battle_graphics.c */
void LoadBattleScreenGraphics(void);
void LoadBattleEffectGraphics(void);
u16 LoadBattleSideWeaponGraphics(u16 side, u16 unitGraphics, u16 weapon, u16 loaded);
void LoadBattleSmallArmsGraphics(u16 side, u16 loaded);
void LoadBattleBazookaGraphics(s32 sideNumber, s32 loaded);
void LoadBattleUnit18FireGraphics(u16 side, u16 loaded);
u16 LoadBattleHitEffectGraphics(s32 unitGraphics, s32 weapon, u16 weaponEffect, u16 hitEffectKind);
u16 LoadBattleFireGraphics(u16 side, u16 unitGraphics, u16 weapon, u16 tile);
u16 LoadBattleProjectileGraphics(u16 side, u16 unitGraphics, u16 army, u16 weapon, u16 tile);
u16 LoadBattleImpactGraphics(u16 side, u16 unitGraphics, u16 weapon, u16 tile);
u16 LoadBattleMoveEffectGraphics(u16 unitGraphics, u16 tile);

/* battle/battle_schedule.c */
void PrepareBattleAnimation(void);
void SetBattleTimingKind(u16 side, u16 attackerSide);
void ScheduleBattleFire(u16 leftAttackKind, u16 rightAttackKind);
void ScheduleBattleSideFire(u16 side, u16 shotCount);
void ScheduleBattleImpacts(u16 leftAttackKind, u16 rightAttackKind);
void ScheduleBattleSideImpacts(u16 impactCount, u16 side);
void ScheduleBattleHitsAndLosses(u16 leftAttackKind, u16 rightAttackKind);
u16 GetBattleHitEffectKind(u16 arg0);
void ScheduleBattleSideHitsOrLosses(u16 arg0, u16 arg1, u16 arg2, u16 arg3);

/* battle/battle_hit_schedule.c */
void ScheduleBattleHits(u16 groupCount, u16 side);
void ScheduleBattleLosses(u16 hitCount, u16 side, u16 lossCount);
void SpreadLossesOverHits(u16 hitCount, u16 side, u16 lossCount);
u16 SelectDestroyedFigures(u16 lossCount, u16 side);
void SortBattleHitsByTime(u16 side);

/* battle/battle_unit_animations.c */
void LoadBattleUnitAnimations(void);
u16 GetBattleWeaponVariant(u16 unitType, u16 aimVariant, u16 weaponVariant);
void SetHpBasedFireAnimation(u16 side, u16 unitType, u16 weapon);
void SetBattleFigureMotion(struct BattleFigureMotion *motion);
void MoveBattleFigure(u16 side, u16 figure);

/* battle/battle_hud.c */
void LoadBattleHud(void);
void LoadBattleStatusPanels(void);
void DrawLeftBattleHpGauge(u16 hp);
void DrawRightBattleHpGauge(u16 hp);
void DrawBattlePanelFrame(u16 side, u16 firstTile);
void DrawBattleTerrainDefense(u16 side, s16 firstTile);
void LoadBattleCoPortraits(void);
void DrawBattleCoPortrait(u16 side, s32 co, u16 face);
void DrawBg1TileBlock(struct TileBlock *block);
void SetBg1Tile(u16 tile, u16 position, u16 palette, u16 isFlipped);
void UpdateBattleCoPortraits(void);
void AnimateBattleCoPortrait(u16 side, u16 expression);
void UpdateBattleHpNumbers(void);
void UpdateBattleHpNumber(s16 sideNumber);
void LoadBattleHpNumbers(void);
void DrawBattleHpNumber(u16 hp, u16 side);
void DrawBg0TileBlock(struct TileBlock *block);
void SetBg0Tile(u16 tile, u16 position, u16 palette, u16 isFlipped);

/* battle/battle_display.c */
void LoadBattleUnitGraphics(void);
void InitBattleFigures(s32 hpBefore, s32 hpAfter, u16 side);
void SetupBattleDisplay(void);
void ShowBothBattleSides(void);
void SetBattleBgPriorities(u16 side);
void DrawBattleDebugMenu(void);

#endif /* BATTLE_H */
