/*
 * Link cable menus: background and window setup, graphics of the link screens, player list,
 * exchange of map information, and transfer of map data.
 */

#include "system.h"
#include "text.h"
#include "co.h"
#include "battle.h"
#include "menu.h"
#include "link.h"
#include "save.h"
#include "title.h"
#include "sound.h"

extern u16 gLinkBackgroundPatternTop[];
extern u16 gLinkBackgroundPatternBottom[];
extern u16 gLinkBackgroundMotifTop[];
extern u16 gLinkBackgroundMotifBottom[];
extern u8 gLinkBackgroundMotifColumns[];
extern u16 gLinkMenuWindowRects[];
extern u8 gLinkBackgroundTiles;
extern u8 gLinkBackgroundPalette;
extern u8 gLinkPlayerStatusPalette[];
extern u8 gLinkUnselectableTextPalette;
extern u8 gMapTransferUnitTiles;
extern u8 gLinkPlayerIconBounceOffsets[];
extern u8 gLinkPreparationTaskScript;
extern u8 gLinkScreenTitleTaskScript;
extern u8 gMapTransferProgressBarTaskScript;
extern u8 gMapTransferTestText;
extern s32 *gMapTransferUnitSpriteFrames[];
extern u8 gUnlockedCoFlags[];
extern u8 gOwnedMapFlags[];

/* Bit fields of the register that chooses the layers shown outside the windows (WINOUT). */
struct WindowOutsideControl
{
    u8 outsideBg0 : 1;
    u8 outsideBg1 : 1;
    u8 outsideBg2 : 1;
    u8 outsideBg3 : 1;
    u8 outsideSprites : 1;
    u8 outsideBlend : 1;
    u8 outsideUnused : 2;
    u8 spriteWindowBg0 : 1;
    u8 spriteWindowBg1 : 1;
    u8 spriteWindowBg2 : 1;
    u8 spriteWindowBg3 : 1;
    u8 spriteWindowSprites : 1;
    u8 spriteWindowBlend : 1;
    u8 spriteWindowUnused : 2;
};

union WindowOutsideControlBuf
{
    struct WindowOutsideControl bits;
    u16 raw;
};

/* Status shown next to a link player, by playerStatus of struct LinkState. */
struct LinkStatusTexts
{
    u8 *texts[5];
};

extern struct LinkStatusTexts gLinkStatusTexts;

/* Map information sent to the other consoles: progress flags, then three design map summaries. */
struct LinkMapInfoPacketData
{
    struct LinkSharedMapFlags flags;
    struct LinkDesignMapSummary summaries[3];
};

extern struct LinkMapInfoPacketData gLinkMapInfoPacketData;
extern struct LinkControlPacket gLinkMapInfoPacket;

/* A volatile one-byte bitfield: writing it makes the compiler read the byte first. */
struct LinkByteField
{
    vu8 value : 8;
} __attribute__((packed));

/* Shadow of struct LinkState with all fields volatile, as the link state was declared when read here. */
struct VolatileLinkState
{
    volatile u8 linkMode;
    volatile u8 mode;
    volatile u16 serialStatus;
    volatile u16 step;
    volatile s8 localPlayer;
    volatile u8 connectedPlayerCount;
    volatile u8 detectedMask;
    volatile u8 connectedMask;
    volatile u8 playerStatus[4];
    volatile u16 lastReceivedWords[4];
    volatile u8 timeoutCounters[4];
    volatile u8 updatesSinceInterrupt;
    volatile u8 keyMismatchCount;
    volatile u8 acknowledgedMask;
    volatile u8 resendTimer;
    volatile u8 sendCount;
};

#define LINK_STATE ((struct VolatileLinkState *)gLinkState)

/* All the blocks of gLinkSharedMapInfo: flags, then the design maps of the four players. */
struct LinkSharedMaps
{
    struct LinkSharedMapFlags flags;
    struct DesignMapInfo designMaps[12];
};

#define LINK_PLAYER_COUNT 4

/* Kind of link screen, first field of struct LinkState. */
#define LINK_MODE_MULTI_PAK  1
#define LINK_MODE_SINGLE_PAK 2
#define LINK_MODE_MAP_TRADE  3

/* Connection steps of struct LinkState. */
#define LINK_STEP_STARTED 6
#define LINK_STEP_FAILED  7

/* playerListMode of struct LinkMenuState. */
#define PLAYER_LIST_ALL        0
#define PLAYER_LIST_CONNECTED  1
#define PLAYER_LIST_ICONS_ONLY 2
#define PLAYER_LIST_HIDDEN     3

/* Entries of gLinkMessages. */
#define LINK_MESSAGE_PREPARING        0
#define LINK_MESSAGE_WAIT_FOR_PLAYERS 1
#define LINK_MESSAGE_READY_TO_START   2
#define LINK_MESSAGE_PLEASE_WAIT      3
#define LINK_MESSAGE_SENDING_MAP      9
#define LINK_MESSAGE_RECEIVING_MAP    10
#define LINK_MESSAGE_NONE             0x10

/* Width in cells of a background tilemap, sizes in bytes of a 16-color palette and of a tile. */
#define TILEMAP_WIDTH 32
#define PALETTE_SIZE  0x20
#define TILE_SIZE     0x20

/* Places in the palettes and in video memory, and palette bits of a tilemap cell. */
#define BG_PALETTE_OFFSET(number) ((number) * PALETTE_SIZE)
#define SPRITE_PALETTE(number)    ((0x10 + (number)) * PALETTE_SIZE)
#define BG_TILE_ADDRESS(tile)     (0x06008000 + (tile) * TILE_SIZE)
#define SPRITE_TILE_ADDRESS(tile) (0x06010000 + (tile) * TILE_SIZE)
#define TILE_PALETTE(number)      ((number) << 12)

/* Entries of gSpriteGraphicsInfo: one picture per link player in each group. */
#define PICTURE_LINK_PLAYER_ICONS 0x62
#define PICTURE_LINK_LOCAL_PLAYER 0x69

/* Link screens: title numbers with their sprite tile and palette, and layout of the link pages. */
#define LINK_TITLE_MULTI_PAK      0x12
#define LINK_TITLE_SINGLE_PAK     0x13
#define LINK_TITLE_MAP_TRADE      0x14
#define LINK_TITLE_SPRITE_TILE    0x189
#define LINK_TITLE_SPRITE_PALETTE 0xE

