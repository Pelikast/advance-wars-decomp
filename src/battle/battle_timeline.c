/*
 * Combat animation timeline: runs the scripted sequence of movements, shots and impacts of both
 * sides of the battle screen, and the handlers that start each event when its time comes.
 */

#include "system.h"
#include "battle.h"
#include "sound.h"

#define NO_FIGURE            0xFF
#define MOVE_STOP_DELAY      0x32 /* frames between the start of a figure move and its stop */
#define LARGE_UNIT_FORMATION 1    /* unit formation whose figures use the large-unit firing handler */

/* Sizes in bytes of one figure state and of all the figures of one side. */
#define FIGURE_SIZE       0x24
#define SIDE_FIGURES_SIZE 0xB4

/*
 * Fields of a side of the combat screen. The side table is read as 8 halfwords per entry, with
 * each field at its own offset added to the base before the side index.
 */

extern u16 gBattleMoveStartTimes[];
extern void (*gBattleFireHandlers[])(u16, u16);
extern void (*gBattleImpactHandlers[])(u16, u16);
extern void (*gBattleTimelineHandlers[])(void);

/*
 * Runs the timeline function matching the attacker's timing kind, or the one without the movement
 * phase for some staged scenes.
 */
void UpdateBattleTimeline(void)
{
    void (*handler)(void);

    handler = gBattleTimelineHandlers[gBattleTimingKinds[gBattleAttackerSide]];
    if (gBattleStateFlags.isStaged)
    {
        if (!gBattleStateFlags.playsAdvance)
            handler = gBattleTimelineHandlers[2];
    }
    handler();
}

/*
 * Combat timeline for attackers that move in first: starts and stops the attacker's figures, then
 * handles shots, impacts and hits of both sides.
 */
void UpdateBattleTimelineWithMovement(void)
{
    StartNextBattleFigureMove(gBattleAttackerSide);
    StopNextBattleFigureMove(gBattleAttackerSide);
    UpdateBattleShots(0);
    UpdateBattleShots(1);
    UpdateBattleImpacts(0);
    UpdateBattleImpacts(1);
    UpdateBattleHits(0);
    UpdateBattleHits(1);
}

/* Combat timeline without the movement phase: handles only shots, impacts and hits of both sides. */
void UpdateBattleTimelineWithoutMovement(void)
{
    UpdateBattleShots(0);
    UpdateBattleShots(1);
    UpdateBattleImpacts(0);
    UpdateBattleImpacts(1);
    UpdateBattleHits(0);
    UpdateBattleHits(1);
}

/*
 * When its time comes, starts the movement of the next figure of a side and, for the first one,
 * plays the unit's movement sound (not for unit types 0 and 1).
 */
void StartNextBattleFigureMove(u16 side)
{
    u16 figure;

    figure = gBattleFire[side].firingOrder[gBattleNextMoveStart[side]];
    if (figure != NO_FIGURE)
    {
        if (gBattleAnimationTimer == gBattleMoveStartTimes[gBattleNextMoveStart[side]])
        {
            ((void (*)(u16, u16))StartBattleFigureMove)(side, figure);
            gBattleNextMoveStart[side]++;
            gBattleFigureMoving[side][figure] = 1;
            if (gBattleSides[side][SIDE_UNIT_TYPE] != 0)
            {
                if (gBattleSides[side][SIDE_UNIT_TYPE] != 1)
                {
                    if (gBattleNextMoveStart[side] == 1)
                    {
                        if (gBattleUnitSounds[gBattleSides[side][SIDE_UNIT_TYPE]]
                                .moveSounds[gBattleSides[side][SIDE_TERRAIN] == TERRAIN_RIVER]
                                           [gBattleMoveSoundCount[side] & 1]
                            != 0)
                        {
                            StartSoundEffect(
                                gBattleUnitSounds[gBattleSides[side][SIDE_UNIT_TYPE]]
                                    .moveSounds[gBattleSides[side][SIDE_TERRAIN] == TERRAIN_RIVER]
                                               [gBattleMoveSoundCount[side] & 1]);
                            gBattleMoveSoundCount[side]++;
                        }
                    }
                }
            }
        }
    }
}

/*
 * Gives the given figure of a side its movement animation and creates the effect sprite that
 * accompanies the movement.
 */
void StartBattleFigureMove(u16 side, s16 figureNumber)
{
    u16 sideCopy;
    u16 figure;
    u8 *base;
    struct BattleFigure *figureState;

    sideCopy = side;
    figure = figureNumber;
    base = (u8 *)gBattleFigures;
    figureState = (struct BattleFigure *)(figure * FIGURE_SIZE + sideCopy * SIDE_FIGURES_SIZE + base);
    if (figureState->spriteTask != NO_TASK && IsTaskActive(figureState->spriteTask))
    {
        SetSpriteTaskAnimationScript(figureState->spriteTask,
                                     gBattleUnitAnimations[sideCopy].movingAnimation);
    }
    CreateBattleMoveEffectSprite(sideCopy, figure);
}

/*
 * Fifty frames after the start time of the next moving figure of a side, stops that figure,
 * except for large units.
 */
