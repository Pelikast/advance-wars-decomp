/*
 * Status screen: header, army property/income/funds table, unit status list of the player
 * in turn, and the tab cursor shared by the status and CO screens.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "link.h"
#include "ai.h"
#include "sound.h"

extern u8 gSprite40x16;
extern u8 gSprite64x8;
extern u8 gSprite88x8;
extern u8 gStatusFundsLabelGraphics[];
extern u8 gStatusIncomeLabelGraphics[];
extern u8 gStatusPropertyLabelGraphics[];
extern u8 gStatusScreenHeaderTilemap[];
extern u8 gStatusScreenTilemap[];
extern const u8 gStatusTabCursorScript[];
extern u8 gStatusTabCursorSprite;
extern s16 gStatusTabCursorX[];
extern u8 gStatusTabLabelTiles[];
extern u8 gTextDashes[];
extern u8 gTextLost[];
extern u8 gTextNeutralBases[];
extern u8 gTextQuestionMark[];
extern u8 gTextRemaining[];
extern s32 gUnitStatusBarJunctionSprites[];
extern s32 gUnitStatusBarLostEndSprites[];
extern u8 gUnitStatusBarsLabelGraphics[];
extern u8 gUnitStatusLostLabelGraphics[];
extern u8 gUnitStatusLostLegendSprite;
extern u8 gUnitStatusOrder[];
extern u8 gUnitStatusRemainingLegendSprite;
extern u8 gUnitStatusScreenTilemap[];
extern u8 gUnitStatusTabLabelTiles[];
extern u8 gUnitStatusTotalLabelGraphics[];

#define BG_TILEMAP_WIDTH        32
#define SCREEN_TILE_WIDTH       (SCREEN_WIDTH / 8)
#define PALETTE_SIZE            0x20
#define TEXT_TILEMAP_ATTR       0x8000
#define STATUS_WINDOW_TILE_BASE 0x330
#define STATUS_WINDOW_ATTR      (TEXT_TILEMAP_ATTR | STATUS_WINDOW_TILE_BASE)
#define TILE_BLANK_BG0          0x174
#define TILE_BLANK_BG2          0x33F
#define PLAYER_SLOT_COUNT       5
#define VISIBLE_UNIT_ROWS       4
#define UNIT_TYPE_COUNT         25
#define INITIAL_PREVIOUS_COUNT  1000
#define UNIT_NAME_X             4
#define UNIT_TOTAL_X            0x17
#define UNIT_LOST_X             0x1C
#define UNIT_LIST_START_ROW     0xB
#define UNIT_LIST_ROW_SPACING   2

#define UNIT_LIST_MAX_TYPES       0x19  /* one past the last unit type */
#define UNIT_TYPE_SLOTS           0x40  /* range of the standard unit order */
#define SURVIVAL_FULL             0x100 /* 100% of the units of a type alive */
#define SURVIVAL_INITIAL          0x3E8 /* initial previous share, above any */
#define BAR_FULL                  0x100 /* bar of a type alone filling the row */
#define BAR_ROW_HEIGHT            0x10
#define BAR_SCALE_DIVISOR         32
#define BAR_TILE_SPRITE_WIDTH     8
#define BAR_FIRST_ROW_X           0x4C
#define BAR_START_X               0x54
#define BAR_FIRST_ROW_Y           0x5D
#define BAR_SPRITE_PAL            0x319C
#define UNIT_LIST_ARROW_UP_X      0x10
#define UNIT_LIST_ARROW_UP_Y      0x57
#define UNIT_LIST_ARROW_DOWN_Y    0x98
#define CURSOR_RAMP_MID           0x1C /* middle of the 0x38 step color ramp */
#define CURSOR_RAMP_LENGTH        0x38
#define CURSOR_HOLD_FRAMES        0x10
#define STATUS_TAB_PALETTE_INDEX  67
#define TAB_CURSOR_PALETTE_DEST   0x3DE
#define TAB_CURSOR_TILES_DEST     0x060129A0
#define TAB_CURSOR_TILES_SIZE     0x60
#define TAB_LABEL_TILES_DEST      0x06013700
#define UNIT_TAB_LABEL_TILES_DEST 0x06013800

#define UNIT_LIST_WIDTH 0x1C

/*
 * Draws the 11 by 4 tile header window in the top left corner of background 2 for the status
 * screens.
 */
