/*
 * Battle animation effects: impact sprites, movement effects and the different hit sprites, with
 * their setup and per-frame functions.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "sound.h"
#include "lib.h"

/* 8-byte sprite attributes as they are read from and written to a sprite task. */
struct BattleSpriteAttributes
{
    u32 attributes0;
    u32 attributes1;
};

/* OAM attributes of an effect sprite: position, mode, tile and palette. */
struct BattleSpriteOam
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

/* Same OAM attributes seen as bytes, to set the priority bits of the tile word. */
union BattleSpriteOamBytes
{
    struct BattleSpriteOam attributes;
    u8 bytes[8];
};

/* unit numbers of the combat screen, not the types of struct Unit */
#define BATTLE_UNIT_DIVED_SUBMARINE 0x11
#define BATTLE_UNIT_SUBMARINE       0x17

#define BLEND_TRANSLUCENT       1 /* effect of struct BlendControl */
#define SPRITE_MODE_TRANSLUCENT 1 /* objMode of struct BattleSpriteOam */
#define IMPACT_SPREAD_STEPS     3

/* One entry of the vertical spread table of the impacts. */
struct BattleImpactSpread
{
    u16 unk0;
    u16 unk2;
    u16 y;
    u16 unk6;
};

/* Contents of gBattleImpactSpread: consecutive impacts use the entries in turn. */
struct BattleImpactSpreadTable
{
    struct BattleImpactSpread steps[IMPACT_SPREAD_STEPS];
};

/* Offsets added to the position of each figure of an army: x per side and a common y. */
struct BattleFigureOffsetRow
{
    u16 x[2];
    u16 y;
    u16 unk6;
};

extern struct TaskCommand gArmyColoredBattleHitScript[];
extern struct BattleFigureOffsetRow gBattleHitFigureOffsets[][5];
extern u16 gBattleHitNormalScales[];
extern struct TaskCommand gBattleHitWithoutDamageScript[];
extern u16 gBattleImpactTravelDistances[];
extern u16 gBattleImpactTravelSpeeds[];
extern u16 gBattleImpactYOffsets[];
extern struct TaskCommand gBattleMoveEffectScript[];
extern struct TaskCommand gEnlargedBattleHitScript[];
extern struct TaskCommand gRearBattleHitScript[];
extern struct TaskCommand gSlidingBattleHitScript[];

/*
 * Setup function of an impact sprite: sets its palette, tiles, mirroring and travel time, makes it
 * translucent when a submarine fires, plays a sound for combat units 0x0E and 0x0F, and places it
 * at its starting offset from the target figure.
 */
