/*
 * Map information panel: terrain and unit details for the cell under the cursor, the damage
 * forecast, property counters, and the sliding placement of the panel around the cursor.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"
#include "title.h"
#include "lib.h"

/* Position of the map info panel on the left or the right side of the screen. */
struct MapInfoSidePosition
{
    u16 x;
    u16 y;
};

/* Low byte of the register that chooses what is shown outside the dialogue windows. */
struct WindowOutsideControl
{
    u8 bg0 : 1;
    u8 bg1 : 1;
    u8 bg2 : 1;
    u8 bg3 : 1;
    u8 sprites : 1;
    u8 blend : 1;
    u8 unused : 2;
};

/* One sprite entry, used only to build a local template. */
struct OamEntry
{
    u32 y : 8;
    u32 affine : 2;
    u32 mode : 2;
    u32 mosaic : 1;
    u32 bpp : 1;
    u32 shape : 2;
    u32 x : 9;
    u32 matrix : 5;
    u32 size : 2;
    u16 tile : 10;
    u16 priority : 2;
    u16 palette : 4;
    u16 affineParam;
};

#define PLAYER(unit)   ((((unit) - gUnits) >> 6) + 1)
#define CURSOR_TERRAIN gMap->terrain[gMap->rowOffsets[cy] + cx]
#define PX(part, icon) (gMapInfoPanelPartOffsets[side][part] + px + gMapInfoPanelIconOffsets[icon][0])
#define PY(icon)       (gMapInfoPanelIconOffsets[icon][1] + py)

extern u8 gMapInfoTerrainNameSprite[];
extern u8 gMapInfoTerrainPictureSprite[];
extern u8 gMapInfoUnitNameSprite[];
extern u8 gMapInfoUnitStatIconsSprite[];
extern u8 gMapInfoDefenseIconSprite[];
extern u8 gMapInfoDefenseAndCaptureIconsSprite[];
extern u32 gMapInfoUnitSprites[];
extern u32 gMapInfoUnitWithBadgeSprites[];
extern u8 gTerrainPictureTiles[];
extern u8 gMapInfoPanelIconOffsets[][2];
extern u16 gMapInfoPanelWidths[];
extern s16 gMapInfoPanelPartOffsets[][3];
extern u16 gMapInfoWindowOffsets[][3];
extern struct MapInfoSidePosition gMapInfoPanelSidePositions[];
extern u8 gHiddenCargoTiles;
extern u8 gHiddenCargoBadgeTile[];
extern u8 gCargoBadgeTile[];
extern u8 gCaptureBadgeTile[];
extern u8 gDiveBadgeTile[];

/* x position of the map info panel at rest on the left and on the right side of the screen. */
#define INFO_PANEL_X_LEFT  3
#define INFO_PANEL_X_RIGHT 0x94

/* Left x position of the CO panel at rest on the right side of the screen. */
#define CO_PANEL_X_RIGHT 0xA0

/* Height in pixels of the map info window. */
#define INFO_WINDOW_HEIGHT 0x38

/* x distance from the map info panel to the damage forecast, and its vertical rise. */
#define DAMAGE_FORECAST_X_OFFSET 0x1B
#define DAMAGE_FORECAST_Y_OFFSET 0x14

/* Tile base given to the palette of the damage numbers. */
#define DAMAGE_FORECAST_PALETTE 0x127

/* Tile of the sign drawn instead of a hidden HP. */
#define HIDDEN_HP_TILE 0x1C

/* Size in bytes of one tile of the terrain and unit name tiles. */
#define NAME_TILE_SIZE 0x20

/*
 * Queues the map info panel drawing when the option is enabled, and sets the darkening blend
 * used behind the panel.
 */
void QueueMapInfoPanel(void)
{
    if (gGameState.showsMapInfoPanel != 0)
    {
        QueueDrawCallback((s32)DrawMapInfoPanel, 1);
        ResetBlendRegisters();
        gBlendCnt.effect = 3;
        gBlendCnt.firstTargetBg0 = 1;
        gBlendCnt.firstTargetBg1 = 1;
        gBlendCnt.firstTargetBg2 = 1;
        gBlendCnt.firstTargetBg3 = 1;
        gBlendCnt.firstTargetSprites = 1;
        gBlendCnt.secondTargetBg0 = 1;
        gBlendCnt.secondTargetBg1 = 1;
        gBlendCnt.secondTargetBg2 = 1;
        gBlendCnt.secondTargetBg3 = 1;
        gBlendCnt.secondTargetSprites = 1;
        gBlendBrightness = 8;
        gBlendWeightA = 0x10;
        gBlendWeightB = 0;
    }
}