void DrawStatusScreenHeader(void)
{
    DrawTilemapRect(gBg2TilemapBuffer, (u16 *)gStatusScreenHeaderTilemap, 0, 0, STATUS_WINDOW_ATTR);
}

/*
 * Draws the sprites of the status screen: one army emblem per player, the title and the column
 * labels.
 */
void DrawStatusScreenSprites(void)
{
    u16 player;

    for (player = 1; player <= GetCurrentMapPlayerCount(); player++)
    {
        DrawSprite(8, player * 16 + 0x30, &gSprite16x16,
                   (u16)((player - 1)
                             * (gSpriteGraphicsInfo[0].data.picture.width
                                * gSpriteGraphicsInfo[0].data.picture.height)
                         + 0x4160));
    }
    DrawSprite(8, 0x20, &gSprite64x8, 0x3155);
    DrawSprite(0xB0, 0x18, &gSprite32x16, 0x6170);
    DrawSprite(0x64, 0x2A, &gSprite32x16, 0x6178);
    DrawSprite(0x8C, 0x2A, &gSprite40x16, 0x6180);
    DrawSprite(0xBE, 0x2A, &gSprite40x16, 0x618A);
}

/*
 * Sets up the status screen: map name, day, and for each army its property count, income and
 * funds, hidden by fog for other teams; also computes each army's percentage of the map's
 * properties.
 */
