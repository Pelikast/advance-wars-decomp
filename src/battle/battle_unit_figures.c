/*
 * Combat animation figures: setup and per-frame update of the sprites, tiles, hovering, firing,
 * recoil and destruction of the units shown in the battle screen.
 */

#include "system.h"
#include "battle.h"
#include "sound.h"

#define ADVANCE_FRAMES 50

#define ANIMATION_SIGNAL_FIRE 0x1C

extern u16 gBattleAdvanceStartOffsets[][2];
extern s16 gBattleAdvanceSpeeds[];
extern s16 gBattleFigureHoverOffsets[];
extern s16 gBattleUnitFireSounds[][6][2];
extern u16 gLargeAttackerDestructionOffsets[];
extern u16 gLargeAttackerFallSpeeds[];
extern s16 gLargeAttackerHoverOffsets[];
extern u16 gLargeHoveringUnitDestructionOffsets[];
extern u16 gLargeHoveringUnitFallSpeeds[];

/* OAM entry of a battle sprite, read from and written to a sprite task as two words. */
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
    u32 matrixNumber : 3;
    u32 hFlip : 1;
    u32 vFlip : 1;
    u32 size : 2;
    u16 tileNumber : 10;
    u16 priority : 2;
    u16 paletteNumber : 4;
    u16 affineParam;
};

struct BattleSpriteOamWords
{
    u32 word0;
    u32 word1;
};

/* 24 unit graphics per terrain in the figure position tables. */
#define UNIT_GRAPHICS_COUNT  24
#define POSITIONS_PER_FIGURE 2
#define FIGURES_PER_SIDE     5
#define POSITIONS_PER_SIDE   (FIGURES_PER_SIDE * POSITIONS_PER_FIGURE)
#define POSITIONS_PER_HP     (2 * POSITIONS_PER_SIDE)

#define TILE_BYTES       32
#define SIDE_TILE_OFFSET 0x100
#define OBJ_TILE_VRAM    0x06010000

#define MAIN_PART_FRAME_SIZE   0x480
#define SECOND_PART_FRAME_SIZE 0x100
#define SECOND_PART_FRAME_BASE 0x2D00
#define SECOND_PART_TILE_SLOT  0x28
#define NO_TILE_SLOT           0xFFFF
#define TILE_NUMBER_MASK       0x3FF
#define SPRITE_FLAGS_MASK      0xFC00

#define DESTRUCTION_OFFSET_SIDE_STRIDE          10
#define DESTRUCTION_EFFECT_MASK                 0xF
#define DESTRUCTION_TIMER_INACTIVE              0xFF
#define LARGE_UNIT_DESTRUCTION_EFFECTS          3
#define LARGE_UNIT_FALL_SOUND                   0x23
#define LARGE_UNIT_FALL_FRAMES                  0x64
#define LARGE_HOVERING_UNIT_FALL_SPEED_Y        0x20
#define LARGE_HOVERING_UNIT_FALL_ACCELERATION_Y 0x10
#define LARGE_ATTACKER_FALL_SPEED_Y             0x10
#define LARGE_ATTACKER_FALL_ACCELERATION_Y      8
#define HOVER_CYCLE_LENGTH                      0x90
#define LARGE_ATTACKER_HOVER_CYCLE              0xC0

#define TILES_PER_FIGURE                   8
#define LARGE_ATTACKER_SPRITE_PRIORITY     2
#define NO_FIRING_FIGURE                   0xFF
#define LARGE_ATTACKER_DESTRUCTION_EFFECTS 5
#define SHOT_DELAY_STEP                    5
#define BATTLE_FLAG_STAGED                 0x01
#define BATTLE_FLAG_SHOW_APPROACH          0x40

/*
 * Setup step of an advancing combat figure's sprite: places it at the position for its terrain
 * and HP, normally starts the attacker further out and advances it for 50 frames, and installs
 * the sprite callback of its unit type and weapon.
 */
