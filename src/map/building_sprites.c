/*
 * Building sprites: draws the city, base, airport, port and HQ sprites visible on the map,
 * queues their drawing, animates the building lights and building tiles, and pulses the army
 * palettes while a CO Power is active.
 */

#include "system.h"
#include "map.h"
#include "co.h"
#include "turn.h"
#include "editor.h"
#include "title.h"
#include "lib.h"

#define BUILDING_COUNT    0x5C
#define BUILDING_LIST_END 0xFF

#define BUILDING_ANIMATION_FRAME_DURATION 20
#define BUILDING_ANIMATION_FRAME_SIZE     0x80
#define BUILDING_ANIMATION_VRAM           0x060113C0

#define ARMY_BUILDING_PALETTE_0 0x32A
#define ARMY_BUILDING_PALETTE_1 0x34A
#define ARMY_BUILDING_PALETTE_2 0x36A
#define ARMY_BUILDING_PALETTE_3 0x38A

enum
{
    LIGHT_PATTERN_STEADY = 0,
    LIGHT_PATTERN_BRIGHT = 1,
    LIGHT_PATTERN_DIM = 2
};

/*
 * A building sprite template. The first word is not used when the sprite is put into the OAM
 * buffer; the three following words are the base OAM attributes 0, 1 and 2.
 */
struct BuildingSprite
{
    u16 unk00;
    u16 oamAttr0;
    u16 oamAttr1;
    u16 oamAttr2;
};

#define SPRITE_PARAMS(ptr) ((struct BuildingSprite *)(ptr))

extern struct BuildingSprite *gCitySprites[];
extern struct BuildingSprite *gBaseSprites[];
extern struct BuildingSprite *gAirportSprites[];
extern struct BuildingSprite *gPortSprites[];
extern struct BuildingSprite *gHqSprites[][4];

extern u8 gBuildingAnimationTiles[];
extern u16 gBuildingLightBrightColor[2];
extern u16 gBuildingLightDimColor[2];
extern u8 gBuildingLightPattern[16];
extern u16 gCoPowerPulseColors[16];

#define MAP_CELL_SIZE                  16
#define OAM_MAX_SPRITES                0x80
#define OAM_ATTR0_POS_MASK             0xFF
#define OAM_ATTR0_UPPER_MASK           0xFF00
#define OAM_ATTR1_POS_MASK             0x1FF
#define OAM_ATTR1_UPPER_MASK           0xFE00
#define OAM_ATTR2_TILE_MASK            0xFFF
#define OAM_ATTR2_ALL_MASK             0xFFFF
#define OAM_ATTR2_FOG_PALETTE          0xD000
#define BUILDING_TILE_NUMBER_BASE      0x36
#define VISIBLE_COLUMNS                (SCREEN_WIDTH / MAP_CELL_SIZE)
#define VISIBLE_ROWS                   (SCREEN_HEIGHT / MAP_CELL_SIZE)
#define BUILDING_OWNER(cell)           (TERRAIN_OWNER(cell) >> 5)
#define BUILDING_ANIMATION_FRAME_COUNT 4
#define BUILDING_LIGHT_PATTERN_LENGTH  16
#define LIGHT_PATTERN_STEP_FRAMES      4
#define ARMY_PALETTE_SPACING           32
#define ARMY_PALETTE_BASE              0xB
#define PALETTE_COLOR_9_OFFSET         0x12
#define LAST_PLAYER_NUMBER             4

/*
 * Adds the sprite described by sprite to the sprite buffer at map cell (x, y). When the cell is
 * not visible, the sprite is drawn with the fog palette and its own palette bits are cleared.
 */