/*
 * Draws the map information panel for the cell under the cursor: terrainType name and picture,
 * defense and capture points, then the unit's name, picture, HP, ammo, fuel and cargo, and
 * sets the darkened window behind it.
 */
void DrawMapInfoPanel(void)
{
    u64 oam = 0;
    s16 cx;
    s16 cy;
    s16 px;
    struct Unit *unit;
    s16 py;
    s16 has;
    s16 defenseOrCapture;
    u8 owner;
    s16 side;
    s16 terrainType;
    s32 tempVal;
    struct Unit *cargoUnit;
    u8 terrainOwnerBits;

    UpdateMapInfoPanelPosition();
    cx = gCoPanelPosition.infoCellX;
    cy = gCoPanelPosition.infoCellY;
    has = GetMapInfoPanelSize(cx, cy);
    unit = &gUnits[gMap->units[gMap->rowOffsets[cy] + cx]];
    owner = PLAYER(unit);
    px = *(s16 *)&gCoPanelPosition.infoPanelX;
    if (px <= gMapInfoPanelSidePositions[0].x)
    {
        py = gMapInfoPanelSidePositions[0].y;
        side = 0;
    }
    else
    {
        py = gMapInfoPanelSidePositions[1].y;
        side = 1;
    }
    if (gDialogueWindowVariant == 1)
        py -= (u16)gDialogueBg0ScrollY + 0xa0;
    terrainType = TERRAIN_TYPE(CURSOR_TERRAIN);
    QueueCopy(&gNameLabelTiles2 + gTerrainNameAndPaletteOffsets[terrainType].nameTile * 0x20, 0x060129A0,
              0xC0);
    DrawSprite(PX(0, 10) & 0x1ff, PY(10) | 0x400, gMapInfoTerrainNameSprite, 0x1000);
    terrainType = TERRAIN_TYPE(CURSOR_TERRAIN);
    ((struct OamEntry *)&oam)->tile = 0;
    ((struct OamEntry *)&oam)->palette = 6;
    terrainOwnerBits = CURSOR_TERRAIN & 0xe0;
    defenseOrCapture = terrainOwnerBits ? gPlayers[terrainOwnerBits >> 5].army : 0;
    if (gMap->drawnVision[gMap->rowOffsets[cy] + cx] == 0 && terrainType != TERRAIN_HQ)
        defenseOrCapture = 0;
    LoadPalette(defenseOrCapture
                    ? &gTerrainPicturePalettes + (defenseOrCapture + 4) * 0x20
                    : &gTerrainPicturePalettes + gTerrainNameAndPaletteOffsets[terrainType].paletteOffset,
                0x2C0, 0x20);
    DrawSprite(PX(0, 9) & 0x1ff, (PY(9) & 0xff) | 0x400, gMapInfoTerrainPictureSprite, 0x6000);
    if (terrainType == TERRAIN_HQ)
        QueueCopy(gTerrainPictureTiles + (defenseOrCapture * 8 + 0x90) * 0x20, 0x06012CE0, 0x100);
    else
        QueueCopy(gTerrainPictureTiles + (terrainType - 1) * 0x100, 0x06012CE0, 0x100);
    terrainType = TERRAIN_TYPE(CURSOR_TERRAIN);
    DrawMapInfoNumber(PX(0, 12), PY(12), (s8)(gTerrainDefense[terrainType] / 10));
    defenseOrCapture = 0;
    terrainType = TERRAIN_TYPE(CURSOR_TERRAIN);
    switch (terrainType)
    {
    case TERRAIN_CITY:
    case TERRAIN_HQ:
    case TERRAIN_AIRPORT:
    case TERRAIN_PORT:
    case TERRAIN_BASE:
    case 17:
    case 18:
        defenseOrCapture = 20;
        break;
    }
    if (has)
    {
        QueueCopy(&gNameLabelTiles2 + gUnitNameTileOffsets[unit->type][0] * 0x20, 0x06012A60, 0x100);
        DrawSprite(PX(1, 1) & 0x1ff, PY(1) | 0x400, gMapInfoUnitNameSprite, 0x1000);
        LoadPalette(&gArmyPalettes + (gPlayers[owner].army - 1) * 0x20, 0x3E0, 0x20);
        DrawMapInfoUnitIcon(PX(1, 0) & 0x1ff, PY(0), unit->type, owner, unit->cargo[0] | unit->cargo[1],
                            unit->capturePoints, unit->flags, 0);
        DrawSprite(PX(1, 2) & 0x1ff, PY(2) | 0x400, gMapInfoUnitStatIconsSprite, 0x2000);
        if (!ArePlayersAllied(gActivePlayer, PLAYER(unit)) && CO_EFFECTS(PLAYER(unit)).hidesUnitHp == 0)
            DrawHiddenHpMark(PX(1, 3), PY(3));
        else
            DrawMapInfoNumber(PX(1, 3), PY(3), DISPLAYED_HP(unit->hp));
        DrawMapInfoNumber(PX(1, 4), PY(4), unit->ammo);
        DrawMapInfoNumber(PX(1, 5), PY(5), unit->fuel);
        if (ShouldHideTransportCargo(unit->type, gActivePlayer, PLAYER(unit)))
        {
            if (gUnitStats[unit->type].transportRules->capacity == 1)
            {
                DrawHiddenCargoIcon(PX(2, 6) & 0x1ff, PY(6), 1);
            }
            else
            {
                DrawHiddenCargoIcon(PX(2, 7) & 0x1ff, PY(7), 2);
                DrawHiddenCargoIcon(PX(2, 8) & 0x1ff, PY(8), 1);
            }
        }
        else if (unit->cargo[1])
        {
            cargoUnit = &gUnits[unit->cargo[0]];
            DrawMapInfoUnitIcon(PX(2, 7) & 0x1ff, PY(7), cargoUnit->type, owner,
                                cargoUnit->cargo[0] | cargoUnit->cargo[1], 0, 0, 1);
            cargoUnit = &gUnits[unit->cargo[1]];
            DrawMapInfoUnitIcon(PX(2, 8) & 0x1ff, PY(8), cargoUnit->type, owner,
                                cargoUnit->cargo[0] | cargoUnit->cargo[1], 0, 0, 2);
        }
        else if (unit->cargo[0])
        {
            cargoUnit = &gUnits[unit->cargo[0]];
            DrawMapInfoUnitIcon(PX(2, 6) & 0x1ff, PY(6), cargoUnit->type, owner,
                                cargoUnit->cargo[0] | cargoUnit->cargo[1], 0, 0, 1);
        }
        defenseOrCapture -= unit->capturePoints;
    }
    DrawPropertyCounters(px, py, side);
    DrawDamageForecast(px, py, side);
    gDispCnt.window0Enabled = 1;
    gWindow0Left = 0;
    gWindow0Right = 0;
    tempVal = gMapInfoWindowOffsets[side][has] + 1;
    terrainType = px + tempVal;
    if (terrainType > 0xef)
        gWindow0Left = 0xef;
    else if (terrainType > 0)
        gWindow0Left = terrainType;
    terrainType = px + 1 + gMapInfoWindowOffsets[side][has] + gMapInfoPanelWidths[has];
    if (terrainType > 0xef)
        gWindow0Right = 0xef;
    else if (terrainType > 0)
        gWindow0Right = terrainType;
    gWindow0Top = py;
    gWindow0Bottom = py + 0x38;
    gWindowInside.window0Bg0 = 1;
    gWindowInside.window0Bg1 = 1;
    gWindowInside.window0Bg2 = 1;
    gWindowInside.window0Bg3 = 1;
    gWindowInside.window0Sprites = 1;
    gWindowInside.window0Blend = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->bg0 = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->bg1 = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->bg2 = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->bg3 = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->sprites = 1;
    ((struct WindowOutsideControl *)&gWindowOutside)->blend = 0;
    if (defenseOrCapture == 0)
    {
        DrawSprite(PX(0, 11) & 0x1ff, PY(11) | 0x400, gMapInfoDefenseIconSprite, 0x2000);
    }
    else
    {
        DrawSprite(PX(0, 11) & 0x1ff, PY(11) | 0x400, gMapInfoDefenseAndCaptureIconsSprite, 0x2000);
        if (defenseOrCapture <= 0 || defenseOrCapture >= 20 || gFrameCounter % 30 > 9)
            DrawMapInfoNumber(PX(0, 13), PY(13), defenseOrCapture);
    }
}