void InitAdvancingBattleFigureSprite(void)
{
    s16 offset;
    s32 x;
    u16 *positions;
    u16 *scrollX;
    u16 *scrollY;

    gTasks[gCurrentTask].work.battleFigureAnim.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.battleFigureAnim.figure = gBattleSpriteFigure;
    SetBattleFigureSpriteAttributes(gBattleSpriteSide, gBattleSpriteFigure, gCurrentTask);
    positions =
        (u16 *)gBattleFigurePositions2[gBattleSides[gBattleSpriteSide][SIDE_TERRAIN] * 24
                                       + gBattleUnitInfo[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]]
                                             .graphicsIndex];
    offset = gBattleAdvanceStartOffsets[gBattleSpriteSide][gBattleAttackerSide];
    if ((*(u8 *)&gBattleStateFlags & 1) && !(*(u8 *)&gBattleStateFlags & 0x40))
        offset = 0;
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseX =
        positions[gBattleSpriteFigure * 2
                  + (gBattleSides[gBattleSpriteSide][SIDE_HP] * 20 + gBattleSpriteSide * 10)];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x =
        (x = gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseX + offset);
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseY =
        positions[gBattleSpriteFigure * 2
                  + (gBattleSides[gBattleSpriteSide][SIDE_HP] * 20 + gBattleSpriteSide * 10) + 1];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y =
        gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseY;
    StartAttackerFigureAdvance(gBattleSpriteSide, gBattleSpriteFigure,
                               gBattleAdvanceSpeeds[gBattleSpriteSide], ADVANCE_FRAMES);
    scrollX = gBattleScrollXPointers[gBattleSpriteSide];
    scrollY = gBattleScrollYPointers[gBattleSpriteSide];
    SetSpriteTaskPosition(gCurrentTask,
                          gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x - *scrollX,
                          gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y - *scrollY);
    SetSpriteTaskCallback(
        gCurrentTask,
        (s32)gBattleUnitSpriteScripts[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]]
                                     [gBattleSides[gBattleSpriteSide][SIDE_WEAPON]][SPRITE_CALLBACK]);
}

/*
 * Per-frame update of a combat figure: applies motion, hit flash, shake and recoil, places its
 * sprite, and plays the unit's next firing sound when the animation script gives the fire
 * signal.
 */
void UpdateBattleFigureWithFireSound(void)
{
    struct BattleFigure *figure;
    u8 *base;
    u16 side, figureNumber, signal, hit;
    u16 *scrollX, *scrollY;
    s32 dx, dy;
    u16 x, y;
    s32 soundOffset;

    side = gTasks[gCurrentTask].work.battleFigureAnim.side;
    figureNumber = gTasks[gCurrentTask].work.battleFigureAnim.figure;
    signal = TakeSpriteTaskAnimationSignal(gCurrentTask);
    MoveBattleFigure(side, figureNumber);
    hit = UpdateBattleFigureHitFlash(side, figureNumber, gCurrentTask);
    scrollX = gBattleScrollXPointers[side];
    scrollY = gBattleScrollYPointers[side];

    if (signal == ANIMATION_SIGNAL_FIRE)
    {
        soundOffset = (gBattleFire[side].fireSoundCount & 1) * 2 + (gBattleSides[side][SIDE_WEAPON] - 1) * 4
                      + gBattleSides[side][SIDE_UNIT_TYPE] * 24;
        StartSoundEffect(*(s16 *)(soundOffset + (u8 *)gBattleUnitFireSounds));
        gBattleFire[side].fireSoundCount++;
    }

    base = (u8 *)gBattleFigures;
    figure = (struct BattleFigure *)(figureNumber * sizeof(struct BattleFigure)
                                     + side * sizeof(struct BattleSideFigures) + base);
    figure->x += gBattleHitShakeOffsets[side][hit];
    do
    {
        do
        {
            do
            {
                figure->y -= gBattleRecoilOffsets2[gBattleRecoil[side].step];
            } while (0);
        } while (0);
    } while (0);
    x = figure->x - *scrollX;
    dx = x << 16;
    y = figure->y - *scrollY;
    dy = y << 16;
    ((void (*)(s32, s32, s32))SetSpriteTaskPosition)(gCurrentTask, dx >> 16, dy >> 16);
}

/*
 * Sprite callback of two-part combat figures (task arg0): replaces the tile number of sprite
 * entry arg1 with its fixed video memory slot and, when the frame of that part changes, loads
 * the matching tiles.
 */
