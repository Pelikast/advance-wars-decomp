/*
 * Rules screen of the versus setup: the list of rules (fog, weather, funds, day limit, capture
 * limit, CO Powers, animation) with their icons and values, the player panels of the second page,
 * the cursors and arrows, and the task that runs the screen.
 */

#include "system.h"
#include "text.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "versus.h"
#include "title.h"
#include "sound.h"
#include "lib.h"

/* Bits of the key fields of struct KeyState. */
#define DPAD_RIGHT 0x10
#define DPAD_LEFT  0x20
#define DPAD_UP    0x40
#define DPAD_DOWN  0x80

/* Sound effect played when a choice changes. */
#define SOUND_SELECT 0x64

/* Fields of a rule item task beyond those of struct HorizontalRuleItemTask. */
struct RuleItemExtra
{
    u8 filler00[0x47];
    u8 wraps;          /* 0 = stops at the ends of the list, 1 = wraps around */
    u8 choice;         /* current choice number */
    u8 previousChoice; /* choice number before the last change */
    u8 filler4A;
    u8 choiceCount; /* number of choices */
};

/* Task of the small team icon of a player panel: it follows the panel and slides between icons. */
struct TeamIconTask
{
    u8 filler00[0x20];
    struct RulesPlayerPanelTask *panel; /* 0x20 */
    u8 filler24[2];
    s16 timer; /* 0x26 */
    u8 filler28[0x22];
    u8 previousIcon; /* 0x4a */
};

/* Two sprite tiles of the controller badging kept by a player panel, between its CO label and
 * CO picture. */
struct PlayerPanelBadgeTiles
{
    s16 badgeTile; /* 0x40 */
    s16 labelTile; /* 0x42 */
};

/* Task of the page label of the rules screen, which slides in and out horizontally. */
struct RulesPageLabelTask
{
    u8 filler00[0x24];
    s32 x;        /* 0x24 */
    s32 y;        /* 0x28 */
    s32 lastPage; /* 0x2c: page the label was last drawn for */
    u8 filler30[4];
    s32 velocityX;     /* 0x34: horizontal speed while sliding out */
    s32 accelerationX; /* 0x38: added to velocityX each frame */
    u16 *sprite;       /* 0x3c: sprite picture of the label */
    u8 filler40[4];
    s16 timer; /* 0x44: index in gRulesPageLabelSlideOffsets, counts down */
};

/* Offsets of the arrows and corners drawn around the selected player setup slot. */
struct PlayerSetupCursorOffsets
{
    s16 offsets[2][8]; /* [CO or team][offsets of up arrow, down arrow, corners] */
};

/* View of a rule item with its signed screen position, used by the value arrows. */
struct RuleItemPosition
{
    u8 filler00[0x28];
    s16 x; /* 0x28 */
    s16 y; /* 0x2a */
    u8 filler2C[0x1B];
    u8 wraps;  /* 0x47 */
    u8 choice; /* 0x48 */
    u8 filler49[2];
    u8 choiceCount; /* 0x4b */
};

/* Frame offsets of the bobbing up and down arrows, 0 to 3, each lasting 8 frames. */
extern u8 gArrowBobOffsets3[];
/* Frame offsets of the pulsing selection corners, 0 to 3, each lasting 8 frames. */
extern u8 gSelectionCornerPulseOffsets;

/* Sprite pictures of the arrows, the corners, the rule labels and the rule icons. */
extern u8 gUpArrowSprite;
extern u8 gDownArrowSprite;
extern u8 gSelectionCornerTopLeftSprite;
extern u8 gSelectionCornerTopRightSprite;
extern u8 gSelectionCornerBottomLeftSprite;
extern u8 gSelectionCornerBottomRightSprite;
extern u8 gRuleLabelSprite;
extern u8 gCoNameLabelSprite;
extern u8 gSprite32x322;
extern u8 gSprite32x32Affine;

/* Position of the up arrow in the previous frame, and that frame. */
extern s16 gUpArrowLastX;
extern s16 gUpArrowLastY;
extern u32 gUpArrowLastFrame2;
/* Position of the down arrow in the previous frame, and that frame. */
extern s16 gDownArrowLastX;
extern s16 gDownArrowLastY;
extern u32 gDownArrowLastFrame2;

/* Offsets used while a rule item or a player panel slides in. */
extern s16 gSlideInOffsets[];
/* Scripts of the tasks of this screen. */
extern u8 gRuleItemScript2[];
extern u8 gPlayerPanelScript2[];
extern u8 gRulesPageLabelScript[];
extern u8 gRulesScreenScript[];

/* 1 = the rules can only be read, not changed. */
extern u8 gRulesScreenViewOnly;

/* Sprite pictures and slide offsets of the page label, and the description texts. */
extern u16 gRulesFirstPageLabelSprite[];
extern u16 gRulesSecondPageLabelSprite[];
extern s16 gRulesPageLabelSlideOffsets[];
extern u8 gRuleDescriptions;
extern u8 gAnimationRuleDescriptions;
extern u8 gEmptyRuleDescription;

/* Offsets of the arrows and corners around the selected player setup slot. */
extern struct PlayerSetupCursorOffsets gPlayerSetupCursorOffsets;

/* View of the rules screen work area during initialisation. */
struct RulesScreenState
{
    u8 bytes[0x38];
};

/* The hardware keeps 9 bits of a sprite's x and 8 bits of its y: a bias is added to negative
 * positions before masking them to the screen coordinates. */
#define OAM_X_WRAP 0x200
#define OAM_Y_WRAP 0x100
#define OAM_X_MASK 0x1FF
#define OAM_Y_MASK 0xFF

/* Team icon inside a player panel: 8 pixels from the panel's left, 0x26 below its top. */
#define TEAM_ICON_OFFSET_X 8
#define TEAM_ICON_OFFSET_Y 0x26
#define TEAM_ICON_X        (OAM_X_WRAP + TEAM_ICON_OFFSET_X)
#define TEAM_ICON_Y        (OAM_Y_WRAP + TEAM_ICON_OFFSET_Y)

/* Position and spacing of the seven rule items on the rules page. */
#define RULE_ITEM_FIRST_X 7
#define RULE_ITEM_FIRST_Y 0x54
#define RULE_ITEM_STEP_X  0x20
#define RULE_ITEM_STEP_Y  (-8)

/* Index of the capture limit rule in the rule item arrays. */
#define RULE_CAPTURE_LIMIT_INDEX 4

