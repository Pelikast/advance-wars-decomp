/*
 * Combat animation for the large units shown as one big sprite: setup of the main figure sprite
 * and of the extra sprites, and the per-frame updates of their figures.
 */

#include "system.h"
#include "battle.h"
#include "sound.h"
#include "lib.h"

/* Sprite attributes of a sprite task, as read and written by Read/SetSpriteTaskAttributes. */
struct BattleOamAttributes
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
    u16 tileNum : 10;
    u16 priority : 2;
    u16 paletteNum : 4;
    u16 affineParam;
};

/* Same attributes with the tile number and the flags above it in a 32-bit word. */
struct BattleOamAttributes32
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
    s32 paletteNum : 4;
    u16 affineParam;
};

/* First two words of the sprite attributes, also read as two 32-bit words. */
struct BattleOamPair
{
    u32 words[2];
};

struct BattleOamPairBits
{
    s32 word0;
    u8 byte4;
    u8 low : 4;  /* tile number low bits */
    u8 high : 4; /* tile number high bits: palette */
    u8 filler[2];
};

union BattleOamPairSplit
{
    s32 words[2];
    struct BattleOamPairBits bits;
};

/* Tiles, sprite data and animation of an extra sprite of a large unit. */
struct LargeUnitExtraGraphics
{
    u8 *tiles;
    void *spriteData;
    void *animation;
};

/* Buffers and tables used only by the large unit animation. */
extern u8 *gBattleExtraTileBuffers[];
extern u8 gBattleFireDelays[];
extern u16 gLargeUnitFireTimes[];
extern struct LargeUnitExtraGraphics gSubmarineExtraGraphics[];
extern u8 gSubmarineExtraScript[];
extern struct LargeUnitExtraGraphics gLanderExtraGraphics[];
extern u8 gLanderExtraScript[];
extern u16 gLargeUnitRetreatSpeeds[];
extern u16 gLargeUnitExplosionOffsets[];
extern struct LargeUnitExtraGraphics gCruiserFirstWeaponGraphics[];
extern struct LargeUnitExtraGraphics gCruiserSecondWeaponGraphics[];
extern struct LargeUnitExtraGraphics gCruiserExtraGraphics[];
extern u8 gCruiserFirstWeaponScript[];
extern u8 gCruiserSecondWeaponScript[];
extern u8 gCruiserExtraScript[];

/* Raw sprite attributes as given to and read from the hardware. */
struct BattleOamRawAttributes
{
    u16 attr0;
    u16 attr1;
    u16 attr2;
    u16 affineParam;
};

/* Sprite attributes with the flags above the tile number in a 32-bit word (Submarine setup). */
struct BattleOamAttributesS32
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
    s32 paletteNum : 4;
    u16 affineParam;
};

/* Same attributes with an unsigned palette number (Lander setup). */
struct BattleOamAttributesU32Palette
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
    u32 paletteNum : 4;
    u16 affineParam;
};

/* Priority of the sprite task of the main figure of a large unit. */
#define MAIN_FIGURE_SPRITE_PRIORITY 0xFE

/* Number of terrain entries for each unit graphics index in gBattleFigurePositions2. */
#define BATTLE_TERRAIN_COUNT 24

/* Two coordinates for each of the five figures of a side in a position table. */
#define FIGURE_POSITIONS_PER_SIDE 10

/* Each side of the combat screen has its own block of 0x100 sprite tiles. */
#define SIDE_TILE_COUNT 0x100

/* First tile of the extra sprite of the Submarine in the tile block of its side. */
#define SUBMARINE_EXTRA_SPRITE_TILE 0x50

/* Value of a firingOrder entry when the shot has no firing figure. */
#define NO_SHOT 0xFF

/* Priority of the sprite task of the main figure of a large unit. */
#define MAIN_FIGURE_SPRITE_PRIORITY 0xFE

/* Number of terrain entries for each unit graphics index in gBattleFigurePositions2. */
#define BATTLE_TERRAIN_COUNT 24

/* Coordinates of the five figures of one side in a position table. */
#define FIGURE_POSITIONS_PER_SIDE 10

/* Offsets of the explosion positions of one side in gLargeUnitExplosionOffsets. */
#define EXPLOSION_OFFSETS_PER_SIDE 10

/* Each side of the combat screen has its own block of 0x100 sprite tiles. */
#define SIDE_TILE_COUNT 0x100

/* First tile of the extra sprites in the tile block of their side. */
#define SUBMARINE_EXTRA_SPRITE_TILE 0x50
#define LANDER_EXTRA_SPRITE_TILE    0x80

/* Value of a firingOrder entry when the shot has no firing figure. */
#define NO_SHOT 0xFF

/* Duration in frames of the slide of a destroyed large unit figure. */
#define LARGE_UNIT_RETREAT_FRAMES 120

/* Value of the destruction timer once the explosions are over. */
#define DESTRUCTION_TIMER_DONE 0xFF

/* Bits of the second sprite attribute word: tile number and the flags above it. */
#define TILE_NUMBER_MASK  0x3FF
#define TILE_NUMBER_FLAGS 0xFC00

/* One streamed frame of the extra sprite: 48 tiles for the Submarine, 56 for the Lander. */
#define SUBMARINE_FRAME_TILES 48
#define SUBMARINE_FRAME_BYTES 0x600
#define SUBMARINE_FRAME_DEST  0x06010A00
#define LANDER_FRAME_TILES    56
#define LANDER_FRAME_BYTES    0x700
#define LANDER_FRAME_DEST     0x06011000

/* Video memory where the sprite tiles of both sides of the combat screen start. */
#define BATTLE_TILE_VRAM 0x06010000

/* One 16-tile frame of the unit sprite of a side: 0x200 bytes. */
#define FIGURE_FRAME_BYTES 0x200

/* Offset of the tile pointers in struct BattleUnitAnimations. */
#define UNIT_ANIMATION_TILES_OFFSET 0x18

/* Destinations of the weapon tiles of the Cruiser inside the tile block of its side, and the
 * number of 32-bit words CpuFastSet copies there. */
#define CRUISER_FIRST_WEAPON_OFFSET  0x800
#define CRUISER_FIRST_WEAPON_WORDS   0x100
#define CRUISER_SECOND_WEAPON_OFFSET 0x200
#define CRUISER_SECOND_WEAPON_WORDS  0x280

/* One 32-tile frame of the unit sprite of a side: 0x400 bytes. */
#define LARGE_FRAME_BYTES 0x400

/* Tile numbers of the extra sprites of a large unit inside the tile block of their side. */
#define EXTRA_SPRITE_TILE_16 0x10
#define EXTRA_SPRITE_TILE_64 0x40
#define EXTRA_SPRITE_TILE_96 0x60

/* Frame number above which the sprite tiles of a large unit come from the second block. */
#define LARGE_FRAME_SECOND_BLOCK 10

#define TILE_BYTES                 32
#define EXTRA_SPRITE_FRAME56_TILES 56U
#define EXTRA_SPRITE_FRAME56_BYTES 0x700

extern u8 gBattleCoStyleSpriteScript[];
extern struct LargeUnitExtraGraphics gBattleCoStyleSprites[];
extern u8 gBattleStreamedExtraSpriteScript[];
extern struct LargeUnitExtraGraphics gBattleStreamedExtraSprites[];

/* Size of one figure of a combat side, and of all five figures of a side. */
#define BATTLE_FIGURE_SIZE       0x24
#define BATTLE_SIDE_FIGURES_SIZE 0xB4