#define LINK_BLANK_TILE            0x174
#define LINK_BACKGROUND_FIRST_TILE 8

#define LINK_PLAYER_ICON_X             0x54
#define LINK_PLAYER_ICON_Y             0x30
#define LINK_PLAYER_BOUNCE_Y           0x28
#define LINK_PLAYER_ICON_SPACING       16
#define LINK_PLAYER_ICON_FIRST_TILE    0x179
#define LINK_PLAYER_ICON_FIRST_PALETTE 8

/* Tile and palette of a player's icon, and place in the palettes of one of its colors. */
#define LINK_PLAYER_ICON_ATTRIBUTES(player) \
    (((player) * 4 + LINK_PLAYER_ICON_FIRST_TILE) | (((player) + LINK_PLAYER_ICON_FIRST_PALETTE) << 12))
#define LINK_PLAYER_ICON_COLOR(player, color) \
    (((player) + 0x10 + LINK_PLAYER_ICON_FIRST_PALETTE) * PALETTE_SIZE + (color) * 2)
#define COLOR_SIZE 2

/* Color of a player's marker at one of the 16 steps of its blinking. */
#define MARKER_BLINK_COLOR(player, step) (((u16(*)[16])gMarkerBlinkColors)[player][step])

#define CO_PORTRAIT_TILE          0x21A
#define CO_PORTRAIT_ATTRIBUTES    (0x7C00 | CO_PORTRAIT_TILE)
#define LINK_PORTRAIT_SLIDE_START 0x174
#define LINK_PORTRAIT_Y           0x20
#define LINK_PORTRAIT_SLIDE_LIMIT 0x80
#define LINK_PORTRAIT_SLIDE_STEP  4
#define LINK_ANIMATION_FRAME_MASK 0x3F

#define LINK_STATUS_TEXT_X               0xE
#define LINK_STATUS_TEXT_Y               6
#define LINK_STATUS_TEXT_WIDTH           8
#define LINK_STATUS_TEXT_HEIGHT          2
#define LINK_STATUS_TEXT_PALETTE         0x8000
#define LINK_STATUS_UNSELECTABLE_PALETTE 0x7000

#define LINK_MESSAGE_X           3
#define LINK_MESSAGE_Y           0x11
#define LINK_MESSAGE_WIDTH       0x1A
#define LINK_MESSAGE_HEIGHT      2
#define LINK_MESSAGE_PALETTE     0x3000
#define LINK_MESSAGE_FIRST_TILE  0x130
#define LINK_MESSAGE_PRINT_SPEED 2

/* Wait for the players: longest silence accepted, signal that starts the link, and sounds. */
#define LINK_TIMEOUT_FRAMES 0x3c
#define LINK_READY_BYTE     0xff
#define SOUND_LINK_READY    0x71
#define SOUND_MAP_TRANSFER  0x6B

/* Link control packets and the value exchanged to synchronize the consoles. */
#define LINK_MAP_INFO_PACKET_TYPE 0x3B
#define LINK_MAP_INFO_PACKET_SIZE 0x84
#define LINK_CONFIRM_PACKET_TYPE  0x3A
#define LINK_CONTROL_PACKET_SIZE  4
#define LINK_SYNC_VALUE           0x5678

/* Design map summaries and the size of the data sent for a whole map. */
#define DESIGN_MAP_SLOTS        3
#define DESIGN_MAP_INFO_COUNT   12
#define DESIGN_MAP_NAME_LENGTH  17
#define MAP_CATEGORY_FLAG_BYTES 3
#define UNLOCKED_CO_FLAG_BYTES  3
#define OWNED_MAP_FLAG_BYTES    23
#define MAP_NAME_LENGTH         0x10
#define MAP_DATA_SIZE           0xA5C

/* Layout of the progress bar and unit sprite drawn during a map transfer. */
#define LINK_PROGRESS_STEP_COUNT 10
#define LINK_BAR_Y               0x38
#define LINK_BAR_START_X         0x66
#define LINK_BAR_FILL_X          0x6E
#define LINK_BAR_MARKER_X        0xBE
#define LINK_PROGRESS_PERCENT_X  0xA0
#define LINK_PROGRESS_PERCENT_Y  0x20
#define LINK_BAR_PALETTE         0x515D
#define LINK_NUMBER_SPRITE_TILES 0x127

#define LINK_TRANSFER_UNIT_PALETTE 0x41C9
#define LINK_TRANSFER_TEXT_X       0xC
#define LINK_TRANSFER_TEXT_Y       8
#define LINK_TRANSFER_TEXT_WIDTH   2
#define LINK_TRANSFER_TEXT_HEIGHT  2
#define LINK_TRANSFER_SPRITE_X     100
#define LINK_TRANSFER_SPRITE_Y     72

extern u8 gLinkPlayerListTaskScript;

/*
 * Fills the background 3 tilemap with the diagonal pattern and motifs of the link screens;
 * tileOffset is added to every tile number.
 */
void DrawLinkMenuBackground(u16 tileOffset)
{
    u16 *tilemap = gBg3TilemapBuffer;
    u32 row, column, motifColumn;
    u16 motifSelection;

    for (row = 0; row < TILEMAP_WIDTH; row += 2)
    {
        /* needed to match */
        do
        {
            for (column = 0; column < TILEMAP_WIDTH; column++)
            {
                tilemap[row * TILEMAP_WIDTH + column] =
                    gLinkBackgroundPatternTop[(column - row) & 7] + tileOffset;
                tilemap[row * TILEMAP_WIDTH + column + TILEMAP_WIDTH] =
                    gLinkBackgroundPatternBottom[(column - row) & 7] + tileOffset;
            }
        } while (0);
        if ((row & 3) == 0)
        {
            motifSelection = (row >> 2) & 1;
            for (motifColumn = 0; motifColumn < 8; motifColumn++)
            {
                tilemap[row * TILEMAP_WIDTH + motifColumn + gLinkBackgroundMotifColumns[motifSelection]] =
                    gLinkBackgroundMotifTop[motifColumn] + tileOffset;
                tilemap[row * TILEMAP_WIDTH + motifColumn + gLinkBackgroundMotifColumns[motifSelection]
                        + TILEMAP_WIDTH] = gLinkBackgroundMotifBottom[motifColumn] + tileOffset;
            }
        }
    }
    RequestBg3TilemapUpdate();
}