/* First index into gSlideInOffsets while a rule item or a player panel slides in; the index then
 * counts down below 0. */
#define SLIDE_IN_START_STEP 16

/* Offsets of the labels inside a player panel. */
#define PLAYER_PANEL_LABEL_X   0x20
#define PLAYER_PANEL_BADGE_Y   0x10
#define PLAYER_PANEL_CO_NAME_Y 0x1C

#define FUNDS_STEP 500

#define PAGE_LABEL_SLIDE_FRAMES   14
#define PAGE_LABEL_SLIDE_SPAN     0xC0
#define PAGE_LABEL_Y_DIVISOR      16
#define PAGE_LABEL_Y_BASE         20
#define PAGE_LABEL_START_Y        30
#define PAGE_LABEL_OFFSCREEN_LEFT (-48)

#define PLAYER_PANEL_DELAY_UNIT 32

/* Named view of the rules screen work area used during initialisation. */
struct RulesScreenStateFields
{
    u8 filler00[8];
    u8 playerCount;
    u8 filler09[0x23];
    u8 isViewOnly;
    u8 runningAnimationCount;
    u8 filler2E[6];
    u8 page;
    u8 isBackFromRules;
    u8 playerCursor;
    u8 ruleCursor;
};

/* Fields of the rules screen work area at their final offsets. */
#define RULE_ARROW_X      9
#define RULE_ARROW_UP_Y   (-16)
#define RULE_ARROW_DOWN_Y 0x1F

/* Sprite tiles given to the CO icons, faces and palettes of the player panels. */
#define CO_ICON_TILES_FIRST 0x1D0
#define CO_FACE_TILES_FIRST 0x190

/* Sound played when the rules screen page changes. */
#define SOUND_PAGE_CHANGE 0x73
/* Sound played when the rules screen is confirmed and closed. */
#define SOUND_RULES_CONFIRMED 0x71

/* Angle added to the pulse of the selected rule sprite each frame. */
#define PULSE_ANGLE_STEP 0x10

/* Colour of the pulsing cursor in sprite palette 4, deep to light grey. */
#define CURSOR_COLOR_MIN      0xA
#define CURSOR_COLOR_MAX      0x1F
#define CURSOR_PALETTE_OFFSET 0x148

/* Text area of the rule description at the bottom of the rules screen. */
#define DESCRIPTION_TILE_X      3
#define DESCRIPTION_TILE_Y      0x11
#define DESCRIPTION_TILE_WIDTH  0x1A
#define DESCRIPTION_TILE_HEIGHT 2
#define DESCRIPTION_TILE_ATTR   0x174
#define DESCRIPTION_TEXT_SPEED  0x3000
#define DESCRIPTION_TEXT_DELAY  0x100

/* Sound effect and text of the rules screen. */
#define RULES_TITLE_FIRST_PAGE  7
#define RULES_TITLE_SECOND_PAGE 8
#define RULES_TITLE_Y           0x1E0
#define RULES_TITLE_SPEED       0xF

/* Layout of a player panel task used while the panels are created. */
struct PlayerPanelTaskView
{
    u8 pad00[0x1c];
    s16 player;
    u8 pad1E[0x06];
    s16 slideDelay;
    u8 pad26[0x04];
    s16 y;
    s32 targetX;
    u8 pad30[0x0e];
    s16 coLabelTile;
    s16 badgeTile;
    s16 labelTile;
    s16 coPictureTile;
    u8 isIconScaled;
};

/* Layout of the set-up work area used while the player panels are created. */
struct RulesWorkView
{
    u8 pad00[8];
    u8 playerCount;
    u8 controllers[0x17];
    u8 cos[0x18];
    struct PlayerPanelTaskView *playerPanels[1];
};

/*
 * Draws the bobbing up arrow at x, y, gliding from its position in the previous frame when there
 * was one.
 */
void DrawUpArrow_RulesScreen(s32 x, s32 y)
{
    s32 drawX;
    s32 drawY;

    drawX = x;
    drawY = y;
    if (gUpArrowLastFrame2 == (gFrameCounter - 1))
    {
        drawX = (gUpArrowLastX + drawX) / 2;
        drawY = (gUpArrowLastY + drawY) / 2;
    }
    DrawSprite((s16)drawX, (s16)(drawY - gArrowBobOffsets3[(gFrameCounter >> 3) & 3]), &gUpArrowSprite, 0);
    gUpArrowLastFrame2 = gFrameCounter;
    gUpArrowLastX = (s16)drawX;
    gUpArrowLastY = (s16)drawY;
}

/*
 * Draws the bobbing down arrow at x, y, gliding from its position in the previous frame when there
 * was one.
 */
void DrawDownArrow_RulesScreen(s32 x, s32 y)
{
    s32 drawX;
    s32 drawY;

    drawX = x;
    drawY = y;
    if (gDownArrowLastFrame2 == (gFrameCounter - 1))
    {
        drawX = (gDownArrowLastX + drawX) / 2;
        drawY = (gDownArrowLastY + drawY) / 2;
    }
    DrawSprite((s16)drawX, (s16)(drawY + gArrowBobOffsets3[(gFrameCounter >> 3) & 3]), &gDownArrowSprite, 0);
    gDownArrowLastFrame2 = gFrameCounter;
    gDownArrowLastX = (s16)drawX;
    gDownArrowLastY = (s16)drawY;
}

/* Draws four pulsing corner sprites around a selected area: x, y, width, height. */
void DrawSelectionCorners(s32 x, s32 y, s32 width, s32 height)
{
    u8 *pulseOffsets = &gSelectionCornerPulseOffsets;
    s32 areaWidth;
    s32 areaHeight;
    u8 pulse;
    u16 left;
    u16 top;
    u16 right;
    u16 bottom;

    areaWidth = width;
    areaHeight = height;
    pulse = *((((u32)gFrameCounter >> 3) & 3) + pulseOffsets);
    left = (x - pulse + OAM_X_WRAP) & OAM_X_MASK;
    top = (y - pulse + OAM_Y_WRAP) & OAM_Y_MASK;
    ((s32 (*)(u16, s16, void *, s32))DrawSprite)(left, top, &gSelectionCornerTopLeftSprite, 0);
    right = (x + areaWidth + pulse + OAM_X_WRAP) & OAM_X_MASK;
    ((s32 (*)(u16, s16, void *, s32))DrawSprite)(right, top, &gSelectionCornerTopRightSprite, 0);
    bottom = (y + areaHeight + pulse + OAM_Y_WRAP) & OAM_Y_MASK;
    ((s32 (*)(u16, s16, void *, s32))DrawSprite)(left, bottom, &gSelectionCornerBottomLeftSprite, 0);
    ((s32 (*)(u16, s16, void *, s32))DrawSprite)(right, bottom, &gSelectionCornerBottomRightSprite, 0);
}

