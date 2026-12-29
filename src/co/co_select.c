/*
 * CO selection screen: cursor graphics and animation, selected CO face, name, portrait and
 * description, and the carousel of CO faces.
 */

#include "system.h"
#include "text.h"
#include "co.h"
#include "battle.h"
#include "menu.h"
#include "versus.h"
#include "link.h"
#include "title.h"
#include "sound.h"

extern u8 gCoCursorPalette[];
extern u8 gCoCursorTiles[];
extern u32 gCoCursorOpeningFrames[];
extern u8 gCoCursorScript[];
extern u8 gCoCursorSprite[];
extern u8 gCoNameSprite[];
extern u8 *gCoFaceBuffer;
extern u8 gCoFaceFlipAnimationSet[];
extern u8 gCoFaceFlipScript[];
extern u8 gCommonCoNameGraphics[];
extern struct CoSelectWork *gCoSelectWork;

/* States of the scroll of the row of CO faces. */
enum
{
    SCROLL_NONE = 0,
    SCROLL_PREVIOUS_REQUESTED = 1,
    SCROLL_NEXT_REQUESTED = 2,
    SCROLL_TO_PREVIOUS = 0xB,
    SCROLL_TO_NEXT = 0xC
};

extern u16 gCoCarouselColumns[];
extern u16 gCoCarouselEnteringColumns[];

extern u8 gChosenCos[];
extern u8 gDefaultCoOrder[];
extern u8 gCoSelectTitleTilemap[];
extern u8 gCoSelectDescriptionTilemap[];
extern u8 gCoSelectNameTilemap[];
extern u8 gCoSelectArrowCycleColors[];

extern u8 gCoSelectUpdateScript[];
extern u8 gCoSelectScript[];

/* Sizes in bytes of a palette and of the VRAM base of the object tiles. */
#define PALETTE_SIZE  0x20
#define OBJ_TILE_VRAM 0x06010000

/* Sprite palettes are numbered from 16 in palette RAM. */
#define OBJ_PALETTE_BASE 16

/* Full scale of a sprite, in 1/256 units. */
#define FULL_SCALE 0x100

/* Length of the colour cycle of the CO cursor and of the player marker. */
#define COLOR_CYCLE_LENGTH 15U

/* Byte offset in a palette of the colour highlighted by the cycle. */
#define HIGHLIGHT_COLOR_OFFSET 0xE

/* Position, tile and palette of the cursor around the selected CO face. */
#define CO_CURSOR_X       0x58
#define CO_CURSOR_Y       0x66
#define CO_CURSOR_TILE    0x30
#define CO_CURSOR_PALETTE 0xC

/* VRAM addresses of the tiles of the 48 by 48 face and of the small face in the flip sprite. */
#define CO_FACE_VRAM       0x06011BA0
#define CO_SMALL_FACE_VRAM 0x06011DC0

/* Scroll of the row of CO faces, in frames. */
#define CAROUSEL_SCROLL_FRAMES 12

/* Opening animation of the row of CO faces: wait, then spread, then done. */
#define CAROUSEL_OPENING_WAIT       9
#define CAROUSEL_OPENING_SPREAD_END 0x19
#define CAROUSEL_OPENING_DONE       0x1A
#define CAROUSEL_OPENED             0xFF

/* Layout of the row of CO faces on screen. */
#define CAROUSEL_FACE_COUNT    7
#define CAROUSEL_SPARE_FACE    7
#define CAROUSEL_SELECTED_FACE 3
#define CAROUSEL_SPACING       8
#define CAROUSEL_CENTER_X      0x68
#define CAROUSEL_Y             0x80
#define CAROUSEL_X_WRAP        0x1FF

/* Sprite tiles and palettes of the CO faces, name and portrait. */
#define CO_FACE_BASE_TILE       0x54
#define CO_FACE_PALETTE_BASE    2
#define CO_FACE_SLOT_TILE_SHIFT 4
#define CO_NAME_TILE            0x38
#define CO_PORTRAIT_TILE        0x114
#define CO_PORTRAIT_PALETTE     0xD
#define CO_PORTRAIT_SCREEN_X    0x80
#define CO_PORTRAIT_Y           8
#define CO_PORTRAIT_SPRITE      0xDD14

/* Sound played when a CO choice is confirmed. */
#define SOUND_CO_CONFIRMED 0x71

/* Masks of the two bytes of the blend control register. */
#define BLEND_FIRST_TARGET_MASK     0x3F
#define BLEND_EFFECT_TRANSLUCENT    0x40
#define BLEND_FIRST_TARGET_BG2      4
#define BLEND_SECOND_TARGET_BG1     2
#define BLEND_SECOND_TARGET_BG3     8
#define BLEND_SECOND_TARGET_SPRITES 0x10

