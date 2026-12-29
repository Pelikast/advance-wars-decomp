/*
 * Display of the combat animation: loading the graphics, setting up the backgrounds and windows,
 * and the debug menu of the combat animation test.
 */

#include "system.h"
#include "text.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "versus.h"
#include "title.h"
#include "lib.h"

/* Variables used only by this file. */
extern u8 gBattleWhitePalette;
extern u16 gBattleBgPriorityValues[];
extern u16 gBattleFigureFinishOrder[];
extern u16 gBattleFigureFinishOrderTiming3[];
extern u16 gBattleFigureFinishOrderFormation1[];
extern u8 gBattleFigureHpByUnitHp[4][11][5];
extern u16 gBattleDebugAttackerX[];
extern u16 gBattleDebugCursorX[];
extern u16 gBattleDebugCursorY[];

extern u8 gTextDebugCursor;
extern u8 gTextDebugAttacker;
extern u8 gTextDebugLeftArmy;
extern u8 gTextDebugArmy;
extern u8 gTextDebugUnit;
extern u8 gTextDebugWeapon;
extern u8 gTextDebugTerrain;
extern u8 gTextDebugCo;
extern u8 gTextDebugHp;
extern u8 gTextDebugHpAfter;
extern u8 gTextDebugDefense;
extern u8 gTextDebugRightArmy;
extern u8 gTextDebugWeather;

/* Cast needed by the call sites: DrawDebugString in the original code takes two 16-bit arguments. */
#define DrawDebugString(x, y, text) ((s32 (*)(u16, u16, void *))DrawDebugString)(x, y, text)

/* Destination and size, in 32-bit words, of the white sprite palettes of the battle. */
#define BATTLE_WHITE_PALETTE_ADDR 0x05000340
#define BATTLE_WHITE_PALETTE_SIZE 16

/* Figures drawn for each unit and layout of the figure tables. */
#define FIGURES_PER_SIDE            5
#define BATTLE_SIDES                2
#define FIGURE_HP_LEVELS            11
#define FIGURE_TABLE_HP_STRIDE      (BATTLE_SIDES * FIGURES_PER_SIDE)
#define FIGURE_HP_TABLE_SIDE_STRIDE (FIGURE_HP_LEVELS * FIGURES_PER_SIDE)

/* Initial values of the display and background control registers of the battle screen. */
#define BATTLE_DISPLAY_CONTROL  0x7F60 /* mode 0, 1D sprites, all layers and windows on */
#define BATTLE_BG0_CONTROL      0x400  /* tileset block 0, tilemap block 4 */
#define BATTLE_BG1_CONTROL      0x505  /* priority 1, tileset block 1, tilemap block 5 */
#define BATTLE_BG2_CONTROL_BASE 0x608  /* priority bits clear, tileset block 2, tilemap block 6 */
#define BATTLE_BG3_CONTROL_BASE 0x70C  /* priority bits clear, tileset block 3, tilemap block 7 */

/* Window layout of the battle screen, in pixels. */
#define BATTLE_WINDOW0_RIGHT              0x77
#define BATTLE_WINDOW0_RIGHT_WITH_CREDITS 0x88
#define BATTLE_WINDOW1_LEFT               0x79
#define BATTLE_SCENERY_SCROLL_X           0xFFF8 /* -8 pixels */

/* Positions of the text of the battle animation test menu. */
#define DEBUG_MENU_LEFT_X          16
#define DEBUG_MENU_LEFT_VALUE_X    72
#define DEBUG_MENU_RIGHT_X         136
#define DEBUG_MENU_RIGHT_VALUE_X   192
#define DEBUG_MENU_ROW_ARMY        16
#define DEBUG_MENU_ROW_UNIT        24
#define DEBUG_MENU_ROW_WEAPON      32
#define DEBUG_MENU_ROW_TERRAIN     40
#define DEBUG_MENU_ROW_CO          48
#define DEBUG_MENU_ROW_HP          56
#define DEBUG_MENU_ROW_HP_AFTER    64
#define DEBUG_MENU_ROW_DEFENSE     72
#define DEBUG_MENU_ATTACKER_Y      100
#define DEBUG_MENU_WEATHER_X       16
#define DEBUG_MENU_WEATHER_VALUE_X 80
#define DEBUG_MENU_WEATHER_Y       124

/* Fields of a side in gBattleDebugSides, in the order of the menu rows. */
enum
{
    DEBUG_FIELD_ARMY = 0,
    DEBUG_FIELD_UNIT,
    DEBUG_FIELD_WEAPON,
    DEBUG_FIELD_TERRAIN,
    DEBUG_FIELD_CO,
    DEBUG_FIELD_HP,
    DEBUG_FIELD_HP_AFTER,
    DEBUG_FIELD_DEFENSE
};

