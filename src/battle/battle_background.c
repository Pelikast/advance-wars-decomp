/*
 * Battle screen background: terrain sprite tasks, background scroll and drift, recoil of the two
 * sides, and loading of the combat backgrounds with their tiles, tilemaps and palettes.
 */

#include "system.h"
#include "battle.h"
#include "versus.h"
#include "lib.h"

#define BATTLE_SCROLL_LENGTH           40
#define BATTLE_BACKGROUND_AIR          0x14
#define BATTLE_BACKGROUND_ARMY_HQ_BASE 0x15
#define MOVEMENT_CLASS_SEA             2
#define TARGET_HIT_EFFECT_AIR          3

enum
{
    BATTLE_SCROLL_NONE = 0,
    BATTLE_SCROLL_NORMAL = 1,
    BATTLE_SCROLL_DRIFTING = 2
};

/* Properties of one terrain sprite of the combat screen. */
struct BattleTerrainSpriteData
{
    u16 spriteId; /* 0xFFFF = no terrain sprite for this background */
    u16 unk02;
    void *tiles; /* copied to video memory with the background */
    void *palette;
    u32 spriteTiles; /* given to the task of the terrain sprite */
    u32 spritePalette;
};

/* OAM attributes of a sprite task, read and changed before the task is updated. */
struct BattleSpriteAttributeBits
{
    u32 y : 8;
    u32 affine : 2;
    u32 mode : 2;
    u32 mosaic : 1;
    u32 bitsPerPixel : 1;
    u32 shape : 2;
    u32 x : 9;
    u32 matrix : 3;
    u32 hFlip : 1;
    u32 vFlip : 1;
    u32 size : 2;
    u32 tile : 10;
    u32 priority : 2;
    u32 palette : 4;
    u32 rest : 16;
};

/* The sprite attribute structure is already an enum tag in the headers. */
#define SpriteAttributes BattleSpriteAttributeBits

/* Scroll and drift state of the background of one side (entry 0 = left, entry 1 = right). */
struct BattleBackgroundScrollData
{
    u16 scrollMode; /* 0 = none, 1 = normal, 2 = drifting */
    u16 unk02;
    u16 *path;          /* 40 X offsets followed by 40 Y offsets */
    u16 hasScrollEnded; /* 1 once the 40-frame scroll is over */
    u16 driftDirection;
    u16 unk0C;
    u16 frame;
};

/* Tables and state used only by this file. */
extern struct BattleTerrainSpriteData gBattleTerrainSprites[];
extern u8 gBattleTerrainSpriteTaskScript[];
extern u16 gBattleTerrainSpriteTiles[];
extern struct BattleBackgroundScrollData gBattleBackgroundScroll[];
extern u16 gBattleRecoilOffsets[];

struct BattleBackgroundData
{
    u8 kind;
    u8 filler01[3];
    u32 tiles;
    u32 tilemap;
    u32 palettes[3];
};

extern struct BattleBackgroundData gBattleBackgrounds[];
extern u16 gBattleBackgroundDriftDirections[];
extern u16 gBattleNoScrollPath[];
extern u16 *gBattleScrollPaths[];
extern volatile u16 *gDecompressionBuffer;

/*
 * Creates the terrain sprite of a side and figure when the terrain of that side has one, and
 * stores its task number.
 */
void CreateBattleTerrainSprite(u16 side, u16 figure)
{
    u16 terrain;
    int taskIndex;

    terrain = gBattleSides[side][SIDE_TERRAIN];
    if (gBattleTerrainSprites[terrain].spriteId != 0xFFFF)
    {
        gBattleSpriteSide = side;
        gBattleSpriteFigure = figure;
        taskIndex = gBattleFigureDrawOrder[side][figure] * 7;
        gBattleExtraSpriteTasks[side][figure] =
            CreateSpriteTask(gBattleTerrainSpriteTaskScript, 1, gBattleTerrainSprites[terrain].spriteTiles,
                             gBattleTerrainSprites[terrain].spritePalette, taskIndex);
    }
}

