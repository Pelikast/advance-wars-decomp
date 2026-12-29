/*
 * Combat animation figures: per-frame tasks, sprite setup, and streaming of their tiles into
 * video memory.
 */

#include "system.h"
#include "battle.h"
#include "sound.h"
#include "lib.h"

#define TWO_PART_NO_TILE_SLOT     0xFFFF
#define TWO_PART_MAIN_TILE_SLOT   0
#define TWO_PART_SECOND_TILE_SLOT 0x28

#define OAM_TILE_NUMBER_MASK 0x03FF
#define OAM_TILE_FLAGS_MASK  0xFC00

#define BATTLE_OBJ_TILE_VRAM        0x06010000
#define BATTLE_EXTRA_SPRITE_START_Y 150

/* Eight bytes of sprite attributes with the two first halfwords seen as one word. */
struct BattleOamData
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

/* The same eight bytes split into halfword attributes; paletteNum follows priority in attr2. */
struct BattleSpriteAttributes
{
    u16 y : 8;
    u16 affineMode : 2;
    u16 objMode : 2;
    u16 mosaic : 1;
    u16 bpp : 1;
    u16 shape : 2;
    u16 x : 9;
    u16 unused : 3;
    u16 hFlip : 1;
    u16 vFlip : 1;
    u16 size : 2;
    u16 tileNum : 10;
    u16 priority : 2;
    s32 paletteNum : 4;
    u16 affineParam;
};

/* The three attributes of one sprite OAM entry, as given to a sprite task callback. */
struct BattleSpriteEntry
{
    u16 attr0;
    u16 attr1;
    u16 attr2;
};

extern u8 gBattleExtraSpriteAnimation[];
extern u8 gBattleExtraSpriteFrames[];
extern u8 gBattleExtraSpriteScript[];
extern void *gBattleExtraSpriteTiles[];
extern u16 gBattleExtraSpriteStartX[];
extern u16 gBattleFigureJoltOffsets[][12];

/* Signals sent by the sprite task of a combat figure when it reaches a point of its animation. */
#define SPRITE_SIGNAL_SECOND_WEAPON_FIRE 0x1B /* play the sound of weapon 2 */
#define SPRITE_SIGNAL_WEAPON_FIRE        0x1C /* play the sound of the current weapon */

/* Index of a weapon in the fire sound table of a unit type: weapon number minus 1. */
enum
{
    FIRE_SOUND_WEAPON_1 = 0, /* weapon number 1 */
    FIRE_SOUND_WEAPON_2 = 1  /* weapon number 2 */
};

/* The attacker's extra sprite lives at fixed tiles of its side's half of sprite video memory. */
#define BATTLE_SIDE_VRAM_SIZE              0x2000 /* bytes of sprite tiles for one side */
#define BATTLE_SIDE_TILE_COUNT             0x100  /* tiles for one side: 0x2000 / 32 */
#define BATTLE_EXTRA_SPRITE_TILE_NUMBER    0xF0   /* first tile of the extra sprite */
#define BATTLE_EXTRA_SPRITE_VRAM_OFFSET    0x1E00 /* byte offset of that tile: 0xF0 * 32 */
#define BATTLE_EXTRA_SPRITE_TRANSFER_WORDS 0x80   /* 16 tiles of 32 bytes, in 32-bit words */
#define BATTLE_EXTRA_SPRITE_PRIORITY       2      /* OAM priority */
#define BATTLE_EXTRA_SPRITE_FIRST_GRAPHICS_INDEX \
    9 /* first of the graphics indices 9, 10 that get the sprite */

#define BATTLE_TILE_BYTES         32 /* bytes of one 4bpp sprite tile */
#define TILES_PER_ANIMATION_FRAME 16 /* tiles of one animation frame of a figure */
#define BATTLE_FIGURE_FRAME_BYTES (TILES_PER_ANIMATION_FRAME * BATTLE_TILE_BYTES)

#define JOLT_STEP_COUNT        6 /* steps of the diagonal jolt */
#define SPRITE_SIGNAL_FOOTSTEP 3 /* the figure takes one step */

/*
 * Per-frame task of a combat figure: moves it, applies the hit flash and shake, places its sprite,
 * and plays the sound of weapon 2 on SPRITE_SIGNAL_SECOND_WEAPON_FIRE and of the current weapon on
 * SPRITE_SIGNAL_WEAPON_FIRE.
 */