/* Position of the right army label in the battle animation test menu, next to the left one. */
#define DEBUG_MENU_RIGHT_ARMY_X 120

/*
 * Loads the animations of both fighting units, creates the sprites of each side and copies the
 * all-white sprite palettes.
 */
void LoadBattleUnitGraphics(void)
{
    ((s32 (*)(s32))LoadBattleUnitAnimations)(0);
    CreateBattleUnitSprites(0);
    CreateBattleUnitSprites(1);
    CpuFastSet(&gBattleWhitePalette, BATTLE_WHITE_PALETTE_ADDR, BATTLE_WHITE_PALETTE_SIZE);
}

/*
 * Sets up the five figures of a side, giving each its share of the unit's displayed HP before
 * (hpBefore) and after (hpAfter) the attack.
 */
void InitBattleFigures(s32 hpBefore, s32 hpAfter, u16 side)
{
    s32 i;
    s32 hpOffset;
    struct BattleSideFigures *figures;
    u8 *hpTable;
    u16 *unitTypes;

    hpTable = &gBattleFigureHpByUnitHp[0][0][0];
    for (i = 0; i < FIGURES_PER_SIDE; i++)
    {
        figures = &gBattleFigures[side];
        unitTypes = gBattleSideUnitTypes[side];
        if (gBattleUnitInfo[*unitTypes].formationKind == 1)
        {
            if (side == gBattleAttackerSide)
                figures->figures[i].finishOrder =
                    gBattleFigureFinishOrderFormation1[hpBefore * FIGURE_TABLE_HP_STRIDE
                                                       + side * FIGURES_PER_SIDE + i];
            else
                figures->figures[i].finishOrder =
                    gBattleFigureFinishOrderFormation1[hpAfter * FIGURE_TABLE_HP_STRIDE
                                                       + side * FIGURES_PER_SIDE + i];
        }
        else if (gBattleUnitInfo[*unitTypes].usesTimingKind3 == 1)
        {
            figures->figures[i].finishOrder =
                gBattleFigureFinishOrderTiming3[hpBefore * FIGURE_TABLE_HP_STRIDE + side * FIGURES_PER_SIDE
                                                + i];
        }
        else
        {
            figures->figures[i].finishOrder =
                gBattleFigureFinishOrder[hpBefore * FIGURE_TABLE_HP_STRIDE + side * FIGURES_PER_SIDE + i];
        }
        figures->figures[i].hpBefore = gBattleFigureHpByUnitHp[side][hpBefore][i];
        hpOffset = hpAfter * FIGURES_PER_SIDE + i + side * FIGURE_HP_TABLE_SIDE_STRIDE;
        figures->figures[i].hpAfter = *(u8 *)(hpOffset + (s32)hpTable);
        figures->figures[i].unk02 = 0;
        figures->figures[i].baseX = 0;
        figures->figures[i].baseY = 0;
    }
}

/*
 * Sets the display registers, the scroll offsets and the two side-by-side windows of the battle
 * screen. A staged battle can show only one side in its own window, otherwise both sides share
 * the screen.
 */
void SetupBattleDisplay(void)
{
    *(u16 *)&gDispCnt = BATTLE_DISPLAY_CONTROL;
    *(u16 *)&gBg0Cnt = BATTLE_BG0_CONTROL;
    *(u16 *)&gBg1Cnt = BATTLE_BG1_CONTROL;
    SetBattleBgPriorities(gBattleAttackerSide);

    if (!gBattleStateFlags.isStaged)
    {
        gBg0ScrollX = 0;
        gBg0ScrollY = 0;
        gBg1ScrollX = 0;
        gBg1ScrollY = 0;
        gBg2ScrollX = 0;
        gBg3ScrollY = 0;
    }
    else if (!gBattleStateFlags.keepsSceneryScroll)
    {
        gBg2ScrollX = BATTLE_SCENERY_SCROLL_X;
        gBg3ScrollX = BATTLE_SCENERY_SCROLL_X;
    }

    gBg2ScrollY = 0;
    gBg3ScrollX = 0;

    ResetWindowRegisters();

    gDispCnt.window0Enabled = 1;
    gDispCnt.window1Enabled = 1;

    gWindow0Left = 0;
    gWindow0Right = (FindTaskByScript(&gCreditsTaskScript) != -1) ? BATTLE_WINDOW0_RIGHT_WITH_CREDITS
                                                                  : BATTLE_WINDOW0_RIGHT;
    gWindow0Top = 0;
    gWindow0Bottom = SCREEN_HEIGHT;
    gWindow1Left = BATTLE_WINDOW1_LEFT;
    gWindow1Right = SCREEN_WIDTH;
    gWindow1Top = 0;
    gWindow1Bottom = SCREEN_HEIGHT;

    gWindowInside.window0Bg0 = 1;
    gWindowInside.window0Bg1 = 1;
    gWindowInside.window1Bg0 = 1;
    gWindowInside.window1Bg1 = 1;

    if (gBattleStateFlags.isStaged)
    {
        if (gBattleStateFlags.showsOneSide)
        {
            if (gBattleStateFlags.showsLeftSide)
            {
                gWindowInside.window0Bg2 = 1;
                gWindowInside.window0Sprites = 1;
                gWindowInside.window0Blend = 1;
            }
            else
            {
                gWindowInside.window1Bg3 = 1;
                gWindowInside.window1Sprites = 1;
                gWindowInside.window1Blend = 1;
            }
        }
        else
        {
            ShowBothBattleSides();
        }
    }
    else
    {
        ShowBothBattleSides();
    }

    CommitDisplayRegisters();
}