void InitBattleImpactSprite_BattleEffects(void)
{
    struct BattleSpriteOam oam;
    s16 dx;
    s16 dy;
    s16 x;
    s16 y;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gBattleImpacts[gBattleSpriteSide].frameCounts[gBattleImpacts[gBattleSpriteSide].nextImpact - 1] = 0;
    gBattleImpacts[gBattleSpriteSide].travelTime =
        gBattleImpactTravelDistances[1] / gBattleImpactTravelSpeeds[1];
    gTasks[gCurrentTask].work.battleEffect.counter = 0;
    gTasks[gCurrentTask].work.battleEffect.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.battleEffect.figure = gBattleImpacts[gBattleSpriteSide].nextImpact - 1;
    oam.priority =
        gBattleSidePriorities[(gBattleSpriteSide + gBattleDefenderInFront * 2) ^ gBattleAttackerSide];
    oam.priority = 3;
    oam.hFlip = gBattleSpriteSide;
    oam.paletteNum = 8;
    oam.tileNum = gBattleProjectiles[gBattleSpriteSide ^ 1].tile;
    if (gBattleSides[gBattleSpriteSide ^ 1][SIDE_UNIT_TYPE] == 0xe
        || gBattleSides[gBattleSpriteSide ^ 1][SIDE_UNIT_TYPE] == 0xf)
        StartSoundEffect(gBattleImpactSounds[0][gBattleImpacts[gBattleSpriteSide].impactSoundCount & 1]);
    if (gBattleUnitInfo[gBattleSides[gBattleSpriteSide ^ 1][SIDE_UNIT_TYPE]].movementClass == 2
        && (gBattleSides[gBattleSpriteSide ^ 1][SIDE_UNIT_TYPE] == BATTLE_UNIT_SUBMARINE
            || gBattleSides[gBattleSpriteSide ^ 1][SIDE_UNIT_TYPE] == BATTLE_UNIT_DIVED_SUBMARINE))
    {
        ResetBlendRegisters();
        gBlendCnt.effect = BLEND_TRANSLUCENT;
        gBlendCnt.secondTargetSprites = 1;
        gBlendCnt.secondTargetBg2 = 1;
        gBlendCnt.secondTargetBg3 = 1;
        gBlendWeightA = 15;
        gBlendWeightB = 10;
        oam.objMode = SPRITE_MODE_TRANSLUCENT;
    }
    ((void (*)(s16, struct BattleSpriteAttributes))SetSpriteTaskAttributes)(
        gCurrentTask, *(struct BattleSpriteAttributes *)&oam);
    dx = gBattleProjectileStats
             [gBattleProjectileKinds[gBattleUnitInfo[gBattleSides[gBattleSpriteSide ^ 1][SIDE_UNIT_TYPE]]
                                         .graphicsIndex]]
                 .impactOffsetX;
    dy = gBattleProjectileStats
             [gBattleProjectileKinds[gBattleUnitInfo[gBattleSides[gBattleSpriteSide ^ 1][SIDE_UNIT_TYPE]]
                                         .graphicsIndex]]
                 .impactOffsetY;
    if (gBattleSpriteSide == 0)
        dx = -dx;
    if (gBattleUnitInfo[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]].formationKind == 0)
    {
        x = dx + (s16)gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x;
        y = (s16)gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y
            + ((struct BattleImpactSpreadTable *)gBattleImpactSpread)
                  ->steps[gBattleImpacts[gBattleSpriteSide].spreadStep]
                  .y
            + dy;
        gBattleImpacts[gBattleSpriteSide].spreadStep++;
        if (gBattleImpacts[gBattleSpriteSide].spreadStep == IMPACT_SPREAD_STEPS)
            gBattleImpacts[gBattleSpriteSide].spreadStep = 0;
    }
    else
    {
        x = dx + (s16)gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x;
        y = (s16)gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y + dy
            + gBattleImpactYOffsets[gBattleImpacts[gBattleSpriteSide].nextImpact - 1];
        gBattleImpacts[gBattleSpriteSide].spreadStep++;
    }
    gBattleImpacts[gBattleSpriteSide].x[gBattleImpacts[gBattleSpriteSide].nextImpact - 1] = x;
    gBattleImpacts[gBattleSpriteSide].y[gBattleImpacts[gBattleSpriteSide].nextImpact - 1] = y;
    SetBattleEffectPosition(gBattleSpriteSide, gCurrentTask, x, y);
}

/*
 * Per-frame function of an impact sprite: moves it by its speed and acceleration and, when its
 * travel time is reached, marks the target figure as struck and ends the sprite.
 */
void UpdateBattleImpactSprite_BattleEffects(void)
{
    u16 side;
    u16 impact;
    s16 sum;

    side = gTasks[gCurrentTask].work.battleEffect.side;
    impact = gTasks[gCurrentTask].work.battleEffect.figure;
    if (gBattleImpacts[side].frameCounts[impact] == gBattleImpacts[side].travelTime)
    {
        if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].formationKind == 0)
            gBattleImpacts[side].isStruck[impact] = 1;
        else
            gBattleImpacts[side].isStruck[gBattleMainFigure[side]] = 1;
        EndBattleImpactSprite(side, impact, gCurrentTask);
    }
    gBattleImpacts[side].frameCounts[impact]++;
    gBattleImpacts[side].speedX[impact] += gBattleImpacts[side].accelerationX[impact];
    gBattleImpacts[side].x[impact] += (s8)(gBattleImpacts[side].speedX[impact] >> 8);
    gBattleImpacts[side].speedY[impact] += gBattleImpacts[side].accelerationY[impact];
    gBattleImpacts[side].y[impact] += (s8)(gBattleImpacts[side].speedY[impact] >> 8);
    sum = (s16)(gTasks[gCurrentTask].work.battleEffect.counter + gBattleImpacts[side].x[impact]);
    SetBattleEffectPosition(side, gCurrentTask, sum, (s16)gBattleImpacts[side].y[impact]);
    CheckAttackerImpactFinished(side, impact, gCurrentTask);
}

