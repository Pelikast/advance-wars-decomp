/* Battle screen HUD: status panels, HP gauges, terrain defense display, CO portraits and HP
 * numbers, and the tile blocks that draw them on the background tilemaps.
 */

#include "battle.h"
#include "lib.h"

#define GAUGE_TOP_TILE_OFFSET    0xDC
#define GAUGE_BOTTOM_TILE_OFFSET 0xE5
#define TILEMAP_WIDTH            32

/* Halfwords of struct BattleSide, for the sides that are only known at run time:
 * the compiler addresses the table form differently from a structure field. */
#define BATTLE_SIDE_WORDS(side) (gBattleSides[side])
#define SIDE_WORD_UNIT_TYPE     1
#define SIDE_WORD_CO            4
#define SIDE_WORD_HP            5
#define SIDE_WORD_FINAL_HP      6

#define ATTACK_KIND_NONE 2 /* this side does not attack in the battle */

enum
{
    PORTRAIT_EXPRESSION_NEUTRAL = 0,
    PORTRAIT_EXPRESSION_AHEAD = 1,
    PORTRAIT_EXPRESSION_BEHIND = 2,
    PORTRAIT_EXPRESSION_OPPONENT_DESTROYED = 3,
    PORTRAIT_EXPRESSION_OWN_SIDE_DESTROYED = 4
};

enum
{
    PORTRAIT_FACE_NORMAL = 0,
    PORTRAIT_FACE_ATTACKING = 1,
    PORTRAIT_FACE_HURT = 2
};

extern u8 gBattleLeftPanelTiles[];
extern u8 gBattleRightPanelTiles[];
extern u8 gBattleGaugeGraphics[];
extern u8 gBattleLeftDefenseTiles[];
extern u8 gBattleRightDefenseTiles[];
extern u16 gBattleDefensePalette[];
extern u16 *gBattlePanelPalettes[];
extern u16 gBattleDefenseTileOffsets[];
extern u16 gBattlePanelFirstTiles[];
extern u16 gBattlePanelMapPositions[];
extern u16 gBattlePanelPaletteNumbers[];
extern u16 gBattleGaugeTiles[];
extern u16 gBattleGaugeMapPositions[];
extern u16 gBattleDefenseMapPositions[];
extern u16 gBattleCoPortraitFirstTiles[];
extern u16 gBattleCoPortraitMapPositions[];
extern u16 gBattleCoPortraitPaletteNumbers[];
extern u16 gBattleCoPortraitFlips[];
extern u16 gCoPortraitFaceTileOffsets[];
extern const u16 *gCoPortraitAnimations[];
extern u16 gBattleHpNumberFirstTiles[];
extern u16 gBattleHpNumberMapPositions[];
extern u8 gBattleHpNumberTiles[];
extern u16 gBattleHpNumberPalette[];

/*
 * Loads and draws the whole information display of the combat screen: status panels, CO portraits
 * and HP numbers.
 */
void LoadBattleHud(void)
{
    LoadBattleStatusPanels();
    LoadBattleCoPortraits();
    LoadBattleHpNumbers();
}

/*
 * Loads the tiles and palettes of the panels of both sides and draws their HP gauges, frames and
 * terrain defense.
 */
void LoadBattleStatusPanels(void)
{
    u16 leftDefenseIndex;
    u16 rightDefenseIndex;
    u32 leftOffset;
    u32 rightOffset;

    CpuFastSet(gBattleLeftPanelTiles, (void *)0x06004000, 0xA0);
    CpuFastSet(gBattleRightPanelTiles, (void *)0x06004280, 0xA0);
    CpuFastSet(gBattleGaugeGraphics, (void *)0x06001B80, 0x90);
    CpuFastSet(gBattlePanelPalettes[gBattlePanelColors[0]], (void *)0x05000140, 8);
    CpuFastSet(gBattlePanelPalettes[gBattlePanelColors[1]], (void *)0x05000120, 8);
    DrawLeftBattleHpGauge(gBattleGaugeValues[0]);
    DrawRightBattleHpGauge(gBattleGaugeValues[1]);
    DrawBattlePanelFrame(0, gBattlePanelFirstTiles[0]);
    DrawBattlePanelFrame(1, gBattlePanelFirstTiles[1]);

    leftDefenseIndex = gBattleSides[0][SIDE_TERRAIN_DEFENSE] / 10;
    rightDefenseIndex = gBattleSides[1][SIDE_TERRAIN_DEFENSE] / 10;
    leftOffset = gBattleDefenseTileOffsets[leftDefenseIndex] << 21;
    rightOffset = gBattleDefenseTileOffsets[rightDefenseIndex] << 21;

    CpuFastSet(gBattleLeftDefenseTiles + (leftOffset >> 16), (void *)0x06004600, 0x40);
    CpuFastSet(gBattleRightDefenseTiles + (rightOffset >> 16), (void *)0x06004800, 0x80);

    CpuFastSet(gBattleDefensePalette, (void *)0x05000160, 8);
    DrawBattleTerrainDefense(0, 0x30);
    DrawBattleTerrainDefense(1, 0x40);
}