/* Size of one figure of a combat side, and of all five figures of a side. */
#define BATTLE_FIGURE_SIZE       0x24
#define BATTLE_SIDE_FIGURES_SIZE 0xB4

/* Bytes of one 64-tile frame of an extra sprite. */
#define EXTRA_SPRITE_FRAME64_BYTES 0x800

/* Number of tiles in a 64-tile streamed frame of an extra sprite, and frame arithmetic. */
#define EXTRA_SPRITE_FRAME64_TILES 64
#define EXTRA_SPRITE_FRAME64_SHIFT 6
#define EXTRA_SPRITE_FRAME64_MASK  0x3F

/* Shift to turn a 64-tile frame number into a byte offset: 64 tiles * 32 bytes. */
#define EXTRA_SPRITE_FRAME64_OFFSET_SHIFT 11

/* Shift to turn a side number into the byte offset of its 0x100-tile block. */
#define SIDE_TILE_BLOCK_SHIFT 13

/* First tile of the third extra sprite in the tile block of its side. */
#define EXTRA_SPRITE_TILE_192 0xC0

/* Offsets of the large unit work fields inside a struct Task. */
#define TASK_LARGE_UNIT_SIDE_OFFSET   0x30
#define TASK_LARGE_UNIT_FIGURE_OFFSET 0x34

#define EXTRA_SPRITE_FRAME64_DEST 0x06011800

/*
 * Creates the animated sprite task of the main figure of a side, for units shown as a single
 * large figure.
 */
void CreateBattleMainFigureSprite(u16 side)
{
    u16 weapon;
    u16 unitType;
    u8 priority;
    void *spriteData;
    void *script;

    gBattleSpriteSide = side;
    gBattleSpriteFigure = gBattleMainFigure[side];
    weapon = gBattleSides[gBattleSpriteSide][SIDE_WEAPON];
    unitType = gBattleSides[gBattleSpriteSide][SIDE_UNIT_TYPE];
    priority = MAIN_FIGURE_SPRITE_PRIORITY;
    spriteData = gBattleUnitAnimations[gBattleSpriteSide].frameTable;
    script = gBattleUnitSpriteScripts[gBattleUnitInfo[unitType].graphicsIndex][weapon][SPRITE_SCRIPT];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].spriteTask = CreateSpriteTask(
        script, 1, gBattleUnitAnimations[gBattleSpriteSide].idleAnimation, spriteData, priority);
}

/*
 * Creates the main figure sprite of a side and sets the positions of its five figures from the
 * position table chosen by terrain and unit graphics index.
 */
void SetUpLargeBattleUnit(u16 side)
{
    u16 i;
    u16 *positions;
    u32 base;
    struct BattleFigure *figure;

    ((void (*)(u16, u16))CreateBattleMainFigureSprite)(side, gBattleMainFigure[side]);
    positions =
        (u16 *)gBattleFigurePositions2[gBattleSides[side][SIDE_TERRAIN] * 24
                                       + gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].graphicsIndex];

    i = 0;
    base = (u32)gBattleFigures;
    do
    {
        figure = (struct BattleFigure *)((i * 0x24 + side * 0xB4) + base);
        figure->x = positions[side * 10 + i * 2];
        figure->baseX = positions[side * 10 + i * 2];
        figure->y = positions[side * 10 + i * 2 + 1];
        figure->baseY = positions[side * 10 + i * 2 + 1];
        i += 1;
    } while ((u32)i <= 4U);
}

/* Large unit setup for the APC: common setup only. */
void SetUpBattleApc(u16 side)
{
    SetUpLargeBattleUnit(side);
}

/* Large unit setup for the Fighter: common setup only. */
void SetUpBattleFighter(u16 side)
{
    SetUpLargeBattleUnit(side);
}

/*
 * Large unit setup for the Submarine: common setup plus an extra animated sprite whose tiles
 * depend on the CO's sprite style.
 */
void SetUpBattleSubmarine(u16 side)
{
    u16 army;
    u16 co;
    int spritePriority;

    gBattleSpriteSide = side;
    gBattleSpriteFigure = gBattleMainFigure[side];
    army = gBattleSides[side][SIDE_ARMY];
    co = gBattleSides[side][SIDE_CO];
    SetUpLargeBattleUnit(side);
    Decompress((void *)gSubmarineExtraGraphics[gCoBattleSpriteStyle[co]].tiles,
               gBattleExtraTileBuffers[side]);
    spritePriority = gBattleFigureDrawOrder[side][4] * 7;
    gBattleExtraSpriteTasks[side][4] =
        CreateSpriteTask(gSubmarineExtraScript, 1, gSubmarineExtraGraphics[army].animation,
                         gSubmarineExtraGraphics[army].spriteData, spritePriority);
}

/*
 * Large unit setup for the Bomber: records the side and main figure, then calls the common setup.
 */
void SetUpBattleBomber(u16 side)
{
    gBattleSpriteSide = side;
    gBattleSpriteFigure = gBattleMainFigure[side];
    SetUpLargeBattleUnit(side);
}

/*
 * Per-frame update of a large unit that fires its shots at fixed times with sound, and that also
 * handles its destruction, hit flash and movement.
 */
void UpdateLargeUnitTimedFire(void)
{
    u16 side;
    u16 figure;
    u8 *delays;
    u8 *fireDelay;
    s32 index;

    side = gTasks[gCurrentTask].work.largeUnitSprite.side;
    figure = gTasks[gCurrentTask].work.largeUnitSprite.figure;
    TakeSpriteTaskAnimationSignal(gCurrentTask);
    delays = gBattleFireDelays;
    index = side + gBattleAttackerSide * 2;
    fireDelay = delays + index;
    if (gBattleAnimationTimer == (*fireDelay) + gLargeUnitFireTimes[gBattleFire[side].currentShot])
    {
        if (gBattleFire[side].firingOrder[gBattleFire[side].currentShot] != NO_SHOT)
        {
            CreateBattleShotSprites(side, gBattleFire[side].currentShot);
            gBattleFigures[side].figures[figure].shotsFired++;
            StartSoundEffect(
                gBattleUnitSounds[gBattleSides[side][SIDE_UNIT_TYPE]]
                    .fireSounds[gBattleSides[side][SIDE_WEAPON] - 1][gBattleFire[side].fireSoundCount & 1]);
            gBattleFire[side].fireSoundCount++;
        }
        gBattleFire[side].currentShot++;
    }
    UpdateLargeUnitDestruction(side, figure, gCurrentTask);
    UpdateLargeUnitHitFlash(side, figure, gCurrentTask);
    UpdateBattleFigureSpritePosition(side, figure, gCurrentTask);
    MoveBattleFigure(side, figure);
}

/*
 * Sets up the extra sprite of the Submarine (flip, palette, tiles from 0x50 of its side, priority,
 * position) and installs the sprite callback that loads its 48-tile frames.
 */