void DrawBuildingSprite(u16 x, u16 y, void *sprite)
{
    struct BuildingSprite *params = sprite;
    s32 tileMask;
    s32 paletteBits;
    s16 dx;
    s16 dy;
    vu16 *p;

    paletteBits = 0;
    tileMask = OAM_ATTR2_ALL_MASK;
    if (*(vu16 *)&gQueuedSpriteOamEnd + 1 <= OAM_MAX_SPRITES)
    {
        if (gMap->drawnVision[gMap->rowOffsets[(s16)y] + (s16)x] == 0)
        {
            tileMask = OAM_ATTR2_TILE_MASK;
            paletteBits = OAM_ATTR2_FOG_PALETTE;
        }
        dx = (s16)x * MAP_CELL_SIZE - gMap->scrollX;
        dy = (s16)y * MAP_CELL_SIZE - gMap->scrollY;
        p = (u16 *)((u8 *)gOamBuffer + *(vu16 *)&gQueuedSpriteOamEnd * 8);
        *p++ = (params->oamAttr0 & OAM_ATTR0_UPPER_MASK)
               + (((params->oamAttr0 & OAM_ATTR0_POS_MASK) + (dy & OAM_ATTR0_POS_MASK)) & OAM_ATTR0_POS_MASK);
        *p++ = (params->oamAttr1 & OAM_ATTR1_UPPER_MASK)
               + (((params->oamAttr1 & OAM_ATTR1_POS_MASK) + (dx & OAM_ATTR1_POS_MASK)) & OAM_ATTR1_POS_MASK);
        *p++ = paletteBits + (tileMask & (params->oamAttr2 + BUILDING_TILE_NUMBER_BASE));
        *p = 0;
        *(vu16 *)&gQueuedSpriteOamEnd += 1;
    }
}

/*
 * Goes through the building list and draws the sprite of each building on screen, chosen by
 * building type and owner; a base hidden by fog is drawn as neutral.
 */
void DrawBuildingSprites(void)
{
    s16 x, y;
    s32 dx, dy;
    s16 i;
    u8 owner;

    x = (s16)gMap->scrollX / MAP_CELL_SIZE;
    y = (s16)gMap->scrollY / MAP_CELL_SIZE;
    dx = VISIBLE_COLUMNS;
    dy = VISIBLE_ROWS;
    if (x + VISIBLE_COLUMNS - 1 == gMap->width - 1)
        dx = VISIBLE_COLUMNS - 1;
    if (y + VISIBLE_ROWS - 1 == gMap->height - 1)
        dy = VISIBLE_ROWS - 1;

    for (i = 0; i < BUILDING_COUNT; i++)
    {
        if (gBuildings[i].terrain == BUILDING_LIST_END)
            return;
        if (x <= gBuildings[i].x && gBuildings[i].x <= x + dx && y <= gBuildings[i].y
            && gBuildings[i].y <= y + dy)
        {
            switch (TERRAIN_TYPE(gBuildings[i].terrain))
            {
            case TERRAIN_CITY:
                DrawBuildingSprite(gBuildings[i].x, gBuildings[i].y,
                                   gCitySprites[BUILDING_OWNER(gBuildings[i].terrain)]);
                break;
            case TERRAIN_BASE:
                if (gMap->drawnVision[gMap->rowOffsets[gBuildings[i].y] + gBuildings[i].x] != 0)
                    DrawBuildingSprite(gBuildings[i].x, gBuildings[i].y,
                                       gBaseSprites[BUILDING_OWNER(gBuildings[i].terrain)]);
                else
                    DrawBuildingSprite(gBuildings[i].x, gBuildings[i].y, gBaseSprites[0]);
                break;
            case TERRAIN_AIRPORT:
                DrawBuildingSprite(gBuildings[i].x, gBuildings[i].y,
                                   gAirportSprites[BUILDING_OWNER(gBuildings[i].terrain)]);
                break;
            case TERRAIN_PORT:
                DrawBuildingSprite(gBuildings[i].x, gBuildings[i].y,
                                   gPortSprites[BUILDING_OWNER(gBuildings[i].terrain)]);
                break;
            case TERRAIN_HQ:
                DrawBuildingSprite(gBuildings[i].x, gBuildings[i].y,
                                   gHqSprites[owner ? gPlayers[owner >> 5].army - 1 : -1]
                                             [((owner = TERRAIN_OWNER(gBuildings[i].terrain)) >> 5) - 1]);
                break;
            case BUILDING_LIST_END:
                return;
            }
        }
    }
}