/* Draws the eight-cell HP gauge of the left side for an HP value from 0 to 100. */
void DrawLeftBattleHpGauge(u16 hp)
{
    u32 rowOffset;
    u16 position;
    u16 palette;
    u16 index;
    u16 dirty;
    u16 firstTile;

    rowOffset = (u16)((hp >> 1) << 4);
    position = gBattleGaugeMapPositions[gBattleUnitInfo[gBattleSides[0][SIDE_UNIT_TYPE]].movementClass * 2];
    palette = gBattlePanelPaletteNumbers[0];

    firstTile = gBattleGaugeTiles[rowOffset] + GAUGE_TOP_TILE_OFFSET;
    dirty = 1;
    SetBg0Tile(firstTile, position, palette, 1);
    SetBg0Tile(gBattleGaugeTiles[rowOffset] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 1);

    index = rowOffset + 1;
    position++;
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_TOP_TILE_OFFSET, position, palette, 0);
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 0);

    index++;
    position++;
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_TOP_TILE_OFFSET, position, palette, 0);
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 0);

    index++;
    position++;
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_TOP_TILE_OFFSET, position, palette, 0);
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 0);

    index++;
    position++;
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_TOP_TILE_OFFSET, position, palette, 0);
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 0);

    index++;
    position++;
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_TOP_TILE_OFFSET, position, palette, 0);
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 0);

    index++;
    position++;
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_TOP_TILE_OFFSET, position, palette, 0);
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 0);

    index++;
    position++;
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_TOP_TILE_OFFSET, position, palette, 0);
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 0);

    gBattleHudTilemapDirty = dirty;
}

/* Draws the mirrored eight-cell HP gauge of the right side for an HP value from 0 to 100. */
void DrawRightBattleHpGauge(u16 hp)
{
    u16 position;
    u16 index;
    u16 palette;
    u16 dirty;

    index = ((hp >> 1) << 4) + 8;
    position =
        gBattleGaugeMapPositions[gBattleUnitInfo[gBattleSides[1][SIDE_UNIT_TYPE]].movementClass * 2 + 1];
    palette = gBattlePanelPaletteNumbers[1];
    dirty = 1;

    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_TOP_TILE_OFFSET, position, palette, 1);
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 1);

    index++;
    position++;
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_TOP_TILE_OFFSET, position, palette, 1);
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 1);

    index++;
    position++;
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_TOP_TILE_OFFSET, position, palette, 1);
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 1);

    index++;
    position++;
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_TOP_TILE_OFFSET, position, palette, 1);
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 1);

    index++;
    position++;
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_TOP_TILE_OFFSET, position, palette, 1);
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 1);

    index++;
    position++;
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_TOP_TILE_OFFSET, position, palette, 1);
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 1);

    index++;
    position++;
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_TOP_TILE_OFFSET, position, palette, 1);
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 1);

    index++;
    position++;
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_TOP_TILE_OFFSET, position, palette, 0);
    SetBg0Tile(gBattleGaugeTiles[index] + GAUGE_BOTTOM_TILE_OFFSET, position + TILEMAP_WIDTH, palette, 0);

    gBattleHudTilemapDirty = dirty;
}

/*
 * Draws the panel frame of one side in the background 1 tilemap, using consecutive tiles from
 * firstTile.
 */