void InitStatusScreen(void)
{
    u16 *tilemap;
    u16 tileIndex;
    u8 emblemPlayer;
    s16 i;
    s16 j;
    u16 player;
    u16 textRow;
    s32 dayX;

    tilemap = (u16 *)gStatusScreenTilemap;
    DrawTilemapRect(gBg2TilemapBuffer, tilemap, 0, 0, STATUS_WINDOW_ATTR);
    tileIndex = 0x151;
    tileIndex += LoadSpritePicture(tileIndex, 0x38);
    LoadSpritePicture(tileIndex, 0x3C);
    tileIndex = 0x160;
    for (emblemPlayer = 1; emblemPlayer <= GetCurrentMapPlayerCount(); emblemPlayer++)
        tileIndex += LoadSpritePicture(tileIndex, gPlayers[emblemPlayer].army - 1);
    tileIndex = 0x170;
    LoadSpritePicture(tileIndex, 0x32);
    Decompress(gStatusPropertyLabelGraphics, 0x06012F00);
    Decompress(gStatusIncomeLabelGraphics, 0x06013000);
    Decompress(gStatusFundsLabelGraphics, 0x06013140);
    LoadPalette(&gSpritePalettes + (gSpriteGraphicsInfo[0].data.picture.palette << 5), 0x280, PALETTE_SIZE);
    LoadPalette(&gSpritePalettes + (gSpriteGraphicsInfo[25].data.picture.palette << 5), 0x2A0, PALETTE_SIZE);
    LoadPalette(&gSpritePalettes + (gSpriteGraphicsInfo[9].data.picture.palette << 5), 0x2C0, PALETTE_SIZE);
    ResetStringCache(0);
    switch (GetCurrentMapPlayerCount())
    {
    case 2:
        for (j = 0; j < 2; j++)
            for (i = 0; i < gStatusScreenTilemap[0]; i++)
                gBg2TilemapBuffer[i + (j + 0xE) * BG_TILEMAP_WIDTH] =
                    (tilemap[(j + 0x12) * gStatusScreenTilemap[0] + i + 1] + STATUS_WINDOW_TILE_BASE)
                    | TEXT_TILEMAP_ATTR;
        FillTilemapRect(gBg2TilemapBuffer, 0, 0x10, SCREEN_TILE_WIDTH, 4, TILE_BLANK_BG2);
        break;
    case 3:
        for (j = 0; j < 2; j++)
            for (i = 0; i < gStatusScreenTilemap[0]; i++)
                gBg2TilemapBuffer[i + (j + 0x10) * BG_TILEMAP_WIDTH] =
                    (tilemap[(j + 0x12) * gStatusScreenTilemap[0] + i + 1] + STATUS_WINDOW_TILE_BASE)
                    | TEXT_TILEMAP_ATTR;
        FillTilemapRect(gBg2TilemapBuffer, 0, 0x12, SCREEN_TILE_WIDTH, 2, TILE_BLANK_BG2);
        break;
    }
    LoadPalette(&gMapIconPalette, 0x260, PALETTE_SIZE);
    CopyMemory(&gUnitStatusBarTiles1, 0x06013380, 0x180);
    CopyMemory(&gUnitStatusBarTiles2, 0x06013500, 0xE0);
    CopyMemory(&gUnitStatusBarTiles3, 0x060135E0, 0x120);
    for (i = 0; i < PLAYER_SLOT_COUNT; i++)
        gScreenWork->propertyCounts[i] = 0;
    for (i = 0; i < gMap->width; i++)
    {
        for (j = 0; j < gMap->height; j++)
        {
            switch (TERRAIN_TYPE(gMap->terrain[gMap->rowOffsets[j] + i]))
            {
            case TERRAIN_CITY:
            case TERRAIN_HQ:
            case TERRAIN_AIRPORT:
            case TERRAIN_PORT:
            case TERRAIN_BASE:
                gScreenWork->propertyCounts[gMap->terrain[gMap->rowOffsets[j] + i] >> 5]++;
                break;
            }
        }
    }
    gScreenWork->totalPropertyCount = 0;
    for (i = 0; i < PLAYER_SLOT_COUNT; i++)
        gScreenWork->totalPropertyCount += gScreenWork->propertyCounts[i];
    DrawTextImmediately(0x11, 1, gBg0TilemapBuffer, GetCurrentMapName(), TEXT_TILEMAP_ATTR, 0);
    dayX = 0x1B;
    if (gCurrentDay > 99)
        dayX = 0x1C;
    DrawNumber(dayX, 3, gBg0TilemapBuffer, gCurrentDay, TEXT_TILEMAP_ATTR, 0);
    textRow = 8;
    for (player = 1; player <= GetCurrentMapPlayerCount(); player++)
    {
        if (gPlayers[player].defeated != 0)
        {
            DrawTextImmediately(3, player * 2 + 6, gBg0TilemapBuffer, gTextLost, TEXT_TILEMAP_ATTR, 0);
            gScreenWork->propertyPercentages[player] = 0xFF;
            DrawTextImmediately(0xE, textRow, gBg0TilemapBuffer, gTextDashes, TEXT_TILEMAP_ATTR, 0);
            DrawTextImmediately(0x15, player * 2 + 6, gBg0TilemapBuffer, gTextDashes, TEXT_TILEMAP_ATTR, 0);
            DrawTextImmediately(0x1C, player * 2 + 6, gBg0TilemapBuffer, gTextDashes, TEXT_TILEMAP_ATTR, 0);
        }
        else if (gPlayers[player].controller == CONTROLLER_NONE)
        {
            DrawTextImmediately(3, player * 2 + 6, gBg0TilemapBuffer, gTextDashes, TEXT_TILEMAP_ATTR, 0);
            gScreenWork->propertyPercentages[player] = 0xFF;
            DrawTextImmediately(0xE, textRow, gBg0TilemapBuffer, gTextDashes, TEXT_TILEMAP_ATTR, 0);
            DrawTextImmediately(0x15, player * 2 + 6, gBg0TilemapBuffer, gTextDashes, TEXT_TILEMAP_ATTR, 0);
            DrawTextImmediately(0x1C, player * 2 + 6, gBg0TilemapBuffer, gTextDashes, TEXT_TILEMAP_ATTR, 0);
        }
        else
        {
            DrawTextImmediately(3, player * 2 + 6, gBg0TilemapBuffer, gArmyNames2[gPlayers[player].army],
                                TEXT_TILEMAP_ATTR, 0);
            gScreenWork->propertyPercentages[player] =
                gScreenWork->propertyCounts[player] * 100 / gScreenWork->totalPropertyCount;
            if (gGameState.fog == 0 || gPlayers[player].team == gPlayers[gActivePlayer].team)
            {
                DrawNumber(0xE, textRow, gBg0TilemapBuffer, gPlayers[player].propertyCount, TEXT_TILEMAP_ATTR,
                           0);
                DrawNumber(0x15, player * 2 + 6, gBg0TilemapBuffer, gPlayers[player].income,
                           TEXT_TILEMAP_ATTR, 0);
                DrawNumber(0x1C, player * 2 + 6, gBg0TilemapBuffer, gPlayers[player].funds, TEXT_TILEMAP_ATTR,
                           0);
            }
            else
            {
                if (gGameState.captureLimit | gGameState.dayLimit)
                {
                    DrawNumber(0xE, textRow, gBg0TilemapBuffer, gPlayers[player].propertyCount,
                               TEXT_TILEMAP_ATTR, 0);
                    DrawNumber(0x15, player * 2 + 6, gBg0TilemapBuffer, gPlayers[player].income,
                               TEXT_TILEMAP_ATTR, 0);
                }
                else
                {
                    DrawTextImmediately(0xE, textRow, gBg0TilemapBuffer, gTextQuestionMark, TEXT_TILEMAP_ATTR,
                                        0);
                    DrawTextImmediately(0x15, player * 2 + 6, gBg0TilemapBuffer, gTextQuestionMark,
                                        TEXT_TILEMAP_ATTR, 0);
                }
                DrawTextImmediately(0x1C, player * 2 + 6, gBg0TilemapBuffer, gTextQuestionMark,
                                    TEXT_TILEMAP_ATTR, 0);
            }
        }
        textRow += 2;
    }
    if (gGameState.fog == 0 || (gGameState.captureLimit | gGameState.dayLimit))
        DrawNumber(0xE, textRow, gBg0TilemapBuffer, gPlayers->propertyCount, TEXT_TILEMAP_ATTR, 0);
    else
        DrawTextImmediately(0xE, textRow, gBg0TilemapBuffer, gTextQuestionMark, TEXT_TILEMAP_ATTR, 0);
    DrawTextImmediately(3, GetCurrentMapPlayerCount() * 2 + 8, gBg0TilemapBuffer, gTextNeutralBases,
                        TEXT_TILEMAP_ATTR, 0);
    gScreenWork->propertyPercentages[0] =
        gScreenWork->propertyCounts[0] * 100 / gScreenWork->totalPropertyCount;
}