/*
 * Sets the color blending of the link screens: background 2 over background 3 and sprites, with
 * weights 15 and 6.
 */
void SetLinkMenuBlending(void)
{
    ResetBlendRegisters();
    gBlendCnt.effect = 1;
    gBlendCnt.firstTargetBg2 = 1;
    gBlendCnt.secondTargetSprites = 1;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendWeightA = 0xF;
    gBlendWeightB = 6;
}

/*
 * Places hardware window 1 on rectangle rectIndex of the link screen table, chooses the layers
 * shown inside and outside it, and turns on blending outside it.
 */
void SetLinkMenuWindow(s32 rectIndex)
{
    s32 rect = rectIndex * 4; /* left, top, width and height of each rectangle */
    union WindowOutsideControlBuf *outside;

    gDispCnt.window1Enabled = 1;

    gWindow1Left = gLinkMenuWindowRects[rect];
    gWindow1Right = gLinkMenuWindowRects[rect] + gLinkMenuWindowRects[rect + 2];
    gWindow1Top = gLinkMenuWindowRects[rect + 1];
    gWindow1Bottom = gLinkMenuWindowRects[rect + 1] + gLinkMenuWindowRects[rect + 3];

    gWindowInside.window1Bg0 = 1;
    gWindowInside.window1Bg1 = 1;
    gWindowInside.window1Bg2 = 1;
    gWindowInside.window1Bg3 = 1;
    gWindowInside.window1Sprites = 1;
    gWindowInside.window1Blend = 0;

    outside = (union WindowOutsideControlBuf *)&gWindowOutside;
    outside->raw = 0;
    outside->bits.outsideBg0 = 1;
    outside->bits.outsideBg1 = 0;
    outside->bits.outsideBg2 = 1;
    outside->bits.outsideBg3 = 1;
    outside->bits.outsideSprites = 1;
    outside->bits.outsideBlend = 1;

    SetLinkMenuBlending();
}

/*
 * Sets up the backgrounds and loads all tiles, palettes, the picture of CO 0, the player icons and
 * the background pattern used by the link screens.
 */
void LoadLinkMenuGraphics(void)
{
    s32 player;
    u16 tile;

    SetupBackgrounds(&gDefaultBackgroundSetup);
    ResetStringCache(0x70);
    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
    LoadDebugFont();
    LoadCursorGraphics();
    LoadCoPortraitGraphics(0, CO_PORTRAIT_TILE);
    LoadPalette(GetCoPalette(0), SPRITE_PALETTE(7), PALETTE_SIZE);
    CopyMemory(&gUnitStatusBarTiles1, SPRITE_TILE_ADDRESS(0x15D), 12 * TILE_SIZE);
    CopyMemory(&gUnitStatusBarTiles2, SPRITE_TILE_ADDRESS(0x169), 7 * TILE_SIZE);
    CopyMemory(&gUnitStatusBarTiles3, SPRITE_TILE_ADDRESS(0x170), 9 * TILE_SIZE);
    LoadPalette(&gMapIconPalette, SPRITE_PALETTE(5), PALETTE_SIZE);

    tile = LINK_PLAYER_ICON_FIRST_TILE;
    for (player = 0; player < LINK_PLAYER_COUNT; player++)
    {
        tile += LoadSpritePicture(tile, PICTURE_LINK_PLAYER_ICONS + player);
        LoadPalette((gSpriteGraphicsInfo[PICTURE_LINK_LOCAL_PLAYER + player].data.picture.palette << 5)
                        + &gSpritePalettes,
                    (u16)LINK_PLAYER_ICON_COLOR(player, 0), PALETTE_SIZE);
    }

    LoadPalette(gLinkPlayerStatusPalette, SPRITE_PALETTE(13), PALETTE_SIZE);
    LoadSpritePicture(0x14D, PICTURE_LINK_LOCAL_PLAYER + LINK_STATE->localPlayer);
    LoadPalette(
        (gSpriteGraphicsInfo[PICTURE_LINK_LOCAL_PLAYER + LINK_STATE->localPlayer].data.picture.palette << 5)
            + &gSpritePalettes,
        SPRITE_PALETTE(6), PALETTE_SIZE);
    tile = 0x1B1;
    tile += LoadSpritePicture(tile, 0x43);
    tile += LoadSpritePicture(tile, 0x44);
    LoadSpritePicture(tile, 0x45);
    LoadPalette((gSpriteGraphicsInfo[50].data.picture.palette << 5) + &gSpritePalettes, SPRITE_PALETTE(12),
                PALETTE_SIZE);
    Decompress(&gMapTransferUnitTiles, SPRITE_TILE_ADDRESS(0x1C9));
    LoadPalette(&gArmyPalettes, SPRITE_PALETTE(4), PALETTE_SIZE);
    LoadNumberSpriteTiles(LINK_NUMBER_SPRITE_TILES);
    LoadPalette(&gWindowTextPalette, BG_PALETTE_OFFSET(3), PALETTE_SIZE);
    LoadPalette(&gLinkUnselectableTextPalette, BG_PALETTE_OFFSET(7), PALETTE_SIZE);
    LoadWindowGraphics(0);
    LoadPalette(&gArmyPalettes, BG_PALETTE_OFFSET(12), PALETTE_SIZE);
    CopyMemory(&gPanelTiles, BG_TILE_ADDRESS(0), LINK_BACKGROUND_FIRST_TILE * TILE_SIZE);
    CopyMemory(&gMenuSpriteTiles, SPRITE_TILE_ADDRESS(0), 8 * TILE_SIZE);
    LoadPalette(&gPanelPalette, BG_PALETTE_OFFSET(1), PALETTE_SIZE);
    DrawTilemapRect(gBg2TilemapBuffer, &gScreenTitlePanelTilemap, 0, 1, TILE_PALETTE(1));
    DrawTilemapRect(gBg2TilemapBuffer, &gRuleDescriptionWindowTilemap, 1, 0x10, TILE_PALETTE(1));
    ((void (*)(void *, s32))DecompressNow)(&gMapListCursorTiles, SPRITE_TILE_ADDRESS(0x1B5));
    Decompress(&gLinkBackgroundTiles, BG_TILE_ADDRESS(LINK_BACKGROUND_FIRST_TILE));
    LoadPalette(&gLinkBackgroundPalette, BG_PALETTE_OFFSET(14), PALETTE_SIZE);
    DrawLinkMenuBackground(LINK_BACKGROUND_FIRST_TILE);
    LINK_STATE->sendCount = 0x10;
    gLinkMenuState->message = LINK_MESSAGE_NONE;
}

