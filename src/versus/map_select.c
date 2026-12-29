/*
 * Map selection screen for Versus, War Room and other modes: layout and list of maps, map names
 * and category, preview of the selected map, opponents, cursor and scroll bar.
 */

#include "system.h"
#include "text.h"
#include "co.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "link.h"
#include "save.h"
#include "title.h"
#include "sound.h"

/* Map numbers up to this one are built-in maps, the ones above are designed maps. */
#define LAST_BUILT_IN_MAP 0xA3

/* Map categories in Versus: from the first one to the last one. */
#define FIRST_MAP_CATEGORY 2
#define LAST_MAP_CATEGORY  8

/* Map numbers of War Room maps start here. */
#define FIRST_WAR_ROOM_MAP 0x60

#define GAME_MODE_RANKING_SCREEN 4 /* ranking screen */

extern u8 gMapCategory;
extern u8 gSavedMapSelectionByCategory[9];
extern u8 gSavedMapScrollByCategory[9];
extern u8 gSavedMapSelection;
extern u8 gSavedMapScroll;
extern u8 *gMapCategoryNames[];
extern u8 gHiddenMapNameText[];
extern u16 gBg0MapListTilemapArea[];
extern u8 gDisplayedRecordRank;
extern u8 gDisplayedRecordCo;
extern u8 gRecordCoEmblemTiles;
extern u8 gOpponentCoPanelSprite;
extern u8 gMapListCursorSprite;
extern u8 gMapPreviewPlaceholderTiles;
extern u8 gMapPreviewScript;
extern u8 gScrollArrowBobOffsets[];
extern u8 gMenuBackgroundTiles;
extern u8 gMenuBackgroundTilemap2;
extern u8 gMenuBackgroundPalettes2;
extern u8 gRankEmblemTiles;
extern u8 gRankScreenPicturePalette;
extern u32 gRankScreenPictures[];
extern u8 gWarRoomMapListPanelTilemap;
extern u8 gMapListPanelTopTilemap;
extern u8 gMapListPanelBodyTilemap;
extern u8 gMapSelectWindowTiles;
extern u8 gMapSelectBgConfig;
extern u8 gMapSelectBackgroundScript;
extern u8 gDelayedMapPreviewScript;
extern u8 gMapListMoveScript;
extern u8 gScrollBarPartSprites;
extern u8 gWarRoomPanelSprite;
extern u8 gMapPropertyCountsSprite;

/* Sizes of a tile and of a palette in bytes. */
#define TILE_BYTES        0x20
#define PALETTE_BYTES     0x20
#define BASIC_TILES_BYTES (8 * TILE_BYTES)

/* Video memory addresses used on the map selection screen. */
#define BACKGROUND_TILE_BLOCK_2 0x06008000
#define OBJECT_TILE_VRAM        0x06010000

/* Tile number used to clear tilemaps. */
#define BLANK_TILE 0x174

/* Shift of a palette number in a tile attribute. */
#define PALETTE_SHIFT 12

/* Height in tile rows of one map name. */
#define MAP_NAME_ROW_HEIGHT 2

/* Steps of the animation of the map list. */
#define TEXT_ANIMATION_REDRAW                  1
#define TEXT_ANIMATION_SCROLL                  2
#define TEXT_ANIMATION_CATEGORY_START          10
#define TEXT_ANIMATION_CATEGORY_DRAW_ROWS      18
#define TEXT_ANIMATION_CATEGORY_SHIFT_OUT_LAST 26

/* Best record display in War Room. */
#define WAR_ROOM_RECORD(mapNumber)          (&gWarRoomRecords[(mapNumber) - FIRST_WAR_ROOM_MAP].places[0])
#define WAR_ROOM_RECORD_PALETTE             0x8000
#define WAR_ROOM_RECORD_DAYS_Y              0x10
#define WAR_ROOM_RECORD_SCORE_Y             0x12
#define WAR_ROOM_RECORD_RANK_PALETTE_OFFSET 0x380
#define WAR_ROOM_RECORD_CO_VRAM             0x06010B00
#define WAR_ROOM_RECORD_RANK_VRAM           0x06010B80
#define SMALL_CO_FACE_TILE_BYTES            0x80
#define SMALL_CO_FACE_TILE_COUNT            0x10
#define OPPONENT_CO_FACE_FIRST_TILE         0x88
#define OPPONENT_CO_PALETTE_BASE            9
#define OPPONENT_CO_FACE_PALETTE_BASE       0x19

/* Selected map in the map list. */
#define SELECTED_MAP_NUMBER (gMapList.mapNumbers[gMapSelectWork->selectedEntry])

/* Slide and sprite constants of the opponents' CO faces and the map preview. */
#define OPPONENT_SLIDE_STEP            4
#define OPPONENT_SLIDE_MAX             0x4d
#define OPPONENT_SLIDE_THRESHOLD       0x2c
#define OPPONENT_SLIDE_OFFSET          0x2d
#define MAP_PREVIEW_TILES_VRAM         0x06002EA0
#define MAP_PREVIEW_TILE_ATTRIBUTE     0x5175
#define MAP_PREVIEW_TILE_INDEX         0x175
#define MAP_PREVIEW_PALETTE_SHIFT      12
#define CURSOR_PALETTE_ADDRESS         0x270
#define CURSOR_ATTRIBUTE               0x3551
#define CURSOR_ARROW_TILE              0x5150
#define MENU_BACKGROUND_PALETTE_OFFSET 0x1C0
#define MENU_BACKGROUND_PALETTE_BYTES  0x40
#define RANK_EMBLEM_PALETTE_OFFSET     0x11
#define RANK_EMBLEM_LAST_INDEX         0x12

/* Y position of the first rank emblem in the list. */
#define FIRST_RANK_EMBLEM_Y 0x29

/* Keys and steps of the map list. */
#define MAP_LIST_KEY_RIGHT         0x10
#define MAP_LIST_KEY_LEFT          0x20
#define MAP_LIST_KEY_UP            0x40
#define MAP_LIST_KEY_DOWN          0x80
#define MAP_LIST_KEY_R             0x100
#define MAP_LIST_KEY_L             0x200
#define MAP_LIST_KEY_DIRECTIONS    (MAP_LIST_KEY_UP | MAP_LIST_KEY_DOWN)
#define MAP_LIST_KEY_CATEGORY      (MAP_LIST_KEY_LEFT | MAP_LIST_KEY_RIGHT | MAP_LIST_KEY_L | MAP_LIST_KEY_R)
#define MAP_LIST_KEY_CATEGORY_NEXT (MAP_LIST_KEY_RIGHT | MAP_LIST_KEY_R)
#define KEY_MASK_B                 2
#define KEY_MASK_CONFIRM           0xB
#define MAP_LIST_ROW_HEIGHT        0x10
#define SOUND_MAP_CONFIRM          0x71

#define MOVE_DIRECTION_UP                1
#define MOVE_DIRECTION_DOWN              2
#define MOVE_DIRECTION_PREVIOUS_CATEGORY 3
#define MOVE_DIRECTION_NEXT_CATEGORY     4

#define SCROLL_BAR_SEGMENT_HEIGHT 0x10
#define SCROLL_BAR_PERCENT        100
#define SCROLL_BAR_PRECISION      500
#define SCROLL_BAR_ATTRIBUTE      0x6165

/* Task priorities of the map selection screen. */
#define MAP_SELECT_TASK_PRIORITY         1
#define MAP_SELECT_SPRITES_TASK_PRIORITY 0x7E
#define MAP_LIST_CURSOR_TASK_PRIORITY    0x7F

/* Pause of the War Room rank animation when it returns to frame 0. */
#define RANK_ANIMATION_PAUSE_FRAMES 30

extern u8 gMapListCursorScript;
extern u8 *gMapListCursorSprites[];
extern u8 gMapSelectSpritesScript;
extern const u8 gMapSelectScript[];

/* Map preview slide: starting offset, step of the slide out, scroll when reset and last step. */
#define MAP_PREVIEW_SLIDE_DISTANCE  0xFF
#define MAP_PREVIEW_OUT_STEP        0x28
#define MAP_PREVIEW_SCROLL_RESET    0x100
#define MAP_PREVIEW_SLIDE_LAST_STEP 15

/* Offset added to the preview area scroll to place the preview of a designed map. */
#define DESIGNED_MAP_PREVIEW_OFFSET_X 0x28
#define DESIGNED_MAP_PREVIEW_OFFSET_Y 0x20

/* Blend weight the fade of the map preview ends at. */
#define MAP_PREVIEW_FADE_MAX 15

/* Sound played when a map that the player owns is previewed. */
#define SOUND_MAP_PREVIEW 0x76

/* Sprites of the War Room record rank: positions, first tile, tiles per graphic, palette. */
#define RECORD_RANK_SPRITE_X  0x38
#define RECORD_RANK_TOP_Y     0x79
#define RECORD_RANK_BOTTOM_Y  0x89
#define RECORD_RANK_TILE_BASE 0xB8
#define RECORD_RANK_TILE_STEP 8
#define RECORD_RANK_ATTRIBUTE 0xC000