/*
 * Draws a rule item: calls the function that draws its value, then draws its label and its icon,
 * with an affine sprite when the rule is the selected one.
 */
void DrawRuleItem_RulesScreen(struct HorizontalRuleItemTask *item)
{
    u16 *yPosition;

    yPosition = (u16 *)((u8 *)item + 0x2A);
    ((void (*)(struct HorizontalRuleItemTask *))item->drawValue)(item);
    DrawSprite((item->x + OAM_X_WRAP) & OAM_X_MASK, (s16)(*yPosition - 8), &gRuleLabelSprite,
               item->labelTile);
    if (item->isIconScaled == 0)
    {
        DrawSprite((item->x + OAM_X_WRAP) & OAM_X_MASK, (s16)((u32)((*yPosition + OAM_Y_WRAP) & OAM_Y_MASK)),
                   &gSprite32x322, item->iconTile);
        return;
    }
    DrawSprite((item->x + OAM_X_WRAP) & OAM_X_MASK, (s16)((u32)((*yPosition + OAM_Y_WRAP) & OAM_Y_MASK)),
               &gSprite32x32Affine, item->iconTile);
}

/* Adds one to the number of running slide animations when a rule item starts to leave the screen. */
void BeginRuleItemSlideOut(void)
{
    gScreenWork2->runningAnimationCount = gScreenWork2->runningAnimationCount + 1;
}

/*
 * After its delay, moves a rule item off the right side of the screen with increasing speed, then
 * counts its animation as finished.
 */
