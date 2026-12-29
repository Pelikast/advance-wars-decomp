/*
 * Map editor display: the item panel, selection strip, army icons, property counts, cursor
 * coordinates, menu icons and screen darkening of the map editor.
 */

#include "system.h"
#include "map.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "title.h"
#include "lib.h"

#define TILE_SIZE                     0x20
#define PALETTE_SIZE                  0x20
#define SPRITE_TILE_ADDRESS(tile)     ((tile) * TILE_SIZE + 0x06010000)
#define SPRITE_PALETTE(number)        ((number) << 12)                  /* last parameter of DrawSprite */
#define SPRITE_PALETTE_OFFSET(number) (0x200 + (number) * PALETTE_SIZE) /* place for LoadPalette */

/* Positions given to DrawSprite, and the flags added to them */
#define SPRITE_X_MASK      0x1FF
#define SPRITE_Y_MASK      0xFF
#define SPRITE_FLIPPED     0x1000 /* with x; another matrix when the sprite is scaled */
#define SPRITE_SCALED      0x100  /* with y */
#define SPRITE_DOUBLE_SIZE 0x200  /* with y */
#define SPRITE_BLENDED     0x400  /* with y */

#define FULL_SCALE 0x100
#define PIXELS(n)  ((n) * 16) /* sliding positions have 4 fractional bits */

#define ITEM_TERRAIN           0    /* gMapEditor->itemKind */
#define EDITOR_MODE_MAP        1    /* gMapEditor->editorMode */
#define STRIP_WAITS_FOR_CHOICE 0x33 /* gMapEditor->modeState: the arrows can be shown */
#define MAX_PROPERTIES         60
#define MAX_ARMY_UNITS         50

#define OWNED_TERRAIN(type, owner) ((type) | (owner) << 5)
#define UNIT_ITEM_TYPE(item)       ((item) & 0x3F)
#define SPECIAL_ITEM               0x19 /* entry of the unit list that is not a unit */
#define SPECIAL_ITEM_PICTURE       53

#define PICTURE_SIZE       (8 * TILE_SIZE) /* terrain pictures; only an HQ fills it */
#define LOW_PICTURE_SIZE   (6 * TILE_SIZE)
#define UNIT_PICTURE_SIZE  (4 * TILE_SIZE)
#define TERRAIN_NAME_TILES 6
#define UNIT_NAME_TILES    8

#define TERRAIN_STRIP_ENTRIES 10
#define UNIT_STRIP_ENTRIES    8

#define PANEL_RAISED_Y            106
#define PANEL_LOWERED_Y           184
#define PANEL_MAX_SPEED           8
#define COORDINATE_PANEL_SHOWN_Y  (-2)
#define COORDINATE_PANEL_HIDDEN_Y (-10)

#define ARMY_ICON_SPIN      32 /* degrees per frame */
#define DARKENED_LEVEL      6
#define BLEND_EFFECT_DARKEN 3

/* gMapEditor->flags */
#define EDITOR_COORDINATES_SHOWN 0x08
#define EDITOR_STRIP_FRAME_SHOWN 0x10
#define EDITOR_STRIP_HIDDEN      0x20
#define EDITOR_PANEL_HIDDEN      0x40

/* flags of struct EditorSelectionEntry */
#define ENTRY_USED            0x01
#define ENTRY_RELOAD_TILES    0x08
#define ENTRY_PICTURE_SCALED  0x10
#define ENTRY_NAME_SCALED     0x20
#define ENTRY_PICTURE_HIDDEN  0x40
#define ENTRY_NAME_HIDDEN     0x80
#define ENTRY_PICTURE_FLIPPED 0x100

/* Sprite palettes */
enum
{
    NAME_PALETTE = 1,
    ITEM_PANEL_PALETTE = 3,
    ARMY_ICON_PALETTE = 4,
    UNIT_PALETTE = 6,
    LABEL_PALETTE = 13,
    SPECIAL_ITEM_PALETTE = 14
};

/* First sprite tile of each picture */
enum
{
    TILE_PANEL_UNIT_NAME = 0x1E1,
    TILE_PANEL_TERRAIN_NAME = 0x1E5,
    TILE_STRIP_UNIT_NAMES = 0x20F,
    TILE_MENU_ICON_1 = 0x223,
    TILE_MENU_ICON_2 = 0x22B,
    TILE_MENU_ICON_3 = 0x233,
    TILE_STRIP_TERRAIN_NAMES = 0x23B,
    TILE_UP_ARROW = 0x277,
    TILE_DOWN_ARROW = 0x278,
    TILE_SELECTION_FRAME = 0x279,
    TILE_ITEM_PANEL = 0x289,
    TILE_MODE_LABEL = 0x2AD,
    TILE_REMAINING_LABEL = 0x2B5,
    TILE_CURSOR_Y_LABEL = 0x2B9,
    TILE_CURSOR_X_LABEL = 0x2BB,
    TILE_ARMY_ICONS = 0x2BD,
    TILE_PLAYABLE_LABEL = 0x2DD
};

/* Slide of a label or an army icon, on the side of the screen where the item panel is */
enum
{
    SLIDE_START_RIGHT = 0,
    SLIDE_IN_RIGHT = 10,
    SLIDE_SHOWN_RIGHT = 20,
    SLIDE_OUT_RIGHT = 30,
    SLIDE_START_LEFT = 50,
    SLIDE_IN_LEFT = 60,
    SLIDE_SHOWN_LEFT = 70,
    SLIDE_OUT_LEFT = 80
};

/* Change of side of the item panel */
enum
{
    PANEL_START = 0,
    PANEL_LEAVE_RIGHT = 10,
    PANEL_ENTER_LEFT = 20,
    PANEL_SHOWN_LEFT = 30,
    PANEL_LEAVE_LEFT = 100,
    PANEL_ENTER_RIGHT = 110,
    PANEL_SHOWN_RIGHT = 120
};

/* Vertical movement of the item panel, hidden below the screen when lowered */
enum
{
    PANEL_LOWERING = 0,
    PANEL_LOWERED = 1,
    PANEL_RAISING = 10,
    PANEL_RAISED = 11
};

/* Animation of the item panel when it takes the item under the cursor */
enum
{
    PICK_START = 0,
    PICK_WAIT = 8,
    PICK_CHANGE_ITEM = 9,
    PICK_GROW = 10
};

/* Appearance of an army icon, which follows the presence of the HQ on the map */
enum
{
    ARMY_ICON_ABSENT = 0,
    ARMY_ICON_GROWING = 10,
    ARMY_ICON_SHOWN = 20,
    ARMY_ICON_SHRINKING = 30
};

/* Sprite and palette data of the editor item panel and its mode label. */
extern u8 gEditorItemPanelSprite[];
extern u8 gEditorModeLabelSprite[];
extern u8 gEditorItemPanelPalette[];

/* Labels and pictures of the editor item panel. */
extern u8 gEditorRemainingLabelSprite[];
extern u8 gEditorMapPlayableLabelSprite[];
extern u16 gEditorMapPlayableLabelColors[];
extern u8 gEditorSelectionFrameSprite;

/* Tiles of the editor interface. */
extern u8 gEditorRemainingLabelTiles;
extern u8 gEditorUnitModeLabelTiles;
extern u8 gEditorTerrainModeLabelTiles;
extern u8 gEditorLabelTiles;
extern u8 gEditorCursorYLabelTiles;
extern u8 gEditorCursorXLabelTiles;
extern u8 gEditorSelectionFrameTiles;
extern u8 gEditorUpArrowTile;
extern u8 gEditorDownArrowTile;
extern u8 gEditorMapPlayableLabelTiles;
extern u8 gEditorSpecialUnitItemLabelTiles;

/* Terrain picture tiles and sprite slots of the editor item panel. */
extern u8 gPropertyPictureLowerTiles[];
extern u8 gTerrainPictureTiles2[];
extern u8 gBlankSpriteTiles[];
extern s32 gEditorTerrainPictureTileNumbers[];
extern s32 gEditorTerrainPictureSprites[];

/* Unit picture tiles and sprite slots of the editor item panel. */
extern s32 gEditorUnitPictureTileNumbers[];
extern s32 gEditorUnitPictureSprites[];

/* Name sprites of the editor item panel. */
extern s32 *gEditorTerrainNameSprites[];
extern s32 *gEditorUnitNameSprites[];

/* Property count panel. */
extern u8 gEditorCountedPropertyPictures[];
extern u8 gEditorCountedProperties[];
extern u8 gEditorPropertyCountLabelSprite[];

/* Army icons of the editor item panel. */
extern u8 gEditorArmyIconDelays[];
extern u16 gArmyHqTerrains[];
extern s8 gEditorArmyIconXOffsets[];
extern s8 gEditorArmyIconYOffsets[];

struct EditorArmyIconSprites
{
    s32 *sprites[4];
};

extern const struct EditorArmyIconSprites gEditorArmyIconSprites;

/* Pictures of the fill menu. */
extern u16 gFillMenuTerrains[];
extern u8 gFillMenuTerrainPictures[];