/*
 * While an attack target is being chosen, calculates the battle between the selected unit and the
 * unit under the cursor and draws the expected damage above the map info panel (x, y, side).
 */
void DrawDamageForecast(s16 x, s16 y, s16 side)
{
    u8 frame;
    s32 ofs;

    frame = GetIdleAnimationFrame();
    if (FindTaskByScript((s32 *)gAttackTargetSelectionTask) != -1)
    {
        ((void (*)(u8, u8, void *))CalculateBattleForecast)(
            gSelectedUnitId,
            gMap->units[gMap->rowOffsets[gCursorPosition.value.cell.y] + gCursorPosition.value.cell.x],
            &gMoveDestination);
        ((void (*)(s32, s32, s32, s32))DrawNumberSpritesWithBackdrop)(
            x + gMapInfoPanelPartOffsets[side][1] + 0x1B, y - (ofs = (s8)frame + 0x14),
            gBattleAttacker.damageWithoutLuck, 0x127);
    }
}

/*
 * Draws one line per player above the map info panel (x, y, side): properties still to capture if
 * a capture limit is set, or the player's count if a day limit is set; hidden while an attack
 * target is being chosen.
 */
void DrawPropertyCounters(s16 x, s16 y, s16 side)
{
    s8 i;
    s8 rowOffset;

    if (FindTaskByScript(gAttackTargetSelectionTask) != -1)
        return;

    if (gGameState.captureLimit != 0)
    {
        rowOffset = 7;
        for (i = 4; i > 0; i--)
        {
            if (IsPlayerInGame(i))
            {
                DrawSprite((gMapInfoPanelPartOffsets[side][0] + x + 4) & 0x1FF, (y - rowOffset) & 0xFF,
                           &gSprite8x8, ((i + 8) << 12) | 0x302);
                DrawMapInfoNumber(gMapInfoPanelPartOffsets[side][0] + x + 0x15, y - rowOffset,
                                  gGameState.captureLimit - gPlayers[i].propertyCount);
                rowOffset += 7;
            }
        }
        DrawSprite((gMapInfoPanelPartOffsets[side][0] + x + 1) & 0x1FF, (y - rowOffset) & 0xFF, &gSprite32x8,
                   0x1304);
    }
    else if (gGameState.dayLimit != 0)
    {
        rowOffset = 7;
        for (i = 4; i > 0; i--)
        {
            if (IsPlayerInGame(i))
            {
                DrawSprite((gMapInfoPanelPartOffsets[side][0] + x + 4) & 0x1FF, (y - rowOffset) & 0xFF,
                           &gSprite8x8, ((i + 8) << 12) | 0x302);
                DrawMapInfoNumber(gMapInfoPanelPartOffsets[side][0] + x + 0x15, y - rowOffset,
                                  gPlayers[i].propertyCount);
                rowOffset += 7;
            }
        }
    }
}