void RemapTwoPartFigureTiles(u16 taskNumber, u16 *spriteEntry)
{
    struct BattleSpriteOam oam;
    u16 frame;
    u16 tile;
    u16 side;
    u16 slot;

    ReadSpriteTaskAttributes((s16)taskNumber, &oam);
    frame = (spriteEntry[2] - oam.tileNumber) & TILE_NUMBER_MASK;

    if (gTwoPartFigureTileSlots[frame] != NO_TILE_SLOT)
    {
        side = gTasks[(s16)taskNumber].work.battleFigureAnim.side;
        slot = gTasks[(s16)taskNumber].work.battleFigureAnim.figure;
        tile = gTwoPartFigureTileSlots[frame];
        spriteEntry[2] = tile + (spriteEntry[2] & SPRITE_FLAGS_MASK) + oam.tileNumber;

        if (tile == 0)
        {
            if (gTasks[(s16)taskNumber].work.battleFigureAnim.frameCounter != frame
                && (s16)taskNumber == gBattleFigures[side].figures[slot].spriteTask)
            {
                gTasks[(s16)taskNumber].work.battleFigureAnim.frameCounter = frame;
                LoadTwoPartFigureMainTiles(side, slot, gTwoPartFigureFrameByTile[frame]);
            }
        }

        if (tile == SECOND_PART_TILE_SLOT)
        {
            if (gTasks[(s16)taskNumber].work.battleFigureAnim.secondaryFrame != frame
                && (s16)taskNumber == gBattleFigures[side].figures[slot].spriteTask)
            {
                gTasks[(s16)taskNumber].work.battleFigureAnim.secondaryFrame = frame;
                LoadTwoPartFigureSecondTiles(side, slot, gTwoPartFigureFrameByTile[frame]);
            }
        }
    }
}

/* Loads the tiles of both parts of a two-part combat figure. */
void LoadTwoPartFigureTiles(u16 side, u16 figure, u16 frame)
{
    LoadTwoPartFigureMainTiles(side, figure, frame);
    LoadTwoPartFigureSecondTiles(side, figure, frame);
}

/*
 * Queues the copy to sprite video memory of the 36 tiles of the main part of a two-part figure:
 * side arg0, figure arg1, frame arg2; the tile set depends on the figure's HP.
 */
void LoadTwoPartFigureMainTiles(u16 side, u16 figure, u16 frame)
{
    u8 *base;
    u32 shifted;
    u16 *unitType;
    u16 frameOffset;
    u16 tileIndex;
    u16 tileSet;
    u32 source;

    base = (u8 *)gBattleSides;
    shifted = (u32)(side << 4);
    base = base + 2;
    unitType = (u16 *)(shifted + (u32)base);
    frameOffset = frame * 0x480;
    tileIndex = ((side << 8) + gBattleUnitInfo[*unitType].tilesPerFigure * figure) << 5;
    tileSet = gBattleFigureTileSetByHp[gBattleFigures[side].figures[figure].hpBefore];
    source = (u32)gBattleUnitAnimations[side].tiles[tileSet] + frameOffset;
    QueueCopy((const void *)source, (void *)((u32)tileIndex + 0x06010000), 0x480);
}

/*
 * Queues the copy to sprite video memory, 0x28 tiles after the main part, of the 8 tiles of the
 * second part of a two-part figure: side arg0, figure arg1, frame arg2.
 */
void LoadTwoPartFigureSecondTiles(u16 side, u16 figure, s32 frame)
{
    u8 *base;
    u32 shifted;
    u16 *unitType;
    u32 frameOffset;
    u16 tileIndex;
    u16 tileSet;
    u32 source;

    base = (u8 *)gBattleSides;
    shifted = (u32)(side << 4);
    base = base + 2;
    unitType = (u16 *)(shifted + (u32)base);
    frameOffset = ((u32)(frame << 0x18) + 0x2D000000) >> 16;
    tileIndex = (u16)(((side << 8) + gBattleUnitInfo[*unitType].tilesPerFigure * figure + 0x28) << 5);
    tileSet = gBattleFigureTileSetByHp[gBattleFigures[side].figures[figure].hpBefore];
    source = (u32)gBattleUnitAnimations[side].tiles[tileSet] + frameOffset;
    QueueCopy((const void *)source, (void *)((u32)tileIndex + 0x06010000), 0x100);
}

/*
 * Per-frame update of a large hovering combat unit that does not fire: hovering, hit shake and
 * recoil, and when its destruction is requested, its fall with a sound and a short series of hit
 * effects.
 */