/* Editor menu and file menu icons. */
extern u8 gEditorMenuIconSprite1;
extern u8 gEditorMenuIconSprite2;
extern u8 gEditorMenuIconSprite3;
extern u8 gEditorMenuIconTiles1;
extern u8 gEditorMenuIconTiles2;
extern u8 gEditorMenuIconTiles3;
extern u8 gEditorMenuIconPalette;
extern u8 gFileMenuIconTiles1;
extern u8 gFileMenuIconTiles2;
extern u8 gFileMenuIconTiles3;

/* Cursor coordinate panel. */
extern u8 gEditorCoordinatePanelSprite;
extern u8 gEditorCoordinatePanelTaskScript;
extern u8 gEditorCursorXLabelSprite;
extern u8 gEditorCursorYLabelSprite;

/* Screen darkening scripts. */
extern u8 gEditorScreenDarkeningTaskScript;
extern u8 gEditorScreenUndarkeningTaskScript;

/*
 * Moves and draws the map editor panel showing the selected terrain or unit, switching sides to
 * stay clear of the cursor, with its zoom effect, name, army icons, counter and labels.
 */
void UpdateEditorItemPanel(void)
{
    s32 x; /* column of the cursor on the screen, then position of the panel in pixels */
    s32 y;
    s32 step; /* also the angle of the picture, in degrees: a second variable does not match */
    s32 reload;
    s32 isUnit;

    x = gMapEditor->cursorX - ((s16)gMap->scrollX >> 4);
    reload = 1;
    switch (gMapEditor->panelHeightState)
    {
    case PANEL_LOWERED:
        return;
    case PANEL_LOWERING:
        gMapEditor->panelSpeedY += 2;
        if (gMapEditor->panelSpeedY >= PANEL_MAX_SPEED)
            gMapEditor->panelSpeedY = PANEL_MAX_SPEED;
        gMapEditor->panelY += gMapEditor->panelSpeedY;
        if (gMapEditor->panelY >= PANEL_LOWERED_Y)
        {
            gMapEditor->panelY = PANEL_LOWERED_Y;
            gMapEditor->panelHeightState = PANEL_LOWERED;
        }
        reload = 0;
        break;
    case PANEL_RAISING:
        gMapEditor->panelSpeedY += 1;
        if (gMapEditor->panelSpeedY >= PANEL_MAX_SPEED)
            gMapEditor->panelSpeedY = PANEL_MAX_SPEED;
        gMapEditor->panelY -= gMapEditor->panelSpeedY;
        if (gMapEditor->panelY <= PANEL_RAISED_Y)
        {
            gMapEditor->panelY = PANEL_RAISED_Y;
            gMapEditor->panelHeightState = PANEL_RAISED;
        }
        break;
    }
    switch (gMapEditor->panelSideState)
    {
    case PANEL_LEAVE_RIGHT:
        step = (PIXELS(280) - gMapEditor->panelX) >> 3;
        gMapEditor->panelX += step;
        if (gMapEditor->panelX >= PIXELS(SCREEN_WIDTH))
        {
            gMapEditor->panelX = PIXELS(-40);
            gMapEditor->panelSideState = PANEL_ENTER_LEFT;
        }
        break;
    case PANEL_ENTER_LEFT:
        step = (PIXELS(10) - gMapEditor->panelX) >> 3;
        gMapEditor->panelX += step;
        if (gMapEditor->panelX >= 0)
        {
            gMapEditor->panelX = 0;
            gMapEditor->panelSideState = PANEL_SHOWN_LEFT;
        }
        break;
    case PANEL_START:
    case PANEL_SHOWN_LEFT:
        if (x <= 6)
        {
            gMapEditor->panelSide = 1;
            gMapEditor->panelSideState = PANEL_LEAVE_LEFT;
        }
        break;
    case PANEL_LEAVE_LEFT:
        step = (PIXELS(-60) - gMapEditor->panelX) >> 3;
        gMapEditor->panelX += step;
        if (gMapEditor->panelX < PIXELS(-40))
        {
            gMapEditor->panelX = PIXELS(282);
            gMapEditor->panelSideState = PANEL_ENTER_RIGHT;
        }
        break;
    case PANEL_ENTER_RIGHT:
        step = (PIXELS(180) - gMapEditor->panelX) >> 3;
        gMapEditor->panelX += step;
        if (gMapEditor->panelX <= PIXELS(202))
        {
            gMapEditor->panelX = PIXELS(202);
            gMapEditor->panelSideState = PANEL_SHOWN_RIGHT;
        }
        break;
    case PANEL_SHOWN_RIGHT:
        if (x > 7)
        {
            gMapEditor->panelSide = 0;
            gMapEditor->panelSideState = PANEL_LEAVE_RIGHT;
        }
        break;
    }
    x = gMapEditor->panelX >> 4;
    isUnit = gMapEditor->itemKind != ITEM_TERRAIN;
    if (!isUnit)
    {
        if (!(gMapEditor->flags & EDITOR_PANEL_HIDDEN))
            DrawEditorTerrainName(0, x + 7, gMapEditor->panelY + 38, gMapEditor->selectedTerrain, 0, reload);
        y = gMapEditor->panelY;
        if (TERRAIN_TYPE(gMapEditor->selectedTerrain) == TERRAIN_HQ)
            y += 6;
    }
    else
    {
        if (!(gMapEditor->flags & EDITOR_PANEL_HIDDEN))
            DrawEditorUnitName(0, x + 7, gMapEditor->panelY + 38, gMapEditor->selectedUnit, 0, reload);
        y = gMapEditor->panelY;
    }
    if (gMapEditor->isItemPickRequested)
    {
        switch (gMapEditor->itemPickState)
        {
        case PICK_START:
            gMapEditor->itemPickTimer = 10;
            gMapEditor->itemPickState = PICK_WAIT;
            gMapEditor->itemPickScale = 0;
            break;
        case PICK_CHANGE_ITEM:
            PickEditorItemAtCursor();
            /* fall through */
        case PICK_WAIT:
            gMapEditor->itemPickState++;
            /* fall through */
        case PICK_GROW:
            gMapEditor->itemPickScale += 0x20;
            if (gMapEditor->itemPickScale >= FULL_SCALE)
                gMapEditor->itemPickScale = FULL_SCALE;
            step = (FULL_SCALE - gMapEditor->itemPickScale) >> 4;
            ((void (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(
                0, (s16)(GetCos(step) * 4 / gMapEditor->itemPickScale), -(GetSin(step) * 4) / 256,
                (s16)(GetSin(step) * 4 / gMapEditor->itemPickScale), GetCos(step) / 64);
            gMapEditor->itemPickTimer--;
            if (gMapEditor->itemPickTimer < 0)
            {
                gMapEditor->itemPickState = PICK_START;
                gMapEditor->isItemPickRequested = FALSE;
            }
            break;
        }
        if (!(gMapEditor->flags & EDITOR_PANEL_HIDDEN))
        {
            if (!isUnit)
                DrawEditorTerrainPicture(0, x + 11, y, gMapEditor->selectedTerrain, 1, 0, reload);
            else
                DrawEditorUnitPicture(0, x + 11, y, gMapEditor->selectedUnit, 1, 0, reload);
        }
    }
    else
    {
        if (!(gMapEditor->flags & EDITOR_PANEL_HIDDEN))
        {
            if (!isUnit)
                DrawEditorTerrainPicture(0, x + 11, y, gMapEditor->selectedTerrain,
                                         gMapEditor->isPanelPictureScaled, 0, reload);
            else
                DrawEditorUnitPicture(0, x + 11, y, gMapEditor->selectedUnit,
                                      gMapEditor->isPanelPictureScaled, 0, reload);
        }
    }
    UpdateEditorArmyIcons(x, y);
    if (gMapEditor->panelY < SCREEN_HEIGHT)
    {
        UpdateEditorMapPlayableLabel(x, 38);
        if (!(gMapEditor->flags & EDITOR_PANEL_HIDDEN))
        {
            UpdateEditorRemainingCount(x, gMapEditor->panelY - 10);
            DrawSprite((x + 2) & SPRITE_X_MASK, (gMapEditor->panelY - 1) & SPRITE_Y_MASK,
                       gEditorModeLabelSprite, SPRITE_PALETTE(LABEL_PALETTE));
            DrawSprite(x & SPRITE_X_MASK, gMapEditor->panelY, gEditorItemPanelSprite,
                       SPRITE_PALETTE(ITEM_PANEL_PALETTE));
        }
        if (gMapEditor->editorMode != 4)
            LoadPalette(gEditorItemPanelPalette, SPRITE_PALETTE_OFFSET(ITEM_PANEL_PALETTE), PALETTE_SIZE);
    }
}

/*
 * Slides and draws, at height y, the label showing how many more properties (out of 60) or units
 * of the current army (out of 50) can be placed; the first argument is unused.
 */
void UpdateEditorRemainingCount(s32 unused, s32 y)
{
    s32 x;
    s32 delta;
    s32 current;

    y &= SPRITE_Y_MASK;
    switch (gMapEditor->remainingLabelState)
    {
    case SLIDE_START_RIGHT:
        if (gMapEditor->itemKind == ITEM_TERRAIN)
        {
            if (GetPropertyKind(gMapEditor->selectedTerrain) == 0)
                return;
        }
        else if (gMapEditor->selectedUnit == SPECIAL_ITEM)
            return;
        gMapEditor->remainingLabelState = gMapEditor->panelSide ? SLIDE_IN_RIGHT : SLIDE_START_LEFT;
        gMapEditor->remainingLabelX = PIXELS(280);
        break;
    case SLIDE_IN_RIGHT:
        current = gMapEditor->remainingLabelX;
        delta = PIXELS(190);
        delta -= current;
        gMapEditor->remainingLabelX += delta >> 3;
        if (gMapEditor->remainingLabelX <= PIXELS(204))
        {
            gMapEditor->remainingLabelX = PIXELS(204);
            gMapEditor->remainingLabelState = SLIDE_SHOWN_RIGHT;
        }
        break;
    case SLIDE_SHOWN_RIGHT:
        if (gMapEditor->itemKind == ITEM_TERRAIN)
        {
            if (gMapEditor->panelSide == 0 || GetPropertyKind(gMapEditor->selectedTerrain) == 0)
                gMapEditor->remainingLabelState = SLIDE_OUT_RIGHT;
        }
        else
        {
            if (gMapEditor->panelSide == 0 || gMapEditor->selectedUnit == SPECIAL_ITEM)
                gMapEditor->remainingLabelState = SLIDE_OUT_RIGHT;
        }
        break;
    case SLIDE_OUT_RIGHT:
        delta = gMapEditor->remainingLabelX;
        gMapEditor->remainingLabelX += (PIXELS(280) - delta) >> 3;
        if (gMapEditor->remainingLabelX >= PIXELS(270))
        {
            gMapEditor->remainingLabelX = PIXELS(270);
            gMapEditor->remainingLabelState = gMapEditor->panelSide ? SLIDE_START_RIGHT : SLIDE_START_LEFT;
        }
        break;
    }

    switch (gMapEditor->remainingLabelState)
    {
    case SLIDE_START_LEFT:
        if (gMapEditor->itemKind == ITEM_TERRAIN)
        {
            if (GetPropertyKind(gMapEditor->selectedTerrain) == 0)
                return;
        }
        else if (gMapEditor->selectedUnit == SPECIAL_ITEM)
            return;
        gMapEditor->remainingLabelState = gMapEditor->panelSide ? SLIDE_START_RIGHT : SLIDE_IN_LEFT;
        gMapEditor->remainingLabelX = PIXELS(-40);
        break;
    case SLIDE_IN_LEFT:
        current = gMapEditor->remainingLabelX;
        delta = PIXELS(50);
        delta -= current;
        gMapEditor->remainingLabelX += delta >> 3;
        if (gMapEditor->remainingLabelX >= PIXELS(12))
        {
            gMapEditor->remainingLabelX = PIXELS(12);
            gMapEditor->remainingLabelState = SLIDE_SHOWN_LEFT;
        }
        break;
    case SLIDE_SHOWN_LEFT:
        if (gMapEditor->itemKind == ITEM_TERRAIN)
        {
            if (gMapEditor->panelSide != 0 || GetPropertyKind(gMapEditor->selectedTerrain) == 0)
                gMapEditor->remainingLabelState = SLIDE_OUT_LEFT;
        }
        else
        {
            if (gMapEditor->panelSide != 0 || gMapEditor->selectedUnit == SPECIAL_ITEM)
                gMapEditor->remainingLabelState = SLIDE_OUT_LEFT;
        }
        break;
    case SLIDE_OUT_LEFT:
        current = gMapEditor->remainingLabelX;
        delta = PIXELS(-50);
        delta -= current;
        gMapEditor->remainingLabelX += delta >> 3;
        if (gMapEditor->remainingLabelX <= PIXELS(-40))
        {
            gMapEditor->remainingLabelX = PIXELS(-40);
            gMapEditor->remainingLabelState = gMapEditor->panelSide ? SLIDE_START_RIGHT : SLIDE_START_LEFT;
        }
        break;
    }

    x = gMapEditor->remainingLabelX >> 4;
    DrawSprite(x & SPRITE_X_MASK, y, gEditorRemainingLabelSprite, SPRITE_PALETTE(LABEL_PALETTE));
    if (gMapEditor->itemKind == ITEM_TERRAIN)
        ((s32 (*)(u16, u16, s32))DrawNumberSecondFont)((x + 26) & SPRITE_X_MASK, y,
                                                       MAX_PROPERTIES - gMapEditor->placedCounts[0]);
    else
        /* gMapEditor->placedCounts[gMapEditor->unitArmy], in the form needed to match */
        ((s32 (*)(u16, u16, s32))DrawNumberSecondFont)(
            (x + 26) & SPRITE_X_MASK, y,
            MAX_ARMY_UNITS
                - ((struct MapEditor *)((s8 *)gMapEditor + gMapEditor->unitArmy))->placedCounts[0]);
}

/*
 * Slides and draws, at height y, the shimmering label shown only while the designed map is
 * playable; the first argument is unused.
 */
void UpdateEditorMapPlayableLabel(s32 unused, s32 y)
{
    s32 step;
    s32 frame;

    y &= SPRITE_Y_MASK;

    switch (gMapEditor->playableLabelState)
    {
    case SLIDE_START_RIGHT:
        if (!IsDesignMapPlayable())
            return;
        gMapEditor->playableLabelState = gMapEditor->panelSide ? SLIDE_IN_RIGHT : SLIDE_START_LEFT;
        gMapEditor->playableLabelX = PIXELS(280);
        break;
    case SLIDE_IN_RIGHT:
        step = (PIXELS(180) - gMapEditor->playableLabelX) >> 3;
        gMapEditor->playableLabelX += step;
        if (gMapEditor->playableLabelX <= PIXELS(214))
        {
            gMapEditor->playableLabelX = PIXELS(214);
            gMapEditor->playableLabelState = SLIDE_SHOWN_RIGHT;
        }
        break;
    case SLIDE_SHOWN_RIGHT:
        if (!IsDesignMapPlayable() || gMapEditor->panelSide == 0 || gMapEditor->editorMode != EDITOR_MODE_MAP)
            gMapEditor->playableLabelState = SLIDE_OUT_RIGHT;
        break;
    case SLIDE_OUT_RIGHT:
        step = (PIXELS(298) - gMapEditor->playableLabelX) >> 3;
        gMapEditor->playableLabelX += step;
        if (gMapEditor->playableLabelX >= PIXELS(270))
        {
            gMapEditor->playableLabelX = PIXELS(270);
            if (!IsDesignMapPlayable())
                return;
            if (gMapEditor->editorMode == EDITOR_MODE_MAP)
                gMapEditor->playableLabelState = gMapEditor->panelSide ? SLIDE_START_RIGHT : SLIDE_START_LEFT;
        }
        break;
    }

    switch (gMapEditor->playableLabelState)
    {
    case SLIDE_START_LEFT:
        if (!IsDesignMapPlayable())
            return;
        gMapEditor->playableLabelState = gMapEditor->panelSide ? SLIDE_START_RIGHT : SLIDE_IN_LEFT;
        gMapEditor->playableLabelX = PIXELS(-40);
        break;
    case SLIDE_IN_LEFT:
        step = (PIXELS(60) - gMapEditor->playableLabelX) >> 3;
        gMapEditor->playableLabelX += step;
        if (gMapEditor->playableLabelX >= PIXELS(26))
        {
            gMapEditor->playableLabelX = PIXELS(26);
            gMapEditor->playableLabelState = SLIDE_SHOWN_LEFT;
        }
        break;
    case SLIDE_SHOWN_LEFT:
        if (!IsDesignMapPlayable() || gMapEditor->panelSide != 0 || gMapEditor->editorMode != EDITOR_MODE_MAP)
            gMapEditor->playableLabelState = SLIDE_OUT_LEFT;
        break;
    case SLIDE_OUT_LEFT:
        step = (PIXELS(-58) - gMapEditor->playableLabelX) >> 3;
        gMapEditor->playableLabelX += step;
        if (gMapEditor->playableLabelX <= PIXELS(-30))
        {
            gMapEditor->playableLabelX = PIXELS(-30);
            if (!IsDesignMapPlayable())
                return;
            if (gMapEditor->editorMode == EDITOR_MODE_MAP)
                gMapEditor->playableLabelState = gMapEditor->panelSide ? SLIDE_START_RIGHT : SLIDE_START_LEFT;
        }
        break;
    }

    DrawSprite((gMapEditor->playableLabelX >> 4) & SPRITE_X_MASK, y, gEditorMapPlayableLabelSprite,
               SPRITE_PALETTE(LABEL_PALETTE));
    frame = (gMapEditor->playableLabelFrame + 1) & 0x3F;
    gMapEditor->playableLabelFrame = frame;
    /* the shimmer: only colour 8 of the label changes */
    LoadPalette(&gEditorMapPlayableLabelColors[frame >> 2],
                SPRITE_PALETTE_OFFSET(LABEL_PALETTE) + 8 * sizeof(u16), sizeof(u16));
}

/*
 * Draws the picture of a terrain in a picture slot (0 = item panel, then the selection strip) and
 * loads its tiles if reload is set. flip mirrors the picture, or picks another matrix with scale.
 */
void DrawEditorTerrainPicture(s32 slot, s32 posX, s32 posY, s32 terrain, s32 scale, s32 flip, s32 reload)
{
    s32 picture;
    s32 type;
    s32 spriteX;

    type = TERRAIN_TYPE(terrain);
    if (type == TERRAIN_HQ)
    {
        switch (terrain)
        {
        case OWNED_TERRAIN(TERRAIN_HQ, 0):
            picture = 4;
            break;
        case OWNED_TERRAIN(TERRAIN_HQ, 1):
            picture = 0;
            break;
        case OWNED_TERRAIN(TERRAIN_HQ, 2):
            picture = 1;
            break;
        case OWNED_TERRAIN(TERRAIN_HQ, 3):
            picture = 2;
            break;
        case OWNED_TERRAIN(TERRAIN_HQ, 4):
            picture = 3;
            break;
        }
        if (reload)
            QueueCopy(picture * PICTURE_SIZE + &gPropertyPictureTiles,
                      SPRITE_TILE_ADDRESS(gEditorTerrainPictureTileNumbers[slot]), PICTURE_SIZE);
    }
    else
    {
        picture = 0;
        switch (type)
        {
        case TERRAIN_CITY:
            picture = 5;
            break;
        case TERRAIN_BASE:
            picture = 12;
            break;
        case TERRAIN_AIRPORT:
            picture = 6;
            break;
        case TERRAIN_PORT:
            picture = 7;
            break;
        }
        if (picture > 0)
        {
            if (reload)
                QueueCopy(picture * PICTURE_SIZE + gPropertyPictureLowerTiles,
                          SPRITE_TILE_ADDRESS(gEditorTerrainPictureTileNumbers[slot]), LOW_PICTURE_SIZE);
        }
        else
        {
            picture = GetBaseTerrainType(terrain) - 1;
            if (reload)
                QueueCopy(picture * PICTURE_SIZE + gTerrainPictureTiles2,
                          SPRITE_TILE_ADDRESS(gEditorTerrainPictureTileNumbers[slot]), LOW_PICTURE_SIZE);
        }
        if (reload)
            QueueCopy(gBlankSpriteTiles,
                      SPRITE_TILE_ADDRESS(gEditorTerrainPictureTileNumbers[slot]) + LOW_PICTURE_SIZE,
                      PICTURE_SIZE - LOW_PICTURE_SIZE);
        posY += 8;
    }
    if (scale)
    {
        s32 x = posX & SPRITE_X_MASK;

        if (flip)
            spriteX = SPRITE_FLIPPED | x;
        else
            spriteX = x;
        posY = (u16)((posY & SPRITE_Y_MASK) | SPRITE_BLENDED | SPRITE_SCALED);
        DrawSprite(spriteX, posY, gEditorTerrainPictureSprites[slot],
                   SPRITE_PALETTE(GetTerrainPalette(terrain)));
    }
    else
    {
        s32 x = posX & SPRITE_X_MASK;

        if (flip)
            spriteX = SPRITE_FLIPPED | x;
        else
            spriteX = x;
        posY = (u16)((posY & SPRITE_Y_MASK) | SPRITE_BLENDED);
        DrawSprite(spriteX, posY, gEditorTerrainPictureSprites[slot],
                   SPRITE_PALETTE(GetTerrainPalette(terrain)));
    }
}

/*
 * Draws the picture of a unit, in the colours of the current army, or of the special item in a
 * picture slot, and loads its tiles if reload is set. flip mirrors the picture, or picks another
 * matrix with scale.
 */
void DrawEditorUnitPicture(s32 slot, s32 posX, s32 posY, s32 unit, s32 scale, s32 flip, s32 reload)
{
    s32 army;
    s32 x;
    s32 spriteX;
    s32 y;
    s32 spriteY;
    s32 sprite;
    u16 palette;
    s32 unitPalette = UNIT_PALETTE; /* the variable is needed to match */

    army = gMapEditor->unitArmy;
    if (army == 0)
        army = 1;
    unit = UNIT_ITEM_TYPE(unit);
    if (unit != SPECIAL_ITEM)
    {
        if (reload)
            QueueCopy(gArmyUnitTiles[army][unit] * UNIT_PICTURE_SIZE + &gUnitIdleTiles1,
                      SPRITE_TILE_ADDRESS(gEditorUnitPictureTileNumbers[slot]), UNIT_PICTURE_SIZE);
        LoadPalette((gPlayers[army].army - 1) * PALETTE_SIZE + &gArmyPalettes,
                    SPRITE_PALETTE_OFFSET(UNIT_PALETTE), PALETTE_SIZE);
    }
    else
    {
        if (reload)
            QueueCopy(gSpriteGraphicsInfo[SPECIAL_ITEM_PICTURE].data.picture.firstTile * TILE_SIZE
                          + &gSpriteTiles,
                      SPRITE_TILE_ADDRESS(gEditorUnitPictureTileNumbers[slot]),
                      gSpriteGraphicsInfo[SPECIAL_ITEM_PICTURE].data.picture.width
                          * gSpriteGraphicsInfo[SPECIAL_ITEM_PICTURE].data.picture.height * TILE_SIZE);
        LoadPalette(gSpriteGraphicsInfo[SPECIAL_ITEM_PICTURE].data.picture.palette * PALETTE_SIZE
                        + &gSpritePalettes,
                    SPRITE_PALETTE_OFFSET(SPECIAL_ITEM_PALETTE), PALETTE_SIZE);
    }
    posY += 8;
    x = SPRITE_X_MASK & posX;
    if (flip)
        spriteX = SPRITE_FLIPPED | x;
    else
        spriteX = x;
    y = ((posY + 8) & SPRITE_Y_MASK) | SPRITE_BLENDED;
    if (scale)
        spriteY = SPRITE_SCALED | y;
    else
        spriteY = y;
    sprite = gEditorUnitPictureSprites[slot];
    if (unit != SPECIAL_ITEM)
        palette = SPRITE_PALETTE(unitPalette);
    else
        palette = SPRITE_PALETTE(SPECIAL_ITEM_PALETTE);
    DrawSprite(spriteX, spriteY, sprite, palette);
}

/*
 * Draws the name of a terrain in a name slot (0 = item panel, then the selection strip) and loads
 * its tiles if reload is set.
 */
void DrawEditorTerrainName(s32 slot, s32 posX, s32 posY, s32 terrain, s32 scale, s32 reload)
{
    s32 baseTerrain;
    s32 tile;
    u16 x;
    s32 y;
    s32 spriteY;

    baseTerrain = GetBaseTerrainType(terrain);
    if (slot != 0)
        tile = (slot - 1) * TERRAIN_NAME_TILES + TILE_STRIP_TERRAIN_NAMES;
    else
        tile = TILE_PANEL_TERRAIN_NAME;
    if (reload)
        QueueCopy(gTerrainNameAndPaletteOffsets[baseTerrain].nameTile * TILE_SIZE + &gNameLabelTiles2,
                  SPRITE_TILE_ADDRESS(tile), TERRAIN_NAME_TILES * TILE_SIZE);
    x = SPRITE_X_MASK & posX;
    y = (SPRITE_Y_MASK & posY) | SPRITE_BLENDED;
    if (scale)
        spriteY = SPRITE_SCALED | y;
    else
        spriteY = y;
    ((s32 (*)(s32, s32, void *, s32))DrawSprite)(x, spriteY, gEditorTerrainNameSprites[slot],
                                                 SPRITE_PALETTE(NAME_PALETTE));
}

/*
 * Draws the name of a unit, or the label of the special item, in a name slot (0 = item panel, then
 * the selection strip) and loads its tiles if reload is set.
 */
void DrawEditorUnitName(s32 slot, s32 posX, s32 posY, s32 unit, s32 scale, s32 reload)
{
    s32 type;
    u8 *tiles;
    s32 firstTile;
    s32 tile;
    s32 shift;
    s32 y;
    s32 spriteY;

    type = UNIT_ITEM_TYPE(unit);
    if (reload)
    {
        if (slot == 0)
        {
            if (type != SPECIAL_ITEM)
                tiles = gUnitNameTileOffsets[type][0] * TILE_SIZE + &gNameLabelTiles2;
            else
                tiles = &gEditorSpecialUnitItemLabelTiles;
            QueueCopy(tiles, SPRITE_TILE_ADDRESS(TILE_PANEL_UNIT_NAME), UNIT_NAME_TILES * TILE_SIZE);
        }
        else
        {
            firstTile = TILE_STRIP_UNIT_NAMES;
            if (type != SPECIAL_ITEM)
                tiles = gUnitNameTileOffsets[type][0] * TILE_SIZE + &gNameLabelTiles2;
            else
                tiles = &gEditorSpecialUnitItemLabelTiles;
            tile = (slot - 1) * UNIT_NAME_TILES + firstTile;
            QueueCopy(tiles, SPRITE_TILE_ADDRESS(tile), UNIT_NAME_TILES * TILE_SIZE);
        }
    }
    shift = 0;
    if (type != SPECIAL_ITEM)
        shift -= 4;
    posX += shift;
    posX = (u16)(posX & SPRITE_X_MASK);
    y = (SPRITE_Y_MASK & posY) | SPRITE_BLENDED;
    if (scale)
        spriteY = SPRITE_SCALED | y;
    else
        spriteY = y;
    ((s32 (*)(s32, s32, void *, s32))DrawSprite)(posX, spriteY, gEditorUnitNameSprites[slot],
                                                 SPRITE_PALETTE(NAME_PALETTE));
}

/*
 * Draws the selection strip of the map editor in terrain mode: the frame, then the picture and
 * name of each of the 10 ring entries, and starts the arrows when the chosen item is a property.
 */
void DrawEditorTerrainSelection(void)
{
    s32 itemKind;
    s32 index;
    s32 i;
    u16 terrain;
    struct EditorSelectionEntry *entry;

    if (gMapEditor->flags & EDITOR_STRIP_FRAME_SHOWN)
    {
        DrawSprite(120, 140 | SPRITE_BLENDED, &gEditorSelectionFrameSprite, 0);
        if (gMapEditor->modeState == STRIP_WAITS_FOR_CHOICE)
        {
            itemKind = gMapEditor->itemKind;
            index = gMapEditor->firstStripEntry + 3;
            if (itemKind == ITEM_TERRAIN)
                index = gMapEditor->firstStripEntry + 4;
            if (index >= TERRAIN_STRIP_ENTRIES)
                index -= TERRAIN_STRIP_ENTRIES;
            terrain = gEditorSelectionEntries[index].item;
            switch (TERRAIN_TYPE(terrain))
            {
            case TERRAIN_CITY:
            case TERRAIN_HQ:
            case TERRAIN_AIRPORT:
            case TERRAIN_PORT:
            case TERRAIN_BASE:
                if (gMapEditor->arrowsTaskNumber == NO_TASK)
                    StartEditorSelectionArrows();
                break;
            }
        }
        else
        {
            StopEditorSelectionArrows();
        }
    }
    index = gMapEditor->firstStripEntry;
    for (i = 0; i < TERRAIN_STRIP_ENTRIES; i++)
    {
        entry = &gEditorSelectionEntries[index];
        index++;
        if (index >= TERRAIN_STRIP_ENTRIES)
            index -= TERRAIN_STRIP_ENTRIES;
        if (entry->flags & ENTRY_USED)
        {
            if (!(entry->flags & ENTRY_NAME_HIDDEN))
                DrawEditorTerrainName(entry->spriteSlot + 1, (entry->x >> 8) - 4, (entry->y >> 8) + 33,
                                      (u16)entry->item, entry->flags & ENTRY_NAME_SCALED,
                                      entry->flags & ENTRY_RELOAD_TILES);
            if (!(entry->flags & ENTRY_PICTURE_HIDDEN))
                DrawEditorTerrainPicture(entry->spriteSlot + 1, entry->x >> 8, entry->y >> 8,
                                         (u16)entry->item, entry->flags & ENTRY_PICTURE_SCALED,
                                         entry->flags & ENTRY_PICTURE_FLIPPED,
                                         entry->flags & ENTRY_RELOAD_TILES);
            entry->flags &= ~ENTRY_RELOAD_TILES;
        }
    }
}

/*
 * Draws the selection strip of the map editor in unit mode: the frame, then the picture and name
 * of each of the 8 ring entries, with the arrows unless the special item is chosen.
 */
void DrawEditorUnitSelection(void)
{
    s32 index;
    s32 i;
    struct EditorSelectionEntry *entry;

    if (gMapEditor->flags & EDITOR_STRIP_FRAME_SHOWN)
    {
        DrawSprite(120, 140 | SPRITE_BLENDED, &gEditorSelectionFrameSprite, 0);
        if (gMapEditor->modeState == STRIP_WAITS_FOR_CHOICE)
        {
            index = gMapEditor->firstStripEntry + 3;
            if (index >= UNIT_STRIP_ENTRIES)
                index = gMapEditor->firstStripEntry + 3 - UNIT_STRIP_ENTRIES;
            if ((u16)gEditorSelectionEntries[index].item != SPECIAL_ITEM)
            {
                if (gMapEditor->arrowsTaskNumber == NO_TASK)
                    StartEditorSelectionArrows();
            }
            else
            {
                StopEditorSelectionArrows();
            }
        }
    }
    index = gMapEditor->firstStripEntry;
    for (i = 0; i < UNIT_STRIP_ENTRIES; i++)
    {
        entry = &gEditorSelectionEntries[index];
        index++;
        if (index >= UNIT_STRIP_ENTRIES)
            index -= UNIT_STRIP_ENTRIES;
        if (entry->flags & ENTRY_USED)
        {
            if (!(entry->flags & ENTRY_NAME_HIDDEN))
                DrawEditorUnitName(entry->spriteSlot + 1, (entry->x >> 8) - 4, (entry->y >> 8) + 33,
                                   (u16)entry->item, entry->flags & ENTRY_NAME_SCALED,
                                   entry->flags & ENTRY_RELOAD_TILES);
            if (!(entry->flags & ENTRY_PICTURE_HIDDEN))
                DrawEditorUnitPicture(entry->spriteSlot + 1, entry->x >> 8, entry->y >> 8, (u16)entry->item,
                                      entry->flags & ENTRY_PICTURE_SCALED,
                                      entry->flags & ENTRY_PICTURE_FLIPPED,
                                      entry->flags & ENTRY_RELOAD_TILES);
            entry->flags &= ~ENTRY_RELOAD_TILES;
        }
    }
}

/*
 * Loads the tiles of the four small army icons (sprite pictures 0 to 3) and their palette for the
 * editor panel.
 */
void LoadEditorArmyIcons(void)
{
    LoadSpritePicture(TILE_ARMY_ICONS, 0);
    LoadSpritePicture(TILE_ARMY_ICONS + 4, 1);
    LoadSpritePicture(TILE_ARMY_ICONS + 8, 2);
    LoadSpritePicture(TILE_ARMY_ICONS + 12, 3);
    LoadPalette(gSpriteGraphicsInfo[0].data.picture.palette * PALETTE_SIZE + &gSpritePalettes,
                SPRITE_PALETTE_OFFSET(ARMY_ICON_PALETTE), PALETTE_SIZE);
}

/* Loads the sprite palettes used by the army icons and the terrain pictures of the map editor. */
void LoadEditorItemPalettes(void)
{
    LoadPalette(gSpriteGraphicsInfo[0].data.picture.palette * PALETTE_SIZE + &gSpritePalettes,
                SPRITE_PALETTE_OFFSET(ARMY_ICON_PALETTE), PALETTE_SIZE);
    LoadPalette(&gTerrainPicturePalettes, SPRITE_PALETTE_OFFSET(7), PALETTE_SIZE);
    LoadPalette(&gTerrainPicturePalettes + 1 * PALETTE_SIZE, SPRITE_PALETTE_OFFSET(6), PALETTE_SIZE);
    LoadPalette(&gTerrainPicturePalettes + 2 * PALETTE_SIZE, SPRITE_PALETTE_OFFSET(14), PALETTE_SIZE);
    LoadPalette(&gTerrainPicturePalettes + 3 * PALETTE_SIZE, SPRITE_PALETTE_OFFSET(15), PALETTE_SIZE);
}

/*
 * Loads again the sprite tiles of the editor item panel, its terrain or unit mode label, the
 * remaining count label and the X and Y labels.
 */
void ReloadEditorPanelTiles(void)
{
    u8 *tiles;

    QueueCopy(&gEditorItemPanelTiles, SPRITE_TILE_ADDRESS(TILE_ITEM_PANEL), 35 * TILE_SIZE);
    QueueCopy(&gEditorLabelTiles, SPRITE_TILE_ADDRESS(0x2CD), 16 * TILE_SIZE);
    tiles = gMapEditor->itemKind == ITEM_TERRAIN ? &gEditorTerrainModeLabelTiles : &gEditorUnitModeLabelTiles;
    QueueCopy(tiles, SPRITE_TILE_ADDRESS(TILE_MODE_LABEL), 4 * TILE_SIZE);
    QueueCopy(&gEditorRemainingLabelTiles, SPRITE_TILE_ADDRESS(TILE_REMAINING_LABEL), 4 * TILE_SIZE);
    QueueCopy(&gEditorCursorYLabelTiles, SPRITE_TILE_ADDRESS(TILE_CURSOR_Y_LABEL), 2 * TILE_SIZE);
    QueueCopy(&gEditorCursorXLabelTiles, SPRITE_TILE_ADDRESS(TILE_CURSOR_X_LABEL), 2 * TILE_SIZE);
}

/*
 * Loads all the interface sprite tiles of the map editor: item panel, labels, selection frame,
 * arrows and the label for a playable map.
 */
void LoadEditorSpriteTiles(void)
{
    u8 *tiles;

    QueueCopy(&gEditorItemPanelTiles, SPRITE_TILE_ADDRESS(TILE_ITEM_PANEL), 35 * TILE_SIZE);
    tiles = gMapEditor->itemKind == ITEM_TERRAIN ? &gEditorTerrainModeLabelTiles : &gEditorUnitModeLabelTiles;
    QueueCopy(tiles, SPRITE_TILE_ADDRESS(TILE_MODE_LABEL), 4 * TILE_SIZE);
    QueueCopy(&gEditorSelectionFrameTiles, SPRITE_TILE_ADDRESS(TILE_SELECTION_FRAME), 16 * TILE_SIZE);
    QueueCopy(&gEditorUpArrowTile, SPRITE_TILE_ADDRESS(TILE_UP_ARROW), TILE_SIZE);
    QueueCopy(&gEditorDownArrowTile, SPRITE_TILE_ADDRESS(TILE_DOWN_ARROW), TILE_SIZE);
    QueueCopy(&gEditorRemainingLabelTiles, SPRITE_TILE_ADDRESS(TILE_REMAINING_LABEL), 4 * TILE_SIZE);
    QueueCopy(&gEditorCursorYLabelTiles, SPRITE_TILE_ADDRESS(TILE_CURSOR_Y_LABEL), 2 * TILE_SIZE);
    QueueCopy(&gEditorCursorXLabelTiles, SPRITE_TILE_ADDRESS(TILE_CURSOR_X_LABEL), 2 * TILE_SIZE);
    QueueCopy(&gEditorLabelTiles, SPRITE_TILE_ADDRESS(0x2CD), 16 * TILE_SIZE);
    QueueCopy(&gEditorMapPlayableLabelTiles, SPRITE_TILE_ADDRESS(TILE_PLAYABLE_LABEL), 12 * TILE_SIZE);
}

/* Loads the palettes, army icons and interface sprite tiles of the map editor. */
void LoadEditorGraphics(void)
{
    LoadEditorItemPalettes();
    LoadEditorArmyIcons();
    LoadEditorSpriteTiles();
}

/*
 * Updates the item panel of the map editor, then draws the terrain or unit selection strip unless
 * it is hidden.
 */
void UpdateEditorDisplay(void)
{
    UpdateEditorItemPanel();
    if (!(gMapEditor->flags & EDITOR_STRIP_HIDDEN))
    {
        if (gMapEditor->itemKind == ITEM_TERRAIN)
        {
            DrawEditorTerrainSelection();
            return;
        }
        DrawEditorUnitSelection();
    }
}

/*
 * Draws a grid of 5 rows (owners) by 4 columns (property types) of property pictures, each with
 * its number on the map.
 */
void DrawEditorPropertyCounts(void)
{
    u16 terrains[5 * 4];
    s32 column;
    s32 row;
    s32 i;
    s32 x;
    s32 y;
    s32 terrain;
    s32 slot;

    CopyMemory_StringMemory(terrains, gEditorCountedProperties, sizeof(terrains));
    DrawSprite(gMapEditor->submenuLabelX, gMapEditor->submenuLabelY, gEditorPropertyCountLabelSprite,
               SPRITE_PALETTE(LABEL_PALETTE));
    y = 19;
    i = 0;
    for (row = 0; row < 5; row++)
    {
        x = 76;
        for (column = 0; column < 4; column = slot)
        {
            terrain = terrains[i];
            ((void (*)(s32, u16, u32))DrawNumberSecondFont)(
                (x + 8) & SPRITE_X_MASK, (y + 18) | SPRITE_BLENDED, CountPropertiesOfType(terrain));
            /* slot 0 is the picture of the item panel */
            DrawSprite(x & SPRITE_X_MASK, y | SPRITE_BLENDED, gEditorTerrainPictureSprites[slot = column + 1],
                       SPRITE_PALETTE(GetTerrainPalette(terrain)));
            x += 20;
            i++;
        }
        y += 25;
    }
}

/* Draws the window for the property counts and loads the four property pictures shown in it. */
void OpenEditorPropertyCountWindow(void)
{
    u8 pictures[4];
    s32 i;
    u8 *tiles;

    CopyMemory_StringMemory(pictures, gEditorCountedPropertyPictures, sizeof(pictures));
    DrawWindow(9, 2, 11, 17);
    RequestBgTilemapUpdate(2);
    for (i = 0; i < 4; i++)
    {
        tiles = gPropertyPictureLowerTiles + pictures[i] * PICTURE_SIZE;
        QueueCopy(tiles, SPRITE_TILE_ADDRESS(gEditorTerrainPictureTileNumbers[i + 1]), LOW_PICTURE_SIZE);
        QueueCopy(gBlankSpriteTiles,
                  SPRITE_TILE_ADDRESS(gEditorTerrainPictureTileNumbers[i + 1]) + LOW_PICTURE_SIZE,
                  PICTURE_SIZE - LOW_PICTURE_SIZE);
    }
}

/* Makes the four army icons slide in again, on the side where the panel is. */
void ResetEditorArmyIconSlides(void)
{
    gMapEditor->armyIconStates[0] = SLIDE_START_RIGHT;
    gMapEditor->armyIconStates[1] = SLIDE_START_RIGHT;
    gMapEditor->armyIconStates[2] = SLIDE_START_RIGHT;
    gMapEditor->armyIconStates[3] = SLIDE_START_RIGHT;
}

/* Makes the four army icons slide in from the left edge. */
void StartEditorArmyIconSlidesFromLeft(void)
{
    gMapEditor->armyIconStates[0] = SLIDE_START_LEFT;
    gMapEditor->armyIconStates[1] = SLIDE_START_LEFT;
    gMapEditor->armyIconStates[2] = SLIDE_START_LEFT;
    gMapEditor->armyIconStates[3] = SLIDE_START_LEFT;
}

/*
 * Updates and draws the four army icons of the editor panel. The position of the panel is passed
 * on, but the called function does not use it.
 */
void UpdateEditorArmyIcons(s32 panelX, s32 panelY)
{
    ((void (*)(s32, s32, s32))UpdateEditorArmyIconSlide)(0, panelX, panelY);
    ((void (*)(s32, s32, s32))UpdateEditorArmyIconSlide)(1, panelX, panelY);
    ((void (*)(s32, s32, s32))UpdateEditorArmyIconSlide)(2, panelX, panelY);
    ((void (*)(s32, s32, s32))UpdateEditorArmyIconSlide)(3, panelX, panelY);
}

/*
 * Slides the icon of the given army in or out on the side of the panel, after a delay specific to
 * each icon, then draws it.
 */
void UpdateEditorArmyIconSlide(s32 icon)
{
    u8 delays[8]; /* 4 for the right side, then 4 for the left side */

    CopyMemory_StringMemory(delays, gEditorArmyIconDelays, sizeof(delays));

    switch (gMapEditor->armyIconStates[icon])
    {
    case SLIDE_START_RIGHT:
        gMapEditor->armyIconStates[icon] = (gMapEditor->panelSide != 0) ? SLIDE_IN_RIGHT : SLIDE_START_LEFT;
        gMapEditor->armyIconX[icon] = PIXELS(280);
        gMapEditor->armyIconDelays[icon] = delays[(gMapEditor->panelSide == 0) ? icon + 4 : icon];
        break;
    case SLIDE_IN_RIGHT:
        if (--gMapEditor->armyIconDelays[icon] <= 0)
        {
            gMapEditor->armyIconX[icon] =
                gMapEditor->armyIconX[icon] + ((PIXELS(190) - gMapEditor->armyIconX[icon]) >> 3);
            if (gMapEditor->armyIconX[icon] <= PIXELS(204))
            {
                gMapEditor->armyIconX[icon] = PIXELS(204);
                gMapEditor->armyIconStates[icon] = SLIDE_SHOWN_RIGHT;
            }
        }
        break;
    case SLIDE_SHOWN_RIGHT:
        if (gMapEditor->panelSide == 0 || gMapEditor->editorMode != EDITOR_MODE_MAP)
            gMapEditor->armyIconStates[icon] = SLIDE_OUT_RIGHT;
        break;
    case SLIDE_OUT_RIGHT:
        gMapEditor->armyIconX[icon] =
            gMapEditor->armyIconX[icon] + ((PIXELS(280) - gMapEditor->armyIconX[icon]) >> 3);
        if (gMapEditor->armyIconX[icon] >= PIXELS(270))
        {
            gMapEditor->armyIconX[icon] = PIXELS(270);
            if (gMapEditor->editorMode == EDITOR_MODE_MAP)
                gMapEditor->armyIconStates[icon] =
                    (gMapEditor->panelSide == 0) ? SLIDE_START_LEFT : SLIDE_START_RIGHT;
        }
        break;
    }

    switch (gMapEditor->armyIconStates[icon])
    {
    case SLIDE_START_LEFT:
        gMapEditor->armyIconStates[icon] = (gMapEditor->panelSide == 0) ? SLIDE_IN_LEFT : SLIDE_START_RIGHT;
        gMapEditor->armyIconX[icon] = PIXELS(-40);
        gMapEditor->armyIconDelays[icon] = delays[(gMapEditor->panelSide == 0) ? icon + 4 : icon];
        break;
    case SLIDE_IN_LEFT:
        if (--gMapEditor->armyIconDelays[icon] <= 0)
        {
            gMapEditor->armyIconX[icon] =
                gMapEditor->armyIconX[icon] + ((PIXELS(20) - gMapEditor->armyIconX[icon]) >> 3);
            if (gMapEditor->armyIconX[icon] >= PIXELS(2))
            {
                gMapEditor->armyIconX[icon] = PIXELS(2);
                gMapEditor->armyIconStates[icon] = SLIDE_SHOWN_LEFT;
            }
        }
        break;
    case SLIDE_SHOWN_LEFT:
        if (gMapEditor->panelSide != 0 || gMapEditor->editorMode != EDITOR_MODE_MAP)
            gMapEditor->armyIconStates[icon] = SLIDE_OUT_LEFT;
        break;
    case SLIDE_OUT_LEFT:
        gMapEditor->armyIconX[icon] =
            gMapEditor->armyIconX[icon] + ((PIXELS(-58) - gMapEditor->armyIconX[icon]) >> 3);
        if (gMapEditor->armyIconX[icon] <= PIXELS(-40))
        {
            gMapEditor->armyIconX[icon] = PIXELS(-40);
            if (gMapEditor->editorMode == EDITOR_MODE_MAP)
                gMapEditor->armyIconStates[icon] =
                    (gMapEditor->panelSide == 0) ? SLIDE_START_LEFT : SLIDE_START_RIGHT;
        }
        break;
    }

    DrawEditorArmyIcon(icon, gMapEditor->armyIconX[icon] >> 4, PANEL_RAISED_Y);
}

/*
 * Draws one of the four army icons at (posX, posY) while the map contains that army's HQ, spinning
 * and growing when it appears, spinning and shrinking when it goes away.
 */
void DrawEditorArmyIcon(s32 icon, s32 posX, s32 posY)
{
    u16 hqTerrains[4];
    struct EditorArmyIconSprites icons;
    s8 xOffsets[4];
    s8 yOffsets[4];
    s32 hqColumn;
    s32 hqRow;
    s32 angle; /* degrees */
    s32 scale;
    s32 spriteFlags;

    CopyMemory_StringMemory(hqTerrains, gArmyHqTerrains, sizeof(hqTerrains));
    icons = gEditorArmyIconSprites;
    CopyMemory_StringMemory(xOffsets, gEditorArmyIconXOffsets, sizeof(xOffsets));
    CopyMemory_StringMemory(yOffsets, gEditorArmyIconYOffsets, sizeof(yOffsets));
    switch (gMapEditor->armyIconAppearances[icon])
    {
    case ARMY_ICON_ABSENT:
        if (GetHqPosition(hqTerrains[icon], &hqColumn, &hqRow) != 0)
        {
            gMapEditor->armyIconAppearances[icon] = ARMY_ICON_GROWING;
            gMapEditor->armyIconScales[icon] = 5;
            gMapEditor->armyIconAngles[icon] = 0;
        }
        break;
    case ARMY_ICON_GROWING:
        angle = gMapEditor->armyIconAngles[icon] - ARMY_ICON_SPIN;
        if (angle < 0)
            angle = gMapEditor->armyIconAngles[icon] + 360 - ARMY_ICON_SPIN;
        gMapEditor->armyIconAngles[icon] = angle;
        scale = gMapEditor->armyIconScales[icon] + 10;
        if (scale >= FULL_SCALE)
        {
            scale = FULL_SCALE;
            gMapEditor->armyIconAppearances[icon] = ARMY_ICON_SHOWN;
            gMapEditor->armyIconAngles[icon] = 0;
        }
        gMapEditor->armyIconScales[icon] = scale;
        break;
    case ARMY_ICON_SHOWN:
        if (GetHqPosition(hqTerrains[icon], &hqColumn, &hqRow) == 0)
        {
            gMapEditor->armyIconAppearances[icon] = ARMY_ICON_SHRINKING;
            gMapEditor->armyIconAngles[icon] = 0;
            gMapEditor->armyIconScales[icon] = FULL_SCALE;
        }
        break;
    case ARMY_ICON_SHRINKING:
        angle = gMapEditor->armyIconAngles[icon] - ARMY_ICON_SPIN;
        if (angle < 0)
            angle = gMapEditor->armyIconAngles[icon] + 360 - ARMY_ICON_SPIN;
        gMapEditor->armyIconAngles[icon] = angle;
        scale = gMapEditor->armyIconScales[icon] - 0x20;
        if (scale <= 0)
        {
            scale = 1;
            gMapEditor->armyIconAppearances[icon] = ARMY_ICON_ABSENT;
        }
        gMapEditor->armyIconScales[icon] = scale;
        break;
    }
    if (gMapEditor->armyIconAppearances[icon] != ARMY_ICON_ABSENT)
    {
        ((void (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(
            icon + 1, (s16)(GetCos(gMapEditor->armyIconAngles[icon]) * 4 / gMapEditor->armyIconScales[icon]),
            (s16)(-(GetSin(gMapEditor->armyIconAngles[icon]) * 4) / gMapEditor->armyIconScales[icon]),
            (s16)(GetSin(gMapEditor->armyIconAngles[icon]) * 4 / gMapEditor->armyIconScales[icon]),
            (s16)(GetCos(gMapEditor->armyIconAngles[icon]) * 4 / gMapEditor->armyIconScales[icon]));
        spriteFlags = SPRITE_SCALED | SPRITE_DOUBLE_SIZE;
        DrawSprite((xOffsets[icon] + posX) & SPRITE_X_MASK,
                   ((yOffsets[icon] + posY) & SPRITE_Y_MASK) | spriteFlags, icons.sprites[icon],
                   SPRITE_PALETTE(ARMY_ICON_PALETTE));
    }
}

/* Draws the column of four terrain pictures beside the choices of the fill menu. */
void DrawFillMenuPictures(void)
{
    u16 terrains[4];
    u16 *nextTerrain;
    s32 i;
    s32 slot;
    s32 x;
    s32 y;
    s32 terrain;

    CopyMemory_StringMemory(terrains, gFillMenuTerrains, sizeof(terrains));
    y = 15;
    i = 0;
    x = 50 << 16; /* the shift is needed to match */
    nextTerrain = terrains;
    for (; i < 4; i = slot)
    {
        terrain = *nextTerrain++;
        /* slot 0 is the picture of the item panel */
        ((void (*)(s32, s16, s32, u16))DrawSprite)(x >> 16, y | SPRITE_BLENDED,
                                                   gEditorTerrainPictureSprites[slot = i + 1],
                                                   SPRITE_PALETTE(GetTerrainPalette(terrain)));
        y += 17;
    }
}

/*
 * Loads the tiles of the four terrain pictures of the fill menu: sea, plain, mountain and wood.
 */
void LoadFillMenuPictures(void)
{
    u8 terrains[4];
    s32 i;
    u8 *tiles;

    CopyMemory_StringMemory(terrains, gFillMenuTerrainPictures, sizeof(terrains));
    for (i = 0; i < 4; i++)
    {
        tiles = gTerrainPictureTiles2 + (terrains[i] - 1) * PICTURE_SIZE;
        QueueCopy(tiles, SPRITE_TILE_ADDRESS(gEditorTerrainPictureTileNumbers[i + 1]), LOW_PICTURE_SIZE);
        QueueCopy(gBlankSpriteTiles,
                  SPRITE_TILE_ADDRESS(gEditorTerrainPictureTileNumbers[i + 1]) + LOW_PICTURE_SIZE,
                  PICTURE_SIZE - LOW_PICTURE_SIZE);
    }
}

/* Draws the three icons beside the choices of the main editor menu. */
void DrawEditorMenuIcons(void)
{
    DrawSprite(24, 24 | SPRITE_BLENDED, &gEditorMenuIconSprite1, SPRITE_PALETTE(LABEL_PALETTE));
    DrawSprite(24, 40 | SPRITE_BLENDED, &gEditorMenuIconSprite2, SPRITE_PALETTE(LABEL_PALETTE));
    DrawSprite(23, 72 | SPRITE_BLENDED, &gEditorMenuIconSprite3, SPRITE_PALETTE(LABEL_PALETTE));
}

/* Loads the tiles and palette of the three icons of the main editor menu. */
void LoadEditorMenuIcons(void)
{
    QueueCopy(&gEditorMenuIconTiles1, SPRITE_TILE_ADDRESS(TILE_MENU_ICON_1), 4 * TILE_SIZE);
    QueueCopy(&gEditorMenuIconTiles2, SPRITE_TILE_ADDRESS(TILE_MENU_ICON_2), 4 * TILE_SIZE);
    QueueCopy(&gEditorMenuIconTiles3, SPRITE_TILE_ADDRESS(TILE_MENU_ICON_3), 4 * TILE_SIZE);
    LoadPalette(&gEditorMenuIconPalette, SPRITE_PALETTE_OFFSET(LABEL_PALETTE), PALETTE_SIZE);
}

/*
 * Draws three icons beside the choices of an editor menu, very likely the file menu, at slightly
 * different heights from those of the main menu.
 */
void DrawFileMenuIcons(void)
{
    DrawSprite(24, 32 | SPRITE_BLENDED, &gEditorMenuIconSprite1, SPRITE_PALETTE(LABEL_PALETTE));
    DrawSprite(24, 48 | SPRITE_BLENDED, &gEditorMenuIconSprite2, SPRITE_PALETTE(LABEL_PALETTE));
    DrawSprite(24, 64 | SPRITE_BLENDED, &gEditorMenuIconSprite3, SPRITE_PALETTE(LABEL_PALETTE));
}

/* Loads the tiles and palette of the three icons of the editor's file menu. */
void LoadFileMenuIcons(void)
{
    QueueCopy(&gFileMenuIconTiles1, SPRITE_TILE_ADDRESS(TILE_MENU_ICON_1), 4 * TILE_SIZE);
    QueueCopy(&gFileMenuIconTiles2, SPRITE_TILE_ADDRESS(TILE_MENU_ICON_2), 4 * TILE_SIZE);
    QueueCopy(&gFileMenuIconTiles3, SPRITE_TILE_ADDRESS(TILE_MENU_ICON_3), 4 * TILE_SIZE);
    LoadPalette(&gEditorMenuIconPalette, SPRITE_PALETTE_OFFSET(LABEL_PALETTE), PALETTE_SIZE);
}

/*
 * Draws the X and Y labels and the cursor cell coordinates, counted from 1, on the same side as
 * the item panel.
 */
void DrawEditorCursorCoordinates(void)
{
    s32 labelX;
    s32 numberX;

    labelX = (gMapEditor->panelSide == 0) ? 2 : 206;
    DrawSprite(labelX, 14, &gEditorCursorXLabelSprite, SPRITE_PALETTE(LABEL_PALETTE));
    DrawSprite(labelX, 24, &gEditorCursorYLabelSprite, SPRITE_PALETTE(LABEL_PALETTE));
    numberX = labelX + 24;
    DrawNumberSecondFont(numberX, 14, gMapEditor->cursorX + 1);
    DrawNumberSecondFont(numberX, 24, gMapEditor->cursorY + 1);
}

/*
 * Slides the small panel at the top of the map editor screen in or out, and once it is fully shown
 * draws it on the left or right side with the cursor coordinates on it.
 */
void UpdateEditorCoordinatePanel(void)
{
    s16 *panelY;
    s32 y;
    s32 x;

    if (gMapEditor->flags & EDITOR_COORDINATES_SHOWN)
    {
        panelY = &gMapEditor->coordinatePanelY;
        y = gMapEditor->coordinatePanelY;
        y = (y < COORDINATE_PANEL_SHOWN_Y) ? y + 1 : COORDINATE_PANEL_SHOWN_Y;
    }
    else
    {
        panelY = &gMapEditor->coordinatePanelY;
        y = gMapEditor->coordinatePanelY;
        y = (y >= COORDINATE_PANEL_HIDDEN_Y) ? y - 1 : COORDINATE_PANEL_HIDDEN_Y;
    }
    *panelY = y;
    if (y > COORDINATE_PANEL_SHOWN_Y - 1)
    {
        x = (gMapEditor->panelSide == 0) ? 32 : 208;
        DrawSprite(x, (u8)gMapEditor->coordinatePanelY, &gEditorCoordinatePanelSprite,
                   SPRITE_PALETTE(LABEL_PALETTE));
        DrawEditorCursorCoordinates();
    }
}

/*
 * Starts the task that slides and draws the editor's cursor coordinate panel, initially hidden
 * above the screen.
 */
void StartEditorCoordinatePanelTask(void)
{
    CreateTask(&gEditorCoordinatePanelTaskScript, 0);
    gMapEditor->coordinatePanelY = COORDINATE_PANEL_HIDDEN_Y;
}

/* Makes the cursor coordinate panel slide in, and loads its sprite palette. */
void ShowEditorCoordinatePanel(void)
{
    gMapEditor->flags |= EDITOR_COORDINATES_SHOWN;
    LoadPalette(&gEditorMenuIconPalette, SPRITE_PALETTE_OFFSET(LABEL_PALETTE), PALETTE_SIZE);
}

/* Makes the cursor coordinate panel slide out of the screen. */
void HideEditorCoordinatePanel(void)
{
    gMapEditor->flags &= ~EDITOR_COORDINATES_SHOWN;
}

/* First step of the darkening task script: sets up the darken effect. */
void BeginEditorScreenDarkening(void)
{
    InitEditorScreenDarkening();
}

/*
 * Darkens the screen by one more level at each call, up to level 6, then lets the task script
 * continue.
 */
void UpdateEditorScreenDarkening(void)
{
    s32 level;

    level = *(vu16 *)&gBlendBrightness + 1;
    if (level > DARKENED_LEVEL)
    {
        level = DARKENED_LEVEL;
        ClearTaskUpdateFunction(gCurrentTask);
    }
    gBlendBrightness = level;
}

/*
 * Reduces the darkening of the screen by one level at each call, down to 0, then lets the task
 * script continue.
 */
void UpdateEditorScreenUndarkening(void)
{
    s32 level;

    level = *(vu16 *)&gBlendBrightness - 1;
    if (level <= 0)
    {
        level = 0;
        ClearTaskUpdateFunction(gCurrentTask);
    }
    gBlendBrightness = level;
}

/*
 * Starts the task that gradually brings the screen back to normal brightness; used by the editor's
 * map preview.
 */
void StartEditorScreenUndarkening(void)
{
    CreateTask(&gEditorScreenUndarkeningTaskScript, 0);
}

/* Starts the task that gradually darkens the screen to level 6; used by the editor's map preview. */
void StartEditorScreenDarkening(void)
{
    CreateTask(&gEditorScreenDarkeningTaskScript, 0);
}

/*
 * Prepares the darken effect on backgrounds 1 to 3 and sprites, leaving background 0 untouched,
 * with darkness at 0 and hardware windows off.
 */
void InitEditorScreenDarkening(void)
{
    ResetBlendRegisters();

    gBlendCnt.effect = BLEND_EFFECT_DARKEN;
    gBlendCnt.firstTargetBg0 = 0;
    gBlendCnt.firstTargetBg1 = 1;
    gBlendCnt.firstTargetBg2 = 1;
    gBlendCnt.firstTargetBg3 = 1;
    gBlendCnt.firstTargetSprites = 1;
    gBlendCnt.secondTargetBg0 = 0;
    gBlendCnt.secondTargetBg1 = 0;
    gBlendCnt.secondTargetBg2 = 0;
    gBlendCnt.secondTargetBg3 = 0;
    gBlendCnt.secondTargetSprites = 0;

    gBlendBrightness = 0;
    gBlendWeightA = 16;
    gBlendWeightB = 0;

    gDispCnt.window0Enabled = 0;
    gDispCnt.window1Enabled = 0;

    gWindow0Left = 0;
    gWindow0Right = 0;
    gWindow0Top = SCREEN_HEIGHT;
    gWindow0Bottom = SCREEN_HEIGHT;
}

/*
 * Prepares a darken effect on background 3 and sprites, limited to a screen rectangle; parameters
 * are its left, right, top and bottom edges.
 */
void InitEditorWindowDarkening(s32 left, s32 right, s32 top, s32 bottom)
{
    struct WindowInsideControl *outside;

    ResetBlendRegisters();
    gBlendCnt.effect = BLEND_EFFECT_DARKEN;
    gBlendCnt.firstTargetBg1 = 0;
    gBlendCnt.firstTargetBg2 = 0;
    gBlendCnt.firstTargetBg3 = 1;
    gBlendCnt.firstTargetSprites = 1;
    gBlendCnt.secondTargetBg1 = 1;
    gBlendCnt.secondTargetBg2 = 1;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendCnt.secondTargetSprites = 1;
    gBlendBrightness = 0;
    gBlendWeightA = 16;
    gBlendWeightB = 0;
    gDispCnt.window0Enabled = 1;
    gWindow0Left = left;
    gWindow0Right = right;
    gWindow0Top = top;
    gWindow0Bottom = bottom;
    gWindowInside.window0Bg0 = 1;
    gWindowInside.window0Bg1 = 1;
    gWindowInside.window0Bg2 = 1;
    gWindowInside.window0Bg3 = 1;
    gWindowInside.window0Sprites = 1;
    gWindowInside.window0Blend = 1;
    gWindowOutside = 0;
    outside = (struct WindowInsideControl *)&gWindowOutside;
    outside->window0Bg0 = 1;
    outside->window0Bg2 = 1;
    outside->window0Bg1 = 1;
    outside->window0Bg3 = 1;
    outside->window0Sprites = 1;
    outside->window0Blend = 0;
}