/* Bottom rank graphics of the two best records. */
#define RECORD_RANK_GRAPHIC_BEST_BUT_ONE 0x11
#define RECORD_RANK_GRAPHIC_BEST         0x12

/*
 * Copies eight basic tiles to background video memory and eight to sprite memory, then starts the
 * scroll of the menu background.
 */
void InitMenuTilesAndScroll(void)
{
    CopyMemory(&gPanelTiles, BACKGROUND_TILE_BLOCK_2, BASIC_TILES_BYTES);
    CopyMemory(&gMenuSpriteTiles, OBJECT_TILE_VRAM, BASIC_TILES_BYTES);
    AddFrameCallback((u8 *)&ScrollMenuBackground + 1);
}

/*
 * Resets the map category to its first value and clears the remembered selection and scroll
 * position of every map list.
 */
void ResetSavedMapSelections(void)
{
    u8 i;

    gMapCategory = FIRST_MAP_CATEGORY;
    i = 0;
    do
    {
        gSavedMapSelectionByCategory[i] = 0;
        gSavedMapScrollByCategory[i] = 0;
        i += 1;
    } while ((u32)i <= LAST_MAP_CATEGORY);
    gSavedMapSelection = 0;
    gSavedMapScroll = 0;
}

/*
 * Returns to the first map category of Versus and clears its remembered selection and scroll
 * position.
 */
void ResetFirstMapCategorySelection(void)
{
    gMapCategory = FIRST_MAP_CATEGORY;
    gSavedMapSelectionByCategory[FIRST_MAP_CATEGORY] = 0;
    gSavedMapScrollByCategory[FIRST_MAP_CATEGORY] = 0;
}

/*
 * Sets the positions of the elements of the map selection screen and the number of visible rows,
 * depending on whether the game mode is War Room.
 */
void SetMapSelectLayout(void)
{
    if (gGameState.gameMode == GAME_MODE_WAR_ROOM)
    {
        struct MapSelectWork *work = gMapSelectWork;

        work->visibleRowCount = 4;
        work->firstRowY = 0x29;
        work->previewAreaScrollX = 0xFF57;
        work->previewAreaScrollY = 0xFFAF;
        work->previewWidthLimit = 0x46;
        work->previewHeightLimit = 0x50;
        work->listSpriteX = 0x57;
        work->listSpriteY = 0x30;
        work->scrollBarHeight = 0x2C;
        work->listTileY = 5;
    }
    else
    {
        struct MapSelectWork *work = gMapSelectWork;

        work->visibleRowCount = 6;
        work->firstRowY = 0x41;
        work->previewAreaScrollX = 0xFF5C;
        work->previewAreaScrollY = 0xFFA4;
        work->previewWidthLimit = 0x4B;
        work->previewHeightLimit = 0x43;
        work->listSpriteX = 0x4F;
        work->listSpriteY = 0x48;
        work->scrollBarHeight = 0x4B;
        work->listTileY = 8;
    }
}

/*
 * Writes the name of one map of the list, or a row of question marks if its progress bit is not
 * set. firstEntry is the first visible entry, textPalette the text palette and row the row to draw.
 */
void DrawMapListEntry(u16 firstEntry, u16 textPalette, u8 row)
{
    u8 isOwned;

    if (gMapList.mapNumbers[gMapSelectWork->selectedEntry] <= LAST_BUILT_IN_MAP)
    {
        isOwned = IsMapOwned(gMapList.mapNumbers[firstEntry] + row);
        if (isOwned == 0)
        {
            DrawTextImmediately(0, row * MAP_NAME_ROW_HEIGHT, gMapSelectWork->nameTilemap, gHiddenMapNameText,
                                (u16)(textPalette << PALETTE_SHIFT), isOwned);
            return;
        }
    }
    DrawTextImmediately(0, row * MAP_NAME_ROW_HEIGHT, gMapSelectWork->nameTilemap,
                        GetMapName(gMapList.mapNumbers[firstEntry + row]),
                        (u16)(textPalette << PALETTE_SHIFT), 0);
}

/*
 * Clears the category text area and writes the name of the current map category with the given
 * text palette.
 */
void DrawMapCategoryName(u16 textPalette)
{
    u16 *categoryTilemap;

    FillTilemapRect(gMapSelectWork->categoryNameTilemap, 0, 0, 8, 2, BLANK_TILE);
    categoryTilemap = gMapSelectWork->categoryNameTilemap;
    DrawTextImmediately(0, 0, categoryTilemap, gMapCategoryNames[gMapCategory],
                        (u16)(textPalette << PALETTE_SHIFT), 0);
}

/*
 * Redraws the visible map names of the map selection screen, animating one-row scrolling and the
 * sideways slide when the map category changes. Takes the number of visible rows, the first visible
 * entry and the text palette.
 */
void UpdateMapListText(u16 visibleRows, u16 firstEntry, u16 textPalette)
{
    u8 i;
    u8 j;
    u8 k;
    u8 columnOffset;
    u8 startColumn;
    u8 endColumn;
    s32 redraw = 0;
    s32 drawExtraRow = 0;
    u16 sourceRowTop;
    u16 sourceRowBottom;
    u16 destRowTop;
    u16 destRowBottom;

    if (gMapSelectWork->textAnimationStep < 0)
        gMapSelectWork->textAnimationStep++;
    if (gMapSelectWork->textAnimationStep == 0)
        return;
    if (visibleRows > gMapList.lastIndex + 1)
        visibleRows = gMapList.lastIndex + 1;
    if (gMapSelectWork->textAnimationStep < TEXT_ANIMATION_CATEGORY_START)
    {
        switch (gMapSelectWork->textAnimationStep)
        {
        case TEXT_ANIMATION_REDRAW:
            gMapSelectWork->textAnimationStep = -2;
            break;
        case TEXT_ANIMATION_SCROLL:
            if (!(gMapSelectWork->moveDirection & 1))
                firstEntry--;
            drawExtraRow = 1;
            gMapSelectWork->textAnimationStep--;
            break;
        }
        FillTilemapRect(gMapSelectWork->nameTilemap, 0, 0, 11, 15, BLANK_TILE);
        for (i = 0; i < visibleRows + drawExtraRow; i++)
            DrawMapListEntry(firstEntry, textPalette, i);
        for (i = 0; i < visibleRows; i++)
        {
            sourceRowTop = (i * MAP_NAME_ROW_HEIGHT + drawExtraRow) * 32;
            destRowTop = (gMapSelectWork->listTileY + i * MAP_NAME_ROW_HEIGHT) * 32 + 1;
            sourceRowBottom = sourceRowTop + 0x20;
            destRowBottom = destRowTop + 0x20;
            for (k = 0; k < 11; k++)
            {
                gBg0TilemapBuffer[destRowTop + k] = gMapSelectWork->nameTilemap[sourceRowTop + k];
                gBg0TilemapBuffer[destRowBottom + k] = gMapSelectWork->nameTilemap[sourceRowBottom + k];
            }
        }
        if (gGameState.gameMode == GAME_MODE_VERSUS)
        {
            DrawMapCategoryName(textPalette);
            for (k = 0; k < 8; k++)
            {
                gBg0TilemapBuffer[k + 0x81] = gMapSelectWork->categoryNameTilemap[k];
                gBg0TilemapBuffer[k + 0xA1] = gMapSelectWork->categoryNameTilemap[k + 0x20];
            }
        }
        QueueCopy(gBg0MapListTilemapArea, (gBg0Cnt.tilemapBlock << 11) + 0x06000102, 0x3D0);
    }
    else
    {
        startColumn = 0;
        endColumn = 8;
        switch (gMapSelectWork->textAnimationStep)
        {
        case TEXT_ANIMATION_CATEGORY_START:
            gMapSelectWork->rowsToDraw = visibleRows;
            /* fall through */
        case 11:
        case 12:
        case 13:
        case 14:
        case 15:
        case 16:
        case 17:
            columnOffset = gMapSelectWork->textAnimationStep - 9;
            if (!(gMapSelectWork->moveDirection & 1))
                endColumn = 8 - columnOffset;
            else
                startColumn = columnOffset;
            gMapSelectWork->textAnimationStep++;
            redraw = 1;
            break;
        case TEXT_ANIMATION_CATEGORY_DRAW_ROWS:
            if (visibleRows == gMapSelectWork->rowsToDraw)
            {
                ResetStringCache(0);
                FillTilemapRect(gMapSelectWork->nameTilemap, 0, 0, 11, 14, BLANK_TILE);
                DrawMapCategoryName(textPalette);
            }
            gMapSelectWork->rowsToDraw--;
            DrawMapListEntry(firstEntry, textPalette, gMapSelectWork->rowsToDraw);
            if (gMapSelectWork->rowsToDraw == 0)
                gMapSelectWork->textAnimationStep++;
            break;
        case 19:
        case 20:
        case 21:
        case 22:
        case 23:
        case 24:
        case 25:
        case 26:
            columnOffset = 26 - gMapSelectWork->textAnimationStep;
            if (!(gMapSelectWork->moveDirection & 1))
                startColumn = columnOffset;
            else
                endColumn = 8 - columnOffset;
            if (gMapSelectWork->textAnimationStep < TEXT_ANIMATION_CATEGORY_SHIFT_OUT_LAST)
                gMapSelectWork->textAnimationStep++;
            else
                gMapSelectWork->textAnimationStep = TEXT_ANIMATION_REDRAW;
            redraw = 1;
            break;
        }
        if (redraw == 1)
        {
            FillTilemapRect(gBg0TilemapBuffer, 1, 4, 8, 16, BLANK_TILE);
            if (startColumn != 0)
                columnOffset = 0;
            for (i = 0; i < visibleRows; i++)
            {
                j = columnOffset;
                sourceRowTop = i * 64;
                destRowTop = (gMapSelectWork->listTileY + i * MAP_NAME_ROW_HEIGHT) * 32 + 1;
                sourceRowBottom = sourceRowTop + 0x20;
                destRowBottom = destRowTop + 0x20;
                for (k = startColumn; k < endColumn; j++, k++)
                {
                    gBg0TilemapBuffer[destRowTop + k] = gMapSelectWork->nameTilemap[sourceRowTop + j];
                    gBg0TilemapBuffer[destRowBottom + k] = gMapSelectWork->nameTilemap[sourceRowBottom + j];
                }
            }
            j = columnOffset;
            for (k = startColumn; k < endColumn; j++, k++)
            {
                gBg0TilemapBuffer[k + 0x81] = gMapSelectWork->categoryNameTilemap[j];
                gBg0TilemapBuffer[k + 0xA1] = gMapSelectWork->categoryNameTilemap[j + 0x20];
            }
            QueueCopy(gBg0MapListTilemapArea, (gBg0Cnt.tilemapBlock << 11) + 0x06000102, 0x3D0);
        }
    }
}