/*
 * Ends the impact sprite task of an impact; if the side is not the attacker and the figure of the
 * opposite side has no pending value, sets progress flag 0x40.
 */
void EndBattleImpactSprite(u16 side, u16 figure, s16 spriteTask)
{
    if (gBattleFigures[side ^ 1].figures[figure].finishOrder == 0 && side != gBattleAttackerSide)
        gBattleProgressFlags |= 0x40;
    if (spriteTask != -1 && IsTaskActive(spriteTask) != 0)
        EndTask(spriteTask);
}

/*
 * Creates the effect sprite that accompanies figure arg1 of side arg0 when it starts moving, if
 * its unit graphics have such an effect.
 */
void CreateBattleMoveEffectSprite(u16 side, u16 figure)
{
    u16 graphics;
    u16 priority;

    gBattleSpriteSide = side;
    gBattleSpriteFigure = figure;
    graphics = gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].graphicsIndex;
    if (gBattleMoveEffectGraphics[graphics].size != 0)
    {
        priority = gBattleFigureDrawOrder[side][figure] * 7 + 3;
        gBattleMoveEffects[side].spriteTasks[figure] =
            CreateSpriteTask(gBattleMoveEffectScript, 1, gBattleMoveEffects[side].firstAnimation,
                             gBattleMoveEffects[side].frameTable, priority);
    }
}

/*
 * Setup function of the move effect sprite: stores side and figure, sets palette 8, tiles,
 * mirroring and priority 3, and places it on the figure.
 */
void InitBattleMoveEffectSprite(void)
{
    union BattleSpriteOamBytes oam;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.battleEffect.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.battleEffect.figure = gBattleSpriteFigure;
    oam.attributes.hFlip = gBattleSpriteSide ^ 1;
    oam.attributes.paletteNum = 8;
    oam.attributes.tileNum = gBattleMoveEffects[gBattleSpriteSide].firstTile;
    oam.bytes[5] |= 0xc; /* priority 3 (needed to match) */
    ((void (*)(s16, struct BattleSpriteAttributes))SetSpriteTaskAttributes)(
        gCurrentTask, *(struct BattleSpriteAttributes *)&oam);
    SetBattleEffectPosition(gBattleSpriteSide, gCurrentTask,
                            (s16)gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x,
                            (s16)gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y);
}

/*
 * Per-frame function of the move effect sprite: follows its figure and switches to the second
 * animation when the figure's flag is set.
 */
void UpdateBattleMoveEffectSprite(void)
{
    u16 side;
    u16 figure;

    side = gTasks[gCurrentTask].work.battleEffect.side;
    figure = gTasks[gCurrentTask].work.battleEffect.figure;
    SetBattleEffectPosition(side, gCurrentTask, (s16)gBattleFigures[side].figures[figure].x,
                            (s16)gBattleFigures[side].figures[figure].y);
    if (gBattleMoveEffects[side].switchAnimation[figure] == 1)
    {
        if (gCurrentTask != -1 && IsTaskActive(gCurrentTask) != 0)
        {
            SetSpriteTaskAnimationScript(gCurrentTask, gBattleMoveEffects[side].secondAnimation);
        }
        gBattleMoveEffects[side].switchAnimation[figure] = 0;
    }
}

/*
 * Hit effect handler: shows a hit sprite at scale 0x180 on figure arg1 of side arg0, starts the
 * recoil, plays the hit sound, then shows the figure as damaged (1 HP left) or starts its
 * destruction (0 HP left).
 */
