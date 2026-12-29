/*
 * Unit information window: shows the stats, picture, weapon names and weapon target icons of a
 * unit, either one on the map or a unit type preview from the production menu.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"
#include "sound.h"

/*
 * The state of the unit information window. The unit pointer points either to a unit on the map or
 * to the temporary preview unit.
 */
struct UnitInfoPanelWindow
{
    u8 x; /* pixel x of the window */
    u8 filler01;
    u8 textX;          /* tile x of the help text window */
    u8 textY;          /* tile y of the help text window */
    struct Unit *unit; /* unit shown */
    u8 player;         /* player owning the unit */
    s8 selectedItem;   /* item selected by the cursor */
    s8 shownItem;      /* item whose help text is shown */
};

/* One label sprite of the unit information window. */
struct UnitInfoLabelSprite
{
    s16 x;
    s16 y;
    s32 *data;
    u16 tile;
};

/* The three sprite and palette tables of each unit type, by army or CO. */
struct UnitInfoPictures
{
    s32 *sprite[5];
    s32 *tiles[5];
    s32 *palette[5];
};

/* Position and size of the cursor of one item of the unit information window. */
struct UnitInfoCursorRect
{
    u8 x;
    u8 filler01;
    u8 y;
    u8 filler03;
};

extern struct UnitInfoPanelWindow *gUnitInfoWindow;
extern struct UnitInfoLabelSprite gUnitInfoLabelSprites[];
extern struct UnitInfoPictures gUnitInfoPictures[];
extern s32 gSprite8x82[];
extern s32 gUnitInfoRangeSprite[];
extern s32 gUnitInfoMoveTypeSprite[];
extern u8 gUnitMoveTypeIcons[];
extern u8 gUnitInfoPictureBuffer[];
extern u8 gUnitInfoSpriteTiles[];
extern u16 gUnitInfoWindowTilemap[];
extern u8 gWeaponTargetIconTiles[];
extern u8 gWeaponTargetIconPalette;
extern u8 gUnitTypePreviewScript;
extern u8 gUnitInfoCursorScript;
extern u8 gUnitInfoHelpScript;
extern s32 gUnitInfoHelpTexts[][16]; /* 16 help texts per unit type */
extern struct UnitInfoCursorRect gUnitInfoCursorPositions[];
extern struct UnitInfoCursorRect gUnitInfoCursorSizes[];
extern const s32 gWeaponTargetIconPositions[];
extern u8 *gUnitWeaponTargetLists[];
extern struct Unit gPreviewUnit;

/* CO bonuses of the unit type shown in the information window. */
#define UNIT_CO_MODIFIER(unitType) (CO_EFFECTS(gUnitInfoWindow->player).unitModifiers[unitType])

/* Vision of a unit type with the CO bonus and the weather penalty. */
#define UNIT_VISION(unitType) \
    (gUnitStats[unitType].vision + UNIT_CO_MODIFIER(unitType)->vision - (gGameState.weather == 2 ? 1 : 0))

/* ---- Layout, tile, VRAM and palette constants for the unit information panel. ---- */

/* BG tilemap tiles and attributes. */
#define BLANK_TILE           0x174  /* empty BG tile */
#define WINDOW_TILEMAP_ATTR  0x8330 /* attribute for the panel frame tiles */
#define TEXT_TILE_ATTR       0x8000 /* attribute for text tiles on the tilemap */
#define TILEMAP_LAST_CELL    0x3FF  /* last index of the 0x400-cell BG tilemap buffer */
#define BG_TILEMAP_ROW_WIDTH 32     /* tiles per row of the BG tilemap buffer */

/* Sprite tile indices (without any palette attribute). */
#define SPRITE_TILE_SEPARATOR  0x13CA /* between the two numbers of ammo or fuel */
#define SPRITE_TILE_RANGE_DASH 0x13CB /* between the minimum and maximum range */
#define SPRITE_TILE_RANGE      0x621D /* the range icon */
#define SPRITE_TILE_PICTURE    0x326B /* unit picture */
#define SPRITE_TILE_MOVE_TYPE  0x22B  /* first movement-type icon tile */
#define MOVE_TYPE_ICON_TILES   8      /* tiles per movement-type icon */

/* Palette bits of a sprite tile attribute (OAM attr2, bits 12-15). */
#define SPRITE_PALETTE_5  0x5000
#define SPRITE_PALETTE_15 0xF000

