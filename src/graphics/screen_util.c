/*
 * Screen and graphics helpers: loading CO portraits, face and icon graphics and palettes,
 * player rank and score graphics, background pictures, clearing tiles, iterating over tasks
 * by script, and installing display interrupt handlers.
 */

#include "system.h"
#include "graphics.h"
#include "map.h"
#include "co.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "lib.h"

#define TASK_SLOTS        40
#define SPRITE_TILE_MASK  0x3FF
#define PALETTE_SLOT_MASK 0xF

extern char *gRankSmallGraphics[];
extern char *gRankLargeGraphics[];
extern volatile u32 gScoreDigitTiles;

/* ---- constants used only by this file ---- */
#define LAST_TASK_OFFSET        0xEA0
#define PALETTE_SIZE            0x20
#define FIRST_SPRITE_PALETTE    0x10
#define BG_TILE_VRAM            0x06000000
#define OBJ_TILE_VRAM           0x06010000
#define OBJ_TILE_VRAM_FLAG      0x10000
#define DMA3_REGS               ((vu32 *)0x040000D4)
#define DISPSTAT_ADDR           0x04000004
#define SMALL_FACE_SPRITE_SIZE  0x100
#define FACE_SPRITE_SIZE        0x200
#define ICON_SPRITE_SIZE        0x80
#define SCORE_DIGIT_SPRITE_SIZE 0x580
#define PLAYER_RANK_ICON_SIZE   0x100
#define PORTRAIT_CHUNK_SIZE     0xC0
#define PORTRAIT_DEST_STRIDE    0x100
#define PORTRAIT_CHUNKS         6
#define OBJ_TILE_ADDRESS_MASK   0x1FFE0
#define DMA_FILL_64_TILES       0x81000400
#define DMA_FILL_ONE_TILE       0x81000010
#define TILEMAP_WIDTH           32
#define SCREEN_CENTER_X         0x78
#define SCREEN_CENTER_Y         0x50
#define FIXED_POINT_ONE         0x100

/* More constants used only by this file. */
#define DISPSTAT_VCOUNT_IRQ 0x20
#define DISPSTAT_HBLANK_IRQ 0x10

/* Loads the 16-colour palette of a CO into sprite palette slot arg1. */
void LoadCoSpritePalette_ScreenUtil(s32 co, s32 paletteSlot)
{
    s16 slot;
    s32 maskedSlot;

    maskedSlot = paletteSlot & PALETTE_SLOT_MASK;
    LoadPalette(GetCoPalette(co), ((slot = maskedSlot) + FIRST_SPRITE_PALETTE) << 5, PALETTE_SIZE);
}

/*
 * Queues the copy of CO arg0's 8-tile face picture (the smaller of the two face sizes) to sprite
 * tile arg1, or clears those tiles if arg0 is negative.
 */
void LoadCoSmallFaceSpriteTiles(s32 co, s32 tile)
{
    s32 tileIndex;

    tileIndex = SPRITE_TILE_MASK & tile;
    if (co < 0)
    {
        QueueClear16((tileIndex << 5) + OBJ_TILE_VRAM, SMALL_FACE_SPRITE_SIZE);
        return;
    }
    QueueCopy(GetCoFaceSpriteTiles((u8)co), (void *)(((tileIndex << 5) | OBJ_TILE_VRAM_FLAG) + BG_TILE_VRAM),
              SMALL_FACE_SPRITE_SIZE);
}

/* Queues the copy of CO arg0's 16-tile face picture to sprite tile arg1. */
void LoadCoFaceSpriteTiles(u32 co, u32 tile)
{
    s32 tileIndex;

    tileIndex = SPRITE_TILE_MASK & tile;
    QueueCopy((const void *)GetCoFaceTiles((u16)co),
              (void *)(((tileIndex << 5) | OBJ_TILE_VRAM_FLAG) + BG_TILE_VRAM), FACE_SPRITE_SIZE);
}

/*
 * Decompresses the large portrait of CO arg0, picture arg1 (probably the expression), directly to
 * sprite tile arg2.
 */
void LoadCoPortraitSpriteTiles(s32 co, s32 picture, u32 tile)
{
    u32 tileIndex = tile & SPRITE_TILE_MASK;

    Decompress((u8 *)GetCoPortraitTiles((u8)co, (u8)picture), (tileIndex << 5) + OBJ_TILE_VRAM);
}

