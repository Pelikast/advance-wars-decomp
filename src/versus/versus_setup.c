/*
 * Versus setup screen: key routing for the local players, the arrows and cursors, the seven
 * rule items and their values, the team signs and the player panels.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "link.h"
#include "title.h"
#include "lib.h"

#define RULE_TILE_BASE        0x6000
#define RULE_ON_OFF_TILE_BASE 0x6080
#define RULE_OFF_TILE         0x6098
#define RULE_DIGIT_TILE       0x6104

/* Choice and number of choices of a rule item, kept in unnamed bytes of its work area. */
#define RULE_ITEM_CHOICE(item)       ((item)->filler47[1])
#define RULE_ITEM_CHOICE_COUNT(item) ((item)->filler47[4])

/* DrawSprite is called as returning s32 with a void pointer shape in this file. */
typedef s32 (*DrawSpriteS32)(s32, s32, void *, s32);

extern u32 gUpArrowLastFrame;
extern s16 gUpArrowX;
extern s16 gUpArrowY;
extern u8 gUpArrowSpriteShape[];

extern u32 gDownArrowLastFrame;
extern s16 gDownArrowX;
extern s16 gDownArrowY;
extern u8 gDownArrowSpriteShape[];
extern u8 gArrowBobOffsets2[];

extern u8 gCursorTopLeftSpriteShape[];
extern u8 gCursorTopRightSpriteShape[];
extern u8 gCursorBottomLeftSpriteShape[];
extern u8 gCursorBottomRightSpriteShape[];
extern u8 gCoPortraitCursorSpriteShape[];

extern u8 gSpriteShape32x16[];
extern u8 gSpriteShape32x32[];
extern u8 gSpriteShape32x32Scaled[];
extern u8 gSpriteShape32x8[];
extern u8 gSpriteShape8x8[];

extern u8 gRuleItemScript;
extern const u8 gWeatherRuleValueTiles[];
extern const u8 gBattleAnimationRuleValueTiles[];

extern s16 gRuleItemEntryOffsets[];

typedef s32 (*DrawSpriteU32)(s32, s32, void *, u32);

extern s16 gTeamSignRisePositions[];
extern s16 gTeamSignDropOffsets[];

extern s16 gPlayerPanelMoveOffsets[];
extern s16 gPlayerPanelEntryOffsets[];

extern u8 gSpriteShape16x16[];

/* Sprite coordinates are wrapped into the OAM fields: 9 bits for x and 8 bits for y. */
#define SPRITE_X_BIAS 0x200
#define SPRITE_X_MASK 0x1FF
#define SPRITE_Y_BIAS 0x100
#define SPRITE_Y_MASK 0xFF

/* Positions of the parts of a rule item, relative to its x and y. */
#define RULE_ITEM_LABEL_DY         0xF8  /* the label is 8 pixels above the item */
#define RULE_ITEM_VALUE_DY         0xC   /* the value is 12 pixels below the item */
#define RULE_ITEM_VALUE_DY_WRAPPED 0x10C /* the same, with the 8-bit y bias */
#define RULE_ON_OFF_TILE_STEP      4

/* Tile and palette words of the cursors. */
#define CO_PORTRAIT_CURSOR_TILE 0xD000
#define CONTROLLER_CURSOR_TILE  0xD166
#define CONTROLLER_CURSOR_DX    0x1A /* the cursor starts 6 pixels left of the label */

/* Value written by SplitNumberIntoDigits for a digit that is not shown. */
#define DIGIT_NONE 0xFF

/* First index of gRuleItemEntryOffsets, the slide starts there and counts down to 0. */
#define RULE_ITEM_ENTRY_STEPS 0x10

/* A rule item is off screen once y plus the margin is above the limit. */
#define RULE_ITEM_EXIT_MARGIN 0x20
#define RULE_ITEM_EXIT_LIMIT  0xC0U

/* 10000 is the only five-digit funds value, that is 100 hundreds. */
#define FUNDS_FIVE_DIGITS_HUNDREDS 0x64

/* X offsets of the tens and units digits of the two-digit rules. */
#define RULE_DIGIT_TENS_X  8
#define RULE_DIGIT_UNITS_X 0x10