/* OBJ VRAM addresses where the panel tiles are loaded. */
#define VRAM_UNIT_INFO_TILES     0x06014320
#define VRAM_UNIT_PICTURE        0x06014D60
#define VRAM_WEAPON_TARGET_ICONS 0x060129A0

/* Palette offsets in palette RAM (bytes). */
#define PALETTE_UNIT_PICTURE        0x260
#define PALETTE_WINDOW_FRAME        0x2A0
#define PALETTE_WINDOW_LABELS       0x2C0
#define PALETTE_WEAPON_TARGET_ICONS 0x3E0

/* Sizes. */
#define UNIT_PICTURE_BYTES  0x800 /* decompressed unit picture, 0x800 bytes */
#define PALETTE_BYTES_16    0x20  /* 16 colours = 32 bytes */
#define PALETTE_BYTES_32    0x40  /* 32 colours = 64 bytes */
#define PALETTE_SOURCE_STEP 0x40  /* offset to the second palette in gSpritePalettes */

/* Unit picture area, in BG tiles. */
#define PICTURE_AREA_ROWS    20
#define PICTURE_AREA_COLUMNS 15

/* One-digit numbers are shifted left by -4 so they line up against two-digit numbers. */
#define SINGLE_DIGIT_OFFSET (-4)
#define TWO_DIGITS          10

/* Pixel layout inside the panel, relative to its left edge (X) and top (Y). */
#define AMMO_NUMBER_X      0x38
#define AMMO_NUMBER_Y      0x38
#define MAX_AMMO_NUMBER_X  0x44
#define MAX_AMMO_NUMBER_Y  0x40
#define AMMO_SEPARATOR_X   0x3B
#define AMMO_SEPARATOR_Y   0x3C
#define RANGE_ICON_X       0x54
#define RANGE_ICON_Y       0x38
#define MIN_RANGE_NUMBER_X 0x50
#define MIN_RANGE_NUMBER_Y 0x40
#define RANGE_DASH_X       0x58
#define RANGE_DASH_Y       0x41
#define MAX_RANGE_NUMBER_X 0x60
#define MAX_RANGE_NUMBER_Y 0x40
#define FUEL_NUMBER_X      0x58
#define FUEL_NUMBER_Y      0x28
#define MAX_FUEL_NUMBER_X  0x64
#define MAX_FUEL_NUMBER_Y  0x30
#define FUEL_SEPARATOR_X   0x5B
#define FUEL_SEPARATOR_Y   0x2C
#define PICTURE_X          0x30
#define PICTURE_Y          0x39
#define MOVE_TYPE_X        0x3A
#define MOVE_TYPE_Y        8
#define LABEL_TILE_OFFSET  0x219

/* Tile row of the movement and vision values and of the weapon names. */
#define MOVEMENT_ROW      1
#define VISION_ROW        3
#define MAIN_WEAPON_ROW   7
#define SECOND_WEAPON_ROW 0xD

/* Pixel x of the stat values and of the weapon text, relative to the panel. */
#define STAT_VALUE_X_OFFSET  0x60
#define WEAPON_TEXT_X_OFFSET 8

/* Byte offset inside the help text task of the field set to 1 once the text is generated. */
#define HELP_TEXT_TASK_FIELD 0x3A

/* Sentinel meaning that no help text has been shown yet. */
#define NO_HELP_TEXT (-1)

/* Maximum range of the unit type in the window, with the CO bonus applied. */
#define EFFECTIVE_MAX_RANGE(unitType) \
    (gUnitStats[unitType].maxRange > 1 ? gUnitStats[unitType].maxRange + UNIT_CO_MODIFIER(unitType)->range \
                                       : gUnitStats[unitType].maxRange)

/* Sprite tiles and layout of the weapon target icons. */
#define WEAPON_TARGET_LABEL_TILE            0x20D  /* first class label tile, 4 tiles per class pair */
#define WEAPON_TARGET_TYPE_TILE             0xF1AD /* icon showing the target class */
#define WEAPON_TARGET_RATING_TILE           0xF14D /* icon showing the target rating */
#define WEAPON_TARGET_LABEL_TILES_PER_PAIR  4      /* label tiles used per class pair */
#define WEAPON_TARGET_RATING_TILES_PER_PAIR 32     /* rating tiles used per class pair */
#define WEAPON_TARGET_ICON_TILE_STEP        16     /* tiles between two consecutive classes or ratings */
#define WEAPON_TARGET_OUTLINE_Y_OFFSET      8      /* the class icon is drawn below the rating icon */
#define WEAPON_TARGET_LABEL_SHIFT_RIGHT     13     /* label shift when shared with the next class */
#define WEAPON_TARGET_LABEL_SHIFT_LEFT      (-1)   /* label shift when shared with the previous class */

