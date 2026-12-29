/*
 * Shop screen: builds and draws the list of items for sale, moves the cursor, shows the shopkeeper
 * and the messages, handles purchases and the exit question, and runs the list animations.
 */

#include "system.h"
#include "text.h"
#include "co.h"
#include "battle.h"
#include "menu.h"
#include "save.h"
#include "title.h"
#include "sound.h"
#include "lib.h"

#define FIXED_GREETINGS  3 /* greetings always given; the random ones come after */
#define RANDOM_GREETINGS 20

#define SHOPKEEPER_PICTURE 0x39 /* index of the shopkeeper picture in gSpriteGraphicsInfo */

/* Saved progress of the player that the shop reads and updates. */
struct PlayerProgress
{
    u8 filler00[0x10];
    s32 points; /* coins the player has */
    u8 filler14[8];
    u8 shopVisitCount; /* number of times the shop was visited */
};

/* Working data of the shop screen, pointed to by gShopScreen. */
struct ShopScreenWork
{
    u8 filler00[0x1E];
    u16 selectedItem; /* highlighted row in the shop list */
    u16 topItem;      /* first item shown in the list */
    u8 filler22[6];
    s32 funds;      /* coins displayed by the shop */
    s32 finalFunds; /* coins once the countdown finishes */
    u8 scrollState; /* 0 = idle, 1 = scrolled, 2 and 3 = smooth scroll steps */
    u8 filler31[1];
    u16 listTilemap[0x400];    /* off-screen tilemap of the item list */
    s16 shopkeeperX;           /* 0 = small portrait shown, -0x38 = off screen */
    u8 screenState;            /* step of the shop script */
    u8 coinCountDirty;         /* 1 = redraw the coin count */
    u8 itemCount;              /* number of items still for sale */
    u8 initialItemCount;       /* number of items for sale when the shop was entered */
    u8 listOpeningStep;        /* step of the opening animation of the list */
    u8 greetingIndex;          /* greeting shown by the shopkeeper */
    u8 farewellMessageIndex;   /* farewell message shown when leaving */
    u8 itemRemovalDelay;       /* delay before the bought item leaves the list */
    u8 leaveRequested;         /* 1 = the player closed the greeting with B */
    u8 greetingCandidates[20]; /* greetings whose condition is met */
    u8 filler851[3];
    void *messageScript; /* event script of the current shop message */
};

/* Entry of the table of greeting conditions: function that tells whether the greeting applies. */
struct GreetingCondition
{
    u8 (*applies)(void);
    u32 filler;
};

/* Entry of the table of greetings: the message script it starts and an unused word. */
struct GreetingTableEntry
{
    void *script;
    u32 filler;
};

extern struct ShopScreenWork *gShopScreen;

/* Graphics and text tables of the shop screen. */
extern u8 gShopCursorTiles;
extern u8 gShopCursorSprite;
extern u8 gShopItemList[];
extern u8 gShopPriceUnitText;
extern u8 gShopHeaderTopTilemap;
extern u8 gShopHeaderLeftTilemap;
extern u8 gShopHeaderRightTilemap;
extern u8 gShopkeeperNameFrameTilemap;
extern u8 gShopkeeperTiles;
extern u8 gShopkeeperPalette;
extern u8 gShopMessageWindowTilemap;
extern u8 gShopkeeperPortraitTiles;
extern u8 gShopWindowTiles;
extern u8 gShopListTopTilemap;
extern u8 gShopItemGlowColors;
extern u8 gShopItemGlowScript;
extern u8 gShopListClosingScript;

extern struct GreetingCondition gShopGreetingConditions[];
extern struct GreetingTableEntry gShopGreetings[];

extern u8 gCoinCountdownSteps[];
extern void *gShopFarewellMessages[];
extern u8 gShopPurchaseMessage;
extern u8 gShopNotEnoughCoinsMessage;
extern u8 gShopDeclinedMessage;
extern u8 gShopSoldOutMessage;
extern u8 gShopExitQuestionMessage;

extern u8 gSprite64x64;
extern u8 gShopkeeperSpriteShape;
extern const u8 gShopSpritesScript[];
extern const u8 gShopScreenScript[];

/* Off-screen x position of the small shopkeeper portrait, in pixels. */
#define SHOPKEEPER_HIDDEN_X (-0x38)

/* Rectangle of the shop message text on background 0, in tiles. */
#define SHOP_MESSAGE_X      7
#define SHOP_MESSAGE_Y      15
#define SHOP_MESSAGE_WIDTH  23
#define SHOP_MESSAGE_HEIGHT 4

/* Tile drawn to erase the shop text, in the message area and in the item list. */
#define SHOP_BLANK_TILE 0x174

/* Size of the off-screen tilemap of the shop item list and of the part of it shown. */
#define SHOP_LIST_WIDTH        17
#define SHOP_LIST_HEIGHT       10
#define SHOP_LIST_VISIBLE_ROWS 8

