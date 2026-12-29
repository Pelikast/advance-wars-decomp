/*
 * Terrain information window: contents of its two pages (movement costs and description), the
 * window loader, and the input that turns the page or closes it.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "unit.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"
#include "sound.h"

#define TERRAIN_INFO_PAGE_MOVE_COSTS  0
#define TERRAIN_INFO_PAGE_DESCRIPTION 1

#define DISPLAYED_MOVE_TYPE_COUNT   7
#define REPAIR_SAMPLE_COUNT         3
#define MOVEMENT_COST_TERRAIN_COUNT 20

#define MOVE_COST_IMPASSABLE 0xFF
#define TILEMAP_BLANK        0x174

/* Movement cost table of one weather: a row per movement type, a byte per terrain type. */
struct MovementCostTable
{
    u8 cells[32][MOVEMENT_COST_TERRAIN_COUNT];
};

/* Movement costs of the active player's CO for the current weather. */
#define MOVE_COST_TABLE(player) \
    ((struct MovementCostTable *)CO_EFFECTS(player).movementCosts[gGameState.weather])

extern u8 *gHqPictureGraphics[];
extern u8 *gHqPicturePalettes[];
extern u8 *gHqPictureSprites[];
extern u8 gMoveTypeDisplayOrder[];
extern u8 gMoveTypeIconPositions[];
extern u8 gRepairSampleUnitTypes[];
extern u8 *gTerrainDefenseSprites[];
extern u8 gTerrainDescriptionHeadingSprite[];
extern u8 *gTerrainDescriptions[];
extern u8 *gTerrainIncomeDigitGraphics[];
extern u8 gTerrainIncomeIconGraphics;
extern u8 gTerrainIncomeSprite[];
extern void gTerrainInfoDrawScript(void);
extern void gTerrainInfoInputScript(void);
extern u8 gTerrainInfoOwnerArmy;
extern u8 gTerrainInfoPage;
extern u8 gTerrainInfoType;
extern u8 gTerrainInfoWindowTilemap;
extern u8 gTerrainInfoWindowX;
extern u8 gTerrainMoveCostHeadingSprite[];
extern u8 gTerrainMoveCostTextPositions[];
extern u8 gTerrainPictureFrameSprite[];
extern u8 gTerrainPictureFrameTiles;
extern u8 *gTerrainPictureSprites[];
extern u8 gTextDef[];
extern u8 gTextNoIncome[];
extern u8 gTextRepair[];
extern u8 gUnitRepairTerrains[][0x70];

#define TEXT_PALETTE                          0x8000
#define DEFENSE_PER_STAR                      10
#define MOVEMENT_ICON_FIRST_TILE              0x17D
#define REPAIR_ICON_FIRST_TILE                0x1C8
#define SPRITE_PICTURE_PALETTE_INDEX(picture) ((picture) * 8 + 4)
#define SPRITE_PALETTE_SIZE                   0x20
#define TERRAIN_PICTURE_PALETTE_SIZE          0x60
#define TERRAIN_INFO_WINDOW_LEFT              0
#define TERRAIN_INFO_WINDOW_RIGHT             0x80
#define WINDOW_TEXT_NAME_X                    0x48
#define WINDOW_TEXT_LABEL_X                   0x38
#define WINDOW_TEXT_VALUE_X                   0x58

#define TILEMAP_ENTRY_COUNT        0x400
#define CELL_SIZE                  16
#define WINDOW_CURSOR_COLUMN_LIMIT 6

/*
 * Prints the cost of entering a terrain for each movement type that can enter it, at the
 * positions of the first page of the window, with the active player's CO and the weather.
 */
void DrawTerrainMoveCosts(u8 windowX, u8 terrain)
{
    u16 i;
    u16 position;

    position = 0;
    for (i = 0; i < DISPLAYED_MOVE_TYPE_COUNT; i++)
    {
        if (MOVE_COST_TABLE(gActivePlayer)->cells[gMoveTypeDisplayOrder[i]][terrain] != MOVE_COST_IMPASSABLE)
        {
            DrawNumber((windowX + gTerrainMoveCostTextPositions[position * 2] * 8) / 8,
                       gTerrainMoveCostTextPositions[position * 2 + 1], gBg0TilemapBuffer,
                       MOVE_COST_TABLE(gActivePlayer)->cells[gMoveTypeDisplayOrder[i]][terrain], TEXT_PALETTE,
                       0);
            position++;
        }
    }
    RequestBg0TilemapUpdate();
}