/*
 * Writes the four visible rows of the unit status list: unit icon, name, total number and number
 * lost, for the player in turn.
 */
void DrawUnitStatusRows(void)
{
    u16 i;
    u8 unitType;
    u32 rowY;
    s32 coord;

    for (i = 0; i < 4; i++)
    {
        unitType = gUnitStatusOrder[gScreenWork->firstVisibleUnitRow + i];
        if (gPlayers[gActivePlayer].unitCounts[unitType] != 0)
        {
            rowY = (i << 0x11) + 0xB0000;
            DrawUnitIcon(&gBg0TilemapBuffer, 1, rowY >> 0x10, unitType, gActiveArmyUnitBase, 0, 0);
            coord = (s32)rowY >> 0x10;
            DrawTextImmediately(4, coord, &gBg0TilemapBuffer, gUnitStats[unitType].name, 0x8000, 0);
            DrawNumber(0x17, coord, &gBg0TilemapBuffer, gPlayers[gActivePlayer].unitCounts[unitType], 0x8000,
                       0);
            DrawNumber(0x1C, coord, &gBg0TilemapBuffer, gPlayers[gActivePlayer].lostUnitCounts[unitType],
                       0x8000, 0);
        }
    }
}

/*
 * Sorts the unit types of the unit status list by decreasing total number for the player in turn,
 * then by standard unit order, counts the types present and draws the rows.
 */
void SortUnitStatusByCount(void)
{
    u16 max;
    u16 i;
    u16 j;
    u16 k;
    u16 orderIndex;
    u16 prev;
    u16 best;

    max = 0;
    gScreenWork->unitTypeCount = 0;
    for (i = 0; i < 0x19; i++)
    {
        if (gUnitTypeListOrder[i] > 0)
        {
            for (j = 1; j < 0x40; j++)
            {
                if (gUnitTypeListOrder[i] > max)
                    max = gUnitTypeListOrder[i];
            }
        }
    }
    orderIndex = 0;
    prev = 1000;
    do
    {
        best = 0;
        for (i = 0; i < 0x19; i++)
        {
            if (prev > gPlayers[gActivePlayer].unitCounts[i] && best < gPlayers[gActivePlayer].unitCounts[i])
                best = gPlayers[gActivePlayer].unitCounts[i];
        }
        prev = best;
        for (k = 1; k < max + 1; k++)
        {
            for (i = 0; i < 0x19; i++)
            {
                if (gUnitTypeListOrder[i] == k && best == gPlayers[gActivePlayer].unitCounts[i])
                {
                    gUnitStatusOrder[orderIndex] = i;
                    orderIndex++;
                    if (best != 0)
                        gScreenWork->unitTypeCount++;
                }
            }
        }
    } while (best != 0);
    DrawUnitStatusRows();
}