/*
 * Clears a 64x64 sprite area at tile arg2 and, if CO arg0 is not negative, places its 48x48
 * portrait (picture arg1) in the centre.
 */
void LoadCenteredCoPortraitSpriteTiles(s32 co, s32 picture, u32 tile)
{
    vu32 *dma;
    vu16 fill;
    s32 tileIndex;
    s32 dest;
    u8 *portraitChunk;
    s32 i;

    tileIndex = tile & SPRITE_TILE_MASK;
    fill = 0;
    dma = (vu32 *)0x040000D4;
    dma[0] = (u32)&fill;
    dma[1] = (tileIndex << 5) + 0x06010000;
    dma[2] = 0x81000400;
    dma[2];
    if (co >= 0)
    {
        Decompress((u8 *)GetCoPortraitTiles((u8)co, (u8)picture), (s32)&gSaveImage);
        dest = ((tileIndex + 9) << 5) + 0x10000;
        portraitChunk = &gSaveImage;
        i = 5;
loop:
        QueueCopy(portraitChunk, (void *)((dest & 0x1FFE0) + 0x06000000), 0xC0);
        dest += 0x100;
        portraitChunk += 0xC0;
        i -= 1;
        if (i >= 0)
            goto loop;
    }
}

/*
 * Queues the copy of CO arg0's small 4-tile icon to sprite tile arg1, or clears those tiles if
 * arg0 is negative.
 */
void LoadCoIconSpriteTiles(s32 co, s32 tile)
{
    s32 tileIndex;

    tileIndex = SPRITE_TILE_MASK & tile;
    if (co < 0)
    {
        QueueClear16((tileIndex << 5) + OBJ_TILE_VRAM, ICON_SPRITE_SIZE);
        return;
    }
    QueueCopy((co << 7) + &gCoIconTiles, (void *)(((tileIndex << 5) | OBJ_TILE_VRAM_FLAG) + BG_TILE_VRAM),
              ICON_SPRITE_SIZE);
}

/*
 * Loads the fixed 16-colour palette, probably that of the small CO icons, into the given sprite
 * palette slot.
 */
void LoadCoIconSpritePalette(s32 paletteSlot)
{
    s32 slot = paletteSlot & PALETTE_SLOT_MASK;

    LoadPalette((s32)&gCoIconPalette, (slot + FIRST_SPRITE_PALETTE) * PALETTE_SIZE, PALETTE_SIZE);
}

/*
 * Removes the update function of every task whose script is arg0, so that each one continues with
 * its next script command (usually its closing steps).
 */
void ClearTaskUpdateFunctionsByScript(s32 script)
{
    u8 *taskArray;
    struct Task *task;
    s32 i;

    i = TASK_SLOTS - 1;
    taskArray = (u8 *)gTasks;
    task = (struct Task *)(taskArray + LAST_TASK_OFFSET);
    do
    {
        if ((s32)task->script == script)
        {
            ClearTaskUpdateFunction(i);
        }
        task--;
        i--;
    } while (i >= 0);
}

/* Returns a pointer to the last task in the array whose script is arg0, or 0 if there is none. */
struct Task *FindTaskPointerByScript(s32 script)
{
    u8 *base;
    struct Task *task;
    struct Task *foundTask;
    s32 i;

    i = TASK_SLOTS - 1;
    base = (u8 *)gTasks;
    task = (struct Task *)(base + 0xEA0);
loop:
    if ((s32)task->script == script)
    {
        foundTask = task;
        goto done;
    }
    task--;
    i--;
    if (i >= 0)
    {
        goto loop;
    }
    foundTask = 0;
done:
    return foundTask;
}

/*
 * Immediately runs the script step of every task whose script is arg0, without waiting for the
 * normal task update.
 */
void RunTasksByScript(s32 script)
{
    u8 *taskArray;
    struct Task *task;
    s32 i;

    i = TASK_SLOTS - 1;
    taskArray = (u8 *)gTasks;
    task = (struct Task *)(taskArray + LAST_TASK_OFFSET);
    do
    {
        if ((s32)task->script == script)
        {
            RunTaskScript(i);
        }
        task--;
        i--;
    } while (i >= 0);
}

/*
 * Gives task arg0 (a pointer) the new script arg1, starting from its first command, and clears its
 * update function and delay.
 */
