/*
 * Combat test mode: the standalone test program, its display setup, and the debug menu that edits
 * both sides of the battle animation before copying them into the battle.
 */

#include "system.h"
#include "text.h"
#include "battle.h"
#include "sound.h"
#include "lib.h"

#define DISPSTAT_VBLANK_IRQ_ENABLE 8
#define DPAD_KEYS                  (KEY_RIGHT | KEY_LEFT | KEY_UP | KEY_DOWN)

#define BATTLE_DEBUG_SIDE_COUNT    2
#define BATTLE_DEBUG_SETTING_COUNT 8

extern u16 gBattleDebugDefaultSides[BATTLE_DEBUG_SIDE_COUNT][BATTLE_DEBUG_SETTING_COUNT];
extern u16 gBattleDebugMaxValues[BATTLE_DEBUG_SIDE_COUNT][BATTLE_DEBUG_SETTING_COUNT];

/*
 * Sets the horizontal scroll of backgrounds 0 and 1 to half the current scanline, which slants
 * the picture. There is no known caller.
 */
void SkewBackgroundsByScanline(void)
{
    u16 scanline;

    scanline = REG_VCOUNT;
    scanline &= 0xFF;
    if (scanline <= SCREEN_HEIGHT - 1)
    {
        REG_BG0HOFS = scanline >> 1;
        REG_BG1HOFS = scanline >> 1;
    }
}

/*
 * Standalone main loop of the combat animation test: initializes the system, starts the test menu
 * task, then runs the tasks and updates the display forever. There is no known caller.
 */
void RunBattleDebugProgram(void)
{
    RunGlobalConstructorsOnce();
    ResetDisplayRegisters();
    WriteDisplayRegisters();
    ClearTransferQueue();
    ResetTasks();
    CreateTaskGetIndex(&gBattleDebugTaskScript, 0);
    while (1)
    {
        HideAllOamBufferEntries();
        RunAllTasks();
        DrawTransformedSpriteAnimations();
        RunTasks();
        FlushTransferQueue();
        WriteDisplayRegisters();
        UpdateTransformedSpriteAnimations();
    }
}

/*
 * Enables the vertical blank interrupt in the buffered display status, sets the two used bits of
 * the buffered display control value, then writes the display registers.
 */
void EnableVBlankInterrupt_BattleDebug(void)
{
    gDispStat |= DISPSTAT_VBLANK_IRQ_ENABLE;
    gUnusedDisplayControl.control.bits.unk00Bit0 = 1;
    gUnusedDisplayControl.control.bits.unk00Bit15 = 1;
    WriteDisplayRegisters();
}

/* Wrapper that resets the combat test menu settings; its two arguments are passed on and ignored. */
void InitBattleDebugSettings(void)
{
    ResetBattleDebugSettings();
}

/*
 * Prepares the combat test menu: stops all sound, resets the combat screen and side settings, sets
 * up the display and loads the debug font.
 */
void InitBattleDebugMenu(void)
{
    StopAllSound();
    ResetBattleScreen();
    ClearBattleSides();
    SetupBattleDisplay();
    LoadDebugFont();
}

/*
 * Copies the default settings of both sides into the combat test menu, and sets its attacker side
 * and weather to 0.
 */
void ResetBattleDebugSettings(void)
{
    s32 side;
    s32 i;

    for (side = 0; side < BATTLE_DEBUG_SIDE_COUNT; side++)
    {
        for (i = 0; i < BATTLE_DEBUG_SETTING_COUNT; i++)
            ((s16 *)gBattleDebugSides[side])[i] = ((s16 *)gBattleDebugDefaultSides[side])[i];
    }
    gBattleDebugAttackerSide = 0;
    gBattleDebugWeather = 0;
}

/*
 * Runs the combat test menu: draws it, moves the cursor, A and B change the value, L changes the
 * attacker side, R changes weather, Select resets, and Start copies the settings to the combat
 * animation and ends the menu task.
 */
void UpdateBattleDebugMenu(void)
{
    s32 side;
    s32 i;
    u16 attackerSide;
    u16 weather;

    DrawBattleDebugMenu();
    if (gBattleKeysPressed & KEY_SELECT)
        ResetBattleDebugSettings();
    if (gBattleKeysHeld & DPAD_KEYS)
        MoveBattleDebugCursor();
    if (gBattleKeysPressed & KEY_L)
        gBattleDebugAttackerSide ^= 1;
    if (gBattleKeysPressed & KEY_R)
        gBattleDebugWeather ^= 1;
    if (gBattleKeysPressed & KEY_A)
    {
        if (gBattleDebugSides[gBattleDebugCursorSide][gBattleDebugCursorRow]
            != gBattleDebugMaxValues[gBattleDebugCursorSide][gBattleDebugCursorRow])
            gBattleDebugSides[gBattleDebugCursorSide][gBattleDebugCursorRow]++;
    }
    if (gBattleKeysPressed & KEY_B)
    {
        if (gBattleDebugSides[gBattleDebugCursorSide][gBattleDebugCursorRow] != 0)
            gBattleDebugSides[gBattleDebugCursorSide][gBattleDebugCursorRow]--;
    }
    if (gBattleKeysPressed & KEY_START)
    {
        for (side = 0; side < BATTLE_DEBUG_SIDE_COUNT; side++)
        {
            for (i = 0; i < BATTLE_DEBUG_SETTING_COUNT; i++)
                gBattleSides[side][i] = gBattleDebugSides[side][i];
        }

        /* the two locals and the two do ... while (0) are needed to match */
        attackerSide = gBattleDebugAttackerSide;
        do
        {
            gBattleAttackerSide = attackerSide;
        } while (0);
        weather = gBattleDebugWeather;
        do
        {
            gBattleWeather = weather;
            EndTask(gCurrentTask);
        } while (0);
    }
}