void UpdateBattleFigureWithTwoFireSounds(void)
{
    u16 side;
    u16 figureIndex;
    u16 signal;
    u16 flashStep;
    u16 *originX;
    u16 *originY;

    side = gTasks[gCurrentTask].work.battleFigureSprite.side;
    figureIndex = gTasks[gCurrentTask].work.battleFigureSprite.figureIndex;
    signal = TakeSpriteTaskAnimationSignal(gCurrentTask);
    originX = gBattleScrollXPointers[side];
    originY = gBattleScrollYPointers[side];
    MoveBattleFigure(side, figureIndex);
    flashStep = UpdateBattleFigureHitFlash(side, figureIndex, gCurrentTask);

    if (signal == SPRITE_SIGNAL_SECOND_WEAPON_FIRE)
    {
        StartSoundEffect(gBattleUnitSounds[gBattleSides[side][SIDE_UNIT_TYPE]]
                             .fireSounds[FIRE_SOUND_WEAPON_2][gBattleFire[side].fireSoundCount & 1]);
        gBattleFire[side].fireSoundCount++;
    }
    if (signal == SPRITE_SIGNAL_WEAPON_FIRE)
    {
        StartSoundEffect(
            gBattleUnitSounds[gBattleSides[side][SIDE_UNIT_TYPE]]
                .fireSounds[gBattleSides[side][SIDE_WEAPON] - 1][gBattleFire[side].fireSoundCount & 1]);
        gBattleFire[side].fireSoundCount++;
    }

    gBattleFigures[side].figures[figureIndex].x += gBattleHitShakeOffsets[side][flashStep];
    SetSpriteTaskPosition(gCurrentTask, gBattleFigures[side].figures[figureIndex].x - *originX,
                          gBattleFigures[side].figures[figureIndex].y - *originY);
}

/*
 * Sprite callback (task, sprite entry) for figures made of two parts: redirects the animation's
 * tile number to a fixed video memory slot and loads the matching frame of the main or second part
 * when it changes.
 */
void StreamTwoPartBattleFigureTiles(u16 taskId, u16 *sprite)
{
    struct BattleOamData oam;
    u16 tileOffset;
    u16 vramTile;
    u16 side;
    u16 figureIndex;

    ReadSpriteTaskAttributes((s16)taskId, &oam);
    tileOffset = (sprite[2] - oam.tileNum) & OAM_TILE_NUMBER_MASK;

    if (gTwoPartFigureTileSlots[tileOffset] != TWO_PART_NO_TILE_SLOT)
    {
        side = gTasks[(s16)taskId].work.battleFigureSprite.side;
        figureIndex = gTasks[(s16)taskId].work.battleFigureSprite.figureIndex;
        vramTile = gTwoPartFigureTileSlots[tileOffset];
        sprite[2] = vramTile + (sprite[2] & OAM_TILE_FLAGS_MASK) + oam.tileNum;

        if (vramTile == TWO_PART_MAIN_TILE_SLOT)
        {
            if (gTasks[(s16)taskId].work.battleFigureSprite.tileOffset != tileOffset
                && (s16)taskId == gBattleFigures[side].figures[figureIndex].spriteTask)
            {
                gTasks[(s16)taskId].work.battleFigureSprite.tileOffset = tileOffset;
                LoadTwoPartFigureMainTiles(side, figureIndex, gTwoPartFigureFrameByTile[tileOffset]);
            }
        }

        if (vramTile == TWO_PART_SECOND_TILE_SLOT)
        {
            if (gTasks[(s16)taskId].work.battleFigureSprite.secondPartTileOffset != tileOffset
                && (s16)taskId == gBattleFigures[side].figures[figureIndex].spriteTask)
            {
                gTasks[(s16)taskId].work.battleFigureSprite.secondPartTileOffset = tileOffset;
                LoadTwoPartFigureSecondTiles(side, figureIndex, gTwoPartFigureFrameByTile[tileOffset]);
            }
        }
    }
}

/*
 * If side player is the attacker and its unit has graphics index 9 or 10, loads the 16 extra tiles
 * chosen by the CO's sprite style and creates an additional sprite; what the sprite depicts is not
 * known.
 */
void CreateBattleAttackerExtraSprite(u16 player)
{
    if (player == gBattleAttackerSide)
    {
        if ((u16)(gBattleUnitInfo[gBattleSides[player][SIDE_UNIT_TYPE]].graphicsIndex
                  - BATTLE_EXTRA_SPRITE_FIRST_GRAPHICS_INDEX)
            <= 1)
        {
            CpuFastSet(gBattleExtraSpriteTiles[gCoBattleSpriteStyle[gBattleSides[player][SIDE_CO]]],
                       (void *)(BATTLE_OBJ_TILE_VRAM
                                + (u16)(player * BATTLE_SIDE_VRAM_SIZE + BATTLE_EXTRA_SPRITE_VRAM_OFFSET)),
                       BATTLE_EXTRA_SPRITE_TRANSFER_WORDS);
            gBattleSpriteSide = player;
            gBattleFigureEffectTasks[player][0] = CreateSpriteTask(
                gBattleExtraSpriteScript, 1, gBattleExtraSpriteAnimation, gBattleExtraSpriteFrames, 60);
        }
    }
}