void SetTaskScript(struct Task *task, s32 script)
{
    task->script = (void *)script;
    task->command = (void *)script;
    task->updateFunction = 0;
    task->delay = 0;
}

/* Ends every task whose script is not arg0. */
void EndOtherTasks(s32 script)
{
    u8 *taskArray;
    struct Task *task;
    s32 i;

    i = TASK_SLOTS - 1;
    taskArray = (u8 *)gTasks;
    task = (struct Task *)(taskArray + LAST_TASK_OFFSET);
    do
    {
        if ((s32)task->script != script)
        {
            EndTask(i);
        }
        task--;
        i--;
    } while (i >= 0);
}

/*
 * Queues the copy of the 8-tile icon of player rank group arg0 (stored after the first 6 pictures
 * of the set) to sprite tile arg1.
 */
void LoadPlayerRankGroupIconTiles(s32 group, s32 tile)
{
    s32 tileIndex;

    tileIndex = SPRITE_TILE_MASK & tile;
    QueueCopy(((group + 6) << 8) + &gPlayerRankIconTiles,
              (void *)(((tileIndex << 5) | OBJ_TILE_VRAM_FLAG) + BG_TILE_VRAM), PLAYER_RANK_ICON_SIZE);
}

/*
 * Decompresses the picture for player rank group arg0, probably part of the rank title, to sprite
 * tile arg1.
 */
void LoadPlayerRankTitleGroupTiles(s32 group, s32 tile)
{
    char *dest;
    s32 tileIndex;

    tileIndex = tile & SPRITE_TILE_MASK;
    ((void (*)(void *, void *))DecompressNow)(gPlayerRankTitleGroupGraphics[group],
                                              (void *)(((tile & SPRITE_TILE_MASK) << 5) + 0x06010000));
    do
    {
    } while (0);
    dest = (char *)((tileIndex << 5) + 0x06010000);
}

/*
 * Queues the copy of a fixed 44-tile set, probably the score digits and the sign after them, to
 * sprite tile arg0; used by the screens that show a score.
 */
void LoadScoreDigitSpriteTiles(s32 tile)
{
    s32 tileIndex;

    tileIndex = SPRITE_TILE_MASK & tile;
    QueueCopy((const void *)&gScoreDigitTiles,
              (void *)((OBJ_TILE_VRAM_FLAG | (tileIndex << 5)) + BG_TILE_VRAM), SCORE_DIGIT_SPRITE_SIZE);
}

/* Returns the decompressed size stored in the header of compressed compressedData. */
u32 GetDecompressedSize(u32 *compressedData)
{
    return (u32)*compressedData >> 8;
}

/*
 * Copies a tilemap block, whose width is in its first byte, into a 32-column tilemap at x, y for
 * the given number of rows, adding attr to each entry.
 */
void DrawTilemapRect_ScreenUtil(u16 *dest, u16 *tiles, u16 x, u16 y, u16 height, u16 attr)
{
    u16 width = *(u8 *)tiles;
    u16 *base = dest + x + y * TILEMAP_WIDTH;

    tiles++;
    for (x = 0; x < height; x++)
    {
        dest = base + x * TILEMAP_WIDTH;
        for (y = 0; y < width; y++)
        {
            *dest++ = *tiles++ + attr;
        }
    }
}

/*
 * Decompresses the large picture of CO arg0 to background tile arg1 and loads the CO's palette
 * into background palette slot arg2.
 */
void LoadCoBgPicture(s32 co, s32 tile, s32 paletteSlot)
{
    struct CoGraphics *coGraphics = gCoGraphics;

    ((s32 (*)(s32, s32))DecompressNow)((s32)coGraphics[co].portraitGraphics, (tile << 5) + BG_TILE_VRAM);
    LoadPalette(GetCoPalette(co), (u16)(paletteSlot << 5), PALETTE_SIZE);
}

/* Fills one 32-byte background tile, number arg0, with zero by DMA. */
u32 ClearBgTile(s32 tile)
{
    u8 zero;
    volatile u32 *dma;

    *(s16 *)&zero = 0;
    dma = DMA3_REGS;
    dma[0] = (u32)&zero;
    dma[1] = (tile << 5) + BG_TILE_VRAM;
    dma[2] = DMA_FILL_ONE_TILE;
    return dma[2];
}

/*
 * Installs arg0 as the vertical line match interrupt handler and enables that interrupt, or
 * disables the interrupt if arg0 is 0.
 */
