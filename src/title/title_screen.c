/*
 * Title screen: bitmap and palette setup, logo animation, pulsing "Press Start"
 * prompt, and the transition to the pressed-start script or the opening.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "link.h"
#include "title.h"
#include "sound.h"
#include "misc.h"
#include "lib.h"

#define TITLE_SOUND_START_PRESSED 0x71
#define TITLE_SOUND_LOGO_IMPACT   0x78
#define TITLE_SOUND_LOGO_FLASH    0x79
#define TITLE_MUSIC               0xE0

#define TITLE_INPUT_TIME_LIMIT      0x3FC
#define TITLE_FADE_STEPS            0x3F
#define TITLE_LOGO_START_COUNTER    0xA
#define TITLE_FADE_OUT_TIME         0x20
#define TITLE_LOGO_FLASH_FADE_TIME  0x20
#define TITLE_LOGO_FLASH_MUSIC_TIME 0xAD

#define TITLE_BLEND_EFFECT_TRANSLUCENT 1
#define TITLE_BLEND_WEIGHT_MAX         0x10
#define TITLE_BLEND_TRIANGLE_MASK      0x3F
#define TITLE_BLEND_TRIANGLE_PEAK      0x1F
#define TITLE_BLEND_TRIANGLE_PERIOD    0x40

#define TITLE_SPRITE_PALETTE_OFFSET         0x200
#define TITLE_SPRITE_PALETTE_SIZE           0xC0
#define TITLE_BG_PALETTE_SIZE               0x200
#define TITLE_PRESS_START_PALETTE_OFFSET    0x2C0
#define TITLE_PRESS_START_PALETTE_SIZE      0x20
#define TITLE_PRESS_START_CYCLE_MASK        0xF
#define TITLE_PRESS_START_CYCLE_PERIOD_MASK 3
#define TITLE_PRESS_START_ENTRY_SIZE        2

#define TITLE_DECOMPRESS_BUFFER 0x02000000
#define TITLE_DMA3_BASE         0x040000D4
#define TITLE_BG_DMA_CONTROL    0x80002580
#define TITLE_BG_TOP_VRAM       0x06000000
#define TITLE_BG_BOTTOM_VRAM    0x06004B00
#define TITLE_SPRITE_TILES_VRAM 0x06014000

#define TITLE_DISPLAY_VIDEO_MODE_MASK         0x07
#define TITLE_DISPLAY_MODE_4                  4
#define TITLE_DISPLAY_BITMAP_FRAME_BIT        0x10
#define TITLE_DISPLAY_SHOW_SPRITES_BIT        0x10
#define TITLE_DISPLAY_SHOW_BG3_BIT            8
#define TITLE_DISPLAY_LINEAR_SPRITES_BIT      0x40
#define TITLE_DISPLAY_FORCED_BLANK_CLEAR_MASK 0x7F

#define TITLE_LOGO_EXTRA_X 0x37
#define TITLE_LOGO_EXTRA_Y 0x2C
#define TITLE_LOGO_X       8
#define TITLE_LOGO_Y       8
#define TITLE_COPYRIGHT_X  0x38
#define TITLE_COPYRIGHT_Y  0x8C

#define TITLE_PRESS_START_SPRITE_X 0x4B
#define TITLE_PRESS_START_SPRITE_Y 0x6B
#define TITLE_PRESS_START_BAR_X    0x38
#define TITLE_PRESS_START_BAR_Y    0x6F

#define TITLE_SPRITE_X_WRAP 0x200
#define TITLE_SPRITE_Y_WRAP 0x100
#define TITLE_SPRITE_X_MASK 0x1FF
#define TITLE_SPRITE_Y_MASK 0xFF

#define TITLE_LOGO_START_Y            0x20
#define TITLE_LOGO_SLIDE_TIME         0x3C
#define TITLE_LOGO_FINAL_X            0x800
#define TITLE_LOGO_FINAL_X_LIMIT      0x7FF
#define TITLE_LOGO_FINAL_Y            8
#define TITLE_LOGO_FINAL_Y_LIMIT      7
#define TITLE_LOGO_LEFT_START_X       0xFFFF1800
#define TITLE_LOGO_LEFT_START_SPEED   0x1000
#define TITLE_LOGO_LEFT_ACCELERATION  0x100
#define TITLE_LOGO_RIGHT_START_X      0xF000
#define TITLE_LOGO_RIGHT_START_SPEED  0xFFFFF000
#define TITLE_LOGO_RIGHT_ACCELERATION 0xFFFFFF00
#define TITLE_LOGO_BOUNCE_DIVISOR     6
#define TITLE_LOGO_EXTRA_X_OFFSET     0x237
#define TITLE_LOGO_EXTRA_Y_OFFSET     0x12A
#define TITLE_FIXED_POINT_SHIFT       8

/* Command of a scripted task: opcode, immediate value and pointer accepted by some opcodes. */
struct TitleScriptCommand
{
    s16 opcode;
    s16 dataImm;
    const void *dataPtr;
};

