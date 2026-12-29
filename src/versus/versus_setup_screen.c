/*
 * Versus setup screen: the sliding sign and the corner sprite, the initialisation of the
 * setup work area, the conversion between rule values and the rule screen choices, and the
 * scrolling background.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "link.h"
#include "title.h"
#include "lib.h"

/* Initial countdown of the sliding sign timer, in frames. */
#define SLIDING_SIGN_TIMER 14

extern u8 gSetupCornerSprite;
extern u8 gSetupCornerSpriteScript;
extern u16 gSetupSlidingSignLeftSprite[];
extern s16 gSetupSlidingSignOffsets[];
extern u16 gSetupSlidingSignRightSprite[];
extern u8 gSetupSlidingSignScript;

/* View of the work area where the local player is kept signed (-1 = no link play). */
struct SignedLocalPlayerView
{
    u8 filler[0x25];
    s8 localPlayer;
};

/*
 * Draws the 48x16 sign that slides between the left and right of the setup screen, with a
 * different picture for each side, following the page of the work area.
 */
void UpdateSetupSlidingSign(struct Task *task)
{
    s32 x;

    if (task->work.setupSlidingSign.lastSide != gScreenWork2->page)
    {
        if (gScreenWork2->page == 0)
        {
            task->work.setupSlidingSign.sprite = gSetupSlidingSignLeftSprite;
            task->work.setupSlidingSign.timer = SLIDING_SIGN_TIMER;
        }
        else
        {
            task->work.setupSlidingSign.sprite = gSetupSlidingSignRightSprite;
            task->work.setupSlidingSign.timer = SLIDING_SIGN_TIMER;
        }
    }

    if (gScreenWork2->page == 0)
        x = gSetupSlidingSignOffsets[task->work.setupSlidingSign.timer];
    else
        x = 0xC0 - gSetupSlidingSignOffsets[task->work.setupSlidingSign.timer];

    task->work.setupSlidingSign.x = x;
    task->work.setupSlidingSign.y = (0xC0 - x) / 16 + 0x14;
    DrawSprite(x, task->work.setupSlidingSign.y, task->work.setupSlidingSign.sprite, 0);
    task->work.setupSlidingSign.lastSide = gScreenWork2->page;

    if (task->work.setupSlidingSign.timer != 0)
        task->work.setupSlidingSign.timer--;
}

/*
 * Prepares the sliding sign to leave by the side it is on: speed 0, acceleration -2 on the
 * left or 2 on the right.
 */
void InitSetupSlidingSignExit(struct Task *task)
{
    s32 acceleration;
    u8 page = gScreenWork2->page;

    if (page == 0)
    {
        task->work.setupSlidingSign.velocityX = page;
        acceleration = -2;
    }
    else
    {
        task->work.setupSlidingSign.velocityX = 0;
        acceleration = 2;
    }
    task->work.setupSlidingSign.accelerationX = acceleration;
}

/*
 * Accelerates the sliding sign sideways and draws it; once it is off the screen, lets its
 * script end.
 */
