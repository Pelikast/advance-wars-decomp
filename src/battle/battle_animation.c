/*
 * Combat animation: setup and teardown of the battle screen, frame updates, the sound task that
 * plays footsteps, shots and impacts, and the layering of the two sides.
 */

#include "system.h"
#include "battle.h"
#include "title.h"
#include "sound.h"
#include "lib.h"

#define BATTLE_ANIMATION_END_TIME 300
#define NO_TIMER_STOP_TIME        0xFFFF

#define BG0_TILEMAP_VRAM     0x06002000
#define BG1_TILEMAP_VRAM     0x06002800
#define TILEMAP_STAGING_SIZE 0x800

/* Two words of a sprite task's attributes, with the display priority in bits 10-11 of the second. */
struct SpriteTaskAttributes
{
    s32 unk00;
    u32 unk04 : 10;
    u32 priority : 2;
    u32 unk12 : 20;
};

extern u16 gBattleFigureSoundThresholds[2];
extern u16 gBattleFigureSoundThresholdsByHp[];
extern u16 gBattleFootstepSoundCount;
extern s16 gBattleFootstepSounds[][3][2];
extern void (*gBattleHitEffectHandlers[])(u16, u16, u16);
extern u16 gBattleImpactSoundThresholds[2];
extern u16 gBattleImpactSoundThresholdsByHp[];
extern u16 gBattleSceneStartTimes[];
extern s16 gBattleSoundTask;

#define HALFWORD_BITS              16   /* shift used to compare the 16-bit battle timer */
#define BATTLE_STATE_PLAYS_ADVANCE 0x40 /* playsAdvance of gBattleStateFlags */
#define NO_MORE_BATTLE_HITS        0xFF /* terminator in gBattleHitSchedule */
#define HP_PER_DISPLAYED_HP        10   /* HP in one point of the on-screen gauges */

#define BATTLE_PROGRESS_ATTACKER_SHOTS 0x01 /* the attacker has fired */
#define BATTLE_PROGRESS_ATTACKER_FRONT 0x02 /* the attacker is drawn in front */
#define BATTLE_PROGRESS_UNK10          0x10
#define BATTLE_PROGRESS_UNK40          0x40
#define BATTLE_PROGRESS_DEFENDER_FRONT 0x80 /* the defender is drawn in front */

/*
 * Last step of the combat animation task: ends every sprite and task of the battle screen.
 * The arguments are passed on to EndBattleAnimationTasks, which ignores them.
 */
void FinishBattleAnimation(char *unused1, const char *unused2)
{
    ((void *(*)(void *, void *))EndBattleAnimationTasks)(unused1, (void *)unused2);
}

/* Prepares the combat animation from the current side settings, then loads the combat graphics. */
void PrepareBattleScene(void)
{
    PrepareBattleAnimation();
    LoadBattleScreenGraphics();
}

/*
 * Short update of the combat animation: runs the timeline and recoils, advances the timer and
 * goes to the next task step when it reaches 300.
 */