void CreateEnlargedBattleHitSprite(u16 side, u16 figure)
{
    int priority;
    u16 scale;

    gBattleRecoil[side].isActive = 1;
    *gBattleScrollYPointers[side] = 0;
    gBattleSpriteSide = side;
    gBattleSpriteFigure = figure;
    priority = gBattleFigureDrawOrder[side][figure] * 7 + 6;
    gBattleHitSchedule[side].hitSpriteTasks[figure] = CreateSpriteTask(
        gEnlargedBattleHitScript, 1,
        (void *)gBattleHitSchedule[side].animations[gBattleHitSchedule[side].nextHit],
        (void *)gBattleHitSchedule[side].secondAnimations[gBattleHitSchedule[side].nextHit], priority);
    SetSpriteTaskBlinking(gBattleHitSchedule[side].hitSpriteTasks[figure], 1);
    PlayBattleHitSound(side, 0x10);
    scale = gBattleHitEnlargedScales[side];
    EnableSpriteTaskTransform(gBattleHitSchedule[side].hitSpriteTasks[figure]);
    EnableSpriteTaskDoubleSize(gBattleHitSchedule[side].hitSpriteTasks[figure]);
    SetSpriteTaskScaleX(gBattleHitSchedule[side].hitSpriteTasks[figure], scale);
    SetSpriteTaskScaleY(gBattleHitSchedule[side].hitSpriteTasks[figure], 0x180);
    if (gBattleFigures[side].figures[figure].hpAfter == 1)
    {
        gBattleFigures[side].figures[figure].hpBefore = gBattleFigures[side].figures[figure].hpAfter;
        ((void (*)(u16, u16, int))
             gBattleUnitSpriteScripts[gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].graphicsIndex]
                                     [gBattleSides[side][SIDE_WEAPON]][SPRITE_LOAD_TILES])(side, figure, 0);
    }
    if (gBattleFigures[side].figures[figure].hpAfter == 0)
    {
        StartLargeUnitDestruction(side, figure);
    }
}

/*
 * Sets the shown HP of figure arg1 of side arg0 to 0, raises its large-unit destruction flag and
 * switches its sprite to the destroyed animation.
 */
void StartLargeUnitDestruction(u16 side, u16 figure)
{
    s16 task;

    gBattleFigures[side].figures[figure].hpBefore = 0;
    gLargeUnitDestructionStarted[side][figure] = 1;
    task = gBattleFigures[side].figures[figure].spriteTask;
    if (task != -1 && IsTaskActive(task) != 0)
    {
        SetSpriteTaskAnimationScript(gBattleFigures[side].figures[figure].spriteTask,
                                     gBattleUnitAnimations[side].destroyedAnimation);
    }
}

/*
 * Setup function of the enlarged hit sprite: sets palette 8, tiles and priority 1, and places it
 * on the figure using the offsets of the hit effect and of the unit type.
 */
void InitEnlargedBattleHitSprite(void)
{
    struct BattleSpriteOam oam;
    u16 x;
    u16 y;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.battleEffect.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.battleEffect.figure = gBattleSpriteFigure;
    oam.paletteNum = 8;
    oam.tileNum = gBattleHitSchedule[gBattleSpriteSide]
                      .hitSpriteTileNumbers[gBattleHitSchedule[gBattleSpriteSide].nextHit];
    oam.priority = 1;
    x = gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x
        + gBattleHitEffects[gBattleHitSchedule[gBattleSpriteSide].effectKinds[gBattleSpriteFigure]]
              .offsetX[gBattleSpriteSide]
        + gBattleHitFigureOffsets[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]][gBattleSpriteFigure]
              .x[gBattleSpriteSide];
    y = gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y
        + gBattleHitEffects[gBattleHitSchedule[gBattleSpriteSide].effectKinds[gBattleSpriteFigure]].offsetY
        + gBattleHitFigureOffsets[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]][gBattleSpriteFigure].y;
    ((void (*)(s16, struct BattleSpriteAttributes))SetSpriteTaskAttributes)(
        gCurrentTask, *(struct BattleSpriteAttributes *)&oam);
    SetBattleEffectPosition(gBattleSpriteSide, gCurrentTask, (s16)x, (s16)y);
}

