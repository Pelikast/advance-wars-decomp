/*
 * Mission intro screen shown before a Field Training or Campaign mission: the mission banner
 * slides in, the title flips, the CO portrait slides in, and background 1 is blended
 * translucently over background 3 and the sprites.
 */

#include "system.h"
#include "co.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "ai.h"
#include "sound.h"

#define MISSION_INTRO_TIMER      200 /* frames before the intro can be skipped */
#define TITLE_FLIP_HALF_TURNS    10
#define TITLE_FLIP_MAX_SCALE     256
#define TITLE_FLIP_MIN_SCALE     (-256)
#define TITLE_FLIP_INITIAL_SPEED 2000
#define TITLE_FLIP_SPEED_DIVISOR 40

extern struct Task *gMissionIntroWork;

extern u8 gMissionIntroBackgrounds[];
extern u8 gMissionIntroBannerTiles[];
extern u16 gMissionIntroBannerSideTilemap[];
extern u16 gMissionIntroBannerTilemap[];
extern u8 gMissionIntroBannerPalette[];
extern u8 gMissionNumberTiles[];
extern u8 gMissionTitleAnimationSet[];
extern u8 gMissionTitleTaskScript[];
extern u8 gMissionIntroPortraitTaskScript[];
extern u8 gMissionIntroTaskScript[];
extern s32 gCampaignMissionTitleGraphics[];
extern s32 *gCampaignMissionTitleExtraGraphics;
extern s32 *gTrainingMissionTitleGraphics[];
extern s32 *gTrainingMissionTitleExtraGraphics[];

#define IDENTITY_SCALE 256

#define FIELD_TRAINING_MAP_OFFSET 0x74 /* mapNumber of the first Field Training mission */
#define BG1_SCROLL_OFFSCREEN      0xFF10
#define BG_TILEMAP_SIZE_64X32     (1 << 6) /* tilemapSize = 1: 64x32 tiles */
#define BG_TILEMAP_SIZE_MASK      0x3F

#define MISSION_TITLE_X         8
#define MISSION_TITLE_Y         0x4C
#define CO_PORTRAIT_START_X     0x50
#define CO_PORTRAIT_X_CENTER    0x80
#define CO_PORTRAIT_Y           8
#define CO_PORTRAIT_VRAM_OFFSET 0x60
#define CO_PORTRAIT_ATTRIBUTE   0xDC60

#define MUSIC_MISSION_INTRO 0xCF

#define BLEND_FIRST_TARGET_MASK     0x3F
#define BLEND_EFFECT_TRANSLUCENT    0x40 /* effect = 1 in bits 6 and 7 */
#define BLEND_FIRST_TARGET_BG1      0x02
#define BLEND_SECOND_TARGET_BG3     0x08
#define BLEND_SECOND_TARGET_SPRITES 0x10
#define BLEND_WEIGHT_A              0xA
#define BLEND_WEIGHT_B              8

/* Resets the count of half turns and sets the starting speed of the mission title flip. */
void InitMissionTitleFlip(void)
{
    struct Task *task = gMissionIntroWork;

    task->work.missionIntro.halfTurns = 0;
    task->work.missionIntro.flipSpeed = TITLE_FLIP_INITIAL_SPEED;
}

/*
 * Flips the mission title by swinging its vertical scale between 256 and -256, slowing down, and
 * stops after 10 half turns.
 */
void UpdateMissionTitleFlip(void)
{
    s16 speed;
    s16 scale;

    gMissionIntroWork->work.missionIntro.flipSpeed--;
    speed = gMissionIntroWork->work.missionIntro.flipSpeed / TITLE_FLIP_SPEED_DIVISOR;
    if (speed <= 0)
    {
        gMissionIntroWork->work.missionIntro.flipSpeed = 1;
        speed = 1;
    }
    scale = GetSpriteTaskScaleY(gCurrentTask);
    if ((gMissionIntroWork->work.missionIntro.halfTurns & 1) == 0)
    {
        scale -= speed;
        if (scale < TITLE_FLIP_MIN_SCALE)
            scale = TITLE_FLIP_MIN_SCALE;
        if (scale == TITLE_FLIP_MIN_SCALE)
            gMissionIntroWork->work.missionIntro.halfTurns++;
    }
    else
    {
        scale += speed;
        if (scale > TITLE_FLIP_MAX_SCALE)
            scale = TITLE_FLIP_MAX_SCALE;
        if (scale == TITLE_FLIP_MAX_SCALE)
            gMissionIntroWork->work.missionIntro.halfTurns++;
    }
    SetSpriteTaskScaleY(gCurrentTask, scale);
    if (gMissionIntroWork->work.missionIntro.halfTurns == TITLE_FLIP_HALF_TURNS)
        ClearTaskUpdateFunction(gCurrentTask);
}