/* Animation and layout of the arrows and player marker of the CO selection screen. */
#define ARROW_POP_OFFSET   0x10
#define COLOR_TIMER_PERIOD 60
#define COLOR_CYCLE_COUNT  15
#define ARROW_PALETTE_BASE 0x3E6
#define ARROW_PALETTE_STEP 2

#define LEFT_ARROW_X       0x54
#define RIGHT_ARROW_X      0x8C
#define ARROW_Y            0x85
#define LEFT_ARROW_SPRITE  0xF028
#define RIGHT_ARROW_SPRITE 0xF02C

#define PLAYER_MARKER_X         0x68
#define PLAYER_MARKER_Y         0x4E
#define PLAYER_MARKER_SPRITE    0xB044
#define PLAYER_MARKER_ROW_BYTES 32
#define PLAYER_MARKER_PALETTE   0x37E

#define CO_NAME_X       0xAC
#define CO_NAME_Y       0x70
#define CO_NAME_PALETTE 0xA

/*
 * Loads the tiles of the CO selection cursor at sprite tile tile and its colours in sprite palette
 * palette.
 */
void LoadCoCursorGraphics(u16 tile, s32 palette)
{
    LoadPalette(gCoCursorPalette, (u32)((palette << 0x15) + 0x02000000) >> 0x10, 0x20);
    ((s32 (*)(void *, s32))DecompressNow)(gCoCursorTiles, (tile << 5) + 0x06010000);
}

/*
 * Draws one of the six opening animation frames of the CO cursor at x, y with tile and palette,
 * and cycles its colour.
 */
void DrawCoCursorOpeningFrame(s16 x, s16 y, u16 tile, u16 palette, u16 frame)
{
    u16 color;

    color = palette;
    DrawSprite(x, y, gCoCursorOpeningFrames[frame], (u16)((color << 12) | tile));
    LoadPaletteAlt(
        (u16 *)((((gFrameCounter >> 2) % COLOR_CYCLE_LENGTH) * 2) + (u32)&gCampaignCursorCycleColors),
        (u16)(((color + OBJ_PALETTE_BASE) << 5) + HIGHLIGHT_COLOR_OFFSET), 2);
}

/*
 * Draws the fixed 48 by 48 pixel CO cursor frame at x, y with tile and palette, and cycles its
 * colour.
 */
void DrawCoCursor(s16 x, s16 y, s32 tile, u32 palette)
{
    u32 tileShift;
    u16 color;

    tileShift = tile << 0x10;
    color = palette;
    DrawSprite(x, y, gCoCursorSprite, (u32)(((color << 0x1C) | tileShift) >> 0x10));
    LoadPaletteAlt(((((u32)gFrameCounter >> 2) % 15U) * 2) + &gCampaignCursorCycleColors,
                   (u16)(((color + 0x10) << 5) + 0xE), 2);
}

/*
 * Task update that plays the appearance of the cursor around the selected CO's face, from opening
 * frame 4 down to 0, then keeps drawing the last frame.
 */
void UpdateCoCursorOpening(struct Task *task)
{
    switch (task->work.coCursorOpening.frame)
    {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
        task->work.coCursorOpening.frame++;
        /* fall through */
    case 5:
        DrawCoCursorOpeningFrame(CO_CURSOR_X, CO_CURSOR_Y, CO_CURSOR_TILE, CO_CURSOR_PALETTE,
                                 5 - task->work.coCursorOpening.frame);
        break;
    }
}

/*
 * Moves the selected CO's face up by 2 pixels, starts the cursor animation around it and plays a
 * sound.
 */
void ShowCoCursor(void)
{
    s16 position[2];
    u16 *yPosition;

    GetSpriteTaskPosition(gCurrentTask, &position[0], &position[1]);
    yPosition = (u16 *)&position[1];
    SetSpriteTaskPosition(gCurrentTask, position[0], (s16)(*yPosition - 2));
    CreateTask(gCoCursorScript, 0x7F);
    PlaySoundEffect(0x72);
}

/* Stops the text being printed and clears the CO description area on background 0. */
void ClearCoDescription(void)
{
    EndTextTasks();
    FillTilemapRect(&gBg0TilemapBuffer, 1, 5, 0xF, 0xA, 0x174);
    RequestBg0TilemapUpdate();
}

/* Shows the description text of the selected CO in the CO selection screen. */
void PrintCoDescription(void)
{
    StartInstantText(1, 5, &gBg0TilemapBuffer,
                     (s32)gCoGraphics[gSelectableCos[gCoSelectWork->selectedPosition]].selectionDescription,
                     0x3000, 0x100);
}