/*
 * Sets up a terrain sprite of the combat screen: side, figure, mirroring, palette, tiles, priority
 * and the position of its figure.
 */
void InitBattleTerrainSprite(void)
{
    struct SpriteAttributes attributes;

    attributes = ((struct SpriteAttributes (*)(s16))GetSpriteTaskAttributes)(gCurrentTask);
    gTasks[gCurrentTask].work.battleTerrainSprite.side = gBattleSpriteSide;
    gTasks[gCurrentTask].work.battleTerrainSprite.figure = gBattleSpriteFigure;
    attributes.hFlip = gBattleSpriteSide ^ 1;
    attributes.palette = gBattleSpritePalettes[0][gBattleSpriteSide * 3 + 2];
    attributes.tile = gBattleTerrainSpriteTiles[gBattleSpriteSide];
    attributes.priority = gBattleSpritePriorities[gBattleSpriteSide ^ gBattleAttackerSide];
    ((void (*)(s16, struct SpriteAttributes))SetSpriteTaskAttributes)(gCurrentTask, attributes);
    SetSpriteTaskPosition(gCurrentTask,
                          (s16)gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].baseX,
                          (s16)gBattleFigures[gBattleSpriteSide].figures[gBattleSpriteFigure].y);
}

/*
 * Keeps a terrain sprite at the position of its figure, minus the scroll of its side, while the
 * background scroll of that side is running.
 */
void UpdateBattleTerrainSprite(void)
{
    u16 side;
    u16 figureIndex;
    u8 *base;
    s32 offset;
    struct BattleFigure *figure;
    u16 *scrollX;
    u16 *scrollY;

    side = gTasks[gCurrentTask].work.battleTerrainSprite.side;
    figureIndex = gTasks[gCurrentTask].work.battleTerrainSprite.figure;
    if (gBattleBackgroundScroll[side].hasScrollEnded != 1
        && gBattleBackgroundScroll[side].scrollMode != BATTLE_SCROLL_NONE)
    {
        base = (u8 *)gBattleFigures;
        offset = figureIndex * 36 + side * 180;
        figure = (struct BattleFigure *)(base + offset);
        scrollX = gBattleScrollXPointers[side];
        scrollY = gBattleScrollYPointers[side];
        SetSpriteTaskPosition(gCurrentTask, figure->x - *scrollX, figure->y - *scrollY);
    }
}

/*
 * Advances the 40-frame scroll of the combat background of a side and adds the slow continuous
 * drift when that side uses it.
 */
void UpdateBattleBackgroundScroll(u16 side)
{
    u16 frame;
    u16 drift;
    u16 *path;
    u16 *scrollX;
    u16 *scrollY;

    gBattleBackgroundScroll[side].frame++;
    frame = gBattleBackgroundScroll[side].frame;
    drift = 0;
    if (gBattleStateFlags.isStaged)
    {
        gBattleBackgroundScroll[side].hasScrollEnded = 1;
        frame = 0;
    }
    else
    {
        if (frame == BATTLE_SCROLL_LENGTH)
            gBattleBackgroundScroll[side].hasScrollEnded = 1;
        if (gBattleBackgroundScroll[side].hasScrollEnded == 1)
            frame = 0;
    }
    if (gBattleBackgroundScroll[side].scrollMode == BATTLE_SCROLL_DRIFTING)
    {
        drift = gBattleBackgroundScroll[side].frame & 1;
        if (side != 0)
            drift = -drift;
    }
    path = gBattleBackgroundScroll[side].path;
    scrollX = gBattleScrollXPointers[side];
    scrollY = gBattleScrollYPointers[side];
    scrollX[0] = scrollX[0] + drift + path[frame];
    scrollY[0] = scrollY[0] + path[frame + BATTLE_SCROLL_LENGTH];
}

/* Updates the recoil of both sides of the combat screen. */
void UpdateBattleRecoils(void)
{
    UpdateBattleRecoil(0);
    UpdateBattleRecoil(1);
}