/*
 * In War Room mode, shows the best record of the map at list position entry: small CO picture,
 * rank palette and two numbers, the second being the score.
 */
void DrawWarRoomBestRecord(u16 entry)
{
    s32 paletteOffset;

    paletteOffset = 0;
    if (gGameState.gameMode == GAME_MODE_WAR_ROOM)
    {
        FillTilemapRect(gBg0TilemapBuffer, 1, 0xE, 0xA, 6, 0x174);
        if (gWarRoomRecords[gMapList.mapNumbers[entry] - FIRST_WAR_ROOM_MAP].places[0].days != 0)
        {
            gDisplayedRecordCo =
                gWarRoomRecords[gMapList.mapNumbers[entry] - FIRST_WAR_ROOM_MAP].places[0].co;
            gDisplayedRecordRank = GetRankFromScore(
                (s16)gWarRoomRecords[gMapList.mapNumbers[entry] - FIRST_WAR_ROOM_MAP].places[0].score);
            if (gDisplayedRecordRank > 4)
            {
                paletteOffset = 1;
            }
            LoadPalette((paletteOffset << 5) + &gRankEmblemPalette, 0x380, 0x20);
            QueueCopy(GetCoSmallFaceTiles(gDisplayedRecordCo), 0x06010B00, 0x80);
            QueueCopy((gCoGraphics[gDisplayedRecordCo].emblemTile << 5) + &gRecordCoEmblemTiles, 0x06010B80,
                      0x80);
            DrawNumber(6, 0x10, gBg0TilemapBuffer,
                       gWarRoomRecords[gMapList.mapNumbers[entry] - FIRST_WAR_ROOM_MAP].places[0].days,
                       0x8000, 0);
            DrawNumber(6, 0x12, gBg0TilemapBuffer,
                       gWarRoomRecords[gMapList.mapNumbers[entry] - FIRST_WAR_ROOM_MAP].places[0].score,
                       0x8000, 0);
        }
        RequestBg0TilemapUpdate();
    }
}

/*
 * In War Room mode, loads the small CO pictures of the selected map's opponents, with an all-black
 * palette if the map is still locked.
 */
void LoadMapOpponentCoFaces(void)
{
    u8 i;

    if (gGameState.gameMode == GAME_MODE_WAR_ROOM)
    {
        for (i = 0; i <= gMapInfos[SELECTED_MAP_NUMBER].playerCount - 2; i++)
        {
            u8 co;

            co = gMapInfos[SELECTED_MAP_NUMBER].cos[i + 1];
            LoadCoFaceTiles(co, (u16)(i * SMALL_CO_FACE_TILE_COUNT + OPPONENT_CO_FACE_FIRST_TILE));
            if (IsMapOwned(SELECTED_MAP_NUMBER))
            {
                LoadCoSpritePalette(co, i + OPPONENT_CO_PALETTE_BASE);
            }
            else
            {
                LoadPalette(&gBlackPalette, (i + OPPONENT_CO_FACE_PALETTE_BASE) << 5, PALETTE_BYTES);
            }
        }
    }
}

/*
 * Draws the opponents' CO pictures of the selected map as they slide in from the right, with an
 * extra sprite over each when the map is locked.
 */
void DrawMapOpponentCoFaces(void)
{
    u16 slideOffset;
    u16 i;
    u8 count;

    gMapSelectWork->opponentsSlide += OPPONENT_SLIDE_STEP;
    if ((s16)gMapSelectWork->opponentsSlide > OPPONENT_SLIDE_MAX)
        gMapSelectWork->opponentsSlide = OPPONENT_SLIDE_MAX;

    if ((s16)gMapSelectWork->opponentsSlide <= OPPONENT_SLIDE_THRESHOLD)
        slideOffset = 0;
    else
        slideOffset = gMapSelectWork->opponentsSlide - OPPONENT_SLIDE_OFFSET;

    count = gMapInfos[SELECTED_MAP_NUMBER].playerCount;

    i = 0;
    while (i < count - 1)
    {
        if (IsMapOwned(SELECTED_MAP_NUMBER) == 0)
        {
            DrawSprite((s16)(0xf7 - (i + 1) * slideOffset), 0x80, &gSprite16x32, 8);
        }
        DrawSprite((s16)((0xf0 - (i + 1) * slideOffset) | 0x1000), 0x80, &gSprite32x32,
                   (u16)(((i << 4) + OPPONENT_CO_FACE_FIRST_TILE) | ((i + OPPONENT_CO_PALETTE_BASE) << 12)));
        i++;
    }

    DrawSprite((s16)(0xc9 - (count - 1) * slideOffset), 0x488, &gOpponentCoPanelSprite, 0x8000);
}

/*
 * Sets the background 1 scroll so that the map preview is centered on its area, according to the
 * width and height of the loaded map.
 */
void CenterMapPreview(void)
{
    struct DesignMap *preview;
    u16 coord;
    u16 limit;
    s32 offset;
    s32 doubled;
    u8 extra;

    extra = 0;
    preview = &gPreviewMap->contents.designMap;
    coord = preview->width;
    offset = (coord & 1) ? 0xFFFE : 0;
    doubled = coord * 2;
    limit = gMapSelectWork->previewWidthLimit;
    if (doubled > (s32)limit)
        extra = doubled - limit;
    gBg1ScrollX = offset + (gMapSelectWork->previewAreaScrollX + extra) + doubled;

    extra = 0;
    coord = preview->height;
    offset = (coord & 1) ? 0xFFFE : 0;
    doubled = coord * 2;
    limit = gMapSelectWork->previewHeightLimit;
    if (doubled > (s32)limit)
        extra = doubled - limit;
    gBg1ScrollY = offset + (gMapSelectWork->previewAreaScrollY + extra) + doubled;
}

/*
 * First step of the map preview sequence: sets the flag that stops list input while the preview is
 * being built.
 */
void LockMapListInput(void)
{
    gMapSelectWork->inputLocked = 1;
}

/* Step of the map preview sequence: loads the selected map and marks it as loaded. */
void LoadSelectedMapForPreview(void)
{
    LoadPreviewMap(gMapList.mapNumbers[gMapSelectWork->selectedEntry]);
    gMapSelectWork->mapLoaded = 1;
}

/*
 * Step of the map preview sequence: calls a routine in internal RAM that draws the loaded map into
 * the preview tiles of background 1.
 */
void DrawMapPreviewTiles(void)
{
    DrawMapPreviewPass1(((u32)gBg1Cnt.tilesetBlock << 14) + MAP_PREVIEW_TILES_VRAM);
}

/*
 * Step of the map preview sequence: second pass of the drawing of the preview tiles, then allows
 * the property counts to be shown.
 */
void FinishMapPreviewTiles(void)
{
    DrawMapPreviewPass2(((u32)gBg1Cnt.tilesetBlock << 14) + MAP_PREVIEW_TILES_VRAM);
    gMapSelectWork->hidesPropertyCounts = 0;
}

/*
 * Step of the map preview sequence: clears background 1 and fills its tilemap with the preview
 * tiles, starting at tile 0x175 with palette 5.
 */
void DrawMapPreviewTilemap(void)
{
    ClearBg1TilemapBuffer();
    FillMapPreviewTilemap(gBg1TilemapBuffer, MAP_PREVIEW_TILE_ATTRIBUTE);
    RequestBg1TilemapUpdate();
}

/*
 * Last step of the map preview sequence: centers the preview unless told not to, frees the loaded
 * map and allows list input again.
 */
