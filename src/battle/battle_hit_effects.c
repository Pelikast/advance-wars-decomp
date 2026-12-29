/*
 * Hit effects of the combat animation: the delayed hit sprite and its enlargement,
 * and the destruction of a struck figure.
 */

#include "system.h"
#include "battle.h"

#define HIT_SPRITE_ENLARGE_FRAME 8     /* frames before a hit sprite is enlarged */
#define HIT_SPRITE_SCALE_Y       0x180 /* vertical scale applied to hit sprites */
#define HIT_SPRITE_PALETTE       8     /* palette number of the hit sprite */
#define HIT_SPRITE_PRIORITY      2     /* priority of the hit sprite on screen */
#define BATTLE_HIT_SOUND         0x23  /* sound played when a hit sprite is created */

/* Raw two-word view of a sprite attribute entry. */
struct OamDataWords
{
    u32 first;
    u32 second;
};

/* Attributes of a sprite task, laid out like an object attribute entry. */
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
    s32 tileNum : 10;
    u16 priority : 2;
    u16 paletteNum : 4;
    u16 affineParam;
};

extern u8 gEnlargedBattleHitSpriteScript;

/*
 * Per-frame function of a delayed hit sprite: after 8 frames, destroys the struck figure if it
 * is flagged, starts the recoil of that side, resets its vertical scroll and enlarges the sprite.
 */
void UpdateDelayedBattleHitSprite(void)
{
    u16 side;
    u16 figure;
    s16 scale;

    gTasks[gCurrentTask].work.enlargedBattleHitSprite.elapsedFrames++;
    if (gTasks[gCurrentTask].work.enlargedBattleHitSprite.elapsedFrames == HIT_SPRITE_ENLARGE_FRAME)
    {
        side = gTasks[gCurrentTask].work.enlargedBattleHitSprite.side;
        figure = gTasks[gCurrentTask].work.enlargedBattleHitSprite.figure;
        scale = gBattleHitEnlargedScales[side];
        if (gBattleFigures[side].figures[figure].willBeDestroyed == 1)
        {
            /* The shared prototype lacks a third argument this function expects. */
            ((void (*)(u16, u16, s32))DestroyBattleFigure)(side, figure, 0);
        }
        gBattleRecoil[side].isActive = 1;
        *gBattleScrollYPointers[side] = 0;
        SetSpriteTaskScaleX(gBattleHitSchedule[side].hitSpriteTasks[figure], scale);
        SetSpriteTaskScaleY(gBattleHitSchedule[side].hitSpriteTasks[figure], HIT_SPRITE_SCALE_Y);
    }
}

/*
 * Hit effect handler: creates the enlarged hit sprite for one figure of a side, plays the hit
 * sound, triggers the recoil of that side and applies the hit to the figure.
 */
void CreateEnlargedBattleHitSprite_BattleHitEffects(u16 side, u16 figure)
{
    u16 scale;
    s32 figureSpriteTaskOffset;
    s32 sideHitArrayOffset;

    gBattleSpriteSide = side;
    gBattleSpriteFigure = figure;
    /* Kept in locals so that the compiler reuses them for the schedule accesses below. */
    figureSpriteTaskOffset = figure * 2;
    sideHitArrayOffset = side * 4;
    gBattleHitSchedule[side].hitSpriteTasks[figure] =
        CreateSpriteTask(&gEnlargedBattleHitSpriteScript, 1,
                         gBattleHitSchedule[side].animations[gBattleHitSchedule[side].nextHit],
                         gBattleHitSchedule[side].secondAnimations[gBattleHitSchedule[side].nextHit], 0);
    SetSpriteTaskBlinking(gBattleHitSchedule[side].hitSpriteTasks[figure], 1);
    PlayBattleHitSound(side, BATTLE_HIT_SOUND);
    scale = gBattleHitEnlargedScales[side];
    EnableSpriteTaskTransform(gBattleHitSchedule[side].hitSpriteTasks[figure]);
    EnableSpriteTaskDoubleSize(gBattleHitSchedule[side].hitSpriteTasks[figure]);
    SetSpriteTaskScaleX(gBattleHitSchedule[side].hitSpriteTasks[figure], (s16)scale);
    SetSpriteTaskScaleY(gBattleHitSchedule[side].hitSpriteTasks[figure], HIT_SPRITE_SCALE_Y);
    gBattleRecoil[side].isActive = 1;
    ApplyBattleFigureHit(side, figure);
}

/*
 * Setup function of the enlarged hit sprite: stores side and figure, sets palette, tiles and
 * priority, destroys the figure if it has no HP left, and places the sprite on it.
 */
void InitEnlargedBattleHitSprite_BattleHitEffects(void)
{
    struct OamData oam;
    u16 x;
    u16 y;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.enlargedBattleHitSprite.elapsedFrames = 0;
    gTasks[gCurrentTask].work.enlargedBattleHitSprite.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.enlargedBattleHitSprite.figure = gBattleSpriteFigure;
    oam.paletteNum = HIT_SPRITE_PALETTE;
    oam.tileNum = gBattleHitSchedule[gBattleSpriteSide]
                      .hitSpriteTileNumbers[gBattleHitSchedule[gBattleSpriteSide].nextHit];
    oam.priority = HIT_SPRITE_PRIORITY;
    x = gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x
        + gBattleHitEffects[gBattleHitSchedule[gBattleSpriteSide].effectKinds[gBattleSpriteFigure]]
              .offsetX[gBattleSpriteSide];
    y = gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y
        + gBattleHitEffects[gBattleHitSchedule[gBattleSpriteSide].effectKinds[gBattleSpriteFigure]].offsetY;
    /* The shared prototype lacks a third argument this function expects. */
    ((void (*)(u16, u16, s32))DestroyBattleFigure)(gBattleSpriteSide, gBattleSpriteFigure, 0);
    /* The attribute entry is two words, not the three the shared prototype expects. */
    ((void (*)(s16, struct OamDataWords))SetSpriteTaskAttributes)(gCurrentTask, *(struct OamDataWords *)&oam);
    SetBattleEffectPosition(gBattleSpriteSide, gCurrentTask, (s16)x, (s16)y);
}

/* Per-frame function of the enlarged hit sprite; it is empty. */
void UpdateEnlargedBattleHitSprite_BattleHitEffects(void)
{
}

/*
 * If a figure has no HP left after the attack and still has a sprite, starts its destruction:
 * flags it, switches to the destroyed animation and forgets its sprite task. Also used directly
 * as a hit effect handler; the callers pass a third argument it ignores.
 */
void DestroyBattleFigure(u16 side, u16 figure)
{
    struct BattleFigure *battleFigure;
    u8 *figures;

    gBattleSpriteSide = side;
    gBattleSpriteFigure = figure;
    figures = (u8 *)gBattleFigures;
    battleFigure = (struct BattleFigure *)(figure * sizeof(struct BattleFigure)
                                           + side * sizeof(struct BattleSideFigures) + figures);
    if (battleFigure->hpAfter == 0 && battleFigure->spriteTask != -1)
    {
        StartLargeUnitDestruction(side, figure);
        gLargeUnitDestructionStarted[side][figure] = 1;
        SetSpriteTaskAnimationScript(battleFigure->spriteTask,
                                     gBattleUnitAnimations[side].destroyedAnimation);
        battleFigure->spriteTask = -1;
    }
}