/* Per-frame function of the enlarged hit sprite; does nothing. */
void UpdateEnlargedBattleHitSprite(void)
{
}

/*
 * Hit effect handler: shows a hit sprite that slides from figure arg1 of side arg0 and is later
 * enlarged, starts the recoil, plays the hit sound, and shows the damage or starts the destruction
 * of the figure.
 */
void CreateSlidingBattleHitSprite(u16 side, u16 figure)
{
    s32 priority;
    u16 scale;

    gBattleRecoil[side].isActive = 1;
    *gBattleScrollYPointers[side] = 0;
    gBattleSpriteSide = side;
    gBattleSpriteFigure = figure;
    priority = gBattleFigureDrawOrder[side][figure] * 7 + 6;
    gBattleHitSchedule[side].hitSpriteTasks[figure] = CreateSpriteTask(
        gSlidingBattleHitScript, 1, gBattleHitSchedule[side].animations[gBattleHitSchedule[side].nextHit],
        gBattleHitSchedule[side].secondAnimations[gBattleHitSchedule[side].nextHit], priority);
    PlayBattleHitSound(side, 0x10);
    scale = gBattleHitNormalScales[side];
    EnableSpriteTaskTransform(gBattleHitSchedule[side].hitSpriteTasks[figure]);
    EnableSpriteTaskDoubleSize(gBattleHitSchedule[side].hitSpriteTasks[figure]);
    SetSpriteTaskScaleX(gBattleHitSchedule[side].hitSpriteTasks[figure], scale);
    SetSpriteTaskScaleY(gBattleHitSchedule[side].hitSpriteTasks[figure], 0x100);
    if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].formationKind == 1)
    {
        if (figure == gBattleMainFigure[side] && gBattleSides[side][SIDE_FINAL_HP] == 0)
            StartLargeUnitDestruction(side, figure);
    }
    else
    {
        if (gBattleFigures[side].figures[figure].hpAfter == 1)
            gBattleFigures[side].figures[figure].hpBefore = 1;
        else if (gBattleFigures[side].figures[figure].hpAfter == 0)
            StartLargeUnitDestruction(side, figure);
    }
}

/*
 * Shows a sliding hit sprite with its sound on figure arg1 of side arg0 if it has none yet,
 * without recoil or any change to the figure's HP.
 */
void CreateBattleHitSpriteWithoutDamage(u16 side, u16 figure)
{
    u16 priority;

    gBattleSpriteSide = side;
    gBattleSpriteFigure = figure;
    priority = gBattleFigureDrawOrder[side][figure] * 7 + 6;
    if (gBattleHitSchedule[side].hitSpriteTasks[figure] == -1)
    {
        gBattleHitSchedule[side].hitSpriteTasks[figure] = CreateSpriteTask(
            gBattleHitWithoutDamageScript, 1,
            gBattleHitSchedule[side].animations[gBattleHitSchedule[side].nextHit],
            gBattleHitSchedule[side].secondAnimations[gBattleHitSchedule[side].nextHit], priority);
        PlayBattleHitSound(side, 0x10);
    }
}

/*
 * Setup function shared by the two sliding hit sprites: resets the frame counter, sets palette 8,
 * tiles and priority 1, and places it on the figure with the x offset of hit effect 3.
 */
void InitSlidingBattleHitSprite(void)
{
    struct BattleSpriteOam oam;
    u16 x;
    u16 y;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.battleEffect.counter = 0;
    gTasks[gCurrentTask].work.battleEffect.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.battleEffect.figure = gBattleSpriteFigure;
    oam.paletteNum = 8;
    oam.tileNum = gBattleHitSchedule[gBattleSpriteSide]
                      .hitSpriteTileNumbers[gBattleHitSchedule[gBattleSpriteSide].nextHit];
    oam.priority = 1;
    x = gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x
        + gBattleHitEffects[3].offsetX[gBattleSpriteSide];
    y = gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y;
    ((void (*)(s16, struct BattleSpriteAttributes))SetSpriteTaskAttributes)(
        gCurrentTask, *(struct BattleSpriteAttributes *)&oam);
    SetBattleEffectPosition(gBattleSpriteSide, gCurrentTask, (s16)x, (s16)y);
}