void DrawBattlePanelFrame(u16 side, u16 firstTile)
{
    struct TileBlock block;

    block.firstTile = firstTile;
    block.width = 8;
    block.height = 3;
    block.mapPosition =
        gBattlePanelMapPositions[gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].movementClass * 2
                                 + side];
    block.paletteNumber = gBattlePanelPaletteNumbers[side];
    block.isFlipped = 0;
    DrawBg1TileBlock(&block);

    block.firstTile = firstTile + 0x10;
    block.width = 4;
    block.height = 1;
    block.mapPosition =
        gBattlePanelMapPositions[gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].movementClass * 2 + side]
        + 0x44;
    block.paletteNumber = gBattlePanelPaletteNumbers[side];
    block.isFlipped = 0;
    DrawBg1TileBlock(&block);

    gBattleHudTilemapDirty = 1;
}

/*
 * Draws the 4 by 2 tile picture of the defense value of one side, using consecutive tiles from
 * firstTile.
 */
void DrawBattleTerrainDefense(u16 side, s16 firstTile)
{
    struct TileBlock block;

    block.firstTile = firstTile;
    block.width = 4;
    block.height = 2;
    block.mapPosition =
        gBattleDefenseMapPositions[gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].movementClass * 2
                                   + side];
    block.paletteNumber = 0xB;
    block.isFlipped = 0;
    DrawBg1TileBlock(&block);
    gBattleHudTilemapDirty = 1;
}

/*
 * Loads the portraits and palettes of both COs, chooses their first expressions from the HP of the
 * two sides and draws them.
 */
void LoadBattleCoPortraits(void)
{
    u16 leftCo;
    u16 rightCo;
    s16 hpDiff;

    leftCo = gBattleSides[0][SIDE_CO];
    rightCo = gBattleSides[1][SIDE_CO];

    LZ77UnCompVram(gBattleCoPortraitGraphics[leftCo].tiles, (void *)0x06004A00);
    LZ77UnCompVram(gBattleCoPortraitGraphics[rightCo].tiles, (void *)0x06006440);
    CpuFastSet(gBattleCoPortraitGraphics[leftCo].palette, (void *)0x050000E0, 8);
    CpuFastSet(gBattleCoPortraitGraphics[rightCo].palette, (void *)0x05000100, 8);

    hpDiff = gBattleSides[0][SIDE_HP] - gBattleSides[1][SIDE_HP];
    if (hpDiff > 3)
    {
        gBattleCoPortraits[0].expression = PORTRAIT_EXPRESSION_AHEAD;
        gBattleCoPortraits[1].expression = PORTRAIT_EXPRESSION_BEHIND;
    }
    if (hpDiff <= -4)
    {
        gBattleCoPortraits[0].expression = PORTRAIT_EXPRESSION_BEHIND;
        gBattleCoPortraits[1].expression = PORTRAIT_EXPRESSION_AHEAD;
    }

    if (BATTLE_SIDE_WORDS(gBattleAttackerSide ^ 1)[SIDE_WORD_FINAL_HP] == 0
        || gBattleAttackKinds[gBattleAttackerSide] == ATTACK_KIND_NONE
        || gBattleAttackKinds[gBattleAttackerSide ^ 1] == ATTACK_KIND_NONE)
    {
        if (gBattleAttackerSide != 0)
        {
            DrawBattleCoPortrait(0, leftCo, PORTRAIT_FACE_HURT);
            DrawBattleCoPortrait(1, rightCo, PORTRAIT_FACE_ATTACKING);
            gBattleCoPortraits[0].expression = PORTRAIT_EXPRESSION_BEHIND;
            gBattleCoPortraits[1].expression = PORTRAIT_EXPRESSION_AHEAD;
        }
        else
        {
            DrawBattleCoPortrait(0, leftCo, PORTRAIT_FACE_ATTACKING);
            DrawBattleCoPortrait(1, rightCo, PORTRAIT_FACE_HURT);
            gBattleCoPortraits[0].expression = PORTRAIT_EXPRESSION_AHEAD;
            gBattleCoPortraits[1].expression = PORTRAIT_EXPRESSION_BEHIND;
        }
    }
    else
    {
        DrawBattleCoPortrait(0, leftCo, PORTRAIT_FACE_NORMAL);
        DrawBattleCoPortrait(1, rightCo, PORTRAIT_FACE_NORMAL);
    }

    gBattleCoPortraits[0].isExpressionChosen = 1;
    gBattleCoPortraits[1].isExpressionChosen = 1;
}