/*
 * Returns the size of the map info panel for cell (x, y): 0 with terrain only, 1 with a unit, 2
 * with a unit whose cargo part must be shown.
 */
u8 GetMapInfoPanelSize(u8 x, u8 y)
{
    u8 *unitIndex;
    struct Unit *unit;
    u32 idx;
    u8 owner;
    u8 hideCargo;

    idx = gMap->rowOffsets[y] + x;
    unitIndex = gMap->units;
    unitIndex += idx;
    if (*unitIndex == 0)
        return 0;
    unit = &gUnits[*unitIndex];
    owner = PLAYER(unit);
    hideCargo = ShouldHideTransportCargo(unit->type, gActivePlayer, owner);
    if (hideCargo != 0)
        return 2;
    if (unit->cargo[0] | unit->cargo[1])
        return 2;
    return 1;
}

/* Makes the map info panel describe the cell under the cursor. */
void SetMapInfoPanelCell(void)
{
    gCoPanelPosition.infoCellX = gCursorPosition.value.cell.x;
    gCoPanelPosition.infoCellY = gCursorPosition.value.cell.y;
}

/*
 * Moves the map info panel one step towards the right side: it leaves by the left edge, comes back
 * from the right edge, then follows the cursor cell.
 */
void SlideMapInfoPanelRight(void)
{
    u16 panelWidth;
    s16 slideLimit;

    panelWidth =
        -gMapInfoPanelWidths[(u8)GetMapInfoPanelSize(gCoPanelPosition.infoCellX, gCoPanelPosition.infoCellY)];
    if (gCoPanelPosition.infoPanelX <= 3)
    {
        gCoPanelPosition.infoPanelSide = 1;
        slideLimit = (s16)panelWidth;
        if (gCoPanelPosition.infoPanelX <= slideLimit + 1)
            gCoPanelPosition.infoPanelX = 0xF2;
        else
            gCoPanelPosition.infoPanelX =
                gCoPanelPosition.infoPanelX - (gCoPanelPosition.infoPanelX - slideLimit) / 2;
    }
    if (gCoPanelPosition.infoPanelX > 0x94)
    {
        if (gCoPanelPosition.infoPanelX <= 0x95)
            gCoPanelPosition.infoPanelX = 0x94;
        else
            gCoPanelPosition.infoPanelX =
                gCoPanelPosition.infoPanelX - (gCoPanelPosition.infoPanelX - 0x94) / 2;
        SetMapInfoPanelCell();
    }
    if (gCoPanelPosition.infoPanelX == 0x94)
        SetMapInfoPanelCell();
}