void UpdateBattleAnimationBasic(void)
{
    s32 nextTimer;

    UpdateBattleTimeline();
    UpdateBattleRecoils();
    nextTimer = gBattleAnimationTimer + 1;
    gBattleAnimationTimer = nextTimer;
    if ((nextTimer << HALFWORD_BITS) == (BATTLE_ANIMATION_END_TIME << HALFWORD_BITS))
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Sets the combat state flags to the starting values of a staged scene, with the information
 * display on and no timer stop time.
 */
void InitBattleSceneFlags(void)
{
    gBattleStateFlags.isStaged = 1;
    gBattleStateFlags.keepsSceneryScroll = 0;
    gBattleStateFlags.showsHud = 1;
    gBattleStateFlags.showsOneSide = 0;
    gBattleStateFlags.showsLeftSide = 0;
    gBattleStateFlags.scrollsLeftSide = 1;
    gBattleStateFlags.scrollsRightSide = 1;
    gBattleStateFlags.playsAdvance = 0;
    gBattleStateFlags.timerStopTime = NO_TIMER_STOP_TIME;
}

/*
 * First step of the combat animation task: resets the screen, prepares and loads the animation,
 * starts the sound task, sets up the display and, for some staged scenes, starts the timer later.
 */
void StartBattleAnimation(void)
{
    s16 staged;

    SetBattleScreenCallbacks();
    ResetBattleScreen();
    staged = 1 & *(u8 *)&gBattleStateFlags;
    if (staged == 0)
    {
        *(u16 *)&gDispCnt = staged;
    }
    WriteDisplayRegisters();
    PrepareBattleAnimation();
    LoadBattleScreenGraphics();
    CreateTaskGetIndex(&gBattleSoundTaskScript, 0);
    gBattleSpriteSide = 0;
    gBattleSpriteFigure = 0;
    SetupBattleDisplay();
    BattleBackgroundNoOp();
    if ((1 & *(u8 *)&gBattleStateFlags) && !(BATTLE_STATE_PLAYS_ADVANCE & *(u8 *)&gBattleStateFlags))
    {
        gBattleAnimationTimer = gBattleSceneStartTimes[gBattleTimingKinds[gBattleAttackerSide]];
    }
    WriteDisplayRegisters();
}

/*
 * Runs one frame of the combat animation: timeline, information display, tilemap copies, recoils,
 * side layering and timer, going to the next task step at frame 300.
 */
void UpdateBattleAnimation(void)
{
    UpdateBattleTimeline();
    UpdateBattleInfoDisplay();
    QueueCopy(gBg0TilemapStaging, (void *)BG0_TILEMAP_VRAM, TILEMAP_STAGING_SIZE);
    QueueCopy(gBg1TilemapStaging, (void *)BG1_TILEMAP_VRAM, TILEMAP_STAGING_SIZE);
    if (gBattleAnimationTimer == BATTLE_ANIMATION_END_TIME)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
    UpdateBattleRecoils();
    UpdateBattleSideLayering();
    if (gBattleStateFlags.isStaged)
    {
        if (gBattleStateFlags.timerStopTime != gBattleAnimationTimer)
        {
            gBattleAnimationTimer += 1;
        }
    }
    else
    {
        gBattleAnimationTimer += 1;
    }
}

/*
 * Ends every task of the combat animation still alive (figures, shots, impacts, extra sprites and
 * sound task), then all sprite animations and the current task, and resets the frame skip.
 */
void EndBattleAnimationTasks(void)
{
    s32 i;
    s32 j;

    for (i = 0; i < 2; i++)
    {
        for (j = 0; j < 5; j++)
        {
            if (gBattleFigures[i].figures[j].spriteTask != 0)
            {
                if (gBattleFigures[i].figures[j].spriteTask != -1
                    && IsTaskActive(gBattleFigures[i].figures[j].spriteTask))
                {
                    EndTask(gBattleFigures[i].figures[j].spriteTask);
                    gBattleFigures[i].figures[j].spriteTask = 0;
                }
                if (gBattleFire[i].muzzleFlashTasks[j] != -1
                    && IsTaskActive(gBattleFire[i].muzzleFlashTasks[j]))
                {
                    EndTask(gBattleFire[i].muzzleFlashTasks[j]);
                }
                if (gBattleImpacts[i].tasks[j] != -1 && IsTaskActive(gBattleImpacts[i].tasks[j]))
                {
                    EndTask(gBattleImpacts[i].tasks[j]);
                }
                if (gBattleFigureEffectTasks[i][j] != -1 && IsTaskActive(gBattleFigureEffectTasks[i][j]))
                {
                    EndTask(gBattleFigureEffectTasks[i][j]);
                }
            }
            if (gBattleExtraSpriteTasks[i][j] != -1 && IsTaskActive(gBattleExtraSpriteTasks[i][j]))
            {
                EndTask(gBattleExtraSpriteTasks[i][j]);
            }
        }
    }
    if (gBattleSoundTask != -1 && IsTaskActive(gBattleSoundTask))
    {
        EndTask(gBattleSoundTask);
    }
    EndAllSpriteAnimations();
    EndTask(gCurrentTask);
    ResetFrameSkip();
}

/*
 * Setup of the combat sound task: records its task number, clears the footstep counters and sets,
 * from each side's HP, how many events are needed before each sound.
 */
void InitBattleSoundTask(void)
{
    gBattleSoundTask = gCurrentTask;
    gBattleFootstepSoundCount = 0;
    gBattleFootstepCount = 0;
    gBattleFigureSoundThresholds[0] = gBattleFigureSoundThresholdsByHp[gBattleSides[0][SIDE_HP]];
    gBattleFigureSoundThresholds[1] = gBattleFigureSoundThresholdsByHp[gBattleSides[1][SIDE_HP]];
    gBattleImpactSoundThresholds[0] = gBattleImpactSoundThresholdsByHp[gBattleSides[0][SIDE_HP]];
    gBattleImpactSoundThresholds[1] = gBattleImpactSoundThresholdsByHp[gBattleSides[1][SIDE_HP]];
}

/*
 * Plays a footstep sound for the attacker's terrain and the weather when enough step cues have
 * been counted, then handles the shot and impact sounds of both sides.
 */
void UpdateBattleSoundTask(void)
{
    u16 side = gBattleAttackerSide;

    if ((u32)gBattleFootstepCount >= (u32)gBattleFigureSoundThresholds[side])
    {
        StartSoundEffect(gBattleFootstepSounds[gBattleSides[side][SIDE_TERRAIN]][gBattleWeather]
                                              [gBattleFootstepSoundCount & 1]);
        gBattleFootstepSoundCount++;
        gBattleFootstepCount = 0;
    }
    PlayBattleShotAndImpactSounds(0);
    PlayBattleShotAndImpactSounds(1);
}

/*
 * Plays the firing sound of the side's unit and weapon, and an impact sound, each time enough
 * shots or impacts have been counted; each alternates between two sounds.
 */
void PlayBattleShotAndImpactSounds(u16 side)
{
    struct BattleFire *fireBase;
    struct BattleSideImpacts *impactsBase;
    struct BattleFire *fire;
    struct BattleSideImpacts *impacts;
    u8 *soundBase;
    s32 soundOffset;

    fireBase = gBattleFire;
    fire = fireBase + side;
    if (fire->shotsSinceSound >= gBattleFigureSoundThresholds[side] + 1)
    {
        StartSoundEffect(gBattleUnitSounds[gBattleSides[side][SIDE_UNIT_TYPE]]
                             .fireSounds[gBattleSides[side][SIDE_WEAPON] - 1][1 & fire->fireSoundCount]);
        fire->fireSoundCount++;
        fire->shotsSinceSound = 0;
    }
    impactsBase = gBattleImpacts;
    impacts = impactsBase + side;
    if (impacts->impactsSinceSound >= gBattleImpactSoundThresholds[side] + 1)
    {
        soundBase = (u8 *)gBattleImpactSounds;
        soundOffset = (1 & impacts->impactSoundCount) << 1;
        soundBase += 4;
        StartSoundEffect(*(s16 *)(soundBase + soundOffset));
        impacts->impactSoundCount++;
        impacts->impactsSinceSound = 0;
    }
}

/*
 * Updates HP gauges, CO portraits and HP numbers, unless a staged scene hides them, then updates
 * the background scroll of both sides.
 */
void UpdateBattleInfoDisplay(void)
{
    if (gBattleStateFlags.isStaged)
    {
        if (gBattleStateFlags.showsHud)
        {
            UpdateBattleHpGauges();
            UpdateBattleCoPortraits();
            UpdateBattleHpNumbers();
        }
    }
    else
    {
        UpdateBattleHpGauges();
        UpdateBattleCoPortraits();
        UpdateBattleHpNumbers();
    }
    UpdateBattleBackgroundScroll(0);
    UpdateBattleBackgroundScroll(1);
}

/*
 * Lowers the HP gauge of each side by one point per frame until it matches the side's current HP
 * on the 0-10 scale.
 */
void UpdateBattleHpGauges(void)
{
    u16 sideHp;

    sideHp = gBattleSides[0][SIDE_HP];
    if (gBattleGaugeValues[0] != 0)
    {
        if (Div(gBattleGaugeValues[0] - 1, 10) + 1 == sideHp)
        {
        }
        else
        {
            goto lowerLeftGauge;
        }
    }
    else if (sideHp != 0)
    {
lowerLeftGauge:
        gBattleGaugeValues[0] = gBattleGaugeValues[0] - 1;
        DrawLeftBattleHpGauge(gBattleGaugeValues[0]);
    }

    sideHp = gBattleSides[1][SIDE_HP];
    if (gBattleGaugeValues[1] != 0)
    {
        if (Div(gBattleGaugeValues[1] - 1, 10) + 1 == sideHp)
        {
        }
        else
        {
            goto lowerRightGauge;
        }
    }
    else if (sideHp != 0)
    {
lowerRightGauge:
        gBattleGaugeValues[1] = gBattleGaugeValues[1] - 1;
        DrawRightBattleHpGauge(gBattleGaugeValues[1]);
    }
}

/* Sets the display priority of the sprite belonging to a task, if that task exists. */
void SetSpriteTaskPriority(s16 task, u16 priority)
{
    struct SpriteTaskAttributes attributes;

    if (task != NO_TASK && IsTaskActive(task))
    {
        attributes = ((struct SpriteTaskAttributes (*)(s16))GetSpriteTaskAttributes)(task);
        attributes.priority = priority;
        ((void (*)(s16, struct SpriteTaskAttributes))SetSpriteTaskAttributes)(task, attributes);
    }
}

/* Checks the planned hits on one side. */
void UpdateBattleHits(u16 side)
{
    CheckScheduledBattleHits(side);
}

/*
 * When the timer reaches the time of the next planned group of hits on a side, applies that
 * group.
 */
void CheckScheduledBattleHits(u16 side)
{
    if (gBattleAnimationTimer == gBattleHitSchedule[side].groupTimes[gBattleHitSchedule[side].nextGroup])
    {
        u16 figure = gBattleHitSchedule[side].struckFigures[gBattleHitSchedule[side].nextGroup];
        u16 hitCount = gBattleHitSchedule[side].groupHitCounts[gBattleHitSchedule[side].nextGroup];
        gCurrentBattleProjectile[0] = figure;
        gCurrentBattleProjectile[1] = hitCount;
        if (figure + hitCount < NO_MORE_BATTLE_HITS)
        {
            ApplyBattleHits(side, figure, hitCount);
        }
    }
}

/*
 * Applies a group of hits to a side: lowers the HP of each target figure and of the side, starts
 * the matching hit effect, and flags a large unit for destruction when no HP will remain.
 */
void ApplyBattleHits(u16 side, s32 unused, u16 hitCount)
{
    u16 i;
    u16 figure;
    void (*handler)(u16, u16, u16);

    i = 0;
    gBattleHpNumberDirty[side] = 1;
    while (hitCount != 0)
    {
        handler =
            gBattleHitEffectHandlers[gBattleHitSchedule[side].effectKinds[gBattleHitSchedule[side].nextHit]];
        figure = gBattleHitSchedule[side].struckFigures[gBattleHitSchedule[side].nextGroup + i];
        gBattleSides[side][SIDE_HP] -=
            gBattleFigures[side].figures[figure].hpBefore - gBattleFigures[side].figures[figure].hpAfter;
        gBattleFigures[side].figures[figure].hpBefore = gBattleFigures[side].figures[figure].hpAfter;
        gCurrentBattleProjectile[0] = figure;
        gCurrentBattleProjectile[1] = i;
        handler(side, figure, gBattleHitSchedule[side].nextHit);
        if (figure == gBattleMainFigure[side]
            && gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].formationKind == 1
            && gBattleSides[side][SIDE_FINAL_HP] == 0)
        {
            gLargeUnitDestructionStarted[side][figure] = 1;
        }
        i++;
        hitCount--;
        gBattleHitSchedule[side].nextHit++;
    }
    gBattleHitSchedule[side].nextGroup++;
}