/*
 * Sorts the unit types of the unit status list by decreasing share of units not lost, then by
 * standard unit order, and draws the rows; no caller is known.
 */
void SortUnitStatusBySurvivalRate(void)
{
    u16 i, j, k, cnt, idx;
    s32 limit, lostPercent;
    u32 best, cand, share;

    cnt = 0;
    gScreenWork->unitTypeCount = 0;
    for (i = 0; i <= 0x18; i++)
    {
        if (gUnitTypeListOrder[i] > 0)
        {
            for (j = 1; j <= UNIT_TYPE_SLOTS - 1; j++)
            {
                if (gUnitTypeListOrder[i] > cnt)
                    cnt = (u16)gUnitTypeListOrder[i];
            }
        }
    }
    idx = 0;
    best = SURVIVAL_INITIAL;
    limit = cnt + 1;
    do
    {
        cand = 0;
        for (i = 0; i <= UNIT_LIST_MAX_TYPES - 1; i++)
        {
            if (gPlayers[gActivePlayer].unitCounts[i] != 0)
            {
                share = (u16)(SURVIVAL_FULL
                              - ((gPlayers[gActivePlayer].lostUnitCounts[i] << 8)
                                 / gPlayers[gActivePlayer].unitCounts[i]));
                if (best > share && cand < share)
                    cand = share;
            }
        }
        best = cand;
        for (k = 1; k < limit; k++)
        {
            for (i = 0; i <= UNIT_LIST_MAX_TYPES - 1; i++)
            {
                if (gUnitTypeListOrder[i] == k)
                {
                    if (gPlayers[gActivePlayer].unitCounts[i] != 0)
                    {
                        lostPercent = (gPlayers[gActivePlayer].lostUnitCounts[i] << 8)
                                      / gPlayers[gActivePlayer].unitCounts[i];
                        if (cand == SURVIVAL_FULL - lostPercent)
                        {
                            gUnitStatusOrder[idx] = (u8)i;
                            idx++;
                            if (cand != 0)
                                gScreenWork->unitTypeCount++;
                        }
                    }
                }
            }
        }
    } while (cand != 0);
    DrawUnitStatusRows();
}

/*
 * Clears the text rows of the unit status list, writes the visible rows again and requests the
 * screen update.
 */
void RedrawUnitStatusRows(void)
{
    FillTilemapRect(&gBg0TilemapBuffer, 1, UNIT_LIST_START_ROW, UNIT_LIST_WIDTH, 8, TILE_BLANK_BG0);
    DrawUnitStatusRows();
    RequestBg0TilemapUpdate();
}

/*
 * Draws the scroll arrows of the unit status list and scrolls it by one row when up or down is
 * pressed.
 */
void ScrollUnitStatusList(void)
{
    s32 scrolled;
    u8 position;
    u8 nextPosition;

    scrolled = 0;
    if (gScreenWork->firstVisibleUnitRow != 0)
    {
        DrawBobbingArrow(0x10, 0x57, 4);
    }
    if ((u32)gScreenWork->unitTypeCount > 3U
        && (s32)gScreenWork->firstVisibleUnitRow < (s32)(gScreenWork->unitTypeCount - 4))
    {
        DrawBobbingArrow(0x10, 0x98, 5);
    }
    if (KEY_UP & gKeyState->repeated)
    {
        position = gScreenWork->unitListPosition;
        if (position != 0)
        {
            gScreenWork->unitListPosition = (u8)(position - 1);
            gScreenWork->firstVisibleUnitRow = (u8)(gScreenWork->firstVisibleUnitRow - 1);
            scrolled = 1;
            PlaySoundEffect(SOUND_CURSOR);
            /* needed to match: the up case joins the down case, and the redraw with it */
            goto checkDown;
        }
    }
    else
    {
checkDown:
        if ((KEY_DOWN & gKeyState->repeated) && (u32)gScreenWork->unitTypeCount > 3U)
        {
            nextPosition = gScreenWork->unitListPosition;
            if ((s32)nextPosition < (s32)(gScreenWork->unitTypeCount - 4))
            {
                gScreenWork->unitListPosition = (u8)(nextPosition + 1);
                gScreenWork->firstVisibleUnitRow = (u8)(gScreenWork->firstVisibleUnitRow + 1);
                scrolled = 1;
                PlaySoundEffect(SOUND_CURSOR);
            }
        }
        if (scrolled == 1)
        {
            RedrawUnitStatusRows();
        }
    }
}