extern struct TitleScriptCommand gPressStartPromptScript[];
extern struct TitleScriptCommand gTitleStartPressedScript[];
extern struct TitleScriptCommand gTitleLogoLeftPartScript[];
extern struct TitleScriptCommand gTitleLogoRightPartScript[];
extern struct TitleScriptCommand gTitleScreenScript[];

extern u8 gPressStartColorBarSprite[];
extern u8 gPressStartCycleColors[];
extern u8 gPressStartSprite[];
extern u8 gTitleBackgroundBottomBitmap[];
extern u8 gTitleBackgroundPalette[];
extern u8 gTitleBackgroundTopBitmap[];
extern u8 gTitleCopyrightSprite[];
extern u8 gTitleLogoLeftPartSprite[];
extern u8 gTitleLogoRightPartExtraSprite[];
extern u8 gTitleLogoRightPartSprite[];
extern u8 gTitleSpritePalettes[];
extern u8 gTitleSpriteTiles[];

/* Sprite attribute word of a title image: tile 0x200, the first title sprite tile, and a palette. */
#define TITLE_SPRITE_TILE_BASE     0x200
#define TITLE_PALETTE_SHIFT        12
#define TITLE_SPRITE_ATTR(palette) (TITLE_SPRITE_TILE_BASE | ((palette) << TITLE_PALETTE_SHIFT))

/* Palettes faded when the title logo flashes. */
#define TITLE_LOGO_FLASH_PALETTES 0x11

/* Sprite palettes of the title screen images. */
enum
{
    TITLE_PALETTE_LOGO_EXTRA = 0,
    TITLE_PALETTE_LOGO_RIGHT = 1,
    TITLE_PALETTE_PROMPT = 2,
    TITLE_PALETTE_LOGO_LEFT = 3,
    TITLE_PALETTE_COLOR_BAR = 6
};

/*
 * Per-frame step of the title screen task: counts down the idle timer and moves on
 * when it runs out, or closes the link and switches to the start-pressed script when A or Start is
 * pressed.
 */
void WaitForTitleScreenInput(struct Task *task)
{
    u32 idleTimer;

    if (((u8 (*)(void))AdvanceRandomOnTitleScreen)() != 1)
    {
        idleTimer = task->work.title.timer - 1;
        task->work.title.timer = idleTimer;
        if ((s32)(idleTimer << 16) < 0)
        {
            FindTaskPointerByScript(&gPressStartPromptScript)->work.title.flag = 0;
            ClearTaskUpdateFunction(gCurrentTask);
            FadeOutMusic();
        }
        if (((s32)(s16)task->work.title.timer <= TITLE_INPUT_TIME_LIMIT)
            && ((KEY_A | KEY_START) & gKeyState->pressed))
        {
            PlaySoundEffect(TITLE_SOUND_START_PRESSED);
            CloseLink();
            SetTaskScript(task, &gTitleStartPressedScript);
            FadeOutMusic();
        }
    }
}

/*
 * Starts fading all palettes to black after the title screen has been left idle.
 */
void StartTitleScreenFadeOut(struct Task *task)
{
    ((s32 (*)(s32))StartScreenFadeFromNormal)(-1);
    task->work.title.counter = TITLE_FADE_OUT_TIME;
}

/*
 * Advances the title screen fade out every other frame and restarts the opening sequence when it
 * is finished.
 */
void FadeOutTitleScreenToOpening(struct Task *task)
{
    u32 counter;

    if (!(gFrameCounter & 1))
    {
        ApplyPaletteFades();
        RequestPaletteUpdate();
        counter = task->work.title.counter - 1;
        task->work.title.counter = counter;
        if ((counter << 16) == 0)
        {
            ResetTasks();
            StartOpening_Opening();
        }
    }
}

/*
 * Sets up the bitmap display, loads the title screen palettes, background and sprite tiles, and
 * starts a fade from white.
 */