void FinishMapPreview(void)
{
    if (gMapSelectWork->skipsPreviewCentering == 0)
    {
        CenterMapPreview();
    }
    FreePreviewMap();
    gMapSelectWork->mapLoaded = 0;
    gMapSelectWork->inputLocked = 0;
}

/*
 * Stops the map preview sequence, freeing the loaded map and unlocking list input if it was under
 * way.
 */
void CancelMapPreview(void)
{
    if (gMapSelectWork->mapLoaded != 0)
    {
        FreePreviewMap();
        gMapSelectWork->mapLoaded = 0;
        gMapSelectWork->inputLocked = 0;
    }
    EndTaskByScript(&gMapPreviewScript);
}

/*
 * Shows the preview of the selected map: a fixed picture for designed maps (above 0xA3), the drawn
 * map if it is available, or nothing if it is locked; a non-zero argument skips the positioning.
 */
void StartMapPreview(u8 skipPositioning)
{
    u8 *base;
    s32 idx;
    u8 *mapNumber;
    u16 row;
    u16 column;
    u16 tile;

    gMapSelectWork->skipsPreviewCentering = skipPositioning;
    base = (u8 *)&gMapList;
    idx = gMapSelectWork->selectedEntry;
    base += 4;
    mapNumber = idx + base;
    if ((u32)*mapNumber > LAST_BUILT_IN_MAP)
    {
        LoadSpritePicture(0x88,
                          (u32)(((u32)(GetDesignMapGroup(*mapNumber) << 0x18) >> 8) + 0x680000) >> 0x10);
        LoadPalette((gSpriteGraphicsInfo[105].data.picture.palette << 5) + &gSpritePalettes, 0x320,
                    PALETTE_BYTES);
        Decompress(&gMapPreviewPlaceholderTiles, MAP_PREVIEW_TILES_VRAM);
        ClearBg1TilemapBuffer();
        tile = 0;
        row = 0;
        do
        {
            column = 0;
            do
            {
                gBg1TilemapBuffer[(row << 5) + column] = (tile + MAP_PREVIEW_TILE_INDEX) | 0x1000;
                tile++;
                column++;
            } while (column <= 9);
            row++;
        } while (row <= 7);
        RequestBg1TilemapUpdate();
        if (gMapSelectWork->skipsPreviewCentering == 0)
        {
            gBg1ScrollX = gMapSelectWork->previewAreaScrollX + 0x28;
            gBg1ScrollY = gMapSelectWork->previewAreaScrollY + 0x20;
        }
    }
    else
    {
        if ((IsMapOwned(*mapNumber) << 0x18) != 0)
        {
            CancelMapPreview();
            CreateTask(&gMapPreviewScript, 0);
            return;
        }
        ClearBg1TilemapBuffer();
        RequestBg1TilemapUpdate();
    }
}

/* Loads the first cursor colour and draws the map list cursor at screen position (x, y). */
void InitMapListCursor(u16 x, u16 y)
{
    LoadPaletteAlt(&gMapListCursorColors, CURSOR_PALETTE_ADDRESS, 2);
    DrawSprite((s16)x, (s16)y, &gMapListCursorSprite, CURSOR_ATTRIBUTE);
}

/*
 * Draws the map list cursor at (x, y) with cycling colours, updates the category button timers in
 * Versus, and draws the up and down arrows when the list can scroll.
 */
void UpdateMapListCursor(u16 x, u16 y)
{
    u16 i;
    u32 paletteCycle;
    u8 arrowTimer;
    u16 upTimer;
    u16 downTimer;
    s32 offset;
    s32 bobValue;
    u8 *bobOffsetsBase;
    u8 *bobOffset;

    paletteCycle = (u32)(((u32)gFrameCounter % 120U) << 0xE) >> 0x10;
    i = 0;
    do
    {
        LoadPaletteAlt(((((s32)(paletteCycle + i)) % 15) * 2) + (&gMapListCursorColors),
                       ((u32)((i << 0x11) + 0x02700000)) >> 0x10, 2);
        i += 1;
    } while ((u32)i <= 7U);

    DrawSprite((s16)x, (s16)y, &gMapListCursorSprite, CURSOR_ATTRIBUTE);

    if (gGameState.gameMode != GAME_MODE_WAR_ROOM)
    {
        if (gGameState.gameMode == GAME_MODE_VERSUS)
        {
            LoadPaletteAlt(((u32)((paletteCycle % 15U) << 0x10) >> 0xF) + (&gButtonPulseColors), 0x3F0U, 2);

            arrowTimer = gMapSelectWork->pressedArrow;
            if (arrowTimer != 0)
            {
                if (arrowTimer == 1)
                    gMapSelectWork->leftArrowShift = 8U;
                if (gMapSelectWork->pressedArrow == 2)
                    gMapSelectWork->rightArrowShift = 8U;
                gMapSelectWork->pressedArrow = 0U;
            }

            upTimer = gMapSelectWork->leftArrowShift;
            if (upTimer != 0)
                gMapSelectWork->leftArrowShift = (u16)(upTimer - 1);

            downTimer = gMapSelectWork->rightArrowShift;
            if (downTimer != 0)
                gMapSelectWork->rightArrowShift = (u16)(downTimer - 1);
        }
    }

    if (gGameState.gameMode == GAME_MODE_RANKING_SCREEN)
    {
        if (gMapSelectWork->firstVisibleEntry != 0)
        {
            bobValue = gScrollArrowBobOffsets[((u32)gFrameCounter / 7U) & 3];
            offset = (u16)-bobValue;
            DrawSprite((s16)((gMapSelectWork->listSpriteX - 1) | 0x2000),
                       (s16)(offset + (gMapSelectWork->listSpriteY + 0xFFF8)), &gSprite8x8,
                       CURSOR_ARROW_TILE);
        }
        offset = gMapSelectWork->firstVisibleEntry;
        if (offset < ((s32)gMapList.lastIndex + 1 - (s32)gMapSelectWork->visibleRowCount))
        {
            bobOffsetsBase = gScrollArrowBobOffsets;
            bobOffset = &bobOffsetsBase[((u32)gFrameCounter / 7U) & 3];
            DrawSprite(
                (s16)(gMapSelectWork->listSpriteX - 1),
                (s16)(gMapSelectWork->listSpriteY + gMapSelectWork->scrollBarHeight + (*bobOffset + 4)),
                &gSprite8x8, CURSOR_ARROW_TILE);
        }
    }
    else
    {
        if (gMapSelectWork->firstVisibleEntry != 0)
        {
            ((s32 (*)(s16, s16, s32))DrawBobbingArrow)((s16)(gMapSelectWork->listSpriteX + 3),
                                                       (s16)gMapSelectWork->listSpriteY, 0);
        }
        if ((s32)gMapSelectWork->firstVisibleEntry
            < ((s32)gMapList.lastIndex + 1 - (s32)gMapSelectWork->visibleRowCount))
        {
            ((s32 (*)(s16, s16, s32))DrawBobbingArrow)(
                (s16)(gMapSelectWork->listSpriteX + 3),
                (s16)(gMapSelectWork->listSpriteY + gMapSelectWork->scrollBarHeight + 4), 1);
        }
    }
}

/*
 * Loads the picture shared by several menu screens on background 3; tile is the first tile and
 * palette the colour variant.
 */
void LoadMenuBackground(u16 tile, u16 palette)
{
    u16 firstTile;

    firstTile = tile;
    ((s32 (*)(void *, s32))DecompressNow)(&gMenuBackgroundTiles, (firstTile << 5) + BACKGROUND_TILE_BLOCK_2);
    LoadPalette((palette << 6) + &gMenuBackgroundPalettes2, MENU_BACKGROUND_PALETTE_OFFSET,
                MENU_BACKGROUND_PALETTE_BYTES);
    DrawTilemapRect(&gBg3TilemapBuffer, &gMenuBackgroundTilemap2, 0, 0, firstTile | 0xE000);
}

/*
 * Loads the rank emblem tiles at sprite tile firstTile; when secondTile is not zero, loads 19 more
 * pictures of 8 tiles at secondTile as well, with their colours in the sprite palette after
 * palette.
 */
void LoadRankEmblemGraphics(u16 firstTile, u16 secondTile, u16 palette)
{
    u16 i;
    u32 targetPalette;

    targetPalette = palette;
    ((void (*)(void *, void *))DecompressNow)(&gRankEmblemTiles,
                                              (void *)(((u32)firstTile << 5) + OBJECT_TILE_VRAM));
    if (secondTile != 0)
    {
        i = 0;
        targetPalette += RANK_EMBLEM_PALETTE_OFFSET;
        do
        {
            ((void (*)(void *, void *))DecompressNow)(
                (char *)gRankScreenPictures[i], (void *)(((secondTile + (i * 8)) << 5) + OBJECT_TILE_VRAM));
            i += 1;
        } while (i <= RANK_EMBLEM_LAST_INDEX);
        LoadPalette((u16 *)&gRankScreenPicturePalette, (u16)(targetPalette << 5), PALETTE_BYTES);
    }
}

/*
 * Draws the rank emblems of count list entries starting at firstIndex (or the emblem number
 * firstIndex itself in Campaign mode); (x, y) is the position, firstTile and palette the sprite
 * tile and palette.
 */