/*
 * Draws the 5 by 5 tile CO portrait of one side with the face picture of the given index; the CO
 * number is not used.
 */
void DrawBattleCoPortrait(u16 side, s32 co, u16 face)
{
    struct TileBlock block;

    block.firstTile = gBattleCoPortraitFirstTiles[side] + gCoPortraitFaceTileOffsets[face];
    block.width = 5;
    block.height = 5;
    block.mapPosition =
        gBattleCoPortraitMapPositions[gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].movementClass * 2
                                      + side];
    block.paletteNumber = gBattleCoPortraitPaletteNumbers[side];
    block.isFlipped = gBattleCoPortraitFlips[side];
    DrawBg1TileBlock(&block);
    gBattleHudTilemapDirty = 1;
}

/*
 * Writes a rectangle of consecutive tiles to the background 1 tilemap buffer; the block holds
 * first tile, width, height, position, palette and horizontal flip.
 */
void DrawBg1TileBlock(struct TileBlock *block)
{
    s32 row;
    s32 column;
    u16 tile;

    tile = block->firstTile;
    if (block->isFlipped != 0)
    {
        for (row = 0; row < block->height; row++)
        {
            for (column = block->width; column > 0; column--)
            {
                SetBg1Tile(tile, block->mapPosition + column + (row << 5), block->paletteNumber, 1);
                tile++;
            }
        }
    }
    else
    {
        for (row = 0; row < block->height; row++)
        {
            for (column = 0; column < block->width; column++)
            {
                SetBg1Tile(tile, block->mapPosition + column + (row << 5), block->paletteNumber, 0);
                tile++;
            }
        }
    }
}

/*
 * Writes one entry of the background 1 tilemap buffer from tile, position, palette and horizontal
 * flip.
 */
void SetBg1Tile(u16 tile, u16 position, u16 palette, u16 isFlipped)
{
    gBg1TilemapStaging[position] = tile + (palette << 12) | (isFlipped << 10);
}

/*
 * Chooses the expression of both COs from the HP difference or a destroyed side, once a side has
 * finished its changes, and animates both portraits.
 */
void UpdateBattleCoPortraits(void)
{
    u16 old0;
    u16 old1;
    s16 diff;

    if (gBattleCoPortraits[0].isHpUnchanged + gBattleCoPortraits[0].isExpressionChosen == 0
        || gBattleCoPortraits[1].isHpUnchanged + gBattleCoPortraits[1].isExpressionChosen == 0)
    {
        gBattleCoPortraits[0].isExpressionChosen = 1;
        gBattleCoPortraits[1].isExpressionChosen = 1;
        old0 = gBattleCoPortraits[0].expression;
        old1 = gBattleCoPortraits[1].expression;
        diff = gBattleSides[0][SIDE_HP] - gBattleSides[1][SIDE_HP];
        if (diff > 3)
        {
            gBattleCoPortraits[0].expression = PORTRAIT_EXPRESSION_AHEAD;
            gBattleCoPortraits[1].expression = PORTRAIT_EXPRESSION_BEHIND;
        }
        if (diff <= -4)
        {
            gBattleCoPortraits[0].expression = PORTRAIT_EXPRESSION_BEHIND;
            gBattleCoPortraits[1].expression = PORTRAIT_EXPRESSION_AHEAD;
        }
        if (gBattleSides[0][SIDE_HP] == 0)
        {
            gBattleCoPortraits[0].expression = PORTRAIT_EXPRESSION_OWN_SIDE_DESTROYED;
            gBattleCoPortraits[1].expression = PORTRAIT_EXPRESSION_OPPONENT_DESTROYED;
        }
        if (gBattleSides[1][SIDE_HP] == 0)
        {
            gBattleCoPortraits[0].expression = PORTRAIT_EXPRESSION_OPPONENT_DESTROYED;
            gBattleCoPortraits[1].expression = PORTRAIT_EXPRESSION_OWN_SIDE_DESTROYED;
        }
        if (gBattleCoPortraits[0].expression != old0)
            gBattleCoPortraits[0].frame = 0;
        if (gBattleCoPortraits[1].expression != old1)
            gBattleCoPortraits[1].frame = 0;
    }
    AnimateBattleCoPortrait(0, gBattleCoPortraits[0].expression);
    AnimateBattleCoPortrait(1, gBattleCoPortraits[1].expression);
}