/* Column offsets of the price and of the price unit in a shop item line. */
#define SHOP_PRICE_X_OFFSET      14
#define SHOP_PRICE_UNIT_X_OFFSET 15

/* Where the arrows around the shop list are drawn. */
#define SHOP_ARROW_X      0x3C
#define SHOP_ARROW_UP_Y   0x2A
#define SHOP_ARROW_DOWN_Y 0x68

/* Window 0 covers the message area at the bottom of the shop screen, in screen pixels. */
#define SHOP_MESSAGE_WINDOW_LEFT   2
#define SHOP_MESSAGE_WINDOW_TOP    0x72
#define SHOP_MESSAGE_WINDOW_RIGHT  (SCREEN_WIDTH - 1)
#define SHOP_MESSAGE_WINDOW_BOTTOM SCREEN_HEIGHT

/* Blending weights of the translucent background 1 frames. */
#define SHOP_BLEND_WEIGHT_A 15
#define SHOP_BLEND_WEIGHT_B 6

/* Shift of the palette field of a tilemap entry. */
#define SHOP_PALETTE_SHIFT 12

/* Key bits of the shop controls. */
#define SHOP_KEY_UP         0x40
#define SHOP_KEY_DOWN       0x80
#define SHOP_KEY_UP_OR_DOWN (SHOP_KEY_UP | SHOP_KEY_DOWN)

/* Tile attribute of the decorative frames of the shop screen. */
#define SHOP_FRAME_ATTR 0x50F8

/* Bottom row of the shop item list in the background 0 tilemap. */
#define SHOP_LIST_BOTTOM_ROW 13

/* Size of one palette, in bytes. */
#define PALETTE_BYTES 0x20

/* Number of steps of the colour cycles of the shop. */
#define PALETTE_CYCLE_STEPS 15

/* Steps of the shop screen script, stored in gShopScreen->screenState. */
enum
{
    SHOP_STATE_SELECT = 0,      /* choosing an item in the list */
    SHOP_STATE_CONFIRM = 1,     /* showing the item description and starting the glow */
    SHOP_STATE_DIALOGUE = 2,    /* waiting for the confirmation answer */
    SHOP_STATE_BUY = 3,         /* unlocking the item and starting the coin countdown */
    SHOP_STATE_COUNT_SOUND = 4, /* playing the countdown sound before the countdown */
    SHOP_STATE_COUNT_COINS = 5, /* counting the coins down */
    SHOP_STATE_REMOVE = 6,      /* removing the item from the list */
    SHOP_STATE_MESSAGE_END = 7, /* waiting for a refusal message to end */
    SHOP_STATE_LEAVE = 8,       /* unhighlighting the item and going back to selection */
    SHOP_STATE_SOLD_OUT = 9,    /* no items left to sell */
    SHOP_STATE_FAREWELL = 10,   /* leaving the shop, farewell message */
    SHOP_STATE_CLOSING = 11     /* closing the list and the screen */
};

/* Prices at or above this value count the coins down slower. */
#define SHOP_SLOW_COUNT_PRICE 999

/* Delay before the bought item leaves the list, in frames. */
#define SHOP_REMOVAL_DELAY 0x2D

/* Sounds played during a purchase. */
#define SOUND_SHOP_COUNT 0x6B
#define SOUND_SHOP_COUGH 0x6C

#define SHOP_MAX_VISITS 0xFF

/* Tile and palette of the coin graphics. */
#define SHOP_COIN_TILE    0x28
#define SHOP_COIN_PALETTE 3

/* Memory destination of the scrolling panel tiles. */
#define SCROLL_PANEL_TILES 0x06001F00
#define SCROLL_PANEL_SIZE  0x100

/*
 * Always returns 1; used in the table of shop item conditions for items that are always for sale.
 */
s32 IsShopItemAlwaysAvailable(void)
{
    return 1;
}

/*
 * Returns 1 if unlock flag 0 is set, otherwise 0; used as the condition of a shop item.
 */
s32 IsUnlockFlag0Set(void)
{
    if (GetUnlockFlag(0) != 0)
        return 1;
    return 0;
}

/* Remembers the message script of the shop and starts it. */
void StartShopMessage(void *script)
{
    gShopScreen->messageScript = script;
    ((s32 (*)())StartEvent)();
}

/*
 * Clears the message text area, sets the dialogue answer to 1, and ends the text task and the
 * remembered message script.
 */
void CloseShopMessage(void)
{
    SetDialogueAnswer(1);
    FillTilemapRect(gBg0TilemapBuffer, SHOP_MESSAGE_X, SHOP_MESSAGE_Y, SHOP_MESSAGE_WIDTH,
                    SHOP_MESSAGE_HEIGHT, SHOP_BLANK_TILE);
    RequestBg0TilemapUpdate();
    EndTaskByScript(&gTextTaskScript);
    EndEventByScript((u32)gShopScreen->messageScript);
}

