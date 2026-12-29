/*
 * Field Training menu: the list of training maps, its description and briefing, the map
 * preview and the CO portrait around it.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "co.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "ai.h"
#include "title.h"
#include "sound.h"

/* Pending redraw or scroll step of the Field Training map list. */
enum
{
    LIST_REDRAW_NONE = 0,
    LIST_REDRAW_ALL = 1,
    LIST_REDRAW_SCROLL_UP = 2,
    LIST_REDRAW_SCROLL_DOWN = 3
};

/* Blending control bits used by the Field Training screen. */
#define BLEND_FIRST_TARGET_MASK     0x3F
#define BLEND_EFFECT_TRANSLUCENT    0x40
#define BLEND_FIRST_TARGET_BG1      0x02
#define BLEND_SECOND_TARGET_BG3     0x08
#define BLEND_SECOND_TARGET_SPRITES 0x10

extern struct FieldTrainingMenu *gFieldTrainingMenu;
extern struct MapInfo gMapInfo[];
extern u8 gFieldTrainingCursorSprite;
extern u8 gScrollBarFrameSprite;
extern u32 gFieldTrainingDescriptionScripts[];
extern u32 gFieldTrainingBriefingScripts[];
extern u8 gFieldTrainingCursorTiles;
extern u8 gFieldTrainingTitlePanelTilemap;
extern u8 gFieldTrainingListPanelTilemap;
extern u8 gFieldTrainingCoNamePanelTilemap;
extern u8 gFieldTrainingMapPreviewSprite;
extern u8 gFieldTrainingIntroScript;
extern u8 gFieldTrainingExitScript;
extern u8 gFieldTrainingReturnToListScript;
extern u8 gFieldTrainingSpritesScript[];
extern u16 gFieldTrainingUnusedFlag;

/* Screen states of the Field Training screen (gFieldTrainingMenu->state). */
enum
{
    FT_STATE_LIST = 0,      /* choosing a map from the list */
    FT_STATE_BRIEFING = 1,  /* briefing of the chosen map, preview shown */
    FT_STATE_RETURNING = 2, /* returning to the list after a briefing cancelled */
    FT_STATE_READY = 3      /* list restored, next frame goes back to FT_STATE_LIST */
};

/* Tile above which the list is four entries longer than the visible rows. */
#define FIELD_TRAINING_MAX_SCROLL 0x1E

/* First tile of the map preview area in the background 0 tilemap. */
#define FIELD_TRAINING_PREVIEW_TILE 0x174

/* VRAM address the map preview is drawn to before it is copied. */
#define FIELD_TRAINING_PREVIEW_VRAM 0x06015820

/*
 * Draws the visible map names of the Field Training list when a redraw or scroll step is pending;
 * rowCount is the number of rows, firstEntry the first entry and palette the palette.
 */
void DrawFieldTrainingMapList(u16 rowCount, u16 firstEntry, u16 palette)
{
    u16 i;
    u16 k;
    s32 tileX;
    s32 count = 0;
    s32 zero = 0;
    s16 one = 1;
    u8 *mapNumbers;

    if (gFieldTrainingMenu->redrawRequest == LIST_REDRAW_NONE)
    {
        return;
    }
    switch (gFieldTrainingMenu->redrawRequest)
    {
    case LIST_REDRAW_ALL:
        gFieldTrainingMenu->redrawRequest = zero;
        break;
    case LIST_REDRAW_SCROLL_UP:
        gFieldTrainingMenu->redrawRequest = one;
        count = one;
        break;
    case LIST_REDRAW_SCROLL_DOWN:
        firstEntry = firstEntry - 1;
        count = one;
        gFieldTrainingMenu->redrawRequest = one;
        break;
    }
    FillTilemapRect(&gFieldTrainingMenu->textTilemap[0], 0, 0, 0xB, 0xE, 0x174);
    for (i = 0; i < rowCount + count; i++)
    {
        mapNumbers = gMapListEntries;
        DrawTextImmediately(0, (s16)(i * 2), &gFieldTrainingMenu->textTilemap[0],
                            gMapInfo[mapNumbers[firstEntry + i]].fieldTrainingName, (u16)(palette << 12), 0);
    }
    for (i = 0; i < rowCount * 2; i++)
    {
        for (k = 0; k <= 10; k++)
        {
            tileX = k + 1;
            gBg0TilemapBuffer[((i + 5) << 5) + tileX] =
                gFieldTrainingMenu->textTilemap[((i + count) << 5) + k];
        }
        RequestBg0TilemapUpdate();
    }
}

