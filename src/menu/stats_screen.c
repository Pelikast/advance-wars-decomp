/*
 * Player stats screen: the grid of rank icons, its heading, and the campaign score display.
 */

#include "system.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "title.h"
#include "lib.h"

/*
 * Byte layout of the window and blend control registers as this screen needs them: the six layer
 * bits of a byte, the two-bit effect field, and the eight bits of the second byte.
 */
struct ScreenRegBits
{
    /* 0x00 */ u8 firstBg0 : 1;
    /* 0x00 */ u8 firstBg1 : 1;
    /* 0x00 */ u8 firstBg2 : 1;
    /* 0x00 */ u8 firstBg3 : 1;
    /* 0x00 */ u8 firstSprites : 1;
    /* 0x00 */ u8 firstBlend : 1;
    /* 0x00 */ u8 effect : 2;
    /* 0x01 */ u8 secondBg0 : 1;
    /* 0x01 */ u8 secondBg1 : 1;
    /* 0x01 */ u8 secondBg2 : 1;
    /* 0x01 */ u8 secondBg3 : 1;
    /* 0x01 */ u8 secondSprites : 1;
    /* 0x01 */ u8 secondBlend : 1;
    /* 0x01 */ u8 secondUnused : 2;
};

/* Number of rank icons that can be shown. */
#define MAX_RANK_ICONS 16

/* A rank is 20 points of the player's total; the icons are arranged four per line. */
#define POINTS_PER_RANK 20
#define RANKS_PER_LINE  4

extern u8 gStatsRankIconHeaderTiles;
extern u8 gStatsRankIconHeaderSprite;
extern u8 gStatsRankIconSprite;
extern const u8 gStatsRankIconScript[];
extern u8 gCampaignScoreLabelSprite;
extern u8 gCampaignScoreDigitSprite;
extern u8 gCampaignScoreWindowTilemap;
extern u8 gStatsRankIconWindowTilemap;

void gDrawTaskSpriteScript(void);

/* Tail of the player progress record: the two campaign scores. */
struct PlayerProgressScores
{
    /* 0x00 */ u8 filler00[0xAC];
    /* 0xAC */ u16 campaignScore[2];
};

/*
 * Loads and creates the wide sprite, apparently a heading, placed just above the grid of rank
 * icons on the player stats screen.
 */
void CreateStatsRankIconHeader(void)
{
    struct Task *task = CreateTask(&gDrawTaskSpriteScript, 0);

    task->work.statsRankIconHeader.x = 0x66;
    task->work.statsRankIconHeader.y = 6;
    task->work.statsRankIconHeader.sprite = (struct SpriteGraphicsInfo *)&gStatsRankIconHeaderSprite;
    task->work.statsRankIconHeader.unknown = 0x185;
    QueueCopy(&gStatsRankIconHeaderTiles, (void *)0x060130A0, 0x1C0);
}

/* Ends the task that draws the heading above the grid of rank icons on the player stats screen. */
void EndStatsRankIconHeader(void)
{
    EndTaskByScript((s32)gDrawTaskSpriteScript);
}

/* Draws one entry of the player stats screen's grid: a 32x16 label with a 32x16 picture below it. */
void DrawStatsRankIcon(void *task)
{
    u8 *work = task;

    DrawSprite(*(s32 *)(work + 0x24) + 4, *(s16 *)(work + 0x28), &gStatsRankIconSprite,
               *(u8 *)(work + 0x48) * 0x10 - -0xFFFFC008);
    DrawSprite(*(s32 *)(work + 0x24), *(s32 *)(work + 0x28) + 0x10, &gStatsRankIconSprite,
               *(u8 *)(work + 0x48) * 0x10 - -0xFFFFF000);
}

/*
 * Creates a grid entry at x x, y y with picture number pictureNumber, and loads its picture and
 * label tiles in the next free slot; storedValue is only stored.
 */
void CreateStatsRankIcon(s32 x, s32 y, s32 pictureNumber, s32 storedValue)
{
    struct Task *task = CreateTask(gStatsRankIconScript, 0);
    u16 iconCount;

    task->work.statsRankIcon.x = x;
    task->work.statsRankIcon.y = y;
    task->work.statsRankIcon.pictureNumber = pictureNumber;
    task->work.halfwords[0x13] = storedValue;
    iconCount = gCampaignScoreScreen.iconCount;
    task->work.statsRankIcon.paletteNumber = iconCount;
    LoadPlayerRankGroupIconTiles(pictureNumber, gCampaignScoreScreen.iconCount * 0x10);
    LoadPlayerRankTitleGroupTiles(pictureNumber, gCampaignScoreScreen.iconCount * 0x10 + 8);
    gCampaignScoreScreen.iconCount += 1;
}

/*
 * Creates up to 16 grid entries, four per line from x and y: one for every six ranks, a adjustedIcon
 * being 20 points of the player's total.
 */
void CreateStatsRankIcons(s32 x, s32 y)
{
    u8 *progress = &gPlayerProgress;
    s32 row;
    s32 adjustedIcon;
    s32 icon;
    s32 iconCount;

    if (Div(*(s32 *)(progress + 0x14), POINTS_PER_RANK) + 1 <= 0x5F)
        iconCount = (Div(*(s32 *)(progress + 0x14), POINTS_PER_RANK) + 1) / 6;
    else
        iconCount = MAX_RANK_ICONS;
    for (icon = 0; icon < iconCount; icon++)
    {
        adjustedIcon = icon;
        if (icon < 0)
            adjustedIcon = icon + 3;
        row = adjustedIcon >> 2;
        CreateStatsRankIcon(x + (icon - row * RANKS_PER_LINE << 5), y + (row << 5), icon, 0);
    }
}