/* Script codes of the weapon target lists. */
#define WEAPON_TARGET_LIST_SWITCH 6 /* second weapon: move to the second group of slots */
#define WEAPON_TARGET_LIST_END    7 /* end of the target list */

/* Size of the help text area in tiles; the window has a one-tile border. */
#define HELP_TEXT_WIDTH  14
#define HELP_TEXT_HEIGHT 8

/* Size of the help text window in tiles. */
#define HELP_TEXT_WINDOW_WIDTH  16
#define HELP_TEXT_WINDOW_HEIGHT 10

/* Indexes of the two weapon-name items of the unit information menu. */
#define UNIT_INFO_ITEM_MAIN_WEAPON   4
#define UNIT_INFO_ITEM_SECOND_WEAPON 11

/* Text color used by the help text. */
#define HELP_TEXT_COLOR 0xF8

/* Action rule and result for the R button on the unit information window. */
#define ACTION_RULE_TERRAIN_INFO 0xC
#define ACTION_RULE_DISABLED     2

/* Placement of the unit information panel according to the unit's position on screen. */
#define PANEL_RIGHT_X        0x80 /* pixel x when the panel is on the right half of the screen */
#define TEXT_WINDOW_X_LEFT   0xE  /* tile x when the panel is on the left */
#define TEXT_WINDOW_Y_BOTTOM 0xA  /* tile y when the panel is at the bottom */
#define PANEL_RIGHT_MARGIN   6    /* columns from the right edge that push the panel to the right */
#define PANEL_BOTTOM_MARGIN  4    /* rows from the bottom edge that push the panel to the bottom */

/* Number of pixels per cell in the map grid. */
#define CELL_PIXELS 16

/* Magic constant used to compute the owning player from a unit's byte offset in gUnits. */
#define UNIT_OFFSET_TO_PLAYER_MAGIC 0x55555555

/*
 * Draws in the unit information window the current and maximum ammo and, for indirect units, the
 * minimum and maximum range including the CO bonus.
 */
void DrawUnitInfoAmmoAndRange(void)
{
    struct Unit *unit;
    s8 bias;

    unit = gUnitInfoWindow->unit;
    if (gUnitStats[unit->type].maxAmmo == 0)
        return;

    if (unit->ammo < TWO_DIGITS)
        bias = SINGLE_DIGIT_OFFSET;
    else
        bias = 0;
    ((s32 (*)(u16, s16, u32))DrawNumberFirstFont)(gUnitInfoWindow->x + (bias + AMMO_NUMBER_X), AMMO_NUMBER_Y,
                                                  unit->ammo);

    if (gUnitStats[unit->type].maxAmmo < TWO_DIGITS)
        bias = SINGLE_DIGIT_OFFSET;
    else
        bias = 0;
    ((s32 (*)(u16, s16, u32))DrawNumberFirstFont)(gUnitInfoWindow->x + (bias + MAX_AMMO_NUMBER_X),
                                                  MAX_AMMO_NUMBER_Y, gUnitStats[unit->type].maxAmmo);

    DrawSprite(gUnitInfoWindow->x + AMMO_SEPARATOR_X, AMMO_SEPARATOR_Y, gSprite8x82, SPRITE_TILE_SEPARATOR);

    if (EFFECTIVE_MAX_RANGE(unit->type) > 1)
    {
        DrawSprite(gUnitInfoWindow->x + RANGE_ICON_X, RANGE_ICON_Y, gUnitInfoRangeSprite, SPRITE_TILE_RANGE);
        DrawNumberFirstFont(gUnitInfoWindow->x + MIN_RANGE_NUMBER_X, MIN_RANGE_NUMBER_Y,
                            gUnitStats[unit->type].minRange);
        DrawSprite(gUnitInfoWindow->x + RANGE_DASH_X, RANGE_DASH_Y, gSprite8x82, SPRITE_TILE_RANGE_DASH);
        DrawNumberFirstFont(gUnitInfoWindow->x + MAX_RANGE_NUMBER_X, MAX_RANGE_NUMBER_Y,
                            EFFECTIVE_MAX_RANGE(unit->type));
    }
}

/*
 * Draws the sprites of the unit information window: labels, unit picture, movement type, current
 * and maximum fuel, and weapon target icons.
 */