/*
 * Erases the movement cost numbers of the terrain information window, whose left edge is
 * given in pixels.
 */
void ClearTerrainMoveCosts(s32 windowX)
{
    u16 *tilemap = gBg0TilemapBuffer;
    s32 x;

    x = windowX + gTerrainMoveCostTextPositions[0] * 8;
    if (x < 0)
        x += 7;
    FillTilemapRect(tilemap, (u32)(x << 13) >> 16, gTerrainMoveCostTextPositions[1], 8, 8, TILEMAP_BLANK);
    RequestBg0TilemapUpdate();
}

/*
 * Writes the name, "Def", income, repair text and movement costs of the terrain information
 * window for a terrain type.
 */
void DrawTerrainInfoText(u8 windowX, u8 terrain)
{
    u16 i;

    DrawTextImmediately((windowX + WINDOW_TEXT_NAME_X) / 8, 1, gBg0TilemapBuffer, gTerrainInfo[terrain].name,
                        TEXT_PALETTE, 0);
    DrawTextImmediately((windowX + WINDOW_TEXT_LABEL_X) / 8, 3, gBg0TilemapBuffer, gTextDef, TEXT_PALETTE, 0);
    if (GetTerrainIncome(terrain) == 0)
    {
        DrawTextImmediately((windowX + WINDOW_TEXT_VALUE_X) / 8, 5, gBg0TilemapBuffer, gTextNoIncome,
                            TEXT_PALETTE, 0);
    }
    for (i = 0; i < REPAIR_SAMPLE_COUNT; i++)
    {
        if (gUnitStats[gRepairSampleUnitTypes[i]].isServicedOnTerrain[terrain] != 0)
        {
            DrawTextImmediately((windowX + WINDOW_TEXT_LABEL_X) / 8, 7, gBg0TilemapBuffer, gTextRepair,
                                TEXT_PALETTE, 0);
            break;
        }
    }
    DrawTerrainMoveCosts(windowX, terrain);
    RequestBg0TilemapUpdate();
}

/*
 * Draws the picture, defense, income, repaired unit types, page heading and movement type
 * icons of the terrain information window for a terrain type.
 */
void DrawTerrainInfoSprites(u8 windowX, u8 terrain)
{
    s16 i;
    u16 position;

    position = 0;
    DrawSprite(windowX + 4, 8, gTerrainPictureFrameSprite, 0xE000);
    if (terrain == TERRAIN_HQ)
        DrawSprite(windowX + 4, 8, gHqPictureSprites[gTerrainInfoOwnerArmy], 0);
    else
        DrawSprite(windowX + 4, 8, gTerrainPictureSprites[terrain], 0);
    DrawSprite(windowX + 0x55, 0x1A,
               gTerrainDefenseSprites[(s8)(gTerrainInfo[terrain].defense / DEFENSE_PER_STAR)], 0x61D4);
    DrawSprite(windowX + 0x38, 0x29, gTerrainIncomeSprite, 0x620D);
    for (i = 0; i < REPAIR_SAMPLE_COUNT; i++)
    {
        if (gUnitRepairTerrains[gRepairSampleUnitTypes[i]][terrain] != 0)
        {
            DrawSprite(windowX + 0x58, 0x38, &gSprite16x16, (u16)((i * 4 + REPAIR_ICON_FIRST_TILE) | 0xF000));
        }
    }
    DrawSprite(windowX + 4, 1, &gSprite32x8, 0x61B5);
    if (gTerrainInfoPage == TERRAIN_INFO_PAGE_MOVE_COSTS)
    {
        DrawBobbingArrow(windowX + 0x38, 0x98, 5);
        DrawSprite(windowX + 8, 0x50, gTerrainMoveCostHeadingSprite, 0x61BF);
        for (i = 0; i < DISPLAYED_MOVE_TYPE_COUNT; i++)
        {
            if (MOVE_COST_TABLE(gActivePlayer)->cells[gMoveTypeDisplayOrder[i]][terrain]
                != MOVE_COST_IMPASSABLE)
            {
                DrawSprite(windowX + gMoveTypeIconPositions[position * 2],
                           gMoveTypeIconPositions[position * 2 + 1], &gSprite32x16,
                           (u16)((i * 8 + MOVEMENT_ICON_FIRST_TILE) | 0xE000));
                position++;
            }
        }
    }
    else
    {
        DrawBobbingArrow(windowX + 0x38, 0x55, 4);
        DrawSprite(windowX + 8, 0x50, gTerrainDescriptionHeadingSprite, 0x61B9);
    }
}

