/*
 * CO screen: shows each player's CO with portrait, name, description pages and CO Power page,
 * lets the player change page and player, and animates the army icons.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "ai.h"
#include "title.h"
#include "sound.h"

/* Pages of the CO screen text. */
enum
{
    CO_PAGE_FIRST = 0,
    CO_PAGE_POWER = 1,
    CO_PAGE_THIRD = 2
};

extern u16 gCoScreenHeaderTilemap[];
extern u16 gCoScreenBodyTilemap[];
extern const u8 gCoScreenTextScript[];
extern const u8 gCoScreenArmyIconScript[];
extern const u8 gCoScreenArmyIconAnimations[];
extern u8 gSprite80x8;

/* Scale of a sprite task, 1.0 in 8.8 fixed point. */
#define NORMAL_SCALE  0x100
#define PULSING_SCALE 0x140

/* First tile and spacing of the army icons on the CO screen. */
#define ARMY_ICON_FIRST_TILE 0x160
#define ARMY_ICON_FIRST_X    0x24
#define ARMY_ICON_Y          0x10
#define ARMY_ICON_SPACING    0x16
#define ARMY_ICON_TILE_SHIFT 2 /* 4 tiles per player */

/* Tile of the large CO portrait and size of a palette in colours. */
#define PORTRAIT_TILE 0x19C
#define PALETTE_SIZE  0x20

/* Blank tile used to clear an area of a tilemap. */
#define BLANK_TILE 0x174

/* Base of the object (sprite) tile memory. */
#define OBJ_VRAM_BASE 0x06010000

/* Angle of the pulsing army icon: full circle, step per frame and shifts of the sine. */
#define FULL_CIRCLE       360
#define ICON_ANGLE_STEP   0x10
#define FIXED_POINT_SHIFT 16
#define ICON_PULSE_SHIFT  0x19

/* Slide step of the CO portrait when changing CO. */
#define PORTRAIT_SLIDE_STEP 0x40

/* Width in tiles of the area cleared for the text of a CO screen page. */
#define TEXT_AREA_WIDTH 0x10

/*
 * Update function of one army icon on the CO screen: the icon of the shown player pulses,
 * the others keep their normal scale.
 */
void UpdateCoScreenArmyIcon(void)
{
    struct Task *task = &gTasks[gCurrentTask];
    s16 scale;

    if (task->work.coScreenArmyIcon.playerIndex == gScreenWork->shownPlayer - 1)
    {
        task->work.coScreenArmyIcon.baseScale = PULSING_SCALE;
        task->work.coScreenArmyIcon.angleCounter++;
    }
    else
    {
        task->work.coScreenArmyIcon.baseScale = NORMAL_SCALE;
        task->work.coScreenArmyIcon.angleCounter = 0;
    }
    scale =
        task->work.coScreenArmyIcon.baseScale
        + ((s32)(GetSin((s32)((s16)task->work.coScreenArmyIcon.angleCounter * ICON_ANGLE_STEP) % FULL_CIRCLE)
                 << FIXED_POINT_SHIFT)
           >> ICON_PULSE_SHIFT);
    SetSpriteTaskScaleX(gCurrentTask, scale);
    SetSpriteTaskScaleY(gCurrentTask, scale);
}

/*
 * Creates an army icon on the CO screen at x, y, with a tile offset (4 tiles per player) and
 * sprite palette.
 */
void CreateCoScreenArmyIcon(u16 x, u16 y, u16 tileOffset, u16 palette)
{
    s8 taskIndex;

    taskIndex = CreateSpriteTaskFromSet(gCoScreenArmyIconScript, 0, gCoScreenArmyIconAnimations, 0, 0);
    SetSpriteTaskTileAndPalette(taskIndex, tileOffset + ARMY_ICON_FIRST_TILE, palette);
    SetSpriteTaskPosition(taskIndex, (s16)x, (s16)y);
    gTasks[taskIndex].work.coScreenArmyIcon.playerIndex = tileOffset >> ARMY_ICON_TILE_SHIFT;
    EnableSpriteTaskTransform(taskIndex);
    EnableSpriteTaskDoubleSize(taskIndex);
    SetSpriteTaskScaleX(taskIndex, NORMAL_SCALE);
    SetSpriteTaskScaleY(taskIndex, NORMAL_SCALE);
}