/*
 * Moves the map info panel one step towards the left side: it leaves by the right edge, comes back
 * from the left edge, then follows the cursor cell.
 */
void SlideMapInfoPanelLeft(void)
{
    u16 panelWidth;
    s16 slideLimit;

    panelWidth =
        gMapInfoPanelWidths[(u8)GetMapInfoPanelSize(gCoPanelPosition.infoCellX, gCoPanelPosition.infoCellY)]
        + 0x98;
    if (gCoPanelPosition.infoPanelX > 0x93)
    {
        gCoPanelPosition.infoPanelSide = 0;
        slideLimit = (s16)panelWidth;
        if (gCoPanelPosition.infoPanelX >= slideLimit - 1)
            gCoPanelPosition.infoPanelX = -0x5A;
        else
            gCoPanelPosition.infoPanelX =
                gCoPanelPosition.infoPanelX - (gCoPanelPosition.infoPanelX - slideLimit) / 2;
    }
    if (gCoPanelPosition.infoPanelX <= 2)
    {
        if (gCoPanelPosition.infoPanelX > 1)
            gCoPanelPosition.infoPanelX = 3;
        else
            gCoPanelPosition.infoPanelX = gCoPanelPosition.infoPanelX - (gCoPanelPosition.infoPanelX - 3) / 2;
        SetMapInfoPanelCell();
    }
    if (gCoPanelPosition.infoPanelX == 3)
        SetMapInfoPanelCell();
}

/*
 * Slides the map info panel to the side away from the cursor when the cursor is low on the screen,
 * otherwise keeps it on its current side.
 */
void UpdateMapInfoPanelPosition(void)
{
    s32 dx = (u16)(s16)((gCursorPosition.value.cell.x * 0x10) - gMap->scrollX);

    if ((s16)((gCursorPosition.value.cell.y * 0x10) - gMap->scrollY) > 0x30)
    {
        if ((s32)(s16)dx <= 0x7F)
        {
            SlideMapInfoPanelRight();
            goto done;
        }
        SlideMapInfoPanelLeft();
        goto done;
    }
    if (gCoPanelPosition.infoPanelSide == 1)
    {
        SlideMapInfoPanelRight();
        goto done;
    }
    SlideMapInfoPanelLeft();

done:;
}

/*
 * Draws in the map info panel, at (x, y) and in picture cargoIndex cargoIndex, the icon that replaces a cargo
 * unit the active player may not see.
 */
void DrawHiddenCargoIcon(s16 x, s16 y, s32 cargoIndex)
{
    u32 offset;

    offset = (u32)(cargoIndex << 0x10);
    DrawSprite(x, y | 0x400, gMapInfoUnitSprites[1], (u16)((s32)(offset >> 0xE) | ~0xFFF));
    QueueCopy(&gHiddenCargoTiles, (offset >> 0xE << 5) + 0x06012B60, 0x80);
}