void DrawUnitInfoSprites(void)
{
    struct Unit *unit = gUnitInfoWindow->unit;
    s16 i;
    s8 bias;
    s32 offset;
    s32 maxFuelOffset;
    u32 fuel;
    struct UnitStats *stats;
    struct UnitStats *statsBase;

    for (i = 0; gUnitInfoLabelSprites[i].x != -1; i++)
    {
        DrawSprite(gUnitInfoLabelSprites[i].x + gUnitInfoWindow->x, gUnitInfoLabelSprites[i].y,
                   gUnitInfoLabelSprites[i].data, gUnitInfoLabelSprites[i].tile + LABEL_TILE_OFFSET);
    }
    DrawSprite(gUnitInfoWindow->x + PICTURE_X, PICTURE_Y,
               gUnitInfoPictures[unit->type].sprite[GetPlayerCoArmy(gUnitInfoWindow->player)],
               SPRITE_TILE_PICTURE);
    DrawSprite(gUnitInfoWindow->x + MOVE_TYPE_X, MOVE_TYPE_Y, gUnitInfoMoveTypeSprite,
               (gUnitMoveTypeIcons[unit->type] * MOVE_TYPE_ICON_TILES + SPRITE_TILE_MOVE_TYPE)
                   | SPRITE_PALETTE_5);
    fuel = unit->fuel;
    bias = 0;
    if (fuel < TWO_DIGITS)
        bias = SINGLE_DIGIT_OFFSET;
    offset = bias;
    ((void (*)(u16, s16, u32))DrawNumberFirstFont)(gUnitInfoWindow->x + offset + FUEL_NUMBER_X, FUEL_NUMBER_Y,
                                                   unit->fuel);
    statsBase = gUnitStats;
    stats = &statsBase[unit->type];
    bias = 0;
    if (stats->maxFuel < TWO_DIGITS)
        bias = SINGLE_DIGIT_OFFSET;
    maxFuelOffset = bias;
    ((void (*)(u16, s16, u32))DrawNumberFirstFont)(gUnitInfoWindow->x + maxFuelOffset + MAX_FUEL_NUMBER_X,
                                                   MAX_FUEL_NUMBER_Y, stats->maxFuel);
    DrawSprite(gUnitInfoWindow->x + FUEL_SEPARATOR_X, FUEL_SEPARATOR_Y, gSprite8x82, SPRITE_TILE_SEPARATOR);
    DrawWeaponTargetIcons();
}

/* Copies the decompressed unit picture of the information window to sprite memory. */
void CopyUnitInfoPictureTiles(void)
{
    CopyMemory(gUnitInfoPictureBuffer, VRAM_UNIT_PICTURE, UNIT_PICTURE_BYTES);
}

/*
 * Loads the picture and colours of a unit and prints its movement and vision, with CO and weather
 * changes, in the information window at pixel x.
 */
void DrawUnitInfoStats(u8 x, struct Unit *unit)
{
    s32 army;
    s32 *palette;
    s16 column;
    s16 row;
    u8 coArmy;

    army = gPlayers[gUnitInfoWindow->player].army - 1;
    coArmy = GetPlayerCoArmy(gUnitInfoWindow->player);
    Decompress(gUnitInfoPictures[unit->type].tiles[coArmy], gUnitInfoPictureBuffer);
    QueueDeferredCallback((u8 *)CopyUnitInfoPictureTiles + 1);
    palette = gUnitInfoPictures[unit->type].palette[army];
    if (palette == 0)
        palette = (s32 *)gBattleUnitPalettes[unit->type - 1][army];
    LoadPalette(palette, PALETTE_UNIT_PICTURE, PALETTE_BYTES_32);
    /* Clears a 20 by 15 tile block starting at the left edge of the picture. */
    for (column = 0; column < PICTURE_AREA_ROWS; column++)
        for (row = 0; row < PICTURE_AREA_COLUMNS; row++)
            gBg0TilemapBuffer[(x >> 3) + column * BG_TILEMAP_ROW_WIDTH + row] = BLANK_TILE;
    DrawNumber((x + STAT_VALUE_X_OFFSET) / 8, MOVEMENT_ROW, gBg0TilemapBuffer,
               gUnitStats[unit->type].movementPoints + UNIT_CO_MODIFIER(unit->type)->movement, TEXT_TILE_ATTR,
               0);
    DrawNumber((x + STAT_VALUE_X_OFFSET) / 8, VISION_ROW, gBg0TilemapBuffer,
               UNIT_VISION(unit->type) ? UNIT_VISION(unit->type) : 1, TEXT_TILE_ATTR, 0);
}