void InitSubmarineExtraSprite(void)
{
    struct BattleOamAttributesS32 oam;

    ReadSpriteTaskAttributes(gCurrentTask, (struct BattleOamPair *)&oam);
    gTasks[gCurrentTask].work.largeUnitSprite.lastTile = 0;
    gTasks[gCurrentTask].work.largeUnitSprite.unk10 = 0;
    gTasks[gCurrentTask].work.largeUnitSprite.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.largeUnitSprite.figure = gBattleSpriteFigure;
    oam.hFlip = gBattleSpriteSide ^ 1;
    oam.paletteNum = gBattleSpritePalettes[gBattleSpriteSide][0];
    oam.tileNum = gBattleSpriteSide * SIDE_TILE_COUNT + SUBMARINE_EXTRA_SPRITE_TILE;
    oam.priority = gBattleSpritePriorities[gBattleSpriteSide ^ gBattleAttackerSide];
    ((void (*)(s16, struct BattleOamPair))SetSpriteTaskAttributes)(gCurrentTask,
                                                                   *(struct BattleOamPair *)&oam);
    SetSpriteTaskPosition(gCurrentTask, gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x,
                          gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y);
    SetSpriteTaskCallback(gCurrentTask, (u8 *)StreamSubmarineExtraSpriteFrame + 1);
}

/*
 * Per-frame update of the extra sprite of the Submarine: follows its figure's position and uses
 * the same hit flash palette.
 */
void UpdateSubmarineExtraSprite(void)
{
    union BattleOamPairSplit pair;
    u8 *tasksPtr;
    s32 index;
    s32 offset;
    u8 *workPtr;
    u16 side;
    u16 figure;
    u16 flashIndex;
    u16 flashPalette;

    tasksPtr = (u8 *)gTasks;
    index = gCurrentTask;
    offset = index * 0x60;
    workPtr = tasksPtr + 0x30;
    side = *(u16 *)(workPtr + offset);
    tasksPtr += 0x34;
    figure = *(u16 *)(tasksPtr + offset);
    UpdateBattleFigureSpritePosition(side, figure, index);
    ReadSpriteTaskAttributes(gCurrentTask, pair.words);
    flashIndex = gBattleImpacts[side].isStruck[figure] + gBattleImpacts[side].flashStep[figure];
    flashPalette = gBattleHitFlashPalettes[side][(s16)flashIndex];
    pair.bits.high = flashPalette;
    SetSpriteTaskAttributes(gCurrentTask, pair.words[0], pair.words[1]);
}

/*
 * Sprite callback of the extra Submarine sprite: turns the wanted tile into a frame number and
 * queues the copy of that 48-tile frame to video memory.
 */
void StreamSubmarineExtraSpriteFrame(s16 task, u16 *oam)
{
    struct BattleOamAttributes read;
    u16 tileOffset;
    u16 frame;
    u16 tile;
    u16 side;

    ReadSpriteTaskAttributes(task, (struct BattleOamPair *)&read);
    tileOffset = (oam[2] - read.tileNum) & TILE_NUMBER_MASK;
    frame = tileOffset / SUBMARINE_FRAME_TILES;
    tile = tileOffset % SUBMARINE_FRAME_TILES;
    side = gTasks[task].work.largeUnitSprite.side;
    oam[2] = (oam[2] & TILE_NUMBER_FLAGS) + tile + read.tileNum;
    if (task == gBattleExtraSpriteTasks[side][4] && tileOffset != gTasks[task].work.largeUnitSprite.lastTile)
    {
        QueueCopy(gBattleExtraTileBuffers[side] + frame * SUBMARINE_FRAME_BYTES,
                  (side << 13) + SUBMARINE_FRAME_DEST, SUBMARINE_FRAME_BYTES);
    }
}

/*
 * Large unit setup for the Lander: common setup plus an extra animated sprite chosen by army.
 */
void SetUpBattleLander(u16 side)
{
    u16 army;
    int spritePriority;

    gBattleSpriteSide = side;
    gBattleSpriteFigure = gBattleMainFigure[side];
    army = gBattleSides[side][SIDE_ARMY];
    SetUpLargeBattleUnit(side);
    Decompress(gLanderExtraGraphics[army].tiles, gBattleExtraTileBuffers[side]);
    spritePriority = gBattleFigureDrawOrder[side][4] * 7;
    gBattleExtraSpriteTasks[side][4] =
        CreateSpriteTask(gLanderExtraScript, 1, gLanderExtraGraphics[army].animation,
                         gLanderExtraGraphics[army].spriteData, spritePriority);
}

/* Per-frame update of a large unit that does not fire: destruction, hit flash and movement. */
void UpdateLargeUnitWithoutFire(void)
{
    u16 side;
    u16 figure;

    side = gTasks[gCurrentTask].work.largeUnitSprite.side;
    figure = gTasks[gCurrentTask].work.largeUnitSprite.figure;
    UpdateLargeUnitDestruction(side, figure, gCurrentTask);
    UpdateLargeUnitHitFlash(side, figure, gCurrentTask);
    UpdateBattleFigureSpritePosition(side, figure, gCurrentTask);
    MoveBattleFigure(side, figure);
}

/*
 * For a figure of a large unit with no HP left, moves the explosion figures to their successive
 * offsets around the unit, makes the figure slide away for 120 frames, then ends the sprite task.
 */
void UpdateLargeUnitDestruction(u16 side, u16 figure, s16 task)
{
    u16 motion[8];
    u16 explosionIndex;

    if (gBattleFigures[side].figures[figure].hpBefore != 0)
        return;

    gBattleFigures[side].figures[figure].destructionTimer += gLargeUnitDestructionTimerStep[side][figure];
    if ((gBattleFigures[side].figures[figure].destructionTimer % 16) == 1)
    {
        gBattleFigures[side].figures[figure].destructionEffectIndex++;
        if (gBattleFigures[side].figures[figure].destructionEffectIndex == 3)
        {
            gLargeUnitDestructionTimerStep[side][figure] = 0;
            gBattleFigures[side].figures[figure].destructionTimer = DESTRUCTION_TIMER_DONE;
        }
        explosionIndex = gBattleFigures[side].figures[figure].destructionEffectIndex;
        gBattleFigures[side].figures[explosionIndex].x =
            gBattleFigures[side].figures[gBattleMainFigure[side]].x
            + gLargeUnitExplosionOffsets[side * EXPLOSION_OFFSETS_PER_SIDE + explosionIndex * 2];
        gBattleFigures[side].figures[explosionIndex].y =
            gBattleFigures[side].figures[gBattleMainFigure[side]].y
            + gLargeUnitExplosionOffsets[side * EXPLOSION_OFFSETS_PER_SIDE + explosionIndex * 2 + 1];
    }

    if (gLargeUnitDestructionStarted[side][figure] != 0)
    {
        gLargeUnitDestructionStarted[side][figure] = 0;
        gLargeUnitDestructionTimerStep[side][figure] = 1;
        gBattleFigures[side].figures[figure].motionFrame = 0;
        motion[0] = side;
        motion[1] = figure;
        motion[2] = gLargeUnitRetreatSpeeds[side * 2];
        motion[3] = gLargeUnitRetreatSpeeds[side * 2 + 1];
        motion[4] = 0;
        motion[5] = 0;
        motion[6] = LARGE_UNIT_RETREAT_FRAMES;
        SetBattleFigureMotion(motion);
    }

    if (gBattleFigures[side].figures[figure].motionFrame
        == gBattleFigures[side].figures[figure].motionDuration)
    {
        if (task != -1 && (IsTaskActive(task) << 24) != 0)
            EndTask(task);
    }
}

/*
 * Sets up the extra sprite of the Lander (flip, palette, tiles from 0x80 of its side, priority,
 * position) and installs the sprite callback that loads its 56-tile frames.
 */
