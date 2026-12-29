/*
 * Screen callbacks: installs the main loop and vertical blank callbacks of the map, menu and
 * battle screens, runs the current vertical blank callback, and animates the two small tile
 * animations shown on the map screen.
 */

#include "system.h"
#include "map.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "campaign.h"
#include "link.h"
#include "title.h"
#include "sound.h"

/* Frame and vertical blank callbacks are stored as thumb addresses: function address plus 1. */
#define CALLBACK_ADDRESS(callback) ((s32) & (callback) + 1)

#define TILE_BYTE_SIZE 0x20 /* 32 bytes: one 4bpp 8x8 tile */

/* Animation of the small down arrow and of the two tiles next to it. */
#define ARROW_CYCLE_LENGTH     46U /* frames in a full cycle */
#define ARROW_FIRST_FRAME_END  11  /* frames 0 to 11 show the first frame */
#define ARROW_SECOND_FRAME_END 17  /* frames 12 to 17 show the middle frame */
#define ARROW_THIRD_FRAME_END  39  /* frames 18 to 39 show the last frame, 40 to 45 the middle */
#define ARROW_FRAME_COUNT      3   /* frames in each of the two blocks of tiles */
#define ARROW_TILE_FRAME_SIZE  TILE_BYTE_SIZE
#define ARROW_PAIR_FRAME_SIZE  (TILE_BYTE_SIZE * 2)
#define ARROW_TILE_VRAM        0x06003920
#define ARROW_PAIR_VRAM        0x06003940

/* Animation of three tiles of the map screen: shown, changed once, then blanked. */
#define TILES_FLASH_CYCLE_LENGTH 50U
#define TILES_FLASH_CHANGE_FRAME 20         /* the third tile is replaced */
#define TILES_FLASH_BLANK_FRAME  40         /* all three tiles are blanked */
#define TILES_FLASH_VRAM         0x0600E5A0 /* three consecutive tiles */

enum
{
    ARROW_FRAME_FIRST = 0,
    ARROW_FRAME_MIDDLE = 1,
    ARROW_FRAME_LAST = 2
};

extern u8 gArrowTiles;
extern u8 gBlankTile[];
extern u8 gBlinkingMapTiles[];
extern u16 gFrameSkipMask;
extern void (*gVBlankCallback)(void);

/*
 * Sets the usual layers, registers the map screen's animations (units, terrain, weather,
 * buildings, palettes) to run every frame, and installs the map versions of the main and vertical
 * blank callbacks.
 */
void SetMapScreenCallbacks(void)
{
    SetDefaultLayers();
    ClearFrameCallbacks();
    AddFrameCallback(CALLBACK_ADDRESS(UpdateUnitIdleAnimation));
    AddFrameCallback(CALLBACK_ADDRESS(UpdateTerrainAnimation));
    AddFrameCallback(CALLBACK_ADDRESS(AnimateArrowTiles));
    AddFrameCallback(CALLBACK_ADDRESS(BlinkMapTiles));
    AddFrameCallback(CALLBACK_ADDRESS(UpdateWeatherParticles));
    AddFrameCallback(CALLBACK_ADDRESS(AnimateBuildingSprites));
    AddFrameCallback(CALLBACK_ADDRESS(PulseCoPowerArmyPalettes));
    AddFrameCallback(CALLBACK_ADDRESS(AnimateCursorPalette));
    AddFrameCallback(CALLBACK_ADDRESS(AnimateCoPowerMeterColor));
    SetVBlankCallback(CALLBACK_ADDRESS(UpdateMapVBlank));
    SetMainCallback(CALLBACK_ADDRESS(UpdateMapFrame));
}

/*
 * Removes all repeated callbacks and installs the ordinary main and vertical blank callbacks used
 * by menus and other screens without a map.
 */
void SetMenuScreenCallbacks(void)
{
    ClearFrameCallbacks();
    SetVBlankCallback(CALLBACK_ADDRESS(UpdateMenuVBlank));
    SetMainCallback(CALLBACK_ADDRESS(UpdateMenuFrame));
}

/* Sets the function called continuously by the main loop; 0 means none. */
void SetMainCallback(s32 callback)
{
    gMainCallback = callback;
}

/* Sets the function called at each vertical blank interrupt; 0 means none. */
void SetVBlankCallback(s32 callback)
{
    gVBlankCallback = (void (*)(void))callback;
}

