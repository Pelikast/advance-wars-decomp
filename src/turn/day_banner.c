/*
 * Day banner shown at the start of a turn: loads the DAY letters and the digits of the day, spins
 * them into place, fades the banner behind them and removes it before the turn begins.
 */

#include "system.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "ai.h"

#define DAY_LETTER_TILE_BASE 0x14D
#define DAY_LETTER_TILE_MASK 0x3FF
#define DAY_LETTER_TILE_SIZE 0x200
#define DAY_LETTER_VRAM      0x060129A0
#define DAY_LETTER_PALETTE   3

/* Attributes of one sprite of the day banner. */
struct DayLetterAttributes
{
    u32 attr0And1;
    u32 attr2AndAffine; /* low 10 bits: tile number; bits 12-15: palette */
};

extern u8 gDayBannerFadeScript[];
extern u16 gDayBannerPalettes[];
extern u8 gDayBannerScript[];
extern u16 gDayBannerTilemap[];
extern u8 gDayBannerTiles[];
extern u16 gDayLetterPalette[];
extern u8 gDayLetterScript[];
extern u8 gDayLetterTiles[];

#define DAY_BANNER_FADE_DIVISOR          4
#define DAY_BANNER_BLEND_HALF            8
#define DAY_BANNER_BLEND_FULL            16
#define DAY_BANNER_FADE_DURATION         32
#define DAY_LETTER_SCALE_STEP            0x10
#define DAY_LETTER_SPIN_STEP             2
#define DAY_LETTER_REST_ANIMATION        1
#define DAY_LETTER_DOUBLE_SCALE          0x200
#define DAY_LETTER_START_ANGLE           0x20
#define DAY_LETTER_TILE_STEP             0x10
#define DAY_LETTER_PALETTE_SHIFT         12
#define DAY_LETTER_ATTR2_PALETTE_MASK    0xFFFF0FFF
#define DAY_LETTER_ATTR2_TILE_MASK       0xFFFFFC00
#define DAY_LETTER_D                     10
#define DAY_LETTER_A                     11
#define DAY_LETTER_Y                     12
#define DAY_DECIMAL_BASE                 10U
#define DAY_BANNER_LETTER_SPACING        0x18
#define DAY_BANNER_DAY_GAP               0x10
#define DAY_BANNER_Y                     0x50
#define DAY_BANNER_TILEMAP_WIDTH         0x100
#define DAY_BANNER_FIXED_LETTERS         3
#define DAY_BANNER_LAST_DIGIT_SLOT       5
#define DAY_BANNER_PALETTE_SIZE          0x20
#define DAY_BANNER_TILES_SIZE            0xC0
#define DAY_BANNER_LETTER_PALETTE_OFFSET 0x260
#define DAY_BANNER_ARMY_PALETTE_OFFSET   0x120
#define DAY_BANNER_TILES_VRAM            0x06003E00
#define DAY_BANNER_TILEMAP_ATTR          0x91F0
#define DAY_MAX_SINGLE_DIGIT             9
#define DAY_MAX_TWO_DIGITS               99
#define DAY_BANNER_LETTER_INTERVAL       5
#define DAY_BANNER_FRAME_0               0
#define DAY_BANNER_FRAME_5               DAY_BANNER_LETTER_INTERVAL
#define DAY_BANNER_FRAME_10              (DAY_BANNER_LETTER_INTERVAL * 2)
#define DAY_BANNER_FRAME_15              (DAY_BANNER_LETTER_INTERVAL * 3)
#define DAY_BANNER_FRAME_20              (DAY_BANNER_LETTER_INTERVAL * 4)
#define DAY_BANNER_FRAME_25              (DAY_BANNER_LETTER_INTERVAL * 5)
#define DAY_BANNER_END_FRAME             70

/*
 * Task update that blends in the banner behind the DAY text, up to half strength, over about 32
 * frames.
 */