/* X offsets of the digits and of the two zeros of the funds rule. */
#define FUNDS_DIGIT_0_DX 1
#define FUNDS_DIGIT_1_DX 4
#define FUNDS_DIGIT_2_DX 0xA
#define FUNDS_ZERO_0_DX  0x10
#define FUNDS_ZERO_1_DX  0x16

/* Rule numbers of the items of the rules screen, in the order of the item table. */
enum
{
    RULE_FOG,
    RULE_WEATHER,
    RULE_FUNDS,
    RULE_DAY_LIMIT,
    RULE_CAPTURE_LIMIT,
    RULE_CO_POWERS,
    RULE_ANIMATION,
    RULE_COUNT
};

/* Staircase positions of the seven rule items: each one is lower and further right. */
#define RULE_ITEM_START_X 7
#define RULE_ITEM_START_Y 0x54
#define RULE_ITEM_STEP_X  0x20
#define RULE_ITEM_STEP_Y  8

/* A team sign slides through the entries of its table, starting at this index down to 0. */
#define TEAM_SIGN_SLIDE_STEPS 0xB

/* Where the team sign ends its drop from the top. */
#define TEAM_SIGN_DROP_REST_Y 0x4E

/* Acceleration of a team sign walking off screen, and how far outside it is considered gone. */
#define TEAM_SIGN_EXIT_UP_ACCELERATION   (-2)
#define TEAM_SIGN_EXIT_DOWN_ACCELERATION 2
#define TEAM_SIGN_EXIT_MARGIN            0x20

/* Team sign tiles: one 32x32 picture, 16 tiles, per team, shifted 4 pixels further down. */
#define TEAM_SIGN_TILE_BASE 0x70C4
#define TEAM_SIGN_Y_STEP    4

/* Controller label tiles: one 32x16 picture, 8 tiles, per player; a shared one for the computer. */
#define CONTROLLER_LABEL_TILE_BASE     0x4146
#define CONTROLLER_LABEL_TILE_STEP     8
#define CONTROLLER_LABEL_COMPUTER_TILE 0x413E

/* The controller label starts 6 pixels left of the panel, under its cursor. */
#define CONTROLLER_LABEL_DX (-6)

/* Army badge tiles: one 16x16 picture, 4 tiles, per army. */
#define PLAYER_BADGE_TILE_BASE 0x820C

/* The badge is drawn 3 pixels right and 5 pixels below the panel. */
#define PLAYER_BADGE_DX 3
#define PLAYER_BADGE_DY 5

/* Where the controller label and the badge sit relative to a player panel. */
#define PLAYER_PANEL_LABEL_DX 0x20
#define PLAYER_PANEL_BADGE_DY 0x10
#define PLAYER_PANEL_NAME_DY  0x1C /* the name under the portrait, 8 pixels below the cursor */

/* Height of a player panel's delete/insert step, and the place it rests at each end. */
#define PLAYER_PANEL_MOVE_STEPS 0xC
#define PLAYER_PANEL_Y_UP       0x24
#define PLAYER_PANEL_Y_DOWN     0x40

/* Number of frames an entry animation of a player panel lasts. */
#define PLAYER_PANEL_ENTRY_STEPS 0xE

/*
 * Copies the current key state to player entry 1 if L is held, entry 2 if R is held, or entry 0 if
 * neither is, apparently so that one console can act for several players during tests.
 */
void RouteKeysToPlayers(void)
{
    if (gKeyState->held & KEY_L)
        gKeyStates[1] = *gKeyState;

    if (gKeyState->held & KEY_R)
        gKeyStates[2] = *gKeyState;

    if (!(gKeyState->held & (KEY_L | KEY_R)))
        gKeyStates[0] = *gKeyState;
}

/* Draws a bobbing up arrow at x, y, gliding from its position on the previous frame. */
void DrawUpArrow(s32 x, s32 y)
{
    if (gUpArrowLastFrame == gFrameCounter - 1)
    {
        x = (gUpArrowX + x) / 2;
        y = (gUpArrowY + y) / 2;
    }
    DrawSprite((s16)x, (s16)(y - gArrowBobOffsets2[(gFrameCounter >> 3) & 3]), (s32)gUpArrowSpriteShape, 0);
    gUpArrowLastFrame = gFrameCounter;
    gUpArrowX = x;
    gUpArrowY = y;
}