/*
 * Setup of the attacker's additional combat sprite: flip, palette, tiles, priority and starting
 * position (x from a table by side, y 150).
 */
void InitBattleAttackerExtraSprite(void)
{
    struct BattleSpriteAttributes sprite;

    ReadSpriteTaskAttributes(gCurrentTask, &sprite);
    gTasks[gCurrentTask].work.battleFigureSprite.side = gBattleSpriteSide;
    sprite.hFlip = (gBattleSpriteSide ^ 1) & 1;
    sprite.paletteNum = gBattleSpritePalettes[gBattleSpriteSide][0];
    sprite.tileNum = gBattleSpriteSide * BATTLE_SIDE_TILE_COUNT + BATTLE_EXTRA_SPRITE_TILE_NUMBER;
    sprite.priority = BATTLE_EXTRA_SPRITE_PRIORITY;
    /* Needed to match: the cast passes the whole attribute structure by value. */
    ((void (*)(s16, struct BattleSpriteAttributes))SetSpriteTaskAttributes)(gCurrentTask, sprite);
    gBattleExtraSpriteX[gBattleSpriteSide] = gBattleExtraSpriteStartX[gBattleSpriteSide];
    gBattleExtraSpriteY[gBattleSpriteSide] = BATTLE_EXTRA_SPRITE_START_Y;
}

/*
 * Places the attacker's additional combat sprite each frame at its stored position minus the
 * scroll of its side.
 */
void UpdateBattleAttackerExtraSprite(void)
{
    u16 side;
    u16 *originX;
    u16 *originY;

    side = gTasks[gCurrentTask].work.battleFigureSprite.side;
    originX = gBattleScrollXPointers[side];
    originY = gBattleScrollYPointers[side];
    SetSpriteTaskPosition(gCurrentTask, gBattleExtraSpriteX[side] - *originX,
                          gBattleExtraSpriteY[side] - *originY);
}

/*
 * Sprite callback (task, sprite entry), an identical copy of StreamBattleFigureTiles with no known
 * caller: keeps the sprite on fixed tiles and loads the tiles of the animation frame when the
 * frame changes.
 */
void StreamBattleFigureTilesUnused(s16 taskId, struct BattleSpriteEntry *sprite)
{
    struct BattleOamData oam;
    u16 tileOffset;
    u16 frame;
    u16 side;
    u16 figureIndex;

    ReadSpriteTaskAttributes(taskId, &oam);
    tileOffset = (sprite->attr2 - oam.tileNum) & OAM_TILE_NUMBER_MASK;
    frame = tileOffset >> 4;
    side = gTasks[taskId].work.battleFigureSprite.side;
    figureIndex = gTasks[taskId].work.battleFigureSprite.figureIndex;
    sprite->attr2 = (sprite->attr2 & OAM_TILE_FLAGS_MASK) + oam.tileNum;
    if (tileOffset != gTasks[taskId].work.battleFigureSprite.tileOffset
        && taskId == gBattleFigures[side].figures[figureIndex].spriteTask)
    {
        gTasks[taskId].work.battleFigureSprite.tileOffset = tileOffset;
        QueueBattleFigureFrameTiles_BattleFigures(side, figureIndex, frame);
    }
}

/*
 * Per-frame task of a combat figure: moves it, adds the vertical recoil of its side and the
 * six-step diagonal jolt when triggered, plays the shot sound on SPRITE_SIGNAL_WEAPON_FIRE and
 * counts a footstep on SPRITE_SIGNAL_FOOTSTEP.
 */