void UpdateLargeHoveringUnit(void)
{
    struct BattleFigureMotion motion;
    u16 *scrollY;
    u16 side, figure;
    s16 hit;
    u16 i;
    s32 timer;

    side = gTasks[gCurrentTask].work.battleFigureAnim.side;
    figure = gTasks[gCurrentTask].work.battleFigureAnim.figure;

    gBattleFigures[side].figures[figure].destructionTimer += gLargeUnitDestructionTimerStep[side][figure];
    timer = gBattleFigures[side].figures[figure].destructionTimer;
    if ((timer & 0xF) == 1)
    {
        gBattleFigures[side].figures[figure].destructionEffectIndex++;
        if (gBattleFigures[side].figures[figure].destructionEffectIndex == 3)
        {
            gLargeUnitDestructionTimerStep[side][figure] = 0;
            gBattleFigures[side].figures[figure].destructionTimer = 0xFF;
        }

        i = gBattleFigures[side].figures[figure].destructionEffectIndex;
        gBattleFigures[side].figures[i].x = gBattleFigures[side].figures[gBattleMainFigure[side]].x
                                            + gLargeHoveringUnitDestructionOffsets[side * 10 + i * 2];
        gBattleFigures[side].figures[i].y = gBattleFigures[side].figures[gBattleMainFigure[side]].y
                                            + gLargeHoveringUnitDestructionOffsets[side * 10 + i * 2 + 1];

        CreateBattleHitSpriteWithoutDamage(side, i);
    }

    MoveBattleFigure(side, figure);
    hit = UpdateLargeUnitHitFlash(side, figure, gCurrentTask);
    scrollY = *(u16 **)(side * 4 + (u8 *)gBattleScrollYPointers);

    gBattleFigures[side].figures[figure].x += gBattleHitShakeOffsets[side][hit];
    gBattleFigures[side].figures[figure].y -= gBattleRecoilOffsets2[gBattleRecoil[side].step];

    if (gLargeUnitDestructionStarted[side][figure] == 0)
    {
        if (gBattleFigures[side].figures[figure].destructionTimer == 0)
            ApplyBattleFigureHover(side, figure, gCurrentTask);
    }
    else
    {
        StartSoundEffect(0x23);
        gLargeUnitDestructionStarted[side][figure] = 0;
        gLargeUnitDestructionTimerStep[side][figure] = 1;
        gBattleFigures[side].figures[figure].motionFrame = 0;

        motion.side = side;
        motion.figure = figure;
        motion.speedX = gLargeHoveringUnitFallSpeeds[side * 2];
        motion.accelerationX = gLargeHoveringUnitFallSpeeds[side * 2 + 1];
        motion.speedY = 0x20;
        motion.accelerationY = 0x10;
        motion.frameCount = 0x64;
        SetBattleFigureMotion(&motion);
    }

    SetSpriteTaskPosition(gCurrentTask, gBattleFigures[side].figures[figure].x,
                          gBattleFigures[side].figures[figure].y - *scrollY);
}

/*
 * Moves figure arg1 of side arg0 up or down by the next step of a 144-frame hovering cycle, whose
 * counter is kept in sprite task arg2.
 */
void ApplyBattleFigureHover(u16 side, u16 figure, s16 taskNumber)
{
    u8 *tasks = (u8 *)gTasks;
    u32 *frameCounter;
    s16 *hoverOffsets;
    s16 *hoverOffset;
    u8 *figures;
    struct BattleFigure *battleFigure;
    s32 taskOffset;
    s32 offset;

    taskOffset = taskNumber * 0x60;
    tasks += 0x28;
    frameCounter = (u32 *)(taskOffset + tasks);
    if (++(*frameCounter) == 0x90)
        *frameCounter = 0;
    hoverOffsets = gBattleFigureHoverOffsets;
    hoverOffset = &hoverOffsets[*frameCounter];
    figures = (u8 *)gBattleFigures;
    battleFigure = (struct BattleFigure *)(figures + (figure * 0x24 + side * 0xB4));
    offset = *hoverOffset;
    battleFigure->y += offset;
}

/*
 * Applies the next step of a 192-frame hovering cycle to figure arg1 of side arg0 (counter in
 * sprite task arg2) or, if its destruction has just been requested, plays a sound and starts its
 * fall.
 */