/*
 * Per-frame function of the sliding hit sprite: moves it 4 pixels per frame (left for side 0,
 * right for side 1) and changes its scale to 0x180 at frame 8.
 */
void UpdateSlidingBattleHitSprite(void)
{
    s16 idx;
    u16 side;
    u32 slot;
    u16 v;

    gTasks[gCurrentTask].work.battleEffect.counter++;
    idx = gCurrentTask;
    side = gTasks[idx].work.battleEffect.side;
    slot = (u16)gTasks[idx].work.battleEffect.figure;
    v = (u16)(gTasks[idx].work.battleEffect.counter << 2);
    if (side == 0)
        v = -v;
    SetBattleEffectPosition(
        side, idx, (s16)(gBattleFigures[side].figures[slot].x + gBattleHitEffects[3].offsetX[side] + v),
        gBattleFigures[side].figures[slot].y);
    if (gTasks[gCurrentTask].work.battleEffect.counter == 8)
    {
        s16 *q = &gBattleHitEnlargedScales[side];

        SetSpriteTaskScaleX(gBattleHitSchedule[side].hitSpriteTasks[slot], *q);
        SetSpriteTaskScaleY(gBattleHitSchedule[side].hitSpriteTasks[slot], 0x180);
    }
}

/*
 * Per-frame function of the hit sprite shown without damage: moves it 4 pixels per frame (left for
 * side 0, right for side 1).
 */
void UpdateBattleHitSpriteWithoutDamage(void)
{
    s16 idx;
    u16 side;
    u16 figure;
    u32 counter;
    u16 offset;

    gTasks[gCurrentTask].work.battleEffect.counter++;
    idx = gCurrentTask;
    side = gTasks[idx].work.battleEffect.side;
    figure = gTasks[idx].work.battleEffect.figure;
    counter = gTasks[idx].work.battleEffect.counter;
    offset = (u16)(counter << 2);
    if (side == 0)
        offset = -offset;
    SetBattleEffectPosition(
        side, idx,
        (s16)(gBattleFigures[side].figures[figure].x + gBattleHitEffects[3].offsetX[side] + offset),
        (s16)gBattleFigures[side].figures[figure].y);
}

/*
 * Hit effect handler: shows on figure arg1 of side arg0 a hit sprite drawn with that side's unit
 * palette, stops songs 0x3B and 0x3C, plays sound 0x51 and applies the hit to the figure.
 */
void CreateArmyColoredBattleHitSprite(u16 side, u16 figure)
{
    s32 off;
    u16 scale;

    gBattleSpriteSide = side;
    gBattleSpriteFigure = figure;
    off = figure * 2;
    gBattleHitSchedule[side].hitSpriteTasks[figure] = CreateSpriteTask(
        gArmyColoredBattleHitScript, 1, gBattleHitSchedule[side].animations[gBattleHitSchedule[side].nextHit],
        gBattleHitSchedule[side].secondAnimations[gBattleHitSchedule[side].nextHit], 0);
    SetSpriteTaskBlinking(gBattleHitSchedule[side].hitSpriteTasks[figure], 1);
    m4aSongNumStop(0x3B);
    m4aSongNumStop(0x3C);
    StartSoundEffect(0x51);
    scale = gBattleHitNormalScales[side];
    EnableSpriteTaskTransform(gBattleHitSchedule[side].hitSpriteTasks[figure]);
    EnableSpriteTaskDoubleSize(gBattleHitSchedule[side].hitSpriteTasks[figure]);
    SetSpriteTaskScaleX(gBattleHitSchedule[side].hitSpriteTasks[figure], (s16)scale);
    SetSpriteTaskScaleY(gBattleHitSchedule[side].hitSpriteTasks[figure], 0x100);
    ApplyBattleFigureHit(side, figure);
}

/*
 * Setup function of the hit sprite drawn with the struck side's unit palette: sets tiles and
 * priority 1 and places it using the offsets of the hit effect and of the unit type.
 */