void InitTitleScreen(struct Task *task)
{
    u32 buffer;
    u8 *dispCnt;
    int display;
    u8 mode;
    u32 sprites;
    u32 ctrl;
    volatile u32 *dma;

    buffer = TITLE_DECOMPRESS_BUFFER;
    dispCnt = (u8 *)&gDispCnt;
    display = ~TITLE_DISPLAY_VIDEO_MODE_MASK & dispCnt[0];
    mode = TITLE_DISPLAY_MODE_4;
    display = (display | mode) & ~TITLE_DISPLAY_BITMAP_FRAME_BIT;
    sprites = TITLE_DISPLAY_SHOW_SPRITES_BIT;
    dispCnt[1] = (sprites | dispCnt[1]) | mode | TITLE_DISPLAY_SHOW_BG3_BIT;
    dispCnt[0] = (display | TITLE_DISPLAY_LINEAR_SPRITES_BIT) & TITLE_DISPLAY_FORCED_BLANK_CLEAR_MASK;

    ResetWindowRegisters();
    ResetBlendRegisters();
    ResetBgAffine();
    LoadPalette(&gTitleSpritePalettes, TITLE_SPRITE_PALETTE_OFFSET, TITLE_SPRITE_PALETTE_SIZE);
    LoadPalette(&gTitleBackgroundPalette, 0, TITLE_BG_PALETTE_SIZE);
    StartAllPaletteFadesFromWhite(-1);
    ApplyPaletteFades();
    RequestPaletteUpdate();
    task->work.title.counter = TITLE_FADE_STEPS;

    LZ77UnCompWram(&gTitleBackgroundTopBitmap, buffer);
    dma = (volatile u32 *)TITLE_DMA3_BASE;
    dma[0] = buffer;
    dma[1] = TITLE_BG_TOP_VRAM;
    ctrl = TITLE_BG_DMA_CONTROL;
    dma[2] = ctrl;
    dma[2];

    LZ77UnCompWram(&gTitleBackgroundBottomBitmap, buffer);
    dma[0] = buffer;
    dma[1] = TITLE_BG_BOTTOM_VRAM;
    dma[2] = ctrl;
    LoadTitleSpriteTiles(dma[2]);

    FadeOutMusic();
    ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Per-frame step of the title screen: advances the fade from white, starts the two logo animations
 * near its end, and draws the line at the bottom.
 */
void UpdateTitleScreen(struct Task *task)
{
    if ((s32)(s16)task->work.title.counter >= 0)
    {
        if (1 & task->work.title.counter)
        {
            ApplyPaletteFades();
            RequestPaletteUpdate();
        }
        task->work.title.counter = (u16)(task->work.title.counter - 1);
    }
    if (task->work.title.counter == TITLE_LOGO_START_COUNTER)
    {
        CreateTask(&gTitleLogoLeftPartScript, 3);
        CreateTask(&gTitleLogoRightPartScript, 2);
    }
    DrawTitleCopyright();
}

/* Marks the screen as visible and starts the title screen task. */
void StartTitleScreen(void)
{
    gIsScreenHidden = 0;
    CreateTask(&gTitleScreenScript, 1);
}

/* Returns true if the title screen task is running; no caller is known. */
u8 IsTitleScreenActive(void)
{
    return FindTaskByScript((s32)gTitleScreenScript) != -1;
}

/*
 * Draws all the parts of the title logo at fixed positions, unless the debug shortcut task is
 * running; no caller is known.
 */
void DrawTitleLogo(void)
{
    if ((IsDebugShortcutTaskRunning() << 0x18) == 0)
    {
        DrawSprite(TITLE_LOGO_EXTRA_X, TITLE_LOGO_EXTRA_Y, &gTitleLogoRightPartExtraSprite,
                   TITLE_SPRITE_ATTR(TITLE_PALETTE_LOGO_EXTRA));
        DrawSprite(TITLE_LOGO_X, TITLE_LOGO_Y, &gTitleLogoRightPartSprite,
                   TITLE_SPRITE_ATTR(TITLE_PALETTE_LOGO_RIGHT));
        DrawSprite(TITLE_LOGO_X, TITLE_LOGO_Y, &gTitleLogoLeftPartSprite,
                   TITLE_SPRITE_ATTR(TITLE_PALETTE_LOGO_LEFT));
    }
}

/*
 * Draws the 128-pixel wide line of sprites centred at the bottom of the title screen, most likely
 * the copyright notice.
 */
void DrawTitleCopyright(void)
{
    DrawSprite(TITLE_COPYRIGHT_X, TITLE_COPYRIGHT_Y, &gTitleCopyrightSprite,
               TITLE_SPRITE_ATTR(TITLE_PALETTE_PROMPT));
}

/* Decompresses the title screen sprite tiles and queues their copy to video memory. */
void LoadTitleSpriteTiles(u32 unused)
{
    u32 buffer;
    u32 size;

    buffer = TITLE_DECOMPRESS_BUFFER;
    size = GetDecompressedSize((u32 *)&gTitleSpriteTiles);
    LZ77UnCompWram((s32 *)&gTitleSpriteTiles, buffer);
    QueueCopy(buffer, TITLE_SPRITE_TILES_VRAM, (u16)size);
}

/*
 * Sets up color blending for the pulsing prompt of the title screen, turns its colour cycling on
 * and resets the counters of its task.
 */
void InitPressStartPrompt(struct Task *task)
{
    gBlendCnt.effect = TITLE_BLEND_EFFECT_TRANSLUCENT;
    gBlendCnt.firstTargetBg0 = 0;
    gBlendCnt.firstTargetBg1 = 0;
    gBlendCnt.firstTargetBg2 = 0;
    gBlendCnt.firstTargetBg3 = 0;
    gBlendCnt.firstTargetSprites = 0;

    gBlendCnt.secondTargetBg0 = 1;
    gBlendCnt.secondTargetBg1 = 1;
    gBlendCnt.secondTargetBg2 = 1;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendCnt.secondTargetSprites = 0;

    gBlendWeightA = 0;
    gBlendWeightB = TITLE_BLEND_WEIGHT_MAX;
    {
        s16 zero = 0;
        task->work.title.flag = 1;
        task->work.title.timer = zero;
        task->work.title.counter = zero;
    }
}

/*
 * Per-frame step of the title screen prompt: cycles its palette while colour cycling is on, pulses
 * its transparency and draws its two sprites.
 */
void UpdatePressStartPrompt(struct Task *task)
{
    u16 timer;
    s16 counter;
    s32 blendLevel;
    int sign;

    timer = task->work.title.timer;
    task->work.title.timer = (u16)(timer - 1);
    if ((!((((s32)(timer << 16)) >> 16) & TITLE_PRESS_START_CYCLE_PERIOD_MASK))
        && (task->work.title.flag != 0))
    {
        LoadPalette(
            (((((s32)(timer << 16)) >> 18) & TITLE_PRESS_START_CYCLE_MASK) * TITLE_PRESS_START_ENTRY_SIZE)
                + gPressStartCycleColors,
            TITLE_PRESS_START_PALETTE_OFFSET, TITLE_PRESS_START_PALETTE_SIZE);
    }
    task->work.title.counter = (u16)(task->work.title.counter + 1);
    counter = (s16)task->work.title.counter;
    sign = ((u32)counter) >> 0x1F;
    blendLevel = ((((s32)counter) + sign) >> 1) & TITLE_BLEND_TRIANGLE_MASK;
    if (blendLevel > TITLE_BLEND_TRIANGLE_PEAK)
    {
        blendLevel = TITLE_BLEND_TRIANGLE_PERIOD - blendLevel;
    }
    if (blendLevel > TITLE_BLEND_WEIGHT_MAX)
    {
        blendLevel = TITLE_BLEND_WEIGHT_MAX;
    }
    gBlendWeightA = (s16)blendLevel;
    gBlendWeightB = TITLE_BLEND_WEIGHT_MAX - blendLevel;
    DrawSprite(TITLE_PRESS_START_SPRITE_X, TITLE_PRESS_START_SPRITE_Y, (s32 *)&gPressStartSprite,
               TITLE_SPRITE_ATTR(TITLE_PALETTE_PROMPT));
    DrawSprite(TITLE_PRESS_START_BAR_X, TITLE_PRESS_START_BAR_Y, (s32 *)&gPressStartColorBarSprite,
               TITLE_SPRITE_ATTR(TITLE_PALETTE_COLOR_BAR));
}

/*
 * Places the first logo part off the left edge of the screen with its starting speed,
 * acceleration and a 60-frame timer.
 */
void InitTitleLogoLeftPart(struct Task *task)
{
    task->work.title.y = TITLE_LOGO_START_Y;
    task->work.title.xFixed = TITLE_LOGO_LEFT_START_X;
    task->work.title.xVelocity = TITLE_LOGO_LEFT_START_SPEED;
    task->work.title.xAcceleration = TITLE_LOGO_LEFT_ACCELERATION;
    task->work.title.counter = TITLE_LOGO_SLIDE_TIME;
}

/*
 * Moves the first logo part in from the left with a small bounce at its final column, until its
 * timer runs out.
 */
void SlideInTitleLogoLeftPart(struct Task *task)
{
    s32 velocity;
    s32 position;
    s32 x;
    s32 y;
    u32 counter;

    velocity = task->work.title.xVelocity + task->work.title.xAcceleration;
    task->work.title.xVelocity = velocity;
    position = task->work.title.xFixed + velocity;
    task->work.title.xFixed = position;
    if (position > TITLE_LOGO_FINAL_X_LIMIT)
    {
        task->work.title.xFixed = TITLE_LOGO_FINAL_X;
        task->work.title.xVelocity = -velocity / TITLE_LOGO_BOUNCE_DIVISOR;
    }
    x = task->work.title.xFixed >> TITLE_FIXED_POINT_SHIFT;
    y = task->work.title.y;
    DrawSprite((x + TITLE_SPRITE_X_WRAP) & TITLE_SPRITE_X_MASK,
               (y + TITLE_SPRITE_Y_WRAP) & TITLE_SPRITE_Y_MASK, (s32 *)&gTitleLogoLeftPartSprite,
               TITLE_SPRITE_ATTR(TITLE_PALETTE_LOGO_LEFT));
    counter = task->work.title.counter - 1;
    task->work.title.counter = counter;
    if ((s32)(counter << 16) < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Moves the first logo part up to its final height, one pixel every other frame, and keeps drawing
 * it.
 */
void RaiseTitleLogoLeftPart(struct Task *task)
{
    s32 x;
    s32 y;

    if (gFrameCounter & 1)
    {
        task->work.title.y = task->work.title.y - 1;
    }
    if (task->work.title.y <= TITLE_LOGO_FINAL_Y_LIMIT)
    {
        task->work.title.y = TITLE_LOGO_FINAL_Y;
    }
    x = task->work.title.xFixed >> TITLE_FIXED_POINT_SHIFT;
    y = task->work.title.y;
    DrawSprite((x + TITLE_SPRITE_X_WRAP) & TITLE_SPRITE_X_MASK,
               (y + TITLE_SPRITE_Y_WRAP) & TITLE_SPRITE_Y_MASK, &gTitleLogoLeftPartSprite,
               TITLE_SPRITE_ATTR(TITLE_PALETTE_LOGO_LEFT));
}

/*
 * Places the second logo part off the right edge of the screen with its starting speed,
 * acceleration and a 60-frame timer.
 */
void InitTitleLogoRightPart(struct Task *task)
{
    task->work.title.y = TITLE_LOGO_START_Y;
    task->work.title.xFixed = TITLE_LOGO_RIGHT_START_X;
    task->work.title.xVelocity = TITLE_LOGO_RIGHT_START_SPEED;
    task->work.title.xAcceleration = TITLE_LOGO_RIGHT_ACCELERATION;
    task->work.title.counter = TITLE_LOGO_SLIDE_TIME;
    task->work.title.flag = 0;
}

/*
 * Moves the second logo part in from the right with a small bounce, playing a sound at the first
 * impact, until its timer runs out.
 */
void SlideInTitleLogoRightPart(struct Task *task)
{
    s32 velocity;
    s32 position;
    s32 x;
    s32 y;
    u32 counter;

    velocity = task->work.title.xVelocity + task->work.title.xAcceleration;
    task->work.title.xVelocity = velocity;
    position = task->work.title.xFixed + velocity;
    task->work.title.xFixed = position;
    if (position <= TITLE_LOGO_FINAL_X)
    {
        task->work.title.xFixed = TITLE_LOGO_FINAL_X;
        task->work.title.xVelocity = -velocity / TITLE_LOGO_BOUNCE_DIVISOR;
        if (task->work.title.flag == 0)
        {
            PlaySoundEffect(TITLE_SOUND_LOGO_IMPACT);
            task->work.title.flag = 1;
        }
    }
    x = task->work.title.xFixed >> TITLE_FIXED_POINT_SHIFT;
    y = task->work.title.y;
    DrawSprite((x + TITLE_SPRITE_X_WRAP) & TITLE_SPRITE_X_MASK,
               (y + TITLE_SPRITE_Y_WRAP) & TITLE_SPRITE_Y_MASK, (s32 *)&gTitleLogoRightPartSprite,
               TITLE_SPRITE_ATTR(TITLE_PALETTE_LOGO_RIGHT));
    DrawSprite((x + TITLE_LOGO_EXTRA_X_OFFSET) & TITLE_SPRITE_X_MASK,
               (y + TITLE_LOGO_EXTRA_Y_OFFSET) & TITLE_SPRITE_Y_MASK, (s32 *)&gTitleLogoRightPartExtraSprite,
               TITLE_SPRITE_ATTR(TITLE_PALETTE_LOGO_EXTRA));
    counter = task->work.title.counter - 1;
    task->work.title.counter = counter;
    if ((s32)(counter << 16) < 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Moves the second logo part up to its final height, one pixel every other frame, then goes on to
 * the next step.
 */
void RaiseTitleLogoRightPart(struct Task *task)
{
    s32 x;
    s32 y;

    if (gFrameCounter & 1)
    {
        task->work.title.y = task->work.title.y - 1;
    }
    if (task->work.title.y <= TITLE_LOGO_FINAL_Y_LIMIT)
    {
        task->work.title.y = TITLE_LOGO_FINAL_Y;
        ClearTaskUpdateFunction(gCurrentTask);
    }
    x = task->work.title.xFixed >> TITLE_FIXED_POINT_SHIFT;
    y = task->work.title.y;
    DrawSprite((x + TITLE_SPRITE_X_WRAP) & TITLE_SPRITE_X_MASK,
               (y + TITLE_SPRITE_Y_WRAP) & TITLE_SPRITE_Y_MASK, (s32 *)&gTitleLogoRightPartSprite,
               TITLE_SPRITE_ATTR(TITLE_PALETTE_LOGO_RIGHT));
    DrawSprite((x + TITLE_LOGO_EXTRA_X_OFFSET) & TITLE_SPRITE_X_MASK,
               (y + TITLE_LOGO_EXTRA_Y_OFFSET) & TITLE_SPRITE_Y_MASK, (s32 *)&gTitleLogoRightPartExtraSprite,
               TITLE_SPRITE_ATTR(TITLE_PALETTE_LOGO_EXTRA));
}

/*
 * Turns the second logo part white, starts its fade back to normal colours, plays a sound and sets
 * a 173-frame timer for the music.
 */
void StartTitleLogoFlash(struct Task *task)
{
    s16 musicTimer; /* needed to match: the constant is loaded before the field address */

    task->work.title.counter = TITLE_LOGO_FLASH_FADE_TIME;
    musicTimer = TITLE_LOGO_FLASH_MUSIC_TIME;
    task->work.title.timer = musicTimer;
    ClearPaletteFades();
    StartPaletteFadeFromWhite(TITLE_LOGO_FLASH_PALETTES, -1);
    ApplyPaletteFades();
    RequestPaletteUpdate();
    PlaySoundEffect(TITLE_SOUND_LOGO_FLASH);
}

/*
 * Advances the fade of the logo flash, starts the title music when the timer runs out, and draws
 * the second logo part.
 */
void UpdateTitleLogoFlash(struct Task *task)
{
    s32 x;
    s32 y;
    u32 timer;

    if (!(gFrameCounter & 3) && (*(s16 *)&task->work.title.counter != 0))
    {
        ApplyPaletteFades();
        RequestPaletteUpdate();
        task->work.title.counter = task->work.title.counter - 1;
    }
    timer = task->work.title.timer - 1;
    task->work.title.timer = timer;
    if ((timer << 16) == 0)
    {
        PlayMusic(TITLE_MUSIC);
    }
    x = task->work.title.xFixed >> TITLE_FIXED_POINT_SHIFT;
    y = task->work.title.y;
    DrawSprite((x + TITLE_SPRITE_X_WRAP) & TITLE_SPRITE_X_MASK,
               (y + TITLE_SPRITE_Y_WRAP) & TITLE_SPRITE_Y_MASK, (s32 *)&gTitleLogoRightPartSprite,
               TITLE_SPRITE_ATTR(TITLE_PALETTE_LOGO_RIGHT));
    DrawSprite((x + TITLE_LOGO_EXTRA_X_OFFSET) & TITLE_SPRITE_X_MASK,
               (y + TITLE_LOGO_EXTRA_Y_OFFSET) & TITLE_SPRITE_Y_MASK, (s32 *)&gTitleLogoRightPartExtraSprite,
               TITLE_SPRITE_ATTR(TITLE_PALETTE_LOGO_EXTRA));
}
