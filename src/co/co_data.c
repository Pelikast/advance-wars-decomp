/*
 * CO selection and CO graphics: selectable CO lists, the CO chosen by a player, CO army and
 * graphics ids, face and portrait tiles, palettes and music.
 */

#include "system.h"
#include "unit.h"
#include "co.h"
#include "save.h"
#include "sound.h"

#define CO_LIST_END 0xFF

#define CO_FACE_SPRITE_OFFSET   0x540
#define CO_SMALL_FACE_OFFSET    0x3720
#define CO_FACE_PICTURE_SIZE    0x200
#define CO_PALETTE_SIZE         0x20
#define CO_PALETTE_FIRST_SPRITE 0x10
#define OBJ_VRAM_BASE           0x06010000

extern u8 gCoArmies[];
extern u8 gCoDisplayOrder[];
extern u8 gCoFaceTiles[];
extern u8 gCoPalettes[];
extern void *gCoPortraitTiles[];

#define CO_DISPLAY_LAST  11 /* last entry of the CO display order, War Room only */
#define CO_DISPLAY_NEVER 10 /* entry of the CO display order never selectable */

#define CO_GRAPHICS_SHARED 11 /* CO 11 shares the pictures of CO 10 */
#define CO_GRAPHICS_SOURCE 10

#define CO_GRAPHICS_ID_SHIFT  24 /* moves a graphics id to the top byte */
#define CO_FACE_PICTURE_SHIFT 15 /* (id << 24) >> 15 = id * 0x200 */
#define CO_PALETTE_SHIFT      19 /* (id << 24) >> 19 = id * 0x20 */

/* Returns the home army of the CO chosen by a player, read from a table indexed by CO number. */
u8 GetPlayerCoArmy(s32 player)
{
    u8 *coArmies = gCoArmies;

    return coArmies[gPlayers[player].co];
}

/* Returns the address of the list of COs that can be selected. */
u8 *GetSelectableCoList(void)
{
    return gSelectableCos;
}

/*
 * Fills the list of selectable COs in display order, keeping the unlocked ones (entry 10 is always
 * skipped, entry 11 is skipped in War Room), ends it with 0xFF and returns their number.
 */
s32 BuildSelectableCoList(void)
{
    u8 count;
    u8 i;
    u8 *co;

    count = 0;
    i = 0;
    do
    {
        if (i != CO_DISPLAY_NEVER && (i != CO_DISPLAY_LAST || gGameState.gameMode != GAME_MODE_WAR_ROOM))
        {
            co = &gCoDisplayOrder[i];
            if ((u8)IsCoUnlocked(*co) != 0)
                gSelectableCos[count++] = *co;
        }
        i++;
    } while (i <= CO_DISPLAY_LAST);
    gSelectableCos[count] = CO_LIST_END;
    return count;
}

/*
 * Builds the list of selectable COs and repeats it until it has more than six entries, so that it
 * can fill the selection display.
 */
void BuildCoSelectWheel(void)
{
    u8 count;
    u8 i;

    count = BuildSelectableCoList();
    while ((u8)(count - 1) <= 5U)
    {
        for (i = 0; i < count; i++)
        {
            gSelectableCos[count + i] = gSelectableCos[i];
        }
        count += i;
    }
    gSelectableCos[count] = CO_LIST_END;
}

/* Builds the repeated list of selectable COs and resets the CO selection value. */
void InitCoSelection(void)
{
    BuildCoSelectWheel();
    gCoSelectionIndex = 0;
}

/* Stores the current CO selection value as the CO choice of player 1. */
void StoreCoSelection(void)
{
    gGameState.cos[1] = gCoSelectionIndex;
}

/*
 * Converts a CO number to its picture number: CO 11 shares the pictures of CO 10, others are
 * unchanged.
 */
u8 GetCoGraphicsId(u8 co)
{
    u8 graphicsId;

    graphicsId = co;
    if (graphicsId == CO_GRAPHICS_SHARED)
        graphicsId = CO_GRAPHICS_SOURCE;
    return graphicsId;
}

/* Returns the address of the 0x100-byte (8 tiles) face picture of a CO, used as sprite tiles. */
void *GetCoFaceSpriteTiles(u8 co)
{
    s32 graphicsId;
    s32 offset;

    graphicsId = ((s32 (*)(u8))GetCoGraphicsId)(co);
    offset = CO_FACE_SPRITE_OFFSET;
    return (graphicsId << 8) + offset + &gCoFaceGraphics;
}

/*
 * Returns the address of the 0x80-byte (4 tiles) small face picture of a CO, used in the CO panel
 * and the War Room record.
 */
void *GetCoSmallFaceTiles(u8 co)
{
    s32 offset;

    offset = (((s32 (*)(u8))GetCoGraphicsId)(co) << 7) + CO_SMALL_FACE_OFFSET;
    return offset + &gCoFaceGraphics;
}

/* Returns the music number of the CO of a player, read from the CO table. */
u16 GetPlayerCoMusic(u8 player)
{
    struct CoData *coData = gCoData;

    return coData[GetCoGraphicsId(gPlayers[player].co)].musicNumber;
}

/* Plays the theme music of the CO of a player. */
s32 PlayPlayerCoMusic(u16 player)
{
    u8 currentPlayer;

    currentPlayer = player;
    /* needed to match */
    ((s32 (*)(s16))PlayMusicIfEnabled)(GetPlayerCoMusic(currentPlayer));
    /* needed to match */
    if ((currentPlayer && currentPlayer) && currentPlayer)
    {
    }
}

/* Returns the address of the 0x200-byte (16 tiles) face picture of a CO. */
void *GetCoFaceTiles(u16 co)
{
    return ((u32)(GetCoGraphicsId(co) << CO_GRAPHICS_ID_SHIFT) >> CO_FACE_PICTURE_SHIFT) + gCoFaceTiles;
}

/*
 * Returns the address of the large portrait data of a CO; the second argument chooses one of its
 * five pictures.
 */
void *GetCoPortraitTiles(u8 co, u8 expression)
{
    s32 graphicsId;

    graphicsId = ((s32 (*)(u8))GetCoGraphicsId)(co);
    return gCoPortraitTiles[graphicsId * 5 + expression];
}

/* Returns the address of the 16-colour palette used by the pictures of a CO. */
void *GetCoPalette(u16 co)
{
    return ((u32)(GetCoGraphicsId(co) << CO_GRAPHICS_ID_SHIFT) >> CO_PALETTE_SHIFT) + gCoPalettes;
}

/* Queues the copy of the face tiles of a CO to sprite video memory at a tile number. */
void LoadCoFaceTiles(u16 co, u16 tileNumber)
{
    QueueCopy(GetCoFaceTiles(co), (void *)((tileNumber << 5) + OBJ_VRAM_BASE), CO_FACE_PICTURE_SIZE);
}

/* Loads the palette of a CO into a sprite palette number. */
void LoadCoSpritePalette(u16 co, u16 paletteNumber)
{
    LoadPalette(GetCoPalette(co), (u16)((paletteNumber + CO_PALETTE_FIRST_SPRITE) << 5), CO_PALETTE_SIZE);
}