/* Draws a bobbing down arrow at x, y, gliding from its position on the previous frame. */
void DrawDownArrow(s32 x, s32 y)
{
    if (gDownArrowLastFrame == gFrameCounter - 1)
    {
        x = (gDownArrowX + x) / 2;
        y = (gDownArrowY + y) / 2;
    }
    DrawSprite((s16)x, (s16)(y + gArrowBobOffsets2[(gFrameCounter >> 3) & 3]), (s32)gDownArrowSpriteShape, 0);
    gDownArrowLastFrame = gFrameCounter;
    gDownArrowX = x;
    gDownArrowY = y;
}

/*
 * Draws the four corner sprites of a rectangular cursor at x, y, spaced by width and height.
 */
void DrawCursorCorners(s32 x, s32 y, s32 width, s32 height)
{
    u16 leftX;
    u16 rightX;
    u16 topY;
    u16 bottomY;

    leftX = (x + SPRITE_X_BIAS) & SPRITE_X_MASK;
    topY = (y + SPRITE_Y_BIAS) & SPRITE_Y_MASK;
    ((DrawSpriteS32)DrawSprite)(leftX, topY, gCursorTopLeftSpriteShape, 0);
    rightX = (x + width + SPRITE_X_BIAS) & SPRITE_X_MASK;
    ((DrawSpriteS32)DrawSprite)(rightX, topY, gCursorTopRightSpriteShape, 0);
    bottomY = (y + height + SPRITE_Y_BIAS) & SPRITE_Y_MASK;
    ((DrawSpriteS32)DrawSprite)(leftX, bottomY, gCursorBottomLeftSpriteShape, 0);
    ((DrawSpriteS32)DrawSprite)(rightX, bottomY, gCursorBottomRightSpriteShape, 0);
}

/* Draws at x, y the 32x40 cursor that surrounds the CO portrait and name in a player panel. */
void DrawCoPortraitCursor(s32 x, s32 y)
{
    DrawSprite((x + SPRITE_X_BIAS) & SPRITE_X_MASK, (y + SPRITE_Y_BIAS) & SPRITE_Y_MASK,
               (s32)gCoPortraitCursorSpriteShape, CO_PORTRAIT_CURSOR_TILE);
}

/* Draws at x, y the 32x16 cursor that surrounds the controller label of a player panel. */
void DrawControllerCursor(s32 x, s32 y)
{
    DrawSprite((x + SPRITE_X_BIAS) & SPRITE_X_MASK, (y + SPRITE_Y_BIAS) & SPRITE_Y_MASK,
               (s32)gSpriteShape32x16, CONTROLLER_CURSOR_TILE);
}

/*
 * Draws the cursor for the panel at index cursor / 2: an even cursor selects the CO portrait, an
 * odd one the controller label.
 */
void DrawPlayerPanelCursor(s32 cursor)
{
    s32 index;
    struct PlayerPanelTask *panel;

    index = cursor / 2;
    panel = (struct PlayerPanelTask *)gScreenWork2->playerPanels[index];
    if (cursor & 1)
    {
        DrawControllerCursor(panel->x + CONTROLLER_CURSOR_DX, panel->y);
        return;
    }

    DrawCoPortraitCursor(panel->x, panel->y);
}

/*
 * Draws one item of the rules screen: its current value, its label and its icon, using the
 * scalable icon when isIconScaled is set.
 */
void DrawRuleItem(struct VerticalRuleItemTask *item)
{
    item->drawValue(item);
    DrawSprite((item->x + SPRITE_X_BIAS) & SPRITE_X_MASK, (item->y + RULE_ITEM_LABEL_DY) & SPRITE_Y_MASK,
               (s32)gSpriteShape32x16, item->labelTile);
    if (item->isIconScaled == 0)
    {
        DrawSprite((item->x + SPRITE_X_BIAS) & SPRITE_X_MASK, (item->y + SPRITE_Y_BIAS) & SPRITE_Y_MASK,
                   (s32)gSpriteShape32x32, item->iconTile);
        return;
    }
    DrawSprite((item->x + SPRITE_X_BIAS) & SPRITE_X_MASK, (item->y + SPRITE_Y_BIAS) & SPRITE_Y_MASK,
               (s32)gSpriteShape32x32Scaled, item->iconTile);
}