void DrawRankEmblems(s16 x, s16 y, u16 firstIndex, u16 count, u16 firstTile, u16 palette)
{
    u16 i;
    u8 emblem;
    u8 *ranks;
    u16 spriteY;
    s16 fourI;
    u16 eightI;
    s16 sixteenI;

    for (i = 0; i < count; i++)
    {
        ranks = gFieldTrainingRanks;
        switch (gGameState.gameMode)
        {
        case GAME_MODE_WAR_ROOM:
            if (gWarRoomRecords[gMapList.mapNumbers[firstIndex + i] - FIRST_WAR_ROOM_MAP].places[0].days == 0)
                continue;
            emblem = 5
                     - GetRankFromScore(
                         (s16)gWarRoomRecords[gMapList.mapNumbers[firstIndex + i] - FIRST_WAR_ROOM_MAP]
                             .places[0]
                             .score);
            spriteY = i * 2;
            fourI = spriteY * 2;
            eightI = fourI * 2;
            sixteenI = eightI * 2;
            spriteY = sixteenI + FIRST_RANK_EMBLEM_Y;
            y = spriteY;
            break;
        case GAME_MODE_FIELD_TRAINING:
            if (ranks[firstIndex + i] > 5)
                continue;
            emblem = 5 - ranks[firstIndex + i];
            spriteY = i * 2;
            fourI = spriteY * 2;
            eightI = fourI * 2;
            sixteenI = eightI * 2;
            spriteY = sixteenI + FIRST_RANK_EMBLEM_Y;
            y = spriteY;
            break;
        case GAME_MODE_CAMPAIGN:
            emblem = firstIndex;
            break;
        }
        DrawSprite(x, y, (s32 *)&gSprite16x16,
                   (u16)(((emblem << 2) + firstTile) | (palette << PALETTE_SHIFT)));
    }
}

/*
 * Sets the selected entry and first visible entry of the map list, going back to the top if they do
 * not fit the list.
 */
void SetMapListPosition(u8 selectedEntry, u8 firstVisibleEntry)
{
    struct MapSelectWork *work;
    u8 first;
    u8 invalid;

    first = firstVisibleEntry;
    work = gMapSelectWork;
    work->selectedEntry = selectedEntry;
    work->firstVisibleEntry = first;
    invalid = 0;
    if ((s32)work->selectedEntry > (s32)gMapList.lastIndex)
    {
        invalid = 1;
    }
    if (first != 0 && (s32)(work->visibleRowCount + work->firstVisibleEntry) > (s32)(gMapList.lastIndex + 1))
    {
        invalid += 1;
    }
    if (invalid != 0)
    {
        struct MapSelectWork *other = gMapSelectWork;
        other->selectedEntry = 0;
        other->firstVisibleEntry = 0;
    }
}

/*
 * Remembers the selected entry of the map list for the next visit, separately for each map category
 * in Versus; does nothing on the ranking screen.
 */
void SaveMapListSelection(void)
{
    s8 *destination;

    if (gGameState.gameMode != GAME_MODE_RANKING_SCREEN)
    {
        if (gGameState.gameMode == GAME_MODE_VERSUS)
        {
            destination = (s8 *)gSavedMapSelectionByCategory;
            destination = gMapCategory + destination;
        }
        else
        {
            destination = &gSavedMapSelection;
        }
        *destination = (s8)gMapSelectWork->selectedEntry;
    }
}

/*
 * Remembers the first visible entry of the map list for the next visit, separately for each map
 * category in Versus; does nothing on the ranking screen.
 */
void SaveMapListScroll(void)
{
    s8 *destination;

    if (gGameState.gameMode != GAME_MODE_RANKING_SCREEN)
    {
        if (gGameState.gameMode == GAME_MODE_VERSUS)
        {
            destination = (s8 *)gSavedMapScrollByCategory;
            destination = gMapCategory + destination;
        }
        else
        {
            destination = &gSavedMapScroll;
        }
        *destination = (s8)gMapSelectWork->firstVisibleEntry;
    }
}

/*
 * Loads the shared menu background at tile 8 with colour variant 0 for the map selection screen
 * and requests its display.
 */
void LoadMapSelectBackground(void)
{
    LoadMenuBackground(8, 0);
    RequestBg3TilemapUpdate();
}

/*
 * Sets up the map selection screen: music, backgrounds, remembered category and list position,
 * graphics, palettes, panels, and the first list of names and preview.
 */
void InitMapSelectScreen(void)
{
    u16 nextTile;
    u8 row, column;

    PlayMusic(0xCE);
    SetupBackgrounds(&gMapSelectBgConfig);
    LoadDebugFont();
    StartMapPreviewPaletteAnimation(5);
    gBg1Cnt.tilemapSize = 1;
    SetMapSelectLayout();
    ResetStringCache(0);
    gMapSelectWork->selectedEntry = 0;
    gMapSelectWork->firstVisibleEntry = 0;
    gMapSelectWork->opponentsSlide = 0;
    gMapSelectWork->pressedArrow = 0;
    gMapSelectWork->textAnimationStep = 0;
    gMapSelectWork->moveDirection = 0;
    gMapSelectWork->leftArrowShift = 0;
    gMapSelectWork->rightArrowShift = 0;
    gMapSelectWork->inputLocked = 0;
    gMapSelectWork->mapLoaded = 0;
    gMapSelectWork->isListInputEnabled = 0;
    gMapSelectWork->hidesPropertyCounts = 0;
    for (row = 0; row < 16; row++)
        for (column = 0; column < 32; column++)
            gMapSelectWork->nameTilemap[row * 32 + column] = BLANK_TILE;
    if (gGameState.gameMode == GAME_MODE_VERSUS)
    {
        if (gMapCategory < FIRST_MAP_CATEGORY)
            gMapCategory = FIRST_MAP_CATEGORY;
        if (BuildMapList(gMapCategory) == 0)
        {
            for (row = 0; row < 9; row++)
            {
                if (BuildMapList(gMapCategory) == 1)
                    break;
                if (++gMapCategory > LAST_MAP_CATEGORY)
                    gMapCategory = FIRST_MAP_CATEGORY;
            }
        }
        SetMapListPosition(gSavedMapSelectionByCategory[gMapCategory],
                           gSavedMapScrollByCategory[gMapCategory]);
    }
    else
    {
        SetMapListPosition(gSavedMapSelection, gSavedMapScroll);
        gMapCategory = FIRST_MAP_CATEGORY;
    }
    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    CopyMemory(gBg1TilemapBuffer, 0x0600F800, 0x800);
    ClearBg2TilemapBuffer();
    ClearBg3TilemapBuffer();
    InitMapListCursor(0, gMapSelectWork->firstRowY
                             + ((u16)gMapSelectWork->selectedEntry - (u16)gMapSelectWork->firstVisibleEntry)
                                   * 16);
    nextTile = 0x150;
    nextTile += LoadSpritePicture(nextTile, 0x43);
    LoadSpritePicture(nextTile, 0x44);
    nextTile = 0x28;
    nextTile += LoadSpritePicture(nextTile, 0x32);
    nextTile += LoadSpritePicture(nextTile, 0x33);
    nextTile += LoadSpritePicture(nextTile, 0x46);
    nextTile += LoadSpritePicture(nextTile, 0x47);
    nextTile += LoadSpritePicture(nextTile, 0x48);
    LoadSpritePicture(nextTile, 0x49);
    nextTile = 0x50;
    nextTile += LoadSpritePicture(nextTile, 0x4C);
    LoadSpritePicture(nextTile, 0x4D);
    LoadPalette((gSpriteGraphicsInfo[50].data.picture.palette << 5) + &gSpritePalettes, 0x2A0, 0x20);
    LoadPalette((gSpriteGraphicsInfo[70].data.picture.palette << 5) + &gSpritePalettes, 0x240, 0x20);
    LoadPalette(&gCursorPalette, 0x3C0, 0x20);
    CreateTask(&gMapSelectBackgroundScript, 1);
    if (gGameState.gameMode == GAME_MODE_VERSUS)
    {
        LoadPalette((gSpriteGraphicsInfo[76].data.picture.palette << 5) + &gSpritePalettes, 0x3E0, 0x20);
    }
    else
    {
        Decompress(&gWindowTiles, 0x060130A0);
        Decompress(&gMapSelectWindowTiles, 0x060138A0);
        LoadPalette(&gNeutralWindowPalette, 0x3E0, 0x20);
    }
    LoadRankEmblemGraphics(0x10, 0xB8, 0xC);
    LoadPalette(&gSharedSpritePalette, 0x280, 0x20);
    LoadPalette(&gWindowTextPalette, 0x60, 0x20);
    CopyMemory(gMapPreviewTiles, 0x06002EA0, 0x200);
    LoadPalette(&gMapPreviewPalette, 0xA0, 0x20);
    StartMapPreview(0);
    DrawWarRoomBestRecord(gMapSelectWork->selectedEntry);
    gMapSelectWork->textAnimationStep = 1;
    UpdateMapListText(gMapSelectWork->visibleRowCount, gMapSelectWork->firstVisibleEntry, 3);
    LoadPalette(&gMapListScrollBarPalette, 0x2C0, 0x20);
    LoadPalette(&gPanelPalette, 0x80, 0x20);
    LoadPalette(&gPanelPalette, 0x300, 0x20);
    ((s32 (*)(void *, s32))DecompressNow)(&gMapListCursorTiles, 0x06012A20);
    ((s32 (*)(void *, s32))DecompressNow)(&gMapListScrollBarTiles, 0x06012CA0);
    DrawTilemapRect(gBg2TilemapBuffer, &gMapSelectTitleTilemap, 0, 1, 0x4000);
    if (gGameState.gameMode == GAME_MODE_WAR_ROOM)
    {
        DrawTilemapRect(gBg2TilemapBuffer, &gWarRoomMapListPanelTilemap, 0, 4, 0x4000);
        CopyMemory(gMissionMarkerTiles, 0x06010100, 0x100);
        LoadPalette(((u8 *)&gSharedSpritePalette) - 0x40, 0x200, 0x20);
    }
    else
    {
        DrawTilemapRect(gBg2TilemapBuffer, &gMapListPanelTopTilemap, 0, 4, 0x4000);
        DrawTilemapRect(gBg2TilemapBuffer, &gMapListPanelBodyTilemap, 0, 7, 0x4000);
    }
    DrawTilemapRect(gBg2TilemapBuffer, &gRankingRowTilemap, 0x11, 1, 0x4000);
    LoadScreenTitle(1, 0x60, 7, 0);
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
    LoadMapOpponentCoFaces();
}