/*
 * Prepares link mode 1, very likely the versus game with one cartridge per player: resets the game
 * settings and controllers, then loads the link screen graphics.
 */
void InitMultiPakLinkScreen(void)
{
    ResetGameSettings();

    gGameState.linkPlay = 1;
    gGameState.controllers[1] = CONTROLLER_NONE;
    gGameState.controllers[2] = CONTROLLER_NONE;
    gGameState.controllers[3] = CONTROLLER_NONE;
    gGameState.controllers[4] = CONTROLLER_NONE;
    gGameState.fog = 1;
    gGameState.coPowersEnabled = 1;
    gGameState.weather = 0;
    gGameState.weatherMode = 1;

    ((struct LinkByteField *)&gLinkState->linkMode)->value = LINK_MODE_MULTI_PAK;
    gLinkMenuState->playerListMode = PLAYER_LIST_ALL;

    LoadDigitAndKatakanaCharacters(0);
    LoadLinkMenuGraphics();
}

/*
 * Prepares link mode 3, very likely the exchange of designed maps: resets the game settings and
 * controllers, then loads the link screen graphics.
 */
void InitMapTradeScreen(void)
{
    ResetGameSettings();

    gGameState.linkPlay = 1;
    gGameState.controllers[1] = CONTROLLER_NONE;
    gGameState.controllers[2] = CONTROLLER_NONE;
    gGameState.controllers[3] = CONTROLLER_NONE;
    gGameState.controllers[4] = CONTROLLER_NONE;
    gGameState.fog = 1;
    gGameState.coPowersEnabled = 1;
    gGameState.weather = 0;
    gGameState.weatherMode = 1;

    ((struct LinkByteField *)&gLinkState->linkMode)->value = LINK_MODE_MAP_TRADE;
    gLinkMenuState->playerListMode = PLAYER_LIST_ALL;

    LoadDigitAndKatakanaCharacters(0x175);
    LoadLinkMenuGraphics();
}

/*
 * Prepares link mode 2, very likely the game with a single cartridge: resets the game settings
 * and controllers, then loads the link screen graphics.
 */
void InitSinglePakLinkScreen(void)
{
    ResetGameSettings();

    gGameState.linkPlay = 1;
    gGameState.controllers[1] = CONTROLLER_NONE;
    gGameState.controllers[2] = CONTROLLER_NONE;
    gGameState.controllers[3] = CONTROLLER_NONE;
    gGameState.controllers[4] = CONTROLLER_NONE;
    gGameState.fog = 1;
    gGameState.coPowersEnabled = 1;
    gGameState.weather = 0;
    gGameState.weatherMode = 1;

    ((struct LinkByteField *)&gLinkState->linkMode)->value = LINK_MODE_SINGLE_PAK;
    gLinkMenuState->playerListMode = PLAYER_LIST_ALL;

    LoadDigitAndKatakanaCharacters(0);
    LoadLinkMenuGraphics();
}

/*
 * Each frame, draws the sliding CO picture and the icons of the four link players, the local one
 * bouncing and blinking and the others coloured by connection status, then their status texts.
 */
void DrawLinkPlayerList(struct Task *task)
{
    s32 player;
    u32 frame;
    s32 iconY;
    s32 bounce;

    frame = gFrameCounter & LINK_ANIMATION_FRAME_MASK;
    DrawSprite((s16)task->work.linkPlayerList.portraitSlide + LINK_PORTRAIT_SLIDE_START, LINK_PORTRAIT_Y,
               &gCoPortraitSprite, CO_PORTRAIT_ATTRIBUTES);

    if (gLinkMenuState->playerListMode != PLAYER_LIST_HIDDEN)
    {
        for (player = 0; player < LINK_PLAYER_COUNT; player++)
        {
            if (gLinkMenuState->playerListMode == PLAYER_LIST_CONNECTED && !IsLinkPlayerConnected(player))
                continue;

            if (player == LINK_STATE->localPlayer)
            {
                switch (LINK_STATE->linkMode)
                {
                case LINK_MODE_SINGLE_PAK:
                    DrawSprite(LINK_PLAYER_ICON_X, player * LINK_PLAYER_ICON_SPACING + LINK_PLAYER_ICON_Y,
                               &gSprite16x16, LINK_PLAYER_ICON_ATTRIBUTES(player));
                    break;
                default:
                    iconY = player * LINK_PLAYER_ICON_SPACING + LINK_PLAYER_BOUNCE_Y;
                    bounce = gLinkPlayerIconBounceOffsets[(u16)(frame % 30)] - 8;
                    iconY -= bounce;
                    DrawSprite(LINK_PLAYER_ICON_X, iconY, &gSprite16x16, LINK_PLAYER_ICON_ATTRIBUTES(player));
                }
                CopyToPaletteBufferAlt(&MARKER_BLINK_COLOR(player, frame >> 2),
                                       (u16)LINK_PLAYER_ICON_COLOR(player, 1), COLOR_SIZE);
                LoadPaletteAlt(&MARKER_BLINK_COLOR(player, frame >> 2),
                               (u16)LINK_PLAYER_ICON_COLOR(player, 2), COLOR_SIZE);
            }
            else
            {
                DrawSprite(LINK_PLAYER_ICON_X, player * LINK_PLAYER_ICON_SPACING + LINK_PLAYER_ICON_Y,
                           &gSprite16x16, LINK_PLAYER_ICON_ATTRIBUTES(player));
                switch (gLinkState->playerStatus[player])
                {
                case 0:
                    CopyToPaletteBufferAlt(&gLinkPlayerStatusPalette[(player + 9) * COLOR_SIZE],
                                           (u16)LINK_PLAYER_ICON_COLOR(player, 1), COLOR_SIZE);
                    LoadPaletteAlt(&gLinkPlayerStatusPalette[(player + 9) * COLOR_SIZE],
                                   (u16)LINK_PLAYER_ICON_COLOR(player, 2), COLOR_SIZE);
                    break;
                case 1:
                case 2:
                    CopyToPaletteBufferAlt(&gLinkPlayerStatusPalette[(player + 5) * COLOR_SIZE],
                                           (u16)LINK_PLAYER_ICON_COLOR(player, 1), COLOR_SIZE);
                    LoadPaletteAlt(&gLinkPlayerStatusPalette[(player + 5) * COLOR_SIZE],
                                   (u16)LINK_PLAYER_ICON_COLOR(player, 2), COLOR_SIZE);
                    break;
                case 3:
                case 5:
                    CopyToPaletteBufferAlt(&gLinkPlayerStatusPalette[(player + 1) * COLOR_SIZE],
                                           (u16)LINK_PLAYER_ICON_COLOR(player, 1), COLOR_SIZE);
                    LoadPaletteAlt(&gLinkPlayerStatusPalette[(player + 1) * COLOR_SIZE],
                                   (u16)LINK_PLAYER_ICON_COLOR(player, 2), COLOR_SIZE);
                    break;
                case 4:
                    break;
                }
            }
        }
        DrawLinkPlayerStatusTexts(gLinkMenuState->playerListMode);
    }
    if (task->work.linkPlayerList.portraitSlide < LINK_PORTRAIT_SLIDE_LIMIT)
        task->work.linkPlayerList.portraitSlide += LINK_PORTRAIT_SLIDE_STEP;
}