void UpdateLargeAttackerHoverOrFall(u16 side, u16 figure, s16 taskNumber)
{
    struct BattleFigureMotion motion;
    s16 hoverOffset;
    s32 y;

    if (gLargeUnitDestructionStarted[side][figure] == 0)
    {
        gTasks[taskNumber].work.battleFigureAnim.frameCounter++;
        if (gTasks[taskNumber].work.battleFigureAnim.frameCounter == LARGE_ATTACKER_HOVER_CYCLE)
        {
            gTasks[taskNumber].work.battleFigureAnim.frameCounter = 0;
        }
        hoverOffset = gLargeAttackerHoverOffsets[gTasks[taskNumber].work.battleFigureAnim.frameCounter];
        y = gBattleFigures[side].figures[figure].y;
        gBattleFigures[side].figures[figure].y = y + hoverOffset;
    }
    else
    {
        StartSoundEffect(LARGE_UNIT_FALL_SOUND);
        gLargeUnitDestructionStarted[side][figure] = 0;
        gLargeUnitDestructionTimerStep[side][figure] = 1;
        gBattleFigures[side].figures[figure].motionFrame = 0;
        motion.side = side;
        motion.figure = figure;
        motion.speedX = gLargeAttackerFallSpeeds[side * 2];
        motion.accelerationX = gLargeAttackerFallSpeeds[side * 2 + 1];
        motion.speedY = LARGE_ATTACKER_FALL_SPEED_Y;
        motion.accelerationY = LARGE_ATTACKER_FALL_ACCELERATION_Y;
        motion.frameCount = LARGE_UNIT_FALL_FRAMES;
        SetBattleFigureMotion(&motion);
    }
}

/*
 * Sets up the sprite of a large combat unit shown in place: side, figure, palette, tiles,
 * priority, direction and starting position, which does not depend on HP.
 */
void SetupLargeUnitSprite(void)
{
    struct BattleSpriteOam oam;
    u16 pal;
    u16 prio;
    u16 *positions;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.battleFigureAnim.frameCounter = gBattleSpriteFigure * 8;
    gTasks[gCurrentTask].work.battleFigureAnim.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.battleFigureAnim.figure = gBattleSpriteFigure;
    oam.hFlip = gBattleSpriteSide ^ 1;
    pal = gBattleSpritePalettes[gBattleSpriteSide][0];
    oam.paletteNumber = pal;
    oam.tileNumber = gBattleSpriteSide * SIDE_TILE_OFFSET;
    prio = gBattleSpritePriorities[gBattleSpriteSide ^ gBattleAttackerSide];
    oam.priority = prio;
    ((void (*)(s16, struct BattleSpriteOamWords))SetSpriteTaskAttributes)(
        gCurrentTask, *(struct BattleSpriteOamWords *)&oam);
    positions =
        (u16 *)gBattleFigurePositions2[gBattleSides[gBattleSpriteSide][SIDE_TERRAIN] * UNIT_GRAPHICS_COUNT
                                       + gBattleUnitInfo[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]]
                                             .graphicsIndex];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseX =
        positions[(gBattleSpriteSide * FIGURES_PER_SIDE + gBattleSpriteFigure) * POSITIONS_PER_FIGURE];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x =
        gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseX;
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseY =
        positions[(gBattleSpriteSide * FIGURES_PER_SIDE + gBattleSpriteFigure) * POSITIONS_PER_FIGURE + 1];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y =
        gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseY;
    SetSpriteTaskPosition(gCurrentTask, gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x,
                          gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y);
}

/*
 * Per-frame update of a large combat unit that stays in place: applies hit flash, shake and
 * recoil, then places its sprite.
 */
void UpdateLargeUnitSprite(void)
{
    u16 side;
    u16 figure;
    u16 hit;
    u16 *scrollY;
    u8 *base;
    s32 offset;
    struct BattleFigure *entry;

    side = gTasks[gCurrentTask].work.battleFigureAnim.side;
    figure = gTasks[gCurrentTask].work.battleFigureAnim.figure;
    hit = UpdateLargeUnitHitFlash(side, figure, gCurrentTask);
    scrollY = *(u16 **)((u8 *)gBattleScrollYPointers + side * 4);
    base = (u8 *)gBattleFigures;
    offset = figure * 36 + side * 180;
    entry = (struct BattleFigure *)(base + offset);
    entry->x += gBattleHitShakeOffsets[side][hit];
    entry->y -= gBattleRecoilOffsets2[gBattleRecoil[side].step];
    SetSpriteTaskPosition(gCurrentTask, entry->x, entry->y - *scrollY);
}

/*
 * Sets up the sprite of a large combat unit that fires, with the attacker's horizontal start
 * offset, a fixed priority of 2 and a reset hovering cycle.
 */