void InitLanderExtraSprite(void)
{
    struct BattleOamAttributesU32Palette oam;

    ReadSpriteTaskAttributes(gCurrentTask, (struct BattleOamPair *)&oam);
    gTasks[gCurrentTask].work.largeUnitSprite.lastTile = 0;
    gTasks[gCurrentTask].work.largeUnitSprite.unk10 = 0;
    gTasks[gCurrentTask].work.largeUnitSprite.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.largeUnitSprite.figure = gBattleSpriteFigure;
    oam.hFlip = gBattleSpriteSide ^ 1;
    oam.paletteNum = gBattleSpritePalettes[gBattleSpriteSide][0];
    oam.tileNum = gBattleSpriteSide * SIDE_TILE_COUNT + LANDER_EXTRA_SPRITE_TILE;
    oam.priority = gBattleSpritePriorities[gBattleSpriteSide ^ gBattleAttackerSide];
    ((void (*)(s16, struct BattleOamPair))SetSpriteTaskAttributes)(gCurrentTask,
                                                                   *(struct BattleOamPair *)&oam);
    SetSpriteTaskPosition(gCurrentTask, gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x,
                          gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y);
    SetSpriteTaskCallback(gCurrentTask, StreamLanderExtraSpriteFrame);
}

/*
 * Per-frame update of the extra sprite of the Lander: follows its figure's position and uses the
 * same hit flash palette.
 */
void UpdateLanderExtraSprite(void)
{
    union BattleOamPairSplit pair;
    u8 *tasks;
    s32 index;
    s32 offset;
    u8 *work;
    u16 side;
    u16 figure;
    u16 flashIndex;
    u16 flashPalette;

    tasks = (u8 *)gTasks;
    index = gCurrentTask;
    offset = index * 0x60;
    work = tasks + 0x30;
    side = *(u16 *)(work + offset);
    tasks += 0x34;
    figure = *(u16 *)(tasks + offset);
    UpdateBattleFigureSpritePosition(side, figure, index);
    ReadSpriteTaskAttributes(gCurrentTask, pair.words);
    flashIndex = gBattleImpacts[side].isStruck[figure] + gBattleImpacts[side].flashStep[figure];
    flashPalette = gBattleHitFlashPalettes[side][(s16)flashIndex];
    pair.bits.high = flashPalette;
    SetSpriteTaskAttributes(gCurrentTask, pair.words[0], pair.words[1]);
}

/*
 * Sprite callback of the extra Lander sprite: turns the wanted tile into a frame number and
 * queues the copy of that 56-tile frame to video memory.
 */
void StreamLanderExtraSpriteFrame(s16 task, u16 *oam)
{
    struct BattleOamAttributes read;
    u16 tileOffset;
    u16 frame;
    u16 tile;
    u16 side;

    ReadSpriteTaskAttributes(task, (struct BattleOamPair *)&read);
    tileOffset = (oam[2] - read.tileNum) & TILE_NUMBER_MASK;
    frame = tileOffset / LANDER_FRAME_TILES;
    tile = tileOffset % LANDER_FRAME_TILES;
    side = gTasks[task].work.largeUnitSprite.side;
    oam[2] = (oam[2] & TILE_NUMBER_FLAGS) + tile + read.tileNum;
    if (task == gBattleExtraSpriteTasks[side][4] && tileOffset != gTasks[task].work.largeUnitSprite.lastTile)
    {
        QueueCopy(gBattleExtraTileBuffers[side] + frame * LANDER_FRAME_BYTES,
                  (side << 13) + LANDER_FRAME_DEST, LANDER_FRAME_BYTES);
    }
}

/*
 * Large unit setup for the Cruiser: common setup plus two extra sprites, one of which depends on
 * the weapon used.
 */
void SetUpBattleCruiser(u16 side)
{
    u16 offset;
    u16 army;
    u16 co;

    gBattleSpriteSide = side;
    gBattleSpriteFigure = gBattleMainFigure[side];
    army = gBattleSides[side][SIDE_ARMY];
    co = gBattleSides[side][SIDE_CO];
    SetUpLargeBattleUnit(side);
    if (gBattleSides[side][SIDE_WEAPON] <= 1)
    {
        int priority;

        offset = (side << 13) + CRUISER_FIRST_WEAPON_OFFSET;
        priority = gBattleFigureDrawOrder[side][2] * 7;
        gBattleExtraSpriteTasks[side][2] =
            CreateSpriteTask(gCruiserFirstWeaponScript, 1, gCruiserFirstWeaponGraphics[army].animation,
                             gCruiserFirstWeaponGraphics[army].spriteData, priority);
        CpuFastSet((void *)gCruiserFirstWeaponGraphics[gCoBattleSpriteStyle[co]].tiles,
                   (void *)(BATTLE_TILE_VRAM + offset), CRUISER_FIRST_WEAPON_WORDS);
    }
    else
    {
        int priority;

        offset = (side << 13) + CRUISER_SECOND_WEAPON_OFFSET;
        priority = gBattleFigureDrawOrder[side][2] * 7;
        gBattleExtraSpriteTasks[side][2] =
            CreateSpriteTask(gCruiserSecondWeaponScript, 1, gCruiserSecondWeaponGraphics[army].animation,
                             gCruiserSecondWeaponGraphics[army].spriteData, priority);
        CpuFastSet((void *)gCruiserSecondWeaponGraphics[gCoBattleSpriteStyle[co]].tiles,
                   (void *)(BATTLE_TILE_VRAM + offset), CRUISER_SECOND_WEAPON_WORDS);
    }
    {
        int priority;

        Decompress((u8 *)gCruiserExtraGraphics[army].tiles, gBattleExtraTileBuffers[side]);
        priority = gBattleFigureDrawOrder[side][3] * 7;
        gBattleExtraSpriteTasks[side][3] =
            CreateSpriteTask(gCruiserExtraScript, 1, gCruiserExtraGraphics[army].animation,
                             gCruiserExtraGraphics[army].spriteData, priority);
    }
}

/*
 * Per-frame update of a large unit that fires a shot each time its animation sends signal 2, and
 * that also handles its destruction and movement.
 */
void UpdateLargeUnitAnimatedFire(void)
{
    u16 side;
    u16 figure;

    side = gTasks[gCurrentTask].work.largeUnitSprite.side;
    figure = gTasks[gCurrentTask].work.largeUnitSprite.figure;
    if (((u16 (*)(s16))TakeSpriteTaskAnimationSignal)(gCurrentTask) == 2)
    {
        if (gBattleFire[side].firingOrder[gBattleFire[side].currentShot] != 0xFF)
        {
            CreateBattleShotSprites(side, gBattleFigures[side].figures[figure].shotsFired);
            gBattleFigures[side].figures[figure].shotsFired++;
        }
        gBattleFire[side].currentShot++;
    }
    UpdateLargeUnitDestruction(side, figure, gCurrentTask);
    UpdateBattleFigureSpritePosition(side, figure, gCurrentTask);
    MoveBattleFigure(side, figure);
}

/*
 * Sprite callback that keeps a figure on its fixed tiles and, when its animation frame changes,
 * queues the copy of the new 16-tile frame; index is the task, dest the sprite attributes.
 */
void StreamBattleFigureFrame(s16 index, void *dest)
{
    struct BattleOamRawAttributes *attr = dest;
    struct BattleOamAttributes oam;
    u16 tile;
    u16 group;
    u16 entry;
    u16 frame;

    ReadSpriteTaskAttributes(index, (struct BattleOamPair *)&oam);
    tile = (attr->attr2 - oam.tileNum) & TILE_NUMBER_MASK;
    group = gTasks[index].work.largeUnitSprite.side;
    entry = gTasks[index].work.largeUnitSprite.figure;
    frame = tile >> 4;
    attr->attr2 = (attr->attr2 & TILE_NUMBER_FLAGS) + oam.tileNum;
    if (tile != gTasks[index].work.largeUnitSprite.lastTile
        && index == gBattleFigures[group].figures[entry].spriteTask)
    {
        gTasks[index].work.largeUnitSprite.lastTile = tile;
        QueueBattleFigureFrameTiles(group, entry, frame);
    }
}