/*
 * Advances the recoil of a side by one step and writes its offset to the vertical scroll of that
 * side.
 */
void UpdateBattleRecoil(u16 side)
{
    u16 *scrollY;
    struct BattleRecoil *recoil[2];
    u16 offset;

    recoil[0] = gBattleRecoil;
    recoil[0] = &recoil[0][side];
    if (recoil[0]->isActive == 1)
    {
        recoil[1] = recoil[0];
        offset = 0;
        if (recoil[0]->step <= 4)
        {
            recoil[1]->step++;
            offset = gBattleRecoilOffsets[recoil[0]->step];
        }
        else
        {
            recoil[0]->step = 0;
            recoil[0]->isActive = 0;
        }
        scrollY = gBattleScrollYPointers[side];
        *scrollY = offset;
    }
}

/*
 * Chooses the combat background of each side from its terrain and unit type, then loads both and
 * prepares their scroll.
 */
void LoadBattleBackgrounds(u16 leftTerrain, s16 rightTerrain)
{
    s32 leftBackground;
    s32 rightBackground;
    struct BattleUnitInfo *info;
    struct BattleUnitInfo *leftInfo;
    struct BattleUnitInfo *rightInfo;

    leftBackground = leftTerrain;
    rightBackground = (u16)rightTerrain;

    info = gBattleUnitInfo;

    leftInfo = &info[gBattleSides[0][SIDE_UNIT_TYPE]];
    if (leftInfo->targetHitEffect == TARGET_HIT_EFFECT_AIR)
        leftBackground = BATTLE_BACKGROUND_AIR;

    rightInfo = &info[gBattleSides[1][SIDE_UNIT_TYPE]];
    if (rightInfo->targetHitEffect == TARGET_HIT_EFFECT_AIR)
        rightBackground = BATTLE_BACKGROUND_AIR;

    if (leftInfo->movementClass == MOVEMENT_CLASS_SEA)
        leftBackground = TERRAIN_SEA;
    if (rightInfo->movementClass == MOVEMENT_CLASS_SEA)
        rightBackground = TERRAIN_SEA;

    leftBackground = ((s32 (*)(s32, s32))GetOwnedTerrainBattleBackground)(0, leftBackground);
    rightBackground = ((s32 (*)(s32, s32))GetOwnedTerrainBattleBackground)(1, rightBackground);

    ((void (*)(s32, s32))InitBattleBackgroundScroll)(leftBackground, rightBackground);
    ((void (*)(s32, s32, s32, s32, s32, s32, s32))LoadBattleBackground)(
        0, leftBackground, 0x06008000, 0x06003000, 0x05000020, 0x06017C00, 0x05000380);
    ((void (*)(s32, s32, s32, s32, s32, s32, s32))LoadBattleBackground)(
        1, rightBackground, 0x0600C000, 0x06003800, 0x05000080, 0x06017E00, 0x050003A0);
}

/*
 * Replaces background 8 by the version matching the army that owns the terrain of side index;
 * other values are returned unchanged.
 */
u16 GetOwnedTerrainBattleBackground(u16 index, u16 value)
{
    if (value == TERRAIN_HQ)
        value = gBattleTerrainOwnerColors[index] + BATTLE_BACKGROUND_ARMY_HQ_BASE;
    return value;
}

/*
 * Loads combat background background for a side: tiles, tilemap and palette, plus the tiles and
 * palette of its terrain sprite if it has one.
 */
void LoadBattleBackground(u16 side, u16 background, s32 tilesVram, s32 tilemapVram, s32 paletteVram,
                          s32 spriteTilesVram, s32 spritePaletteVram)
{
    u16 idx;
    u16 blankTile;
    u16 *p;
    s32 i;

    idx = background;
    blankTile = 0x1FF;
    p = gBattleTilemapBuffer;
    i = 0x800;
    do
    {
        *p = blankTile;
        p++;
        i--;
    } while (i != 0);

    ((s32 (*)(u16, s32, s32))LoadBattleBackgroundTiles)(idx, tilesVram, 0x4000);
    LoadBattleBackgroundTilemap(idx, (void *)tilemapVram, 0x800, side);
    LoadBattleBackgroundPalette(idx, paletteVram, 0x60);
    if (gBattleTerrainSprites[idx].spriteId != 0xFFFF)
    {
        CpuFastSet(gBattleTerrainSprites[idx].tiles, (void *)spriteTilesVram, 0x80);
        CpuFastSet(gBattleTerrainSprites[idx].palette, (void *)spritePaletteVram, 8);
    }
}