void UpdateBattleFigureWithRecoil(void)
{
    struct BattleFigure *entry;
    u8 *base;
    u16 side, figureIndex, signal;
    u16 *originX, *originY;
    u16 offsetX, offsetY;

    side = gTasks[gCurrentTask].work.battleFigureSprite.side;
    figureIndex = gTasks[gCurrentTask].work.battleFigureSprite.figureIndex;
    signal = TakeSpriteTaskAnimationSignal(gCurrentTask);
    MoveBattleFigure(side, figureIndex);
    gLargeUnitDestructionTimerStep[side][figureIndex] += gLargeUnitDestructionStarted[side][figureIndex];
    if (gLargeUnitDestructionTimerStep[side][figureIndex] == JOLT_STEP_COUNT)
    {
        gLargeUnitDestructionTimerStep[side][figureIndex] = 0;
        gLargeUnitDestructionStarted[side][figureIndex] = 0;
    }
    originX = gBattleScrollXPointers[side];
    originY = gBattleScrollYPointers[side];
    if (signal == SPRITE_SIGNAL_WEAPON_FIRE)
    {
        StartSoundEffect(
            gBattleUnitSounds[gBattleSides[side][SIDE_UNIT_TYPE]]
                .fireSounds[gBattleSides[side][SIDE_WEAPON] - 1][gBattleFire[side].fireSoundCount & 1]);
        gBattleFire[side].fireSoundCount++;
    }
    if (signal == SPRITE_SIGNAL_FOOTSTEP)
        gBattleFootstepCount++;
    offsetX = gBattleFigureJoltOffsets[side][gLargeUnitDestructionTimerStep[side][figureIndex] * 2];
    offsetY = gBattleFigureJoltOffsets[side][gLargeUnitDestructionTimerStep[side][figureIndex] * 2 + 1]
              - gBattleRecoilOffsets2[gBattleRecoil[side].step];
    base = (u8 *)gBattleFigures;
    /* Needed to match: the figure is addressed as an offset into the whole array. */
    entry = (struct BattleFigure *)(figureIndex * sizeof(struct BattleFigure)
                                    + side * sizeof(struct BattleSideFigures) + base);
    entry->x += offsetX;
    entry->y += offsetY;
    SetSpriteTaskPosition(gCurrentTask, entry->x - *originX, entry->y - *originY);
}

/*
 * Sprite callback (task, sprite entry) that keeps a combat figure on its fixed tiles and loads the
 * tiles of the animation frame when the frame changes.
 */
void StreamBattleFigureTiles(s16 taskId, struct BattleSpriteEntry *sprite)
{
    struct BattleOamData oam;
    u16 tileOffset;
    u16 animationFrame;
    u16 side;
    u16 figureIndex;

    ReadSpriteTaskAttributes(taskId, &oam);
    tileOffset = (sprite->attr2 - oam.tileNum) & OAM_TILE_NUMBER_MASK;
    animationFrame = tileOffset / TILES_PER_ANIMATION_FRAME;
    side = gTasks[taskId].work.battleFigureSprite.side;
    figureIndex = gTasks[taskId].work.battleFigureSprite.figureIndex;
    sprite->attr2 = (sprite->attr2 & OAM_TILE_FLAGS_MASK) + oam.tileNum;
    if (tileOffset != gTasks[taskId].work.battleFigureSprite.tileOffset
        && taskId == gBattleFigures[side].figures[figureIndex].spriteTask)
    {
        gTasks[taskId].work.battleFigureSprite.tileOffset = tileOffset;
        QueueBattleFigureFrameTiles_BattleFigures(side, figureIndex, animationFrame);
    }
}

/*
 * Wrapper stored in a table: queues the tiles of the given animation frame for the figure at
 * figureIndex on side.
 */
void LoadBattleFigureFrameTiles(u16 side, u16 figureIndex, u16 animationFrame)
{
    QueueBattleFigureFrameTiles_BattleFigures(side, figureIndex, animationFrame);
}

/*
 * Queues the copy to sprite video memory of the 16 tiles of the given animation frame for the
 * figure at figureIndex on side, using the tile set that matches the figure's HP.
 */
void QueueBattleFigureFrameTiles_BattleFigures(u16 side, u16 figureIndex, u32 animationFrame)
{
    u16 unitType = gBattleSides[side][SIDE_UNIT_TYPE];
    u16 frameByteOffset = (u16)(animationFrame * BATTLE_FIGURE_FRAME_BYTES);
    u16 vramOffset =
        (u16)((side * BATTLE_SIDE_TILE_COUNT + figureIndex * gBattleUnitInfo[unitType].tilesPerFigure)
              * BATTLE_TILE_BYTES);
    u16 tileSet = gBattleFigureTileSetByHp[gBattleFigures[side].figures[figureIndex].hpBefore];
    u32 tiles = (u32)gBattleUnitAnimations[side].tiles[tileSet] + frameByteOffset;

    QueueCopy((void *)tiles, (void *)(BATTLE_OBJ_TILE_VRAM + vramOffset), BATTLE_FIGURE_FRAME_BYTES);
}