void FadeInDayBanner(void)
{
    gBlendWeightA = gTasks[gCurrentTask].work.dayBanner.timer / DAY_BANNER_FADE_DIVISOR;
    gBlendWeightB =
        DAY_BANNER_BLEND_FULL - gTasks[gCurrentTask].work.dayBanner.timer / DAY_BANNER_FADE_DIVISOR;
    if (++gTasks[gCurrentTask].work.dayBanner.timer > DAY_BANNER_FADE_DURATION)
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Task update that blends out the banner behind the DAY text, from half strength to invisible,
 * over about 32 frames.
 */
void FadeOutDayBanner(void)
{
    gBlendWeightA =
        DAY_BANNER_BLEND_HALF - gTasks[gCurrentTask].work.dayBanner.timer / DAY_BANNER_FADE_DIVISOR;
    gBlendWeightB =
        gTasks[gCurrentTask].work.dayBanner.timer / DAY_BANNER_FADE_DIVISOR + DAY_BANNER_BLEND_HALF;
    if (++gTasks[gCurrentTask].work.dayBanner.timer > DAY_BANNER_FADE_DURATION)
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Empty function referenced by the fade script of the day banner, between the fade in and the fade
 * out.
 */
void DayBannerStub(void)
{
}

/*
 * Task update for one letter or digit of the day banner: shrinks it from double to normal size
 * while it rotates into place, then switches to its resting animation.
 */
void SpinInDayLetter(void)
{
    s32 spriteValue;
    s16 remainingAngle;

    spriteValue = GetSpriteTaskScaleX(gCurrentTask);
    SetSpriteTaskScaleX(gCurrentTask, spriteValue - DAY_LETTER_SCALE_STEP);
    spriteValue = GetSpriteTaskScaleY(gCurrentTask);
    SetSpriteTaskScaleY(gCurrentTask, spriteValue - DAY_LETTER_SCALE_STEP);
    spriteValue = GetSpriteTaskAngle(gCurrentTask);
    remainingAngle = spriteValue - DAY_LETTER_SPIN_STEP;
    SetSpriteTaskAngle(gCurrentTask, remainingAngle);
    if (remainingAngle == 0)
    {
        DisableSpriteTaskDoubleSize(gCurrentTask);
        SetSpriteTaskAnimation(gCurrentTask, DAY_LETTER_REST_ANIMATION);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Task update that halves the width of a day banner letter each frame and ends its task when it is
 * almost gone.
 */
void ShrinkOutDayLetter(void)
{
    s16 scaleX;

    scaleX = GetSpriteTaskScaleX(gCurrentTask);
    scaleX -= scaleX / 2;
    if (scaleX <= 4)
    {
        SetSpriteTaskScaleX(gCurrentTask, 1);
        EndTask(gCurrentTask);
    }
    else
    {
        SetSpriteTaskScaleX(gCurrentTask, scaleX);
    }
}

/*
 * Creates one letter or digit sprite of the day banner at (x, y), using the tiles at tileOffset,
 * at double size and rotated, ready to spin into place.
 */
void CreateDayLetterSprite(u16 x, u16 y, u16 tileOffset)
{
    s8 sprite;
    struct DayLetterAttributes oldAttributes;
    struct DayLetterAttributes attributes;
    u32 tile;

    sprite = CreateSpriteTaskFromSet(gDayLetterScript, 0, &gLargeSpriteAnimations, 0, 0);
    GetSpriteTaskAttributes((s32 *)&oldAttributes, sprite);
    attributes = oldAttributes;
    attributes.attr2AndAffine = (DAY_LETTER_ATTR2_PALETTE_MASK & attributes.attr2AndAffine)
                                | (DAY_LETTER_PALETTE << DAY_LETTER_PALETTE_SHIFT);
    tile = (tileOffset + DAY_LETTER_TILE_BASE) & DAY_LETTER_TILE_MASK;
    attributes.attr2AndAffine = (attributes.attr2AndAffine & DAY_LETTER_ATTR2_TILE_MASK) | tile;
    ((void (*)(s16, struct DayLetterAttributes))SetSpriteTaskAttributes)(sprite, attributes);
    SetSpriteTaskPosition(sprite, x, y);
    EnableSpriteTaskTransform(sprite);
    EnableSpriteTaskDoubleSize(sprite);
    SetSpriteTaskScaleX(sprite, DAY_LETTER_DOUBLE_SCALE);
    SetSpriteTaskScaleY(sprite, DAY_LETTER_DOUBLE_SCALE);
    SetSpriteTaskAngle(sprite, DAY_LETTER_START_ANGLE);
}

/*
 * Creates the letters D, A, Y and the digits of the current day one after another, every 5 frames;
 * A, B or Start skips the banner.
 */
void UpdateDayBanner(struct Task *task)
{
    s16 frame;

    if ((KEY_A | KEY_B | KEY_START) & gKeyState->pressed)
    {
        EndTaskByScript(gDayLetterScript);
        EndTaskByScript(gDayLetterScript);
        EndTaskByScript(gDayLetterScript);
        EndTaskByScript(gDayLetterScript);
        EndTaskByScript(gDayLetterScript);
        EndTaskByScript(gDayLetterScript);
        EndTaskByScript(gDayBannerFadeScript);
        gScriptCancelRequested = 1;
        task->updateFunction = 0;
        return;
    }
    frame = task->work.dayBanner.timer;
    switch ((u32)frame)
    {
    case DAY_BANNER_FRAME_15:
        task->work.dayBanner.x = (u16)(task->work.dayBanner.x + DAY_BANNER_DAY_GAP);
        if ((u32)gCurrentDay > DAY_MAX_TWO_DIGITS)
        {
        case DAY_BANNER_FRAME_20:
            if ((u32)gCurrentDay > DAY_MAX_SINGLE_DIGIT)
            {
            case DAY_BANNER_FRAME_0:
            case DAY_BANNER_FRAME_5:
            case DAY_BANNER_FRAME_10:
            case DAY_BANNER_FRAME_25:
                CreateDayLetterSprite(task->work.dayBanner.x, DAY_BANNER_Y,
                                      (u16)(((s16)task->work.dayBanner.timer / DAY_BANNER_LETTER_INTERVAL)
                                            * DAY_LETTER_TILE_STEP));
                task->work.dayBanner.x = (u16)(task->work.dayBanner.x + DAY_BANNER_LETTER_SPACING);
            }
        }
        break;
    case DAY_BANNER_END_FRAME:
        task->updateFunction = 0;
        break;
    }
    task->work.dayBanner.timer = (s16)((u16)task->work.dayBanner.timer + 1);
}

/*
 * Queues the copy of the tiles of the character characterNumber (0-9 digits, 10 D, 11 A, 12 Y)
 * into the sprite tile slot slotNumber of the day banner.
 */
void LoadDayLetterTiles(s32 characterNumber, s32 slotNumber)
{
    u32 characterShifted;
    u32 slotShifted;
    u32 characterOffset;

    characterShifted = (u32)(characterNumber << 16);
    slotShifted = (u32)(slotNumber << 16);
    characterOffset = characterShifted;
    QueueCopy((characterOffset >> 7) + gDayLetterTiles, (void *)((slotShifted >> 7) + DAY_LETTER_VRAM),
              DAY_LETTER_TILE_SIZE);
}

/*
 * Loads the letters, digits, background and army colours of the day banner, draws its background
 * and computes the x position that centres the text.
 */
void InitDayBanner(struct Task *task)
{
    s32 digitCount;
    u16 day;
    u16 slot;

    day = gCurrentDay;
    slot = DAY_BANNER_LAST_DIGIT_SLOT;
    do
    {
        LoadDayLetterTiles((u16)(day % DAY_DECIMAL_BASE), slot);
        slot -= 1;
        day = (u16)(day / DAY_DECIMAL_BASE);
    } while (day != 0);
    LoadDayLetterTiles(DAY_LETTER_D, 0);
    LoadDayLetterTiles(DAY_LETTER_A, 1);
    LoadDayLetterTiles(DAY_LETTER_Y, 2);
    LoadPalette(gDayLetterPalette, DAY_BANNER_LETTER_PALETTE_OFFSET, DAY_BANNER_PALETTE_SIZE);
    QueueCopy(gDayBannerTiles, (void *)DAY_BANNER_TILES_VRAM, DAY_BANNER_TILES_SIZE);
    LoadPalette(((gPlayers[gActivePlayer].army - 1) << 5) + (u8 *)gDayBannerPalettes,
                DAY_BANNER_ARMY_PALETTE_OFFSET, DAY_BANNER_PALETTE_SIZE);
    DrawTilemapRect(gBg0TilemapBuffer, gDayBannerTilemap, 0, 7, DAY_BANNER_TILEMAP_ATTR);
    RequestBg0TilemapUpdate();
    SetDayBannerLayers();
    digitCount = 1;
    if ((u32)gCurrentDay > DAY_MAX_SINGLE_DIGIT)
        digitCount = 2;
    if ((u32)gCurrentDay > DAY_MAX_TWO_DIGITS)
        digitCount = 3;
    task->work.dayBanner.x = (s16)((DAY_BANNER_TILEMAP_WIDTH
                                    - ((digitCount + DAY_BANNER_FIXED_LETTERS) * DAY_BANNER_LETTER_SPACING))
                                   >> 1);
}

/* Clears background 0 and restores the usual layer settings after the day banner. */
void ClearDayBanner(void)
{
    ClearBg0TilemapBuffer();
    RequestBg0TilemapUpdate();
    SetDefaultLayers();
}

/* Loads the window tiles and colours for the player in turn. */
void LoadActivePlayerWindowGraphics(void)
{
    LoadWindowGraphics(gActivePlayer);
}

/* Starts the task that shows the DAY banner at the beginning of a turn. */
void StartDayBanner(void)
{
    CreateTask(gDayBannerScript, 0);
}