/*
 * Chooses the scroll path of each side from the two backgrounds, the attacking side and the combat
 * flags; some unit types get no scroll.
 */
void InitBattleBackgroundScroll(u16 leftBackground, u16 rightBackground)
{
    u16 ip;
    u8 a;
    u8 b;
    u16 i;

    ip = 0;
    a = gBattleBackgrounds[leftBackground].kind;
    b = gBattleBackgrounds[rightBackground].kind;
    for (i = 0; i < 2; i++)
    {
        gBattleBackgroundScroll[i].driftDirection = 0;
        gBattleBackgroundScroll[i].unk0C = 0;
        gBattleBackgroundScroll[i].scrollMode = BATTLE_SCROLL_NORMAL;
        gBattleBackgroundScroll[i].hasScrollEnded = 0;
        gBattleBackgroundScroll[i].frame = 0;
    }
    if (gBattleAttackerSide == 0)
        ip = (b + a * 3) * 2;
    if (gBattleAttackerSide == 1)
        ip = (u16)((a + b * 3) * 2 + 0x12);
    if (gBattleStateFlags.isStaged)
    {
        if (gBattleStateFlags.scrollsLeftSide)
            gBattleBackgroundScroll[0].path = gBattleScrollPaths[ip];
        else
            gBattleBackgroundScroll[0].path = gBattleNoScrollPath;
        if (gBattleStateFlags.scrollsRightSide)
            gBattleBackgroundScroll[1].path = gBattleScrollPaths[ip + 1];
        else
            gBattleBackgroundScroll[1].path = gBattleNoScrollPath;
    }
    else
    {
        gBattleBackgroundScroll[0].path = gBattleScrollPaths[ip];
        gBattleBackgroundScroll[1].path = gBattleScrollPaths[ip + 1];
    }
    SetBattleBackgroundDrift(0, a);
    SetBattleBackgroundDrift(1, b);
    if (gBattleUnitInfo[gBattleSides[0][SIDE_UNIT_TYPE]].graphicsIndex == 9)
        gBattleBackgroundScroll[0].path = gBattleNoScrollPath;
    if (gBattleUnitInfo[gBattleSides[1][SIDE_UNIT_TYPE]].graphicsIndex == 9)
        gBattleBackgroundScroll[1].path = gBattleNoScrollPath;
    if (gBattleUnitInfo[gBattleSides[0][SIDE_UNIT_TYPE]].graphicsIndex == 0xA)
        gBattleBackgroundScroll[0].path = gBattleNoScrollPath;
    if (gBattleUnitInfo[gBattleSides[1][SIDE_UNIT_TYPE]].graphicsIndex == 0xA)
        gBattleBackgroundScroll[1].path = gBattleNoScrollPath;
    if (gBattleUnitInfo[gBattleSides[0][SIDE_UNIT_TYPE]].graphicsIndex == 0xE)
        gBattleBackgroundScroll[0].path = gBattleNoScrollPath;
    if (gBattleUnitInfo[gBattleSides[1][SIDE_UNIT_TYPE]].graphicsIndex == 0xE)
        gBattleBackgroundScroll[1].path = gBattleNoScrollPath;
}

/*
 * Has no visible effect: runs an empty loop of 40 turns and writes the background 1 vertical
 * scroll back unchanged.
 */
void BattleBackgroundNoOp(void)
{
    u16 frame;

    frame = 0;
    do
    {
        frame += 1;
    } while ((u32)frame <= 0x27U);
    gBg1ScrollY = *(vu16 *)&gBg1ScrollY;
}