/*
 * Script step of the terrain information window that draws the map cursor before the
 * key-reading step takes over.
 */
void DrawTerrainInfoCursor(void)
{
    DrawMapCursor(2);
}

/*
 * Draws the map cursor and reads the keys of the terrain information window: Up shows the
 * movement costs, Down shows the description, B or R closes the window.
 */
void UpdateTerrainInfoInput(void)
{
    DrawMapCursor(2);
    if ((KEY_UP | KEY_DOWN) & gKeyState->pressed)
    {
        if (KEY_UP & gKeyState->pressed)
        {
            if (gTerrainInfoPage == 0)
                return;
            FillTilemapRect(gBg0TilemapBuffer, ((u8)gTerrainInfoWindowX >> 3) + 1, 0xB, 0xC, 8,
                            TILEMAP_BLANK);
            DrawTerrainMoveCosts(gTerrainInfoWindowX, gTerrainInfoType);
            gTerrainInfoPage = 0;
            EndTextTasks();
        }
        else
        {
            if (gTerrainInfoPage != 0)
                return;
            ClearTerrainMoveCosts(gTerrainInfoWindowX);
            gTerrainInfoPage = 1;
            EndTextTasks();
            StartInstantText(((u8)gTerrainInfoWindowX >> 3) + 1, 0xB, &gBg0TilemapBuffer,
                             gTerrainDescriptions[gTerrainInfoType - 1], TEXT_PALETTE, 0x100);
        }
        PlaySoundEffect(SOUND_CURSOR);
    }
    if ((KEY_B | KEY_R) & gKeyState->pressed)
    {
        EndTextTasks();
        StopTerrainInfoDrawTask();
        ClearTaskUpdateFunction(gCurrentTask);
        PlaySoundEffect(SOUND_CANCEL);
    }
}

/*
 * Loads everything the terrain information window needs: frame, icons, income digits, terrain or
 * HQ picture and palettes, then writes its texts and plays the opening sound.
 */
void LoadTerrainInfoWindow(void)
{
    u16 zero;
    u16 base;
    u16 sum;
    u16 fillValue;
    s32 dest;
    vu32 *dma;
    u16 amount;
    u16 belowThousand;
    u16 belowHundred;
    u8 *graphics;

    gBg0ScrollX = (zero = 0);
    gBg0ScrollY = zero;
    ResetStringCache(0);
    DrawTilemapRect(gBg2TilemapBuffer, &gTerrainInfoWindowTilemap, gTerrainInfoWindowX >> 3, 0, 0x8330);
    RequestBg2TilemapUpdate();

    base = 0x17D;
    sum = LoadSpritePicture(base, 0x29) + base;
    sum += LoadSpritePicture(sum, 0x2A);
    sum += LoadSpritePicture(sum, 0x2B);
    sum += LoadSpritePicture(sum, 0x2C);
    sum += LoadSpritePicture(sum, 0x2D);
    sum += LoadSpritePicture(sum, 0x2E);
    sum += LoadSpritePicture(sum, 0x2F);
    sum += LoadSpritePicture(sum, 0x3F);
    sum += LoadSpritePicture(sum, 0x41);
    LoadSpritePicture(sum, 0x3D);
    base += 0x4B;
    sum = LoadSpritePicture(base, 0x59) + base;
    sum += LoadSpritePicture(sum, 0x5A);
    LoadSpritePicture(sum, 0x5B);
    base += 0xC;
    sum = LoadSpritePicture(base, 0x5C) + base;
    LoadSpritePicture(sum, 0x5D);

    Decompress(&gTerrainIncomeIconGraphics, 0x060141A0);
    fillValue = zero;
    dma = (vu32 *)0x040000D4;
    dma[0] = (u32)&fillValue;
    dest = 0x06014240;
    dma[1] = dest;
    dma[2] = 0x81000080;
    dma[2];

    amount = GetTerrainIncome(gTerrainInfoType);
    if (amount != 0)
    {
        base = amount / 1000U;
        belowThousand = amount % 1000U;
        belowHundred = belowThousand % 100U;
        amount = base;
        if (amount != 0)
        {
            Decompress(gTerrainIncomeDigitGraphics[amount], dest);
        }
        amount = belowThousand / 100U;
        if (amount != 0 || base != 0)
        {
            Decompress(gTerrainIncomeDigitGraphics[amount], 0x06014280);
            base += amount;
        }
        amount = belowHundred / 10U;
        if (amount != 0 || base != 0)
        {
            Decompress(gTerrainIncomeDigitGraphics[amount], 0x060142C0);
        }
        Decompress(gTerrainIncomeDigitGraphics[belowHundred % 10U], 0x06014300);
    }

    graphics = (u8 *)gSpriteGraphicsInfo;
    LoadPalette((graphics[SPRITE_PICTURE_PALETTE_INDEX(0x5C)] << 5) + &gSpritePalettes, 0x2C0,
                SPRITE_PALETTE_SIZE);
    LoadPalette((graphics[SPRITE_PICTURE_PALETTE_INDEX(0x29)] << 5) + &gSpritePalettes, 0x3C0,
                SPRITE_PALETTE_SIZE);
    LoadPalette((graphics[SPRITE_PICTURE_PALETTE_INDEX(0x59)] << 5) + &gSpritePalettes, 0x3E0,
                SPRITE_PALETTE_SIZE);

    if (gTerrainInfoType == TERRAIN_HQ)
    {
        LoadPalette(gHqPicturePalettes[gTerrainInfoOwnerArmy], 0x260, TERRAIN_PICTURE_PALETTE_SIZE);
        ((s32 (*)(void *, s32))DecompressNow)(gHqPictureGraphics[gTerrainInfoOwnerArmy], 0x06013AC0);
    }
    else
    {
        LoadPalette(gTerrainInfo[gTerrainInfoType].picturePalette, 0x260, TERRAIN_PICTURE_PALETTE_SIZE);
        ((s32 (*)(void *, s32))DecompressNow)(gTerrainInfo[gTerrainInfoType].pictureGraphics, 0x06013AC0);
    }

    CopyMemory(&gTerrainPictureFrameTiles, 0x060140C0, 0x60);
    CopyMemory(&gTerrainPictureFrameTiles + 0x20, 0x06014120, 0x40);
    CopyMemory(&gTerrainPictureFrameTiles + 0x60, 0x06014160, 0x20);
    CopyMemory(&gTerrainPictureFrameTiles + 0x60, 0x06014180, 0x20);
    DrawTerrainInfoText(gTerrainInfoWindowX, gTerrainInfoType);
    SetMenuWindowLayers();
    PlaySoundEffect(SOUND_CONFIRM);
}