/*
 * Draws, for each visible row of the unit status list, a two-part bar showing the units remaining
 * and lost, on a scale set by the most numerous unit type.
 */
void DrawUnitStatusBars(void)
{
    s16 scale;
    u16 i;
    u16 x;
    u16 y;
    u8 id;
    u16 remainingScaled;
    u16 lostScaled;
    u16 remainingRemainder;
    u16 barPart;

    id = gUnitStatusOrder[0];
    if (gPlayers[gActivePlayer].unitCounts[id] == 0)
        return;
    scale = BAR_FULL / gPlayers[gActivePlayer].unitCounts[id];
    y = BAR_FIRST_ROW_Y;
    for (i = 0; i < VISIBLE_UNIT_ROWS; i++)
    {
        id = gUnitStatusOrder[gScreenWork->firstVisibleUnitRow + i];
        if (gPlayers[gActivePlayer].unitCounts[id] == 0)
            break;
        remainingScaled =
            (u16)(scale
                  * (gPlayers[gActivePlayer].unitCounts[id] - gPlayers[gActivePlayer].lostUnitCounts[id]));
        lostScaled = scale * gPlayers[gActivePlayer].lostUnitCounts[id];
        DrawSprite(BAR_FIRST_ROW_X, y, &gUnitStatusBarStartSprite, BAR_SPRITE_PAL);
        x = BAR_START_X;
        barPart = remainingScaled / BAR_SCALE_DIVISOR;
        if (barPart != 0)
        {
            DrawSprite(x, y, gUnitStatusBarRemainingSprites[barPart], BAR_SPRITE_PAL);
            x += barPart * BAR_TILE_SPRITE_WIDTH;
        }
        remainingScaled %= BAR_SCALE_DIVISOR;
        remainingRemainder = remainingScaled;
        barPart = remainingRemainder / 2;
        if (gPlayers[gActivePlayer].lostUnitCounts[id] == 0)
        {
            if (barPart != 0)
                DrawSprite(x, y, gUnitStatusBarRemainingEndSprites[barPart], BAR_SPRITE_PAL);
            else
                DrawSprite(x, y, &gUnitStatusBarEndSprites, BAR_SPRITE_PAL);
        }
        else
        {
            if (barPart != 0)
                DrawSprite(x, y, gUnitStatusBarJunctionSprites[barPart], BAR_SPRITE_PAL);
            barPart = (remainingRemainder + lostScaled) / BAR_SCALE_DIVISOR;
            if (barPart != 0)
            {
                DrawSprite(x, y, gUnitStatusBarLostSprites[barPart], BAR_SPRITE_PAL);
                x += barPart * BAR_TILE_SPRITE_WIDTH;
            }
            barPart = ((remainingRemainder + lostScaled) % BAR_SCALE_DIVISOR) >> 1;
            DrawSprite(x, y, gUnitStatusBarLostEndSprites[barPart], BAR_SPRITE_PAL);
        }
        y += BAR_ROW_HEIGHT;
    }
}

/*
 * Runs the unit status screen each frame: handles scrolling and draws the emblem, title, labels,
 * legend and bars.
 */
void UpdateUnitStatusScreen(void)
{
    DrawSprite(0x6E, 0x2E, &gUnitStatusRemainingLegendSprite, BAR_SPRITE_PAL);
    DrawSprite(0xAE, 0x2E, &gUnitStatusLostLegendSprite, BAR_SPRITE_PAL);
    if (gScreenWork->unitTypeCount != 0)
    {
        ScrollUnitStatusList();
    }
    DrawSprite(4, 0x28, &gSprite16x16, 0x4160);
    DrawSprite(0x1C, 0x40, &gSprite16x16, 0x5170);
    DrawSprite(0x64, 0x40, &gSprite32x16, 0x6174);
    DrawSprite(0x9E, 0x40, &gSprite40x16, 0x617C);
    DrawSprite(0xC8, 0x40, &gSprite40x16, 0x6186);
    DrawSprite(8, 0x20, &gSprite88x8, 0x3155);
    DrawUnitStatusBars();
}