/*
 * Brings the attacker to the front once the attacker has fired, then the defender once the
 * defender's side is complete.
 */
void UpdateBattleSideLayering(void)
{
    u8 progress;

    if ((gBattleProgressFlags & (BATTLE_PROGRESS_ATTACKER_SHOTS | BATTLE_PROGRESS_ATTACKER_FRONT))
        == BATTLE_PROGRESS_ATTACKER_SHOTS)
    {
        BringBattleAttackerToFront();
        gBattleProgressFlags |= BATTLE_PROGRESS_ATTACKER_FRONT;
    }
    progress = BATTLE_PROGRESS_UNK10 | gBattleProgressFlags;
    gBattleProgressFlags = progress;
    if ((progress & (BATTLE_PROGRESS_DEFENDER_FRONT | BATTLE_PROGRESS_UNK40 | BATTLE_PROGRESS_UNK10))
        == (BATTLE_PROGRESS_UNK40 | BATTLE_PROGRESS_UNK10))
    {
        BringBattleDefenderToFront();
        gBattleProgressFlags |= BATTLE_PROGRESS_DEFENDER_FRONT;
    }
}

/*
 * Sets background priorities and gives all sprites of the attacking side the attacker's priority
 * and those of the defending side the other one.
 */
void BringBattleAttackerToFront(void)
{
    s16(*extraSprites)[5];
    struct BattleHitSchedule *hits;
    struct BattleFire *fire;

    SetBattleBgPriorities(gBattleHitTimeRows[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleFigures[0].figures[0].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleFigures[0].figures[1].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleFigures[0].figures[2].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleFigures[0].figures[3].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleFigures[0].figures[4].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleFigures[1].figures[0].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleFigures[1].figures[1].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleFigures[1].figures[2].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleFigures[1].figures[3].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleFigures[1].figures[4].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    extraSprites = gBattleExtraSpriteTasks;
    SetSpriteTaskPriority(extraSprites[0][0], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(extraSprites[0][1], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(extraSprites[0][2], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(extraSprites[0][3], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(extraSprites[0][4], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(extraSprites[1][0], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(extraSprites[1][1], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(extraSprites[1][2], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(extraSprites[1][3], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(extraSprites[1][4], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    hits = gBattleHitSchedule;
    SetSpriteTaskPriority(hits[0].hitSpriteTasks[0], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(hits[0].hitSpriteTasks[1], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(hits[0].hitSpriteTasks[2], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(hits[0].hitSpriteTasks[3], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(hits[0].hitSpriteTasks[4], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(hits[1].hitSpriteTasks[0], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(hits[1].hitSpriteTasks[1], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(hits[1].hitSpriteTasks[2], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(hits[1].hitSpriteTasks[3], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(hits[1].hitSpriteTasks[4], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    fire = gBattleFire;
    SetSpriteTaskPriority(fire[0].muzzleFlashTasks[0], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(fire[0].muzzleFlashTasks[1], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(fire[0].muzzleFlashTasks[2], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(fire[0].muzzleFlashTasks[3], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(fire[0].muzzleFlashTasks[4], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(fire[1].muzzleFlashTasks[0], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(fire[1].muzzleFlashTasks[1], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(fire[1].muzzleFlashTasks[2], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(fire[1].muzzleFlashTasks[3], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(fire[1].muzzleFlashTasks[4], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
}

/*
 * Sets the background priorities, gives all sprites of the defending side the defender's priority
 * and those of the attacking side the other one, and records that the defender is now in front.
 */
void BringBattleDefenderToFront(void)
{
    SetBattleBgPriorities(gBattleAttackerSide);
    gBattleDefenderInFront = 1;

    SetSpriteTaskPriority(gBattleFigures[0].figures[0].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleFigures[0].figures[1].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleFigures[0].figures[2].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleFigures[0].figures[3].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleFigures[0].figures[4].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleFigures[1].figures[0].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleFigures[1].figures[1].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleFigures[1].figures[2].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleFigures[1].figures[3].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleFigures[1].figures[4].spriteTask,
                          gBattleSidePriorities[gBattleAttackerSide]);

    SetSpriteTaskPriority(gBattleExtraSpriteTasks[0][0], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleExtraSpriteTasks[0][1], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleExtraSpriteTasks[0][2], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleExtraSpriteTasks[0][3], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleExtraSpriteTasks[0][4], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleExtraSpriteTasks[1][0], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleExtraSpriteTasks[1][1], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleExtraSpriteTasks[1][2], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleExtraSpriteTasks[1][3], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleExtraSpriteTasks[1][4], gBattleSidePriorities[gBattleAttackerSide]);

    SetSpriteTaskPriority(gBattleHitSchedule[0].hitSpriteTasks[0],
                          gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleHitSchedule[0].hitSpriteTasks[1],
                          gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleHitSchedule[0].hitSpriteTasks[2],
                          gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleHitSchedule[0].hitSpriteTasks[3],
                          gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleHitSchedule[0].hitSpriteTasks[4],
                          gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleHitSchedule[1].hitSpriteTasks[0],
                          gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleHitSchedule[1].hitSpriteTasks[1],
                          gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleHitSchedule[1].hitSpriteTasks[2],
                          gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleHitSchedule[1].hitSpriteTasks[3],
                          gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleHitSchedule[1].hitSpriteTasks[4],
                          gBattleSidePriorities[gBattleAttackerSide]);

    SetSpriteTaskPriority(gBattleFire[0].muzzleFlashTasks[0], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleFire[0].muzzleFlashTasks[1], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleFire[0].muzzleFlashTasks[2], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleFire[0].muzzleFlashTasks[3], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleFire[0].muzzleFlashTasks[4], gBattleSidePriorities[gBattleAttackerSide ^ 1]);
    SetSpriteTaskPriority(gBattleFire[1].muzzleFlashTasks[0], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleFire[1].muzzleFlashTasks[1], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleFire[1].muzzleFlashTasks[2], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleFire[1].muzzleFlashTasks[3], gBattleSidePriorities[gBattleAttackerSide]);
    SetSpriteTaskPriority(gBattleFire[1].muzzleFlashTasks[4], gBattleSidePriorities[gBattleAttackerSide]);
}