/*
 * Restarts the short delayed sequence that shows the map preview once the list cursor has stopped
 * moving.
 */
void ScheduleMapPreview(void)
{
    EndTaskByScript(&gDelayedMapPreviewScript);
    CreateTask(&gDelayedMapPreviewScript, 0);
}

/*
 * Turns on transparency of background 2 over backgrounds 1 and 3 and the sprites, with weights 15
 * and 6, for the map selection screen.
 */
void SetupMapSelectBlending(void)
{
    s32 scratch;
    u32 secondByte;
    s32 bg3Bit;

    ResetBlendRegisters();
    scratch = (((u8 *)&gBlendCnt)[0] & 0x3F) | 0x40;
    ((u8 *)&gBlendCnt)[0] = scratch | 4;
    secondByte = ((u8 *)&gBlendCnt)[1];
    bg3Bit = 8;
    scratch = 2 | secondByte;
    ((u8 *)&gBlendCnt)[1] = (scratch | bg3Bit) | 0x10;
    gBlendWeightA = 0xF;
    gBlendWeightB = 6;
    gMapSelectWork->previewSlideStep = 0xF;
}

/*
 * Stores the direction of the last list move (1 up, 2 down, 3 previous category, 4 next category),
 * clearing the map preview if a move had already been made.
 */
void SetMapListMoveDirection(u8 direction)
{
    if (gMapSelectWork->moveDirection != 0)
    {
        ClearBg1TilemapBuffer();
        RequestBg1TilemapUpdate();
    }
    gMapSelectWork->moveDirection = direction;
}

/*
 * Handles Up and Down to choose a map, and Left, Right, L and R to change category in Versus, then
 * refreshes the list, record, opponents and preview.
 */
void UpdateMapListInput(void)
{
    s32 selectionChanged = 0;
    s32 newSelectedEntry;
    s32 firstVisible;
    s32 zeroValue;
    s32 maxFirstVisible;
    u16 highestFirstVisible;
    u16 categoryAttempts;

    if (gMapSelectWork->textAnimationStep < TEXT_ANIMATION_CATEGORY_START)
    {
        if (gKeyState->repeated & MAP_LIST_KEY_DIRECTIONS)
        {
            if (gKeyState->repeated & MAP_LIST_KEY_UP)
            {
                if (gMapSelectWork->selectedEntry == (u8)gMapList.currentIndex)
                    return;
                SetMapListMoveDirection(MOVE_DIRECTION_UP);
                newSelectedEntry = (u16)gMapSelectWork->selectedEntry;
                newSelectedEntry--;
                gMapSelectWork->selectedEntry = newSelectedEntry;
                selectionChanged = 1;
                firstVisible = (u16)gMapSelectWork->firstVisibleEntry;
                zeroValue = 0;
                if (newSelectedEntry == firstVisible && gMapSelectWork->firstVisibleEntry > zeroValue)
                {
                    gMapSelectWork->firstVisibleEntry--;
                    gMapSelectWork->textAnimationStep = TEXT_ANIMATION_SCROLL;
                }
                else if (gMapSelectWork->selectedEntry == gMapSelectWork->firstVisibleEntry - 1)
                {
                    firstVisible = (u16)gMapSelectWork->firstVisibleEntry;
                    gMapSelectWork->firstVisibleEntry = firstVisible - 1;
                    gMapSelectWork->textAnimationStep = TEXT_ANIMATION_SCROLL;
                }
            }
            else
            {
                if (gMapSelectWork->selectedEntry == gMapList.lastIndex)
                    return;
                SetMapListMoveDirection(MOVE_DIRECTION_DOWN);
                gMapSelectWork->selectedEntry++;
                selectionChanged = 1;
                if (gMapList.lastIndex + 1 < gMapSelectWork->visibleRowCount)
                    highestFirstVisible = 0;
                else
                {
                    maxFirstVisible = gMapSelectWork->visibleRowCount - 1;
                    highestFirstVisible = gMapList.lastIndex - maxFirstVisible;
                }
                if (gMapSelectWork->selectedEntry - gMapSelectWork->firstVisibleEntry
                        == gMapSelectWork->visibleRowCount - 1
                    && gMapSelectWork->firstVisibleEntry < highestFirstVisible)
                {
                    gMapSelectWork->firstVisibleEntry++;
                    gMapSelectWork->textAnimationStep = TEXT_ANIMATION_SCROLL;
                }
                else
                {
                    s32 currentSelected = gMapSelectWork->selectedEntry;
                    s32 nextFirstVisible = gMapSelectWork->firstVisibleEntry + 1;

                    if (currentSelected - nextFirstVisible >= gMapSelectWork->visibleRowCount - 1)
                    {
                        gMapSelectWork->firstVisibleEntry++;
                        gMapSelectWork->textAnimationStep = TEXT_ANIMATION_SCROLL;
                    }
                }
            }
            SaveMapListSelection();
            SaveMapListScroll();
        }
        else if (gGameState.gameMode == GAME_MODE_VERSUS && (gKeyState->pressed & MAP_LIST_KEY_CATEGORY))
        {
            for (categoryAttempts = 0; categoryAttempts <= LAST_MAP_CATEGORY; categoryAttempts++)
            {
                SaveMapListScroll();
                if (gKeyState->pressed & MAP_LIST_KEY_CATEGORY_NEXT)
                {
                    gMapCategory++;
                    SetMapListMoveDirection(MOVE_DIRECTION_NEXT_CATEGORY);
                    if (gMapCategory > LAST_MAP_CATEGORY)
                        gMapCategory = FIRST_MAP_CATEGORY;
                    gMapSelectWork->pressedArrow = 2;
                }
                else
                {
                    gMapCategory--;
                    SetMapListMoveDirection(MOVE_DIRECTION_PREVIOUS_CATEGORY);
                    if (gMapCategory <= 1)
                        gMapCategory = LAST_MAP_CATEGORY;
                    gMapSelectWork->pressedArrow = 1;
                }
                gMapSelectWork->selectedEntry -= gMapSelectWork->firstVisibleEntry;
                gMapSelectWork->firstVisibleEntry = gSavedMapScrollByCategory[gMapCategory];
                gMapSelectWork->selectedEntry += gMapSelectWork->firstVisibleEntry;
                if (BuildMapList(gMapCategory) == 1)
                    break;
            }
            if (gMapSelectWork->selectedEntry > gMapList.lastIndex)
                gMapSelectWork->selectedEntry = gMapList.lastIndex;
            SaveMapListSelection();
            gMapSelectWork->textAnimationStep = TEXT_ANIMATION_CATEGORY_START;
            selectionChanged = 1;
        }
        if (selectionChanged == 1)
        {
            PlaySoundEffect(SOUND_CURSOR);
            gMapSelectWork->opponentsSlide = 0;
            EndTaskByScript(&gMapListMoveScript);
            EndTaskByScript(&gDelayedMapPreviewScript);
            CreateTask(&gMapListMoveScript, 0);
            if (gGameState.gameMode == GAME_MODE_RANKING_SCREEN)
                SetWarRoomRankingMap(gMapList.mapNumbers[gMapSelectWork->selectedEntry]);
            DrawWarRoomBestRecord(gMapSelectWork->selectedEntry);
            LoadMapOpponentCoFaces();
        }
    }
    UpdateMapListText(gMapSelectWork->visibleRowCount, gMapSelectWork->firstVisibleEntry, 3);
}

/* Returns the number of the map currently selected in the map list. */
u8 GetSelectedMapId(void)
{
    return gMapList.mapNumbers[gMapSelectWork->selectedEntry];
}

/*
 * On A or Start, stores the selected map as the map to play if it is available; on B, leaves the
 * map selection screen.
 */