void UpdateSetupSlidingSignExit(struct Task *task)
{
    task->work.setupSlidingSign.velocityX += task->work.setupSlidingSign.accelerationX;
    task->work.setupSlidingSign.x += task->work.setupSlidingSign.velocityX;

    DrawSprite((task->work.setupSlidingSign.x + 0x200) & 0x1FF,
               (task->work.setupSlidingSign.y + 0x100) & 0xFF, task->work.setupSlidingSign.sprite, 0);

    if (task->work.setupSlidingSign.x < -0x30 || task->work.setupSlidingSign.x > 0xF0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Creates the task of the sign that slides between the two sides of the setup screen. */
void CreateSetupSlidingSign(void)
{
    struct Task *task = CreateTask(&gSetupSlidingSignScript, 3);

    task->work.setupSlidingSign.y = 30;
    task->work.setupSlidingSign.lastSide = -1;
    task->work.setupSlidingSign.timer = SLIDING_SIGN_TIMER;
}

/* Makes the sign that slides between the two sides of the setup screen go on to its exit. */
void EndSetupSlidingSign(void)
{
    ClearTaskUpdateFunctionsByScript((void *)&gSetupSlidingSignScript);
}

/*
 * Draws a fixed 48x16 sprite at the top right every frame, until the main task of the
 * versus setup is gone.
 */
void DrawSetupCornerSprite(void)
{
    DrawSprite(0xB0, 8, &gSetupCornerSprite, 0);
    if (FindTaskByScript(&gVersusSetupScript) == -1)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Initialises the setup work area: link flag, local player, rule choices, and each player's
 * CO and controller (first player human, others computer, all human in link play).
 */
void InitVersusSetup(void)
{
    s32 i;
    u32 c;

    gScreenWork2->setupStep = 0;
    gScreenWork2->isViewOnly = gVersusSetupCancelled;
    gScreenWork2->linkPlay = gGameState.linkPlay;

    ((struct SignedLocalPlayerView *)gScreenWork2)->localPlayer =
        (gScreenWork2->linkPlay != 0) ? GetLocalLinkPlayer() : -1;

    LoadMatchSettings(gScreenWork2);
    ConvertRulesToChoices();

    for (i = 0; i < gScreenWork2->playerCount; i++)
    {
        gScreenWork2->cos[i] = gScreenWork2->selectableCos[gScreenWork2->coChoices[i]];
        gScreenWork2->controllers[i] = (i == 0) ? CONTROLLER_HUMAN : CONTROLLER_COMPUTER;
        c = gScreenWork2->linkPlay;
        if (c == 1)
            gScreenWork2->controllers[i] = c;
    }

    gScreenWork2->page = 0;
    gScreenWork2->ruleCursor = 0;
    gScreenWork2->playerCursor = 0;
    gScreenWork2->runningAnimationCount = 0;
}

/*
 * Checks that the rule values are valid (hangs if not) and converts them (fog, weather, funds,
 * day limit, capture limit, CO Powers, animation) to choice numbers for the rules screen.
 */
void ConvertRulesToChoices(void)
{
    if ((u32)gScreenWork2->fog > 1U)
    {
        while (1)
        {
        }
    }
    if ((u32)gScreenWork2->coPowerRule > 1U)
    {
        while (1)
        {
        }
    }
    if ((u32)gScreenWork2->weatherRule > 3U)
    {
        while (1)
        {
        }
    }
    if ((u32)gScreenWork2->dayLimit > 0x63U)
    {
        while (1)
        {
        }
    }
    if ((s16)(gScreenWork2->propertyFunds % 500) != 0)
    {
        while (1)
        {
        }
    }
    if ((u32)gScreenWork2->minCaptureLimit > (u32)gScreenWork2->maxCaptureLimit)
    {
        while (1)
        {
        }
    }

    gScreenWork2->maxCaptureLimit--;

    gScreenWork2->ruleChoices.byName.fog = (gScreenWork2->fog == 0);
    gScreenWork2->ruleChoices.byName.weather = gScreenWork2->weatherRule;
    gScreenWork2->ruleChoices.byName.propertyFunds = gScreenWork2->propertyFunds / 500 - 2;
    gScreenWork2->ruleChoices.byName.dayLimit = gScreenWork2->dayLimit ? gScreenWork2->dayLimit - 4 : 0;
    gScreenWork2->ruleChoices.byName.captureLimit =
        gScreenWork2->captureLimit ? gScreenWork2->captureLimit + 1 - gScreenWork2->minCaptureLimit : 0;
    gScreenWork2->ruleChoices.byName.coPowers = (gScreenWork2->coPowerRule == 0);
    gScreenWork2->ruleChoices.byName.animation = gScreenWork2->animationOption;
}

/*
 * Converts the choice numbers of the rules screen back to real rule values (such as funds in
 * steps of 500) and stores each player's chosen CO.
 */
void ConvertChoicesToRules(void)
{
    s32 i;

    gScreenWork2->fog = (gScreenWork2->ruleChoices.byName.fog == 0);
    gScreenWork2->weatherRule = gScreenWork2->ruleChoices.byName.weather;
    gScreenWork2->propertyFunds = ((u8)gScreenWork2->ruleChoices.byName.propertyFunds + 2) * 500;
    gScreenWork2->coPowerRule = ((u8)gScreenWork2->ruleChoices.byName.coPowers == 0);
    gScreenWork2->animationOption = gScreenWork2->ruleChoices.byName.animation;

    if ((u8)gScreenWork2->ruleChoices.byName.dayLimit == 0)
        gScreenWork2->dayLimit = 0;
    else
        gScreenWork2->dayLimit = (u8)gScreenWork2->ruleChoices.byName.dayLimit + 4;

    if ((u8)gScreenWork2->ruleChoices.byName.captureLimit == 0)
        gScreenWork2->captureLimit = 0;
    else
        gScreenWork2->captureLimit =
            (u32)(((u8)gScreenWork2->ruleChoices.byName.captureLimit + 0xff) + gScreenWork2->minCaptureLimit);

    for (i = 0; i <= 3; i++)
        gScreenWork2->cos[i] = gScreenWork2->selectableCos[gScreenWork2->coChoices[i]];
}

/* Scrolls background 3 diagonally by one pixel every other frame. */
void ScrollSetupBackground(void)
{
    if (gFrameCounter & 1)
    {
        gBg3ScrollX += 1;
        gBg3ScrollY -= 1;
    }
}

/* Empty function called by the first command of the versus setup script. */
void DoNothingAtVersusSetupStart(void)
{
}

/*
 * Sets up the display, graphics and palettes of the versus setup screen, initialises its data,
 * and creates the player panels.
 */
void OpenVersusSetupScreen(void)
{
    u32 size;
    vu32 *dma;
    u8 *spriteGraphicsBytes;

    SetVBlankCallback((s32)&UpdateMenuVBlank + 1);
    SetMainCallback((s32)&UpdateMenuFrame + 1);
    SetupBackgrounds(&gDefaultBackgroundSetup);
    ResetWindowRegisters();

    gBlendCnt.effect = 1;
    gBlendCnt.firstTargetBg0 = 0;
    gBlendCnt.firstTargetBg1 = 1;
    gBlendCnt.firstTargetBg2 = 0;
    gBlendCnt.firstTargetBg3 = 0;
    gBlendCnt.firstTargetSprites = 0;

    gBlendCnt.secondTargetBg0 = 1;
    gBlendCnt.secondTargetBg1 = 0;
    gBlendCnt.secondTargetBg2 = 1;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendCnt.secondTargetSprites = 1;

    gBlendWeightA = 0xF;
    gBlendWeightB = 6;

    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();

    gBg0ScrollX = 0;
    gBg0ScrollY = 0;
    gBg1ScrollX = 0;
    gBg1ScrollY = 0;
    gBg2ScrollX = 0;
    gBg2ScrollY = 0;

    size = GetDecompressedSize((u32 *)&gRulesScreenSpriteTiles);
    LZ77UnCompWram(&gRulesScreenSpriteTiles, 0x02000000);

    /* Copy the decompressed tiles into the first sprite tile block with DMA3. */
    dma = (vu32 *)0x040000D4;
    dma[0] = 0x02000000;
    dma[1] = 0x06010000;
    dma[2] = ((s32)(size + (size >> 0x1F)) >> 1) | 0x80000000;
    ((s32 (*)(s32))StartMenuBackgroundScroll_MenuBackground)(dma[2]);

    LoadMenuBackground(0, 0);
    LoadPalette((s32 *)&gWindowTextPalette, 0x60, 0x20);
    LoadPalette((s32 *)&gPanelPalette, 0x20, 0x20);
    DrawTilemapRect(gBg1TilemapBuffer, (u16 *)&gSetupTitleWindowTilemap, 0, 1, 0x10F8);
    DrawTilemapRect(gBg1TilemapBuffer, (u16 *)&gRuleDescriptionWindowTilemap, 1, 0x10, 0x10F8);

    LoadCoIconSpritePalette(0xE);
    InitVersusSetup();
    CreateTask(&gSetupCornerSpriteScript, 3);

    gScreenWork2->nextSpriteTile = 0x210;
    gScreenWork2->nextSpriteTile =
        (u16)(gScreenWork2->nextSpriteTile
              + ((s16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0));
    gScreenWork2->nextSpriteTile =
        (u16)(gScreenWork2->nextSpriteTile
              + ((s16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 1));
    gScreenWork2->nextSpriteTile =
        (u16)(gScreenWork2->nextSpriteTile
              + ((s16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 2));
    gScreenWork2->nextSpriteTile =
        (u16)(gScreenWork2->nextSpriteTile
              + ((s16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 3));
    gScreenWork2->nextSpriteTile =
        (u16)(gScreenWork2->nextSpriteTile
              + ((s16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0x62));
    gScreenWork2->nextSpriteTile =
        (u16)(gScreenWork2->nextSpriteTile
              + ((s16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0x63));
    gScreenWork2->nextSpriteTile =
        (u16)(gScreenWork2->nextSpriteTile
              + ((s16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0x64));
    gScreenWork2->nextSpriteTile =
        (u16)(gScreenWork2->nextSpriteTile
              + ((s16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0x65));
    gScreenWork2->nextSpriteTile =
        (u16)(gScreenWork2->nextSpriteTile
              + ((s16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0x68));
    gScreenWork2->nextSpriteTile =
        (u16)(gScreenWork2->nextSpriteTile
              + ((s16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0x67));
    gScreenWork2->nextSpriteTile =
        (u16)(gScreenWork2->nextSpriteTile
              + ((s16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0x45));

    spriteGraphicsBytes = (u8 *)&gSpriteGraphicsInfo;
    LoadPalette((s32 *)((spriteGraphicsBytes[0x34C] << 5) + &gSpritePalettes), 0x280, 0x80);
    LoadPalette((s32 *)((spriteGraphicsBytes[4] << 5) + &gSpritePalettes), 0x300, 0x20);

    gScreenWork2->page = 0;
    gKeyState->pressed = KEY_L;
    CreatePlayerPanelsOnOpening();
    gScreenWork2->page = 1;
    gKeyState->pressed = 0;
}