/*
 * Loads the first cursor colour and draws the Field Training list cursor at pixel position x, y.
 */
void InitFieldTrainingCursor(u16 x, u16 y)
{
    LoadPaletteAlt(&gMapListCursorColors, 0x270, 2);
    DrawSprite((s16)x, (s16)y, &gFieldTrainingCursorSprite, 0x3712);
}

/*
 * Cycles the eight colours of the Field Training list cursor and draws it at pixel position x, y.
 */
void DrawFieldTrainingCursor(u16 x, u16 y)
{
    u16 i;
    u32 paletteBase;

    paletteBase = (u32)(((u32)gFrameCounter % 120U) << 0xE) >> 0x10;
    i = 0;
    do
    {
        LoadPaletteAlt((((s32)(paletteBase + i) % 15) * 2) + &gMapListCursorColors,
                       (u32)((i << 0x11) + 0x02700000) >> 0x10, 2);
        i += 1;
    } while ((u32)i <= 7U);
    DrawSprite((s16)x, (s16)y, &gFieldTrainingCursorSprite, 0x3712);
}

/*
 * Draws the scroll bar of the Field Training list, sized and placed from the number of maps and
 * the first visible one, with moving arrows when the list can scroll.
 */
void DrawFieldTrainingScrollBar(void)
{
    u16 x = 0x76;
    u16 y = 0x2D;
    s32 visibleRows;
    s32 mapCount;
    s32 barPixels;
    u16 pos;
    u16 frac;
    u16 span;
    u16 arrowTimer;
    u16 arrowOffset;
    struct FieldTrainingMenu *menu;

    visibleRows = 4;
    mapCount = gFieldTrainingMenu->entryCount;
    if (mapCount <= 3)
        visibleRows = mapCount;
    pos = (u16)(((0x6590 / mapCount) * gFieldTrainingMenu->firstVisibleEntry) / 500 + 0x2F);
    barPixels = 0x1450 / ((mapCount * 0x64) / visibleRows);
    frac = (u16)barPixels;
    for (span = frac >> 4; span != 0; span--)
    {
        DrawSprite(x, pos, (s32 *)&gScrollBarSegmentSprite, 0x732A);
        pos += 0x10;
    }
    span = frac & 0xF;
    if (span != 0)
        DrawSprite(x, pos, (s32 *)gScrollBarEndSprites[span - 1], 0x732A);
    DrawSprite(x, y, (s32 *)&gScrollBarFrameSprite, 0x732A);
    menu = gFieldTrainingMenu;
    arrowTimer = menu->arrowAnimation;
    if (arrowTimer > 0x1D)
        arrowTimer = 0;
    arrowOffset = arrowTimer;
    if (arrowOffset > 0xE)
        arrowOffset = (u16)(0x1E - arrowOffset);
    arrowOffset = (u16)(arrowOffset / 5U);
    menu->arrowAnimation = (u16)(arrowTimer + 1);
    if (menu->firstVisibleEntry != 0)
        DrawSprite(0x2075, (s16)(0x25 - arrowOffset), (s32 *)&gSprite8x8, 0x2311);
    if (gFieldTrainingMenu->firstVisibleEntry < (s32)(gFieldTrainingMenu->entryCount - 4))
        DrawSprite(0x75, (s16)(arrowOffset + 0x65), (s32 *)&gSprite8x8, 0x2311);
}

/*
 * Remembers list entry entry and starts the dialogue script shown while that entry is highlighted.
 */
void StartFieldTrainingDescription(u16 entry)
{
    /* needed to match */
    entry = entry;
    gFieldTrainingMenu->describedEntry = entry;
    StartEvent(gFieldTrainingDescriptionScripts[entry]);
}

/*
 * Stops the text being printed and the dialogue script of the highlighted entry, then clears the
 * dialogue text.
 */
void StopFieldTrainingDescription(void)
{
    EndTaskByScript(&gTextTaskScript);
    EndEventByScript(gFieldTrainingDescriptionScripts[gFieldTrainingMenu->describedEntry]);
    ClearDialogueText();
}

/* Starts the dialogue script shown once Field Training entry entry has been chosen. */
void StartFieldTrainingBriefing(u16 entry)
{
    StartEvent(gFieldTrainingBriefingScripts[entry]);
}

/*
 * Stops the text being printed and the briefing script of chosen entry entry, then clears the
 * dialogue text.
 */
void StopFieldTrainingBriefing(u16 entry)
{
    EndTaskByScript(&gTextTaskScript);
    EndEventByScript(gFieldTrainingBriefingScripts[entry]);
    ClearDialogueText();
}