void UpdateMapSelectConfirm(void)
{
    if (gMapSelectWork->textAnimationStep != 0)
        return;
    if ((gKeyState->pressed & KEY_MASK_CONFIRM) == 0)
        return;
    if (gKeyState->pressed & KEY_MASK_B)
    {
        CancelMapPreview();
        EndTaskByScript(&gMapListMoveScript);
        EndTaskByScript(&gDelayedMapPreviewScript);
        PlaySoundEffect(SOUND_CANCEL);
        gScriptCancelRequested = 1;
        ClearTaskUpdateFunction(gCurrentTask);
    }
    else
    {
        if (gMapList.mapNumbers[gMapSelectWork->selectedEntry] <= LAST_BUILT_IN_MAP
            && IsMapOwned(gMapList.mapNumbers[gMapSelectWork->selectedEntry]) == 0)
            return;
        if (gMapSelectWork->previewSlideStep != 0xF)
            return;
        CancelMapPreview();
        EndTaskByScript(&gMapListMoveScript);
        EndTaskByScript(&gDelayedMapPreviewScript);
        gGameState.mapNumber = gMapList.mapNumbers[gMapSelectWork->selectedEntry];
        PlaySoundEffect(SOUND_MAP_CONFIRM);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Draws the scroll bar of the map list, with length and position computed from the visible rows,
 * the total and the first visible entry.
 */
void DrawMapListScrollBar(void)
{
    u16 x;
    u16 y;
    u16 n;
    s16 span;
    s32 t;
    s32 c;

    x = gMapSelectWork->listSpriteX;
    y = gMapSelectWork->listSpriteY + 2;
    t = gMapSelectWork->visibleRowCount;
    c = gMapList.lastIndex + 1;
    if (t > c)
        t = c;
    y += gMapSelectWork->scrollBarHeight * 500 / c * gMapSelectWork->firstVisibleEntry / 500;
    span = gMapSelectWork->scrollBarHeight * 100 / (c * 100 / t);
    for (n = span / 16; n != 0; n--)
    {
        do /* needed to match */
        {
            DrawSprite(x, y, (s32 *)&gScrollBarSegmentSprite, 0x6165);
            y += 0x10;
        } while (0);
    }
    n = span % 16;
    if (n != 0)
        DrawSprite(x, y, gScrollBarEndSprites[n - 1], 0x6165);
    if (gGameState.gameMode == GAME_MODE_VERSUS
        && gMapSelectWork->firstVisibleEntry + gMapSelectWork->visibleRowCount == gMapList.lastIndex + 1)
        DrawSprite(gMapSelectWork->listSpriteX,
                   gMapSelectWork->listSpriteY + gMapSelectWork->scrollBarHeight + 1,
                   (s32 *)&gScrollBarPartSprites, 0x6165);
}

/*
 * Runs each frame on the map selection screen: handles list input when it is allowed, then draws
 * the cursor on the selected row.
 */
void UpdateMapSelectList(void)
{
    if (gMapSelectWork->isListInputEnabled != 0 && *(u8 *)&gMapSelectWork->inputLocked == 0)
    {
        UpdateMapListInput();
    }
    UpdateMapListCursor(0,
                        (u16)(gMapSelectWork->firstRowY
                              + ((u16)gMapSelectWork->selectedEntry - (u16)gMapSelectWork->firstVisibleEntry)
                                    * MAP_LIST_ROW_HEIGHT));
}

/*
 * Draws the sprites of the map selection screen each frame: War Room record and rank, Versus
 * heading, the four property counts of the map, the screen title, and a blinking marker on the
 * preview of design maps.
 */
void DrawMapSelectSprites(void)
{
    u8 mapId;
    u32 x;
    u8 *blinkColorEntry;
    u32 scrollY;

    mapId = gMapList.mapNumbers[gMapSelectWork->selectedEntry];
    if (gGameState.gameMode == GAME_MODE_WAR_ROOM)
    {
        if (gWarRoomRecords[mapId - FIRST_WAR_ROOM_MAP].places[0].days != 0)
        {
            DrawSprite(8, 0x70, (s32 *)&gSprite16x16, 0xD05C);
            DrawSprite(0x1A, 0x74, (s32 *)&gSprite32x8, 0xE058);
            DrawRecordRank();
        }
        DrawSprite(2, 0x80, (s32 *)&gSprite32x16, 0x5028);
        DrawSprite(2, 0x90, (s32 *)&gSprite32x16, 0x5030);
        DrawSprite(0, 0x68, (s32 *)&gWarRoomPanelSprite, 0xF585);
        DrawRankEmblems(0x47, 0, gMapSelectWork->firstVisibleEntry, gMapSelectWork->visibleRowCount, 0x10, 4);
        DrawMapOpponentCoFaces();
    }
    if (gGameState.gameMode == GAME_MODE_VERSUS)
    {
        DrawSprite((2 - gMapSelectWork->leftArrowShift) & 0x1FF, 0x30, (s32 *)&gSprite16x16, 0xF050);
        DrawSprite((s16)(gMapSelectWork->rightArrowShift + 0x3E), 0x30, (s32 *)&gSprite16x16, 0xF054);
    }
    if ((u32)mapId <= LAST_BUILT_IN_MAP && IsMapOwned(mapId) != 0)
    {
        if (gMapSelectWork->hidesPropertyCounts == 0)
        {
            DrawNumberSecondFont(0x98, 0x10, gMapList.propertyCounts[0]);
            DrawNumberSecondFont(0xB0, 0x10, gMapList.propertyCounts[1]);
            DrawNumberSecondFont(0xC8, 0x10, gMapList.propertyCounts[2]);
            DrawNumberSecondFont(0xE0, 0x10, gMapList.propertyCounts[3]);
        }
    }
    else
    {
        gMapSelectWork->hidesPropertyCounts = 1;
    }
    DrawSprite(0x90, 0, (s32 *)&gMapPropertyCountsSprite, 0x2038);
    DrawScreenTitle(0x60, 7);
    if (gGameState.linkPlay != 0 && (u32)mapId > LAST_BUILT_IN_MAP && gMapSelectWork->textAnimationStep == 0
        && gBlendWeightA > 6)
    {
        x = ((u32)GetDesignMapGroup(mapId) << 24) >> 19;
        x -= 0x20;
        blinkColorEntry = &gMarkerBlinkColors[(((u32)gFrameCounter >> 2) % 15U) * 2];
        x += (u32)blinkColorEntry;
        LoadPaletteAlt((void *)x, 0x33E, 2);
        scrollY = *(volatile u16 *)&gBg1ScrollY;
        if (scrollY <= 0xFU || *(volatile u16 *)&gBg1ScrollY > 0xFF40U)
        {
            DrawSprite((0x218 - *(volatile u16 *)&gBg1ScrollX) & 0x1FF,
                       (0xE8 - *(volatile u16 *)&gBg1ScrollY) & 0xFF, (s32 *)&gSprite32x32, 0x9888);
        }
    }
}

/*
 * Draws the map list scroll bar and, at the position held in the work data, a sprite chosen by
 * game mode that is very likely the selection cursor.
 */
void DrawMapListCursor(void)
{
    DrawMapListScrollBar();
    switch (gGameState.gameMode)
    {
    case GAME_MODE_VERSUS:
        DrawSprite((s16)gMapSelectWork->listSpriteX, (s16)gMapSelectWork->listSpriteY,
                   gMapListCursorSprites[0], SCROLL_BAR_ATTRIBUTE);
        break;
    case GAME_MODE_WAR_ROOM:
        DrawSprite((s16)gMapSelectWork->listSpriteX, (s16)gMapSelectWork->listSpriteY,
                   gMapListCursorSprites[1], SCROLL_BAR_ATTRIBUTE);
        break;
    case GAME_MODE_RANKING_SCREEN:
        DrawSprite((s16)gMapSelectWork->listSpriteX, (s16)gMapSelectWork->listSpriteY,
                   gMapListCursorSprites[2], SCROLL_BAR_ATTRIBUTE);
        break;
    }
}

/*
 * Task step that waits until the map list has stopped moving, then starts the preview of the
 * selected map.
 */
void StartMapPreviewWhenListStops(void)
{
    if (gMapSelectWork->textAnimationStep == 0)
    {
        StartMapPreview(1);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Task step that waits until the list allows the preview, plays a sound if the selected map is
 * owned, then places and centers its preview.
 */
void PlaceLoadedMapPreview(void)
{
    u8 mapNumber;

    mapNumber = gMapList.mapNumbers[gMapSelectWork->selectedEntry];
    if ((u8)gMapSelectWork->inputLocked == 0)
    {
        if (IsMapOwned(mapNumber))
            PlaySoundEffect(SOUND_MAP_PREVIEW);
        CenterMapPreview();
        if ((u32)mapNumber > LAST_BUILT_IN_MAP && gMapSelectWork->skipsPreviewCentering != 0)
        {
            gBg1ScrollX = gMapSelectWork->previewAreaScrollX + DESIGNED_MAP_PREVIEW_OFFSET_X;
            gBg1ScrollY = gMapSelectWork->previewAreaScrollY + DESIGNED_MAP_PREVIEW_OFFSET_Y;
        }
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Prepares a slide of the map preview: sets the slide offset to its maximum and saves the present
 * background 1 scroll as the reference position.
 */
void InitMapPreviewSlide(void)
{
    struct MapSelectWork *work = gMapSelectWork;

    work->previewSlideOffset = MAP_PREVIEW_SLIDE_DISTANCE;
    work->previewScrollY = gBg1ScrollY;
    work->previewScrollX = gBg1ScrollX;
}

/*
 * Task step that slides the map preview into place from one of four directions, halving the
 * remaining offset each frame until the step counter reaches MAP_PREVIEW_SLIDE_LAST_STEP.
 */
void SlideMapPreviewIn(void)
{
    u8 step;
    s32 half;
    struct MapSelectWork *work;

    step = gMapSelectWork->previewSlideStep;
    if ((u32)step < MAP_PREVIEW_SLIDE_LAST_STEP)
        gMapSelectWork->previewSlideStep = step + 1;

    work = gMapSelectWork;
    half = (s16)work->previewSlideOffset / 2;
    work->previewSlideOffset = (s16)half;

    switch (work->moveDirection)
    {
    case MOVE_DIRECTION_UP:
        gBg1ScrollY = work->previewScrollY + half;
        break;
    case MOVE_DIRECTION_DOWN:
        gBg1ScrollY = work->previewScrollY - half;
        break;
    case MOVE_DIRECTION_PREVIOUS_CATEGORY:
        gBg1ScrollX = work->previewScrollX + half;
        break;
    case MOVE_DIRECTION_NEXT_CATEGORY:
        gBg1ScrollX = work->previewScrollX - half;
        break;
    }

    if (gMapSelectWork->previewSlideStep == MAP_PREVIEW_SLIDE_LAST_STEP)
    {
        gMapSelectWork->moveDirection = 0;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Task step that slides the old map preview off the screen in one of four directions, then resets
 * the background 1 scroll and clears its tilemap.
 */
void SlideMapPreviewOut(void)
{
    u8 step;
    s32 offset;
    u16 *slideOffset;

    step = gMapSelectWork->previewSlideStep;
    if (step != 0)
        gMapSelectWork->previewSlideStep = step - 1;

    slideOffset = &gMapSelectWork->previewSlideOffset;
    offset = *slideOffset;
    if (*(s16 *)slideOffset > 0)
        *slideOffset = offset - MAP_PREVIEW_OUT_STEP;
    else
        *slideOffset = 0;

    switch (gMapSelectWork->moveDirection)
    {
    case MOVE_DIRECTION_UP:
        gBg1ScrollY = gMapSelectWork->previewScrollY
                      + (gMapSelectWork->previewSlideOffset - MAP_PREVIEW_SLIDE_DISTANCE);
        gBg1Cnt.tilemapSize = 2;
        break;
    case MOVE_DIRECTION_DOWN:
        gBg1ScrollY = gMapSelectWork->previewScrollY
                      - (gMapSelectWork->previewSlideOffset - MAP_PREVIEW_SLIDE_DISTANCE);
        gBg1Cnt.tilemapSize = 2;
        break;
    case MOVE_DIRECTION_PREVIOUS_CATEGORY:
        gBg1ScrollX = gMapSelectWork->previewScrollX
                      + (gMapSelectWork->previewSlideOffset - MAP_PREVIEW_SLIDE_DISTANCE);
        gBg1Cnt.tilemapSize = 1;
        break;
    case MOVE_DIRECTION_NEXT_CATEGORY:
        gBg1ScrollX = gMapSelectWork->previewScrollX
                      - (gMapSelectWork->previewSlideOffset - MAP_PREVIEW_SLIDE_DISTANCE);
        gBg1Cnt.tilemapSize = 1;
        break;
    }

    if (gMapSelectWork->previewSlideStep == 0)
    {
        gBg1ScrollX = MAP_PREVIEW_SCROLL_RESET;
        gBg1ScrollY = MAP_PREVIEW_SCROLL_RESET;
        ClearBg1TilemapBuffer();
        RequestBg1TilemapUpdate();
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Task step that raises the upper layer blend weight by one per frame up to
 * MAP_PREVIEW_FADE_MAX while lowering the lower one; it fades the map preview in.
 */
void FadeInMapPreview(void)
{
    if ((u32)(gBlendWeightA) < MAP_PREVIEW_FADE_MAX)
        *(vu16 *)&gBlendWeightA += 1;
    gBlendWeightB = MAP_PREVIEW_FADE_MAX - *(vu16 *)&gBlendWeightA;
    if (*(vu16 *)&gBlendWeightA == MAP_PREVIEW_FADE_MAX)
        ClearTaskUpdateFunction(gCurrentTask);
}

/* Starts the main map selection screen task with priority 1. */
void StartMapSelectScreen(void)
{
    CreateTask(&gMapSelectScreenTaskScript, MAP_SELECT_TASK_PRIORITY);
}

/* Stops the main map selection screen task. */
void StopMapSelectScreen(void)
{
    EndTaskByScript(&gMapSelectScreenTaskScript);
}

/* Starts the task that draws the sprites of the map selection screen each frame. */
void StartMapSelectSpritesTask(void)
{
    CreateTask(&gMapSelectSpritesScript, MAP_SELECT_SPRITES_TASK_PRIORITY);
}

/* Starts the task that draws the map list scroll bar and the list cursor each frame. */
void StartMapListCursorTask(void)
{
    CreateTask(&gMapListCursorScript, MAP_LIST_CURSOR_TASK_PRIORITY);
}

/*
 * Stops the sprite, list cursor, list movement and delayed preview tasks of the map selection
 * screen.
 */
void StopMapSelectTasks(void)
{
    EndTaskByScript(&gMapSelectSpritesScript);
    EndTaskByScript(&gMapListCursorScript);
    EndTaskByScript(&gMapListMoveScript);
    EndTaskByScript(&gDelayedMapPreviewScript);
}

/*
 * Advances the animation of the displayed War Room rank. frame is the current animation frame, and
 * a pause of 30 frames starts each time the frame returns to 0.
 */
void AdvanceRankAnimation(u16 frame)
{
    u8 *counter;
    s32 nextRankValue;
    u16 currentFrame;
    u8 pause;

    currentFrame = frame;
    pause = gMapSelectWork->recordRankPause;
    if (pause != 0)
    {
        gMapSelectWork->recordRankPause = pause - 1;
        return;
    }
    if (gMapSelectWork->recordRankFrame != currentFrame
        && (gMapSelectWork->recordRankFrame = (u8)currentFrame, (u8)currentFrame == 0))
    {
        counter = &gMapSelectWork->recordRankPause;
        nextRankValue = RANK_ANIMATION_PAUSE_FRAMES;
    }
    else
    {
        counter = &gMapSelectWork->recordRankCounter;
        nextRankValue = gMapSelectWork->recordRankCounter + 1;
    }
    *counter = nextRankValue;
}

/*
 * Draws the rank of the displayed War Room record as two sprites, one above the other: the top
 * one is the rank emblem, the bottom one the rank number, animated for the three best ranks.
 */
void DrawRecordRank(void)
{
    s32 topRank;
    s32 bottomRank;
    u8 frame;

    switch (gDisplayedRecordRank)
    {
    case 4:
    case 5:
        topRank = 0;
        frame = (u8)((u8)(gMapSelectWork->recordRankCounter % 50U) / 10U);
        AdvanceRankAnimation(frame);
        bottomRank = frame + 5;
        break;
    case 3:
        topRank = 1;
        frame = (u8)((u8)(gMapSelectWork->recordRankCounter % 40U) / 10U);
        AdvanceRankAnimation(frame);
        bottomRank = frame + 0xA;
        break;
    case 2:
        topRank = 2;
        frame = (u8)((u8)(gMapSelectWork->recordRankCounter % 30U) / 10U);
        AdvanceRankAnimation(frame);
        bottomRank = frame + 0xE;
        break;
    case 1:
        topRank = 3;
        bottomRank = RECORD_RANK_GRAPHIC_BEST_BUT_ONE;
        break;
    case 0:
        topRank = 4;
        bottomRank = RECORD_RANK_GRAPHIC_BEST;
        break;
    }

    DrawSprite(RECORD_RANK_SPRITE_X, RECORD_RANK_TOP_Y, &gSprite32x16,
               (topRank * RECORD_RANK_TILE_STEP + RECORD_RANK_TILE_BASE) | RECORD_RANK_ATTRIBUTE);
    DrawSprite(RECORD_RANK_SPRITE_X, RECORD_RANK_BOTTOM_Y, &gSprite32x16,
               (bottomRank * RECORD_RANK_TILE_STEP + RECORD_RANK_TILE_BASE) | RECORD_RANK_ATTRIBUTE);
}

/* Allows the player to use the map list; called once the screen is ready. */
void EnableMapListInput(void)
{
    gMapSelectWork->isListInputEnabled = gMapSelectWork->isListInputEnabled + 1;
}

/* Starts the main task script of the map selection screen. */
void StartMapSelect(void)
{
    CreateTask(gMapSelectScript, 0);
}