/*
 * Starts the task that draws the list of link players, with the CO picture at its starting slide
 * position.
 */
void StartLinkPlayerList(void)
{
    CreateTask(&gLinkPlayerListTaskScript, 0)->work.linkPlayerList.portraitSlide = 0;
}

/*
 * Turns off hardware window 1 and the blending outside it, and ends the task that draws the list
 * of link players.
 */
void EndLinkPlayerList(void)
{
    gDispCnt.window1Enabled = 0;
    ((union WindowOutsideControlBuf *)&gWindowOutside)->bits.outsideBlend = 0;
    EndTaskByScript(&gLinkPlayerListTaskScript);
}

/*
 * First step of the link title task: loads the screen title with the title number, tile and
 * palette stored in the task.
 */
void LoadLinkScreenTitle(struct Task *task)
{
    LoadScreenTitle(task->work.linkScreenTitle.titleNumber, task->work.linkScreenTitle.firstTile,
                    task->work.linkScreenTitle.spritePalette, 0x200);
    ClearTaskUpdateFunction(gCurrentTask);
}

/*
 * Each frame, draws the sliding screen title with the tile and palette stored in the task.
 */
void DrawLinkScreenTitle(struct Task *task)
{
    DrawScreenTitle(task->work.linkScreenTitle.firstTile, task->work.linkScreenTitle.spritePalette);
}

/*
 * Starts the task that shows screen title titleNumber, with its sprite tiles loaded from firstTile
 * and its colors in sprite palette spritePalette.
 */
void StartLinkScreenTitle(s32 titleNumber, s32 firstTile, s32 spritePalette)
{
    struct Task *task;

    task = CreateTask(&gLinkScreenTitleTaskScript, 1);
    task->work.linkScreenTitle.firstTile = firstTile;
    task->work.linkScreenTitle.spritePalette = spritePalette;
    task->work.linkScreenTitle.titleNumber = titleNumber;
}

/* Ends the task that shows the title of the link screen. */
void EndLinkScreenTitle(void)
{
    EndTaskByScript(&gLinkScreenTitleTaskScript);
}

/*
 * Shows the title of the link screen for a game with one cartridge per player (link mode 1).
 */
void StartMultiPakLinkTitle(void)
{
    StartLinkScreenTitle(LINK_TITLE_MULTI_PAK, LINK_TITLE_SPRITE_TILE, LINK_TITLE_SPRITE_PALETTE);
}

/*
 * Shows the title of the link screen for a game with a single cartridge (link mode 2).
 */
void StartSinglePakLinkTitle(void)
{
    StartLinkScreenTitle(LINK_TITLE_SINGLE_PAK, LINK_TITLE_SPRITE_TILE, LINK_TITLE_SPRITE_PALETTE);
}

/* Shows the title of the design map exchange screen (link mode 3). */
void StartMapTradeTitle(void)
{
    StartLinkScreenTitle(LINK_TITLE_MAP_TRADE, LINK_TITLE_SPRITE_TILE, LINK_TITLE_SPRITE_PALETTE);
}

/*
 * Shows the preparation message until the link preparation task has ended; the B button cancels the
 * screen.
 */
void WaitForLinkPreparation(void)
{
    gScriptCancelRequested = 0;
    if (FindTaskByScript(&gLinkPreparationTaskScript) == NO_TASK)
        ClearTaskUpdateFunction(gCurrentTask);
    if (gKeyState->pressed & KEY_B)
    {
        PlaySoundEffect(SOUND_CANCEL);
        gScriptCancelRequested = 1;
        ClearTaskUpdateFunction(gCurrentTask);
    }
    gLinkMenuState->message =
        ShowLinkMessage(gLinkMenuState->message, LINK_MESSAGE_PREPARING, LINK_MESSAGE_PRINT_SPEED);
}

/*
 * Writes next to each link player a status (Preparing, Error, Linking) or the player's name, for
 * all players or only the connected ones (unselectable names in another colour); mode is a
 * PLAYER_LIST_ value.
 */
void DrawLinkPlayerStatusTexts(s16 mode)
{
    u8 *statusTexts[6]; /* one more than the texts copied, needed to match */
    s32 player;

    *(struct LinkStatusTexts *)statusTexts = gLinkStatusTexts;
    if (mode == PLAYER_LIST_ICONS_ONLY)
        return;

    for (player = 0; player < LINK_PLAYER_COUNT; player++)
    {
        FillTilemapRect(gBg0TilemapBuffer, LINK_STATUS_TEXT_X, LINK_STATUS_TEXT_Y + player * 2,
                        LINK_STATUS_TEXT_WIDTH, LINK_STATUS_TEXT_HEIGHT, LINK_BLANK_TILE);
        if (mode == PLAYER_LIST_ALL || IsLinkPlayerConnected(player) != 0)
        {
            if (LINK_STATE->playerStatus[player] <= 4)
                DrawTextImmediately(LINK_STATUS_TEXT_X, LINK_STATUS_TEXT_Y + player * 2, gBg0TilemapBuffer,
                                    statusTexts[LINK_STATE->playerStatus[player]], LINK_STATUS_TEXT_PALETTE,
                                    0);
            else
            {
                DrawTextImmediately(LINK_STATUS_TEXT_X, LINK_STATUS_TEXT_Y + player * 2, gBg0TilemapBuffer,
                                    gLinkPlayerNames[player], LINK_STATUS_TEXT_PALETTE, 0);
                if (mode == PLAYER_LIST_CONNECTED)
                {
                    if (gLinkSelectableEntries[player] != 0)
                        DrawTextImmediately(LINK_STATUS_TEXT_X, LINK_STATUS_TEXT_Y + player * 2,
                                            gBg0TilemapBuffer, gLinkPlayerNames[player],
                                            LINK_STATUS_TEXT_PALETTE, 0);
                    else
                        DrawTextImmediately(LINK_STATUS_TEXT_X, LINK_STATUS_TEXT_Y + player * 2,
                                            gBg0TilemapBuffer, gLinkPlayerNames[player],
                                            LINK_STATUS_UNSELECTABLE_PALETTE, 0);
                }
            }
        }
    }
    RequestBg0TilemapUpdate();
}

