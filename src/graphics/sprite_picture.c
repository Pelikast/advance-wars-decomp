/*
 * Sprite pictures: copies the tiles of a picture from the sprite graphics table into object tile
 * video memory.
 */

#include "system.h"
#include "graphics.h"
#include "menu.h"
#include "editor.h"

#define SPRITE_TILE_SIZE 32
#define OBJ_TILE_VRAM    0x06010000

/*
 * Copies the tiles of the sprite picture at pictureIndex to object tile video memory starting at
 * tileNumber, and returns the number of tiles of the picture.
 */
s32 LoadSpritePicture(u16 tileNumber, u16 pictureIndex)
{
    u8 *base = (u8 *)gSpriteGraphicsInfo;
    struct SpritePicture *picture =
        (struct SpritePicture *)(base + pictureIndex * sizeof(struct SpriteGraphicsInfo));

    CopyMemory((picture->firstTile * SPRITE_TILE_SIZE) + &gSpriteTiles,
               OBJ_TILE_VRAM + tileNumber * SPRITE_TILE_SIZE,
               (u16)((picture->width * picture->height) * SPRITE_TILE_SIZE));
    return picture->height * picture->width;
}