/* Decompresses the large portrait of a CO into sprite memory at a sprite tile. */
void LoadCoPortraitGraphics(s8 co, u16 tile)
{
    /* Needed to match: the shared prototype of DecompressNow takes no arguments. */
    ((s32 (*)(s32, s32))DecompressNow)((s32)gCoGraphics[GetCoGraphicsId(co)].portraitGraphics,
                                       ((s32)(tile << 0x10) >> 0xB) + OBJ_VRAM_BASE);
}

/* Returns the x offset added to the large portrait of a CO when it is drawn. */
u16 GetCoPortraitXOffset(u16 co)
{
    return gCoGraphics[co].portraitXOffset;
}

/*
 * Handles the CO screen every frame: player changes with Left/Right/L/R, page arrows, portrait
 * slide, page icon and CO panel.
 */
void UpdateCoScreenPlayerAndSprites(void)
{
    u8 playerCount; /* also holds the CO graphics row later: one variable needed to match */
    u8 oldShownPlayer;
    u8 changeDirection;
    u8 leftOffset;
    u8 rightOffset;
    u8 page;
    u8 *shownPlayerPtr;

    if ((IsPlayerInGame(gScreenWork->shownPlayer) << 0x18) != 0)
    {
        DrawCoPanel(0x98, 0x70, gScreenWork->shownPlayer);
    }
    playerCount = GetCurrentMapPlayerCount();
    if (gKeyState->pressed & (KEY_R | KEY_L | KEY_LEFT | KEY_RIGHT))
    {
        gScreenWork->playerChangeDirection = gScreenWork->playerChangeDirection + 1;
        if (gKeyState->pressed & (KEY_L | KEY_LEFT))
        {
            gScreenWork->shownPlayer = gScreenWork->shownPlayer - 1;
            if (gScreenWork->shownPlayer == 0)
            {
                gScreenWork->shownPlayer = playerCount;
            }
        }
        else
        {
            shownPlayerPtr = &gScreenWork->shownPlayer;
            oldShownPlayer = *shownPlayerPtr;
            if ((u32)oldShownPlayer < (u32)playerCount)
            {
                *shownPlayerPtr = oldShownPlayer + 1;
            }
            else
            {
                *shownPlayerPtr = 1;
            }
            gScreenWork->playerChangeDirection = gScreenWork->playerChangeDirection + 1;
        }
        LoadWindowGraphics(gScreenWork->shownPlayer);
        gScreenWork->coChangePending = gScreenWork->coChangePending + 1;
        gScreenWork->ignoresButtons = gScreenWork->ignoresButtons + 1;
    }
    DrawSprite(4, 0x28, &gSprite16x16, (s16)(((gScreenWork->shownPlayer * 4) + 0x15C) | 0x4000));
    DrawSprite(8, 0x20, &gSprite80x8, 0x3151);
    if (gScreenWork->coPage != 0)
    {
        DrawBobbingArrow(0x7D, 0x2F, 4);
    }
    if ((u32)gScreenWork->coPage <= 1U)
    {
        DrawBobbingArrow(0x7D, 0x91, 5);
    }
    page = gScreenWork->coPage;
    switch (page)
    {
    case CO_PAGE_FIRST:
        DrawSprite(3, 0x38, &gSprite32x16, 0x5180);
        break;
    case CO_PAGE_POWER:
        DrawSprite(3, 0x38, &gSprite32x16, 0x5188);
        break;
    case CO_PAGE_THIRD:
        playerCount = gCoGraphics[gScreenWork->shownCo].labelRowOffset;
        DrawSprite(8, (playerCount + 0xB) * 8, &gSprite32x16, 0x3170);
        DrawSprite(8, (playerCount + 0xD) * 8, &gSprite32x16, 0x3178);
        break;
    }
    /* Cycles through the button pulse colours. */
    LoadPaletteAlt(((u32)(((u32)((u32)((u32)gFrameCounter % 120U) >> 2) % 15U) << 0x10) >> 0xF)
                       + &gButtonPulseColors,
                   0x2D0, 2);
    changeDirection = gScreenWork->playerChangeDirection;
    if (changeDirection != 0)
    {
        if (changeDirection == 1)
        {
            gScreenWork->leftButtonOffset = 8U;
        }
        if (gScreenWork->playerChangeDirection == 2)
        {
            gScreenWork->rightButtonOffset = 8U;
        }
        gScreenWork->playerChangeDirection = 0U;
    }
    leftOffset = gScreenWork->leftButtonOffset;
    if (leftOffset != 0)
    {
        gScreenWork->leftButtonOffset = (u8)(leftOffset - 1);
    }
    rightOffset = gScreenWork->rightButtonOffset;
    if (rightOffset != 0)
    {
        gScreenWork->rightButtonOffset = (u8)(rightOffset - 1);
    }
    DrawSprite((6 - gScreenWork->leftButtonOffset) & 0x1FF, 8, &gSprite16x16, 0x6194);
    DrawSprite((gScreenWork->rightButtonOffset + 0x72) & 0x1FF, 8, &gSprite16x16, 0x6198);
    if (gScreenWork->coChangePending != 0)
    {
        if ((s32)(s8)gScreenWork->coPictureOffset >= 0)
        {
            gScreenWork->coPictureOffset = (u8)(gScreenWork->coPictureOffset + PORTRAIT_SLIDE_STEP);
        }
        else
        {
            ShowCoOnCoScreen(gPlayers[gScreenWork->shownPlayer].co);
            PlaySoundEffect(0x72);
            gScreenWork->coChangePending = 0U;
        }
    }
    else if (gScreenWork->coPictureOffset != 0)
    {
        gScreenWork->coPictureOffset = (u8)(gScreenWork->coPictureOffset / 2);
    }
    DrawSprite((s16)(gScreenWork->coPictureOffset
                     + ((s32 (*)(u8))GetCoPortraitXOffset)(gPlayers[gScreenWork->shownPlayer].co) + 0x83),
               1, &gCoPortraitSprite, 0xF19C);
}