/* Loads the tiles of the shop list cursor at sprite tile 0x2D and its first colour. */
void LoadShopCursorGraphics(void)
{
    ((s32 (*)(void *, s32))DecompressNow)(&gShopCursorTiles, 0x060105A0);
    LoadPaletteAlt(&gMapListCursorColors, 0x2F0, 2);
}

/*
 * Draws the glowing list cursor at x, y, and arrows above and below the list when more entries
 * exist in that direction.
 */
void DrawShopCursor(u16 x, u16 y)
{
    u16 i;
    u32 paletteStep;

    paletteStep = 16;
    paletteStep = ((u32)(((u32)gFrameCounter % 120U) << 14)) >> paletteStep;
    i = 0;
    do
    {
        LoadPaletteAlt(((((s32)(paletteStep + i)) % 15) * 2) + (&gMapListCursorColors),
                       ((u32)((i << 17) + 0x02F00000)) >> 16, 2);
        i += 1;
    } while ((u32)i <= 7U);
    DrawSprite((s16)x, (s16)y, &gShopCursorSprite, 0x742D);
    if ((u32)gShopScreen->itemCount > 3U)
    {
        if (gShopScreen->topItem != 0)
            DrawBobbingArrow(SHOP_ARROW_X, SHOP_ARROW_UP_Y, 4);
        if (gShopItemList[gShopScreen->topItem + 4] != MENU_ITEMS_END)
            DrawBobbingArrow(SHOP_ARROW_X, SHOP_ARROW_DOWN_Y, 5);
    }
}

/*
 * Draws one shop list line at column, row of the given tilemap: name of item, its price and the
 * price unit, with the given text palette.
 */
void DrawShopItemRow(u8 column, u8 row, u16 *tilemap, u16 item, s32 palette)
{
    DrawTextImmediately(column, row, tilemap, gShopItems[item].name, (u16)(palette << SHOP_PALETTE_SHIFT), 0);
    DrawNumber(column + SHOP_PRICE_X_OFFSET, row, tilemap, gShopItems[item].price,
               (u16)(palette << SHOP_PALETTE_SHIFT), 0);
    DrawTextImmediately(column + SHOP_PRICE_UNIT_X_OFFSET, row, tilemap, &gShopPriceUnitText,
                        (u16)(palette << SHOP_PALETTE_SHIFT), 0);
}

/*
 * Redraws the visible shop items into the off-screen list tilemap, starting at list entry firstItem;
 * extraLines is the number of extra lines to draw beyond four.
 */
void DrawShopItemList(u16 extraLines, u16 firstItem)
{
    u16 i;

    ResetStringCache(0);
    FillTilemapRect(gShopScreen->listTilemap, 0, 0, SHOP_LIST_WIDTH, SHOP_LIST_HEIGHT, SHOP_BLANK_TILE);
    for (i = 0; i < extraLines + 4; i++)
    {
        if (gShopItemList[firstItem + i] == MENU_ITEMS_END)
            break;
        DrawShopItemRow(0, (u8)(i << 1), gShopScreen->listTilemap, gShopItemList[firstItem + i], 3);
    }
}

/*
 * While a scroll is in progress, redraws the item list and copies its visible part to background
 * 0, passing through a half-entry step so that the scroll looks smooth.
 */
void UpdateShopListScroll(void)
{
    u16 topItem;
    u16 extraLines;
    u16 i;
    u16 j;
    s32 column;

    topItem = gShopScreen->topItem;
    if (gShopScreen->scrollState != 0)
    {
        extraLines = 0;
        switch (gShopScreen->scrollState)
        {
        case 1:
            gShopScreen->scrollState = extraLines;
            break;
        case 3:
            topItem = topItem - 1;
        case 2:
            extraLines = extraLines + 1;
            gShopScreen->scrollState = 1;
            break;
        }
        DrawShopItemList(extraLines, topItem);
        for (j = 0; j < SHOP_LIST_VISIBLE_ROWS; j++)
        {
            for (i = 0; i < SHOP_LIST_WIDTH; i++)
            {
                column = i + 1;
                gBg0TilemapBuffer[((j + 5) << 5) + column] =
                    gShopScreen->listTilemap[((j + extraLines) << 5) + i];
            }
        }
        RequestBg0TilemapUpdate();
    }
}

/*
 * Prepares the shop screen: builds the list of items for sale, resets the working data and loads
 * the frames, shopkeeper pictures, title, coin icon and palettes.
 */