/*
 * Sets up the unit status screen of the player in turn: background, graphics, army name,
 * 'Remaining' and 'Lost' legend, and the sorted unit list.
 */
void InitUnitStatusScreen(void)
{
    s32 spriteIndex;

    DrawTilemapRect(gBg2TilemapBuffer, (u16 *)gUnitStatusScreenTilemap, 0, 4, STATUS_WINDOW_ATTR);
    spriteIndex = 0x151;
    LoadSpritePicture((u16)(LoadSpritePicture(spriteIndex, 0x38) + spriteIndex), 0x3B);
    LoadArmyEmblemGraphics(gActivePlayer, 0x160);
    spriteIndex += 0x1F;
    LoadSpritePicture(spriteIndex, 0x19);
    Decompress(gUnitStatusBarsLabelGraphics, 0x06012E80);
    Decompress(gUnitStatusTotalLabelGraphics, 0x06012F80);
    Decompress(gUnitStatusLostLabelGraphics, 0x060130C0);
    LoadPalette(&gSpritePalettes + (gSpriteGraphicsInfo[0].data.picture.palette << 5), 0x280, PALETTE_SIZE);
    LoadPalette(&gSpritePalettes + (gSpriteGraphicsInfo[25].data.picture.palette << 5), 0x2A0, PALETTE_SIZE);
    ResetStringCache(0);
    DrawTextImmediately(3, 5, &gBg0TilemapBuffer, gArmyNames2[gPlayers[gActivePlayer].army],
                        TEXT_TILEMAP_ATTR, 0);
    DrawTextImmediately(0x10, 5, &gBg0TilemapBuffer, gTextRemaining, TEXT_TILEMAP_ATTR, 0);
    DrawTextImmediately(0x18, 5, &gBg0TilemapBuffer, gTextLost, TEXT_TILEMAP_ATTR, 0);
    SortUnitStatusByCount();
}

/*
 * Opens the two-page status screen: resets page, scroll and cursor state, remembers the player in
 * turn, loads the tab cursor and tab label graphics, and shows the first page.
 */
void InitStatusScreenTabs(void)
{
    gScreenWork->statusTab = 0;
    gScreenWork->isStatusTabChanging = 0;
    gScreenWork->unitListPosition = 0;
    gScreenWork->firstVisibleUnitRow = 0;
    gScreenWork->shownPlayer = gActivePlayer;
    gScreenWork->cursorGlowDelay = 0;
    ClearBg0TilemapBuffer();
    ClearBg2TilemapBuffer();
    CopyMemory(&gStatusTabCursorTiles, TAB_CURSOR_TILES_DEST, TAB_CURSOR_TILES_SIZE);
    LoadPalette(&gSpritePalettes + (gSpriteGraphicsInfo[STATUS_TAB_PALETTE_INDEX].data.picture.palette << 5),
                0x3C0, PALETTE_SIZE);
    Decompress(gStatusTabLabelTiles, TAB_LABEL_TILES_DEST);
    Decompress(gUnitStatusTabLabelTiles, UNIT_TAB_LABEL_TILES_DEST);
    InitStatusScreen();
    DrawStatusScreenHeader();
    RequestBg0TilemapUpdate();
    RequestBg2TilemapUpdate();
}

/*
 * Puts the colour cycle of the status tab cursor at its middle step and holds it there for 16
 * frames, after a page change.
 */
void ResetStatusTabCursorGlow(void)
{
    gScreenWork->cursorGlowTimer = CURSOR_RAMP_MID;
    gScreenWork->cursorGlowDelay = CURSOR_HOLD_FRAMES;
}

/*
 * Each frame, moves the status tab cursor colour back and forth along a ramp chosen by the army of
 * the player shown, unless the hold delay is running.
 */
void UpdateStatusTabCursorGlow(void)
{
    u16 step;
    u8 delay;

    if ((u32)gScreenWork->cursorGlowTimer > CURSOR_RAMP_LENGTH - 1)
    {
        gScreenWork->cursorGlowTimer = 0;
    }
    if ((u32)gScreenWork->cursorGlowTimer <= CURSOR_RAMP_MID - 1)
    {
        step = gScreenWork->cursorGlowTimer;
    }
    else
    {
        step = (u16)(CURSOR_RAMP_LENGTH - gScreenWork->cursorGlowTimer);
    }
    LoadPaletteAlt(gStatusTabCursorArmyColors[gPlayers[gScreenWork->shownPlayer].army - 1]
                       + ((step >> 2) * 2),
                   TAB_CURSOR_PALETTE_DEST, 2);
    delay = gScreenWork->cursorGlowDelay;
    if (delay == 0)
    {
        gScreenWork->cursorGlowTimer = (u8)(gScreenWork->cursorGlowTimer + 1);
        return;
    }
    gScreenWork->cursorGlowDelay = (u8)(delay - 1);
}

