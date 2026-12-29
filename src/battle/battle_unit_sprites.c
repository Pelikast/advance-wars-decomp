/*
 * Battle screen unit sprites: palettes, hit flashes, sprite attributes and creation of the
 * animated figures of the combat units.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "lib.h"

/* Number of steps of the hit flash of a figure before it starts over. */
#define HIT_FLASH_STEP_COUNT 4

#define COLOR_RED_MASK   0x001F
#define COLOR_GREEN_MASK 0x03E0
#define COLOR_BLUE_MASK  0x7C00

/* Graphics indexes of combat units whose sprites need a special setup. */
enum
{
    BATTLE_GRAPHICS_APC = 6,
    BATTLE_GRAPHICS_FIGHTER = 0x10,
    BATTLE_GRAPHICS_BOMBER = 0x11,
    BATTLE_GRAPHICS_LARGE_UNIT = 0x13,
    BATTLE_GRAPHICS_CO_STYLE = 0x14,
    BATTLE_GRAPHICS_CRUISER = 0x15,
    BATTLE_GRAPHICS_LANDER = 0x16,
    BATTLE_GRAPHICS_SUBMARINE = 0x17,
};

/* The combat screen flags read as their raw byte, as the original code does. */
#define BATTLE_STATE_FLAGS (*(u8 *)&gBattleStateFlags)

/* Attributes of a sprite task read by the hit flash updates: first word and palette nibble. */
struct BattleSpriteAttributes
{
    s32 word0;
    u8 byte4;
    u8 lowNibble : 4;
    u8 palette : 4;
    u8 byte6;
    u8 byte7;
};

/* OAM attributes of one combat figure, as stored in a sprite task. */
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

/* The two words of a sprite task attributes block, passed by value to SetSpriteTaskAttributes. */
struct BattleSpriteWords
{
    u32 word0;
    u32 word1;
};

/* State left by the last placed figure sprite: its side and the side used for its priority. */
struct BattleSpritePlacement
{
    u16 unk00;
    u16 side;
    u16 prioritySide;
};

/* Palette addresses of a side of the combat screen: normal palette, then whitened palette. */
struct BattleUnitPaletteAddresses
{
    s32 normal;
    s32 whitened;
};

extern struct BattleUnitPaletteAddresses gBattleUnitPaletteAddresses[];
extern struct BattleSpritePlacement gLastFigureSpritePlacement;
extern u16 gWhitenedPaletteBuffer[];

/* Bit of the combat flags that marks a staged battle. */
#define BATTLE_FLAG_STAGED 0x01

/* Figures of one side in the combat animation are numbered 0 to 4. */
#define LAST_BATTLE_FIGURE 4

/* One palette is 16 words; the whitening converts 64 colors of the buffer. */
#define PALETTE_WORD_COUNT   0x10
#define WHITENED_COLOR_COUNT 64

/* Sprite video memory: each side of the combat screen gets 0x2000 bytes of tiles. */
#define OBJ_VRAM_BASE      0x06010000
#define OBJ_TILE_SET_SIZE  0x2000
#define OBJ_TILE_SET_SHIFT 13

/* Combat properties of the unit shown on one side of the combat screen. */
#define BATTLE_SIDE_UNIT_INFO(side) (&gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]])

/*
 * If side is the attacker, gives its figure a constant horizontal speed for a number of frames;
 * speed and duration become zero when the combat flags mark a staged battle and bit 6 is clear.
 */
void StartAttackerFigureAdvance(u16 side, u16 figure, s32 requestedSpeed, s32 requestedFrames)
{
    struct BattleFigureMotion motion;
    u16 speed;
    u16 frameCount;

    speed = requestedSpeed;
    frameCount = requestedFrames;
    if (side == gBattleAttackerSide)
    {
        if ((BATTLE_STATE_FLAGS & BATTLE_FLAG_STAGED) && !(BATTLE_STATE_FLAGS & 0x40))
        {
            speed = 0;
            frameCount = 0;
        }
        motion.side = side;
        motion.figure = figure;
        motion.speedX = speed;
        motion.accelerationX = 0;
        motion.speedY = 0;
        motion.accelerationY = 0;
        motion.frameCount = frameCount;
        ((s32 (*)())SetBattleFigureMotion)(); /* called without arguments to match */
    }
}

/*
 * Copies the combat palette of a unit type for one army to dest, and a whitened version of it to
 * whitenedDest.
 */
void LoadBattleUnitPalettes(u16 army, u16 unitType, s32 dest, s32 whitenedDest)
{
    CpuFastSet(gBattleUnitPalettes[unitType][army], dest, PALETTE_WORD_COUNT);
    LoadWhitenedPalette(gBattleUnitPalettes[unitType][army], whitenedDest);
}