/*
 * Queues the copy of 16-tile frame frame of the unit on side from its unpacked tiles to video
 * memory; figure is not used.
 */
void QueueBattleFigureFrameTiles(u16 side, s32 figure, u16 frame)
{
    u16 sideCopy;
    u16 frameOffset;
    u16 destOffset;
    int tilesOffset;
    u8 *animations;

    sideCopy = side;
    frameOffset = (u16)(frame << 9);
    destOffset = (u16)(sideCopy << 0xD);
    tilesOffset = UNIT_ANIMATION_TILES_OFFSET;
    animations = (u8 *)&gBattleUnitAnimations;
    QueueCopy((*(s32 *)((sideCopy << 5) + (animations + tilesOffset))) + frameOffset,
              destOffset + BATTLE_TILE_VRAM, FIGURE_FRAME_BYTES);
}

/*
 * Setup step of the main sprite of a large combat unit: sets flip, palette, tiles and priority,
 * places the figure from the position table for its terrain and unit type, clears its shot counter
 * and installs the sprite callback of its unit type and weapon.
 */
void InitLargeUnitSprite(void)
{
    struct BattleOamAttributes oam;
    u16 pal;
    u16 prio;
    u16 *positions;
    u16 *scrollX;
    u16 *scrollY;

    ReadSpriteTaskAttributes(gCurrentTask, (struct BattleOamPair *)&oam);
    gTasks[gCurrentTask].work.largeUnitSprite.unk10 = 0;
    gTasks[gCurrentTask].work.largeUnitSprite.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.largeUnitSprite.figure = gBattleSpriteFigure;
    oam.hFlip = gBattleSpriteSide ^ 1;
    pal = gBattleSpritePalettes[gBattleSpriteSide][0];
    oam.paletteNum = pal;
    oam.tileNum = gBattleSpriteSide * SIDE_TILE_COUNT;
    prio = gBattleSpritePriorities[gBattleSpriteSide ^ gBattleAttackerSide];
    oam.priority = prio;

    positions = (u16 *)
        gBattleFigurePositions2[gBattleSides[gBattleSpriteSide][SIDE_TERRAIN] * BATTLE_TERRAIN_COUNT
                                + gBattleUnitInfo[gBattleSideUnitTypes[gBattleSpriteSide][0]].graphicsIndex];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseX =
        positions[(gBattleSpriteSide * 5 + gBattleSpriteFigure) * 2];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x =
        gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseX;
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseY =
        positions[(gBattleSpriteSide * 5 + gBattleSpriteFigure) * 2 + 1];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y =
        gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseY;
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].shotsFired = 0;

    StartAttackerFigureAdvance(gBattleSpriteSide, 0, 0, 0);
    ((void (*)(s16, struct BattleOamPair))SetSpriteTaskAttributes)(gCurrentTask,
                                                                   *(struct BattleOamPair *)&oam);

    scrollX = gBattleScrollXPointers[gBattleSpriteSide];
    scrollY = gBattleScrollYPointers[gBattleSpriteSide];
    SetSpriteTaskPosition(gCurrentTask,
                          gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x - scrollX[0],
                          gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y - scrollY[0]);

    SetSpriteTaskCallback(
        gCurrentTask,
        gBattleUnitSpriteScripts[gBattleSideUnitTypes[gBattleSpriteSide][0]]
                                [gBattleSides[gBattleSpriteSide][SIDE_WEAPON]][SPRITE_CALLBACK]);
}

/*
 * Frame update of a large combat unit: at each animation signal 2 it fires the next shot of the
 * firing order with its sound (0xFF means no shot), then handles destruction, sprite position and
 * movement.
 */
void UpdateLargeUnitSequentialFire(void)
{
    u16 side;
    u16 figure;
    u8 *figures;
    s32 offset;
    struct BattleFigure *figurePtr;

    side = gTasks[gCurrentTask].work.largeUnitSprite.side;
    figure = gTasks[gCurrentTask].work.largeUnitSprite.figure;
    if (((u16 (*)(s16))TakeSpriteTaskAnimationSignal)(gCurrentTask) == 2)
    {
        if (gBattleFire[side].firingOrder[gBattleFire[side].currentShot] != NO_SHOT)
        {
            figures = (u8 *)gBattleFigures;
            offset = figure * sizeof(struct BattleFigure) + side * sizeof(struct BattleSideFigures);
            figurePtr = (struct BattleFigure *)(figures + offset);
            CreateBattleShotSprites(side, figurePtr->shotsFired);
            figurePtr->shotsFired++;
            StartSoundEffect(
                gBattleUnitSounds[gBattleSides[side][SIDE_UNIT_TYPE]]
                    .fireSounds[gBattleSides[side][SIDE_WEAPON] - 1][gBattleFire[side].fireSoundCount & 1]);
            gBattleFire[side].fireSoundCount++;
        }
        gBattleFire[side].currentShot++;
    }
    UpdateLargeUnitDestruction(side, figure, gCurrentTask);
    UpdateBattleFigureSpritePosition(side, figure, gCurrentTask);
    MoveBattleFigure(side, figure);
}

/*
 * Sprite callback (task, sprite attributes) that turns the animation's tile number into a 32-tile
 * frame number and queues the copy of that frame when it changes; frames above 10 use a second
 * block of tiles.
 */
void StreamLargeUnitFrame32Tiles(u16 task, s16 *oam)
{
    struct BattleOamAttributes read;
    u16 tileOffset;
    u16 frame;
    u16 side;
    u16 figure;

    ReadSpriteTaskAttributes((s16)task, (struct BattleOamPair *)&read);
    tileOffset = ((u16)oam[2] - read.tileNum) & TILE_NUMBER_MASK;
    side = gTasks[(s16)task].work.largeUnitSprite.side;
    figure = gTasks[(s16)task].work.largeUnitSprite.figure;
    frame = tileOffset >> 5;

    if (frame > LARGE_FRAME_SECOND_BLOCK)
        oam[2] = ((u16)oam[2] & TILE_NUMBER_FLAGS) + (read.tileNum + 0x20);
    else
        oam[2] = ((u16)oam[2] & TILE_NUMBER_FLAGS) + read.tileNum;

    if (tileOffset != gTasks[(s16)task].work.largeUnitSprite.lastTile
        && (s16)task == gBattleFigures[side].figures[figure].spriteTask)
    {
        gTasks[(s16)task].work.largeUnitSprite.lastTile = tileOffset;
        if (frame > LARGE_FRAME_SECOND_BLOCK)
            LoadLargeUnitFrame32TilesSecondBlock(side, figure, frame);
        else
            LoadLargeUnitFrame32Tiles(side, figure, frame);
    }
}

/*
 * Queues the copy of frame frame (32 tiles) of the unpacked unit sprite of side to the start of
 * that side's sprite tiles; figure is unused.
 */
void LoadLargeUnitFrame32Tiles(u32 sideArg, s32 figure, u32 frameArg)
{
    u16 side;
    u16 frame;
    u16 dest;

    side = sideArg;
    frame = frameArg << 10;
    dest = side << 13;
    QueueCopy(gBattleUnitAnimations[side].tiles[0] + frame, dest + BATTLE_TILE_VRAM, LARGE_FRAME_BYTES);
}

