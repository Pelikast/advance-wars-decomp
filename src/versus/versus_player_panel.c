/*
 * Player panels of the versus match setup screen: creation, placement, drop and exit
 * animations, and removal.
 */

#include "system.h"
#include "battle.h"
#include "versus.h"
#include "link.h"

#define PLAYER_PANEL_WIDTH       50
#define PLAYER_PANEL_HEIGHT      40
#define PLAYER_PANEL_DROP_FRAMES 12

extern s16 gPlayerPanelDropHeightsTeamStep[];
extern s16 gPlayerPanelDropHeightsCoStep[];

/* Fields of struct PlayerPanelTask after its x position that have no names yet. */
struct PlayerPanelExtra
{
    u8 filler00[0x30];
    s32 unk30;
    s32 unk34;
};

/* Vertical acceleration of a panel leaving the screen, in pixels per frame. */
#define PLAYER_PANEL_EXIT_ACCELERATION    2
#define PLAYER_PANEL_EXIT_UP_ACCELERATION 0xFFFE /* -2, stored as u16 */

/* Tile of the CO portrait and icon of a player; the palette bank of the player is added to the
 * portrait and name tile attributes. */
#define CO_PORTRAIT_TILE_BASE      0x190
#define CO_PORTRAIT_TILE_STRIDE    16
#define CO_PORTRAIT_PALETTE_STRIDE 0x1000
#define CO_ICON_TILE_BASE          0x1D0
#define CO_ICON_TILE_STRIDE        4
/* High bits select the palette of the name text. */
#define CO_NAME_TILE_BASE   (-0x1E30)
#define CO_NAME_TILE_STRIDE 4

/* y position of the panels when the setup opens, on the CO step. */
#define PLAYER_PANEL_CO_STEP_Y 64

/* Title sprite of the setup screens. */
#define SCREEN_TITLE_TILE_BASE 0x1E0
#define SCREEN_TITLE_PALETTE   15

/* Prepares a player panel to leave by the top: vertical speed 0, acceleration -2. */
void InitPlayerPanelExitUp(struct PlayerPanelTask *task)
{
    task->acceleration = PLAYER_PANEL_EXIT_UP_ACCELERATION;
    task->velocity = 0;
}

/*
 * Accelerates a player panel upward and draws it; once it is above the screen, lets its script
 * continue to the end.
 */
void UpdatePlayerPanelExitUp(struct PlayerPanelTask *task)
{
    u16 acceleration;
    u32 velocity;
    u32 y;

    acceleration = task->acceleration;
    velocity = task->velocity + acceleration;
    task->velocity = velocity;
    y = (u16)task->y + velocity;
    task->y = y;
    if ((s32)(s16)y < -PLAYER_PANEL_HEIGHT)
        ClearTaskUpdateFunction(gCurrentTask);
    DrawPlayerPanel(task);
}

/* Prepares a player panel to fall off the bottom (speed 0, acceleration 2) and counts one more
 * running animation. */
void InitPlayerPanelExitDown(struct PlayerPanelTask *task)
{
    task->acceleration = PLAYER_PANEL_EXIT_ACCELERATION;
    task->velocity = 0;
    gScreenWork2->runningAnimationCount++;
}

/*
 * Accelerates a player panel downward and draws it; once below the screen, counts one less running
 * animation and lets its script end.
 */
void UpdatePlayerPanelExitDown(struct PlayerPanelTask *task)
{
    u16 acceleration;
    u32 velocity;
    u32 y;

    acceleration = task->acceleration;
    velocity = task->velocity + acceleration;
    task->velocity = velocity;
    y = (u16)task->y + velocity;
    task->y = y;
    if ((s32)(s16)y > SCREEN_HEIGHT)
    {
        gScreenWork2->runningAnimationCount--;
        ResyncLinkKeys();
        ClearTaskUpdateFunction(gCurrentTask);
    }
    DrawPlayerPanel(task);
}

/*
 * Starts the 12-frame drop of a player panel to its team step position and counts one more running
 * animation.
 */
void InitPlayerPanelDropToTeamStep(struct PlayerPanelTask *task)
{
    gScreenWork2->runningAnimationCount++;
    task->animationStep = PLAYER_PANEL_DROP_FRAMES - 1;
    task->baseY = 0;
}

/*
 * After a delay, drops a player panel from the top to its team step position using a height table,
 * then counts one less running animation.
 */