void LoadShopScreen(void)
{
    u16 count;

    BuildShopItemList(&gShopItemList[0]);
    gShopScreen->scrollState = 0;
    gShopScreen->screenState = 0;
    gShopScreen->leaveRequested = 0;
    gShopScreen->shopkeeperX = SHOPKEEPER_HIDDEN_X;
    gShopScreen->listOpeningStep = 0;
    LoadWindowGraphics(0);
    Decompress(&gShopWindowTiles, ((((*(u32 *)&gBg0Cnt) << 28) >> 30) << 14) + 0x06002EA0);
    LoadPalette(&gCommonSpritePalette, 0x140, 0x20);
    LoadCursorGraphics();
    gShopScreen->selectedItem = gShopScreen->topItem = 0;
    gShopScreen->funds = gShopScreen->finalFunds = ((struct PlayerProgress *)gPlayerProgress)->points;
    ResetStringCache(0);
    for (count = 0; gShopItemList[count] != MENU_ITEMS_END; count++)
    {
        AppendCharacters(gShopItems[gShopItemList[count]].name);
    }
    gShopScreen->itemCount = gShopScreen->initialItemCount = count;
    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    /* Both arguments are ignored by LoadShopCursorGraphics. */
    ((s32 (*)(s32, s32))LoadShopCursorGraphics)(
        2, (u32)(((gShopScreen->selectedItem - gShopScreen->topItem) << 20) + 0x290000) >> 16);
    LoadSpritePicture(0x4F, SHOPKEEPER_PICTURE);
    LoadPalette((gSpriteGraphicsInfo[SHOPKEEPER_PICTURE].data.picture.palette << 5) + &gSpritePalettes, 0x280,
                0x20);
    LoadMenuBackground_MenuBackground(0, 0, 1);
    LoadPalette(&gWindowTextPalette, 0x60, 0x20);
    LoadPalette(&gPanelPalette, 0xA0, 0x20);
    DrawTilemapRect(gBg1TilemapBuffer, (u16 *)&gShopHeaderTopTilemap, 0, 1, 0x50F8);
    DrawTilemapRect(gBg1TilemapBuffer, (u16 *)&gShopHeaderLeftTilemap, 0, 2, 0x50F8);
    DrawTilemapRect(gBg1TilemapBuffer, (u16 *)&gShopHeaderRightTilemap, 9, 2, 0x50F8);
    DrawTilemapRect(gBg1TilemapBuffer, (u16 *)&gShopkeeperNameFrameTilemap, 0x13, 0xC, 0x50F8);
    DrawTilemapRect(gBg2TilemapBuffer, (u16 *)&gShopMessageWindowTilemap, 0, 0xE, 0x8330);
    LoadScreenTitle(3, 0, 5, 0);
    ((s32 (*)(void *, s32))DecompressNow)(&gShopkeeperTiles, 0x060113E0);
    LoadPalette(&gShopkeeperPalette, 0x2C0, 0x20);
    ((s32 (*)(void *, s32))DecompressNow)(&gShopkeeperPortraitTiles, 0x06010BE0);
    LoadCoNameGraphics(0, 0x53, 1);
    LoadPalette(&gWindowTextPalette, 0x300, 0x20);
    gShopScreen->coinCountDirty = 1;
    LoadCoinGraphics(0x28, 3);
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
}

/*
 * Sets hardware window 0 over the message area at the bottom of the shop screen and makes the
 * background 1 frames translucent outside it.
 */
void SetupShopWindowAndBlend(void)
{
    ResetWindowRegisters();

    gDispCnt.window0Enabled = 1;
    gWindow0Left = SHOP_MESSAGE_WINDOW_LEFT;
    gWindow0Top = SHOP_MESSAGE_WINDOW_TOP;
    gWindow0Right = SHOP_MESSAGE_WINDOW_RIGHT;
    gWindow0Bottom = SHOP_MESSAGE_WINDOW_BOTTOM;

    gWindowInside.window0Bg0 = 1;
    gWindowInside.window0Bg1 = 1;
    gWindowInside.window0Bg2 = 1;
    gWindowInside.window0Bg3 = 1;
    gWindowInside.window0Sprites = 1;

    ((struct WindowInsideControl *)&gWindowOutside)->window0Bg0 = 1;
    ((struct WindowInsideControl *)&gWindowOutside)->window0Bg1 = 1;
    ((struct WindowInsideControl *)&gWindowOutside)->window0Bg2 = 1;
    ((struct WindowInsideControl *)&gWindowOutside)->window0Bg3 = 1;
    ((struct WindowInsideControl *)&gWindowOutside)->window0Sprites = 1;
    ((struct WindowInsideControl *)&gWindowOutside)->window0Blend = 1;

    ResetBlendRegisters();

    gBlendCnt.effect = 1;
    gBlendCnt.firstTargetBg1 = 1;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendCnt.secondTargetSprites = 1;

    gBlendWeightA = SHOP_BLEND_WEIGHT_A;
    gBlendWeightB = SHOP_BLEND_WEIGHT_B;
}

/*
 * Moves the small shopkeeper portrait 8 pixels left until it is off screen; returns the distance
 * left, 0 when finished.
 */