/*
 * Writes the CO's name and the text of the current page: first description, CO Power name and
 * description, or third description.
 */
void DrawCoScreenPageText(void)
{
    ResetStringCache(0);
    DrawTextImmediately(3, 5, gBg0TilemapBuffer, (void *)gCoData[gScreenWork->shownCo].name, 0x8000, 0);
    switch (gScreenWork->coPage)
    {
    case CO_PAGE_FIRST:
        StartInstantText(1, 9, (s32)gBg0TilemapBuffer, (s32)gCoGraphics[gScreenWork->shownCo].firstPageText,
                         0x8000, 0x80);
        break;
    case CO_PAGE_POWER:
        DrawTextImmediately(4, 7, gBg0TilemapBuffer, (void *)gCoPowerNames[gScreenWork->shownCo], 0x8000, 0);
        StartInstantText(1, 9, (s32)gBg0TilemapBuffer, (s32)gCoGraphics[gScreenWork->shownCo].powerPageText,
                         0x8000, 0x80);
        break;
    case CO_PAGE_THIRD:
        StartInstantText(1, 7, (s32)gBg0TilemapBuffer, (s32)gCoGraphics[gScreenWork->shownCo].thirdPageText,
                         0x8000, 0x80);
        break;
    }
}

/*
 * Clears the text area of the CO screen and starts the task that writes the current page for
 * the given CO.
 */