/*
 * Blends the colors at source halfway to white, then copies the first palette of the result to
 * destination; used for the flash of units that are hit.
 */
void LoadWhitenedPalette(u16 *source, void *destination)
{
    int i;
    int red;
    int green;
    int blue;

    for (i = 0; i < WHITENED_COLOR_COUNT; i++)
    {
        red = (((((vu16 *)source)[i] & COLOR_RED_MASK) + COLOR_RED_MASK) >> 1) & COLOR_RED_MASK;
        green = (((((vu16 *)source)[i] & COLOR_GREEN_MASK) + COLOR_GREEN_MASK) >> 1) & COLOR_GREEN_MASK;
        blue = (((((vu16 *)source)[i] & COLOR_BLUE_MASK) + COLOR_BLUE_MASK) >> 1) & COLOR_BLUE_MASK;
        gWhitenedPaletteBuffer[i] = red + green + blue;
    }
    CpuFastSet(gWhitenedPaletteBuffer, destination, PALETTE_WORD_COUNT);
}

/*
 * Advances the hit flash of a figure of one side and sets the normal or whitened palette on its
 * sprite task; returns the flash step (0 when not flashing).
 */
u16 UpdateBattleFigureHitFlash(u16 side, u16 figure, s16 task)
{
    struct BattleSpriteAttributes attributes;
    u16 flashStep;
    u16 palette;

    ReadSpriteTaskAttributes(task, (s32 *)&attributes);
    gBattleImpacts[side].flashStep[figure] += gBattleImpacts[side].isStruck[figure];
    if (gBattleImpacts[side].flashStep[figure] == HIT_FLASH_STEP_COUNT)
    {
        (*(s16 *)&gBattleImpacts[side].flashCount[figure])--;
        if ((*(s16 *)&gBattleImpacts[side].flashCount[figure]) <= 0)
        {
            gBattleImpacts[side].isStruck[figure] = 0;
        }
        if (gBattleAttackKinds[side ^ 1] == 0)
        {
            gBattleImpacts[side].isStruck[figure] = 0;
        }
        gBattleImpacts[side].flashStep[figure] = 0;
    }
    flashStep = gBattleImpacts[side].isStruck[figure] + gBattleImpacts[side].flashStep[figure];
    palette = gBattleHitFlashPalettes[side][flashStep];
    attributes.palette = palette;
    SetSpriteTaskAttributes(task, attributes.word0, ((s32 *)&attributes)[1]);
    return flashStep;
}

/* Exact copy of UpdateBattleFigureHitFlash, used by the updates of large units. */
s32 UpdateLargeUnitHitFlash(u16 side, u16 figure, s16 task)
{
    struct BattleSpriteAttributes attributes;
    u16 flashStep;
    u16 palette;

    ReadSpriteTaskAttributes(task, (s32 *)&attributes);
    gBattleImpacts[side].flashStep[figure] += gBattleImpacts[side].isStruck[figure];
    if (gBattleImpacts[side].flashStep[figure] == HIT_FLASH_STEP_COUNT)
    {
        (*(s16 *)&gBattleImpacts[side].flashCount[figure])--;
        if ((*(s16 *)&gBattleImpacts[side].flashCount[figure]) <= 0)
        {
            gBattleImpacts[side].isStruck[figure] = 0;
        }
        if (gBattleAttackKinds[side ^ 1] == 0)
        {
            gBattleImpacts[side].isStruck[figure] = 0;
        }
        gBattleImpacts[side].flashStep[figure] = 0;
    }
    flashStep = gBattleImpacts[side].isStruck[figure] + gBattleImpacts[side].flashStep[figure];
    palette = gBattleHitFlashPalettes[side][flashStep];
    attributes.palette = palette;
    SetSpriteTaskAttributes(task, attributes.word0, ((s32 *)&attributes)[1]);
    return flashStep;
}

/*
 * Sets the flip, palette, first tile and priority of the current task's sprite for a combat
 * figure.
 */
void SetBattleFigureSpriteAttributes(u16 side, u16 tileBlock, s16 task)
{
    struct BattleOamData oam;
    u16 palette;
    u16 priority;

    ReadSpriteTaskAttributes(task, (struct BattleSpriteWords *)&oam);
    oam.hFlip = side ^ 1;
    palette = gBattleSpritePalettes[side][0];
    oam.paletteNum = palette;
    oam.tileNum =
        (side << 8) + tileBlock * gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].tilesPerFigure;
    gLastFigureSpritePlacement.side = side;
    gLastFigureSpritePlacement.prioritySide = (gBattleAttackerSide + side) & 1;
    priority = gBattleSpritePriorities[(gBattleAttackerSide + side) & 1];
    oam.priority = priority;
    /* SetSpriteTaskAttributes takes the whole attributes block by value. */
    ((void (*)(s16, struct BattleSpriteWords))SetSpriteTaskAttributes)(gCurrentTask,
                                                                       *(struct BattleSpriteWords *)&oam);
}