/* Returns the function currently called by the main loop. */
u32 GetMainCallback(void)
{
    return gMainCallback;
}

/* Returns the function currently called at each vertical blank. */
u32 GetVBlankCallback(void)
{
    return (u32)gVBlankCallback;
}

/* Vertical blank interrupt handler: calls the current vertical blank callback if there is one. */
void RunVBlankCallback(void)
{
    if (gVBlankCallback != NULL)
    {
        gVBlankCallback();
    }
}

/*
 * Copies one of the 3 animation frames of the small down arrow, and of the two tiles next to it, to
 * background tile memory on a 46-frame cycle.
 */
void AnimateArrowTiles(void)
{
    s32 sourceOffset;
    u32 arrowFrame;
    u32 cycleFrame;

    cycleFrame = gFrameCounter % ARROW_CYCLE_LENGTH;
    arrowFrame = cycleFrame;
    if (arrowFrame <= ARROW_FIRST_FRAME_END)
    {
        arrowFrame = ARROW_FRAME_FIRST;
    }
    else if (arrowFrame > ARROW_SECOND_FRAME_END)
    {
        if (arrowFrame <= ARROW_THIRD_FRAME_END)
        {
            arrowFrame = ARROW_FRAME_LAST;
        }
        else
        {
            arrowFrame = ARROW_FRAME_MIDDLE;
        }
    }
    else
    {
        arrowFrame = ARROW_FRAME_MIDDLE;
    }
    CopyMemory(arrowFrame * ARROW_TILE_FRAME_SIZE + (&gArrowTiles), ARROW_TILE_VRAM, ARROW_TILE_FRAME_SIZE);
    sourceOffset = arrowFrame * ARROW_PAIR_FRAME_SIZE + ARROW_FRAME_COUNT * TILE_BYTE_SIZE;
    CopyMemory(sourceOffset + (&gArrowTiles), ARROW_PAIR_VRAM, ARROW_PAIR_FRAME_SIZE);
}

/*
 * On a 50-frame cycle, shows three background tiles of the map screen, changes the third at frame
 * 20 and blanks all three at frame 40.
 */
void BlinkMapTiles(void)
{
    u8 *source;
    u32 frame;

    frame = gFrameCounter % TILES_FLASH_CYCLE_LENGTH;
    switch (frame)
    {
    case 0:
        source = gBlinkingMapTiles;
        CopyMemory(source, TILES_FLASH_VRAM, TILE_BYTE_SIZE);
        source += TILE_BYTE_SIZE;
        CopyMemory(source, TILES_FLASH_VRAM + TILE_BYTE_SIZE, TILE_BYTE_SIZE);
        CopyMemory(source, TILES_FLASH_VRAM + TILE_BYTE_SIZE * 2, TILE_BYTE_SIZE);
        break;
    case TILES_FLASH_CHANGE_FRAME:
        CopyMemory(gBlinkingMapTiles, TILES_FLASH_VRAM + TILE_BYTE_SIZE * 2, TILE_BYTE_SIZE);
        break;
    case TILES_FLASH_BLANK_FRAME:
        CopyMemory(gBlankTile, TILES_FLASH_VRAM, TILE_BYTE_SIZE);
        CopyMemory(gBlankTile, TILES_FLASH_VRAM + TILE_BYTE_SIZE, TILE_BYTE_SIZE);
        CopyMemory(gBlankTile, TILES_FLASH_VRAM + TILE_BYTE_SIZE * 2, TILE_BYTE_SIZE);
        break;
    }
}

/*
 * Vertical blank callback of menus and ordinary screens: if a frame is ready, sends sprites,
 * display registers, queued copies and tilemaps to the hardware, then advances sprite animations,
 * the frame counter and sound.
 */
void UpdateMenuVBlank(void)
{
    UpdateSoundVSync();
    UpdateLink();
    RunFrameCallbacks();
    CopyReservedSpriteOam();
    ResetReservedSpriteOam();
    if (gIsFrameReady != 0)
    {
        gIsFrameReady = 0;
        CopyQueuedSpriteOam();
        CommitDisplayRegisters();
        FlushTransferQueue();
        CopyPendingTilemaps();
        RunDeferredCallbacks();
    }
    else
    {
        /* Writing the flag back to itself has no effect: needed to match. */
        gIsFrameReady = gIsFrameReady;
    }
    UpdateSprites();
    gFrameCounter += 1;
    UpdateSound();
}