u16 SlideShopkeeperPortraitOut(void)
{
    u16 *position;
    s32 newX;
    u16 positionX;

    position = (u16 *)&gShopScreen->shopkeeperX;
    positionX = *position;
    if ((s32)(s16)(*position) > SHOPKEEPER_HIDDEN_X)
    {
        newX = 8; /* the two steps are needed to match */
        newX = positionX - newX;
    }
    else
    {
        newX = (u16)SHOPKEEPER_HIDDEN_X;
    }
    *position = newX;
    return gShopScreen->shopkeeperX - SHOPKEEPER_HIDDEN_X;
}

/*
 * Moves the small shopkeeper portrait 8 pixels right until it reaches its place; returns its x
 * position, 0 when finished.
 */
u16 SlideShopkeeperPortraitIn(void)
{
    s16 *position;
    u16 positionX;

    position = (s16 *)&gShopScreen->shopkeeperX;
    positionX = *position;
    if ((s32)(s16)positionX < 0)
        *position = positionX + 8;
    else
        *position = 0;
    return gShopScreen->shopkeeperX;
}

/*
 * Moves the shop list selection with Up and Down, starts a list scroll when the selection nears
 * the edge, and continues any scroll in progress.
 */
void MoveShopCursor(void)
{
    struct ShopScreenWork *screen = gShopScreen;
    u16 selection;
    u16 top;
    u32 nextItem;
    u32 idx;
    s32 difference;
    u8 *list;

    if (screen->scrollState == 0 && (SHOP_KEY_UP_OR_DOWN & gKeyState->repeated) != 0)
    {
        if (SHOP_KEY_UP & gKeyState->repeated)
        {
            selection = screen->selectedItem;
            if (selection == 0)
                return;
            screen->selectedItem = selection - 1;
            selection = screen->selectedItem;
            if (selection == screen->topItem && selection != 0)
            {
                screen->topItem = selection - 1;
                screen->scrollState = 2;
            }
        }
        else
        {
            list = gShopItemList;
            nextItem = screen->selectedItem + 1;
            if (list[nextItem] == MENU_ITEMS_END)
                return;
            screen->selectedItem = nextItem;
            top = screen->topItem;
            difference = screen->selectedItem - top;
            if (difference == 3 && ((idx = top + 4), list[idx] != MENU_ITEMS_END))
            {
                screen->topItem = top + 1;
                screen->scrollState = difference;
            }
        }
        PlaySoundEffect(SOUND_CURSOR);
    }
    UpdateShopListScroll();
}

/*
 * Once the shopkeeper portrait is in place, starts a greeting: fixed ones for the first two
 * visits, one for an empty shop, otherwise a random one among those whose condition is met.
 */