/*
 * Queues the copy of frame frame (32 tiles) of the unpacked unit sprite of side to the second
 * 32-tile block of that side; figure is unused.
 */
void LoadLargeUnitFrame32TilesSecondBlock(u16 side, u16 figure, u16 frame)
{
    u16 frameOffset;
    u16 dest;

    frameOffset = frame << 10;
    dest = (side << 13) + 0x400;
    QueueCopy(gBattleUnitAnimations[side].tiles[0] + frameOffset, dest + BATTLE_TILE_VRAM, LARGE_FRAME_BYTES);
}

/*
 * Setup step of an extra sprite of a large combat unit whose tiles start at number 16 of its side:
 * stores side and figure, then sets flip, palette, tile and priority.
 */
void InitLargeUnitExtraSpriteTile16(void)
{
    struct BattleOamAttributes32 oam;

    ReadSpriteTaskAttributes(gCurrentTask, (struct BattleOamPair *)&oam);
    gTasks[gCurrentTask].work.largeUnitSprite.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.largeUnitSprite.figure = gBattleSpriteFigure;
    oam.hFlip = gBattleSpriteSide ^ 1;
    oam.paletteNum = gBattleSpritePalettes[gBattleSpriteSide][0];
    oam.tileNum = gBattleSpriteSide * SIDE_TILE_COUNT + EXTRA_SPRITE_TILE_16;
    oam.priority = gBattleSpritePriorities[gBattleSpriteSide ^ gBattleAttackerSide];
    ((void (*)(s16, struct BattleOamPair))SetSpriteTaskAttributes)(gCurrentTask,
                                                                   *(struct BattleOamPair *)&oam);
}

/*
 * Setup step of an extra sprite of a large combat unit whose tiles start at number 64 of its side:
 * stores side and figure, then sets flip, palette, tile and priority.
 */
void InitLargeUnitExtraSpriteTile64(void)
{
    struct BattleOamAttributes oam;
    u32 attributeValue;

    ReadSpriteTaskAttributes(gCurrentTask, (struct BattleOamPair *)&oam);
    gTasks[gCurrentTask].work.largeUnitSprite.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.largeUnitSprite.figure = gBattleSpriteFigure;
    attributeValue = (u16)(1 ^ gBattleSpriteSide);
    oam.hFlip = attributeValue;
    attributeValue = gBattleSpritePalettes[gBattleSpriteSide][0];
    oam.paletteNum = attributeValue;
    oam.tileNum = gBattleSpriteSide * SIDE_TILE_COUNT + EXTRA_SPRITE_TILE_64;
    attributeValue = gBattleSpritePriorities[(u16)(gBattleSpriteSide ^ gBattleAttackerSide)];
    oam.priority = attributeValue;
    ((void (*)(s16, struct BattleOamPair))SetSpriteTaskAttributes)(gCurrentTask,
                                                                   *(struct BattleOamPair *)&oam);
}

/*
 * Frame update of an extra sprite of a large combat unit: places it at the position of the figure
 * it belongs to.
 */
void UpdateLargeUnitExtraSpritePosition(void)
{
    u16 side;
    u16 figure;

    side = gTasks[gCurrentTask].work.largeUnitSprite.side;
    figure = gTasks[gCurrentTask].work.largeUnitSprite.figure;
    UpdateBattleFigureSpritePosition(side, figure, gCurrentTask);
}

/*
 * Setup step of an extra sprite of a large combat unit, with tiles from number 96 of its side;
 * installs the callback that loads its 56-tile frames as they are shown.
 */
void InitLargeUnitStreamedExtraSprite56(void)
{
    struct BattleOamAttributes32 oam;

    ReadSpriteTaskAttributes(gCurrentTask, (struct BattleOamPair *)&oam);
    gTasks[gCurrentTask].work.largeUnitSprite.lastTile = 0;
    gTasks[gCurrentTask].work.largeUnitSprite.unk10 = 0;
    gTasks[gCurrentTask].work.largeUnitSprite.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.largeUnitSprite.figure = gBattleSpriteFigure;
    oam.hFlip = gBattleSpriteSide ^ 1;
    oam.paletteNum = gBattleSpritePalettes[gBattleSpriteSide][0];
    oam.tileNum = gBattleSpriteSide * SIDE_TILE_COUNT + EXTRA_SPRITE_TILE_96;
    oam.priority = gBattleSpritePriorities[(u16)(gBattleSpriteSide ^ gBattleAttackerSide)];
    ((void (*)(s16, struct BattleOamPair))SetSpriteTaskAttributes)(gCurrentTask,
                                                                   *(struct BattleOamPair *)&oam);
    SetSpriteTaskCallback(gCurrentTask, (void (*)(void))((u8 *)StreamExtraSpriteFrame56Tiles + 1));
}

/*
 * Sprite callback (task, sprite attributes) that finds the 56-tile frame wanted by the animation,
 * redirects the sprite to its fixed tiles and queues the copy of the frame from the side's RAM
 * buffer.
 */
void StreamExtraSpriteFrame56Tiles(s16 task, struct BattleOamRawAttributes *oam)
{
    struct BattleOamAttributes base;
    u16 tileOffset;
    u16 frame;
    u16 frameTile;
    u16 side;

    ReadSpriteTaskAttributes(task, &base);
    tileOffset = (oam->attr2 - base.tileNum) & TILE_NUMBER_MASK;
    frame = tileOffset / EXTRA_SPRITE_FRAME56_TILES;
    frameTile = tileOffset % EXTRA_SPRITE_FRAME56_TILES;
    side = gTasks[task].work.largeUnitSprite.side;
    oam->attr2 = frameTile + (oam->attr2 & TILE_NUMBER_FLAGS) + base.tileNum;
    if (task == gBattleExtraSpriteTasks[side][3] && tileOffset != gTasks[task].work.largeUnitSprite.lastTile)
    {
        QueueCopy(gBattleExtraTileBuffers[side] + frame * EXTRA_SPRITE_FRAME56_BYTES,
                  BATTLE_TILE_VRAM + side * SIDE_TILE_COUNT * TILE_BYTES + EXTRA_SPRITE_TILE_96 * TILE_BYTES,
                  EXTRA_SPRITE_FRAME56_BYTES);
    }
}

/*
 * Creates a large combat unit for one side with two extra sprites: one whose tiles depend on the
 * CO's sprite style, and one whose tiles, chosen by army, are unpacked to RAM and loaded frame by
 * frame.
 */
void CreateLargeUnitWithCoStyleSprite(u16 side)
{
    u16 animId;
    u16 paletteId;
    u16 tileOffset;
    s32 duration;

    gBattleSpriteSide = side;
    gBattleSpriteFigure = gBattleMainFigure[side];
    animId = gBattleSides[side][SIDE_ARMY];
    paletteId = gBattleSides[side][SIDE_CO];
    SetUpLargeBattleUnit(side);
    tileOffset = side * SIDE_TILE_COUNT * TILE_BYTES + EXTRA_SPRITE_TILE_64 * TILE_BYTES;
    duration = gBattleFigureDrawOrder[side][2] * 7;
    gBattleExtraSpriteTasks[side][2] =
        CreateSpriteTask(gBattleCoStyleSpriteScript, 1, gBattleCoStyleSprites[animId].animation,
                         gBattleCoStyleSprites[animId].spriteData, duration);
    CpuFastSet(gBattleCoStyleSprites[gCoBattleSpriteStyle[paletteId]].tiles,
               (void *)(BATTLE_TILE_VRAM + tileOffset), LARGE_FRAME_BYTES);
    Decompress(gBattleStreamedExtraSprites[animId].tiles, gBattleExtraTileBuffers[side]);
    duration = gBattleFigureDrawOrder[side][4] * 7;
    gBattleExtraSpriteTasks[side][4] =
        CreateSpriteTask(gBattleStreamedExtraSpriteScript, 1, gBattleStreamedExtraSprites[animId].animation,
                         gBattleStreamedExtraSprites[animId].spriteData, duration);
}