/*
 * Draws a unit picture in the map info panel: x, y, unit type, owner, cargo, capture points, flags
 * and picture slot; adds small badges for cargo, capture and dive.
 */
void DrawMapInfoUnitIcon(s16 x, s16 y, s16 unitType, s16 owner, u8 cargo, u8 capturePoints, u8 flags,
                         s16 slot)
{
    s32 badgeCount;
    s32 gfx;
    u32 unitSprite;

    badgeCount = 0;
    if (cargo != 0)
        cargo = 1;
    if (ShouldHideTransportCargo(unitType, gActivePlayer, owner))
    {
        QueueCopy(gHiddenCargoBadgeTile, (slot * 4 + (u16)((owner & 1) + 0x15D)) * 0x20 + 0x06010000, 0x20);
        badgeCount = 1;
    }
    else
    {
        if (cargo != 0)
        {
            QueueCopy(gCargoBadgeTile, (slot * 4 + (u16)((owner & 1) + 0x15D)) * 0x20 + 0x06010000, 0x20);
            badgeCount = 1;
        }
        if (capturePoints != 0)
        {
            QueueCopy(gCaptureBadgeTile, (slot * 4 + (u16)((owner & 1) + 0x15D)) * 0x20 + 0x06010000, 0x20);
            badgeCount++;
        }
        if (flags & UNIT_FLAG_DIVED)
        {
            QueueCopy(gDiveBadgeTile, (slot * 4 + (u16)((owner & 1) + 0x15D)) * 0x20 + 0x06010000, 0x20);
            badgeCount++;
        }
    }
    gfx = GetArmyUnitTileBase(gPlayers[owner].army);
    QueueCopy((void *)(gfx + gArmyUnitTiles[GetPlayerCoArmy(owner) + 1][unitType] * 0x80),
              slot * 0x80 + 0x06012B60, 0x80);
    if (badgeCount != 0)
        unitSprite = gMapInfoUnitWithBadgeSprites[owner - 1];
    else
        unitSprite = gMapInfoUnitSprites[owner - 1];
    DrawSprite(x, y | 0x400, unitSprite, (slot * 4) | 0xF000);
}

/*
 * Draws number with one or two digit sprites in the map info panel; (x, y) is the position of the
 * last digit.
 */
void DrawMapInfoNumber(u16 x, u16 y, s16 number)
{
    s16 digitPos;
    s16 yPos;
    u16 masked;
    s16 numberValue;

    digitPos = number;
    masked = x & 0x1FF;
    yPos = y | 0x400;
    ((s32 (*)(s32, s16, void *, u16))DrawSprite)(masked, yPos, (s32 *)(&gDigitSprite),
                                                 (u16)((digitPos % 10) + 0x10));
    numberValue = (s16)(digitPos / 10);
    if (numberValue != 0)
    {
        digitPos = (x - 7) & 0x1FF;
        DrawSprite(digitPos, yPos, (s32 *)(&gDigitSprite), (u16)(numberValue + 0x10));
    }
}

/* Draws at (x, y) the sign, probably a question mark, shown instead of a unit's HP when the enemy
 * CO hides it. */
void DrawHiddenHpMark(u16 x, u16 y)
{
    DrawSprite((u32)(x << 0x17) >> 0x17, (s16)(y | 0x400), &gDigitSprite, HIDDEN_HP_TILE);
}

/*
 * Places the CO panel and the map info panel at once on the side away from the cursor column, and
 * makes the info panel describe the cursor cell.
 */
void ResetMapPanelPositions(void)
{
    if (gCursorPosition.value.cell.x <= 7)
    {
        gCoPanelPosition.coPanelSide = 1;
        gCoPanelPosition.coPanelX = 0xA0;
        gCoPanelPosition.infoPanelX = 0x94;
    }
    else
    {
        gCoPanelPosition.infoPanelSide = 0;
        gCoPanelPosition.coPanelX = 3;
        gCoPanelPosition.infoPanelX = 3;
    }
    gCoPanelPosition.infoCellX = gCursorPosition.value.cell.x;
    gCoPanelPosition.infoCellY = gCursorPosition.value.cell.y;
}