/*
 * Advances the portrait animation of one side for the given expression, looping at the end of the
 * sequence, and draws the face.
 */
void AnimateBattleCoPortrait(u16 side, u16 expression)
{
    const u16 *animation;
    u16 co;
    u16 face;

    gBattleCoPortraits[side].frame++;
    co = gBattleSides[side][SIDE_CO];
    animation = gCoPortraitAnimations[co * 5 + expression];
    face = animation[gBattleCoPortraits[side].frame];
    if (face == 0xFF)
    {
        gBattleCoPortraits[side].frame = 0;
        face = animation[0];
    }
    DrawBattleCoPortrait(side, co, face);
}

/* Redraws the HP numbers of both sides when needed. */
void UpdateBattleHpNumbers(void)
{
    UpdateBattleHpNumber(0);
    UpdateBattleHpNumber(1);
}

/*
 * Redraws the HP number of a side when it is marked dirty and marks the side as finished when its
 * HP has reached the final HP.
 */
void UpdateBattleHpNumber(s16 sideNumber)
{
    u16 *dirtyTable;
    u16 side;
    u16 *dirty;

    side = sideNumber;
    dirtyTable = gBattleHpNumberDirty;
    dirty = dirtyTable + side;
    if (*dirty == 1)
    {
        if (gBattleSides[side][SIDE_HP] == gBattleSides[side][SIDE_FINAL_HP])
            gBattleCoPortraits[side].isExpressionChosen = 0;
        DrawBattleHpNumber(gBattleSides[side][SIDE_HP], side);
        *dirty = 0;
    }
}

/* Loads the tiles and palette of the large HP numbers and draws the HP of both sides. */
void LoadBattleHpNumbers(void)
{
    CpuFastSet(gBattleHpNumberTiles, (void *)0x06000000, 0x580);
    CpuFastSet(gBattleHpNumberPalette, (void *)0x05000000, 8);
    DrawBattleHpNumber(gBattleSides[0][SIDE_HP], 0);
    DrawBattleHpNumber(gBattleSides[1][SIDE_HP], 1);
}

/*
 * Draws the HP value as a 4 by 4 tile number for one side. The HP is shown divided by ten on
 * screen, 0 to 10.
 */
void DrawBattleHpNumber(u16 hp, u16 side)
{
    struct TileBlock block;

    block.firstTile = gBattleHpNumberFirstTiles[hp];
    block.width = 4;
    block.height = 4;
    block.mapPosition =
        gBattleHpNumberMapPositions[gBattleUnitInfo[gBattleSides[side][SIDE_UNIT_TYPE]].movementClass * 2
                                    + side];
    block.paletteNumber = 0;
    block.isFlipped = 0;
    DrawBg0TileBlock(&block);
    gBattleHudTilemapDirty = 1;
}

/*
 * Writes a rectangle of consecutive tiles to the background 0 tilemap buffer; the block holds
 * first tile, width, height, position and palette.
 */
void DrawBg0TileBlock(struct TileBlock *block)
{
    u16 tile;
    s32 row;
    s32 column;

    tile = block->firstTile;
    for (row = 0; row < block->height; row++)
    {
        for (column = 0; column < block->width; column++)
        {
            SetBg0Tile(tile, block->mapPosition + column + (row << 5), block->paletteNumber, 0);
            tile++;
        }
    }
}

/*
 * Writes one entry of the background 0 tilemap buffer from tile, position, palette and horizontal
 * flip.
 */
void SetBg0Tile(u16 tile, u16 position, u16 palette, u16 isFlipped)
{
    gBg0TilemapStaging[position] = tile + (palette << 12) | (isFlipped << 10);
}