void SetVCountHandler(s32 handler)
{
    if (handler != 0)
    {
        (*(u16 *)0x04000200) |= 4;
        gDispStat |= 0x20;
        SetInterruptHandler_Interrupt(2, (void *)handler);
        return;
    }
    (*(u16 *)0x04000200) &= 0xFFFB;
    gDispStat &= -0x21;
}

/*
 * Installs arg0 as the horizontal blank interrupt handler and enables that interrupt, or disables
 * the interrupt if arg0 is 0.
 */
void SetHBlankHandler(s32 handler)
{
    if (handler != 0)
    {
        (*(u16 *)0x04000200) |= 2;
        gDispStat |= 0x10;
        SetInterruptHandler_Interrupt(1, (void *)handler);
        return;
    }
    (*(u16 *)0x04000200) &= 0xFFFD;
    gDispStat &= -0x11;
}

/*
 * Sets the screen line at which the vertical line match interrupt occurs, writing directly to the
 * display status register.
 */
void SetVCountLine(u32 line)
{
    vu16 *dispstat = (vu16 *)DISPSTAT_ADDR;
    u8 *low = (u8 *)DISPSTAT_ADDR;

    line = (u16)((line << 8) | *low);
    *dispstat = line;
}

/* Resets backgrounds 2 and 3 to normal size and no rotation, centred on the screen. */
void ResetBgAffine(void)
{
    struct
    {
        s32 texX;
        s32 texY;
        u16 scrX;
        u16 scrY;
        u16 scaleX;
        u16 scaleY;
        u16 theta;
    } local;

    local.texX = SCREEN_CENTER_X << 8;
    local.texY = SCREEN_CENTER_Y << 8;
    local.scrX = SCREEN_CENTER_X;
    local.scrY = SCREEN_CENTER_Y;
    local.scaleX = FIXED_POINT_ONE;
    local.scaleY = FIXED_POINT_ONE;
    local.theta = 0;
    BgAffineSet(&local, &gBg2Affine, 1);
    BgAffineSet(&local, &gBg3Affine, 1);
}

/*
 * Decompresses the title picture of campaign mission arg0 to background tile arg1; used by the
 * credits.
 */
void LoadCampaignMissionTitleBgTiles(u16 mission, s32 tile)
{
    ((s32 (*)(s32, s32))DecompressNow)(GetCampaignMissionTitleGraphics(mission), (tile << 5) + BG_TILE_VRAM);
}

/*
 * Loads the first of the menu entry palettes into background palette slot arg0 for the credits
 * screen.
 */
void LoadCreditsBgPalette(s32 paletteSlot)
{
    LoadPalette((s32)&gMenuEntryPalettes, (u16)(paletteSlot << 5), PALETTE_SIZE);
}

/*
 * Decompresses the small and large pictures of rank arg0 to background tiles, the small one at
 * tile arg1 and the large one 8 tiles further.
 */
void LoadRankBgTiles(s32 rank, s32 tile)
{
    ((void (*)(void *, void *))DecompressNow)(gRankSmallGraphics[rank], (void *)((tile << 5) + BG_TILE_VRAM));
    ((void (*)(void *, void *))DecompressNow)(gRankLargeGraphics[rank],
                                              (void *)(((tile + 8) << 5) + BG_TILE_VRAM));
}

/* Calls function arg1 with a pointer to each task whose script is arg0. */
void CallForEachTaskByScript(s32 script, s32 (*callback)(s32 *))
{
    u8 *taskArray;
    struct Task *task;
    s32 i;

    i = TASK_SLOTS - 1;
    taskArray = (u8 *)gTasks;
    task = (struct Task *)(taskArray + LAST_TASK_OFFSET);
    do
    {
        if ((s32)task->script == script)
        {
            callback((s32 *)task);
        }
        task--;
        i--;
    } while (i >= 0);
}

/*
 * Makes task arg0 (a pointer) continue from script command arg1 without changing the script that
 * identifies it, and clears its update function and delay.
 */
void SetTaskScriptPosition_ScreenUtil(struct Task *task, s32 command)
{
    task->command = (void *)command;
    task->updateFunction = 0;
    task->delay = 0;
}

/* Returns a pointer to the task being run. */
struct Task *GetCurrentTask(void)
{
    return &gTasks[gCurrentTask];
}