/*
 * Task step that draws the sprites of the terrain information window each frame at the stored
 * position for the stored terrain.
 */
void DrawTerrainInfoWindow(void)
{
    DrawTerrainInfoSprites(gTerrainInfoWindowX, gTerrainInfoType);
}

/*
 * First step of the terrain information window: clears the background 0 tilemap, restores the
 * default layers, and redraws the visible units and supply warnings.
 */
void PrepareMapForTerrainInfo(void)
{
    s16 i;

    for (i = 0; i < TILEMAP_ENTRY_COUNT; i++)
        gBg0TilemapBuffer[i] = TILEMAP_BLANK;
    RequestBg0TilemapUpdate();
    ((s32 (*)(s32, s32, s32, s32))RestoreDefaultLayers)(0, 0, 0, 0);
    DrawVisibleUnits();
    DrawVisibleSupplyWarnings();
}

/*
 * Script step that empties the cache of rendered strings, used when the terrain information window
 * closes.
 */
void ResetTerrainInfoStringCache(void)
{
    ResetStringCache(0);
}

/*
 * Stops the task that loads and draws the terrain information window.
 */
void StopTerrainInfoDrawTask(void)
{
    EndTaskByScript((void *)gTerrainInfoDrawScript);
}

/*
 * Opens the terrain information window for a map cell: the low 5 bits are the terrain type and
 * the top 3 bits the owner. The window is placed on the side of the screen away from the cursor.
 */
void OpenTerrainInfoWindow(u16 terrainCell)
{
    u16 ownerBits;

    gTerrainInfoType = TERRAIN_TYPE(terrainCell);
    gTerrainInfoOwnerArmy = (ownerBits = TERRAIN_OWNER(terrainCell)) ? gPlayers[ownerBits >> 5].army : 0;
    gTerrainInfoPage = TERRAIN_INFO_PAGE_MOVE_COSTS;
    RedrawMap();
    CreateTask(&gTerrainInfoInputScript, 0);
    CreateTask(&gTerrainInfoDrawScript, 0);
    if (gCursorPosition.value.cell.x - *(s16 *)&gMap->scrollX / CELL_SIZE <= WINDOW_CURSOR_COLUMN_LIMIT)
        gTerrainInfoWindowX = TERRAIN_INFO_WINDOW_RIGHT;
    else
        gTerrainInfoWindowX = TERRAIN_INFO_WINDOW_LEFT;
}