void RedrawCoScreenPage(s8 co)
{
    gScreenWork->shownCo = co;
    EndTextTasks();
    FillTilemapRect(gBg0TilemapBuffer, 1, 7, TEXT_AREA_WIDTH, 2, BLANK_TILE);
    FillTilemapRect(gBg0TilemapBuffer, 1, 9, 0xF, 0xA, BLANK_TILE);
    RequestBg0TilemapUpdate();
    CreateTaskGetIndex((s32)gCoScreenTextScript, 0);
}

/*
 * Loads the large portrait and palette of a CO on the CO screen, clears the old name and redraws
 * the page text.
 */
void ShowCoOnCoScreen(u16 co)
{
    u16 coNumber;

    coNumber = co;
    /* Needed to match: the shared prototype of LoadCoPortraitGraphics is narrower. */
    ((s32 (*)(s16, s32))LoadCoPortraitGraphics)((s16)co, PORTRAIT_TILE);
    LoadPalette(GetCoPalette(coNumber), 0x3E0, PALETTE_SIZE);
    FillTilemapRect(gBg0TilemapBuffer, 1, 5, 0xF, 2, BLANK_TILE);
    /* Needed to match: the shared prototype of RedrawCoScreenPage is narrower. */
    ((s32 (*)(u16))RedrawCoScreenPage)(coNumber);
}

/*
 * Sets up the CO screen: selects the player in turn and the first page, loads graphics and
 * palettes, draws the background, shows the CO and creates one army icon per player.
 */
void InitCoScreen(void)
{
    u16 nextTile;
    u16 i;
    u16 activePlayer;
    struct ScreenWork *work;

    gScreenWork->coPage = 0;
    gScreenWork->playerChangeDirection = 0;
    gScreenWork->leftButtonOffset = 0;
    gScreenWork->rightButtonOffset = 0;
    gScreenWork->ignoresButtons = 0;
    gScreenWork->coPictureOffset = 0;
    gScreenWork->coChangePending = 0;
    work = gScreenWork;
    activePlayer = gActivePlayer;
    work->shownPlayer = activePlayer;
    ClearBg0TilemapBuffer();
    ClearBg2TilemapBuffer();

    nextTile = 0x151;
    LoadSpritePicture(nextTile, 0x3E);
    nextTile += 0x1F;
    nextTile = (u16)(LoadSpritePicture(nextTile, 0x5E) + nextTile);
    nextTile = (u16)(nextTile + LoadSpritePicture(nextTile, 0x5F));
    nextTile = (u16)(nextTile + LoadSpritePicture(nextTile, 0x60));
    LoadSpritePicture(nextTile, 0x61);

    nextTile = 0x194;
    nextTile = (u16)(LoadSpritePicture(nextTile, 0x4C) + nextTile);
    LoadSpritePicture(nextTile, 0x4D);

    nextTile = ARMY_ICON_FIRST_TILE;
    i = 1;
    while (i <= GetCurrentMapPlayerCount())
    {
        nextTile = (u16)(nextTile + LoadSpritePicture(nextTile, (u16)(gPlayers[i].army - 1)));
        i = (u16)(i + 1);
    }

    LoadPalette((gSpriteGraphicsInfo[56].data.picture.palette << 5) + &gSpritePalettes, 0x260, PALETTE_SIZE);
    LoadPalette((gSpriteGraphicsInfo[0].data.picture.palette << 5) + &gSpritePalettes, 0x280, PALETTE_SIZE);
    LoadPalette((gSpriteGraphicsInfo[96].data.picture.palette << 5) + &gSpritePalettes, 0x2A0, PALETTE_SIZE);
    LoadPalette((gSpriteGraphicsInfo[76].data.picture.palette << 5) + &gSpritePalettes, 0x2C0, PALETTE_SIZE);

    DrawTilemapRect(gBg2TilemapBuffer, gCoScreenHeaderTilemap, 0, 0, 0x8330);
    DrawTilemapRect(gBg2TilemapBuffer, gCoScreenBodyTilemap, 0, 4, 0x8330);

    ShowCoOnCoScreen(gPlayers[gScreenWork->shownPlayer].co);

    i = 0;
    while (i < GetCurrentMapPlayerCount())
    {
        CreateCoScreenArmyIcon((u16)(i * ARMY_ICON_SPACING + ARMY_ICON_FIRST_X), ARMY_ICON_Y,
                               (u16)(i << ARMY_ICON_TILE_SHIFT), 4);
        i = (u16)(i + 1);
    }

    RequestBg0TilemapUpdate();
    RequestBg2TilemapUpdate();
}