/*
 * Places the sprite of task arg2 at the position of figure arg1 of side arg0, subtracting that
 * side's vertical scroll.
 */
void UpdateBattleFigureSpritePosition(u16 side, u16 figureNumber, s16 task)
{
    u8 *pointersBase = (u8 *)&gBattleScrollYPointers;
    u16 *scrollY;
    s32 task32;
    u8 *figuresBase;
    u8 *figureBytes;
    s16 x;
    u16 y;

    scrollY = ((u16 **)pointersBase)[side];
    task32 = task;
    figuresBase = (u8 *)&gBattleFigures;
    figureBytes = figuresBase;
    figureBytes += (figureNumber * BATTLE_FIGURE_SIZE) + (side * BATTLE_SIDE_FIGURES_SIZE);
    x = *((s16 *)(figureBytes + 8));
    y = *((u16 *)(figureBytes + 0xA));
    ((void (*)(s32, s16, s16))SetSpriteTaskPosition)(task32, x, (s16)(y - (*scrollY)));
}

/*
 * Setup step of a large combat unit's main sprite, used by the script whose update fires the
 * shots and then returns the figure to its idle animation. Same work as InitLargeUnitSprite, but
 * the priority comes from a table indexed by side and attacker.
 */
void InitLargeUnitSpriteForFireThenIdle(void)
{
    struct BattleOamAttributes oam;
    u16 *figurePositions;
    u16 *scrollX;
    u16 *scrollY;
    u16 palette;
    u16 priority;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.largeUnitSprite.unk10 = 0;
    gTasks[gCurrentTask].work.largeUnitSprite.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.largeUnitSprite.figure = gBattleSpriteFigure;
    oam.hFlip = gBattleSpriteSide ^ 1;
    palette = gBattleSpritePalettes[gBattleSpriteSide][0];
    oam.paletteNum = palette;
    oam.tileNum = gBattleSpriteSide * SIDE_TILE_COUNT;
    priority = gBattleSpritePrioritiesBySide[gBattleSpriteSide * 2 + gBattleAttackerSide];
    oam.priority = priority;

    figurePositions = (u16 *)
        gBattleFigurePositions2[gBattleSides[gBattleSpriteSide][SIDE_TERRAIN] * BATTLE_TERRAIN_COUNT
                                + gBattleUnitInfo[gBattleSideUnitTypes[gBattleSpriteSide][0]].graphicsIndex];

    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseX =
        figurePositions[(gBattleSpriteSide * 5 + gBattleSpriteFigure) * 2];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x =
        gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseX;
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseY =
        figurePositions[(gBattleSpriteSide * 5 + gBattleSpriteFigure) * 2 + 1];
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y =
        gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseY;
    gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].shotsFired = 0;

    StartAttackerFigureAdvance(gBattleSpriteSide, 0, 0, 0);
    ((void (*)(s16, struct BattleOamPair))SetSpriteTaskAttributes)(gCurrentTask,
                                                                   *(struct BattleOamPair *)&oam);

    scrollX = gBattleScrollXPointers[gBattleSpriteSide];
    scrollY = gBattleScrollYPointers[gBattleSpriteSide];
    SetSpriteTaskPosition(gCurrentTask,
                          gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].x - *scrollX,
                          gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y - *scrollY);

    SetSpriteTaskCallback(
        gCurrentTask,
        gBattleUnitSpriteScripts[gBattleSideUnitTypes[gBattleSpriteSide][0]]
                                [gBattleSides[gBattleSpriteSide][SIDE_WEAPON]][SPRITE_CALLBACK]);
}

/*
 * Frame update of a large combat unit: at each animation signal 2 it fires the next shot with its
 * sound or, when the firing order gives 0xFF, switches the sprite to the unit's animation at +0x4
 * (probably idle); then handles destruction, position and movement.
 */
void UpdateLargeUnitSequentialFireThenIdle(void)
{
    u16 side;
    u16 figure;

    side = gTasks[gCurrentTask].work.largeUnitSprite.side;
    figure = gTasks[gCurrentTask].work.largeUnitSprite.figure;
    if (((u16 (*)(s16))TakeSpriteTaskAnimationSignal)(gCurrentTask) == 2)
    {
        if (gBattleFire[side].firingOrder[gBattleFire[side].currentShot] != NO_SHOT)
        {
            u8 *base;
            s32 offset;
            struct BattleFigure *battleFigure;

            base = (u8 *)gBattleFigures;
            offset = figure * BATTLE_FIGURE_SIZE + side * BATTLE_SIDE_FIGURES_SIZE;
            battleFigure = (struct BattleFigure *)(base + offset);
            CreateBattleShotSprites(side, battleFigure->shotsFired);
            battleFigure->shotsFired++;
            StartSoundEffect(
                gBattleUnitSounds[gBattleSides[side][SIDE_UNIT_TYPE]]
                    .fireSounds[gBattleSides[side][SIDE_WEAPON] - 1][gBattleFire[side].fireSoundCount & 1]);
            gBattleFire[side].fireSoundCount++;
        }
        else
        {
            u8 *base;
            s32 offset;
            struct BattleFigure *battleFigure;

            base = (u8 *)gBattleFigures;
            offset = figure * BATTLE_FIGURE_SIZE + side * BATTLE_SIDE_FIGURES_SIZE;
            battleFigure = (struct BattleFigure *)(base + offset);
            if (battleFigure->spriteTask != -1 && IsTaskActive(battleFigure->spriteTask) != 0)
            {
                SetSpriteTaskAnimationScript(battleFigure->spriteTask,
                                             gBattleUnitAnimations[side].idleAnimation);
            }
        }
        gBattleFire[side].currentShot++;
    }
    UpdateLargeUnitDestruction(side, figure, gCurrentTask);
    UpdateBattleFigureSpritePosition(side, figure, gCurrentTask);
    MoveBattleFigure(side, figure);
}

/*
 * Sprite callback (task, sprite attributes) that turns the animation's tile number into a 64-tile
 * frame number, keeps the sprite on its fixed tiles and queues the copy of the frame when it
 * changes.
 */
void StreamLargeUnitFrame64Tiles(s16 task, struct BattleOamRawAttributes *oam)
{
    struct BattleOamAttributes base;
    u16 tileOffset;
    u16 side;
    u16 figure;
    u16 frame;

    ReadSpriteTaskAttributes(task, &base);
    tileOffset = (oam->attr2 - base.tileNum) & TILE_NUMBER_MASK;
    side = gTasks[task].work.largeUnitSprite.side;
    figure = gTasks[task].work.largeUnitSprite.figure;
    frame = tileOffset >> EXTRA_SPRITE_FRAME64_SHIFT;
    oam->attr2 = (oam->attr2 & TILE_NUMBER_FLAGS) + base.tileNum;
    if (tileOffset != gTasks[task].work.largeUnitSprite.lastTile
        && task == gBattleFigures[side].figures[figure].spriteTask)
    {
        gTasks[task].work.largeUnitSprite.lastTile = tileOffset;
        LoadLargeUnitFrame64Tiles(side, figure, frame);
    }
}