/*
 * Task update for the first half of the face flip: halves the horizontal size of the face each
 * frame until it is zero, then lets the script continue.
 */
void FlipCoFaceClosed(void)
{
    s16 scale;
    s16 currentScale;
    s16 newScale;
    u16 scaled;

    scale = GetSpriteTaskScaleX(gCurrentTask);
    currentScale = scale;
    scaled = currentScale - ((s32)(currentScale + ((u32)(scale << 0x10) >> 0x1F)) >> 1);
    if (((s32)((s16)scaled + ((u32)(scaled << 0x10) >> 0x1F)) >> 1) == 0)
    {
        scaled = 0;
    }
    newScale = (s16)scaled;
    SetSpriteTaskScaleX(gCurrentTask, newScale);
    if (newScale == 0)
    {
        ClearTaskUpdateFunction((u8)gCurrentTask);
    }
}

/*
 * Task update for the second half of the face flip: widens the face back to full size (0x100),
 * then lets the script continue.
 */
void FlipCoFaceOpen(void)
{
    s16 scale;
    s16 newScale;
    u16 updatedScale;
    u16 finalScale;
    u32 difference;

    scale = GetSpriteTaskScaleX(gCurrentTask);
    difference = 0x100 - scale;
    updatedScale = scale + ((s32)(difference + (difference >> 0x1F)) >> 1);
    finalScale = updatedScale;
    if ((s32)(0x100 - (s16)updatedScale) <= 8)
    {
        finalScale = 0x100;
    }
    newScale = (s16)finalScale;
    SetSpriteTaskScaleX(gCurrentTask, newScale);
    if (newScale == 0x100)
    {
        ClearTaskUpdateFunction((u8)gCurrentTask);
    }
}

/*
 * Creates the scaled sprite that flips the selected CO's face, at x, y, with tileOffset added to
 * its sprite tile number.
 */
void StartCoFaceFlip(u16 x, u16 y, u16 tileOffset)
{
    s8 spriteTask;

    spriteTask = CreateSpriteTaskFromSet(gCoFaceFlipScript, 0, gCoFaceFlipAnimationSet, 0, 0);
    SetSpriteTaskTileAndPalette(spriteTask, (u16)(tileOffset + 0xD4), gCoSelectWork->faceSlots[3] + 2);
    SetSpriteTaskPosition(spriteTask, (s16)x, (s16)y);
    EnableSpriteTaskTransform(spriteTask);
    DisableSpriteTaskDoubleSize(spriteTask);
    SetSpriteTaskScaleX(spriteTask, FULL_SCALE);
    SetSpriteTaskScaleY(spriteTask, FULL_SCALE);
}

/*
 * Decompresses the name picture of CO co into sprite tile tile; when useCommonPicture is nonzero
 * a common replacement picture is loaded instead.
 */
void LoadCoNameGraphics(u16 co, u16 tile, s32 useCommonPicture)
{
    u8 *source;

    if ((u8)useCommonPicture != 0)
    {
        source = gCommonCoNameGraphics;
    }
    else
    {
        source = gCoGraphics[co].nameGraphics;
    }
    Decompress(source, (tile << 5) + OBJ_TILE_VRAM);
}

/*
 * Draws the 48 by 16 pixel CO name picture at x, y with tile and palette; co is not used.
 */
void DrawCoName(s16 x, s16 y, s16 co, u16 tile, u16 palette)
{
    DrawSprite(x, y, gCoNameSprite, (u16)((palette << 12) | tile));
}

/*
 * Loads the large picture of CO co into sprite tile tile and its colours into the sprite palette
 * numbered palette.
 */
void LoadCoPortrait(u16 co, s16 tile, u16 palette)
{
    ((s32 (*)(s16, s16))LoadCoPortraitGraphics)((s16)co, tile);
    LoadPalette(GetCoPalette(co), (u16)((palette + OBJ_PALETTE_BASE) << 5), PALETTE_SIZE);
}

/*
 * Decompresses the 48 by 48 pixel face of the selected CO and copies it into the flipping sprite's
 * tiles, replacing the small face.
 */
void LoadSelectedCoFace(void)
{
    u8 *selectableCos = gSelectableCos;
    u8 i;

    Decompress(GetCoPortraitTiles(selectableCos[gCoSelectWork->selectedPosition], 0), gCoFaceBuffer);
    for (i = 0; (u32)i <= 5U; i++)
    {
        CopyMemory(gCoFaceBuffer + (i * 0xC0), (i << 8) + CO_FACE_VRAM, 0xC0);
    }
}