/* Empty function with no known caller. */
void Unused_BuildingSprites1(void)
{
}

/*
 * Adds DrawBuildingSprites to the sprite drawing queue with priority 10; called at each update of
 * the map screen.
 */
void QueueBuildingSprites(void)
{
    QueueDrawCallback((s32)DrawBuildingSprites, 0xA);
}

/* Empty function with no known caller. */
void Unused_BuildingSprites2(void)
{
}

/*
 * Blinks the light colour of the four army building palettes between bright and dim, and copies
 * the current one of 4 animation frames to sprite video memory.
 */
void AnimateBuildingSprites(void)
{
    u8 phase;
    s32 frameIndex;

    phase = gBuildingLightPattern[(gFrameCounter / LIGHT_PATTERN_STEP_FRAMES)
                                  & (BUILDING_LIGHT_PATTERN_LENGTH - 1)];
    switch (phase)
    {
    case LIGHT_PATTERN_STEADY:
        break;
    case LIGHT_PATTERN_BRIGHT:
        LoadPaletteImmediately(gBuildingLightBrightColor, ARMY_BUILDING_PALETTE_0, 2);
        LoadPaletteImmediately(gBuildingLightBrightColor, ARMY_BUILDING_PALETTE_1, 2);
        LoadPaletteImmediately(gBuildingLightBrightColor, ARMY_BUILDING_PALETTE_2, 2);
        LoadPaletteImmediately(gBuildingLightBrightColor, ARMY_BUILDING_PALETTE_3, 2);
        break;
    case LIGHT_PATTERN_DIM:
        LoadPaletteImmediately(gBuildingLightDimColor, ARMY_BUILDING_PALETTE_0, 2);
        LoadPaletteImmediately(gBuildingLightDimColor, ARMY_BUILDING_PALETTE_1, 2);
        LoadPaletteImmediately(gBuildingLightDimColor, ARMY_BUILDING_PALETTE_2, 2);
        LoadPaletteImmediately(gBuildingLightDimColor, ARMY_BUILDING_PALETTE_3, 2);
        break;
    }
    frameIndex = Div(gFrameCounter, BUILDING_ANIMATION_FRAME_DURATION) % BUILDING_ANIMATION_FRAME_COUNT;
    CopyMemory(frameIndex * BUILDING_ANIMATION_FRAME_SIZE + gBuildingAnimationTiles, BUILDING_ANIMATION_VRAM,
               BUILDING_ANIMATION_FRAME_SIZE);
}

/*
 * For each player in the game, cycles colour 9 of the army palette through a grey ramp while that
 * player's CO Power is active, otherwise sets it to the first colour of the ramp.
 */
void PulseCoPowerArmyPalettes(void)
{
    s16 pulseFrame;
    u16 player;

    pulseFrame = (s16)((gFrameCounter / LIGHT_PATTERN_STEP_FRAMES) & (BUILDING_LIGHT_PATTERN_LENGTH - 1));
    for (player = 1; player <= LAST_PLAYER_NUMBER; player++)
    {
        if (gPlayers[player].controller != CONTROLLER_NONE)
        {
            if (((u16)IsCoPowerActive((u8)player) != 0) && pulseFrame >= 0)
            {
                LoadPaletteImmediately(
                    &gCoPowerPulseColors[pulseFrame],
                    (u16)((player + ARMY_PALETTE_BASE) * ARMY_PALETTE_SPACING + PALETTE_COLOR_9_OFFSET), 2);
            }
            else
            {
                LoadPaletteImmediately(
                    gCoPowerPulseColors,
                    (u16)((player + ARMY_PALETTE_BASE) * ARMY_PALETTE_SPACING + PALETTE_COLOR_9_OFFSET), 2);
            }
        }
    }
}