/*
 * Moves to the previous or next of the three CO screen pages when up or down is pressed, and
 * redraws the text.
 */
void ChangeCoScreenPage(void)
{
    u8 *pagePtr;

    if (gKeyState->pressed & (KEY_UP | KEY_DOWN))
    {
        if (gKeyState->pressed & KEY_UP)
        {
            pagePtr = &gScreenWork->coPage;
            if (*pagePtr == 0)
                return;
            *pagePtr = *pagePtr - 1;
        }
        else
        {
            pagePtr = &gScreenWork->coPage;
            if (*pagePtr > 1)
                return;
            *pagePtr = *pagePtr + 1;
        }
        /* Needed to match: the shared prototype of RedrawCoScreenPage is narrower. */
        ((s32 (*)(u8))RedrawCoScreenPage)(gPlayers[gScreenWork->shownPlayer].co);
        RequestBg0TilemapUpdate();
        RequestBg2TilemapUpdate();
        PlaySoundEffect(SOUND_CURSOR);
    }
}

/*
 * Runs the CO screen each frame: A or B closes it (B also sets the flag tested by the task
 * script), otherwise it handles page and player changes and drawing.
 */
void UpdateCoScreen(void)
{
    u16 pressed;

    pressed = gKeyState->pressed;
    if (pressed & (KEY_A | KEY_B))
    {
        PlaySoundEffect(SOUND_CANCEL);
        EndTaskByScript((s32)gCoScreenTextScript);
        EndCoScreenArmyIcons();
        /* Needed to match: ClearTaskUpdateFunction takes a u8 task index. */
        ClearTaskUpdateFunction(gCurrentTask);
        if (gKeyState->pressed & KEY_B)
        {
            gScriptCancelRequested = 1;
        }
    }
    else
    {
        if (gScreenWork->ignoresButtons != 0)
        {
            /* Keeps the buttons that ended the change of player. */
            gScreenWork->ignoresButtons = pressed & (KEY_A | KEY_B);
        }
        else
        {
            ChangeCoScreenPage();
        }
        UpdateCoScreenPlayerAndSprites();
    }
}

/* Ends the army icon tasks of the CO screen, one per player of the map. */
void EndCoScreenArmyIcons(void)
{
    u16 i;

    for (i = 0; (u32)i < (u32)GetCurrentMapPlayerCount(); i++)
        EndTaskByScript((s32)gCoScreenArmyIconScript);
}

/*
 * Ends the text tasks, clears the text of the CO screen and restores the window colours of the
 * player in turn.
 */
void CleanUpCoScreen(void)
{
    EndTextTasks();
    FillTilemapRect(gBg0TilemapBuffer, 1, 5, TEXT_AREA_WIDTH, 4, BLANK_TILE);
    FillTilemapRect(gBg0TilemapBuffer, 1, 9, 0xF, 0xA, BLANK_TILE);
    RequestBg0TilemapUpdate();
    LoadWindowPalette(gActivePlayer);
}

/* Starts the task script of the CO screen, which shows the CO of each player. */
void OpenCoScreen(void)
{
    CreateTask(gCoScreenScript, 0);
}