/*
 * Clears the flipping sprite's tiles, copies the small face of the selected CO into their centre
 * and starts the flip at (0x78, 0x88).
 */
void StartSelectedCoFaceFlip(void)
{
    u16 zero;
    u16 *zeroPtr = &zero;
    volatile u32 *dma;
    u8 *selectableCos;
    u8 i;

    *zeroPtr = 0;
    dma = (volatile u32 *)0x040000D4;
    dma[0] = (u32)&zero;
    dma[1] = CO_FACE_VRAM;
    dma[2] = 0x810002E0;
    (void)dma[2];
    i = 0;
    selectableCos = gSelectableCos;
    do
    {
        CopyMemory(GetCoFaceTiles(*(u8 *)((s32)gCoSelectWork->selectedPosition + (s32)selectableCos))
                       + (i << 7),
                   (i << 8) + CO_SMALL_FACE_VRAM, 0x80);
        i += 1;
    } while ((u32)i <= 3U);
    StartCoFaceFlip(0x78, 0x88, 0);
}

/*
 * Loads the small faces and colours of eight consecutive COs, starting three before the selectedIndex
 * one, into the row of faces, then starts the flip of the selectedIndex face.
 */
void InitCoCarousel(void)
{
    s32 selectedIndex;
    u8 coCount;
    u8 co;
    u8 i;
    u8 index;

    selectedIndex = gCoSelectWork->selectedPosition;
    coCount = gCoSelectWork->coCount;
    index = (u8)((coCount + selectedIndex - 3) % (s32)coCount);
    i = 0;
    do
    {
        if ((s32)index > (s32)(gCoSelectWork->coCount - 1))
        {
            index = 0;
        }
        co = gSelectableCos[index];
        LoadCoFaceTiles(co, ((u32)((i << 0x14) + 0x540000)) >> 0x10);
        LoadCoSpritePalette(co, i + 2);
        gCoSelectWork->faceCos[i] = co;
        gCoSelectWork->faceSlots[i] = i;
        index += 1;
        i += 1;
    } while ((u32)i <= 7U);
    StartSelectedCoFaceFlip();
}

/*
 * Loads into the spare slot the small face of the CO about to enter the row of faces, on the left
 * or right depending on the scroll direction.
 */
void LoadEnteringCoFace(void)
{
    s32 selectedIndex;
    u8 coCount;
    u8 index;
    u8 co;
    u8 spareSlot;

    spareSlot = gCoSelectWork->faceSlots[7];
    if (gCoSelectWork->scrollState == SCROLL_PREVIOUS_REQUESTED)
    {
        selectedIndex = gCoSelectWork->selectedPosition;
        coCount = gCoSelectWork->coCount;
        index = (coCount + selectedIndex - 3) % coCount;
    }
    else
    {
        index = (gCoSelectWork->selectedPosition + 3) % gCoSelectWork->coCount;
    }
    co = gSelectableCos[index];
    LoadCoFaceTiles(co, (u32)((spareSlot << 0x14) + 0x540000) >> 0x10);
    LoadCoSpritePalette(co, spareSlot + 2);
    gCoSelectWork->faceCos[7] = co;
}

/*
 * After a scroll, shifts the CO numbers and graphics slots of the row of faces by one place in the
 * scroll direction and recycles the face that left as the spare slot.
 */
void RotateCoCarouselSlots(void)
{
    u16 i;
    u8 spare;

    if (gCoSelectWork->scrollState == SCROLL_TO_PREVIOUS)
    {
        spare = gCoSelectWork->faceSlots[6];
        i = 6;
        do
        {
            gCoSelectWork->faceCos[i] = gCoSelectWork->faceCos[i - 1];
            gCoSelectWork->faceSlots[i] = gCoSelectWork->faceSlots[i - 1];
            i = i - 1;
        } while (i != 0);
        gCoSelectWork->faceCos[0] = gCoSelectWork->faceCos[7];
        gCoSelectWork->faceSlots[0] = gCoSelectWork->faceSlots[7];
    }
    else
    {
        spare = gCoSelectWork->faceSlots[0];
        i = 0;
        do
        {
            gCoSelectWork->faceCos[i] = gCoSelectWork->faceCos[i + 1];
            gCoSelectWork->faceSlots[i] = gCoSelectWork->faceSlots[i + 1];
            i = i + 1;
        } while (i <= 6);
    }
    do
    {
        gCoSelectWork->faceSlots[7] = spare;
    } while (0);
}