/*
 * Prints the main and secondary weapon names of a unit in the information window at pixel x.
 */
void DrawUnitInfoWeaponNames(u8 x, struct Unit *unit)
{
    DrawTextImmediately((x + WEAPON_TEXT_X_OFFSET) / 8, MAIN_WEAPON_ROW, gBg0TilemapBuffer,
                        gUnitStats[unit->type].mainWeaponName, TEXT_TILE_ATTR, 0);
    DrawTextImmediately((x + WEAPON_TEXT_X_OFFSET) / 8, SECOND_WEAPON_ROW, gBg0TilemapBuffer,
                        gUnitStats[unit->type].secondWeaponName, TEXT_TILE_ATTR, 0);
}

/*
 * Loads the frame, tiles and colours of the unit information window and writes the unit's stats
 * and weapon names.
 */
void DrawUnitInfoWindow(void)
{
    DrawTilemapRect(gBg2TilemapBuffer, gUnitInfoWindowTilemap, gUnitInfoWindow->x >> 3, 0,
                    WINDOW_TILEMAP_ATTR);
    Decompress(gUnitInfoSpriteTiles, VRAM_UNIT_INFO_TILES);
    LoadPalette(&gSpritePalettes, PALETTE_WINDOW_FRAME, PALETTE_BYTES_16);
    LoadPalette(&gSpritePalettes + PALETTE_SOURCE_STEP, PALETTE_WINDOW_LABELS, PALETTE_BYTES_16);
    Decompress(gWeaponTargetIconTiles, VRAM_WEAPON_TARGET_ICONS);
    DrawUnitInfoStats(gUnitInfoWindow->x, gUnitInfoWindow->unit);
    DrawUnitInfoWeaponNames(gUnitInfoWindow->x, gUnitInfoWindow->unit);
}

/*
 * Sends the prepared unit information window to the screen: both tilemaps, one sprite palette and
 * the layer order for windows.
 */
void ShowUnitInfoWindow(void)
{
    RequestBg2TilemapUpdate();
    LoadPalette(&gWeaponTargetIconPalette, PALETTE_WEAPON_TARGET_ICONS, PALETTE_BYTES_16);
    RequestBgTilemapUpdate(0);
    SetMenuWindowLayers();
}

/* Queues the drawing of all sprites of the unit information window, including ammo and range. */
void QueueUnitInfoSprites(void)
{
    QueueDrawCallback((s32)&DrawUnitInfoSprites + 1, 1);
    QueueDrawCallback((s32)&DrawUnitInfoAmmoAndRange + 1, 1);
}

/*
 * First step of the unit information window: clears the text layer, restores the usual layers and
 * redraws the visible units and supply warnings.
 */
void ClearScreenForUnitInfo(void)
{
    s16 i;
    u32 index;

    i = 0;
    do
    {
        index = i;
        gBg0TilemapBuffer[index] = BLANK_TILE;
        i = (s16)(index + 1);
    } while ((s32)i <= TILEMAP_LAST_CELL);
    RequestBg0TilemapUpdate();
    ((s32 (*)(s32, s32, s32, s32))RestoreDefaultLayers)(0, 0, 0, 0);
    DrawVisibleUnits();
    DrawVisibleSupplyWarnings();
}

/*
 * Shows a form of the unit information window with the first help text of the unit type instead of
 * its weapon names; nothing seems to call it.
 */
void ShowUnitDescriptionWindow(void)
{
    DrawTilemapRect(gBg2TilemapBuffer, gUnitInfoWindowTilemap, gUnitInfoWindow->x >> 3, 0,
                    WINDOW_TILEMAP_ATTR);
    RequestBgTilemapUpdate(2);
    Decompress(gUnitInfoSpriteTiles, VRAM_UNIT_INFO_TILES);
    LoadPalette(&gSpritePalettes, PALETTE_WINDOW_FRAME, PALETTE_BYTES_16);
    LoadPalette(&gSpritePalettes + PALETTE_SOURCE_STEP, PALETTE_WINDOW_LABELS, PALETTE_BYTES_16);
    DrawUnitInfoStats(gUnitInfoWindow->x, gUnitInfoWindow->unit);
    RequestBgTilemapUpdate(0);
    SetMenuWindowLayers();
    /* The help texts are read as one flat table: 16 entries per unit type. */
    *((s8 *)((u8 *)(((void *(*)(s32, s32, void *, s32, s32, s32))StartText)(
                 (gUnitInfoWindow->x >> 3) + 1, 0xA, gBg0TilemapBuffer,
                 gUnitInfoHelpTexts[0][((s8)gUnitTypeListOrder[gUnitInfoWindow->unit->type] - 1) << 4],
                 TEXT_TILE_ATTR, 0xF8))
             + HELP_TEXT_TASK_FIELD)) = 1;
}