void InitArmyColoredBattleHitSprite(void)
{
    struct BattleSpriteOam oam;
    u16 x;
    u16 y;
    u16 pal;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.battleEffect.counter = 0;
    gTasks[gCurrentTask].work.battleEffect.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.battleEffect.figure = gBattleSpriteFigure;

    pal = gBattleSpritePalettes[gBattleSpriteSide][0];
    oam.paletteNum = pal;
    oam.tileNum = gBattleHitSchedule[gBattleSpriteSide]
                      .hitSpriteTileNumbers[gBattleHitSchedule[gBattleSpriteSide].nextHit];
    oam.priority = 1;

    x = gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x
        + gBattleHitEffects[gBattleHitSchedule[gBattleSpriteSide].effectKinds[gBattleSpriteFigure]]
              .offsetX[gBattleSpriteSide]
        + gBattleHitFigureOffsets[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]][gBattleSpriteFigure]
              .x[gBattleSpriteSide];
    y = gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y
        + gBattleHitEffects[gBattleHitSchedule[gBattleSpriteSide].effectKinds[gBattleSpriteFigure]].offsetY
        + gBattleHitFigureOffsets[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]][gBattleSpriteFigure].y;

    ((void (*)(s16, struct BattleSpriteAttributes))SetSpriteTaskAttributes)(
        gCurrentTask, *(struct BattleSpriteAttributes *)&oam);
    SetBattleEffectPosition(gBattleSpriteSide, gCurrentTask, (s16)x, (s16)y);
}

/*
 * Per-frame function of the army-colored hit sprite: at frame 8, destroys the figure if its
 * destruction is pending, starts the recoil and changes the sprite scale to 0x180.
 */
void UpdateArmyColoredBattleHitSprite(void)
{
    u16 side;
    u16 figure;
    s16 v;

    gTasks[gCurrentTask].work.battleEffect.counter++;
    if (gTasks[gCurrentTask].work.battleEffect.counter == 8)
    {
        side = gTasks[gCurrentTask].work.battleEffect.side;
        figure = gTasks[gCurrentTask].work.battleEffect.figure;
        v = gBattleHitEnlargedScales[side];
        if (gBattleFigures[side].figures[figure].willBeDestroyed == 1)
        {
            ((void (*)(u16, u16, s32))DestroyBattleFigure)(side, figure, 0);
        }
        gBattleRecoil[side].isActive = 1;
        *gBattleScrollYPointers[side] = 0;
        SetSpriteTaskScaleX(gBattleHitSchedule[side].hitSpriteTasks[figure], v);
        SetSpriteTaskScaleY(gBattleHitSchedule[side].hitSpriteTasks[figure], 0x180);
    }
}

/*
 * Hit effect handler: shows a hit sprite with display priority 3 on figure arg1 of side arg0,
 * plays the hit sound (a different default if the opponent is unit type 0x14) and applies the hit
 * to the figure.
 */
void CreateRearBattleHitSprite(u16 side, u16 figure)
{
    int off;
    u16 scale;

    gBattleSpriteSide = side;
    gBattleSpriteFigure = figure;
    off = figure * 2;
    gBattleHitSchedule[side].hitSpriteTasks[figure] = CreateSpriteTask(
        gRearBattleHitScript, 1,
        (void *)gBattleHitSchedule[side].animations[gBattleHitSchedule[side].nextHit],
        (void *)gBattleHitSchedule[side].secondAnimations[gBattleHitSchedule[side].nextHit], 0);
    SetSpriteTaskBlinking(gBattleHitSchedule[side].hitSpriteTasks[figure], 1);

    if (gBattleSides[side ^ 1][SIDE_UNIT_TYPE] == 0x14)
        PlayBattleHitSound(side, 0x23);
    else
        PlayBattleHitSound(side, 0x10);

    scale = gBattleHitNormalScales[side];
    EnableSpriteTaskTransform(gBattleHitSchedule[side].hitSpriteTasks[figure]);
    EnableSpriteTaskDoubleSize(gBattleHitSchedule[side].hitSpriteTasks[figure]);
    SetSpriteTaskScaleX(gBattleHitSchedule[side].hitSpriteTasks[figure], (s16)scale);
    SetSpriteTaskScaleY(gBattleHitSchedule[side].hitSpriteTasks[figure], 0x100);
    ApplyBattleFigureHit(side, figure);
}

