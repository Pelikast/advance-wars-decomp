/*
 * Menu screen setup: rank from score, map selection screen graphics and callbacks, menu screen
 * graphics, and the scrolling menu background task.
 */

#include "system.h"
#include "text.h"
#include "menu.h"
#include "versus.h"
#include "title.h"

/* Highest score that still gives each rank; a higher score gives the next rank. */
#define RANK_0_MAX_SCORE 249
#define RANK_1_MAX_SCORE 449
#define RANK_2_MAX_SCORE 649
#define RANK_3_MAX_SCORE 849
#define RANK_4_MAX_SCORE 949

/* Tilemaps and map preview data in video memory. */
#define BG0_TILEMAP_VRAM           0x06007000
#define BG1_TILEMAP_VRAM           0x0600F000
#define BG2_TILEMAP_VRAM           0x06007800
#define BG3_TILEMAP_VRAM           0x0600F800
#define BG_TILEMAP_SIZE            0x800
#define MAP_PREVIEW_TILES_VRAM     0x06002EA0
#define MAP_PREVIEW_TILES_SIZE     0x200
#define MAP_PREVIEW_PALETTE_OFFSET 0x20
#define MAP_PREVIEW_PALETTE_SIZE   0x20

/* Calls and callbacks into Thumb code need the lowest bit of their address set. */
#define THUMB_FUNCTION(fn) ((s32) & (fn) + 1)

/*
 * Converts a score to a rank from 0 to 5, with steps at 250, 450, 650, 850 and 950; the top
 * rank is not given in game mode 0.
 */
s16 GetRankFromScore(s16 score)
{
    if (score <= RANK_0_MAX_SCORE)
        return 0;
    if (score <= RANK_1_MAX_SCORE)
        return 1;
    if (score <= RANK_2_MAX_SCORE)
        return 2;
    if (score <= RANK_3_MAX_SCORE)
        return 3;
    if (score <= RANK_4_MAX_SCORE || gGameState.gameMode == GAME_MODE_FIELD_TRAINING)
        return 4;
    return 5;
}

/*
 * Sets up the backgrounds, characters (chosen by game mode), tilemaps, map preview tiles and
 * palette, cursor and windows for the map selection screen.
 */
void SetupMapSelectGraphics(void)
{
    SetupBackgrounds(&gDefaultBackgroundSetup);
    SetVBlankIrqFlag();
    CommitDisplayRegisters();

    switch (gGameState.gameMode)
    {
    case GAME_MODE_FIELD_TRAINING:
    case GAME_MODE_CAMPAIGN:
        LoadMapSelectCharacters(0);
        break;
    case GAME_MODE_WAR_ROOM:
    case 4:
        LoadMapNameCharacters(0);
        break;
    case GAME_MODE_VERSUS:
        LoadMapNameCharacters(0);
        break;
    }

    CopyMemory(&gBg0TilemapBuffer, BG0_TILEMAP_VRAM, BG_TILEMAP_SIZE);
    CopyMemory(&gBg1TilemapBuffer, BG1_TILEMAP_VRAM, BG_TILEMAP_SIZE);
    CopyMemory(&gBg2TilemapBuffer, BG2_TILEMAP_VRAM, BG_TILEMAP_SIZE);
    CopyMemory(&gBg3TilemapBuffer, BG3_TILEMAP_VRAM, BG_TILEMAP_SIZE);
    CopyMemory(&gMapPreviewTiles, MAP_PREVIEW_TILES_VRAM, MAP_PREVIEW_TILES_SIZE);
    LoadPalette(&gMapPreviewPalette, MAP_PREVIEW_PALETTE_OFFSET, MAP_PREVIEW_PALETTE_SIZE);
    LoadCursorGraphics();
    LoadWindowGraphics(0);
}

/*
 * Builds the map list for the current game mode, sets up the map selection graphics and installs
 * the standard menu callbacks.
 */
void PrepareMapSelectScreen(void)
{
    BuildMapListForGameMode(gGameState.gameMode);
    SetupMapSelectGraphics();
    SetMainCallback(THUMB_FUNCTION(UpdateMenuFrame));
    SetVBlankCallback(THUMB_FUNCTION(UpdateMenuVBlank));
}

/* Unused: does the same as the function that prepares the map selection screen. */
u16 PrepareMapSelectScreenCopy(void)
{
    s32 mainCallback;

    BuildMapListForGameMode(gGameState.gameMode);
    SetupMapSelectGraphics();
    mainCallback = THUMB_FUNCTION(UpdateMenuFrame);
    SetMainCallback(mainCallback);
    SetVBlankCallback(THUMB_FUNCTION(UpdateMenuVBlank));
}

/* Does nothing and has no known caller. */
void Unused_MenuScreenSetup(void)
{
}

/*
 * Sets up the backgrounds, tilemaps, cursor and main menu characters for a menu screen without a
 * map list, then installs the standard menu callbacks.
 */
void PrepareMenuScreen(void)
{
    SetupBackgrounds(&gDefaultBackgroundSetup);
    SetVBlankIrqFlag();
    CommitDisplayRegisters();
    CopyMemory(&gBg0TilemapBuffer, BG0_TILEMAP_VRAM, BG_TILEMAP_SIZE);
    CopyMemory(&gBg1TilemapBuffer, BG1_TILEMAP_VRAM, BG_TILEMAP_SIZE);
    CopyMemory(&gBg2TilemapBuffer, BG2_TILEMAP_VRAM, BG_TILEMAP_SIZE);
    CopyMemory(&gBg3TilemapBuffer, BG3_TILEMAP_VRAM, BG_TILEMAP_SIZE);
    LoadCursorGraphics();
    LoadMainMenuCharacters(0);
    SetMainCallback(THUMB_FUNCTION(UpdateMenuFrame));
    SetVBlankCallback(THUMB_FUNCTION(UpdateMenuVBlank));
}

/*
 * Loads the shared menu picture on background 3 in its first colour variant and requests the
 * tilemap update.
 */
void ShowMenuBackground(void)
{
    LoadMenuBackground(0, 0);
    RequestBgTilemapUpdate(3);
}

/* Scrolls the menu picture on background 3 diagonally by one pixel every two frames. */
void ScrollMenuBackground(void)
{
    if (gFrameCounter & 1)
    {
        gBg3ScrollY -= 1;
        gBg3ScrollX += 1;
    }
}

/* Shows the shared menu picture and starts the task that scrolls it. */
void ShowScrollingMenuBackground(void)
{
    ShowMenuBackground();
    CreateTaskGetIndex(&gMenuBackgroundScrollTaskScript, 0);
}

/* Stops the task that scrolls the menu picture. */
void StopMenuBackgroundScroll(void)
{
    EndTaskByScript((s32)&gMenuBackgroundScrollTaskScript);
}