/*
 * Queues the drawing of the unit window sprites without ammo and range, probably for the
 * description form of the window; nothing seems to call it.
 */
void QueueUnitDescriptionSprites(void)
{
    QueueDrawCallback((s32)&DrawUnitInfoSprites + 1, 1);
}

/*
 * Ends the text tasks, fills the background 0 tilemap with the blank tile, restores the default
 * layers and redraws the visible units and their supply warnings.
 */
void ClearTextAndRestoreMapScreen(void)
{
    s16 index;
    s16 i;
    u16 next;

    EndTextTasks();
    i = 0;
    do
    {
        index = i;
        gBg0TilemapBuffer[index] = BLANK_TILE;
        next = index + 1;
        i = (s16)next;
    } while ((s32)(s16)next <= TILEMAP_LAST_CELL);
    RequestBg0TilemapUpdate();
    ((s32 (*)(s32, s32, s32, s32))RestoreDefaultLayers)(0, 0, 0, 0);
    DrawVisibleUnits();
    DrawVisibleSupplyWarnings();
}

/*
 * Ends the tasks that draw the unit information panel, in both its forms (unit on the map, or unit
 * type preview).
 */
void EndUnitInfoPanel(void)
{
    EndTaskByScript(&gUnitInfoPanelScript);
    EndTaskByScript(&gUnitTypePreviewScript);
}

/*
 * Draws the four-corner cursor around the selected item of the unit information window; for the
 * two weapon names the width follows the length of the text shown.
 */
void DrawUnitInfoCursor(void)
{
    s32 y;
    s8 height;
    u8 x;
    u8 width;

    x = gUnitInfoCursorPositions[gUnitInfoWindow->selectedItem].x;
    y = gUnitInfoCursorPositions[gUnitInfoWindow->selectedItem].y;
    width = gUnitInfoCursorSizes[gUnitInfoWindow->selectedItem].x;
    height = gUnitInfoCursorSizes[gUnitInfoWindow->selectedItem].y;

    switch (gUnitInfoWindow->selectedItem)
    {
    case UNIT_INFO_ITEM_MAIN_WEAPON:
        width = GetTextWidth(gUnitStats[gUnitInfoWindow->unit->type].mainWeaponName) + 8;
        break;
    case UNIT_INFO_ITEM_SECOND_WEAPON:
        width = GetTextWidth(gUnitStats[gUnitInfoWindow->unit->type].secondWeaponName) + 8;
        break;
    }

    DrawCornerCursor(gUnitInfoWindow->x + x, y, width, height);
}

/*
 * Selects the first item of the unit information window, starts the task that draws the selection
 * cursor, and draws the help text window.
 */
void InitUnitInfoHelp(void)
{
    gUnitInfoWindow->selectedItem = 0;
    gUnitInfoWindow->shownItem = (s8)NO_HELP_TEXT;
    DrawMapCursor(2);
    CreateTask(&gUnitInfoCursorScript, 0);
    DrawWindow(gUnitInfoWindow->textX, gUnitInfoWindow->textY, HELP_TEXT_WINDOW_WIDTH,
               HELP_TEXT_WINDOW_HEIGHT);
    RequestBgTilemapUpdate(2);
}

/*
 * Runs the unit information window: the directional pad selects an item and shows its help text, B
 * closes the window, and R closes it and opens the terrain information window if the action rules
 * allow it.
 */