/* Creates the flipping mission title sprite at x = x, y = y, with scaling enabled. */
void CreateMissionTitleSprite(u16 x, u16 y)
{
    s8 taskId;

    taskId = CreateSpriteTaskFromSet(&gMissionTitleTaskScript, 0, &gMissionTitleAnimationSet, 0, 0);
    SetSpriteTaskTileAndPalette(taskId, 0, 6);
    SetSpriteTaskPosition(taskId, (s16)x, (s16)y);
    EnableSpriteTaskTransform(taskId);
    DisableSpriteTaskDoubleSize(taskId);
    SetSpriteTaskScaleX(taskId, IDENTITY_SCALE);
    SetSpriteTaskScaleY(taskId, IDENTITY_SCALE);
}

/* Returns the compressed title picture of campaign mission missionNumber. */
s32 GetCampaignMissionTitleGraphics(u16 missionNumber)
{
    return gCampaignMissionTitleGraphics[missionNumber];
}

/*
 * Prepares the screen shown before a Field Training or Campaign mission: backgrounds, banner,
 * mission number, mission title and CO portrait.
 */
void LoadMissionIntroScreen(void)
{
    u16 missionNumber;
    u8 co;
    u8 i;
    s32 digitTileOffset;
    s32 rowTileOffset;
    u8 *bg1Cnt;

    gMissionIntroWork->work.missionIntro.timer = MISSION_INTRO_TIMER;
    SetupBackgrounds(gMissionIntroBackgrounds);
    bg1Cnt = (u8 *)&gBg1Cnt;
    bg1Cnt[1] = (bg1Cnt[1] & BG_TILEMAP_SIZE_MASK) | BG_TILEMAP_SIZE_64X32;
    gDispCnt.showBg2 = 0;
    if (gGameState.gameMode == GAME_MODE_FIELD_TRAINING)
        gMissionIntroWork->work.missionIntro.missionNumber = gGameState.mapNumber - FIELD_TRAINING_MAP_OFFSET;
    else
        gMissionIntroWork->work.missionIntro.missionNumber = gClearedMissionCount;
    gBg1ScrollX = gMissionIntroWork->work.missionIntro.bannerScrollY = BG1_SCROLL_OFFSCREEN;
    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    ClearBg3TilemapBuffer();
    DrawTilemapRect(gBg1TilemapBuffer, gMissionIntroBannerSideTilemap, 0, 0xC, 0x5000);
    CopyMemory(gBg1TilemapBuffer, 0x0600F800, 0x800);
    ((void (*)(void *, s32))DecompressNow)(gMissionIntroBannerTiles, 0x06000000);
    LoadPalette(gMissionIntroBannerPalette, 0xA0, 0x20);
    DrawTilemapRect(gBg1TilemapBuffer, gMissionIntroBannerTilemap, 0, 0xC, 0x5000);
    LoadMenuBackground(8, 1);
    missionNumber = gMissionIntroWork->work.missionIntro.missionNumber;
    if ((s32)(missionNumber + 1) <= 9)
    {
        CopyMemory((missionNumber << 9) + gMissionNumberTiles, 0x06000820, 0x200);
    }
    else
    {
        i = 0;
        do
        {
            /* First digit, then second digit of the mission number. */
            digitTileOffset = (gMissionIntroWork->work.missionIntro.missionNumber + 1) / 10 * 8;
            rowTileOffset = (s32)i * 2 + 0x90;
            CopyMemory(((digitTileOffset + rowTileOffset) << 5) + gMissionNumberTiles,
                       ((i * 4 + 0x41) << 5) + 0x06000000, 0x40);
            digitTileOffset = (gMissionIntroWork->work.missionIntro.missionNumber + 1) % 10 * 8;
            CopyMemory(((digitTileOffset + rowTileOffset) << 5) + gMissionNumberTiles,
                       ((i * 4 + 0x43) << 5) + 0x06000000, 0x40);
            i += 1;
        } while ((u32)i <= 3U);
    }
    if (gGameState.gameMode == GAME_MODE_FIELD_TRAINING)
    {
        ((void (*)(void *, s32))DecompressNow)(
            gTrainingMissionTitleGraphics[gMissionIntroWork->work.missionIntro.missionNumber], 0x06010000);
        ((void (*)(void *, s32))DecompressNow)(
            gTrainingMissionTitleExtraGraphics[gMissionIntroWork->work.missionIntro.missionNumber],
            0x06010800);
    }
    else
    {
        ((void (*)(void *, s32))DecompressNow)(GetCampaignMissionTitleGraphics(gPlayerProgress[0x20]),
                                               0x06010000);
        ((void (*)(void *, s32))DecompressNow)(gCampaignMissionTitleExtraGraphics, 0x06010800);
    }
    LoadPalette(&gMenuEntryPalettes, 0x2C0, 0x20);
    if (gGameState.gameMode == GAME_MODE_FIELD_TRAINING)
        co = 0;
    else
        co = GetMissionEnemyCo();
    ((void (*)(u8, s32))LoadCoPortraitGraphics)(co, CO_PORTRAIT_VRAM_OFFSET);
    LoadPalette(GetCoPalette(co), 0x3A0, 0x20);
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
}