/* Counts one more running animation when a rule item begins to leave the screen. */
void StartRuleItemExit(void)
{
    gScreenWork2->runningAnimationCount++;
}

/*
 * After a delay, moves a rule item vertically with acceleration until it is off screen, then ends
 * its animation.
 */
void UpdateRuleItemExit(struct VerticalRuleItemTask *item)
{
    if ((s16)item->slideDelay == 0)
    {
        item->slideSpeed += item->slideAcceleration;
        item->y += item->slideSpeed;
    }
    else
    {
        item->slideDelay--;
    }
    DrawRuleItem(item);
    if ((u32)(u16)(item->y + RULE_ITEM_EXIT_MARGIN) > RULE_ITEM_EXIT_LIMIT)
    {
        gScreenWork2->runningAnimationCount--;
        ResyncLinkKeys();
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Counts one more running animation and sets the frame counter of a rule item's entry to 16. */
void StartRuleItemEntry(struct VerticalRuleItemTask *item)
{
    gScreenWork2->runningAnimationCount++;
    item->slideStep = RULE_ITEM_ENTRY_STEPS;
}

/*
 * After a delay, moves a rule item to its place following a table of vertical offsets, then ends
 * the animation.
 */
void UpdateRuleItemEntry(struct VerticalRuleItemTask *item)
{
    if ((s16)item->slideDelay != 0)
    {
        item->slideDelay--;
        return;
    }
    item->y = (s16)(item->targetY + gRuleItemEntryOffsets[item->slideStep]);
    DrawRuleItem(item);
    item->slideStep--;
    if (item->slideStep < 0)
    {
        gScreenWork2->runningAnimationCount--;
        ResyncLinkKeys();
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Draws the value of a two-choice rule, off or on; used for the first and sixth rules, very likely
 * fog and CO Power.
 */
void DrawOnOffRuleValue(struct VerticalRuleItemTask *item)
{
    DrawSprite((item->x + SPRITE_X_BIAS) & SPRITE_X_MASK,
               (item->y + RULE_ITEM_VALUE_DY_WRAPPED) & SPRITE_Y_MASK, (s32)gSpriteShape32x8,
               RULE_ON_OFF_TILE_BASE + (RULE_ITEM_CHOICE(item) != 0) * RULE_ON_OFF_TILE_STEP);
}

/* Draws the value of the second rule, one of four text pictures, very likely the weather. */
void DrawWeatherRuleValue(struct VerticalRuleItemTask *item)
{
    u16 tiles[4];
    s32 x;

    CopyMemory_StringMemory((u8 *)tiles, (u8 *)gWeatherRuleValueTiles, 8);
    x = (s16)item->x;
    DrawSprite(x, (s16)((s16)item->y + RULE_ITEM_VALUE_DY), (s32)gSpriteShape32x8,
               (u16)(tiles[RULE_ITEM_CHOICE(item)] + RULE_TILE_BASE));
}

/*
 * Draws the funds rule as a number: (choice + 2) * 5 followed by two zeros, so 1000 to 9500 in
 * steps of 500.
 */
void DrawFundsRuleValue(struct VerticalRuleItemTask *item)
{
    u8 digits[3];
    s32 hundreds;
    s32 offset;

    offset = -1;
    hundreds = RULE_ITEM_CHOICE(item);
    hundreds = (hundreds + 2) * 5;
    SplitNumberIntoDigits(hundreds, digits, digits + 1, digits + 2);
    /* 10000 is the only five-digit value, so the digits are shifted left. */
    if (hundreds == FUNDS_FIVE_DIGITS_HUNDREDS)
        offset = 1;
    if (digits[0] != DIGIT_NONE)
    {
        DrawSprite((s16)(item->x + offset - FUNDS_DIGIT_0_DX), (s16)(item->y + RULE_ITEM_VALUE_DY),
                   (s32)gSpriteShape8x8, digits[0] + RULE_DIGIT_TILE);
    }
    if (digits[1] != DIGIT_NONE)
    {
        DrawSprite((s16)(item->x + offset + FUNDS_DIGIT_1_DX), (s16)(item->y + RULE_ITEM_VALUE_DY),
                   (s32)gSpriteShape8x8, digits[1] + RULE_DIGIT_TILE);
    }
    if (digits[2] != DIGIT_NONE)
    {
        DrawSprite((s16)(item->x + offset + FUNDS_DIGIT_2_DX), (s16)(item->y + RULE_ITEM_VALUE_DY),
                   (s32)gSpriteShape8x8, digits[2] + RULE_DIGIT_TILE);
    }
    DrawSprite((s16)(item->x + offset + FUNDS_ZERO_0_DX), (s16)(item->y + RULE_ITEM_VALUE_DY),
               (s32)gSpriteShape8x8, RULE_DIGIT_TILE);
    DrawSprite((s16)(item->x + offset + FUNDS_ZERO_1_DX), (s16)(item->y + RULE_ITEM_VALUE_DY),
               (s32)gSpriteShape8x8, RULE_DIGIT_TILE);
}

/*
 * Draws the value of the fourth rule, very likely the day limit: a fixed picture (off) for choice
 * 0, otherwise the number choice + 4, so 5 to 99.
 */
void DrawDayLimitRuleValue(struct VerticalRuleItemTask *item)
{
    u8 digits[3];

    if (RULE_ITEM_CHOICE(item) == 0)
    {
        DrawSprite((s16)item->x, (s16)(item->y + RULE_ITEM_VALUE_DY), (s32)gSpriteShape32x8, RULE_OFF_TILE);
        return;
    }
    SplitNumberIntoDigits(RULE_ITEM_CHOICE(item) + 4, digits, digits + 1, digits + 2);
    if (digits[1] != DIGIT_NONE)
    {
        DrawSprite((s16)(item->x + RULE_DIGIT_TENS_X), (s16)(item->y + RULE_ITEM_VALUE_DY),
                   (s32)gSpriteShape8x8, digits[1] + RULE_DIGIT_TILE);
    }
    DrawSprite((s16)(item->x + RULE_DIGIT_UNITS_X), (s16)(item->y + RULE_ITEM_VALUE_DY), (s32)gSpriteShape8x8,
               digits[2] + RULE_DIGIT_TILE);
}

/*
 * Draws the value of the fifth rule, very likely the number of properties to capture to win: a
 * fixed picture (off) for choice 0, otherwise the map's minimum + choice - 1.
 */
void DrawCaptureLimitRuleValue(struct VerticalRuleItemTask *item)
{
    u8 digits[3];

    if (RULE_ITEM_CHOICE(item) == 0)
    {
        DrawSprite((s16)item->x, (s16)(item->y + RULE_ITEM_VALUE_DY), (s32)gSpriteShape32x8, RULE_OFF_TILE);
        return;
    }
    SplitNumberIntoDigits((RULE_ITEM_CHOICE(item) + gScreenWork2->minCaptureLimit) - 1, digits, digits + 1,
                          digits + 2);
    if (digits[1] != DIGIT_NONE)
    {
        DrawSprite((s16)(item->x + RULE_DIGIT_TENS_X), (s16)(item->y + RULE_ITEM_VALUE_DY),
                   (s32)gSpriteShape8x8, digits[1] + RULE_DIGIT_TILE);
    }
    DrawSprite((s16)(item->x + RULE_DIGIT_UNITS_X), (s16)(item->y + RULE_ITEM_VALUE_DY), (s32)gSpriteShape8x8,
               digits[2] + RULE_DIGIT_TILE);
}

/*
 * Draws the value of the seventh and last rule, one of four text pictures, probably the battle
 * animation setting.
 */
void DrawBattleAnimationRuleValue(struct VerticalRuleItemTask *item)
{
    u16 tiles[4];
    s32 x;

    CopyMemory_StringMemory((u8 *)tiles, (u8 *)gBattleAnimationRuleValueTiles, 8);
    x = (s16)item->x;
    DrawSprite(x, (s16)((s16)item->y + RULE_ITEM_VALUE_DY), (s32)gSpriteShape32x8,
               (u16)(tiles[RULE_ITEM_CHOICE(item)] + RULE_TILE_BASE));
}

/*
 * Creates the seven items of the rules screen in a staircase, with position, icon, label, current
 * choice, number of choices and drawing function, then the screen title.
 */
void CreateRuleItems(void)
{
    struct VerticalRuleItemTask *item;
    s32 i;
    s32 x;
    s32 y;
    s32 dx;
    s32 dy;

    x = RULE_ITEM_START_X;
    y = RULE_ITEM_START_Y;
    dx = RULE_ITEM_STEP_X;
    dy = -RULE_ITEM_STEP_Y;
    i = 0;
    do
    {
        item = (struct VerticalRuleItemTask *)CreateTask(&gRuleItemScript, 3);
        gScreenWork2->ruleItems[i] = (struct Task *)item;
        item->isIconScaled = 0;
        item->x = x;
        item->targetY = y;
        x += dx;
        y += dy;
        item->slideDelay = RULE_COUNT - 1 - i;
        item->labelTile = gRuleLabelTiles[i] + RULE_TILE_BASE;
        item->iconTile = gRuleIconTiles[i] + RULE_TILE_BASE;
        RULE_ITEM_CHOICE_COUNT(item) = gRuleChoiceCounts[i];
        RULE_ITEM_CHOICE(item) = gScreenWork2->ruleChoices.byIndex[i];
        item->drawValue = (void (*)())gRuleValueDrawFunctions[i];
        item->filler47[0] = gRuleWrapFlags[i];
        i++;
    } while (i < RULE_COUNT);
    /* Link play leaves one choice less for the last rule. */
    if (gScreenWork2->linkPlay == 1)
    {
        RULE_ITEM_CHOICE_COUNT((struct VerticalRuleItemTask *)gScreenWork2->ruleItems[RULE_ANIMATION])--;
    }
    RULE_ITEM_CHOICE_COUNT((struct VerticalRuleItemTask *)gScreenWork2->ruleItems[RULE_CAPTURE_LIMIT]) =
        gScreenWork2->maxCaptureLimit - gScreenWork2->minCaptureLimit + 2;
    CreateScreenTitle(7, 0x1e0, 0xf);
    ResyncLinkKeys();
}

/*
 * Saves the choice of each of the seven rules and makes the items leave the screen one after
 * another with the given vertical acceleration.
 */
void RemoveRuleItems(s32 acceleration)
{
    s32 i;
    struct VerticalRuleItemTask *item;

    if (FindTaskByScript((s32)&gRuleItemScript) != -1)
    {
        i = 0;
        do
        {
            item = (struct VerticalRuleItemTask *)gScreenWork2->ruleItems[i];
            gScreenWork2->ruleChoices.byIndex[i] = RULE_ITEM_CHOICE(item);
            item->slideDelay = RULE_COUNT - 1 - i;
            item->slideAcceleration = (s16)acceleration;
            item->slideSpeed = 0;
            i++;
        } while (i < RULE_COUNT);
        ClearTaskUpdateFunctionsByScript((s32)&gRuleItemScript);
    }
}

/*
 * Prepares the team sign that rises under a player panel with its x, player and delay, stores it
 * in the match setup and counts a running animation.
 */
void InitRisingTeamSign(struct TeamSignTask *sign, s32 x, s32 player, s32 delay)
{
    sign->slideFramesLeft = TEAM_SIGN_SLIDE_STEPS;
    sign->player = player;
    sign->x = x;
    sign->startDelay = delay;
    gScreenWork2->teamPanelTasks[player] = sign;
    gScreenWork2->runningAnimationCount++;
}

/*
 * Draws the 32x32 sign of a player's team; the picture and a small vertical shift depend on the
 * team.
 */
void DrawTeamSign(struct TeamSignTask *sign)
{
    u16 x;
    u32 team;
    u32 y;

    x = (u32)(sign->x + SPRITE_X_BIAS) & SPRITE_X_MASK;
    team = gScreenWork2->teams[sign->player];
    y = ((u32)sign->y + (team << 2) + SPRITE_Y_BIAS) & SPRITE_Y_MASK;
    ((DrawSpriteU32)DrawSprite)(x, y, gSpriteShape32x32,
                                ((u32)((team << 0x14) + (TEAM_SIGN_TILE_BASE << 16))) >> 0x10);
}

/*
 * After a delay, slides a player's team sign up from the bottom of the screen to its place, then
 * ends the animation.
 */
void UpdateTeamSignRise(struct TeamSignTask *sign)
{
    struct MatchSetup **work = &gScreenWork2;

    if ((s16)sign->startDelay != 0)
    {
        sign->startDelay--;
        return;
    }
    sign->y = gTeamSignRisePositions[sign->slideFramesLeft];
    DrawTeamSign(sign);
    if (sign->slideFramesLeft != 0)
    {
        sign->slideFramesLeft--;
        return;
    }
    (*work)->runningAnimationCount--;
    ResyncLinkKeys();
    ClearTaskUpdateFunction(gCurrentTask);
}

/* Sets speed 0 and acceleration -2 so that a player's team sign leaves by the top. */
void StartTeamSignExitUp(struct TeamSignTask *sign)
{
    sign->accelerationY = TEAM_SIGN_EXIT_UP_ACCELERATION;
    sign->speedY = 0;
}

/*
 * Accelerates a player's team sign upward and draws it, ending the step once it is above the
 * screen.
 */
void UpdateTeamSignExitUp(struct TeamSignTask *sign)
{
    sign->speedY += sign->accelerationY;
    sign->y += sign->speedY;
    if ((s16)sign->y < -TEAM_SIGN_EXIT_MARGIN)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
    DrawTeamSign(sign);
}

/*
 * Counts one more running animation and sets speed 0 and acceleration 2 so that a player's team
 * sign leaves by the bottom.
 */
void StartTeamSignExitDown(struct TeamSignTask *sign)
{
    gScreenWork2->runningAnimationCount++;
    sign->accelerationY = TEAM_SIGN_EXIT_DOWN_ACCELERATION;
    sign->speedY = 0;
}

/*
 * Accelerates a player's team sign downward and draws it, ending the animation once it is below
 * the screen.
 */
void UpdateTeamSignExitDown(struct TeamSignTask *sign)
{
    sign->speedY += sign->accelerationY;
    sign->y += sign->speedY;
    DrawTeamSign(sign);
    if ((s16)sign->y > SCREEN_HEIGHT)
    {
        gScreenWork2->runningAnimationCount--;
        ResyncLinkKeys();
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Prepares the team sign that drops from the top for a player with its x, player and delay, stores
 * it in the match setup and counts a running animation.
 */
void InitDroppingTeamSign(struct TeamSignTask *sign, s32 x, s32 player, s32 delay)
{
    sign->slideFramesLeft = TEAM_SIGN_SLIDE_STEPS;
    sign->player = player;
    sign->x = x;
    sign->restY = TEAM_SIGN_DROP_REST_Y;
    sign->startDelay = delay;
    gScreenWork2->teamPanelTasks[player] = sign;
    gScreenWork2->runningAnimationCount++;
}

/*
 * After a delay, slides a player's team sign down from above to its place, then ends the
 * animation.
 */
void UpdateTeamSignDrop(struct TeamSignTask *sign)
{
    struct MatchSetup **work = &gScreenWork2;

    if ((s16)sign->startDelay != 0)
    {
        sign->startDelay--;
        return;
    }

    sign->y = sign->restY + gTeamSignDropOffsets[sign->slideFramesLeft];

    DrawTeamSign(sign);

    if (sign->slideFramesLeft != 0)
    {
        sign->slideFramesLeft--;
        return;
    }

    (*work)->runningAnimationCount--;

    ResyncLinkKeys();
    ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Draws near x, y the label showing who controls this player: a shared picture if the controller
 * setting is computer, otherwise that player's own picture.
 */
void DrawControllerLabel(s32 x, s32 y, s32 player)
{
    s32 tile;

    if (gScreenWork2->controllers[player] == CONTROLLER_COMPUTER)
        tile = CONTROLLER_LABEL_COMPUTER_TILE;
    else
        tile = player * CONTROLLER_LABEL_TILE_STEP + CONTROLLER_LABEL_TILE_BASE;
    DrawSprite((x + SPRITE_X_BIAS + CONTROLLER_LABEL_DX) & SPRITE_X_MASK, (y + SPRITE_Y_BIAS) & SPRITE_Y_MASK,
               (s32)gSpriteShape32x16, (u16)tile);
}

/*
 * Draws near x, y the 16x16 badge of a player, chosen by that player's army.
 */
void DrawPlayerBadge(s32 x, s32 y, s32 player)
{
    u16 sx;
    s32 sy;
    u32 tile;

    tile = gScreenWork2->armies[player] << 0x12;
    sx = (x + SPRITE_X_BIAS + PLAYER_BADGE_DX) & SPRITE_X_MASK;
    sy = (y + SPRITE_Y_BIAS + PLAYER_BADGE_DY) & SPRITE_Y_MASK;
    ((DrawSpriteS32)DrawSprite)(sx, sy, (void *)gSpriteShape16x16,
                                (tile + ((u32)PLAYER_BADGE_TILE_BASE << 16)) >> 0x10);
}

/*
 * Draws a player's setup panel: controller label, badge, 32x32 picture (the CO portrait) and the
 * 32x8 text below it (probably the CO name).
 */
void DrawPlayerPanel(struct PlayerPanelTask *panel)
{
    u8 choice;

    DrawControllerLabel(panel->x + PLAYER_PANEL_LABEL_DX, panel->y, panel->playerNumber);
    DrawPlayerBadge(panel->x + PLAYER_PANEL_LABEL_DX, panel->y + PLAYER_PANEL_BADGE_DY, panel->playerNumber);
    DrawSprite(((u16)panel->x + SPRITE_X_BIAS) & SPRITE_X_MASK,
               ((u16)panel->y + SPRITE_Y_BIAS + PLAYER_PANEL_NAME_DY) & SPRITE_Y_MASK, (s32)gSpriteShape32x8,
               panel->nameTile);
    DrawSprite(((u16)panel->x + SPRITE_X_BIAS) & SPRITE_X_MASK,
               ((u16)panel->y + SPRITE_Y_BIAS) & SPRITE_Y_MASK, (s32)gSpriteShape32x32, panel->portraitTile);
    choice = panel->choice;
    panel->drawnChoice = choice;
}

/* Counts one more running animation and sets 12 frames for a player panel to move up or down. */
void StartPlayerPanelMove(struct PlayerPanelTask *panel)
{
    gScreenWork2->runningAnimationCount++;
    panel->animationStep = 0xC;
}

/* Slides a player panel up to its resting height, then ends the animation. */
void UpdatePlayerPanelMoveUp(struct PlayerPanelTask *panel)
{
    panel->animationStep = (u16)panel->animationStep - 1;
    panel->y = gPlayerPanelMoveOffsets[panel->animationStep] + PLAYER_PANEL_Y_UP;
    DrawPlayerPanel(panel);
    if (panel->animationStep == 0)
    {
        gScreenWork2->runningAnimationCount--;
        ResyncLinkKeys();
        ClearTaskUpdateFunction(gCurrentTask);
        panel->y = PLAYER_PANEL_Y_UP;
    }
}

/* Slides a player panel down to its resting height, then ends the animation. */
void UpdatePlayerPanelMoveDown(struct PlayerPanelTask *panel)
{
    panel->animationStep = (u16)panel->animationStep - 1;
    panel->y =
        gPlayerPanelMoveOffsets[PLAYER_PANEL_MOVE_STEPS - 1 - (s16)panel->animationStep] + PLAYER_PANEL_Y_UP;
    DrawPlayerPanel(panel);
    if ((s16) * (u32 *)&panel->animationStep == 0)
    {
        gScreenWork2->runningAnimationCount--;
        ResyncLinkKeys();
        ClearTaskUpdateFunction(gCurrentTask);
        panel->y = PLAYER_PANEL_Y_DOWN;
    }
}

/* Counts one more running animation and sets the frame counter of a player panel's entry to 14. */
void StartPlayerPanelEntry(struct PlayerPanelTask *panel)
{
    gScreenWork2->runningAnimationCount++;
    panel->animationStep = 0xE;
}

/*
 * After a delay, slides a player panel up to its place following a table of offsets, then ends the
 * animation.
 */
void UpdatePlayerPanelEntry(struct PlayerPanelTask *panel)
{
    if ((s16)panel->delay != 0)
    {
        panel->delay--;
        return;
    }
    panel->y = panel->baseY + gPlayerPanelEntryOffsets[panel->animationStep];
    DrawPlayerPanel(panel);
    panel->animationStep = panel->animationStep - 1;
    if (panel->animationStep < 0)
    {
        gScreenWork2->runningAnimationCount--;
        ResyncLinkKeys();
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Creates the team sign that rises under a player panel, with a delay of twice the player number.
 */
void CreateRisingTeamSign(struct PlayerPanelTask *panel)
{
    InitRisingTeamSign(CreateTask(&gRisingTeamSignScript, 3), panel->x + 8, panel->playerNumber,
                       panel->playerNumber * 2);
}