/*
 * Draws the framed window of the link player list at tile (10, 5), size 12 by 10, and sets the
 * matching hardware window.
 */
void DrawLinkPlayerListWindow(void)
{
    DrawWindow(0xA, 5, 0xC, 0xA);
    SetLinkMenuWindow(0);
}

/*
 * If newMessage differs from the current message, clears the text area at the bottom and prints
 * the new link message at the given speed; returns the message now shown.
 */
u16 ShowLinkMessage(u16 currentMessage, u16 newMessage, u16 printSpeed)
{
    u16 message;

    message = newMessage;
    if (currentMessage != message)
    {
        EndTextTasks();
        FillTilemapRect(gBg0TilemapBuffer, LINK_MESSAGE_X, LINK_MESSAGE_Y, LINK_MESSAGE_WIDTH,
                        LINK_MESSAGE_HEIGHT, LINK_BLANK_TILE);
        ((struct Task *)StartText(LINK_MESSAGE_X, LINK_MESSAGE_Y, (s32)gBg0TilemapBuffer,
                                  (s32)gLinkMessages[message], LINK_MESSAGE_PALETTE, LINK_MESSAGE_FIRST_TILE))
            ->work.text.printSpeed = printSpeed;
    }
    return message;
}

/*
 * Waits while players join: once all are ready the first player presses A or START to begin and
 * the others wait for that signal; also detects connection errors and time-outs, and keeps sending
 * the player's name.
 */