/*
 * Draws the row of small CO faces, including the opening spread and the scroll; during a scroll it
 * also slides the large portrait and loads the new CO's name and portrait.
 */
void DrawCoCarousel(void)
{
    u16 column;
    u16 slideOffset;
    u16 nextTimer;
    u16 screenX;
    u8 slot;

    slideOffset = 0;
    nextTimer = gCoSelectWork->openingTimer;
    if ((s16)gCoSelectWork->openingTimer <= CAROUSEL_OPENING_WAIT)
    {
        gCoSelectWork->openingTimer = nextTimer + 1;
    }
    else if ((s16)gCoSelectWork->openingTimer <= CAROUSEL_OPENING_SPREAD_END)
    {
        for (column = 0; column < CAROUSEL_FACE_COUNT; column++)
        {
            slot = gCoSelectWork->faceSlots[column];
            slideOffset = (u16)(((s32)gCoCarouselColumns[column] - 0xD)
                                * ((s32)(s16)gCoSelectWork->openingTimer - 0xA) / 2);
            if (column != CAROUSEL_SELECTED_FACE || slideOffset != 0)
            {
                screenX = (slideOffset + CAROUSEL_CENTER_X) & CAROUSEL_X_WRAP;
                DrawSprite(screenX, CAROUSEL_Y, (s32 *)&gSprite32x32,
                           (u16)(((slot << CO_FACE_SLOT_TILE_SHIFT) + CO_FACE_BASE_TILE)
                                 | ((slot + CO_FACE_PALETTE_BASE) << 0xC)));
            }
        }
        gCoSelectWork->openingTimer++;
        if ((s16)gCoSelectWork->openingTimer == CAROUSEL_OPENING_DONE)
        {
            gCoSelectWork->openingTimer = CAROUSEL_OPENED;
        }
    }
    else
    {
        for (column = 0; column < CAROUSEL_FACE_COUNT; column++)
        {
            if (gCoSelectWork->scrollState == SCROLL_TO_PREVIOUS)
            {
                s32 scrollFrame = (s16)gCoSelectWork->scrollFrame;

                slideOffset = (u16)((scrollFrame << 5) / CAROUSEL_SCROLL_FRAMES);
                if (column > 1)
                {
                    if (column <= 3)
                    {
                        slideOffset = (u16)((scrollFrame << 18) >> 16);
                    }
                }
            }
            if (gCoSelectWork->scrollState == SCROLL_TO_NEXT)
            {
                s32 scrollFrame = (s16)gCoSelectWork->scrollFrame;

                slideOffset = (u16)((-(scrollFrame << 5)) / CAROUSEL_SCROLL_FRAMES);
                if (column > 2)
                {
                    if (column <= 4)
                    {
                        slideOffset = (u16)((-(scrollFrame * 0x30)) / CAROUSEL_SCROLL_FRAMES);
                    }
                }
            }
            slot = gCoSelectWork->faceSlots[column];
            if (column != CAROUSEL_SELECTED_FACE || slideOffset != 0 || gCoSelectWork->faceFlipDelay != 0)
            {
                screenX = (slideOffset + gCoCarouselColumns[column] * CAROUSEL_SPACING) & CAROUSEL_X_WRAP;
                DrawSprite(screenX, CAROUSEL_Y, (s32 *)&gSprite32x32,
                           (u16)(((slot << CO_FACE_SLOT_TILE_SHIFT) + CO_FACE_BASE_TILE)
                                 | ((slot + CO_FACE_PALETTE_BASE) << 0xC)));
            }
        }
    }

    if ((s16)gCoSelectWork->scrollState > 0xA)
    {
        slot = gCoSelectWork->faceSlots[CAROUSEL_SPARE_FACE];
        screenX =
            (slideOffset
             + gCoCarouselEnteringColumns[(s32)(s16)gCoSelectWork->scrollState - 0xB] * CAROUSEL_SPACING)
            & CAROUSEL_X_WRAP;
        DrawSprite(screenX, CAROUSEL_Y, (s32 *)&gSprite32x32,
                   (u16)(((slot << CO_FACE_SLOT_TILE_SHIFT) + CO_FACE_BASE_TILE)
                         | ((slot + CO_FACE_PALETTE_BASE) << 0xC)));
    }

    gCoSelectWork->portraitSlide = 0;
    if ((s16)gCoSelectWork->scrollState != SCROLL_NONE)
    {
        gCoSelectWork->portraitSlide = (s16)gCoSelectWork->scrollFrame * 0x28;
        if (gCoSelectWork->scrollFrame == 3)
        {
            LoadCoNameGraphics(gSelectableCos[(s16)gCoSelectWork->selectedPosition], CO_NAME_TILE, 0);
            LoadCoPortrait(gSelectableCos[(s16)gCoSelectWork->selectedPosition], CO_PORTRAIT_TILE,
                           CO_PORTRAIT_PALETTE);
            ClearCoDescription();
        }
        if ((s16)gCoSelectWork->scrollFrame > 3)
        {
            gCoSelectWork->portraitSlide = 0x78 - ((s16)gCoSelectWork->scrollFrame - 3) * 0xD;
        }
    }
}