/*
 * Turns on the continuous horizontal drift of a side when its background layout kind is 1 or 2.
 */
void SetBattleBackgroundDrift(u16 index, u16 mode)
{
    u16 values[2];

    CopyMemory_StringMemory((u8 *)values, (u8 *)gBattleBackgroundDriftDirections, 4);
    switch (mode)
    {
    case 2:
        gBattleBackgroundScroll[index].driftDirection = values[index];
        gBattleBackgroundScroll[index].scrollMode = BATTLE_SCROLL_DRIFTING;
        break;
    case 1:
        gBattleBackgroundScroll[index].driftDirection = values[index];
        gBattleBackgroundScroll[index].scrollMode = BATTLE_SCROLL_DRIFTING;
        break;
    }
}

/* Empty function with no known caller. */
void nullsub_80529F8(void)
{
}

/* Empty function with no known caller. */
void nullsub_80529FC(void)
{
}

/*
 * Copies size bytes of the combat tilemap buffer to dest; the loops before the copy do nothing,
 * and no caller is known.
 */
void CopyBattleTilemapBuffer(s32 unused, void *dest, u32 size, s32 isNarrow)
{
    s32 offset;
    s32 row;
    s32 col;

    if (isNarrow != 0)
    {
        offset = 0;
        for (row = 0; row < 45; row++)
        {
            for (col = 0; col < 15; col++, offset++)
            {
            }
            offset += 17;
            if (offset + 15 > 0x800)
                break;
        }
    }
    else
    {
        for (row = 0; row < 0x800; row++)
        {
        }
    }
    CpuFastSet(gBattleTilemapBuffer, dest, (size / 4) & 0x1FFFFF);
}

/* Decompresses the tiles of combat background to video memory address dest. */
void LoadBattleBackgroundTiles(s32 background, s32 dest)
{
    LZ77UnCompVram(gBattleBackgrounds[background].tiles, dest);
}

/*
 * Copies size bytes of the palette of combat background to dest, using the palette variant for
 * the current combat weather.
 */
void LoadBattleBackgroundPalette(s32 background, s32 dest, s32 size)
{
    u8 *palettes = (u8 *)gBattleBackgrounds;
    s32 offset = (gBattleWeather * 4) + (background * 0x18);
    u8 *base = palettes + 0xC;

    CpuFastSet(*(s32 *)(offset + base), (void *)dest, ((u32)(size << 9)) >> 0xB);
}

/*
 * Decompresses the tilemap of combat background and copies size bytes of it to dest; when side is
 * set the scenery is mirrored and uses palette 4 instead of 1.
 */
void LoadBattleBackgroundTilemap(s32 background, void *dest, u32 size, s32 side)
{
    s32 i;
    s32 j;
    s32 k;

    LZ77UnCompWram(gBattleBackgrounds[background].tilemap, (void *)gDecompressionBuffer);

    if (side != 0)
    {
        if (gBattleBackgrounds[background].kind == 1 || gBattleBackgrounds[background].kind == 2)
        {
            i = 0;
            for (j = 0; j <= 0x40 && i != 0x800; j++)
            {
                for (k = 0x1f; k >= 0; k--, i++)
                    gBattleTilemapBuffer[i] = (gDecompressionBuffer[j * 32 + k] + 0x4000) | 0x400;
            }
        }
        else
        {
            i = 0;
            for (j = 0; j <= 0x2c; j++)
            {
                for (k = 0x10; k >= 0; k--, i++)
                    gBattleTilemapBuffer[i + 13] = (gDecompressionBuffer[j * 32 + k] + 0x4000) | 0x400;
                i += 0xf;
                if (i + 0xf > 0x800)
                    break;
            }
        }
    }
    else
    {
        for (j = 0; j <= 0x7ff; j++)
            gBattleTilemapBuffer[j] = gDecompressionBuffer[j] + 0x1000;
    }
    CpuFastSet(gBattleTilemapBuffer, dest, (size / 4) & 0x1FFFFF);
}
