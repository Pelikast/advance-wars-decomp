/*
 * Combat screen setup: initializes the combat flags, resets every part of the combat animation
 * and clears the combat sides, enables the display interrupts and reads the keys for the screen.
 */

#include "graphics.h"
#include "battle.h"
#include "menu.h"
#include "lib.h"

/* Flags of the combat screen kept as a structure so the progress byte is accessed by member. */
struct BattleProgressFlags
{
    u8 flags;
};

/* Sentinels for the combat animation arrays. */
#define BATTLE_NO_ENTRY       0xFF
#define BATTLE_NO_SPRITE_TASK 0xFFFF
#define BATTLE_NO_STOP_TIME   0xFFFF

/* Blank tile values when clearing the tilemaps. */
#define BATTLE_BLANK_TILE     0x1FF
#define BATTLE_BLANK_TILE_BG0 0xFF

/* Sizes for the tilemap buffers and the CpuFastSet calls. */
#define BATTLE_TILEMAP_ENTRY_COUNT   0x800
#define BATTLE_TILEMAP_TRANSFER_SIZE 0x200
#define BATTLE_FILL_32K              0x01002000

/* Memory addresses used when clearing the combat screen. */
#define BATTLE_VRAM_BASE        0x06000000
#define BATTLE_VRAM_BG1_BASE    0x06008000
#define BATTLE_BG0_TILEMAP_VRAM 0x06002000
#define BATTLE_BG1_TILEMAP_VRAM 0x06002800
#define BATTLE_EWRAM_BASE       0x02000000

/* Key state, debug cursor and side count constants. */
#define BATTLE_KEY_STATE_INDEX     4
#define BATTLE_DEBUG_ROW_COUNT     9
#define BATTLE_SIDE_COUNT          2
#define BATTLE_DISPSTAT_VBLANK_IRQ 0x0008

/* Gives the combat screen flags their default values: staged battle off, the default display bits set and no stop time. */
void InitBattleStateFlags(void)
{
    gBattleStateFlags.isStaged = 0;
    gBattleStateFlags.showsHud = 1;
    gBattleStateFlags.showsOneSide = 0;
    gBattleStateFlags.showsLeftSide = 0;
    gBattleStateFlags.scrollsLeftSide = 1;
    gBattleStateFlags.scrollsRightSide = 1;
    gBattleStateFlags.playsAdvance = 1;
    gBattleStateFlags.timerStopTime = BATTLE_NO_STOP_TIME;
}

/*
 * Resets the whole state of the combat animation (figures, shots, impacts, effects, portraits) and
 * clears its tilemaps and video memory.
 */