/* Draws the large picture of the selected CO, shifted right by the current slide offset. */
void DrawSelectedCoPortrait(void)
{
    u8 *selectableCos = gSelectableCos;

    DrawSprite(
        (s16)((GetCoPortraitXOffset(selectableCos[gCoSelectWork->selectedPosition]) + CO_PORTRAIT_SCREEN_X)
              + gCoSelectWork->portraitSlide),
        CO_PORTRAIT_Y, &gCoPortraitSprite, CO_PORTRAIT_SPRITE);
}

/*
 * Advances the 12-frame scroll of the row of CO faces, ends the flip and cursor tasks while it
 * scrolls, and queues the drawing of the faces and the large portrait.
 */
void UpdateCoCarousel(void)
{
    u32 nextFrame;

    switch ((s16)gCoSelectWork->scrollState)
    {
    case SCROLL_PREVIOUS_REQUESTED:
    case SCROLL_NEXT_REQUESTED:
        /* 1 and 2 become 0xB and 0xC. */
        gCoSelectWork->scrollState = gCoSelectWork->scrollState + 0xA;
        gCoSelectWork->scrollFrame = 0;
        /* fall through */
    case SCROLL_TO_PREVIOUS:
    case SCROLL_TO_NEXT:
        nextFrame = gCoSelectWork->scrollFrame + 1;
        gCoSelectWork->scrollFrame = nextFrame;
        if ((s16)nextFrame > 0xB)
        {
            RotateCoCarouselSlots();
            gCoSelectWork->scrollState = SCROLL_NONE;
            gCoSelectWork->faceFlipDelay = 4;
        }
        EndTaskByScript(gCoFaceFlipScript);
        EndTaskByScript(gCoCursorScript);
        break;
    }
    QueueDrawCallback((s32)&DrawCoCarousel + 1, 0x7E);
    QueueDrawCallback((s32)&DrawSelectedCoPortrait + 1, 0x7F);
}

/*
 * Sets up the CO selection screen: work data, number of selectable COs, starting selection,
 * background, panels, title, portrait, name, row of faces and cursor graphics.
 */
void InitCoSelectScreen(void)
{
    u16 i;
    volatile u16 zero;
    int chosenCount;
    u8 *selectionSlotPtr;
    u8 *spriteGraphics;
    u32 selectableCosAddress;
    int colorIndex;
    int roundedColorIndex;
    vu32 *dma;

    gCoSelectWork->colorTimer = 0;
    gCoSelectWork->rightArrowOffset = 0;
    gCoSelectWork->leftArrowOffset = 0;
    gCoSelectWork->scrollState = 0;
    gCoSelectWork->scrollFrame = 0;
    gCoSelectWork->faceFlipDelay = 0;
    gCoSelectWork->selectionIndex = gCoSelectionIndex;
    chosenCount = gChosenCos[gCoSelectWork->selectionIndex];
    i = 0;
    while ((u32)i < (u32)chosenCount && gDefaultCoOrder[i] == 0xff)
    {
        i++;
    }
    gCoSelectWork->selectedPosition = i;
    ResetStringCache(0);
    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    gCoSelectWork->coCount = 0;
    i = 0;
    selectableCosAddress = (u32)gSelectableCos;
    if (*(u8 *)selectableCosAddress != 0xff)
    {
        do
        {
            gCoSelectWork->coCount++;
            i++;
        } while (*(u8 *)(i + selectableCosAddress) != 0xff);
    }
    LoadSpritePicture((u16)(LoadSpritePicture(0x28, 0x4a) + 0x28), 0x4b);
    selectionSlotPtr = &gCoSelectWork->selectionIndex;
    if (*selectionSlotPtr != 0)
    {
        LoadSpritePicture(0x44, *selectionSlotPtr + 0x68);
    }
    /* palette of the panel picture */
    spriteGraphics = (u8 *)gSpriteGraphicsInfo;
    LoadPalette((u32)&gSpritePalettes + (spriteGraphics[0x34c] << 5), 0x360, 0x20);
    LoadPalette(&gPanelPalette, 0x80, 0x20);
    LoadMenuBackground(8, 0);
    DrawTilemapRect(&gBg2TilemapBuffer, gCoSelectTitleTilemap, 0, 1, 0x4000);
    DrawTilemapRect(&gBg2TilemapBuffer, gCoSelectDescriptionTilemap, 0, 4, 0x4000);
    DrawTilemapRect(&gBg2TilemapBuffer, gCoSelectNameTilemap, 0x12, 0xe, 0x4000);
    LoadPalette(&gWindowTextPalette, 0x340, 0x20);
    LoadCoNameGraphics(gSelectableCos[(s16)gCoSelectWork->selectedPosition], CO_NAME_TILE, 0);
    LoadCoPortrait(gSelectableCos[(s16)gCoSelectWork->selectedPosition], CO_PORTRAIT_TILE,
                   CO_PORTRAIT_PALETTE);
    LoadScreenTitle(2, 0, 0xe, 0);
    LoadPalette(gCoCursorPalette, 0x3e0, 0x20);
    LoadPalette(&gWindowTextPalette, 0x60, 0x20);
    i = 0;
    do
    {
        colorIndex = gCoSelectWork->colorTimer + i;
        roundedColorIndex = colorIndex;
        if (colorIndex < 0)
        {
            roundedColorIndex = colorIndex + 7;
        }
        LoadPaletteAlt(((colorIndex - ((roundedColorIndex >> 3) * 8)) * 2) + gCoSelectArrowCycleColors,
                       (u32)((i << 17) + 0x03E60000) >> 16, 2);
        i++;
    } while ((u32)i <= 4U);
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
    zero = 0;
    dma = (vu32 *)0x040000D4;
    dma[0] = (u32)&zero;
    dma[1] = 0x06011A80;
    dma[2] = 0x81000400;
    ((s32 (*)(s32))InitCoCarousel)(dma[2]);
    ClearCoDescription();
    LoadCoCursorGraphics(CO_CURSOR_TILE, CO_CURSOR_PALETTE);
}