/*
 * Applies a hit to figure arg1 of side arg0: updates the shown HP and, if none is left, switches
 * to the destroyed animation, or only marks destruction as pending for unit graphics 0 and 1;
 * units in the special formation update all their figures on the last planned hit.
 */
void ApplyBattleFigureHit(u16 side, u16 figure)
{
    if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].formationKind == 0)
    {
        if (gBattleFigures[side].figures[figure].hpAfter != 0)
            return;
        if ((u32)gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].graphicsIndex <= 1U)
        {
            gBattleFigures[side].figures[figure].willBeDestroyed = 1;
            gBattleFigures[side].figures[figure].hpBefore = 0;
            return;
        }
        gCurrentBattleProjectile[0] = side;
        gCurrentBattleProjectile[1] = figure;
        gBattleFigures[side].figures[figure].hpBefore = 0;
        if (gBattleFigures[side].figures[figure].spriteTask != -1
            && (IsTaskActive(gBattleFigures[side].figures[figure].spriteTask) << 24) != 0)
        {
            SetSpriteTaskAnimationScript(gBattleFigures[side].figures[figure].spriteTask,
                                         gBattleUnitAnimations[side].destroyedAnimation);
            gBattleFigures[side].figures[figure].spriteTask = -1;
        }
    }
    else
    {
        if (gBattleHitSchedule[side].struckFigures[gBattleHitSchedule[side].nextGroup + 1] == 0xFF)
        {
            u16 i = 0;

            for (; i < 5; i++)
            {
                gBattleFigures[side].figures[i].hpBefore = gBattleFigures[side].figures[i].hpAfter;
            }
            gBattleSides[side][SIDE_HP] = gBattleSides[side][SIDE_FINAL_HP];
        }
        if (gBattleFigures[side].figures[figure].hpAfter == 0)
        {
            gBattleFigures[side].figures[figure].hpBefore = gBattleFigures[side].figures[figure].hpAfter;
            if (gBattleFigures[side].figures[figure].spriteTask != -1
                && (IsTaskActive(gBattleFigures[side].figures[figure].spriteTask) << 24) != 0)
            {
                SetSpriteTaskAnimationScript(gBattleFigures[side].figures[figure].spriteTask,
                                             gBattleUnitAnimations[side].destroyedAnimation);
            }
        }
    }
}

/*
 * Setup function of the hit sprite with display priority 3: sets palette 8 and tiles, and places
 * it using the offsets of the hit effect and of the unit type.
 */
void InitRearBattleHitSprite(void)
{
    struct BattleSpriteOam oam;
    u16 x;
    u16 y;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.battleEffect.counter = 0;
    gTasks[gCurrentTask].work.battleEffect.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.battleEffect.figure = gBattleSpriteFigure;
    oam.paletteNum = 8;
    oam.tileNum = gBattleHitSchedule[gBattleSpriteSide]
                      .hitSpriteTileNumbers[gBattleHitSchedule[gBattleSpriteSide].nextHit];
    oam.priority = 3;
    x = gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x
        + gBattleHitEffects[gBattleHitSchedule[gBattleSpriteSide].effectKinds[gBattleSpriteFigure]]
              .offsetX[gBattleSpriteSide]
        + gBattleHitFigureOffsets[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]][gBattleSpriteFigure]
              .x[gBattleSpriteSide];
    y = gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y
        + gBattleHitEffects[gBattleHitSchedule[gBattleSpriteSide].effectKinds[gBattleSpriteFigure]].offsetY
        + gBattleHitFigureOffsets[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]][gBattleSpriteFigure].y;
    ((void (*)(s16, struct BattleSpriteAttributes))SetSpriteTaskAttributes)(
        gCurrentTask, *(struct BattleSpriteAttributes *)&oam);
    SetBattleEffectPosition(gBattleSpriteSide, gCurrentTask, (s16)x, (s16)y);
}
