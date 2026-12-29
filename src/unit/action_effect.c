/*
 * Action effects played at the destination of a unit: the sprite animation, sound and palette of
 * surfacing, diving and a third unknown action, shown only when the cell is on screen and visible.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "turn.h"
#include "editor.h"
#include "ai.h"
#include "sound.h"

#define VISIBLE_COLUMNS (SCREEN_WIDTH / 16)
#define VISIBLE_ROWS    (SCREEN_HEIGHT / 16)

enum
{
    ACTION_EFFECT_SURFACE = 0,
    ACTION_EFFECT_DIVE = 1
};

/* Attributes returned by GetSpriteTaskAttributes and given back to SetSpriteTaskAttributes. */
struct SpriteTaskAttributes
{
    u32 position;
    u32 tileAndPalette;
};

/* Tables indexed by the action effect number. */
extern s16 gActionEffectSounds[];
extern s32 gActionEffectTask[];
extern s32 gActionEffectAnimations[];
extern u8 *gActionEffectGraphics[];
extern u16 gActionEffectPalette[];

/* Size in pixels of one map cell, and the last column and row that can be on screen. */
#define CELL_SIZE          16
#define MAX_VISIBLE_COLUMN (SCREEN_WIDTH / CELL_SIZE - 1)
#define MAX_VISIBLE_ROW    (SCREEN_HEIGHT / CELL_SIZE - 1)

/* Screen offsets of the effect sprite from the top-left corner of its cell. */
#define ACTION_EFFECT_OFFSET_X (CELL_SIZE / 2)
#define ACTION_EFFECT_OFFSET_Y 5

/* OBJ palette bank 3 holds the action effect palette. */
#define OBJ_PALETTE_BASE             0x200
#define OBJ_PALETTE_BANK_SIZE        0x20
#define ACTION_EFFECT_PALETTE_BANK   3
#define ACTION_EFFECT_PALETTE_OFFSET (OBJ_PALETTE_BASE + ACTION_EFFECT_PALETTE_BANK * OBJ_PALETTE_BANK_SIZE)
#define ACTION_EFFECT_PALETTE_SIZE   OBJ_PALETTE_BANK_SIZE

/* VRAM address where the action effect graphics are decompressed. */
#define ACTION_EFFECT_GRAPHICS_VRAM 0x060129A0

/* OAM attribute word: tile number in bits 0-9, palette bank in bits 12-15. */
#define SPRITE_ATTR_PALETTE_MASK  0xFFFF0FFF
#define SPRITE_ATTR_PALETTE_SHIFT 12
#define SPRITE_ATTR_TILE_MASK     0xFFFFFC00
#define ACTION_EFFECT_TILE_NUMBER 0x14D

/* Bit of viewFlags that allows effects away from the visible area. */
#define VIEW_FLAG_SHOW_HIDDEN_EFFECTS 0x02

/* Turns a scroll position in pixels into the first visible map cell. */
#define SCROLL_TO_CELL(scroll) (((s32)(scroll) << 16) >> 20)

/* The shared header has other prototypes for these two; the ROM calls them this way. */
typedef struct UnkVec (*GetSpriteTaskAttributesFn)(s16);
typedef void (*SetSpriteTaskAttributesFn)(s16, struct UnkVec);

/*
 * Plays the sound and sprite animation of an action effect (0 surface, 1 dive, 2 unknown) at the
 * selected unit's destination, if that cell is on screen and either visible or allowed by the
 * active player's view flags.
 */
void ShowActionEffectAtDestination(u8 effect)
{
    s8 id;
    s32 diff;
    struct SpriteTaskAttributes attributes;

    if (((gPlayers[gActivePlayer].viewFlags & 2) != 0
         || gMap->drawnVision[gMap->rowOffsets[gMoveDestination.value.cell.y] + gMoveDestination.value.cell.x]
                != 0)
        && (u32)(gMoveDestination.value.cell.x - (((s32)gMap->scrollX << 16) >> 20)) <= VISIBLE_COLUMNS - 1)
    {
        diff = gMoveDestination.value.cell.y - (((s32)gMap->scrollY << 16) >> 20);
        if (diff >= 0)
        {
            if (diff <= VISIBLE_ROWS - 1)
            {
                PlaySoundEffect(gActionEffectSounds[effect]);
                id = CreateSpriteTaskFromSet(gActionEffectTask, 0, gActionEffectAnimations[effect], 0, 0);
                SetSpriteTaskPosition(id, (s16)(gMoveDestination.value.cell.x * 16 - gMap->scrollX + 8),
                                      (s16)(gMoveDestination.value.cell.y * 16 - gMap->scrollY + 5));
                attributes = ((struct SpriteTaskAttributes (*)(s16))GetSpriteTaskAttributes)(id);
                attributes.tileAndPalette = (attributes.tileAndPalette & 0xFFFF0FFF) | 0x3000;
                attributes.tileAndPalette = (attributes.tileAndPalette & 0xFFFFFC00) | 0x14D;
                ((void (*)(s16, struct SpriteTaskAttributes))SetSpriteTaskAttributes)(id, attributes);
                Decompress(gActionEffectGraphics[effect], 0x060129A0);
                LoadPalette(gActionEffectPalette, 0x260, 0x20);
            }
        }
    }
}

/* Plays the effect of a submarine surfacing (action effect 0) at the selected unit's destination. */
void ShowSurfaceEffect(void)
{
    ShowActionEffectAtDestination(ACTION_EFFECT_SURFACE);
}

/* Plays the effect of a submarine diving (action effect 1) at the selected unit's destination. */
void ShowDiveEffect(void)
{
    ShowActionEffectAtDestination(ACTION_EFFECT_DIVE);
}

/*
 * Plays action effect 2, which has the same sound as the dive effect, at the selected unit's
 * destination; no caller is known.
 */
void ShowUnusedActionEffect(void)
{
    ShowActionEffectAtDestination(2);
}