/*
 * Handles the closing keys of the CO selection screen: A or Start stores the chosen CO; B, when
 * link play is off, stores it too but sets the cancel flag. Both end the update of the task.
 */
void HandleCoSelectExit(struct Task *task)
{
    if (gKeyState->pressed & (KEY_A | KEY_START))
    {
        task->updateFunction = 0;
        gCoSelectionIndex = gChosenCos[gCoSelectWork->selectionIndex] =
            gSelectableCos[gCoSelectWork->selectedPosition];
        PlaySoundEffect(SOUND_CO_CONFIRMED);
    }
    else
    {
        u8 linkPlay = gGameState.linkPlay;

        if ((linkPlay == 0) && (gKeyState->pressed & KEY_B))
        {
            gChosenCos[gCoSelectWork->selectionIndex] = gSelectableCos[gCoSelectWork->selectedPosition];
            PlaySoundEffect(SOUND_CANCEL);
            gScriptCancelRequested = 1;
            task->updateFunction = (void (*)())linkPlay;
        }
    }
}

/*
 * Sets up transparency for the CO selection screen: background 2 blended over backgrounds 1 and 3
 * and the sprites, with weights 15 and 6.
 */
void SetCoSelectBlending(void)
{
    u32 blendValue;
    int secondByte;

    ResetBlendRegisters();
    /* The register is handled one byte at a time, as written by the hardware. */
    blendValue = BLEND_EFFECT_TRANSLUCENT;
    *((u8 *)&gBlendCnt) =
        (u8)(((BLEND_FIRST_TARGET_MASK & *((u8 *)&gBlendCnt)) | blendValue) | BLEND_FIRST_TARGET_BG2);
    blendValue = *((u8 *)&gBlendCnt + 1);
    secondByte = BLEND_SECOND_TARGET_BG1 | blendValue;
    secondByte = secondByte | BLEND_SECOND_TARGET_BG3;
    *((u8 *)&gBlendCnt + 1) = (u8)(secondByte | BLEND_SECOND_TARGET_SPRITES);
    gBlendWeightA = 0xF;
    gBlendWeightB = 6;
}

/* Resets the timer of the opening animation in which the CO faces spread out from the centre. */
void ResetCoCarouselIntro(void)
{
    gCoSelectWork->openingTimer = 0;
}

/*
 * Runs the CO selection screen each frame: Left/Right or L/R changes the selected CO, and the
 * title, arrows, player marker, name and row of faces are animated and drawn.
 */