/*
 * Queues the copy of a 64-tile frame of the unpacked unit sprite of one side to the start of that
 * side's sprite tiles; the second argument is not used.
 */
void LoadLargeUnitFrame64Tiles(u16 side, s32 unused, u16 frame)
{
    u16 frameOffset;
    u16 sideOffset;

    frameOffset = (u16)(frame << EXTRA_SPRITE_FRAME64_OFFSET_SHIFT);
    sideOffset = (u16)(side << SIDE_TILE_BLOCK_SHIFT);
    QueueCopy(gBattleUnitAnimations[side].tiles[0] + frameOffset, (void *)(BATTLE_TILE_VRAM + sideOffset),
              EXTRA_SPRITE_FRAME64_BYTES);
}

/*
 * Setup step of the extra sprite whose tiles, from number 64 of its side, depend on the CO's
 * sprite style: stores side and figure, then sets flip, palette, tile and priority.
 */
void InitLargeUnitCoStyleSprite(void)
{
    struct BattleOamAttributes32 oam;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.largeUnitSprite.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.largeUnitSprite.figure = gBattleSpriteFigure;
    oam.hFlip = gBattleSpriteSide ^ 1;
    oam.paletteNum = gBattleSpritePalettes[gBattleSpriteSide][0];
    oam.tileNum = gBattleSpriteSide * SIDE_TILE_COUNT + EXTRA_SPRITE_TILE_64;
    oam.priority = gBattleSpritePriorities[(u16)(gBattleSpriteSide ^ gBattleAttackerSide)];
    ((void (*)(s16, struct BattleOamAttributes32))SetSpriteTaskAttributes)(gCurrentTask, oam);
}

/*
 * Setup step of an extra sprite of a large combat unit with tiles from number 192 of its side;
 * installs a callback that always keeps the sprite on its first tile.
 */
void InitLargeUnitFixedTileExtraSprite(void)
{
    struct BattleOamAttributes32 oam;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.largeUnitSprite.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.largeUnitSprite.figure = gBattleSpriteFigure;
    oam.hFlip = gBattleSpriteSide ^ 1;
    oam.paletteNum = gBattleSpritePalettes[gBattleSpriteSide][0];
    oam.tileNum = gBattleSpriteSide * SIDE_TILE_COUNT + EXTRA_SPRITE_TILE_192;
    oam.priority = gBattleSpritePriorities[(u16)(gBattleSpriteSide ^ gBattleAttackerSide)];
    ((void (*)(s16, struct BattleOamAttributes32))SetSpriteTaskAttributes)(gCurrentTask, oam);
    SetSpriteTaskCallback(gCurrentTask, KeepExtraSpriteOnFirstTile);
}

/*
 * Frame update of the extra sprites of the large unit that has a CO-style sprite: places them at
 * the position of their figure; same code as UpdateLargeUnitExtraSpritePosition.
 */
void UpdateCoStyleUnitExtraSpritePosition(void)
{
    u8 *tasks = (u8 *)&gTasks;
    s32 taskOffset;
    u8 *pointer;
    u16 side;
    u16 figure;

    taskOffset = gCurrentTask * 3; /* sizeof(struct Task) is 3 * 32 bytes */
    taskOffset = taskOffset * 32;
    pointer = tasks + TASK_LARGE_UNIT_SIDE_OFFSET;
    side = *(u16 *)(taskOffset + pointer);
    tasks = tasks + TASK_LARGE_UNIT_FIGURE_OFFSET;
    figure = *(u16 *)(taskOffset + tasks);
    UpdateBattleFigureSpritePosition(side, figure, gCurrentTask);
}

/*
 * Sprite callback (task, sprite attributes) that replaces the animation's tile number by the
 * sprite's first tile and only remembers the requested offset, without copying any tiles.
 */
void KeepExtraSpriteOnFirstTile(s16 task, struct BattleOamRawAttributes *oam)
{
    struct BattleOamAttributes base;
    u16 tileOffset;
    u16 side;

    ReadSpriteTaskAttributes(task, &base);
    tileOffset = (oam->attr2 - base.tileNum) & TILE_NUMBER_MASK;
    side = gTasks[task].work.largeUnitSprite.side;
    oam->attr2 = (oam->attr2 & TILE_NUMBER_FLAGS) + base.tileNum;
    if (tileOffset != gTasks[task].work.largeUnitSprite.lastTile && task == gBattleExtraSpriteTasks[side][3])
        gTasks[task].work.largeUnitSprite.lastTile = tileOffset;
}

/*
 * Setup step of an extra sprite of a large combat unit, with tiles from number 192 of its side;
 * installs the callback that loads its 64-tile frames as they are shown.
 */
void InitLargeUnitStreamedExtraSprite64(void)
{
    struct BattleOamAttributes32 oam;

    ReadSpriteTaskAttributes(gCurrentTask, &oam);
    gTasks[gCurrentTask].work.largeUnitSprite.lastTile = 0;
    gTasks[gCurrentTask].work.largeUnitSprite.unk10 = 0;
    gTasks[gCurrentTask].work.largeUnitSprite.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.largeUnitSprite.figure = gBattleSpriteFigure;
    oam.hFlip = gBattleSpriteSide ^ 1;
    oam.paletteNum = gBattleSpritePalettes[gBattleSpriteSide][0];
    oam.tileNum = gBattleSpriteSide * SIDE_TILE_COUNT + EXTRA_SPRITE_TILE_192;
    oam.priority = gBattleSpritePriorities[(u16)(gBattleSpriteSide ^ gBattleAttackerSide)];
    ((void (*)(s16, struct BattleOamPair))SetSpriteTaskAttributes)(gCurrentTask,
                                                                   *(struct BattleOamPair *)&oam);
    SetSpriteTaskCallback(gCurrentTask, (u8 *)StreamExtraSpriteFrame64Tiles + 1);
}

/* Video memory destination of a 64-tile streamed frame of an extra sprite. */
#define EXTRA_SPRITE_FRAME64_DEST 0x06011800
/*
 * Sprite callback (task, sprite attributes) that finds the 64-tile frame wanted by the animation,
 * redirects the sprite to its fixed tiles and queues the copy of the frame from the side's RAM
 * buffer.
 */
void StreamExtraSpriteFrame64Tiles(s16 a, u16 *p)
{
    struct BattleOamAttributes oam;
    u16 tileOffset;
    u16 w;
    u16 frameTile;
    u16 side;

    ReadSpriteTaskAttributes(a, &oam);
    tileOffset = (p[2] - oam.tileNum) & TILE_NUMBER_MASK;
    w = tileOffset >> 6;
    frameTile = tileOffset & 0x3f;
    side = gTasks[a].work.largeUnitSprite.side;
    p[2] = (p[2] & TILE_NUMBER_FLAGS) + frameTile + oam.tileNum;
    if (a == gBattleExtraSpriteTasks[side][4] && tileOffset != gTasks[a].work.largeUnitSprite.lastTile)
    {
        QueueCopy(gBattleExtraTileBuffers[side] + (w << 11), (side << 13) + EXTRA_SPRITE_FRAME64_DEST,
                  EXTRA_SPRITE_FRAME64_BYTES);
    }
}