void StartShopGreeting(void)
{
    u8 count = 1;
    u8 i;

    if (SlideShopkeeperPortraitIn() == 0)
    {
        gShopScreen->greetingIndex = ((struct PlayerProgress *)gPlayerProgress)->shopVisitCount;
        if (((struct PlayerProgress *)gPlayerProgress)->shopVisitCount > 1)
        {
            if (gShopScreen->itemCount != 0)
            {
                count = 0;
                for (i = 0; i < RANDOM_GREETINGS; i++)
                {
                    if (gShopGreetingConditions[i + FIXED_GREETINGS].applies() == 1)
                    {
                        gShopScreen->greetingCandidates[count] = i;
                        count++;
                    }
                }
                gShopScreen->greetingIndex =
                    gShopScreen->greetingCandidates[(u32)gFrameCounter % count] + FIXED_GREETINGS;
            }
            else
            {
                gShopScreen->greetingIndex = 2;
            }
        }
        if (count != 0)
            StartShopMessage(gShopGreetings[gShopScreen->greetingIndex].script);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Waits for the greeting to end, then slides the portrait out and clears the text; the B button
 * closes the message and flags an early exit from the shop.
 */
void WaitForShopGreeting(void)
{
    if (gKeyState->unfilteredPressed & 2)
    {
        CloseShopMessage();
        gShopScreen->leaveRequested += 1;
    }
    if (gShopScreen->itemCount == 0 || gShopScreen->leaveRequested != 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    if (IsAnyEventActive() == 0 && SlideShopkeeperPortraitOut() == 0)
    {
        gShopScreen->greetingIndex += 1;
        if (gShopScreen->itemCount != 0)
            FillTilemapRect(gBg0TilemapBuffer, SHOP_MESSAGE_X, SHOP_MESSAGE_Y, SHOP_MESSAGE_WIDTH,
                            SHOP_MESSAGE_HEIGHT, SHOP_BLANK_TILE);
        PlaySoundEffect(0x71);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Resets the step counter of the shop list opening animation. */
void ResetShopListOpening(struct Task *task)
{
    task->work.shopListAnimation.step = 0;
}

/*
 * Unrolls the shop item list upward one row per step, using the step counter of the task; skipped
 * if the shop is empty or the player is leaving.
 */
void AnimateShopListOpening(struct Task *task)
{
    s32 step;
    s8 lines;
    u8 i;
    u8 j;

    if (gShopScreen->itemCount == 0 || gShopScreen->leaveRequested != 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    step = task->work.shopListAnimation.step;
    switch (step)
    {
    case 0:
        gShopScreen->listOpeningStep += 1;
        DrawShopItemList(0, 0);
        break;
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
        lines = (u8)task->work.shopListAnimation.step - 1;
        for (i = 0; i < lines; i++)
        {
            for (j = 0; j < SHOP_LIST_WIDTH; j++)
            {
                u16 *tilemap = gBg0TilemapBuffer;
                s32 row = i + SHOP_LIST_BOTTOM_ROW;
                s32 column = ((row - lines) << 5) + j;
                column++;
                tilemap[column] = gShopScreen->listTilemap[(i << 5) + j];
            }
        }
        break;
    }
    DrawTilemapRect(gBg1TilemapBuffer, (u16 *)&gShopListTopTilemap, 0,
                    (u16)(SHOP_LIST_BOTTOM_ROW - (u16)task->work.shopListAnimation.step), SHOP_FRAME_ATTR);
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    if (++task->work.shopListAnimation.step > 9)
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Rolls the shop item list back down one row per step, using the step counter of the task, then
 * ends.
 */
void AnimateShopListClosing(struct Task *task)
{
    u16 step;
    u8 i;
    u8 j;
    s32 idx;

    step = task->work.shopListAnimation.step;
    if (task->work.shopListAnimation.step <= 9)
    {
        FillTilemapRect(gBg0TilemapBuffer, 0, step + 5, SHOP_LIST_WIDTH + 1, 1, SHOP_BLANK_TILE);
        for (i = 0; i < 7 - task->work.shopListAnimation.step; i++)
        {
            for (j = 0; j < SHOP_LIST_WIDTH; j++)
            {
                idx = ((task->work.shopListAnimation.step + 6) << 5) + j + 1;
                gBg0TilemapBuffer[idx] = gShopScreen->listTilemap[(i << 5) + j];
            }
        }
    }
    else
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
    FillTilemapRect(gBg1TilemapBuffer, 0, task->work.shopListAnimation.step + 4, SHOP_LIST_WIDTH + 1, 1,
                    SHOP_BLANK_TILE);
    DrawTilemapRect(gBg1TilemapBuffer, (u16 *)&gShopListTopTilemap, 0, task->work.shopListAnimation.step + 5,
                    SHOP_FRAME_ATTR);
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    task->work.shopListAnimation.step += 1;
}

/* Redraws the selected shop item with the separate palette used for the glow effect. */
void HighlightSelectedShopItem(void)
{
    u16 item;

    LoadPalette(&gWindowTextPalette, 0x80, PALETTE_BYTES);
    item = gShopScreen->selectedItem;
    DrawShopItemRow(1, (item - gShopScreen->topItem) * 2 + 5, gBg0TilemapBuffer, gShopItemList[item], 4);
    RequestBg0TilemapUpdate();
}

/* Cycles four colours of the highlight palette so that the chosen shop item glows. */
void AnimateShopItemGlow(void)
{
    u8 frame;
    u8 i;

    frame = (u8)(((u32)gFrameCounter % 120U) >> 2);
    i = 0;
    do
    {
        LoadPaletteAlt(((((s32)(frame + i)) % PALETTE_CYCLE_STEPS) * 2) + &gShopItemGlowColors,
                       (u32)((i << 0x11) + 0x900000) >> 0x10, 2);
        i += 1;
    } while ((u32)i <= 3U);
}

/* Ends the glow task and redraws the selected shop item in its normal colours. */
void UnhighlightSelectedShopItem(void)
{
    u16 item;

    EndTaskByScript(&gShopItemGlowScript);
    item = gShopScreen->selectedItem;
    DrawShopItemRow(1, (item - gShopScreen->topItem) * 2 + 5, gBg0TilemapBuffer, gShopItemList[item], 3);
    RequestBg0TilemapUpdate();
}

/*
 * Runs the shop step by step: choosing an item, confirming, checking the coins, unlocking the
 * item, counting the coins down, removing it from the list, and leaving.
 */
void UpdateShopScreen(void)
{
    u16 countdownSteps[2];
    s32 leaving = 0;
    u16 i;

    CopyMemory_StringMemory(countdownSteps, gCoinCountdownSteps, 4);
    if (gShopScreen->leaveRequested != 0)
    {
        if (SlideShopkeeperPortraitIn() != 0)
            return;
        StartShopMessage(gShopFarewellMessages[0]);
        gShopScreen->screenState = SHOP_STATE_CLOSING;
    }
    switch (gShopScreen->screenState)
    {
    case SHOP_STATE_SELECT:
        if (gShopScreen->itemCount != 0)
        {
            MoveShopCursor();
            if (gKeyState->pressed & 2)
                leaving = 1;
        }
        else
        {
            if (gKeyState->unfilteredPressed & 2)
                CloseShopMessage();
            if (IsAnyEventActive() != 0)
                break;
            leaving = 1;
        }
        if (leaving == 1)
        {
            gDispCnt.window0Enabled = 0;
            gShopScreen->screenState = SHOP_STATE_FAREWELL;
            break;
        }
        if (gShopScreen->itemCount == 0)
            return;
        if (gKeyState->pressed & 1)
            gShopScreen->screenState++;
        break;
    case SHOP_STATE_CONFIRM:
        if (SlideShopkeeperPortraitIn() != 0)
            break;
        StartShopMessage(gShopItems[gShopItemList[gShopScreen->selectedItem]].purchaseMessage);
        CreateTaskGetIndex(&gShopItemGlowScript, 0);
        gShopScreen->screenState++;
        break;
    case SHOP_STATE_DIALOGUE:
        if (gKeyState->unfilteredPressed & 2)
        {
            CloseShopMessage();
            gShopScreen->screenState = SHOP_STATE_LEAVE;
            break;
        }
        if (IsAnyEventActive() != 0)
            break;
        gShopScreen->itemRemovalDelay = 0;
        if (gDialogueAnswer == 1)
        {
            StartShopMessage(&gShopDeclinedMessage);
            gShopScreen->screenState = SHOP_STATE_MESSAGE_END;
        }
        else if (gShopScreen->funds < gShopItems[gShopItemList[gShopScreen->selectedItem]].price)
        {
            StartShopMessage(&gShopNotEnoughCoinsMessage);
            gShopScreen->screenState = SHOP_STATE_MESSAGE_END;
        }
        else
        {
            StartShopMessage(&gShopPurchaseMessage);
            gShopScreen->screenState++;
        }
        break;
    case SHOP_STATE_BUY:
        if (IsAnyEventActive() != 0)
            break;
        gShopScreen->itemRemovalDelay = SHOP_REMOVAL_DELAY;
        gShopScreen->finalFunds =
            gShopScreen->funds - gShopItems[gShopItemList[gShopScreen->selectedItem]].price;
        UnlockShopItem(gShopItemList[gShopScreen->selectedItem]);
        DrawShopItemRow(1, (gShopScreen->selectedItem - gShopScreen->topItem) * 2 + 5, gBg0TilemapBuffer,
                        gShopItemList[gShopScreen->selectedItem], 4);
        RequestBg0TilemapUpdate();
        gShopScreen->screenState++;
        break;
    case SHOP_STATE_COUNT_SOUND:
        PlaySoundEffect(SOUND_SHOP_COUNT);
        gShopScreen->screenState++;
    case SHOP_STATE_COUNT_COINS:
        if (gFrameCounter & 1)
        {
            gShopScreen->funds -= countdownSteps
                [gShopItems[gShopItemList[gShopScreen->selectedItem]].price > SHOP_SLOW_COUNT_PRICE ? 1 : 0];
            if (gShopScreen->funds < gShopScreen->finalFunds)
            {
                gShopScreen->funds = gShopScreen->finalFunds;
                SpendPoints(gShopItems[gShopItemList[gShopScreen->selectedItem]].price);
                FillTilemapRect(gBg0TilemapBuffer, SHOP_MESSAGE_X, SHOP_MESSAGE_Y, SHOP_MESSAGE_WIDTH,
                                SHOP_MESSAGE_HEIGHT, SHOP_BLANK_TILE);
                PlaySoundEffect(SOUND_SHOP_COUGH);
                gShopScreen->screenState++;
            }
            gShopScreen->coinCountDirty = 1;
            RequestBg0TilemapUpdate();
        }
        break;
    case SHOP_STATE_REMOVE:
        if (SlideShopkeeperPortraitOut() != 0)
            break;
        if (gShopScreen->itemRemovalDelay != 0)
        {
            gShopScreen->itemRemovalDelay--;
            break;
        }
        for (i = gShopScreen->selectedItem; i < gShopScreen->itemCount; i++)
        {
            gShopItemList[i] = gShopItemList[i + 1];
            if (gShopItemList[i + 1] == MENU_ITEMS_END)
            {
                gShopScreen->itemCount--;
                if (gShopScreen->topItem != 0 && gShopScreen->itemCount - gShopScreen->topItem < 4)
                {
                    gShopScreen->topItem--;
                    if (gShopScreen->selectedItem != gShopScreen->itemCount)
                        gShopScreen->selectedItem--;
                }
                if (gShopScreen->selectedItem >= gShopScreen->itemCount)
                    gShopScreen->selectedItem--;
                gShopScreen->scrollState = 1;
                UpdateShopListScroll();
                gShopScreen->screenState++;
                break;
            }
        }
        if (gShopScreen->itemCount == 0)
            gShopScreen->screenState = SHOP_STATE_SOLD_OUT;
        break;
    case SHOP_STATE_MESSAGE_END:
        if (gKeyState->unfilteredPressed & 2)
            CloseShopMessage();
        if (IsAnyEventActive() != 0)
            break;
        gShopScreen->screenState = SHOP_STATE_LEAVE;
        break;
    case SHOP_STATE_LEAVE:
        if (SlideShopkeeperPortraitOut() != 0)
            break;
        UnhighlightSelectedShopItem();
        gShopScreen->screenState = SHOP_STATE_SELECT;
        break;
    case SHOP_STATE_SOLD_OUT:
        if (SlideShopkeeperPortraitIn() != 0)
            break;
        StartShopMessage(&gShopSoldOutMessage);
        gShopScreen->screenState = SHOP_STATE_SELECT;
        break;
    case SHOP_STATE_FAREWELL:
        if (gShopScreen->itemCount == gShopScreen->initialItemCount)
        {
            if (SlideShopkeeperPortraitIn() != 0)
                break;
            gShopScreen->farewellMessageIndex = gFrameCounter & 3;
            StartShopMessage(gShopFarewellMessages[gShopScreen->farewellMessageIndex]);
        }
        gShopScreen->screenState = SHOP_STATE_CLOSING;
        break;
    case SHOP_STATE_CLOSING:
        if (gShopScreen->listOpeningStep != 0)
            CreateTaskGetIndex(&gShopListClosingScript, 0);
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    if (gShopScreen->itemCount != 0)
        DrawShopCursor(2, (gShopScreen->selectedItem - gShopScreen->topItem) * 16 + 0x29);
}

/* Lets the shop task script continue once the current message is finished. */
void WaitForShopMessage(void)
{
    if (IsAnyEventActive() == 0)
        ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * When the previous message is over and the portrait is in place, starts the question asked on
 * leaving the shop after a purchase.
 */
void StartShopExitQuestion(void)
{
    if (IsAnyEventActive() == 0 && SlideShopkeeperPortraitIn() == 0)
    {
        StartShopMessage(&gShopExitQuestionMessage);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Waits for the exit question to end and sets the task script flag if the player answered No. */
void CheckShopExitAnswer(void)
{
    if (IsAnyEventActive() == 0)
    {
        if (gDialogueAnswer == 1)
            gScriptCancelRequested = gDialogueAnswer;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Draws every frame the sprites of the shop: screen title, shopkeeper, name, small portrait and
 * coin count.
 */
void DrawShopSprites(void)
{
    DrawSprite(0x50, 3, &gSprite32x8, 0x404F);
    DrawScreenTitle(0, 5);
    DrawCoName(0xAC, 0x60, 0, 0x53, 8);
    DrawSprite(0x90, 0, &gShopkeeperSpriteShape, 0x6C9F);
    DrawSprite((((*(u16 *)&gShopScreen->shopkeeperX) + 2) & 0x1FF) | 0x1000, 0x70, &gSprite64x64, 0x605F);
    DrawCoinCount(SHOP_COIN_TILE, SHOP_COIN_PALETTE, *(u16 *)&gShopScreen->funds, 0x10, 1,
                  gShopScreen->coinCountDirty, 0x3000);
    if (gShopScreen->coinCountDirty != 0)
    {
        gShopScreen->coinCountDirty = 0;
        RequestBg0TilemapUpdate();
    }
    AnimateArrowTiles();
}

/* Starts the task that draws the shop sprites every frame. */
void StartShopSpritesTask(void)
{
    CreateTaskGetIndex(gShopSpritesScript, 0);
}

/*
 * Stops the farewell message, the item glow task and the sprite task, and adds one to the saved
 * number of shop visits (at most 255).
 */
void CloseShopScreen(void)
{
    EndEventByScript(gShopFarewellMessages[gShopScreen->farewellMessageIndex]);
    EndTaskByScript(&gShopItemGlowScript);
    EndTaskByScript(&gShopSpritesScript);
    if (((struct PlayerProgress *)gPlayerProgress)->shopVisitCount != SHOP_MAX_VISITS)
        ((struct PlayerProgress *)gPlayerProgress)->shopVisitCount++;
}

/*
 * Copies eight background tiles to video memory and registers the function that scrolls the menu
 * background every frame.
 */
void StartShopBackgroundScroll(void)
{
    CopyMemory(&gPanelTiles, SCROLL_PANEL_TILES, SCROLL_PANEL_SIZE);
    AddFrameCallback(&ScrollMenuBackground + 1);
}

/*
 * Sets the task script flag if the number of items for sale has not changed since the shop was
 * entered, so that the script can skip the exit question.
 */
void CheckNothingBought(void)
{
    if (gShopScreen->itemCount == gShopScreen->initialItemCount)
        gScriptCancelRequested = 1;
}

/* Starts the task script that runs the whole shop screen. */
void StartShopScreen(void)
{
    CreateTask(gShopScreenScript, 0);
}