void WaitForLinkPlayers(void)
{
    s32 timedOutPlayers;
    s32 i;

    timedOutPlayers = 0;
    if (CountConnectedLinkPlayers() > 1 && CountDetectedLinkPlayers() > 1 && AreAllLinkPlayersReady() == 1
        && LINK_STATE->localPlayer == 0)
        gLinkMenuState->message =
            ShowLinkMessage(gLinkMenuState->message, LINK_MESSAGE_READY_TO_START, LINK_MESSAGE_PRINT_SPEED);
    else
        gLinkMenuState->message =
            ShowLinkMessage(gLinkMenuState->message, LINK_MESSAGE_WAIT_FOR_PLAYERS, LINK_MESSAGE_PRINT_SPEED);
    for (i = 0; i < LINK_PLAYER_COUNT; i++)
    {
        if (LINK_STATE->timeoutCounters[i] > LINK_TIMEOUT_FRAMES)
            timedOutPlayers++;
    }
    if (IsLinkCableConnected() == 0 || LINK_STATE->updatesSinceInterrupt > LINK_TIMEOUT_FRAMES
        || timedOutPlayers != 0)
    {
        LINK_STATE->step = LINK_STEP_FAILED;
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    if (LINK_STATE->playerStatus[LINK_STATE->localPlayer] == 2)
    {
        gScriptCancelRequested = 1;
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    if (gKeyState->pressed & KEY_B)
        PlaySoundEffect(SOUND_ERROR);
    if (AreAllLinkPlayersReady() == 1 && LINK_STATE->localPlayer == 0
        && (gKeyState->pressed & (KEY_A | KEY_START)))
    {
        gLinkSendWritePos = gLinkSendReadPos;
        LINK_STATE->step = LINK_STEP_STARTED;
        LINK_STATE->updatesSinceInterrupt = 0;
        for (i = 0; i < LINK_PLAYER_COUNT; i++)
            LINK_STATE->timeoutCounters[i] = 0;
        ((struct LinkByteField *)gLinkMessageBuffer.content.bytes)[0].value = LINK_READY_BYTE;
        QueueLinkMessage(gLinkMessageBuffer.content.bytes);
        PlaySoundEffect(SOUND_LINK_READY);
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    if (ReceiveLinkMessage(gLinkMessageBuffer.content.bytes) != -1
        && IsLinkPlayerConnected(LINK_STATE->localPlayer) == 1
        && gLinkMessageBuffer.content.bytes[0] == LINK_READY_BYTE)
    {
        gLinkSendWritePos = gLinkSendReadPos;
        LINK_STATE->step = LINK_STEP_STARTED;
        LINK_STATE->updatesSinceInterrupt = 0;
        for (i = 0; i < LINK_PLAYER_COUNT; i++)
            LINK_STATE->timeoutCounters[i] = 0;
        gLinkMenuState->playerListMode = PLAYER_LIST_ICONS_ONLY;
        PlaySoundEffect(SOUND_LINK_READY);
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    SendLinkPlayerName();
}

/*
 * Fills the packet for the other consoles with the progress flags (map categories, unlocked COs,
 * owned maps) and the summaries of the first three designed maps.
 */
void PrepareLinkMapInfo(void)
{
    u8 mapName[52];
    s32 slot;
    s32 i;
    struct LinkMapInfoPacketData *packet = &gLinkMapInfoPacketData;

    for (i = 0; i < MAP_CATEGORY_FLAG_BYTES; i++)
        ((struct LinkByteField *)packet->flags.mapCategoryFlags)[i].value =
            gProgressFlags.unlockedMapCategories[i];
    for (i = 0; i < UNLOCKED_CO_FLAG_BYTES; i++)
    {
        struct LinkByteField *coFlags = (struct LinkByteField *)packet->flags.unlockedCoFlags;

        coFlags[i].value = gUnlockedCoFlags[i];
    }
    for (i = 0; i < OWNED_MAP_FLAG_BYTES; i++)
    {
        struct LinkByteField *mapFlags = (struct LinkByteField *)packet->flags.ownedMapFlags;

        mapFlags[i].value = gOwnedMapFlags[i];
    }
    for (slot = 0; slot < DESIGN_MAP_SLOTS; slot++)
    {
        packet->summaries[slot].playerCount = GetDesignMapPlayerCount((u8)slot);
        if (CopyDesignMapName(slot, mapName) == 1)
        {
            for (i = 0; i < DESIGN_MAP_NAME_LENGTH; i++)
                packet->summaries[slot].name[i] = mapName[i];
        }
        else
        {
            for (i = 0; i < DESIGN_MAP_NAME_LENGTH; i++)
                packet->summaries[slot].name[i] = 0;
        }
        for (i = 0; i < 5; i++)
            packet->summaries[slot].armies[i] = gDesignMapInfos[slot].armies[i];
        packet->summaries[slot].propertyCount = gDesignMapInfos[slot].propertyCount;
        packet->summaries[slot].lowestCaptureLimit = gDesignMapInfos[slot].lowestCaptureLimit;
    }
}

/*
 * Clears the reception mask and the selectable entries, prepares the local map information packet
 * and shows the message asking to wait.
 */
void StartLinkMapInfoExchange(void)
{
    s32 player;

    gLinkMapInfoReceivedMask = 0;
    for (player = 0; player < LINK_PLAYER_COUNT; player++)
    {
        if (IsLinkPlayerConnected(player) == 0)
        {
            struct LinkByteField *status = (struct LinkByteField *)gLinkState->playerStatus;

            status[player].value = 0;
        }
        gLinkSelectableEntries[player] = 0;
    }
    PrepareLinkMapInfo();
    gLinkMenuState->message =
        ShowLinkMessage(gLinkMenuState->message, LINK_MESSAGE_PLEASE_WAIT, LINK_MESSAGE_PRINT_SPEED);
}

/*
 * Sends the map information packet every 16 frames; returns 0 once the information of all
 * connected players has been received, 1 while waiting.
 */
s32 ExchangeLinkMapInfo(void)
{
    s16 frame;

    gLinkMenuState->playerListMode = PLAYER_LIST_ICONS_ONLY;
    frame = gFrameCounter & 0xF;
    if (frame == 0)
    {
        gLinkMapInfoPacket.type = LINK_MAP_INFO_PACKET_TYPE;
        gLinkMapInfoPacket.sender = gLinkState->localPlayer;
        gLinkMapInfoPacket.value = frame;
        QueueLinkPacket((u16 *)&gLinkMapInfoPacket, LINK_MAP_INFO_PACKET_SIZE);
    }
    if (LINK_STATE->connectedMask == gLinkMapInfoReceivedMask)
    {
        gLinkSendWritePos = gLinkSendReadPos;
        gLinkMapInfoConfirmedMask = 0;
        return 0;
    }
    return 1;
}

/*
 * Keeps sending the map information along with a short confirmation packet; returns 0 once
 * all connected players have confirmed, 1 while waiting.
 */
s32 ConfirmLinkMapInfo(void)
{
    s16 frame;

    frame = gFrameCounter & 0xF;
    if (frame == 0)
    {
        gLinkMapInfoPacket.type = LINK_MAP_INFO_PACKET_TYPE;
        gLinkMapInfoPacket.sender = gLinkState->localPlayer;
        gLinkMapInfoPacket.value = frame;
        QueueLinkPacket((u16 *)&gLinkMapInfoPacket, LINK_MAP_INFO_PACKET_SIZE);
        gLinkControlPacket.type = LINK_CONFIRM_PACKET_TYPE;
        gLinkControlPacket.sender = gLinkState->localPlayer;
        gLinkControlPacket.value = frame;
        QueueLinkPacket((u16 *)&gLinkControlPacket, LINK_CONTROL_PACKET_SIZE);
    }
    if (LINK_STATE->connectedMask == gLinkMapInfoConfirmedMask)
    {
        gLinkSendWritePos = gLinkSendReadPos;
        return 0;
    }
    return 1;
}

/*
 * Copies the map information gathered over the link into the progress flags and, for a game with
 * one cartridge per player only, into the 12 design map summaries.
 */
void ApplyLinkMapInfo(void)
{
    s32 i;
    s32 map;

    for (i = 0; i < MAP_CATEGORY_FLAG_BYTES; i++)
        gProgressFlags.unlockedMapCategories[i] = gLinkSharedMapInfo[0].content.flags.mapCategoryFlags[i];
    for (i = 0; i < UNLOCKED_CO_FLAG_BYTES; i++)
        gUnlockedCoFlags[i] = gLinkSharedUnlockedCos[i];
    for (i = 0; i < OWNED_MAP_FLAG_BYTES; i++)
        gOwnedMapFlags[i] = gLinkSharedOwnedMaps[i];
    if (gLinkState->linkMode == LINK_MODE_MULTI_PAK)
    {
        for (map = 0; map < DESIGN_MAP_INFO_COUNT; map++)
            gDesignMapInfos[map] = ((struct LinkSharedMaps *)gLinkSharedMapInfo)->designMaps[map];
    }
}

/*
 * Sends the synchronization value through the shared key exchange and returns 0 once all consoles
 * have answered; returns 1 while waiting.
 */
s32 WaitForLinkSync(void)
{
    *(vu16 *)&gLinkKeySync->outgoingKeys; /* needed to match */
    gLinkKeySync->outgoingKeys = LINK_SYNC_VALUE;
    if (gLinkKeySync->allPlayersReady != 0)
    {
        gLinkSendWritePos = gLinkSendReadPos;
        *(vu16 *)&gLinkKeySync->allPlayersReady; /* needed to match */
        gLinkKeySync->allPlayersReady = 0;
        return 0;
    }
    return 1;
}

/*
 * Copies 16 characters of a map name into destination and adds a terminating zero; used by the
 * design map selection.
 */
void CopyLinkMapName(u8 *destination, u8 *source)
{
    s32 count;

    for (count = MAP_NAME_LENGTH; count > 0; count--)
        *destination++ = *source++;
    *destination = 0;
}

/*
 * Same wait for the other consoles as WaitForLinkSync, used before a map transfer, but plays the
 * error sound if B is pressed; returns 0 when done, 1 while waiting.
 */
s32 WaitForMapTransferSync(void)
{
    *(vu16 *)&gLinkKeySync->outgoingKeys; /* needed to match */
    gLinkKeySync->outgoingKeys = LINK_SYNC_VALUE;
    if (gKeyState->pressed & KEY_B)
        PlaySoundEffect(SOUND_ERROR);
    if (gLinkKeySync->allPlayersReady != 0)
    {
        gLinkSendWritePos = gLinkSendReadPos;
        *(vu16 *)&gLinkKeySync->allPlayersReady; /* needed to match */
        gLinkKeySync->allPlayersReady = 0;
        return 0;
    }
    return 1;
}

/*
 * Progress function of the map transfer: copies the percentage kept by the transfer task into the
 * link menu state.
 */
void SetMapTransferProgress(struct Task *task)
{
    gLinkMenuState->animationCounter = task->work.linkDataTransfer.progress;
}

/*
 * Starts receiving map data over the link into the save buffer with a progress function, shows
 * the matching message and plays a sound.
 */
void StartMapDataReceive(void)
{
    StartLinkDataReceive((s32)&gSaveBuffer, (s32)SetMapTransferProgress);
    gLinkMenuState->message =
        ShowLinkMessage(gLinkMenuState->message, LINK_MESSAGE_RECEIVING_MAP, LINK_MESSAGE_PRINT_SPEED);
    PlaySoundEffect(SOUND_MAP_TRANSFER);
}

/*
 * Starts sending the map data of the save buffer over the link with a progress function, shows the
 * matching message and plays a sound.
 */
void StartMapDataSend(void)
{
    StartLinkDataSend((s32)&gSaveBuffer, MAP_DATA_SIZE, (s32)SetMapTransferProgress, 0);
    gLinkMenuState->message =
        ShowLinkMessage(gLinkMenuState->message, LINK_MESSAGE_SENDING_MAP, LINK_MESSAGE_PRINT_SPEED);
    PlaySoundEffect(SOUND_MAP_TRANSFER);
}

/* Draws the progress bar of the map transfer in ten steps and the percentage above it. */
void DrawMapTransferProgressBar(void)
{
    u32 step;

    step = gLinkMenuState->animationCounter / 10U;
    DrawSprite(LINK_BAR_START_X, LINK_BAR_Y, &gUnitStatusBarStartSprite, LINK_BAR_PALETTE);
    if (step != 0)
        DrawSprite(LINK_BAR_FILL_X, LINK_BAR_Y, (s32)gUnitStatusBarRemainingSprites[step], LINK_BAR_PALETTE);
    if (step != LINK_PROGRESS_STEP_COUNT)
        DrawSprite(LINK_BAR_FILL_X + step * 8, LINK_BAR_Y,
                   (s32)gUnitStatusBarLostSprites[LINK_PROGRESS_STEP_COUNT - step], LINK_BAR_PALETTE);
    DrawSprite(LINK_BAR_MARKER_X, LINK_BAR_Y, &gUnitStatusBarEndSprites, LINK_BAR_PALETTE);
    DrawNumberSpritesWithSuffix(LINK_PROGRESS_PERCENT_X, LINK_PROGRESS_PERCENT_Y,
                                gLinkMenuState->animationCounter, LINK_NUMBER_SPRITE_TILES);
}

/* Sets the map transfer percentage to 0. */
void ResetMapTransferProgress(void)
{
    gLinkMenuState->animationCounter = 0;
}

/* Ends the task that draws the map transfer progress bar. */
void EndMapTransferProgressBar(void)
{
    EndTaskByScript(&gMapTransferProgressBarTaskScript);
}

/*
 * First step of the moving sprite task: clears a small text area and draws the animated sprite at
 * its starting position.
 */
void InitMapTransferUnitSprite(struct Task *task)
{
    FillTilemapRect(gBg0TilemapBuffer, LINK_TRANSFER_TEXT_X, LINK_TRANSFER_TEXT_Y, LINK_TRANSFER_TEXT_WIDTH,
                    LINK_TRANSFER_TEXT_HEIGHT, LINK_BLANK_TILE);
    RequestBg0TilemapUpdate();
    DrawSprite(task->work.mapTransferUnit.x, task->work.mapTransferUnit.y,
               (s32)gMapTransferUnitSpriteFrames[(gFrameCounter >> 3) % 3], LINK_TRANSFER_UNIT_PALETTE);
}

/*
 * Moves the animated sprite one pixel every two frames towards the position matching the transfer
 * percentage, and draws it.
 */
void UpdateMapTransferUnitSprite(struct Task *task)
{
    task->work.mapTransferUnit.targetX = gLinkMenuState->animationCounter + LINK_TRANSFER_SPRITE_X;
    if (task->work.mapTransferUnit.targetX != task->work.mapTransferUnit.x && !(gFrameCounter & 1))
        task->work.mapTransferUnit.x++;
    DrawSprite(task->work.mapTransferUnit.x, task->work.mapTransferUnit.y,
               (s32)gMapTransferUnitSpriteFrames[(gFrameCounter >> 3) % 3], LINK_TRANSFER_UNIT_PALETTE);
}

/*
 * Seems unused, probably a test: writes a Lander carrying a unit and an Infantry with 100 HP in
 * unit entries 1 and 2, selects the first and prints a short text.
 */
void SetupMapTransferTestUnits(void)
{
    struct Unit *infantry;

    infantry = &gUnits[2];
    gSelectedUnit = &gUnits[1];
    FillTilemapRect(gBg0TilemapBuffer, LINK_TRANSFER_TEXT_X, LINK_TRANSFER_TEXT_Y, LINK_TRANSFER_TEXT_WIDTH,
                    LINK_TRANSFER_TEXT_HEIGHT, LINK_BLANK_TILE);
    infantry->type = UNIT_INFANTRY;
    infantry->hp = 100;
    gSelectedUnit->type = UNIT_LANDER;
    gSelectedUnit->cargo[0] = 2;
    DrawTextImmediately(24, 8, gBg0TilemapBuffer, &gMapTransferTestText, LINK_STATUS_TEXT_PALETTE, 0);
    RequestBg0TilemapUpdate();
}

/*
 * Starts the task of the animated sprite that follows the map transfer progress, at position (100,
 * 72); no caller was found.
 */
void StartMapTransferUnitSprite(void)
{
    struct Task *task;

    task = CreateTask(&gMapTransferUnitSpriteTaskScript, 0);
    task->work.mapTransferUnit.targetX = LINK_TRANSFER_SPRITE_X;
    task->work.mapTransferUnit.x = LINK_TRANSFER_SPRITE_X;
    task->work.mapTransferUnit.y = LINK_TRANSFER_SPRITE_Y;
}