void SetupLargeAttackerSprite(void)
{
    struct BattleSpriteOam oam;
    u16 pal;
    s16 offset;
    s32 x;
    struct BattleFigurePosition *positions;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.battleFigureAnim.frameCounter = gBattleSpriteFigure * TILES_PER_FIGURE;
    gTasks[gCurrentTask].work.battleFigureAnim.secondaryFrame = 0;
    gTasks[gCurrentTask].work.battleFigureAnim.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.battleFigureAnim.figure = gBattleSpriteFigure;
    oam.hFlip = gBattleSpriteSide ^ 1;
    pal = gBattleSpritePalettes[gBattleSpriteSide][0];
    oam.paletteNumber = pal;
    oam.tileNumber = gBattleSpriteSide * SIDE_TILE_OFFSET;
    oam.priority = LARGE_ATTACKER_SPRITE_PRIORITY;
    *(s16 *)gCurrentBattleProjectile = oam.priority;
    ((void (*)(s16, struct BattleSpriteOamWords))SetSpriteTaskAttributes)(
        gCurrentTask, *(struct BattleSpriteOamWords *)&oam);

    positions = (struct BattleFigurePosition *)
        gBattleFigurePositions2[gBattleSides[gBattleSpriteSide][SIDE_TERRAIN] * UNIT_GRAPHICS_COUNT
                                + gBattleUnitInfo[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]]
                                      .graphicsIndex];
    offset = gBattleAdvanceStartOffsets[gBattleSpriteSide][gBattleAttackerSide];
    if (*(u8 *)&gBattleStateFlags & BATTLE_FLAG_STAGED)
    {
        if (!(*(u8 *)&gBattleStateFlags & BATTLE_FLAG_SHOW_APPROACH))
            offset = 0;
    }
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseX =
        positions[gBattleSpriteSide * FIGURES_PER_SIDE + gBattleSpriteFigure].x;
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x =
        (x = gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseX) + offset;
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseY =
        positions[gBattleSpriteSide * FIGURES_PER_SIDE + gBattleSpriteFigure].y;
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y =
        gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseY;
    StartAttackerFigureAdvance(gBattleSpriteSide, gBattleSpriteFigure, 0, ADVANCE_FRAMES);
    SetSpriteTaskPosition(gCurrentTask,
                          (x = gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x) + offset,
                          gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y);
}

/*
 * Per-frame update of a large hovering combat unit that fires: creates its shots and firing sounds
 * at the planned times, and applies motion, hovering, hit shake, recoil and repeated destruction
 * effects.
 */
void UpdateLargeHoveringAttacker(void)
{
    u16 side;
    u16 figure;
    u16 shot;
    s16 hit;
    u16 *scrollY;
    u8 *base;
    s32 offset;
    struct BattleFigure *entry;

    side = gTasks[gCurrentTask].work.battleFigureAnim.side;
    figure = gTasks[gCurrentTask].work.battleFigureAnim.figure;
    {
        u8 *base;
        s32 offset;
        struct BattleFigure *entry;

        base = (u8 *)gBattleFigures;
        offset = figure * sizeof(struct BattleFigure) + side * sizeof(struct BattleSideFigures);
        entry = (struct BattleFigure *)(base + offset);
        *(vu16 *)&entry->destructionTimer =
            entry->destructionTimer + gLargeUnitDestructionTimerStep[side][figure];
        if ((entry->destructionTimer & DESTRUCTION_EFFECT_MASK) == 1)
        {
            if (++entry->destructionEffectIndex == LARGE_ATTACKER_DESTRUCTION_EFFECTS)
                entry->destructionEffectIndex = 0;
            shot = entry->destructionEffectIndex;
            gBattleFigures[side].figures[shot].x =
                gBattleFigures[side].figures[gBattleMainFigure[side]].x
                + gLargeAttackerDestructionOffsets[shot * 2 + side * DESTRUCTION_OFFSET_SIDE_STRIDE];
            gBattleFigures[side].figures[shot].y =
                gBattleFigures[side].figures[gBattleMainFigure[side]].y
                + gLargeAttackerDestructionOffsets[shot * 2 + side * DESTRUCTION_OFFSET_SIDE_STRIDE + 1];
            CreateBattleHitSpriteWithoutDamage(side, shot);
        }
    }
    shot = gBattleFire[side].fireTimes[gBattleFire[side].currentShot]
           + gBattleFire[side].currentShot * SHOT_DELAY_STEP;
    if (gBattleAnimationTimer == shot)
    {
        if (gBattleFire[side].firingOrder[gBattleFire[side].currentShot] != NO_FIRING_FIGURE)
        {
            u8 *base;
            s32 offset;
            struct BattleFigure *entry;

            CreateBattleShotSprites(side, gBattleFire[side].currentShot);
            base = (u8 *)gBattleFigures;
            offset = figure * sizeof(struct BattleFigure) + side * sizeof(struct BattleSideFigures);
            entry = (struct BattleFigure *)(base + offset);
            entry->shotsFired++;
            StartSoundEffect(
                gBattleUnitSounds[gBattleSides[side][SIDE_UNIT_TYPE]]
                    .fireSounds[gBattleSides[side][SIDE_WEAPON] - 1][gBattleFire[side].fireSoundCount & 1]);
            gBattleFire[side].fireSoundCount++;
        }
        else
        {
            if (gBattleFigures[side].figures[0].spriteTask != -1
                && IsTaskActive(gBattleFigures[side].figures[0].spriteTask) != 0)
                SetSpriteTaskAnimationScript(gBattleFigures[side].figures[0].spriteTask,
                                             gBattleUnitAnimations[side].idleAnimation);
        }
        gBattleFire[side].currentShot++;
    }
    MoveBattleFigure(side, figure);
    hit = UpdateLargeUnitHitFlash(side, figure, gCurrentTask);
    scrollY = *(u16 **)((u8 *)gBattleScrollYPointers + side * 4);
    base = (u8 *)gBattleFigures;
    offset = figure * sizeof(struct BattleFigure) + side * sizeof(struct BattleSideFigures);
    entry = (struct BattleFigure *)(base + offset);
    entry->x += gBattleHitShakeOffsets[side][hit];
    entry->y -= gBattleRecoilOffsets2[gBattleRecoil[side].step];
    UpdateLargeAttackerHoverOrFall(side, figure, gCurrentTask);
    SetSpriteTaskPosition(gCurrentTask, entry->x, entry->y - *scrollY);
}