/*
 * Empty function placed in the tile loading slot of the combat sprite table for units that need
 * no frame tiles loaded.
 */
void SkipBattleFigureTileLoad(void)
{
}

/*
 * Copies the unpacked unit tiles of one side to its half of sprite video memory, only for units
 * whose figures have no tiles of their own.
 */
void CopyBattleUnitTilesToVram(u16 side)
{
    u16 tileOffset;

    tileOffset = gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].tilesPerFigure;
    if (tileOffset == 0)
    {
        tileOffset = (side & 7) << OBJ_TILE_SET_SHIFT;
        CopyMemory(gBattleUnitAnimations[side].tiles[0], tileOffset + OBJ_VRAM_BASE, OBJ_TILE_SET_SIZE);
    }
}

/* Calls CreateBattleAttackerExtraSprite for the left and then the right side; no caller is known. */
void CreateAttackerExtraSpriteOnBothSides(void)
{
    CreateBattleAttackerExtraSprite(0);
    CreateBattleAttackerExtraSprite(1);
}

/*
 * Loads the palettes and graphics of the unit on one side and creates its sprites: one per living
 * figure for normal units, or a special setup per unit type for large ones.
 */
void CreateBattleUnitSprites(u16 side)
{
    u16 figure;

    LoadBattleUnitPalettes(gBattlePanelColors[side], gBattleSides[side][SIDE_UNIT_TYPE],
                           gBattleUnitPaletteAddresses[side].normal,
                           gBattleUnitPaletteAddresses[side].whitened);
    CreateBattleAttackerExtraSprite(side);

    if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].formationKind == 0)
    {
        figure = 0;
        do
        {
            if (gBattleFigures[side].figures[figure].hpBefore != 0)
            {
                CreateBattleFigureSprite(side, figure);
            }
            figure++;
        } while (figure <= LAST_BATTLE_FIGURE);
        CopyBattleUnitTilesToVram(side);
    }

    if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].formationKind == 1)
    {
        if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].graphicsIndex == BATTLE_GRAPHICS_APC)
        {
            SetUpBattleApc(side);
        }
        if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].graphicsIndex == BATTLE_GRAPHICS_LARGE_UNIT)
        {
            SetUpLargeBattleUnit(side);
        }
        if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].graphicsIndex == BATTLE_GRAPHICS_FIGHTER)
        {
            SetUpBattleFighter(side);
        }
        if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].graphicsIndex == BATTLE_GRAPHICS_CO_STYLE)
        {
            CreateLargeUnitWithCoStyleSprite(side);
        }
        if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].graphicsIndex == BATTLE_GRAPHICS_CRUISER)
        {
            SetUpBattleCruiser(side);
        }
        if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].graphicsIndex == BATTLE_GRAPHICS_LANDER)
        {
            SetUpBattleLander(side);
        }
        if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].graphicsIndex == BATTLE_GRAPHICS_SUBMARINE)
        {
            SetUpBattleSubmarine(side);
        }
        if (gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].graphicsIndex == BATTLE_GRAPHICS_BOMBER)
        {
            SetUpBattleBomber(side);
        }
        CopyBattleUnitTilesToVram(side);
    }
}

/*
 * Creates the animated sprite task of one figure of a side, using the script for its unit type
 * and weapon, and stores the task number in the figure.
 */
void CreateBattleFigureSprite(u16 side, u16 figure)
{
    u16 weapon;
    u16 unitType;
    s32 priority;
    void *spriteData;

    gBattleSpriteSide = side;
    gBattleSpriteFigure = figure;
    weapon = gBattleSides[side][SIDE_WEAPON];
    unitType = gBattleSides[side][SIDE_UNIT_TYPE];
    priority = gBattleFigureDrawOrder[side][figure] * 7 + 4;
    spriteData = gBattleUnitAnimations[side].frameTable;
    gBattleFigures[side].figures[figure].spriteTask = CreateSpriteTask(
        gBattleUnitSpriteScripts[gBattleUnitInfo[unitType].graphicsIndex][weapon][SPRITE_SCRIPT], 1,
        gBattleUnitAnimations[side].idleAnimation, spriteData, priority);
}