void UpdateUnitInfoHelp(void)
{
    u8 row, column;

    DrawMapCursor(2);
    if ((KEY_UP | KEY_LEFT) & gKeyState->repeated)
    {
        PlaySoundEffect(SOUND_CURSOR);
        gUnitInfoWindow->selectedItem--;
        if (gUnitInfoWindow->selectedItem < 0)
            gUnitInfoWindow->selectedItem = 0xF;
        while (gUnitInfoHelpTexts[(s8)gUnitTypeListOrder[gUnitInfoWindow->unit->type] - 1]
                                 [gUnitInfoWindow->selectedItem]
               == 0)
        {
            gUnitInfoWindow->selectedItem--;
            if (gUnitInfoWindow->selectedItem < 0)
                gUnitInfoWindow->selectedItem = 0xF;
        }
    }
    if ((KEY_DOWN | KEY_RIGHT) & gKeyState->repeated)
    {
        PlaySoundEffect(SOUND_CURSOR);
        gUnitInfoWindow->selectedItem++;
        if (gUnitInfoWindow->selectedItem > 0xF)
            gUnitInfoWindow->selectedItem = 0;
        while (gUnitInfoHelpTexts[(s8)gUnitTypeListOrder[gUnitInfoWindow->unit->type] - 1]
                                 [gUnitInfoWindow->selectedItem]
               == 0)
        {
            gUnitInfoWindow->selectedItem++;
            if (gUnitInfoWindow->selectedItem > 0xF)
                gUnitInfoWindow->selectedItem = 0;
        }
    }
    if (gUnitInfoWindow->shownItem != gUnitInfoWindow->selectedItem)
    {
        gUnitInfoWindow->shownItem = gUnitInfoWindow->selectedItem;
        EndTextTasks();
        for (row = 0; row < HELP_TEXT_HEIGHT; row++)
            for (column = 0; column < HELP_TEXT_WIDTH; column++)
            {
                s32 x, y;

                gBg0TilemapBuffer[gUnitInfoWindow->textX + (x = column + 1)
                                  + (((y = row + 1) + gUnitInfoWindow->textY) << 5)] = BLANK_TILE;
            }
        RequestBgTilemapUpdate(0);
        StartInstantTextNextFrame(gUnitInfoWindow->textX + 1, gUnitInfoWindow->textY + 1, gBg0TilemapBuffer,
                                  gUnitInfoHelpTexts[(s8)gUnitTypeListOrder[gUnitInfoWindow->unit->type] - 1]
                                                    [gUnitInfoWindow->selectedItem],
                                  TEXT_TILE_ATTR, HELP_TEXT_COLOR);
    }
    else if (KEY_B & gKeyState->pressed)
    {
        PlaySoundEffect(SOUND_CANCEL);
        EndTextTasks();
        EndUnitInfoPanel();
        EndTaskByScript(&gUnitInfoCursorScript);
        ClearTaskUpdateFunction(gCurrentTask);
    }
    else if (KEY_R & gKeyState->pressed)
    {
        if (((s32 (*)(s32))ApplyActionRule)(ACTION_RULE_TERRAIN_INFO) != ACTION_RULE_DISABLED)
        {
            EndTextTasks();
            EndUnitInfoPanel();
            EndTaskByScript(&gUnitInfoCursorScript);
            ClearTaskUpdateFunction(gCurrentTask);
            OpenTerrainInfoWindow(
                gMap->terrain[gMap->rowOffsets[gCursorPosition.value.cell.y] + gCursorPosition.value.cell.x]);
        }
    }
}

/*
 * Opens the unit information window with help texts for the given unit, placing the panel and the
 * text window according to the unit's position on screen.
 */
void OpenUnitInfoWindow(struct Unit *unit)
{
    RedrawMap();
    gBg0ScrollY = 0;
    gBg0ScrollX = 0;
    CreateTask(&gUnitInfoHelpScript, 0);
    CreateTask(&gUnitInfoPanelScript, 0);

    if (unit->x - (s16)gMap->scrollX / CELL_PIXELS <= PANEL_RIGHT_MARGIN)
    {
        gUnitInfoWindow->x = PANEL_RIGHT_X;
        gUnitInfoWindow->textX = 0;
    }
    else
    {
        gUnitInfoWindow->x = 0;
        gUnitInfoWindow->textX = TEXT_WINDOW_X_LEFT;
    }

    if (unit->y - (s16)gMap->scrollY / CELL_PIXELS <= PANEL_BOTTOM_MARGIN)
    {
        gUnitInfoWindow->textY = TEXT_WINDOW_Y_BOTTOM;
    }
    else
    {
        gUnitInfoWindow->textY = 0;
    }

    gUnitInfoWindow->unit = unit;
    gUnitInfoWindow->player = ((0 - ((s32)unit - (s32)gUnits) * UNIT_OFFSET_TO_PLAYER_MAGIC) >> 8) + 1;
    PlaySoundEffect(SOUND_CONFIRM);
}

/*
 * Opens the unit information panel on the right half of the screen for a temporary unit of the
 * given type belonging to the active player; used by the production menu.
 */