/*
 * Makes background 1 (the panels) partly transparent over background 3 and the sprites, with
 * weights 15 and 6.
 */
void SetupFieldTrainingBlending(void)
{
    s32 effect;
    u16 secondTarget;

    ResetBlendRegisters();
    effect = BLEND_EFFECT_TRANSLUCENT;
    ((u8 *)&gBlendCnt)[0] =
        (u8)(((BLEND_FIRST_TARGET_MASK & ((u8 *)&gBlendCnt)[0]) | effect) | BLEND_FIRST_TARGET_BG1);
    secondTarget = BLEND_SECOND_TARGET_SPRITES;
    ((u8 *)&gBlendCnt)[1] = (u8)((BLEND_SECOND_TARGET_BG3 | ((u8 *)&gBlendCnt)[1]) | secondTarget);
    gBlendWeightA = 0xF;
    gBlendWeightB = 6;
}

/*
 * Sets up the Field Training screen: restores the last choice, counts the available maps, and
 * loads the list, map preview, CO picture, title, background and music.
 */
void InitFieldTrainingScreen(void)
{
    u16 i;
    s32 visibleRows;
    s32 m;

    SetupBackgrounds(&gDefaultBackgroundSetup);
    SetVBlankIrqFlag();
    CommitDisplayRegisters();
    ResetStringCache(0);
    StartMapPreviewPaletteAnimation(0x15);
    SetDefaultLayers();
    LoadWindowGraphics(0);
    LoadCursorGraphics();
    LoadPalette(&gMapIconPalette, 0x140, 0x20);
    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    ClearBg3TilemapBuffer();
    gMenuPath[0] = 9;
    gFieldTrainingMenu->selectedEntry = gPlayerProgress[0x1F];
    gGameState.mapNumber = gMapList.mapNumbers[(s16)gFieldTrainingMenu->selectedEntry];
    gFieldTrainingMenu->state = 0;
    gFieldTrainingMenu->entryCount = gPlayerProgress[0x1E];
    if (gFieldTrainingMenu->entryCount < gMapList.lastIndex + 1)
        gFieldTrainingMenu->entryCount++;
    if (gPlayerProgress[0x1E] < 4)
        gFieldTrainingMenu->firstVisibleEntry = 0;
    else
    {
        if ((s16)gFieldTrainingMenu->selectedEntry <= gFieldTrainingMenu->entryCount - 4)
        {
            if ((s16)gFieldTrainingMenu->selectedEntry != 0)
                gFieldTrainingMenu->firstVisibleEntry = gFieldTrainingMenu->selectedEntry - 1;
            else
                gFieldTrainingMenu->firstVisibleEntry = gFieldTrainingMenu->selectedEntry;
        }
        else
            gFieldTrainingMenu->firstVisibleEntry = gFieldTrainingMenu->entryCount - 4;
    }
    i = (u16)gFieldTrainingMenu->firstVisibleEntry + 3;
    if ((s16)gFieldTrainingMenu->selectedEntry > i)
        gFieldTrainingMenu->selectedEntry = i;
    gFieldTrainingMenu->unk24 = 0;
    gFieldTrainingUnusedFlag = 0;
    for (i = 0; i < gFieldTrainingMenu->entryCount; i++)
    {
        u8 *q = gMapListEntries;
        CacheString((u8 *)gMapInfo[q[i]].fieldTrainingName, 0);
    }
    InitFieldTrainingCursor(
        3, (u16)(((gFieldTrainingMenu->selectedEntry - (u16)gFieldTrainingMenu->firstVisibleEntry) << 4)
                 + 0x28));
    LoadSpritePicture(0x311, 0x43);
    LoadPalette((gSpriteGraphicsInfo[67].data.picture.palette << 5) + &gSpritePalettes, 0x240, 0x20);
    LoadRankEmblemGraphics(0x332, 0, 0xC);
    LoadPalette(&gSpritePalettes + 0xC0, 0x380, 0x20);
    LoadMenuBackground_MenuBackground(0, 0, 2);
    LoadPalette(&gWindowTextPalette, 0x60, 0x40);
    LoadPalette(&gWindowTextPalette, 0x300, 0x20);
    LoadCoNameGraphics(0, 0x2B5, 0);
    LoadCoPortrait(0, 0x175, 6);
    LoadScreenTitle(0, 0x14D, 4, 0);
    DrawTilemapRect(&gBg1TilemapBuffer, &gFieldTrainingTitlePanelTilemap, 0, 1, 0x50F8);
    DrawTilemapRect(&gBg1TilemapBuffer, &gFieldTrainingListPanelTilemap, 0, 4, 0x50F8);
    DrawTilemapRect(&gBg1TilemapBuffer, &gFieldTrainingCoNamePanelTilemap, 0x12, 0xC, 0x50F8);
    LoadPalette(&gPanelPalette, 0xA0, 0x20);
    if (gFieldTrainingMenu->state == 0)
    {
        gFieldTrainingMenu->redrawRequest = LIST_REDRAW_ALL;
        visibleRows = 4;
        m = gFieldTrainingMenu->entryCount;
        if (m <= 3)
            visibleRows = m;
        ((s32 (*)(s32, u16, s32))DrawFieldTrainingMapList)(visibleRows,
                                                           (u16)gFieldTrainingMenu->firstVisibleEntry, 3);
    }
    CopyMemory(&gMapPreviewTiles, 0x06002EA0, 0x200);
    LoadPalette(&gMapPreviewPalette, 0x2A0, 0x20);
    LoadPreviewMap(gGameState.mapNumber);
    DrawSelectedMapPreviewTiles(0x06015820);
    FreePreviewMap();
    LoadPalette(&gMapListScrollBarPalette, 0x2E0, 0x20);
    ((s32 (*)(void *, s32))DecompressNow)(&gFieldTrainingCursorTiles, 0x06016240);
    ((s32 (*)(void *, s32))DecompressNow)(&gMapListScrollBarTiles, 0x06016540);
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
    SetupFieldTrainingBlending();
    PlayMusic(0xCE);
}