void UpdateCoSelectScreen(void)
{
    s32 selectionMoved = 0;
    u16 i;

    if (gCoSelectWork->faceFlipDelay > 0 && --gCoSelectWork->faceFlipDelay == 0)
        StartSelectedCoFaceFlip();
    if ((s16)gCoSelectWork->scrollState == SCROLL_NONE)
    {
        if (gCoSelectWork->openingTimer == CAROUSEL_OPENED
            && (gKeyState->repeated & (KEY_L | KEY_R | KEY_LEFT | KEY_RIGHT)))
        {
            if (gKeyState->repeated & (KEY_R | KEY_RIGHT))
            {
                if (gCoSelectWork->selectedPosition >= gCoSelectWork->coCount - 1)
                    gCoSelectWork->selectedPosition = 0;
                else
                    gCoSelectWork->selectedPosition++;
                gCoSelectWork->scrollState = SCROLL_NEXT_REQUESTED;
            }
            else
            {
                if (gCoSelectWork->selectedPosition == 0)
                    gCoSelectWork->selectedPosition = gCoSelectWork->coCount - 1;
                else
                    gCoSelectWork->selectedPosition--;
                gCoSelectWork->scrollState = SCROLL_PREVIOUS_REQUESTED;
            }
            selectionMoved = 1;
            PlaySoundEffect(SOUND_CURSOR);
        }
        if (selectionMoved == 1)
            LoadEnteringCoFace();
    }
    DrawScreenTitle(0, 0xE);
    gCoSelectWork->colorTimer = (gCoSelectWork->colorTimer + 1) % COLOR_TIMER_PERIOD;
    for (i = 0; i < 5; i++)
        LoadPaletteAlt(gCoSelectArrowCycleColors
                           + (gCoSelectWork->colorTimer / 4 + i) % COLOR_CYCLE_COUNT * 2,
                       (u16)(i * ARROW_PALETTE_STEP + ARROW_PALETTE_BASE), 2);
    if ((s16)gCoSelectWork->scrollState != SCROLL_NONE)
    {
        if ((s16)gCoSelectWork->scrollState == SCROLL_PREVIOUS_REQUESTED)
            gCoSelectWork->leftArrowOffset = ARROW_POP_OFFSET;
        if (gCoSelectWork->scrollState == SCROLL_NEXT_REQUESTED)
            gCoSelectWork->rightArrowOffset = ARROW_POP_OFFSET;
    }
    if (gCoSelectWork->leftArrowOffset != 0)
        gCoSelectWork->leftArrowOffset--;
    if (gCoSelectWork->rightArrowOffset != 0)
        gCoSelectWork->rightArrowOffset--;
    DrawSprite(LEFT_ARROW_X - gCoSelectWork->leftArrowOffset, ARROW_Y, &gSprite16x16, LEFT_ARROW_SPRITE);
    DrawSprite(gCoSelectWork->rightArrowOffset + RIGHT_ARROW_X, ARROW_Y, &gSprite16x16, RIGHT_ARROW_SPRITE);
    if (gCoSelectWork->selectionIndex != 0)
    {
        s32 markerPaletteOffset;
        u8 *blinkColors;

        DrawSprite(PLAYER_MARKER_X, PLAYER_MARKER_Y, &gSprite32x32, PLAYER_MARKER_SPRITE);
        markerPaletteOffset = (gCoSelectWork->selectionIndex - 1) * PLAYER_MARKER_ROW_BYTES;
        blinkColors = &gMarkerBlinkColors[(s16)(gCoSelectWork->colorTimer / 4 % COLOR_CYCLE_COUNT) * 2];
        LoadPaletteAlt((void *)(markerPaletteOffset + (s32)blinkColors), PLAYER_MARKER_PALETTE, 2);
    }
    DrawCoName(CO_NAME_X, CO_NAME_Y, gSelectableCos[gCoSelectWork->selectedPosition], CO_NAME_TILE,
               CO_NAME_PALETTE);
    UpdateCoCarousel();
}

/* Starts the task that updates the CO selection screen each frame. */
void StartCoSelectUpdate(void)
{
    CreateTask(gCoSelectUpdateScript, 0);
}

/* Stops the text and ends the update, face flip and cursor tasks of the CO selection screen. */
void EndCoSelectTasks(void)
{
    EndTextTasks();
    EndTaskByScript(gCoSelectUpdateScript);
    EndTaskByScript(gCoFaceFlipScript);
    EndTaskByScript(gCoCursorScript);
}

/* Registers the diagonal scroll of the menu background to run every frame. */
void StartMenuBackgroundScroll(void)
{
    AddFrameCallback(&ScrollMenuBackground + 1);
}

/* Starts the task script of the CO selection screen. */
void OpenCoSelectScreen(void)
{
    CreateTask(gCoSelectScript, 0);
}