void StopNextBattleFigureMove(u16 a)
{
    u16 v;
    struct BattleUnitInfo *row;

    v = gBattleFire[a].firingOrder[gBattleNextMoveStop[a]];
    row = gBattleUnitInfo;
    row += gBattleSides[a][SIDE_UNIT_TYPE];
    if (v != NO_FIGURE)
    {
        if (gBattleAnimationTimer == gBattleMoveStartTimes[gBattleNextMoveStop[a]] + MOVE_STOP_DELAY)
        {
            if (row->formationKind != LARGE_UNIT_FORMATION)
            {
                StopBattleFigureMove(a, v);
                gBattleNextMoveStop[a]++;
                gBattleFigureMoving[a][v] = 0;
                gBattleMoveEffects[a].switchAnimation[v] = 1;
            }
        }
    }
}

/*
 * Plays the unit's stopping sound for its terrain and gives the given figure of a side its
 * stopping animation.
 */
void StopBattleFigureMove(s32 sideArg, s32 figureArg)
{
    u16 side = sideArg;
    u16 figure = figureArg;
    u8 *base;
    struct BattleFigure *figureState;

    StartSoundEffect(gBattleUnitSounds[gBattleSides[side][SIDE_UNIT_TYPE]]
                         .stopSounds[gBattleSides[side][SIDE_TERRAIN] == TERRAIN_RIVER ? 1 : 0]);
    base = (u8 *)gBattleFigures;
    figureState = (struct BattleFigure *)(figure * FIGURE_SIZE + side * SIDE_FIGURES_SIZE + base);
    if (figureState->spriteTask != NO_TASK && IsTaskActive(figureState->spriteTask))
        SetSpriteTaskAnimationScript(figureState->spriteTask, gBattleUnitAnimations[side].stoppingAnimation);
}

/*
 * When the timer reaches the time of the next shot of a side, makes the planned figure fire,
 * using the function for normal or large units.
 */
void UpdateBattleShots(u16 arg0)
{
    u16 idx;
    u16 val;

    idx = gBattleFire[arg0].currentShot;
    val = gBattleFire[arg0].firingOrder[idx];
    if (val != NO_FIGURE && gBattleAnimationTimer == gBattleFire[arg0].fireTimes[idx])
    {
        gBattleFireHandlers[gBattleUnitInfo[gBattleSides[arg0][SIDE_UNIT_TYPE]].formationKind](arg0, val);
    }
}

/*
 * Makes the given figure of a side fire: firing animation, shot sprites, firing sound for the
 * units that have one, and moves on to the next shot.
 */
void FireBattleFigure(u16 side, s16 figureNumber)
{
    u16 sideCopy;
    u16 figure;
    u8 *base;
    struct BattleFigure *figureState;

    sideCopy = side;
    figure = figureNumber;
    base = (u8 *)gBattleFigures;
    figureState = (struct BattleFigure *)(figure * FIGURE_SIZE + sideCopy * SIDE_FIGURES_SIZE + base);
    if (figureState->spriteTask != NO_TASK && IsTaskActive(figureState->spriteTask))
    {
        if (figureState->spriteTask != NO_TASK && IsTaskActive(figureState->spriteTask))
        {
            SetSpriteTaskAnimationScript(figureState->spriteTask,
                                         gBattleUnitAnimations[sideCopy].firingAnimation);
        }
        CreateBattleShotSprites(sideCopy, figure);
        if (gBattleSides[sideCopy][SIDE_UNIT_TYPE] == 0xF || gBattleSides[sideCopy][SIDE_UNIT_TYPE] == 0x12
            || gBattleSides[sideCopy][SIDE_UNIT_TYPE] == 3)
        {
            StartSoundEffect(gBattleUnitSounds[gBattleSides[sideCopy][SIDE_UNIT_TYPE]]
                                 .fireSounds[gBattleSides[sideCopy][SIDE_WEAPON] - 1]
                                            [gBattleFire[sideCopy].fireSoundCount & 1]);
            gBattleFire[sideCopy].fireSoundCount++;
        }
        gBattleFire[sideCopy].currentShot++;
    }
}

/*
 * Makes the given figure of a side, a large unit, start firing: gives it the firing animation and
 * marks its task as firing, only once.
 */
void FireLargeBattleUnit(u16 side, u16 figure)
{
    if (gTasks[gBattleFigures[side].figures[figure].spriteTask].work.battleFigure.isFiring != 1)
    {
        if (gBattleFigures[side].figures[figure].spriteTask != NO_TASK
            && IsTaskActive(gBattleFigures[side].figures[figure].spriteTask))
        {
            SetSpriteTaskAnimationScript(gBattleFigures[side].figures[figure].spriteTask,
                                         gBattleUnitAnimations[side].firingAnimation);
        }
        gTasks[gBattleFigures[side].figures[figure].spriteTask].work.battleFigure.isFiring = 1;
    }
}

/*
 * When the timer reaches the time of the next impact on a side, calls the impact function for
 * normal or large units with the figure struck.
 */
void UpdateBattleImpacts(u16 arg0)
{
    u16 idx = gBattleImpacts[arg0].nextImpact;
    u16 val = gBattleImpacts[arg0].struckFigures[idx];

    if (val != NO_FIGURE && gBattleAnimationTimer == gBattleImpacts[arg0].impactTimes[idx])
    {
        gBattleImpactHandlers[gBattleUnitInfo[gBattleSides[arg0][SIDE_UNIT_TYPE]].formationKind](arg0, val);
    }
}