void ResetBattleScreen(void)
{
    s32 i;
    s32 j;

    gBattleSpriteSide = 0;
    gBattleSpriteFigure = 0;
    gBattleAnimationTimer = 0;
    gBattleHudTilemapDirty = 0;
    do
    {
        gBattleDefenderInFront = 0;
    } while (0); /* needed to match */
    ((struct BattleProgressFlags *)&gBattleProgressFlags)->flags = 0; /* needed to match */

    for (i = 0; i < BATTLE_SIDE_COUNT; i++)
    {
        gBattleExtraSpriteX[i] = 0;
        gBattleExtraSpriteY[i] = 0;
        gBattleTimingKinds[i] = 0;
        gBattleImpacts[i].spreadStep = 0;
        gBattleProjectiles[i].tile = 0;
        gBattleHitSchedule[i].nextGroup = 0;
        gBattleHitSchedule[i].nextHit = 0;
        gBattleHpNumberDirty[i] = 0;
        gBattleCoPortraits[i].frame = 0;
        gBattleCoPortraits[i].expression = 0;
        gBattleCoPortraits[i].isExpressionChosen = 0;
        gBattleCoPortraits[i].isHpUnchanged = 1;
        gBattleRecoil[i].isActive = 0;
        gBattleRecoil[i].step = 0;
        gBattleImpacts[i].nextImpact = 0;
        gBattleFire[i].currentShot = 0;
        gBattleFire[i].fireSoundCount = 0;
        gBattleFire[i].shotsSinceSound = 0;
        gBattleImpacts[i].impactSoundCount = 0;
        gBattleImpacts[i].impactsSinceSound = 0;
        gBattleFire[i].aimVariant = 0;
        gBattleNextMoveStart[i] = 0;
        gBattleMoveSoundCount[i] = 0;
        gBattleNextMoveStop[i] = 0;
        gBattleAttackKinds[i] = 0;
    }

    for (i = 0; i < BATTLE_SIDE_COUNT; i++)
    {
        for (j = 0; j < 6; j++)
        {
            gBattleImpacts[i].struckFigures[j] = BATTLE_NO_ENTRY;
            gBattleHitSchedule[i].struckFigures[j] = BATTLE_NO_ENTRY;
            gBattleHitSchedule[i].groupHitCounts[j] = BATTLE_NO_ENTRY;
            gBattleFire[i].firingOrder[j] = BATTLE_NO_ENTRY;
        }
    }

    for (i = 0; i < BATTLE_SIDE_COUNT; i++)
    {
        for (j = 0; j < 5; j++)
        {
            gLargeUnitDestructionStarted[i][j] = 0;
            gLargeUnitDestructionTimerStep[i][j] = 0;
            gBattleImpacts[i].isStruck[j] = 0;
            gBattleImpacts[i].flashStep[j] = 0;
            gBattleImpacts[i].flashCount[j] = 1;
            gBattleFigures[i].figures[j].x = 0;
            gBattleFigures[i].figures[j].y = 0;
            gBattleFigures[i].figures[j].speedX = 0;
            gBattleFigures[i].figures[j].speedY = 0;
            gBattleFigures[i].figures[j].accelerationX = 0;
            gBattleFigures[i].figures[j].accelerationY = 0;
            gBattleFigures[i].figures[j].motionDuration = 0;
            gBattleFigures[i].figures[j].motionFrame = 0;
            gBattleFigures[i].figures[j].willBeDestroyed = 0;
            gBattleFigures[i].figures[j].shotsFired = 0;
            gBattleFigures[i].figures[j].destructionTimer = 0;
            gBattleFigures[i].figures[j].destructionEffectIndex = 0;
            gBattleFigureMoving[i][j] = 0;
            gBattleFigures[i].figures[j].spriteTask = NO_TASK;
            gBattleHitSchedule[i].hitSpriteTasks[j] = NO_TASK;
            gBattleHitSchedule[i].effectKinds[j] = 0;
            gBattleHitSchedule[i].groupTimes[j] = BATTLE_NO_ENTRY;
            gBattleImpacts[i].tasks[j] = NO_TASK;
            gBattleFire[i].muzzleFlashTasks[j] = NO_TASK;
            gBattleMoveEffects[i].spriteTasks[j] = BATTLE_NO_SPRITE_TASK;
            gBattleProjectiles[i].spriteTasks[j] = BATTLE_NO_SPRITE_TASK;
            gBattleMoveEffects[i].switchAnimation[j] = 0;
            gBattleExtraSpriteTasks[i][j] = NO_TASK;
            gBattleFigureEffectTasks[i][j] = NO_TASK;
            gBattleFire[i].fireTimes[j] = BATTLE_NO_ENTRY;
            gBattleImpacts[i].impactTimes[j] = BATTLE_NO_ENTRY;
        }
    }

    for (i = 0; i < BATTLE_TILEMAP_ENTRY_COUNT; i++)
        gBattleTilemapBuffer[i] = BATTLE_BLANK_TILE;

    if (!gBattleStateFlags.isStaged)
    {
        for (i = 0; i < BATTLE_TILEMAP_ENTRY_COUNT; i++)
        {
            gBg0TilemapStaging[i] = BATTLE_BLANK_TILE_BG0;
            gBg1TilemapStaging[i] = BATTLE_BLANK_TILE;
        }
        {
            vu32 zeroSource = 0;
            CpuFastSet((void *)&zeroSource, (void *)BATTLE_VRAM_BASE, BATTLE_FILL_32K);
        }
    }
    {
        vu32 zeroSource = 0;
        CpuFastSet((void *)&zeroSource, (void *)BATTLE_VRAM_BG1_BASE, BATTLE_FILL_32K);
    }
    {
        vu32 zeroSource = 0;
        CpuFastSet((void *)&zeroSource, (void *)BATTLE_EWRAM_BASE, BATTLE_FILL_32K);
    }
    ResetSpriteAnimations();
    CpuFastSet(gBg0TilemapStaging, (void *)BATTLE_BG0_TILEMAP_VRAM, BATTLE_TILEMAP_TRANSFER_SIZE);
    CpuFastSet(gBg1TilemapStaging, (void *)BATTLE_BG1_TILEMAP_VRAM, BATTLE_TILEMAP_TRANSFER_SIZE);
}

/* Sets to zero the settings of both combat sides, the attacking side and the combat weather. */
void ClearBattleSides(void)
{
    s16 *field;
    s32 index;
    s32 nextSide;
    s16 *side;
    u16 zero;

    index = 0;
    do
    {
        side = (s16 *)((u8 *)gBattleSides + (index << 4));
        nextSide = index + 1;
        index = 7;
        field = side;
        field = (s16 *)((u8 *)field + 0xE);
        do
        {
            *field = 0;
            field = (s16 *)((u8 *)field - 2);
            index -= 1;
        } while (index >= 0);

        index = nextSide;
    } while (index <= 1);

    zero = 0;
    gBattleAttackerSide = zero;
    gBattleWeather = zero;
}

/* Enables interrupts and allows the vertical blank and timer 0 interrupts. */
void EnableVBlankAndTimerInterrupts(void)
{
    REG_IME = 1;
    REG_IE |= IRQ_VBLANK;
    REG_IE |= IRQ_TIMER0;
    REG_DISPSTAT = BATTLE_DISPSTAT_VBLANK_IRQ;
}

/* Reads the key input register and copies the held and newly pressed keys for the combat screen. */
void ReadBattleKeys(void)
{
    REG_KEYINPUT;
    gBattleKeysPressed = gKeyStates[BATTLE_KEY_STATE_INDEX].pressed;
    gBattleKeysHeld = gKeyStates[BATTLE_KEY_STATE_INDEX].held;
}

/*
 * Moves the cursor of the combat test menu: up and down through nine rows with wraparound, left or
 * right to change side.
 */
void MoveBattleDebugCursor(void)
{
    if (KEY_UP & gBattleKeysPressed)
    {
        if (gBattleDebugCursorRow == 0)
        {
            gBattleDebugCursorRow = BATTLE_DEBUG_ROW_COUNT - 1;
        }
        else
        {
            gBattleDebugCursorRow--;
        }
    }
    if (KEY_DOWN & gBattleKeysPressed)
    {
        if (gBattleDebugCursorRow == BATTLE_DEBUG_ROW_COUNT - 1)
        {
            gBattleDebugCursorRow = 0;
        }
        else
        {
            gBattleDebugCursorRow++;
        }
    }
    if ((KEY_LEFT | KEY_RIGHT) & gBattleKeysPressed)
    {
        gBattleDebugCursorSide ^= 1;
    }
}