void SlideOutRuleItem(struct HorizontalRuleItemTask *item)
{
    s32 speed;

    if ((s16)item->slideDelay == 0)
    {
        speed = item->slideSpeed + item->slideAcceleration;
        item->slideSpeed = speed;
        item->x = (u16)(item->x + speed);
    }
    else
    {
        item->slideDelay = (u16)(item->slideDelay - 1);
    }
    DrawRuleItem_RulesScreen(item);
    if ((s32)(s16)item->x > SCREEN_WIDTH)
    {
        gScreenWork2->runningAnimationCount = (u8)(gScreenWork2->runningAnimationCount - 1);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Adds one to the number of running slide animations and sets the slide-in step of the rule item
 * to its first value.
 */
void BeginRuleItemSlideIn(struct HorizontalRuleItemTask *item)
{
    gScreenWork2->runningAnimationCount = gScreenWork2->runningAnimationCount + 1;
    item->slideStep = SLIDE_IN_START_STEP;
}

/*
 * After its delay, moves a rule item to its place following the slide offset table, then counts
 * its animation as finished.
 */
void SlideInRuleItem(struct HorizontalRuleItemTask *item)
{
    s16 step;

    if ((s16)item->slideDelay != 0)
    {
        item->slideDelay = (u16)(item->slideDelay - 1);
        return;
    }
    item->x = (s16)(item->targetX + gSlideInOffsets[item->slideStep]);
    DrawRuleItem_RulesScreen(item);
    item->slideStep = (step = (s16)(item->slideStep - 1));
    if (step < 0)
    {
        gScreenWork2->runningAnimationCount = (u8)(gScreenWork2->runningAnimationCount - 1);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Creates the seven rule items of the rules screen with their position, delay, label, icon, number
 * of choices, current choice and value drawing function. The capture limit rule gets its number of
 * choices from the map.
 */
void CreateRuleItems_RulesScreen(void)
{
    s32 i;
    s32 itemX;
    s32 itemY;
    s32 stepX;
    s32 stepY;
    struct Task *task;
    struct HorizontalRuleItemTask *item;
    struct HorizontalRuleItemTask *captureLimitItem;
    struct MatchSetup *setup;

    itemX = RULE_ITEM_FIRST_X;
    itemY = RULE_ITEM_FIRST_Y;
    stepX = RULE_ITEM_STEP_X;
    stepY = RULE_ITEM_STEP_Y;
    for (i = 0; i < 7; i++)
    {
        task = CreateTask(&gRuleItemScript2, 3);
        item = (struct HorizontalRuleItemTask *)task;
        gScreenWork2->ruleItems[i] = task;
        item->isIconScaled = 0;
        *(s32 *)&item->targetX = itemX;
        item->y = itemY;
        itemX += stepX;
        itemY += stepY;
        item->slideDelay = 6 - i;
        item->labelTile = gRuleLabelTiles[i] + 0x6000;
        item->iconTile = gRuleIconTiles[i] + 0x6000;
        ((struct RuleItemExtra *)item)->choiceCount = gRuleChoiceCounts[i];
        ((struct RuleItemExtra *)item)->choice = gScreenWork2->ruleChoices.byIndex[i];
        item->drawValue = (void (*)())gRuleValueDrawFunctions[i];
        ((struct RuleItemExtra *)item)->wraps = gRuleWrapFlags[i];
    }
    setup = gScreenWork2;
    captureLimitItem = (struct HorizontalRuleItemTask *)setup->ruleItems[RULE_CAPTURE_LIMIT_INDEX];
    ((struct RuleItemExtra *)captureLimitItem)->choiceCount =
        (u8)((setup->maxCaptureLimit - setup->minCaptureLimit) + 2);
}

/* If the rule items are shown, saves their current choices and makes them slide out. */
void DismissRuleItems(void)
{
    s32 i;
    struct HorizontalRuleItemTask *item;
    struct RuleItemExtra *extra;

    if (FindTaskByScript(&gRuleItemScript2) != -1)
    {
        for (i = 0; i < 7; i++)
        {
            item = (struct HorizontalRuleItemTask *)gScreenWork2->ruleItems[i];
            extra = (struct RuleItemExtra *)item;
            gScreenWork2->ruleChoices.byIndex[i] = extra->choice;
            item->slideDelay = (u16)(6 - i);
            item->slideAcceleration = 5;
            item->slideSpeed = 0;
        }
        ClearTaskUpdateFunctionsByScript(&gRuleItemScript2);
    }
}

/*
 * Follows the panel of the team icon task and draws the icon of the panel's team; when the team
 * changes, the previous icon slides away over 3 frames.
 */
void UpdateTeamIcon(struct TeamIconTask *icon)
{
    struct RulesPlayerPanelTask *panel;
    struct RulesPlayerPanelTask *current;
    s32 x;
    s32 y;
    s32 iconY;

    panel = icon->panel;
    if (panel->script == 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
    if (panel->team != panel->drawnTeam)
    {
        icon->timer = 3;
        icon->previousIcon = panel->drawnTeam;
    }
    current = icon->panel;
    x = current->x;
    y = current->y;
    iconY = y + TEAM_ICON_OFFSET_Y;
    if (icon->timer == 0)
    {
        DrawSprite((x + TEAM_ICON_X) & OAM_X_MASK, (y + TEAM_ICON_Y) & OAM_Y_MASK, &gSprite32x322,
                   (u32)((current->team << 0x14) + 0x40C40000) >> 16);
    }
    else
    {
        DrawSprite((x + TEAM_ICON_X) & OAM_X_MASK, (iconY + icon->timer * 8 + OAM_Y_WRAP) & OAM_Y_MASK,
                   &gSprite32x322, icon->previousIcon * 0x10 + 0x40C4);
        DrawSprite((x + TEAM_ICON_X) & OAM_X_MASK, (y + TEAM_ICON_Y) & OAM_Y_MASK, &gSprite32x322,
                   panel->team * 0x10 + 0x40C4);
    }
    if (icon->timer != 0)
    {
        icon->timer = (u16)icon->timer - 1;
    }
}

/*
 * Draws the panel of one player on the rules screen: controller label, badge, CO picture, small CO
 * label and team icon.
 */
void DrawPlayerPanel_RulesScreen(struct RulesPlayerPanelTask *panel)
{
    s32 x;
    s32 y;

    DrawControllerLabel(panel->x + PLAYER_PANEL_LABEL_X, panel->y, panel->player);
    DrawPlayerBadge(panel->x + PLAYER_PANEL_LABEL_X, panel->y + PLAYER_PANEL_BADGE_Y, panel->player);
    DrawSprite(((u16)panel->x + OAM_X_WRAP) & OAM_X_MASK, (u16)panel->y + PLAYER_PANEL_CO_NAME_Y,
               (s32 *)&gCoNameLabelSprite, panel->coLabelTile);
    DrawSprite(((u16)panel->x + OAM_X_WRAP) & OAM_X_MASK, panel->y, (s32 *)&gSprite32x322,
               panel->coPictureTile);
    x = panel->x;
    y = panel->y;
    DrawSprite((x + TEAM_ICON_X) & OAM_X_MASK,
               (y + gScreenWork2->teams[panel->player] * 4 + TEAM_ICON_Y) & OAM_Y_MASK, (s32 *)&gSprite32x322,
               gScreenWork2->teams[panel->player] * 16 + 0x70C4);
    panel->drawnTeam = panel->team;
}

/*
 * Adds one to the number of running slide animations when a player panel starts to leave the
 * screen.
 */
void BeginPlayerPanelSlideOut(void)
{
    gScreenWork2->runningAnimationCount = gScreenWork2->runningAnimationCount + 1;
}

/*
 * After its delay, moves a player panel towards the left edge with increasing speed, then counts
 * its animation as finished.
 */
void SlideOutPlayerPanel(struct RulesPlayerPanelTask *panel)
{
    s32 speed;

    if ((s16)panel->slideDelay == 0)
    {
        speed = panel->speedX + panel->accelerationX;
        panel->speedX = speed;
        panel->x = (u16)panel->x + speed;
    }
    else
    {
        panel->slideDelay = (u16)(panel->slideDelay - 1);
    }
    DrawPlayerPanel_RulesScreen(panel);
    if ((s16)(u16)panel->x < 0)
    {
        gScreenWork2->runningAnimationCount = (u8)(gScreenWork2->runningAnimationCount - 1);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Adds one to the number of running slide animations and places a player panel at the right edge
 * of the screen with its slide-in step at its first value.
 */
void BeginPlayerPanelSlideIn(struct RulesPlayerPanelTask *panel)
{
    gScreenWork2->runningAnimationCount = gScreenWork2->runningAnimationCount + 1;
    panel->slideStep = SLIDE_IN_START_STEP;
    panel->x = SCREEN_WIDTH;
}

/*
 * After its delay, moves a player panel to its place following the slide offset table, then counts
 * its animation as finished.
 */
void SlideInPlayerPanel(struct RulesPlayerPanelTask *panel)
{
    s16 step;

    if ((s16)panel->slideDelay != 0)
    {
        panel->slideDelay = (u16)(panel->slideDelay - 1);
        return;
    }
    panel->x = (s16)(panel->targetX - gSlideInOffsets[panel->slideStep]);
    DrawPlayerPanel_RulesScreen(panel);
    panel->slideStep = (step = (s16)(panel->slideStep - 1));
    if (step < 0)
    {
        gScreenWork2->runningAnimationCount = (u8)(gScreenWork2->runningAnimationCount - 1);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Creates one panel per player on the rules screen and loads the picture, small label and palette
 * of each player's CO.
 */
void CreatePlayerPanels(void)
{
    s32 i;
    struct PlayerPanelTaskView *e;
    u8 co;

    for (i = 0; i < ((struct RulesWorkView *)gScreenWork2)->playerCount; i++)
    {
        e = (struct PlayerPanelTaskView *)CreateTask(&gPlayerPanelScript2, 3);
        e->player = i;
        ((struct RulesWorkView *)gScreenWork2)->playerPanels[i] = e;
        e->isIconScaled = 0;
        e->targetX = GetPlayerPanelX(i);
        e->y = 0x28;
        e->slideDelay = i * 2;
        e->coPictureTile = (s16)(i * 16 + 0x190) + i * 0x1000;
        e->coLabelTile = i * 4 - 0x1E30;
        co = ((struct RulesWorkView *)gScreenWork2)->cos[i];
        LoadCoIconSpriteTiles(co, i * 4 + 0x1D0);
        LoadCoFaceSpriteTiles(co, i * 16 + 0x190);
        LoadCoSpritePalette_ScreenUtil(co, i);
        e->badgeTile = i * 4 - 0x7DF0;
        if (((struct RulesWorkView *)gScreenWork2)->controllers[i] == 2)
        {
            e->labelTile = 0x4230;
        }
        else
        {
            e->labelTile = i * 4 + 0x4220;
        }
    }
}

/* If the player panels are shown, makes them slide out to the left, the leftmost ones first. */
void DismissPlayerPanels(void)
{
    s32 i;
    struct RulesPlayerPanelTask *panel;

    if (FindTaskByScript(&gPlayerPanelScript2) != -1)
    {
        for (i = 0; i < gScreenWork2->playerCount; i++)
        {
            panel = (struct RulesPlayerPanelTask *)gScreenWork2->playerPanels[i];
            panel->slideDelay = (s16)(panel->x / PLAYER_PANEL_DELAY_UNIT);
            panel->accelerationX = -5;
            panel->speedX = 0;
        }
        ClearTaskUpdateFunctionsByScript(&gPlayerPanelScript2);
    }
}

/*
 * Draws the label of the current rules screen page and slides it to the left or right side when
 * the page changes.
 */
void UpdateRulesPageLabel(struct RulesPageLabelTask *panel)
{
    s32 x;

    if (panel->lastPage != gScreenWork2->page)
    {
        if (gScreenWork2->page == 0)
            panel->sprite = gRulesFirstPageLabelSprite;
        else
            panel->sprite = gRulesSecondPageLabelSprite;
        panel->timer = PAGE_LABEL_SLIDE_FRAMES;
    }

    if (gScreenWork2->page == 0)
        x = gRulesPageLabelSlideOffsets[panel->timer];
    else
        x = PAGE_LABEL_SLIDE_SPAN - gRulesPageLabelSlideOffsets[panel->timer];

    panel->x = x;
    panel->y = (PAGE_LABEL_SLIDE_SPAN - x) / PAGE_LABEL_Y_DIVISOR + PAGE_LABEL_Y_BASE;
    DrawSprite(panel->x, panel->y, panel->sprite, 0);
    panel->lastPage = gScreenWork2->page;
    if (panel->timer != 0)
        panel->timer--;
}

/*
 * Sets the page label's speed to zero and its acceleration towards the nearer screen edge,
 * depending on the current page.
 */
void BeginRulesPageLabelSlideOut(struct RulesPageLabelTask *panel)
{
    s32 acceleration;
    u8 page;

    page = gScreenWork2->page;
    if (page == 0)
    {
        panel->velocityX = (s32)page;
        acceleration = -2;
    }
    else
    {
        panel->velocityX = 0;
        acceleration = 2;
    }
    panel->accelerationX = acceleration;
}

/* Moves the page label sideways with increasing speed and draws it until it is off the screen. */
void SlideOutRulesPageLabel(struct RulesPageLabelTask *panel)
{
    panel->velocityX += panel->accelerationX;
    panel->x += panel->velocityX;

    DrawSprite((panel->x + OAM_X_WRAP) & OAM_X_MASK, (panel->y + OAM_Y_WRAP) & OAM_Y_MASK, panel->sprite, 0);

    if (panel->x < PAGE_LABEL_OFFSCREEN_LEFT || panel->x > SCREEN_WIDTH)
    {
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Creates the sliding page label of the rules screen with its starting height, no page drawn yet
 * and its slide timer full.
 */
void CreateRulesPageLabel(void)
{
    struct RulesPageLabelTask *label;

    label = (struct RulesPageLabelTask *)CreateTask(&gRulesPageLabelScript, 3);
    label->y = PAGE_LABEL_START_Y;
    label->lastPage = -1;
    label->timer = PAGE_LABEL_SLIDE_FRAMES;
}

/* Makes the page label slide out when the rules screen is closed. */
void DismissRulesPageLabel(void)
{
    ClearTaskUpdateFunctionsByScript(&gRulesPageLabelScript);
}

/*
 * Fills the work area of the rules screen: view-only flag, match settings, matching choices, first
 * page, and no running animation.
 */
void InitRulesScreenState(void)
{
    s32 i;
    u8 playerCount;

    (*(struct RulesScreenStateFields *volatile *)&gScreenWork2)->isViewOnly = gRulesScreenViewOnly;
    LoadMatchSettings(gScreenWork2);
    ConvertRulesToChoices_RulesScreen();
    playerCount = (*(struct RulesScreenStateFields *volatile *)&gScreenWork2)->playerCount;
    if (playerCount != 0)
    {
        i = playerCount;
        do
        {
            i--;
        } while (i != 0);
    }
    (*(struct RulesScreenStateFields *volatile *)&gScreenWork2)->page = 0;
    (*(struct RulesScreenStateFields *volatile *)&gScreenWork2)->ruleCursor = 0;
    for (i = 0; i < 8; i++)
    {
        (*(struct RulesScreenStateFields *volatile *)&gScreenWork2)->playerCursor |= 0xFF;
    }
    (*(struct RulesScreenStateFields *volatile *)&gScreenWork2)->runningAnimationCount = 0;
}

/*
 * Checks that the rules of the work area are valid (hangs if not) and converts them to the choice
 * number of each of the seven rule items: fog, weather, funds, day limit, capture limit, CO powers
 * and animation.
 */
void ConvertRulesToChoices_RulesScreen(void)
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
    if ((s16)(gScreenWork2->propertyFunds % FUNDS_STEP) != 0)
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

    gScreenWork2->ruleChoices.byName.fog = (gScreenWork2->fog == 0);
    gScreenWork2->ruleChoices.byName.weather = gScreenWork2->weatherRule;
    gScreenWork2->ruleChoices.byName.propertyFunds = gScreenWork2->propertyFunds / FUNDS_STEP - 2;
    gScreenWork2->ruleChoices.byName.dayLimit = gScreenWork2->dayLimit ? gScreenWork2->dayLimit - 4 : 0;
    gScreenWork2->ruleChoices.byName.captureLimit =
        gScreenWork2->captureLimit ? gScreenWork2->captureLimit + 1 - gScreenWork2->minCaptureLimit : 0;
    gScreenWork2->ruleChoices.byName.coPowers = (gScreenWork2->coPowerRule == 0);
    gScreenWork2->ruleChoices.byName.animation = gScreenWork2->animationOption;
}

/* Scrolls background 3 of the rules screen diagonally by one pixel every other frame. */
void ScrollRulesBackground(void)
{
    if (gFrameCounter & 1)
    {
        gBg3ScrollX += 1;
        gBg3ScrollY -= 1;
    }
}

/*
 * Sets up the match rules screen: callbacks, blending, backgrounds, palettes, tilemaps, sprite
 * pictures, page label, title and the seven rule items shown first.
 */
void InitRulesScreen(void)
{
    s32 size;
    volatile s32 *dmaControl;
    u8 *graphicsInfo;

    SetVBlankCallback((s32)((u8 *)UpdateMenuVBlank + 1));
    SetMainCallback((s32)((u8 *)UpdateMenuFrame + 1));
    SetupBackgrounds(&gDefaultBackgroundSetup);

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

    size = GetDecompressedSize(&gRulesScreenSpriteTiles);
    LZ77UnCompWram(&gRulesScreenSpriteTiles, (void *)0x02000000);

    dmaControl = (volatile s32 *)0x040000D4;
    dmaControl[0] = 0x02000000;
    dmaControl[1] = 0x06010000;
    dmaControl[2] = (size / 2) | (s32)0x80000000;
    ((s32 (*)(s32))StartMenuBackgroundScroll_MenuBackground)(dmaControl[2]);

    LoadMenuBackground(0, 0);
    LoadPalette(&gWindowTextPalette, 0x60, 0x20);
    LoadPalette(&gPanelPalette, 0x20, 0x20);
    DrawTilemapRect((u16 *)&gBg1TilemapBuffer, (u16 *)&gSetupTitleWindowTilemap, 0, 1, 0x10F8);
    DrawTilemapRect((u16 *)&gBg1TilemapBuffer, (u16 *)&gRuleDescriptionWindowTilemap, 1, 0x10, 0x10F8);
    LoadCoIconSpritePalette(0xE);
    InitRulesScreenState();

    gScreenWork2->nextSpriteTile = 0x210;
    gScreenWork2->nextSpriteTile += ((u16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0);
    gScreenWork2->nextSpriteTile += ((u16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 1);
    gScreenWork2->nextSpriteTile += ((u16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 2);
    gScreenWork2->nextSpriteTile += ((u16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 3);
    gScreenWork2->nextSpriteTile +=
        ((u16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0x62);
    gScreenWork2->nextSpriteTile +=
        ((u16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0x63);
    gScreenWork2->nextSpriteTile +=
        ((u16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0x64);
    gScreenWork2->nextSpriteTile +=
        ((u16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0x65);
    gScreenWork2->nextSpriteTile +=
        ((u16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0x68);
    gScreenWork2->nextSpriteTile +=
        ((u16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0x67);
    gScreenWork2->nextSpriteTile +=
        ((u16 (*)(u16, s32))LoadSpritePicture)(gScreenWork2->nextSpriteTile, 0x45);

    graphicsInfo = (u8 *)&gSpriteGraphicsInfo;
    LoadPalette((s32 *)((graphicsInfo[0x34C] << 5) + &gSpritePalettes), 0x280, 0x80);
    LoadPalette((s32 *)((graphicsInfo[4] << 5) + &gSpritePalettes), 0x300, 0x20);

    CreateRulesPageLabel();
    EndScreenTitle();
    CreateScreenTitle(7, 0x1E0, 0xF);
    DismissPlayerPanels();
    CreateRuleItems_RulesScreen();

    gScreenWork2->page = 0;
}

/*
 * Moves the cursor left or right through the 8 slots of the player page (0-3 CO, 4-7 team),
 * wrapping around and skipping slots marked as unavailable; the availability table has a null
 * address, so this looks like leftover code.
 */
void MovePlayerSetupCursor(void)
{
    s32 slot;
    u8 *unavailableSlots;

    slot = gScreenWork2->playerCursor;
    unavailableSlots = (u8 *)0;
    if (DPAD_LEFT & gKeyState->repeated)
    {
        PlaySoundEffect(SOUND_SELECT);
        do
        {
            slot = (slot - 1) & 7;
        } while (unavailableSlots[slot] == 0);
    }
    if (DPAD_RIGHT & gKeyState->repeated)
    {
        PlaySoundEffect(SOUND_SELECT);
        do
        {
            slot = (slot + 1) & 7;
        } while (unavailableSlots[slot] == 0);
    }
    gScreenWork2->playerCursor = slot;
}

/*
 * Draws the up and down arrows and the selection corners around the selected CO or team slot of
 * the player page.
 */
void DrawPlayerSetupCursor(void)
{
    struct PlayerSetupCursorOffsets local;
    struct MatchSetup *base;
    struct RulesPlayerPanelTask *panel;
    s16 *row;
    s32 idx;
    s32 teamRowOffset;

    local = gPlayerSetupCursorOffsets;
    base = gScreenWork2;

    panel = (struct RulesPlayerPanelTask *)base->playerPanels[base->playerCursor & 3];
    idx = base->playerCursor / 4;
    teamRowOffset = 0;
    if (base->playerCursor > 3)
    {
        teamRowOffset = ((struct RulesPlayerPanelTask *)base->playerPanels[base->playerCursor - 4])->team * 4;
    }

    DrawUpArrow_RulesScreen(panel->x + (row = local.offsets[idx])[0], panel->y + row[1] + teamRowOffset);
    DrawDownArrow_RulesScreen(panel->x + row[0], panel->y + row[1] + row[2] + teamRowOffset);
    DrawSelectionCorners(panel->x + row[3], panel->y + row[4] + teamRowOffset, row[5], row[6]);
}

/*
 * Up and Down cycle the coIndex player's CO through the list of available COs, then the CO's
 * icon, face and palette are reloaded.
 */
void ChangePlayerCoChoice(void)
{
    s8 *cursor;
    s32 idx;
    u8 *choices;
    u8 *choice;
    s32 coIndex;
    s32 step;
    u8 co;

    cursor = &gScreenWork2->playerCursor;
    idx = *cursor;
    choices = (u8 *)cursor - 0x1A;
    choice = choices + idx;
    coIndex = *choice;
    if (gKeyState->repeated & DPAD_UP)
    {
        step = gScreenWork2->selectableCoCount - 1;
        coIndex = (coIndex + step) % gScreenWork2->selectableCoCount;
    }
    if (gKeyState->repeated & DPAD_DOWN)
    {
        step = gScreenWork2->selectableCoCount + 1;
        coIndex = (coIndex + step) % gScreenWork2->selectableCoCount;
    }
    if (coIndex != *choice)
    {
        PlaySoundEffect(SOUND_SELECT);
        co = gScreenWork2->selectableCos[coIndex];
        LoadCoIconSpriteTiles(co, gScreenWork2->playerCursor * 4 + CO_ICON_TILES_FIRST);
        LoadCoFaceSpriteTiles(co, gScreenWork2->playerCursor * 0x10 + CO_FACE_TILES_FIRST);
        LoadCoSpritePalette_ScreenUtil(co, gScreenWork2->playerCursor);
        gScreenWork2->coChoices[gScreenWork2->playerCursor] = coIndex;
    }
}

/*
 * Up and Down cycle the selected player's team, skipping a choice that would put every player on
 * the same team.
 */
void ChangePlayerTeamChoice(void)
{
    s32 i;
    s32 cnt;
    s32 n;
    s32 step;
    struct RulesPlayerPanelTask *panel;

    panel = (struct RulesPlayerPanelTask *)gScreenWork2->playerPanels[gScreenWork2->playerCursor & 3];
    n = gScreenWork2->playerCount;

    if (DPAD_UP & gKeyState->repeated)
    {
        u8 *team = &panel->team;
        s32 v;
        s32 teamAndStep;

        step = n - 1;
        v = *team;
        do
        {
            do
            {
                teamAndStep = v + step;
            } while (0);
        } while (0);
        *team = teamAndStep % n;
        i = 0;
        do
        {
            cnt = 0;
        } while (0);
        while (i < gScreenWork2->playerCount)
        {
            if (((struct RulesPlayerPanelTask *)gScreenWork2->playerPanels[0])->team
                == ((struct RulesPlayerPanelTask *)gScreenWork2->playerPanels[i])->team)
                cnt++;
            i++;
        }
        if (cnt == gScreenWork2->playerCount)
            panel->team = (panel->team + step) % n;
        PlaySoundEffect(SOUND_SELECT);
    }

    if (DPAD_DOWN & gKeyState->repeated)
    {
        u8 *team = &panel->team;
        s32 v;
        s32 teamAndStep;

        step = n + 1;
        v = *team;
        do
        {
            do
            {
                teamAndStep = v + step;
            } while (0);
        } while (0);
        *team = teamAndStep % n;
        i = 0;
        do
        {
            cnt = 0;
        } while (0);
        while (i < gScreenWork2->playerCount)
        {
            if (((struct RulesPlayerPanelTask *)gScreenWork2->playerPanels[0])->team
                == ((struct RulesPlayerPanelTask *)gScreenWork2->playerPanels[i])->team)
                cnt++;
            i++;
        }
        if (cnt == gScreenWork2->playerCount)
            panel->team = (panel->team + step) % n;
        PlaySoundEffect(SOUND_SELECT);
    }
}

/* Changes the value under the player page cursor: the CO for slots 0-3, the team for slots 4-7. */
void ChangePlayerSetupChoice(void)
{
    if ((s32)(s8)gScreenWork2->playerCursor <= 3)
    {
        ChangePlayerCoChoice();
        return;
    }
    ChangePlayerTeamChoice();
}

/*
 * Runs one frame of the player page (cursor movement, CO or team change, cursor drawing) if a slot
 * is selected; no caller is known, so it is probably unused.
 */
void UpdatePlayerSetupPage(void)
{
    if ((s32)(s8)gScreenWork2->playerCursor >= 0)
    {
        MovePlayerSetupCursor();
        ChangePlayerSetupChoice();
        DrawPlayerSetupCursor();
    }
}

/*
 * Draws the up and down arrows around a rule, only in the directions where its value can still
 * change.
 */
void DrawRuleValueArrows(s32 rule)
{
    struct RuleItemPosition *item;

    item = (struct RuleItemPosition *)gScreenWork2->ruleItems[rule];
    if (item->wraps == 1 || item->choice != 0)
    {
        DrawUpArrow_RulesScreen(item->x + RULE_ARROW_X, item->y + RULE_ARROW_UP_Y);
    }
    if (item->wraps == 1 || item->choice < item->choiceCount - 1)
    {
        DrawDownArrow_RulesScreen(item->x + RULE_ARROW_X, item->y + RULE_ARROW_DOWN_Y);
    }
}

/*
 * Moves the cursor left or right among the 7 rules; it wraps around only on a fresh key press, not
 * on auto-repeat.
 */
void MoveRuleCursor_RulesScreen(void)
{
    s32 cursor;
    u16 repeated;
    u16 repeatedRight;

    cursor = gScreenWork2->ruleCursor;
    repeated = gKeyState->repeated;
    if (DPAD_LEFT & repeated)
    {
        if (cursor == 0)
        {
            if (repeated == gKeyState->pressed)
            {
                cursor = 6;
            }
        }
        else
        {
            cursor -= 1;
        }
    }
    repeatedRight = gKeyState->repeated;
    if (DPAD_RIGHT & repeatedRight)
    {
        if (cursor == 6)
        {
            if (repeatedRight == gKeyState->pressed)
            {
                cursor = 0;
            }
        }
        else
        {
            cursor += 1;
        }
    }
    if (cursor != gScreenWork2->ruleCursor)
    {
        gScreenWork2->pulseTimer = 0;
        PlaySoundEffect(SOUND_SELECT);
    }
    gScreenWork2->ruleCursor = cursor;
}

/*
 * Up and Down change the choice of a rule, stopping at the ends or wrapping around depending on
 * the rule, with a sound on change.
 */
void ChangeRuleValue(struct Task *task)
{
    struct RuleItemExtra *item = (struct RuleItemExtra *)task;
    u8 *choice = &item->choice;
    u8 choiceValue;

    item->previousChoice = *choice;
    if (item->wraps == 0)
    {
        if (gKeyState->repeated & DPAD_UP)
        {
            if (*choice != 0)
                (*choice)--;
        }
        if (gKeyState->repeated & DPAD_DOWN)
        {
            if (item->choice < item->choiceCount - 1)
                item->choice++;
        }
    }
    else
    {
        if (gKeyState->repeated & DPAD_UP)
        {
            choiceValue = *choice;
            if (choiceValue == 0)
                choiceValue = item->choiceCount;
            *choice = choiceValue - 1;
        }
        if (gKeyState->repeated & DPAD_DOWN)
        {
            if (item->choice == item->choiceCount - 1)
                item->choice = 0;
            else
                item->choice++;
        }
    }
    if (item->previousChoice != item->choice)
        PlaySoundEffect(SOUND_SELECT);
}

/* Clears the selected flag of all 7 rule items and sets it on the one under the cursor. */
void MarkSelectedRule_RulesScreen(void)
{
    s32 i;

    i = 0;
    do
    {
        ((struct HorizontalRuleItemTask *)gScreenWork2->ruleItems[i])->isIconScaled = 0;
        i += 1;
    } while (i <= 6);

    ((struct HorizontalRuleItemTask *)gScreenWork2->ruleItems[gScreenWork2->ruleCursor])->isIconScaled = 1;
}

/*
 * Runs one frame of the rules page: cursor, value change and arrows unless view-only, and the
 * pulsing size of the selected rule's sprite.
 */
void UpdateRulesPage(void)
{
    s32 divisor;
    s32 cosScale;
    s32 negSinScale;
    s32 sinScale;

    (*(u16 *)&gScreenWork2->pulseTimer)++;
    MoveRuleCursor_RulesScreen();
    if (gRulesScreenViewOnly == 0)
    {
        ChangeRuleValue(gScreenWork2->ruleItems[gScreenWork2->ruleCursor]);
        DrawRuleValueArrows((s32)gScreenWork2->ruleCursor);
    }
    MarkSelectedRule_RulesScreen();
    divisor = ((s32)(GetSin((s32)((s32)gScreenWork2->pulseTimer * PULSE_ANGLE_STEP) % 360) << 0x10) >> 0x19)
              + 0x100;
    cosScale = (s16)(((s32)(GetCos(0) << 0x10) >> 0xE) / divisor);
    negSinScale = (s16)((0 - ((s32)(GetSin(0) << 0x10) >> 0xE)) / divisor);
    sinScale = (s16)(((s32)(GetSin(0) << 0x10) >> 0xE) / divisor);
    ((void (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(
        0, cosScale, negSinScale, sinScale, (s16)(((s32)(GetCos(0) << 0x10) >> 0xE) / divisor));
}

/*
 * Fades one colour of sprite palette 4 back and forth between dark and light grey over 32 frames;
 * probably the colour of the cursor sprites.
 */
void PulseRulesCursorColor(void)
{
    s32 frame;
    s32 component;
    s32 color;
    u16 *palette;

    frame = gFrameCounter & CURSOR_COLOR_MAX;
    if (frame > 0xF)
    {
        frame = CURSOR_COLOR_MAX - frame;
    }
    palette = (u16 *)gPaletteBuffer;
    component = frame + CURSOR_COLOR_MIN;
    color = component << 10;
    component = component << 5;
    color = color + component;
    color = color + CURSOR_COLOR_MIN;
    color = color + frame;
    palette += CURSOR_PALETTE_OFFSET;
    *palette = (u16)color;
    RequestPaletteUpdate();
}

/*
 * Prints the description of the selected rule (or of the chosen animation setting) at the bottom
 * of the screen when it changes; blank on the player page.
 */
void UpdateRuleDescription(void)
{
    u8 *descriptions;
    u8 *text;
    s32 index;

    if (gScreenWork2->page == 0)
    {
        if (gScreenWork2->ruleCursor != 6)
        {
            descriptions = &gRuleDescriptions;
            index = (s8)gScreenWork2->ruleCursor * 4;
        }
        else
        {
            descriptions = &gAnimationRuleDescriptions;
            index = (s32)gScreenWork2->animationOption * 4;
        }
        text = *(u8 **)((u32)index + (u32)descriptions);
    }
    else
    {
        text = &gEmptyRuleDescription;
    }
    if (text != gScreenWork2->description)
    {
        EndTextTasks();
        FillTilemapRect(&gBg0TilemapBuffer, DESCRIPTION_TILE_X, DESCRIPTION_TILE_Y, DESCRIPTION_TILE_WIDTH,
                        DESCRIPTION_TILE_HEIGHT, DESCRIPTION_TILE_ATTR);
        ((s8 *)StartText(DESCRIPTION_TILE_X, DESCRIPTION_TILE_Y, (s32)&gBg0TilemapBuffer, (s32)text,
                         DESCRIPTION_TEXT_SPEED, DESCRIPTION_TEXT_DELAY))[0x3A] = 2;
        gScreenWork2->description = text;
    }
}

/*
 * Main loop of the rules screen: Start confirms, B leaves, L shows the player page and R returns
 * to the rules page.
 */
void UpdateRulesScreen_RulesScreen(void)
{
    PulseRulesCursorColor();
    if (gScreenWork2->runningAnimationCount == 0)
    {
        if (gRulesScreenViewOnly == 0 && (gKeyState->pressed & 8))
        {
            ClearTaskUpdateFunction(gCurrentTask);
        }
        if (gKeyState->held & 2)
        {
            gRulesScreenViewOnly = 1;
            ClearTaskUpdateFunction(gCurrentTask);
        }
        if (gScreenWork2->page == 0 && (gKeyState->pressed & 0x200))
        {
            PlaySoundEffect(SOUND_PAGE_CHANGE);
            EndScreenTitle();
            CreateScreenTitle(RULES_TITLE_SECOND_PAGE, RULES_TITLE_Y, RULES_TITLE_SPEED);
            DismissRuleItems();
            CreatePlayerPanels();
            gScreenWork2->page = 1;
            return;
        }
        if (gScreenWork2->page == 1 && (gKeyState->pressed & 0x100))
        {
            PlaySoundEffect(SOUND_PAGE_CHANGE);
            EndScreenTitle();
            CreateScreenTitle(RULES_TITLE_FIRST_PAGE, RULES_TITLE_Y, RULES_TITLE_SPEED);
            DismissPlayerPanels();
            CreateRuleItems_RulesScreen();
            gScreenWork2->page = 0;
            return;
        }
        if (gScreenWork2->page == 0)
        {
            UpdateRulesPage();
        }
        UpdateRuleDescription();
    }
}

/*
 * Plays the cancel or confirm sound and slides out the rule items, the player panels and the page
 * label.
 */
void CloseRulesScreen(void)
{
    if (gRulesScreenViewOnly != 0)
    {
        PlaySoundEffect(SOUND_CANCEL);
    }
    else
    {
        PlaySoundEffect(SOUND_RULES_CONFIRMED);
    }
    DismissRuleItems();
    DismissPlayerPanels();
    DismissRulesPageLabel();
}

/*
 * Removes the title shown for the current page when the rules screen ends; the two parameters are
 * passed through unchanged.
 */
void EndRulesScreenTitle(void)
{
    EndScreenTitle();
}

/* Opens the match rules screen with the rules editable. */
void StartRulesScreen(void)
{
    gRulesScreenViewOnly = 0;
    CreateTask(&gRulesScreenScript, 2);
}

/* Opens the match rules screen in view-only mode, where values cannot be changed. */
void StartRulesScreenViewOnly(void)
{
    gRulesScreenViewOnly = 1;
    CreateTask(&gRulesScreenScript, 2);
}

/* Returns true while the task script of the rules screen is running. */
bool8 IsRulesScreenOpen(void)
{
    return FindTaskByScript((s32)gRulesScreenScript) != -1;
}