void UpdatePlayerPanelDropToTeamStep(struct PlayerPanelTask *task)
{
    if ((s16)task->delay != 0)
    {
        task->delay--;
        return;
    }
    task->y = task->baseY + gPlayerPanelDropHeightsTeamStep[task->animationStep];
    DrawPlayerPanel(task);
    if ((task->animationStep = task->animationStep - 1) < 0)
    {
        gScreenWork2->runningAnimationCount--;
        ResyncLinkKeys();
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Starts the 12-frame drop of a player panel to its CO step position and counts one more running
 * animation.
 */
void InitPlayerPanelDropToCoStep(struct PlayerPanelTask *task)
{
    gScreenWork2->runningAnimationCount++;
    task->animationStep = PLAYER_PANEL_DROP_FRAMES - 1;
    task->baseY = 0;
}

/*
 * After a delay, drops a player panel from the top to its CO step position using a height table,
 * then counts one less running animation.
 */
void UpdatePlayerPanelDropToCoStep(struct PlayerPanelTask *task)
{
    if ((s16)task->delay != 0)
    {
        task->delay--;
        return;
    }
    task->y = task->baseY + gPlayerPanelDropHeightsCoStep[task->animationStep];
    DrawPlayerPanel(task);
    if ((task->animationStep = task->animationStep - 1) < 0)
    {
        gScreenWork2->runningAnimationCount--;
        ResyncLinkKeys();
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Returns the x position of a player's panel, spacing the 50-pixel-wide panels evenly across the
 * screen.
 */
s32 GetPlayerPanelX(s32 player)
{
    s32 x;
    s32 margin;
    u8 playerCount;

    playerCount = gScreenWork2->playerCount;
    x = SCREEN_WIDTH - (playerCount * PLAYER_PANEL_WIDTH);
    x = x / (playerCount + 1);
    margin = x;
    if (player > 0)
    {
        s32 remaining;

        remaining = player;
        do
        {
            x += PLAYER_PANEL_WIDTH;
            x += margin;
            remaining--;
        } while (remaining != 0);
    }
    return x;
}

/*
 * Creates the screen title and one panel per player when the setup screen opens, and loads each
 * player's CO picture, icon and palette.
 */
void CreatePlayerPanelsOnOpening(void)
{
    s32 i;
    struct PlayerPanelTask *panel;
    u8 co;

    CreateScreenTitle(8, SCREEN_TITLE_TILE_BASE, SCREEN_TITLE_PALETTE);
    for (i = 0; i < gScreenWork2->playerCount; i++)
    {
        panel = (struct PlayerPanelTask *)CreateTask(&gPlayerPanelScript, 3);
        panel->playerNumber = i;
        gScreenWork2->playerPanels[i] = (struct Task *)panel;
        panel->filler46[0] = 0;
        panel->x = GetPlayerPanelX(i);
        panel->baseY = PLAYER_PANEL_CO_STEP_Y;
        panel->delay = i * 2;
        panel->portraitTile =
            i * CO_PORTRAIT_TILE_STRIDE + CO_PORTRAIT_TILE_BASE + i * CO_PORTRAIT_PALETTE_STRIDE;
        panel->nameTile = i * CO_NAME_TILE_STRIDE + CO_NAME_TILE_BASE;
        co = gScreenWork2->selectableCos[gScreenWork2->coChoices[i]];
        LoadCoIconSpriteTiles(co, i * CO_ICON_TILE_STRIDE + CO_ICON_TILE_BASE);
        LoadCoFaceSpriteTiles(co, i * CO_PORTRAIT_TILE_STRIDE + CO_PORTRAIT_TILE_BASE);
        LoadCoSpritePalette_ScreenUtil(co, i);
    }
}

/*
 * Creates the title, the player panels dropping to their team step position and each player's
 * dropping sign, and loads the CO graphics; used when coming back from the rules.
 */
void CreatePlayerPanelsForTeamStep(void)
{
    s32 i;
    struct PlayerPanelTask *panel;
    u8 co;

    CreateScreenTitle(8, SCREEN_TITLE_TILE_BASE, SCREEN_TITLE_PALETTE);
    for (i = 0; i < gScreenWork2->playerCount; i++)
    {
        panel = (struct PlayerPanelTask *)CreateTask(&gPlayerPanelDropToTeamStepScript, 3);
        panel->playerNumber = i;
        gScreenWork2->playerPanels[i] = (struct Task *)panel;
        panel->filler46[0] = 0;
        panel->x = GetPlayerPanelX(i);
        panel->baseY = 0;
        panel->delay = i * 2;
        panel->portraitTile =
            i * CO_PORTRAIT_TILE_STRIDE + CO_PORTRAIT_TILE_BASE + i * CO_PORTRAIT_PALETTE_STRIDE;
        panel->nameTile = i * CO_NAME_TILE_STRIDE + CO_NAME_TILE_BASE;
        co = gScreenWork2->selectableCos[gScreenWork2->coChoices[i]];
        LoadCoIconSpriteTiles(co, i * CO_ICON_TILE_STRIDE + CO_ICON_TILE_BASE);
        LoadCoFaceSpriteTiles(co, i * CO_PORTRAIT_TILE_STRIDE + CO_PORTRAIT_TILE_BASE);
        LoadCoSpritePalette_ScreenUtil(co, i);
        panel = (struct PlayerPanelTask *)CreateTask(&gDroppingPlayerSignScript, 3);
        InitDroppingTeamSign((struct Task *)panel, GetPlayerPanelX(i) + 8, i, i * 2);
    }
}

/*
 * Creates the title and the player panels dropping to their CO step position, and loads the CO
 * graphics; used when coming back from the rules.
 */
void CreatePlayerPanelsForCoStep(void)
{
    s32 i;
    struct PlayerPanelTask *panel;
    u8 co;

    CreateScreenTitle(8, SCREEN_TITLE_TILE_BASE, SCREEN_TITLE_PALETTE);
    for (i = 0; i < gScreenWork2->playerCount; i++)
    {
        panel = (struct PlayerPanelTask *)CreateTask(&gPlayerPanelDropToCoStepScript, 3);
        panel->playerNumber = i;
        gScreenWork2->playerPanels[i] = (struct Task *)panel;
        panel->filler46[0] = 0;
        panel->x = GetPlayerPanelX(i);
        panel->baseY = 0;
        panel->delay = i * 2;
        panel->portraitTile =
            i * CO_PORTRAIT_TILE_STRIDE + CO_PORTRAIT_TILE_BASE + i * CO_PORTRAIT_PALETTE_STRIDE;
        panel->nameTile = i * CO_NAME_TILE_STRIDE + CO_NAME_TILE_BASE;
        co = gScreenWork2->selectableCos[gScreenWork2->coChoices[i]];
        LoadCoIconSpriteTiles(co, i * CO_ICON_TILE_STRIDE + CO_ICON_TILE_BASE);
        LoadCoFaceSpriteTiles(co, i * CO_PORTRAIT_TILE_STRIDE + CO_PORTRAIT_TILE_BASE);
        LoadCoSpritePalette_ScreenUtil(co, i);
    }
}

/*
 * Ends the screen title and makes all player panels and player signs go on to the exit part of
 * their scripts, before the rules items are shown.
 */
void RemovePlayerPanels(void)
{
    s32 i;
    struct PlayerPanelTask *panel;
    s8 panelIndex;
    s8 dropIndex;

    EndScreenTitle();
    panelIndex = FindTaskByScript(&gPlayerPanelScript);
    if ((panelIndex != -1)
        || (dropIndex = FindTaskByScript(&gPlayerPanelDropToTeamStepScript), (dropIndex != panelIndex))
        || (FindTaskByScript(&gPlayerPanelDropToCoStepScript) != dropIndex))
    {
        for (i = 0; i < gScreenWork2->playerCount; i++)
        {
            panel = (struct PlayerPanelTask *)gScreenWork2->playerPanels[i];
            /* the further right a panel is, the later it leaves */
            panel->delay = panel->x / 32;
            ((struct PlayerPanelExtra *)panel)->unk34 = -5;
            ((struct PlayerPanelExtra *)panel)->unk30 = 0;
        }
        ClearTaskUpdateFunctionsByScript(&gPlayerPanelScript);
        ClearTaskUpdateFunctionsByScript(&gPlayerPanelDropToTeamStepScript);
        ClearTaskUpdateFunctionsByScript(&gPlayerPanelDropToCoStepScript);
        ClearTaskUpdateFunctionsByScript(&gRisingTeamSignScript);
        ClearTaskUpdateFunctionsByScript(&gDroppingPlayerSignScript);
    }
}