/*
 * Sets up the sprite of a hovering combat figure placed according to the unit's HP; an attacker
 * normally starts 50 pixels back and advances for 50 frames.
 */
void SetupAdvancingHoveringFigure(void)
{
    struct BattleSpriteOam oam;
    u16 pal;
    u16 prio;
    s16 offset;
    u16 *positions;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.battleFigureAnim.frameCounter = gBattleSpriteFigure * 8;
    gTasks[gCurrentTask].work.battleFigureAnim.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.battleFigureAnim.figure = gBattleSpriteFigure;
    oam.hFlip = gBattleSpriteSide ^ 1;
    pal = gBattleSpritePalettes[gBattleSpriteSide][0];
    oam.paletteNumber = pal;
    oam.tileNumber = gBattleSpriteSide * SIDE_TILE_OFFSET;
    prio = gBattleSpritePriorities[gBattleSpriteSide ^ gBattleAttackerSide];
    oam.priority = prio;
    ((void (*)(s16, struct BattleSpriteOamWords))SetSpriteTaskAttributes)(
        gCurrentTask, *(struct BattleSpriteOamWords *)&oam);

    positions =
        (u16 *)gBattleFigurePositions2[gBattleSides[gBattleSpriteSide][SIDE_TERRAIN] * UNIT_GRAPHICS_COUNT
                                       + gBattleUnitInfo[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]]
                                             .graphicsIndex];
    offset = gBattleAdvanceStartOffsets[gBattleSpriteSide][gBattleAttackerSide];
    if (gBattleStateFlags.isStaged)
    {
        if (!gBattleStateFlags.playsAdvance)
            offset = 0;
    }
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseX =
        positions[gBattleSides[gBattleSpriteSide][SIDE_HP] * POSITIONS_PER_HP
                  + gBattleSpriteSide * POSITIONS_PER_SIDE + gBattleSpriteFigure * POSITIONS_PER_FIGURE];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x =
        gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseX + ((offset << 16) >> 16);
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseY =
        positions[gBattleSides[gBattleSpriteSide][SIDE_HP] * POSITIONS_PER_HP
                  + gBattleSpriteSide * POSITIONS_PER_SIDE + gBattleSpriteFigure * POSITIONS_PER_FIGURE + 1];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y =
        gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseY;
    StartAttackerFigureAdvance(gBattleSpriteSide, gBattleSpriteFigure,
                               gBattleAdvanceSpeeds[gBattleSpriteSide], ADVANCE_FRAMES);
    SetSpriteTaskPosition(gCurrentTask, (s16)gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x,
                          (s16)gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y);
}

/*
 * Per-frame update of a hovering combat figure: applies motion, hovering, hit shake and recoil,
 * and on animation signal 2 returns to the unit's idle animation unless the destroyed animation
 * is playing.
 */
