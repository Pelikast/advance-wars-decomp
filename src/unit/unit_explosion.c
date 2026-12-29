/*
 * Unit explosion animation: creates the explosion sprite on a unit, loads its tiles and
 * palette, and keeps the sprite on the map while the map scrolls.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "battle.h"
#include "editor.h"
#include "ai.h"
#include "sound.h"

/* Two words of sprite attributes; the second holds the OAM tile and palette bits. */
struct UnitExplosionAttributes
{
    u32 word0;
    u32 word1;
};

extern u8 gUnitExplosionScript;
extern s32 gUnitExplosionAnimations;
extern u8 gUnitExplosionTiles;

#define EXPLOSION_SPRITE_X_OFFSET 0x1C
#define EXPLOSION_SPRITE_Y_OFFSET 8
#define EXPLOSION_TILE            0x14D
#define EXPLOSION_PALETTE_BANK    5
#define OBJ_PALETTE_MASK          0xFFFF0FFF
#define OBJ_PALETTE_BANK(bank)    ((bank) << 12)
#define OBJ_TILE_MASK             0xFFFFFC00
#define EXPLOSION_TILES_VRAM      0x060129A0
#define EXPLOSION_PALETTE_OFFSET  0x2A0
#define EXPLOSION_PALETTE_SIZE    0x20
#define EXPLOSION_SOUND           0x10

/* Task update that keeps the unit explosion sprite at its place on the map when the map scrolls. */
void UpdateUnitExplosionPosition(void)
{
    SetSpriteTaskPosition(gCurrentTask, gTasks[gCurrentTask].work.unitExplosion.x - gMap->scrollX,
                          gTasks[gCurrentTask].work.unitExplosion.y - gMap->scrollY);
}

/*
 * Loads the explosion tiles and colours, creates the explosion sprite at the map position of the
 * given unit and plays the explosion sound.
 */
void CreateUnitExplosion(struct Unit *unit)
{
    s16 taskIndex;
    s32 explosionX;
    s32 explosionY;
    struct UnitExplosionAttributes attributes;
    struct UnitExplosionAttributes newAttributes;

    taskIndex = CreateSpriteTaskFromSet((s32 *)&gUnitExplosionScript, 0, &gUnitExplosionAnimations, 0, 0);
    gTasks[taskIndex].work.unitExplosion.x = explosionX = (unit->x << 4) + EXPLOSION_SPRITE_X_OFFSET;
    gTasks[taskIndex].work.unitExplosion.y = explosionY = (unit->y << 4) + EXPLOSION_SPRITE_Y_OFFSET;
    SetSpriteTaskPosition(taskIndex, (s16)(explosionX - gMap->scrollX), (s16)(explosionY - gMap->scrollY));
    GetSpriteTaskAttributes((s32 *)&attributes, taskIndex);
    newAttributes = attributes;
    newAttributes.word1 =
        (((OBJ_PALETTE_MASK & newAttributes.word1) | OBJ_PALETTE_BANK(EXPLOSION_PALETTE_BANK))
         & OBJ_TILE_MASK)
        | EXPLOSION_TILE;
    ((void (*)(s16, struct UnitExplosionAttributes))SetSpriteTaskAttributes)(taskIndex, newAttributes);
    Decompress(&gUnitExplosionTiles, EXPLOSION_TILES_VRAM);
    LoadPalette((u16 *)&gUnitExplosionPalette, EXPLOSION_PALETTE_OFFSET, EXPLOSION_PALETTE_SIZE);
    PlaySoundEffect(EXPLOSION_SOUND);
}