/* Starts the opening dialogue script of the Field Training screen. */
void StartFieldTrainingIntro(void)
{
    StartEvent(&gFieldTrainingIntroScript);
}

/*
 * Waits for the opening dialogue to end, then starts the description (or briefing) of the current
 * entry and lets the screen's script continue.
 */
void WaitFieldTrainingIntro(void)
{
    if ((IsAnyEventActive() << 0x18) == 0)
    {
        if (gFieldTrainingMenu->state != 0)
        {
            StartFieldTrainingBriefing(gFieldTrainingMenu->selectedEntry);
        }
        else
        {
            StartFieldTrainingDescription(gFieldTrainingMenu->selectedEntry);
        }
        ClearTaskUpdateFunction((u8)gCurrentTask);
    }
}

/*
 * Moves the Field Training list cursor with up and down, scrolls the list if needed, changes the
 * description text and redraws the list.
 */
void UpdateFieldTrainingListInput(void)
{
    s32 moved = 0;
    s32 newIndex;
    s32 firstVisible;
    s32 removed;

    if (gKeyState->repeated & KEY_UP)
    {
        if ((s16)gFieldTrainingMenu->selectedEntry == (u8)gMapList.currentIndex)
            return;
        newIndex = (u16)gFieldTrainingMenu->selectedEntry;
        newIndex--;
        gFieldTrainingMenu->selectedEntry = newIndex;
        moved = 1;
        firstVisible = (u16)gFieldTrainingMenu->firstVisibleEntry;
        removed = 0;
        if (newIndex == firstVisible && gFieldTrainingMenu->firstVisibleEntry > removed)
        {
            gFieldTrainingMenu->firstVisibleEntry = firstVisible - 1;
            gFieldTrainingMenu->redrawRequest = LIST_REDRAW_SCROLL_UP;
        }
    }
    if (gKeyState->repeated & KEY_DOWN)
    {
        if ((s16)gFieldTrainingMenu->selectedEntry == gFieldTrainingMenu->entryCount - 1)
            return;
        gFieldTrainingMenu->selectedEntry++;
        moved = 1;
        newIndex = (s16)gFieldTrainingMenu->selectedEntry;
        firstVisible = gFieldTrainingMenu->firstVisibleEntry;
        if (newIndex - firstVisible == 3 && firstVisible <= gFieldTrainingMenu->entryCount - 5)
        {
            gFieldTrainingMenu->firstVisibleEntry++;
            gFieldTrainingMenu->redrawRequest = LIST_REDRAW_SCROLL_DOWN;
        }
    }
    if (moved == 1)
    {
        PlaySoundEffect(SOUND_CURSOR);
        StopFieldTrainingDescription();
        StartFieldTrainingDescription((s16)gFieldTrainingMenu->selectedEntry);
    }
    DrawFieldTrainingMapList(4, gFieldTrainingMenu->firstVisibleEntry, 3);
}