void UpdateHoveringFigure(void)
{
    u16 side;
    u16 figure;
    u16 signal;
    u16 hit;
    u16 *scrollY;
    u8 *base;
    s32 offset;
    struct BattleFigure *entry;

    side = gTasks[gCurrentTask].work.battleFigureAnim.side;
    figure = gTasks[gCurrentTask].work.battleFigureAnim.figure;
    signal = GetSpriteTaskSignal(gCurrentTask);
    MoveBattleFigure(side, figure);
    if (signal == 2)
    {
        if (gBattleUnitAnimations[side].destroyedAnimation
            != gSpriteAnimations[gTasks[gCurrentTask].work.battleFigureAnim.animationIndex].script)
        {
            if (gBattleFigures[side].figures[figure].spriteTask != -1
                && (IsTaskActive(gBattleFigures[side].figures[figure].spriteTask) << 0x18) != 0)
                SetSpriteTaskAnimationScript(gBattleFigures[side].figures[figure].spriteTask,
                                             gBattleUnitAnimations[side].idleAnimation);
        }
    }
    hit = UpdateBattleFigureHitFlash(side, figure, gCurrentTask);
    scrollY = *(u16 **)(side * 4 + (u8 *)gBattleScrollYPointers);
    TakeSpriteTaskAnimationSignal(gCurrentTask);
    base = (u8 *)gBattleFigures;
    offset = figure * sizeof(struct BattleFigure) + side * sizeof(struct BattleSideFigures);
    entry = (struct BattleFigure *)(base + offset);
    entry->x += gBattleHitShakeOffsets[side][hit];
    entry->y -= gBattleRecoilOffsets2[gBattleRecoil[side].step];
    ApplyBattleFigureHover(side, figure, gCurrentTask);
    SetSpriteTaskPosition(gCurrentTask, entry->x, entry->y - *scrollY);
}

/*
 * Sets up the sprite of an ordinary combat figure that does not advance: own tiles, palette,
 * priority and position according to HP, and installs the sprite callback of its unit type and
 * weapon.
 */
void SetupStationaryBattleFigure(void)
{
    struct BattleSpriteOam oam;
    u16 *positions;
    u16 pal;
    u16 prio;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.battleFigureAnim.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.battleFigureAnim.figure = gBattleSpriteFigure;
    oam.hFlip = gBattleSpriteSide ^ 1;
    pal = gBattleSpritePalettes[gBattleSpriteSide][0];
    oam.paletteNumber = pal;
    oam.tileNumber = gBattleSpriteSide * SIDE_TILE_OFFSET
                     + gBattleSpriteFigure
                           * gBattleUnitInfo[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]].tilesPerFigure;
    prio = gBattleSpritePrioritiesBySide[gBattleSpriteSide * 2 + gBattleAttackerSide];
    oam.priority = prio;
    ((void (*)(s16, struct BattleSpriteOamWords))SetSpriteTaskAttributes)(
        gCurrentTask, *(struct BattleSpriteOamWords *)&oam);

    positions =
        (u16 *)gBattleFigurePositions2[gBattleSides[gBattleSpriteSide][SIDE_TERRAIN] * UNIT_GRAPHICS_COUNT
                                       + gBattleUnitInfo[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]]
                                             .graphicsIndex];

    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseX =
        positions[gBattleSides[gBattleSpriteSide][SIDE_HP] * POSITIONS_PER_HP
                  + gBattleSpriteSide * POSITIONS_PER_SIDE + gBattleSpriteFigure * POSITIONS_PER_FIGURE];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x =
        positions[gBattleSides[gBattleSpriteSide][SIDE_HP] * POSITIONS_PER_HP
                  + gBattleSpriteSide * POSITIONS_PER_SIDE + gBattleSpriteFigure * POSITIONS_PER_FIGURE];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseY =
        positions[gBattleSides[gBattleSpriteSide][SIDE_HP] * POSITIONS_PER_HP
                  + gBattleSpriteSide * POSITIONS_PER_SIDE + gBattleSpriteFigure * POSITIONS_PER_FIGURE + 1];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y =
        positions[gBattleSides[gBattleSpriteSide][SIDE_HP] * POSITIONS_PER_HP
                  + gBattleSpriteSide * POSITIONS_PER_SIDE + gBattleSpriteFigure * POSITIONS_PER_FIGURE + 1];

    StartAttackerFigureAdvance(gBattleSpriteSide, gBattleSpriteFigure, 0, 0);
    SetSpriteTaskPosition(gCurrentTask, gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x,
                          gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y);
    SetSpriteTaskCallback(
        gCurrentTask,
        (s32)gBattleUnitSpriteScripts[gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE]]
                                     [gBattleSides[gBattleSpriteSide][SIDE_WEAPON]][SPRITE_CALLBACK]);
}