void OpenUnitTypePreview(u8 unitType)
{
    InitUnit(&gPreviewUnit, unitType);
    CreateTask(&gUnitTypePreviewScript, 0);
    gUnitInfoWindow->x = PANEL_RIGHT_X;
    gUnitInfoWindow->unit = &gPreviewUnit;
    gUnitInfoWindow->player = (s8)gActivePlayer;
}

/*
 * Makes the open unit information window show a temporary unit of the given type and redraws its
 * values and weapon names.
 */
void ChangeUnitInfoPanelType(u8 unitType)
{
    s16 slot;

    slot = FindTaskByScript(&gUnitInfoPanelScript);
    InitUnit(&gPreviewUnit, unitType);
    gUnitInfoWindow->unit = &gPreviewUnit;
    DrawUnitInfoStats(gUnitInfoWindow->x, gTasks[slot].data);
    DrawUnitInfoWeaponNames(gUnitInfoWindow->x, gTasks[slot].data);
    RequestBgTilemapUpdate(0);
}

/*
 * Redraws the unit type preview panel for a temporary unit of the given type; used when the
 * production menu scrolls.
 */
void ChangeUnitTypePreview(u8 unitType)
{
    FindTaskByScript(&gUnitTypePreviewScript);
    InitUnit(&gPreviewUnit, unitType);
    gUnitInfoWindow->unit = &gPreviewUnit;
    DrawUnitInfoStats(gUnitInfoWindow->x, &gPreviewUnit);
    DrawUnitInfoWeaponNames(gUnitInfoWindow->x, gUnitInfoWindow->unit);
    RequestBgTilemapUpdate(0);
}

/*
 * Draws one target icon of the unit information panel: the slot, the target class (0-5), the
 * rating shown, and the horizontal offset of the category label, or a negative value for no label.
 */
void DrawWeaponTargetIcon(u8 slot, u8 targetClass, u8 rating, s8 labelOffset)
{
    if (labelOffset >= 0)
    {
        DrawSprite(labelOffset + (gUnitInfoWindow->x + gWeaponTargetIconPositions[slot * 2]),
                   (gWeaponTargetIconPositions[slot * 2 + 1] - 1) & 0xFF, &gSprite32x8,
                   ((targetClass >> 1) * WEAPON_TARGET_LABEL_TILES_PER_PAIR + WEAPON_TARGET_LABEL_TILE)
                       | SPRITE_PALETTE_15);
    }
    DrawSprite(gUnitInfoWindow->x + gWeaponTargetIconPositions[slot * 2],
               gWeaponTargetIconPositions[slot * 2 + 1] + WEAPON_TARGET_OUTLINE_Y_OFFSET, &gSprite32x32,
               targetClass * WEAPON_TARGET_ICON_TILE_STEP + WEAPON_TARGET_TYPE_TILE);
    DrawSprite(gUnitInfoWindow->x + gWeaponTargetIconPositions[slot * 2],
               gWeaponTargetIconPositions[slot * 2 + 1], &gSprite32x32,
               rating * WEAPON_TARGET_ICON_TILE_STEP
                   + (targetClass >> 1) * WEAPON_TARGET_RATING_TILES_PER_PAIR + WEAPON_TARGET_RATING_TILE);
}

/*
 * Draws all the target icons of the unit shown in the information panel from the list of its type;
 * code 6 moves to the second group of slots (second weapon) and code 7 ends the list.
 */
void DrawWeaponTargetIcons(void)
{
    u8 *script = gUnitWeaponTargetLists[gUnitInfoWindow->unit->type];
    u8 pos = 0;
    u8 slot = 0;

    while (script[pos] != WEAPON_TARGET_LIST_END)
    {
        if (script[pos] == WEAPON_TARGET_LIST_SWITCH)
        {
            slot = 4;
            pos++;
        }
        else
        {
            u8 id = script[pos];
            u8 rating = script[pos + 1];
            s8 offset = 0;

            if (!(id & 1))
            {
                if (id == (script[pos + 2] & ~1))
                    offset = WEAPON_TARGET_LABEL_SHIFT_RIGHT;
            }
            else if (pos > 1 && script[pos - 1] != WEAPON_TARGET_LIST_SWITCH && (id & ~1) == script[pos - 2])
            {
                offset = WEAPON_TARGET_LABEL_SHIFT_LEFT;
            }
            DrawWeaponTargetIcon(slot, id, rating, offset);
            pos += 2;
            slot++;
        }
    }
}