/*
 * Turns on the scenery background, sprites and blending in the windows of both the left and right
 * sides.
 */
void ShowBothBattleSides(void)
{
    gWindowInside.window0Bg2 = 1;
    gWindowInside.window0Sprites = 1;
    gWindowInside.window0Blend = 1;
    gWindowInside.window1Bg3 = 1;
    gWindowInside.window1Sprites = 1;
    gWindowInside.window1Blend = 1;
}

/*
 * Sets the control registers of backgrounds 2 and 3: the scenery of the given side gets the
 * priority in gBattleBgPriorityValues, the scenery of the other side the next value.
 */
void SetBattleBgPriorities(u16 side)
{
    *(u16 *)&gBg2Cnt = BATTLE_BG2_CONTROL_BASE | gBattleBgPriorityValues[side ^ 1];
    *(u16 *)&gBg3Cnt = BATTLE_BG3_CONTROL_BASE | gBattleBgPriorityValues[side];
}

/*
 * Prints the combat animation test menu: army, unit, weapon, terrain, CO, HP, HP after and defense
 * for both sides, plus the cursor, the attacker mark and the weather. The right side's defense
 * entry reads the left side's defense value, as the original game did.
 */
void DrawBattleDebugMenu(void)
{
    DrawDebugString(gBattleDebugCursorX[gBattleDebugCursorSide], gBattleDebugCursorY[gBattleDebugCursorRow],
                    &gTextDebugCursor);
    DrawDebugString(gBattleDebugAttackerX[gBattleDebugAttackerSide], DEBUG_MENU_ATTACKER_Y,
                    &gTextDebugAttacker);
    DrawDebugString(0, 0, &gTextDebugLeftArmy);

    DrawDebugString(DEBUG_MENU_LEFT_X, DEBUG_MENU_ROW_ARMY, &gTextDebugArmy);
    DrawDebugString(DEBUG_MENU_LEFT_X, DEBUG_MENU_ROW_UNIT, &gTextDebugUnit);
    DrawDebugString(DEBUG_MENU_LEFT_X, DEBUG_MENU_ROW_WEAPON, &gTextDebugWeapon);
    DrawDebugString(DEBUG_MENU_LEFT_X, DEBUG_MENU_ROW_TERRAIN, &gTextDebugTerrain);
    DrawDebugString(DEBUG_MENU_LEFT_X, DEBUG_MENU_ROW_CO, &gTextDebugCo);
    DrawDebugString(DEBUG_MENU_LEFT_X, DEBUG_MENU_ROW_HP, &gTextDebugHp);
    DrawDebugString(DEBUG_MENU_LEFT_X, DEBUG_MENU_ROW_HP_AFTER, &gTextDebugHpAfter);
    DrawDebugString(DEBUG_MENU_LEFT_X, DEBUG_MENU_ROW_DEFENSE, &gTextDebugDefense);

    DrawDebugNumber(DEBUG_MENU_LEFT_VALUE_X, DEBUG_MENU_ROW_ARMY, gBattleDebugSides[0][DEBUG_FIELD_ARMY]);
    DrawDebugNumber(DEBUG_MENU_LEFT_VALUE_X, DEBUG_MENU_ROW_UNIT, gBattleDebugSides[0][DEBUG_FIELD_UNIT]);
    DrawDebugNumber(DEBUG_MENU_LEFT_VALUE_X, DEBUG_MENU_ROW_WEAPON, gBattleDebugSides[0][DEBUG_FIELD_WEAPON]);
    DrawDebugNumber(DEBUG_MENU_LEFT_VALUE_X, DEBUG_MENU_ROW_TERRAIN,
                    gBattleDebugSides[0][DEBUG_FIELD_TERRAIN]);
    DrawDebugNumber(DEBUG_MENU_LEFT_VALUE_X, DEBUG_MENU_ROW_CO, gBattleDebugSides[0][DEBUG_FIELD_CO]);
    DrawDebugNumber(DEBUG_MENU_LEFT_VALUE_X, DEBUG_MENU_ROW_HP, gBattleDebugSides[0][DEBUG_FIELD_HP]);
    DrawDebugNumber(DEBUG_MENU_LEFT_VALUE_X, DEBUG_MENU_ROW_HP_AFTER,
                    gBattleDebugSides[0][DEBUG_FIELD_HP_AFTER]);
    DrawDebugNumber(DEBUG_MENU_LEFT_VALUE_X, DEBUG_MENU_ROW_DEFENSE,
                    gBattleDebugSides[0][DEBUG_FIELD_DEFENSE]);

    DrawDebugString(DEBUG_MENU_RIGHT_ARMY_X, 0, &gTextDebugRightArmy);

    DrawDebugString(DEBUG_MENU_RIGHT_X, DEBUG_MENU_ROW_ARMY, &gTextDebugArmy);
    DrawDebugString(DEBUG_MENU_RIGHT_X, DEBUG_MENU_ROW_UNIT, &gTextDebugUnit);
    DrawDebugString(DEBUG_MENU_RIGHT_X, DEBUG_MENU_ROW_WEAPON, &gTextDebugWeapon);
    DrawDebugString(DEBUG_MENU_RIGHT_X, DEBUG_MENU_ROW_TERRAIN, &gTextDebugTerrain);
    DrawDebugString(DEBUG_MENU_RIGHT_X, DEBUG_MENU_ROW_CO, &gTextDebugCo);
    DrawDebugString(DEBUG_MENU_RIGHT_X, DEBUG_MENU_ROW_HP, &gTextDebugHp);
    DrawDebugString(DEBUG_MENU_RIGHT_X, DEBUG_MENU_ROW_HP_AFTER, &gTextDebugHpAfter);
    DrawDebugString(DEBUG_MENU_RIGHT_X, DEBUG_MENU_ROW_DEFENSE, &gTextDebugDefense);

    DrawDebugNumber(DEBUG_MENU_RIGHT_VALUE_X, DEBUG_MENU_ROW_ARMY, gBattleDebugSides[1][DEBUG_FIELD_ARMY]);
    DrawDebugNumber(DEBUG_MENU_RIGHT_VALUE_X, DEBUG_MENU_ROW_UNIT, gBattleDebugSides[1][DEBUG_FIELD_UNIT]);
    DrawDebugNumber(DEBUG_MENU_RIGHT_VALUE_X, DEBUG_MENU_ROW_WEAPON,
                    gBattleDebugSides[1][DEBUG_FIELD_WEAPON]);
    DrawDebugNumber(DEBUG_MENU_RIGHT_VALUE_X, DEBUG_MENU_ROW_TERRAIN,
                    gBattleDebugSides[1][DEBUG_FIELD_TERRAIN]);
    DrawDebugNumber(DEBUG_MENU_RIGHT_VALUE_X, DEBUG_MENU_ROW_CO, gBattleDebugSides[1][DEBUG_FIELD_CO]);
    DrawDebugNumber(DEBUG_MENU_RIGHT_VALUE_X, DEBUG_MENU_ROW_HP, gBattleDebugSides[1][DEBUG_FIELD_HP]);
    DrawDebugNumber(DEBUG_MENU_RIGHT_VALUE_X, DEBUG_MENU_ROW_HP_AFTER,
                    gBattleDebugSides[1][DEBUG_FIELD_HP_AFTER]);
    DrawDebugNumber(DEBUG_MENU_RIGHT_VALUE_X, DEBUG_MENU_ROW_DEFENSE,
                    gBattleDebugSides[0][DEBUG_FIELD_DEFENSE]);

    DrawDebugString(DEBUG_MENU_WEATHER_X, DEBUG_MENU_WEATHER_Y, &gTextDebugWeather);
    DrawDebugNumber(DEBUG_MENU_WEATHER_VALUE_X, DEBUG_MENU_WEATHER_Y, gBattleDebugWeather);
}