/*
 * Slides the mission banner in from the side, creates the flipping mission title when the banner
 * arrives, then waits or until START is pressed.
 */
void UpdateMissionIntroBanner(void)
{
    if (gMissionIntroWork->work.missionIntro.bannerScrollY < 0)
    {
        gMissionIntroWork->work.missionIntro.bannerScrollY += 6;
        if (gMissionIntroWork->work.missionIntro.bannerScrollY >= 0)
        {
            CreateMissionTitleSprite(MISSION_TITLE_X, MISSION_TITLE_Y);
            gMissionIntroWork->work.missionIntro.bannerScrollY = 0;
        }
    }
    gBg1ScrollX = gMissionIntroWork->work.missionIntro.bannerScrollY;
    if (gBg1ScrollX == 0)
    {
        if (--gMissionIntroWork->work.missionIntro.timer == 0 || (gKeyState->pressed & KEY_START))
            ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Sets the starting horizontal offset of the CO portrait. */
void InitMissionIntroPortrait(void)
{
    gMissionIntroWork->work.missionIntro.portraitX = CO_PORTRAIT_START_X;
}

/*
 * Slides the CO portrait into place, 4 pixels per frame, and draws it: CO 0 in Field Training,
 * the enemy CO in Campaign.
 */
void UpdateMissionIntroPortrait(void)
{
    u16 xOffset;
    u8 co;
    s32 x;

    /* The signed read of the u16 offset is needed to match. */
    if (*(s16 *)&gMissionIntroWork->work.missionIntro.portraitX != 0)
    {
        xOffset = gMissionIntroWork->work.missionIntro.portraitX =
            gMissionIntroWork->work.missionIntro.portraitX - 4;
        if ((s32)(xOffset << 16) <= 0)
            gMissionIntroWork->work.missionIntro.portraitX = 0;
    }
    if (gGameState.gameMode == GAME_MODE_FIELD_TRAINING)
        co = 0;
    else
        co = GetMissionEnemyCo();
    x = ((u32 (*)(u8))GetCoPortraitXOffset)(co) + CO_PORTRAIT_X_CENTER;
    x += gMissionIntroWork->work.missionIntro.portraitX;
    DrawSprite((s16)x, CO_PORTRAIT_Y, &gCoPortraitSprite, CO_PORTRAIT_ATTRIBUTE);
}

/*
 * Makes the banner (background 1) translucent over background 3 and the sprites, and plays the
 * music of the mission intro.
 */
void SetupMissionIntroBlend(void)
{
    u8 *blendCnt;

    ResetBlendRegisters();
    blendCnt = (u8 *)&gBlendCnt;
    blendCnt[0] = (blendCnt[0] & BLEND_FIRST_TARGET_MASK) | BLEND_EFFECT_TRANSLUCENT;
    blendCnt[0] |= BLEND_FIRST_TARGET_BG1;
    blendCnt[1] |= BLEND_SECOND_TARGET_SPRITES;
    blendCnt[1] |= BLEND_SECOND_TARGET_BG3;
    gBlendWeightA = BLEND_WEIGHT_A;
    gBlendWeightB = BLEND_WEIGHT_B;
    PlayMusic(MUSIC_MISSION_INTRO);
}

/* Starts the task that slides the CO portrait onto the mission intro screen. */
void StartMissionIntroPortrait(void)
{
    CreateTask(&gMissionIntroPortraitTaskScript, 0);
}

/* Ends the portrait and title tasks of the mission intro screen. */
void EndMissionIntroTasks(void)
{
    EndTaskByScript(&gMissionIntroPortraitTaskScript);
    EndTaskByScript(&gMissionTitleTaskScript);
}

/* Starts the task script of the mission intro screen. */
void StartMissionIntro(void)
{
    CreateTask(gMissionIntroTaskScript, 0);
}