/*
 * Runs the Field Training screen each frame: choosing a map with A or Start, leaving with B,
 * showing the briefing and map preview, and returning to the list if B is pressed during the
 * briefing.
 */
void UpdateFieldTrainingScreen(void)
{
    switch (gFieldTrainingMenu->state)
    {
    case FT_STATE_LIST:
    {
        u16 unused;

        if (gKeyState->pressed & KEY_B)
        {
            PlaySoundEffect(SOUND_CANCEL);
            StopFieldTrainingDescription();
            StartEvent(&gFieldTrainingExitScript);
            gScriptCancelRequested = 1;
            goto exit_screen;
        }
        if (gKeyState->pressed & 9) /* A or Start */
        {
            gGameState.mapNumber = gMapList.mapNumbers[(s16)gFieldTrainingMenu->selectedEntry];
            StopFieldTrainingDescription();
            StartFieldTrainingBriefing(gFieldTrainingMenu->selectedEntry);
            FillTilemapRect(&gBg0TilemapBuffer, 1, 5, 0xB, 8, FIELD_TRAINING_PREVIEW_TILE);
            RequestBg0TilemapUpdate();
            LoadPreviewMap(gGameState.mapNumber);
            DrawSelectedMapPreviewTiles((u16 *)FIELD_TRAINING_PREVIEW_VRAM);
            FreePreviewMap();
            gFieldTrainingMenu->state += 1;
            PlaySoundEffect(0x71);
        }
        goto tail;
    }

    case FT_STATE_BRIEFING:
        if (gKeyState->unfilteredPressed & KEY_B)
        {
            PlaySoundEffect(SOUND_CANCEL);
            StopFieldTrainingBriefing(gFieldTrainingMenu->selectedEntry);
            StartEvent(&gFieldTrainingReturnToListScript);
            gFieldTrainingMenu->state = gFieldTrainingMenu->state + 1;
            goto tail;
        }
        if ((IsAnyEventActive() << 0x18) != 0)
            goto tail;
        StartEvent(&gFieldTrainingExitScript);

exit_screen:
        ClearTaskUpdateFunction((u8)gCurrentTask);
        return;

    case FT_STATE_RETURNING:
        gFieldTrainingMenu->state = FT_STATE_READY;
        goto tail;

    case FT_STATE_READY:
        StartFieldTrainingDescription(gFieldTrainingMenu->selectedEntry);
        gFieldTrainingMenu->redrawRequest = LIST_REDRAW_ALL;
        DrawFieldTrainingMapList(4, (u16)gFieldTrainingMenu->firstVisibleEntry, 3);
        gFieldTrainingMenu->state = FT_STATE_LIST;

    default:
tail:
        if (gFieldTrainingMenu->state == FT_STATE_LIST)
        {
            UpdateFieldTrainingListInput();
            DrawFieldTrainingCursor(
                3, (u16)(((gFieldTrainingMenu->selectedEntry - gFieldTrainingMenu->firstVisibleEntry) << 4)
                         + 0x28));
        }
        return;
    }
}

/*
 * Lets the Field Training screen's script continue once no dialogue is running any more; the step
 * that follows the main update.
 */
void WaitFieldTrainingExitDialogue(void)
{
    if ((IsAnyEventActive() << 0x18) == 0)
        ClearTaskUpdateFunction((u8)gCurrentTask);
}

/*
 * Draws the CO name and picture, the screen title, and either the map preview or the scroll bar
 * and rank emblems, depending on the state of the Field Training screen.
 */
void DrawFieldTrainingSprites(void)
{
    DrawCoName(0xAC, 0x60, 0, 0x2B5, 8);
    if (gFieldTrainingMenu->state != FT_STATE_LIST)
    {
        DrawSprite(0x23, 0x435, &gFieldTrainingMapPreviewSprite, 0x52C1);
    }
    else
    {
        DrawFieldTrainingScrollBar();
        DrawRankEmblems(0x65, 0, (u16)gFieldTrainingMenu->firstVisibleEntry, 4, 0x332, 0xC);
    }
    DrawSprite(0x88, 4, &gCoPortraitSprite, 0x6D75);
    DrawScreenTitle(0x14D, 4);
    AnimateArrowTiles();
}

/* Starts the task that draws the sprites of the Field Training screen every frame. */
void StartFieldTrainingSprites(void)
{
    CreateTask(gFieldTrainingSpritesScript, 0);
}

/* Ends the task that draws the sprites of the Field Training screen. */
void StopFieldTrainingSprites(void)
{
    EndTaskByScript((void *)gFieldTrainingSpritesScript);
}