/* Ends the up to 16 grid entry tasks of the player stats screen. */
void EndStatsRankIcons(void)
{
    s32 icon = MAX_RANK_ICONS - 1;

    do
    {
        EndTaskByScript((s32)&gStatsRankIconScript);
        icon--;
    } while (icon >= 0);
}

/*
 * Prepares the player stats screen: display settings, backgrounds, palettes, title, player rank
 * panel, grid of rank icons, and the campaign score display if at least one of the two campaign
 * scores exists.
 */
void InitStatsScreen(void)
{
    s32 buf;

    buf = 0x02000000;
    ResetWindowRegisters();
    ((struct ScreenRegBits *)&gBlendCnt)->effect = 1;
    ((struct ScreenRegBits *)&gBlendCnt)->firstBg0 = 0;
    ((struct ScreenRegBits *)&gBlendCnt)->firstBg1 = 1;
    ((struct ScreenRegBits *)&gBlendCnt)->firstBg2 = 0;
    ((struct ScreenRegBits *)&gBlendCnt)->firstBg3 = 0;
    ((struct ScreenRegBits *)&gBlendCnt)->firstSprites = 0;
    ((struct ScreenRegBits *)&gBlendCnt)->secondBg0 = 1;
    ((struct ScreenRegBits *)&gBlendCnt)->secondBg1 = 0;
    ((struct ScreenRegBits *)&gBlendCnt)->secondBg2 = 1;
    ((struct ScreenRegBits *)&gBlendCnt)->secondBg3 = 1;
    ((struct ScreenRegBits *)&gBlendCnt)->secondSprites = 1;
    gBlendWeightA = 0xF;
    gBlendWeightB = 6;
    ((struct ScreenRegBits *)&gWindowInside)->firstBlend = 1;
    ((struct ScreenRegBits *)&gWindowOutside)->firstBlend = 0;
    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    LoadWindowGraphics(0);
    gCampaignScoreScreen.iconCount = 0;
    gCampaignScoreScreen.selectedScore = 0;
    gCampaignScoreScreen.scoreCount = 0;
    if (((struct PlayerProgressScores *)gPlayerProgress)->campaignScore[0] != 0)
        gCampaignScoreScreen.scoreCount = 1;
    if (((struct PlayerProgressScores *)gPlayerProgress)->campaignScore[1] != 0)
        gCampaignScoreScreen.scoreCount++;
    if (gCampaignScoreScreen.scoreCount != 0)
    {
        LZ77UnCompWram(&gCampaignScoreWindowTilemap, buf);
        DrawTilemapRect(&gBg2TilemapBuffer, (s32 *)buf, 0, 0xD, 0x8330);
    }
    LZ77UnCompWram(&gStatsRankIconWindowTilemap, buf);
    DrawTilemapRect(&gBg2TilemapBuffer, (s32 *)buf, 0xC, 1, 0x8330);
    QueueCopy(&gPanelTiles, (void *)0x06006000, 0x100);
    LoadMenuBackground_MenuBackground(8, 0, 0);
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
    LoadPalette(&gCommonSpritePalette, 0x200, 0x20);
    LoadPalette((gSpriteGraphicsInfo[105].data.picture.palette << 5) + (&gCommonSpritePalette - 0x80), 0x280,
                0x20);
    LoadPalette(&gPlayerRankTitlePalette, 0x380, 0x20);
    LoadPalette(&gPlayerRankPanelPalettes, 0x3A0, 0x60);
    DrawTilemapRect(&gBg1TilemapBuffer, &gMapSelectTitleTilemap, 0, 1, 0x4300);
    LoadScoreDigitSpriteTiles(0x1BB);
    ((s32 (*)(void *, s32))DecompressNow)(&gCampaignRankSpriteTiles, 0x06013DA0);
    LoadSpritePicture(0x1FB, 0x45);
    CreateStatsRankIconHeader();
    CreateStatsRankIcons(0x68, 0x10);
    CreateScreenTitle(0xF, 0x193, 7);
    InitPlayerRankPanel(0x233, 1, 0);
    CreatePlayerRankPanel(0x20, 0x44, 0x233, 1, 2);
    SetPlayerRankPanelOffset(0x20, 0x44);
    if (gCampaignScoreScreen.scoreCount != 0)
        CreateTask(&gCampaignScoreDisplayScript, 0);
}

/*
 * Draws the label of campaign score scoreIndex (0 or 1) and its value as up to three digits followed
 * by a fixed sprite; hangs if the value is above 999.
 */
void DrawCampaignScore(s32 scoreIndex, u32 value)
{
    u8 digits[4];

    if (value > 0x3E7U)
    {
loop_1:
        goto loop_1; /* needed to match: hangs on an out-of-range score */
    }

    DrawSprite(6, 0x66, (s32 *)&gCampaignScoreLabelSprite, scoreIndex != 0 ? 0x1FD : 0x1ED);
    SplitNumberIntoDigits(value, &digits[0], &digits[1], (s8 *)&digits[2]);

    if (digits[0] != 0xFF)
    {
        DrawSprite(3, 0x7E, (s32 *)&gCampaignScoreDigitSprite,
                   ((u32)(digits[0] << 0x12) + 0x01BF0000) >> 0x10);
    }
    if (digits[1] != 0xFF)
    {
        DrawSprite(0xF, 0x7E, (s32 *)&gCampaignScoreDigitSprite,
                   ((u32)(digits[1] << 0x12) + 0x01BF0000) >> 0x10);
    }
    DrawSprite(0x1B, 0x7E, (s32 *)&gCampaignScoreDigitSprite,
               ((u32)(digits[2] << 0x12) + 0x01BF0000) >> 0x10);
    DrawSprite(0x2A, 0x7E, (s32 *)&gCampaignScoreDigitSprite, 0x1BBU);
}