/*
 * Main callback of menus and ordinary screens: once the last frame has been shown, reads the keys,
 * runs events and tasks, draws the sprites and marks the new frame as ready.
 */
void UpdateMenuFrame(void)
{
    if (gIsFrameReady == 0)
    {
        ResetOamBuffer();
        ReadKeys();
        ReadBattleKeys();
        UpdateEvents();
        RunAllTasks();
        DrawSprites();
        FlushSpriteQueue();
        MainCallbackStub();
        gIsFrameReady = 1;
    }
}

/*
 * Vertical blank callback of the map screen: same work as the menu version, but copies requested
 * meanwhile are done at once instead of being queued.
 */
void UpdateMapVBlank(void)
{
    gCopyImmediately = 1;
    UpdateSoundVSync();
    UpdateLink();
    RunFrameCallbacks();
    CopyReservedSpriteOam();
    ResetReservedSpriteOam();
    /* The frame flag is read and written as volatile in this callback: needed to match. */
    if (*(vu8 *)&gIsFrameReady != 0)
    {
        gIsFrameReady = 0;
        CopyQueuedSpriteOam();
        CommitDisplayRegisters();
        FlushTransferQueue();
        CopyPendingTilemaps();
        RunDeferredCallbacks();
    }
    else
    {
        gIsFrameReady = 0;
    }
    UpdateSprites();
    gFrameCounter += 1;
    UpdateSound();
    gCopyImmediately = 0;
}

/*
 * Main callback of the map screen: reads the keys, runs events, the current turn state and tasks,
 * draws newly scrolled map edges, buildings and sprites, and marks the new frame as ready.
 */
void UpdateMapFrame(void)
{
    s32 turnUpdateState;

    if (gIsFrameReady == 0)
    {
        if (!(gFrameCounter & *(vu16 *)&gFrameSkipMask))
        {
            ResetQueuedSpriteOam();
            ReadKeys();
            ReadBattleKeys();
            UpdateEvents();
            turnUpdateState = gIsTurnUpdateEnabled;
            if (turnUpdateState != 0)
            {
                if (turnUpdateState == 1)
                {
                    UpdateTurnState();
                }
            }
            RunAllTasks();
            DrawScrolledMapEdges();
            QueueBuildingSprites();
            DrawSprites();
            FlushSpriteQueue();
            MainCallbackStub();
            gIsFrameReady = 1;
        }
    }
}

/*
 * Vertical blank callback of the combat animation: sends the finished frame to the hardware,
 * clears the sprite buffer, then advances sprite animations, the frame counter and sound.
 */
void UpdateBattleVBlank(void)
{
    UpdateSoundVSync();
    UpdateLink();
    RunFrameCallbacks();
    CopyReservedSpriteOam();
    ResetReservedSpriteOam();
    if (gIsFrameReady != 0)
    {
        gIsFrameReady = 0;
        CopyQueuedSpriteOam();
        CommitDisplayRegisters();
        FlushTransferQueue();
        CopyPendingTilemaps();
        RunDeferredCallbacks();
        ResetOamBuffer();
    }
    else
    {
        /* Writing the flag back to itself has no effect: needed to match. */
        gIsFrameReady = gIsFrameReady;
    }
    UpdateSprites();
    gFrameCounter += 1;
    UpdateSound();
}

/*
 * Main callback of the combat animation: reads the keys, runs events and tasks, draws the sprites
 * and marks the new frame as ready.
 */
void UpdateBattleFrame(void)
{
    if (gIsFrameReady == 0)
    {
        if (!(gFrameCounter & *(vu16 *)&gFrameSkipMask))
        {
            ReadKeys();
            ReadBattleKeys();
            UpdateEvents();
            RunAllTasks();
            DrawSprites();
            FlushSpriteQueue();
            MainCallbackStub();
            gIsFrameReady = 1;
        }
    }
}

/* Sets the frame skip mask for the combat animation; the value is 0, so no frame is skipped. */
void SetBattleFrameSkip(void)
{
    gFrameSkipMask = 0;
}

/* Sets the frame skip mask back to 0, so that the game is updated every frame. */
void ResetFrameSkip(void)
{
    gFrameSkipMask = 0;
}