/*
 * Runs the status screen each frame: A or B closes it (B also sets the cancel flag), Left or Right
 * switches between the properties/funds page and the unit page, and the tab labels and current
 * page are drawn.
 */
void UpdateStatusScreenTabs(void)
{
    u16 bit;

    UpdateStatusTabCursorGlow();
    if (gScreenWork->isStatusTabChanging == 0)
    {
        if ((KEY_A | KEY_B) & gKeyState->pressed)
        {
            EndTextTasks();
            PlaySoundEffect(SOUND_CANCEL);
            ClearTaskUpdateFunction(gCurrentTask);
            if (KEY_B & gKeyState->pressed)
            {
                gScriptCancelRequested = 1;
            }
            return;
        }
        if ((KEY_LEFT | KEY_RIGHT) & gKeyState->pressed)
        {
            bit = KEY_LEFT & gKeyState->pressed;
            if (bit != 0)
            {
                if (gScreenWork->statusTab != 0)
                    gScreenWork->statusTab--;
                else
                    gScreenWork->statusTab = 1;
            }
            else
            {
                if (gScreenWork->statusTab == 0)
                    gScreenWork->statusTab++;
                else
                    gScreenWork->statusTab = bit;
            }
            PlaySoundEffect(SOUND_CURSOR);
            ResetStatusTabCursorGlow();
            EndTextTasks();
            FillTilemapRect(&gBg0TilemapBuffer, 0x11, 0, 0xD, 4, TILE_BLANK_BG0);
            FillTilemapRect(&gBg0TilemapBuffer, 0, 4, SCREEN_TILE_WIDTH, 0x10, TILE_BLANK_BG0);
            FillTilemapRect(&gBg2TilemapBuffer, 0x10, 0, 0xE, 4, TILE_BLANK_BG2);
            RequestBg0TilemapUpdate();
            gScreenWork->isStatusTabChanging++;
        }
    }
    else
    {
        if (gScreenWork->statusTab == 0)
            InitStatusScreen();
        else
            InitUnitStatusScreen();
        RequestBg0TilemapUpdate();
        RequestBg2TilemapUpdate();
        gScreenWork->isStatusTabChanging = 0;
    }
    DrawSprite(8, 0, &gSprite32x8, 0x3151);
    DrawSprite(8, 0xA, &gSprite32x16, 0x61B8);
    DrawSprite(0x38, 0xA, &gSprite16x16, 0x61C0);
    if (gScreenWork->isStatusTabChanging == 0)
    {
        if (gScreenWork->statusTab == 0)
            DrawStatusScreenSprites();
        else
            UpdateUnitStatusScreen();
    }
}

/*
 * Draws the cursor around the tab of the current status page, plus a small moving arrow at its
 * left and right ends.
 */
void DrawStatusTabCursor(void)
{
    DrawBobbingArrow(gScreenWork->statusTab * 0x28 + 4, 0x12, 2);
    ((s32 (*)(s32, s32, s32))DrawBobbingArrow)(((gScreenWork->statusTab * 0x280000) + 0x2C0000) >> 0x10, 0x12,
                                               3);
    DrawSprite(gStatusTabCursorX[gScreenWork->statusTab], 0x10, &gStatusTabCursorSprite, 0xE54D);
}

/* Starts the task that draws the tab cursor of the status screen. */
void StartStatusTabCursor(void)
{
    CreateTask(gStatusTabCursorScript, 0);
}

/* Ends the task that draws the tab cursor of the status screen. */
void EndStatusTabCursor(void)
{
    EndTaskByScript((void *)gStatusTabCursorScript);
}

/* Opens the CO screen if the L button is held, otherwise the status screen. */
void OpenStatusOrCoScreen(void)
{
    if (KEY_L & gKeyState->held)
    {
        CreateTask(&gCoScreenScript, 0);
        return;
    }
    CreateTask(&gStatusScreenScript, 0);
}
