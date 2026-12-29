/*
 * Map editor selection strip: sliding ring of terrains or units to choose what to place, with
 * army selection and saving and restoring the choice.
 */

#include "system.h"
#include "menu.h"
#include "editor.h"
#include "title.h"
#include "sound.h"

#define EDITOR_ITEM_TERRAIN 0
#define EDITOR_ITEM_UNIT    1

#define EDITOR_MODE_MAP 1

/* gMapEditor->flags */
#define EDITOR_FLAG_TERRAIN_SAVED   1
#define EDITOR_FLAG_UNIT_SAVED      2
#define EDITOR_FLAG_STRIP_READY     0x10
#define EDITOR_FLAG_STRIP_CANCELLED 0x20
#define EDITOR_FLAG_STRIP_OPEN      0x40

/* flags of a strip entry */
#define ENTRY_VISIBLE  1
#define ENTRY_REDRAW   8    /* probably: its picture must be loaded again */
#define ENTRY_FLIPPING 0x10 /* drawn with the scale of the army change */
#define ENTRY_SQUASHED 0x30 /* drawn with the scale of the terrain / units change */
#define ENTRY_EDGE_ON  0x40 /* too thin to be drawn, in the middle of its flip */

/* The entries form a ring; all but one are on screen, the spare one is about to slide in. */
#define TERRAIN_RING_SIZE   10
#define UNIT_RING_SIZE      8
#define STRIP_ENTRY_COUNT   10
#define TERRAIN_MIDDLE_SLOT 4
#define UNIT_MIDDLE_SLOT    3

/* Everything that can be chosen; the properties are the last terrains of the list. */
#define TERRAIN_LIST_SIZE    14
#define UNIT_LIST_SIZE       19
#define PROPERTY_KIND_COUNT  5
#define FIRST_PROPERTY_INDEX (TERRAIN_LIST_SIZE - PROPERTY_KIND_COUNT)
#define ITEM_LIST_END        0xFF
#define PROPERTY_ROW_SIZE    ((ARMY_COUNT + 1) * 2)

#define EDITOR_SPECIAL_UNIT 0x19
#define UNIT_TYPE_MASK      0x3F
#define UNIT_ARMY_SHIFT     6
#define ARMY_COUNT          4

/* Owner bits of a terrain, 0 = neutral */
#define OWNED_BY(army) ((army) << 5)

#define STRIP_WINDOW_TOP    0x78
#define STRIP_Y             (0x70 << 8)
#define STRIP_START_Y       (0x82 << 8)
#define TERRAIN_SPACING     24 /* pixels between the first entry and the one hidden on its left */
#define UNIT_SPACING        33
#define SCROLL_TARGET_SPEED 0x600
#define SCROLL_MAX_SPEED    0x480

#define SCALE_ONE       0x100
#define SCALE_MIN       0x10
#define SCALE_STEP      0x40
#define FLIP_SCALES_END -1

#define SOUND_STRIP_MOVE 0x64

#define ARROW_Y(pixels)         ((pixels) << 4)
#define ARROW_PAUSE_FRAMES      30
#define SPRITE_SEMI_TRANSPARENT 0x400

/* The match needs this call without conversion of the arguments to u16. */
#define SET_SPRITE_MATRIX ((void (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)

/* gMapEditor->modeState while the strip is used */
enum
{
    STRIP_OPEN = 0,
    STRIP_SLIDE_IN = 2,
    STRIP_SPREAD = 4,
    STRIP_CHANGE_ARMY = 0x28,
    STRIP_FLIP_SHRINK = 0x2A,
    STRIP_FLIP_TURN = 0x2B,
    STRIP_FLIP_SET_ARMY = 0x2C,
    STRIP_FLIP_REDRAW = 0x2D,
    STRIP_FLIP_GROW = 0x2E,
    STRIP_FLIP_END = 0x30,
    STRIP_SETTLED = 0x32,
    STRIP_CHOOSE = 0x33,
    STRIP_SCROLL_LEFT = 0x34,
    STRIP_SCROLL_RIGHT = 0x35,
    STRIP_MOVING_LEFT = 0x36,
    STRIP_MOVING_RIGHT = 0x37,
    STRIP_CLOSE = 0x3C,
    STRIP_SLIDE_OUT = 0x41,
    STRIP_LEAVE = 0x46,
    STRIP_TO_TERRAIN = 0x50,
    STRIP_TO_TERRAIN_SQUASH = 0x51,
    STRIP_TO_UNITS = 0x5A,
    STRIP_TO_UNITS_SQUASH = 0x5B,
    STRIP_REFILL = 0x64,
    STRIP_REFILL_WAIT = 0x65,
    STRIP_REOPEN = 0x66
};

/* gMapEditor->pageArrowState while the strip is used */
enum
{
    ARROWS_MOVE_APART = 0,
    ARROWS_MOVE_BACK = 10,
    ARROWS_PAUSE = 20
};

extern s32 gSelectionEntryXPositions[][10];
extern s8 gSelectionScrollLeftOffsets[][10];
extern s32 gSelectionScrollRightOffsets[][10];
extern s16 gSelectionFlipScales[];

extern u16 gEditorTerrainItems[];
extern u16 gEditorUnitItems[];
extern u16 gEditorPropertyItems[]; /* pairs item, tile: for each kind of property, neutral then each army */
extern u8 gEditorSelectionArrowsTask;
extern u8 gEditorSelectionUpperArrowSprite[];
extern u8 gEditorSelectionLowerArrowSprite[];

/*
 * Runs the map editor's sliding strip for choosing a terrain or unit: opening, scrolling with Left
 * and Right, changing army with Up and Down, switching between terrain and units with L, R or
 * Select, confirming with A and cancelling with B.
 */
void UpdateEditorSelectionStrip(void)
{
    s32 ringSize;
    s32 last;
    s32 i;
    s32 j;
    s32 distanceOrScale; /* one variable for both, needed to match */
    s32 count;
    s32 army;
    s32 item;
    s32 unitType;
    u16 unit;
    struct EditorSelectionEntry *entry;

    if (gMapEditor->isModeStarting != 0)
    {
        gMapEditor->flags |= EDITOR_FLAG_STRIP_OPEN;
        gMapEditor->isModeStarting = 0;
        gMapEditor->modeState = STRIP_OPEN;
        gMapEditor->panelSpeedY = 0;
        gMapEditor->firstStripEntry = 0;
        gMapEditor->flags &= ~EDITOR_FLAG_STRIP_CANCELLED;
        gMapEditor->flags &= ~(EDITOR_FLAG_TERRAIN_SAVED | EDITOR_FLAG_UNIT_SAVED);
        BuildEditorSelectableItems(gMapEditor->itemKind, gMapEditor->itemKind == EDITOR_ITEM_TERRAIN
                                                             ? gMapEditor->propertyArmy
                                                             : gMapEditor->unitArmy);
        LoadEditorItemPalettes();
        InitEditorWindowDarkening(0, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_HEIGHT);
        gBlendCnt.firstTargetBg1 = 1;
        gBlendCnt.firstTargetBg3 = 1;
        gBlendCnt.firstTargetSprites = 1;
        gBlendCnt.secondTargetBg1 = 1;
        gBlendCnt.secondTargetBg3 = 1;
        gBlendCnt.secondTargetSprites = 1;
        gBlendBrightness = 8;
        gBlendWeightA = 0x10;
        gBlendWeightB = 0;
    }

    if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
    {
        ringSize = TERRAIN_RING_SIZE;
        last = TERRAIN_RING_SIZE - 1;
    }
    else
    {
        ringSize = UNIT_RING_SIZE;
        last = UNIT_RING_SIZE - 1;
    }

    switch (gMapEditor->modeState)
    {
    case STRIP_OPEN:
        gMapEditor->modeState = STRIP_SLIDE_IN;
        gMapEditor->flags |= EDITOR_FLAG_STRIP_OPEN;
        InitEditorSelectionStrip(gMapEditor->itemKind, -1);
        HideEditorItemPanel();
        HideEditorCoordinatePanel();
        PlaySoundEffect(SOUND_CONFIRM);
        SaveEditorSelection();
        break;
    case STRIP_SLIDE_IN:
        *(vu8 *)&gWindow0Top -= 8;
        if (*(vu8 *)&gWindow0Top < STRIP_WINDOW_TOP)
        {
            gWindow0Top = STRIP_WINDOW_TOP;
            gMapEditor->modeState = STRIP_SPREAD;
            UpdateSpareSelectionEntry();
            i = gMapEditor->firstStripEntry;
            for (j = 0; j < last; j++)
            {
                entry = &gEditorSelectionEntries[i];
                i++;
                entry->flags = (entry->flags | (ENTRY_VISIBLE | ENTRY_REDRAW)) & ~ENTRY_SQUASHED;
                if (i >= ringSize)
                    i -= ringSize;
            }
        }
        break;
    case STRIP_SPREAD:
        /* The entries slide up, then away from the middle to their places. */
        count = 0;
        i = gMapEditor->firstStripEntry;
        for (j = 0; j < last; j++)
        {
            entry = &gEditorSelectionEntries[i];
            entry->y -= 0x300;
            if ((entry->y >> 8) < (STRIP_Y >> 8))
                entry->y = STRIP_Y;
            distanceOrScale = entry->targetX - (entry->x >> 8);
            if (distanceOrScale < 0)
            {
                entry->speedX -= 0x200;
                entry->x += entry->speedX;
                if ((entry->x >> 8) <= entry->targetX)
                    entry->x = entry->targetX << 8;
            }
            else if (distanceOrScale > 0)
            {
                entry->speedX += 0x200;
                entry->x += entry->speedX;
                if ((entry->x >> 8) >= entry->targetX)
                    entry->x = entry->targetX << 8;
            }
            else
            {
                count++;
                if (count >= last)
                    gMapEditor->modeState = STRIP_SETTLED;
            }
            i++;
            if (i >= ringSize)
                i -= ringSize;
        }
        break;
    case STRIP_SETTLED:
        entry = &gEditorSelectionEntries[UpdateSpareSelectionEntry()];
        entry->x = gSelectionEntryXPositions[gMapEditor->itemKind][gMapEditor->itemKind == EDITOR_ITEM_TERRAIN
                                                                       ? TERRAIN_RING_SIZE - 1
                                                                       : UNIT_RING_SIZE - 1]
                   << 8;
        gMapEditor->flags |= EDITOR_FLAG_STRIP_READY;
        gMapEditor->modeState = STRIP_CHOOSE;
        if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
            LoadEditorItemPalettes();
        /* fall through */
    case STRIP_CHOOSE:
        if (gKeyState->pressed & KEY_SELECT)
        {
            gMapEditor->modeState =
                gMapEditor->itemKind == EDITOR_ITEM_TERRAIN ? STRIP_TO_UNITS : STRIP_TO_TERRAIN;
        }
        else if (gKeyState->pressed & KEY_L)
        {
            if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
                gMapEditor->modeState = STRIP_TO_UNITS;
        }
        else if (gKeyState->pressed & KEY_R)
        {
            if (gMapEditor->itemKind == EDITOR_ITEM_UNIT)
                gMapEditor->modeState = STRIP_TO_TERRAIN;
        }
        else
        {
            /* i = place in the list of the item that slides in */
            if (gKeyState->held & KEY_RIGHT)
            {
                gMapEditor->modeState = STRIP_SCROLL_LEFT;
                i = last;
                if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
                {
                    i += gMapEditor->terrainListIndex;
                    if (i >= TERRAIN_LIST_SIZE)
                        i -= TERRAIN_LIST_SIZE;
                }
                else
                {
                    i += gMapEditor->unitListIndex;
                    if (i >= UNIT_LIST_SIZE)
                        i -= UNIT_LIST_SIZE;
                }
                j = UpdateSpareSelectionEntry();
                gEditorSelectionEntries[j].item = gEditorSelectableItems[i].item;
                gEditorSelectionEntries[j].spriteSlot = j;
                gEditorSelectionEntries[j].flags |= ENTRY_VISIBLE | ENTRY_REDRAW;
                PlaySoundEffect(SOUND_STRIP_MOVE);
            }
            else if (gKeyState->held & KEY_LEFT)
            {
                gMapEditor->modeState = STRIP_SCROLL_RIGHT;
                if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
                {
                    i = gMapEditor->terrainListIndex - 1;
                    if (i < 0)
                        i += TERRAIN_LIST_SIZE;
                }
                else
                {
                    i = gMapEditor->unitListIndex - 1;
                    if (i < 0)
                        i += UNIT_LIST_SIZE;
                }
                j = UpdateSpareSelectionEntry();
                gEditorSelectionEntries[j].item = gEditorSelectableItems[i].item;
                gEditorSelectionEntries[j].spriteSlot = j;
                gEditorSelectionEntries[j].flags |= ENTRY_VISIBLE | ENTRY_REDRAW;
                PlaySoundEffect(SOUND_STRIP_MOVE);
            }
            if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
            {
                i = gMapEditor->firstStripEntry + TERRAIN_MIDDLE_SLOT;
                if (i >= TERRAIN_RING_SIZE)
                    i -= TERRAIN_RING_SIZE;
            }
            else
            {
                i = gMapEditor->firstStripEntry + UNIT_MIDDLE_SLOT;
                if (i >= UNIT_RING_SIZE)
                    i -= UNIT_RING_SIZE;
            }
            if ((gKeyState->repeated | gKeyState->pressed) & (KEY_UP | KEY_DOWN))
            {
                gMapEditor->modeState = STRIP_CHANGE_ARMY;
            }
            else if (gKeyState->pressed & KEY_A)
            {
                gMapEditor->flags &= ~EDITOR_FLAG_STRIP_CANCELLED;
                gMapEditor->modeState = STRIP_CLOSE;
            }
            else if (gKeyState->pressed & KEY_B)
            {
                gMapEditor->flags |= EDITOR_FLAG_STRIP_CANCELLED;
                gMapEditor->modeState = STRIP_CLOSE;
            }
        }
        break;
    }

    switch (gMapEditor->modeState)
    {
    case STRIP_SCROLL_LEFT:
        j = UpdateSpareSelectionEntry();
        entry = &gEditorSelectionEntries[j];
        entry->targetX =
            gSelectionEntryXPositions[gMapEditor->itemKind]
                                     [gMapEditor->itemKind == EDITOR_ITEM_TERRAIN ? TERRAIN_RING_SIZE - 1
                                                                                  : UNIT_RING_SIZE - 1];
        entry->x = entry->targetX << 8;
        entry->y = STRIP_Y;
        i = gMapEditor->firstStripEntry;
        for (j = 0; j < ringSize; j++)
        {
            entry = &gEditorSelectionEntries[i];
            entry->targetX += gSelectionScrollLeftOffsets[gMapEditor->itemKind][j];
            entry->speedX = 0;
            i++;
            if (i >= ringSize)
                i -= ringSize;
        }
        gMapEditor->modeState = STRIP_MOVING_LEFT;
        if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
        {
            gMapEditor->terrainListIndex++;
            if (gMapEditor->terrainListIndex >= TERRAIN_LIST_SIZE)
                gMapEditor->terrainListIndex -= TERRAIN_LIST_SIZE;
        }
        else
        {
            gMapEditor->unitListIndex++;
            if (gMapEditor->unitListIndex >= UNIT_LIST_SIZE)
                gMapEditor->unitListIndex -= UNIT_LIST_SIZE;
        }
        break;
    case STRIP_SCROLL_RIGHT:
        j = UpdateSpareSelectionEntry();
        entry = &gEditorSelectionEntries[j];
        entry->targetX = gSelectionEntryXPositions[gMapEditor->itemKind][0]
                         - (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN ? TERRAIN_SPACING : UNIT_SPACING);
        entry->x = entry->targetX << 8;
        entry->y = STRIP_Y;
        i = gMapEditor->firstStripEntry;
        for (j = 0; j < ringSize; j++)
        {
            entry = &gEditorSelectionEntries[i];
            entry->targetX += gSelectionScrollRightOffsets[gMapEditor->itemKind][j];
            entry->speedX = 0;
            i++;
            if (i >= ringSize)
                i -= ringSize;
        }
        gMapEditor->modeState = STRIP_MOVING_RIGHT;
        if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
        {
            gMapEditor->terrainListIndex--;
            if (gMapEditor->terrainListIndex < 0)
                gMapEditor->terrainListIndex += TERRAIN_LIST_SIZE;
        }
        else
        {
            gMapEditor->unitListIndex--;
            if (gMapEditor->unitListIndex < 0)
                gMapEditor->unitListIndex += UNIT_LIST_SIZE;
        }
        break;
    }

    switch (gMapEditor->modeState)
    {
    case STRIP_MOVING_LEFT:
    case STRIP_MOVING_RIGHT:
        count = 0;
        i = gMapEditor->firstStripEntry;
        for (j = 0; j < ringSize; j++)
        {
            entry = &gEditorSelectionEntries[i];
            distanceOrScale = entry->targetX - (entry->x >> 8);
            if (distanceOrScale < 0)
            {
                distanceOrScale = (-SCROLL_TARGET_SPEED - entry->speedX) >> 2; /* change of speed */
                entry->speedX += distanceOrScale;
                if (entry->speedX <= -SCROLL_MAX_SPEED)
                    entry->speedX = -SCROLL_MAX_SPEED;
                entry->x += entry->speedX;
                if ((entry->x >> 8) <= entry->targetX)
                    entry->x = entry->targetX << 8;
            }
            else if (distanceOrScale > 0)
            {
                distanceOrScale = (SCROLL_TARGET_SPEED - entry->speedX) >> 2; /* change of speed */
                entry->speedX += distanceOrScale;
                if (entry->speedX >= SCROLL_MAX_SPEED)
                    entry->speedX = SCROLL_MAX_SPEED;
                entry->x += entry->speedX;
                if ((entry->x >> 8) >= entry->targetX)
                    entry->x = entry->targetX << 8;
            }
            else
            {
                count++;
                if (count >= ringSize)
                {
                    if (gMapEditor->modeState == STRIP_MOVING_LEFT)
                    {
                        gMapEditor->firstStripEntry++;
                        if (gMapEditor->firstStripEntry > last)
                            gMapEditor->firstStripEntry = 0;
                    }
                    if (gMapEditor->modeState == STRIP_MOVING_RIGHT)
                    {
                        gMapEditor->firstStripEntry--;
                        if (gMapEditor->firstStripEntry < 0)
                            gMapEditor->firstStripEntry = last;
                    }
                    gMapEditor->modeState = STRIP_SETTLED;
                }
            }
            i++;
            if (i >= ringSize)
                i -= ringSize;
        }
        break;
    case STRIP_CLOSE:
        PlaySoundEffect(gMapEditor->flags & EDITOR_FLAG_STRIP_CANCELLED ? SOUND_CANCEL : SOUND_CONFIRM);
        for (j = 0; j < ringSize; j++)
            gEditorSelectionEntries[j].flags &= ~ENTRY_VISIBLE;
        gMapEditor->flags &= ~EDITOR_FLAG_STRIP_READY;
        StopEditorSelectionArrows();
        gMapEditor->stripTimer = 30;
        gMapEditor->modeState = STRIP_SLIDE_OUT;
        gMapEditor->flags &= ~EDITOR_FLAG_STRIP_OPEN;
        /* fall through */
    case STRIP_SLIDE_OUT:
        *(vu8 *)&gWindow0Top += 6;
        if (*(vu8 *)&gWindow0Top >= SCREEN_HEIGHT)
        {
            gWindow0Top = SCREEN_HEIGHT;
            gMapEditor->modeState = STRIP_LEAVE;
            ShowEditorItemPanel();
            ShowEditorCoordinatePanel();
            if (gMapEditor->flags & EDITOR_FLAG_STRIP_CANCELLED)
            {
                if (gMapEditor->flags & EDITOR_FLAG_TERRAIN_SAVED)
                {
                    gMapEditor->selectedTerrain = gMapEditor->savedTerrain;
                    gMapEditor->terrainListIndex = gMapEditor->savedTerrainListIndex;
                    gMapEditor->propertyArmy = gMapEditor->savedPropertyArmy;
                }
                if (gMapEditor->flags & EDITOR_FLAG_UNIT_SAVED)
                {
                    gMapEditor->selectedUnit = gMapEditor->savedUnit;
                    gMapEditor->unitListIndex = gMapEditor->savedUnitListIndex;
                    gMapEditor->unitArmy = gMapEditor->savedUnitArmy;
                }
            }
            else if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
            {
                i = gMapEditor->firstStripEntry + TERRAIN_MIDDLE_SLOT;
                if (i >= TERRAIN_RING_SIZE)
                    i -= TERRAIN_RING_SIZE;
                gMapEditor->selectedTerrain = (u16)gEditorSelectionEntries[i].item;
                if (gMapEditor->flags & EDITOR_FLAG_UNIT_SAVED)
                {
                    gMapEditor->selectedUnit = gMapEditor->savedUnit;
                    gMapEditor->unitListIndex = gMapEditor->savedUnitListIndex;
                    gMapEditor->unitArmy = gMapEditor->savedUnitArmy;
                }
            }
            else
            {
                i = gMapEditor->firstStripEntry + UNIT_MIDDLE_SLOT;
                if (i >= UNIT_RING_SIZE)
                    i -= UNIT_RING_SIZE;
                unit = (u16)gEditorSelectionEntries[i].item;
                /* The resets of item and the mask in two steps are needed to match. */
                item = 0;
                item = unit;
                if (item != EDITOR_SPECIAL_UNIT)
                {
                    item = 0;
                    unitType = UNIT_TYPE_MASK;
                    unitType &= unit;
                    gMapEditor->selectedUnit = unitType | ((gMapEditor->unitArmy - 1) << UNIT_ARMY_SHIFT);
                }
                else
                {
                    gMapEditor->selectedUnit = item;
                }
                item = 0;
                if (gMapEditor->flags & EDITOR_FLAG_TERRAIN_SAVED)
                {
                    gMapEditor->selectedTerrain = gMapEditor->savedTerrain;
                    gMapEditor->terrainListIndex = gMapEditor->savedTerrainListIndex;
                    gMapEditor->propertyArmy = gMapEditor->savedPropertyArmy;
                }
            }
            ReloadEditorPanelTiles();
        }
        break;
    }

    switch (gMapEditor->modeState)
    {
    case STRIP_LEAVE:
        if (gMapEditor->panelY <= 0x6A)
            SetEditorMode(EDITOR_MODE_MAP);
        break;
    case STRIP_TO_TERRAIN:
        StopEditorSelectionArrows();
        gMapEditor->firstStripEntry = 0;
        for (j = 0; j < STRIP_ENTRY_COUNT; j++)
            gEditorSelectionEntries[j].flags |= ENTRY_SQUASHED;
        gMapEditor->stripScale = SCALE_ONE;
        gMapEditor->modeState++;
        break;
    case STRIP_TO_TERRAIN_SQUASH:
        distanceOrScale = gMapEditor->stripScale;
        distanceOrScale -= SCALE_STEP;
        if (distanceOrScale < SCALE_MIN)
            distanceOrScale = SCALE_MIN;
        gMapEditor->stripScale = distanceOrScale;
        SET_SPRITE_MATRIX(0, GetCos(0) * 4 / SCALE_ONE, (s16)(-(GetSin(0) * 4) / distanceOrScale),
                          GetSin(0) * 4 / SCALE_ONE, (s16)(GetCos(0) * 4 / distanceOrScale));
        if (distanceOrScale <= SCALE_MIN)
        {
            for (j = 0; j < STRIP_ENTRY_COUNT; j++)
                gEditorSelectionEntries[j].flags &= ~(ENTRY_VISIBLE | ENTRY_SQUASHED);
            gMapEditor->modeState = STRIP_REFILL;
            gMapEditor->itemKind = EDITOR_ITEM_TERRAIN;
        }
        break;
    case STRIP_TO_UNITS:
        StopEditorSelectionArrows();
        gMapEditor->firstStripEntry = 0;
        for (j = 0; j < STRIP_ENTRY_COUNT; j++)
            gEditorSelectionEntries[j].flags |= ENTRY_SQUASHED;
        gMapEditor->stripScale = SCALE_ONE;
        gMapEditor->modeState++;
        break;
    case STRIP_TO_UNITS_SQUASH:
        distanceOrScale = gMapEditor->stripScale;
        distanceOrScale -= SCALE_STEP;
        if (distanceOrScale < SCALE_MIN)
            distanceOrScale = SCALE_MIN;
        gMapEditor->stripScale = distanceOrScale;
        SET_SPRITE_MATRIX(0, GetCos(0) * 4 / SCALE_ONE, (s16)(-(GetSin(0) * 4) / distanceOrScale),
                          GetSin(0) * 4 / SCALE_ONE, (s16)(GetCos(0) * 4 / distanceOrScale));
        if (distanceOrScale <= SCALE_MIN)
        {
            for (j = 0; j < STRIP_ENTRY_COUNT; j++)
                gEditorSelectionEntries[j].flags &= ~(ENTRY_VISIBLE | ENTRY_SQUASHED);
            gMapEditor->modeState = STRIP_REFILL;
            gMapEditor->itemKind = EDITOR_ITEM_UNIT;
        }
        break;
    }

    switch (gMapEditor->modeState)
    {
    case STRIP_REFILL:
        BuildEditorSelectableItems(gMapEditor->itemKind, gMapEditor->itemKind == EDITOR_ITEM_TERRAIN
                                                             ? gMapEditor->propertyArmy
                                                             : gMapEditor->unitArmy);
        InitEditorSelectionStrip(gMapEditor->itemKind, -1);
        SaveEditorSelection();
        LoadEditorItemPalettes();
        gMapEditor->modeState++;
        gMapEditor->stripTimer = 10;
        break;
    case STRIP_REFILL_WAIT:
        if (gMapEditor->stripTimer-- <= 0)
            gMapEditor->modeState++;
        break;
    case STRIP_REOPEN:
        PlaySoundEffect(SOUND_CONFIRM);
        gMapEditor->modeState = STRIP_SPREAD;
        BuildEditorSelectableItems(gMapEditor->itemKind, gMapEditor->itemKind == EDITOR_ITEM_TERRAIN
                                                             ? gMapEditor->propertyArmy
                                                             : gMapEditor->unitArmy);
        UpdateSpareSelectionEntry();
        i = gMapEditor->firstStripEntry;
        for (j = 0; j < ringSize - 1; j++)
        {
            entry = &gEditorSelectionEntries[i];
            i++;
            entry->flags = (entry->flags | ENTRY_VISIBLE) & ~ENTRY_SQUASHED;
            if (i >= ringSize)
                i -= ringSize;
        }
        break;
    }

    switch (gMapEditor->modeState)
    {
    /* The items turn around like cards: narrower, new army, wider again. */
    case STRIP_CHANGE_ARMY:
        if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
        {
            i = gMapEditor->firstStripEntry + TERRAIN_MIDDLE_SLOT;
            if (i >= TERRAIN_RING_SIZE)
                i -= TERRAIN_RING_SIZE;
            if (GetPropertyKind((u16)gEditorSelectionEntries[i].item) == 0)
            {
                gMapEditor->modeState = STRIP_CHOOSE;
                break;
            }
            army = gMapEditor->propertyArmy;
            if (gKeyState->repeated & KEY_UP)
            {
                army++;
                if (army > ARMY_COUNT)
                    army = 0;
                PlaySoundEffect(SOUND_STRIP_MOVE);
            }
            else if (gKeyState->repeated & KEY_DOWN)
            {
                army--;
                if (army < 0)
                    army = ARMY_COUNT;
                PlaySoundEffect(SOUND_STRIP_MOVE);
            }
            gMapEditor->stripAnimation = army;
            for (j = 0; j < STRIP_ENTRY_COUNT; j++)
            {
                if (GetPropertyKind((u16)gEditorSelectionEntries[j].item))
                    gEditorSelectionEntries[j].flags |= ENTRY_FLIPPING;
            }
        }
        else
        {
            i = gMapEditor->firstStripEntry + UNIT_MIDDLE_SLOT;
            if (i >= UNIT_RING_SIZE)
                i -= UNIT_RING_SIZE;
            if ((u16)gEditorSelectionEntries[i].item == EDITOR_SPECIAL_UNIT)
            {
                gMapEditor->modeState = STRIP_CHOOSE;
                break;
            }
            army = gMapEditor->unitArmy;
            if (gKeyState->repeated & KEY_UP)
            {
                army++;
                if (army > ARMY_COUNT)
                    army = 1;
                PlaySoundEffect(SOUND_STRIP_MOVE);
            }
            else if (gKeyState->repeated & KEY_DOWN)
            {
                army--;
                if (army <= 0)
                    army = ARMY_COUNT;
                PlaySoundEffect(SOUND_STRIP_MOVE);
            }
            gMapEditor->stripAnimation = army;
            for (j = 0; j < STRIP_ENTRY_COUNT; j++)
            {
                if ((u16)gEditorSelectionEntries[j].item != EDITOR_SPECIAL_UNIT)
                    gEditorSelectionEntries[j].flags |= ENTRY_FLIPPING;
            }
        }
        gMapEditor->stripAnimationFrame = 0;
        gMapEditor->stripScale = gSelectionFlipScales[gMapEditor->stripAnimationFrame++];
        SET_SPRITE_MATRIX(0, GetCos(0) * 4 / SCALE_ONE, -(GetSin(0) * 4) / SCALE_ONE,
                          GetSin(0) * 4 / SCALE_ONE, GetCos(0) * 4 / SCALE_ONE);
        gMapEditor->modeState = STRIP_FLIP_SHRINK;
        break;
    case STRIP_FLIP_SHRINK:
        distanceOrScale = gSelectionFlipScales[gMapEditor->stripAnimationFrame++];
        gMapEditor->stripScale = distanceOrScale;
        if (distanceOrScale == 0)
        {
            gMapEditor->modeState++;
            if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
            {
                for (j = 0; j < STRIP_ENTRY_COUNT; j++)
                {
                    if (GetPropertyKind((u16)gEditorSelectionEntries[j].item))
                        gEditorSelectionEntries[j].flags |= ENTRY_EDGE_ON;
                }
            }
            else
            {
                for (j = 0; j < STRIP_ENTRY_COUNT; j++)
                {
                    if ((u16)gEditorSelectionEntries[j].item != EDITOR_SPECIAL_UNIT)
                        gEditorSelectionEntries[j].flags |= ENTRY_EDGE_ON;
                }
            }
        }
        else
        {
            if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
            {
                for (j = 0; j < STRIP_ENTRY_COUNT; j++)
                {
                    if (GetPropertyKind((u16)gEditorSelectionEntries[j].item))
                        gEditorSelectionEntries[j].flags &= ~ENTRY_EDGE_ON;
                }
            }
            else
            {
                for (j = 0; j < STRIP_ENTRY_COUNT; j++)
                {
                    if ((u16)gEditorSelectionEntries[j].item != EDITOR_SPECIAL_UNIT)
                        gEditorSelectionEntries[j].flags &= ~ENTRY_EDGE_ON;
                }
            }
        }
        gMapEditor->stripScale = distanceOrScale;
        SET_SPRITE_MATRIX(0, (s16)(GetCos(0) * 4 / distanceOrScale), -(GetSin(0) * 4) / SCALE_ONE,
                          (s16)(GetSin(0) * 4 / distanceOrScale), GetCos(0) * 4 / SCALE_ONE);
        break;
    case STRIP_FLIP_TURN:
        distanceOrScale = gSelectionFlipScales[gMapEditor->stripAnimationFrame++];
        gMapEditor->stripScale = distanceOrScale;
        if (distanceOrScale != 0)
        {
            gMapEditor->modeState++;
            if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
            {
                for (j = 0; j < STRIP_ENTRY_COUNT; j++)
                {
                    if (GetPropertyKind((u16)gEditorSelectionEntries[j].item))
                        gEditorSelectionEntries[j].flags &= ~ENTRY_EDGE_ON;
                }
            }
            else
            {
                for (j = 0; j < STRIP_ENTRY_COUNT; j++)
                {
                    if ((u16)gEditorSelectionEntries[j].item != EDITOR_SPECIAL_UNIT)
                        gEditorSelectionEntries[j].flags &= ~ENTRY_EDGE_ON;
                }
            }
            gMapEditor->stripScale = distanceOrScale;
            SET_SPRITE_MATRIX(0, (s16)(GetCos(0) * 4 / distanceOrScale), -(GetSin(0) * 4) / SCALE_ONE,
                              (s16)(GetSin(0) * 4 / distanceOrScale), GetCos(0) * 4 / SCALE_ONE);
        }
        break;
    case STRIP_FLIP_SET_ARMY:
        distanceOrScale = gSelectionFlipScales[gMapEditor->stripAnimationFrame++];
        gMapEditor->stripScale = distanceOrScale;
        if (distanceOrScale == FLIP_SCALES_END)
        {
            gMapEditor->modeState++;
            distanceOrScale = SCALE_ONE;
        }
        if (distanceOrScale >= 0)
        {
            gMapEditor->modeState++;
            if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
            {
                i = gMapEditor->firstStripEntry + TERRAIN_MIDDLE_SLOT;
                if (i >= TERRAIN_RING_SIZE)
                    i -= TERRAIN_RING_SIZE;
                SetEditorPropertyArmy((u16)gEditorSelectionEntries[i].item, gMapEditor->stripAnimation);
                StopEditorSelectionArrows();
            }
            else
            {
                SetEditorUnitArmy(gMapEditor->stripAnimation);
                StopEditorSelectionArrows();
            }
        }
        if (distanceOrScale == 0)
        {
            if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
            {
                for (j = 0; j < STRIP_ENTRY_COUNT; j++)
                {
                    if (GetPropertyKind((u16)gEditorSelectionEntries[j].item))
                        gEditorSelectionEntries[j].flags |= ENTRY_EDGE_ON;
                }
            }
            else
            {
                for (j = 0; j < STRIP_ENTRY_COUNT; j++)
                {
                    if ((u16)gEditorSelectionEntries[j].item != EDITOR_SPECIAL_UNIT)
                        gEditorSelectionEntries[j].flags |= ENTRY_EDGE_ON;
                }
            }
        }
        else
        {
            if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
            {
                i = gMapEditor->firstStripEntry;
                for (j = 0; j < STRIP_ENTRY_COUNT; j++)
                {
                    if (GetPropertyKind((u16)gEditorSelectionEntries[i].item))
                        gEditorSelectionEntries[i].flags =
                            (gEditorSelectionEntries[i].flags & ~ENTRY_EDGE_ON) | ENTRY_REDRAW;
                    i++;
                    if (i > last)
                        i = 0;
                }
            }
            else
            {
                i = gMapEditor->firstStripEntry;
                for (j = 0; j < STRIP_ENTRY_COUNT; j++)
                {
                    if ((u16)gEditorSelectionEntries[i].item != EDITOR_SPECIAL_UNIT)
                    {
                        gEditorSelectionEntries[i].flags &= ~ENTRY_EDGE_ON;
                        if (((u16)gEditorSelectionEntries[i].item & UNIT_TYPE_MASK) == UNIT_INFANTRY
                            || ((u16)gEditorSelectionEntries[i].item & UNIT_TYPE_MASK) == UNIT_MECH)
                            gEditorSelectionEntries[i].flags |= ENTRY_REDRAW;
                    }
                    i++;
                    if (i > last)
                        i = 0;
                }
            }
        }
        gMapEditor->stripScale = distanceOrScale;
        SET_SPRITE_MATRIX(0, (s16)(GetCos(0) * 4 / distanceOrScale), -(GetSin(0) * 4) / SCALE_ONE,
                          (s16)(GetSin(0) * 4 / distanceOrScale), GetCos(0) * 4 / SCALE_ONE);
        break;
    case STRIP_FLIP_REDRAW:
        gMapEditor->modeState++;
        if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
        {
            i = gMapEditor->firstStripEntry;
            for (j = 0; j < STRIP_ENTRY_COUNT; j++)
            {
                if (GetPropertyKind((u16)gEditorSelectionEntries[i].item))
                    gEditorSelectionEntries[i].flags =
                        (gEditorSelectionEntries[i].flags & ~ENTRY_EDGE_ON) | ENTRY_REDRAW;
                i++;
                if (i > last)
                    i = 0;
            }
        }
        else
        {
            i = gMapEditor->firstStripEntry;
            for (j = 0; j < STRIP_ENTRY_COUNT; j++)
            {
                if ((u16)gEditorSelectionEntries[i].item != EDITOR_SPECIAL_UNIT)
                {
                    gEditorSelectionEntries[i].flags &= ~ENTRY_EDGE_ON;
                    if (((u16)gEditorSelectionEntries[i].item & UNIT_TYPE_MASK) == UNIT_INFANTRY
                        || ((u16)gEditorSelectionEntries[i].item & UNIT_TYPE_MASK) == UNIT_MECH)
                        gEditorSelectionEntries[i].flags |= ENTRY_REDRAW;
                }
                i++;
                if (i > last)
                    i = 0;
            }
        }
        /* fall through */
    case STRIP_FLIP_GROW:
        gMapEditor->stripAnimationFrame++;
        distanceOrScale = gSelectionFlipScales[gMapEditor->stripAnimationFrame];
        if (distanceOrScale == FLIP_SCALES_END)
        {
            distanceOrScale = SCALE_ONE;
            gMapEditor->modeState = STRIP_FLIP_END;
            gMapEditor->stripTimer = 2;
        }
        gMapEditor->stripScale = distanceOrScale;
        SET_SPRITE_MATRIX(0, (s16)(GetCos(0) * 4 / distanceOrScale), -(GetSin(0) * 4) / SCALE_ONE,
                          (s16)(GetSin(0) * 4 / distanceOrScale), GetCos(0) * 4 / SCALE_ONE);
        break;
    case STRIP_FLIP_END:
        if (gMapEditor->stripTimer-- <= 0)
        {
            for (j = 0; j < STRIP_ENTRY_COUNT; j++)
                gEditorSelectionEntries[j].flags &= ~(ENTRY_SQUASHED | ENTRY_EDGE_ON);
            gMapEditor->modeState = STRIP_CHOOSE;
        }
        break;
    }
}

/*
 * Finds the last entry of the selection strip's ring (10 entries for terrain, 8 for units), used
 * for the item about to slide in; stores its index in the editor state and returns it.
 */
s32 UpdateSpareSelectionEntry(void)
{
    s32 kind;
    s32 ringSize;
    s32 lastSlot;
    s32 spareEntry;

    kind = gMapEditor->itemKind;
    ringSize = UNIT_RING_SIZE;
    if (kind == EDITOR_ITEM_TERRAIN)
        ringSize = TERRAIN_RING_SIZE;
    lastSlot = ringSize - 1;
    spareEntry = gMapEditor->firstStripEntry + lastSlot;
    if (spareEntry >= ringSize)
        spareEntry -= ringSize;
    gMapEditor->spareStripEntry = spareEntry;
    return spareEntry;
}

/*
 * Saves, only once until its flag is cleared, the item in the middle of the terrain or unit
 * selection strip, with its list position and army, in the map editor state.
 */
void SaveEditorSelection(void)
{
    struct MapEditor *editor = gMapEditor;
    s32 idx;

    if (editor->itemKind == EDITOR_ITEM_TERRAIN)
    {
        if ((editor->flags & EDITOR_FLAG_TERRAIN_SAVED) == 0)
        {
            editor->flags |= EDITOR_FLAG_TERRAIN_SAVED;
            idx = editor->firstStripEntry + TERRAIN_MIDDLE_SLOT;
            if (idx >= TERRAIN_RING_SIZE)
                idx = editor->firstStripEntry + (TERRAIN_MIDDLE_SLOT - TERRAIN_RING_SIZE);
            editor->savedTerrain = (u16)gEditorSelectionEntries[idx].item;
            editor->savedTerrainListIndex = editor->terrainListIndex;
            gMapEditor->savedPropertyArmy = gMapEditor->propertyArmy;
        }
    }
    else
    {
        if ((editor->flags & EDITOR_FLAG_UNIT_SAVED) == 0)
        {
            editor->flags |= EDITOR_FLAG_UNIT_SAVED;
            idx = editor->firstStripEntry + UNIT_MIDDLE_SLOT;
            if (idx >= UNIT_RING_SIZE)
                idx = editor->firstStripEntry + (UNIT_MIDDLE_SLOT - UNIT_RING_SIZE);
            editor->savedUnit = (u16)gEditorSelectionEntries[idx].item;
            editor->savedUnitListIndex = editor->unitListIndex;
            gMapEditor->savedUnitArmy = gMapEditor->unitArmy;
        }
    }
}

/*
 * Fills the selection strip entries with terrains (kind 0) or units (kind 1), all starting from
 * the middle and with their target positions; if the selected item is a property, its army is
 * applied to all the properties.
 */
void InitEditorSelectionStrip(s32 kind, s32 item)
{
    s32 ownerBits;
    s32 army;
    s32 ringSize;
    s32 visibleCount;
    s32 listIndex;
    s32 entryIndex;
    s32 i;
    struct EditorSelectionEntry *entry;

    if (kind == EDITOR_ITEM_TERRAIN)
    {
        switch (item)
        {
        case TERRAIN_CITY:
        case TERRAIN_HQ:
        case TERRAIN_AIRPORT:
        case TERRAIN_PORT:
        case TERRAIN_BASE:
            ownerBits = 0;
            army = 0;
            break;
        case TERRAIN_CITY | OWNED_BY(1):
        case TERRAIN_HQ | OWNED_BY(1):
        case TERRAIN_AIRPORT | OWNED_BY(1):
        case TERRAIN_PORT | OWNED_BY(1):
        case TERRAIN_BASE | OWNED_BY(1):
            ownerBits = OWNED_BY(1);
            army = 1;
            break;
        case TERRAIN_CITY | OWNED_BY(2):
        case TERRAIN_HQ | OWNED_BY(2):
        case TERRAIN_AIRPORT | OWNED_BY(2):
        case TERRAIN_PORT | OWNED_BY(2):
        case TERRAIN_BASE | OWNED_BY(2):
            ownerBits = OWNED_BY(2);
            army = 2;
            break;
        case TERRAIN_CITY | OWNED_BY(3):
        case TERRAIN_HQ | OWNED_BY(3):
        case TERRAIN_AIRPORT | OWNED_BY(3):
        case TERRAIN_PORT | OWNED_BY(3):
        case TERRAIN_BASE | OWNED_BY(3):
            ownerBits = OWNED_BY(3);
            army = 3;
            break;
        case TERRAIN_CITY | OWNED_BY(4):
        case TERRAIN_HQ | OWNED_BY(4):
        case TERRAIN_AIRPORT | OWNED_BY(4):
        case TERRAIN_PORT | OWNED_BY(4):
        case TERRAIN_BASE | OWNED_BY(4):
            ownerBits = OWNED_BY(4);
            army = 4;
            break;
        default:
            ownerBits = -1;
            break;
        }
    }

    for (i = 0; i < STRIP_ENTRY_COUNT; i++)
        gEditorSelectionEntries[i].flags &= ~ENTRY_VISIBLE;

    entryIndex = gMapEditor->firstStripEntry;
    if (kind == EDITOR_ITEM_TERRAIN)
        listIndex = gMapEditor->terrainListIndex;
    else
        listIndex = gMapEditor->unitListIndex;

    ringSize = UNIT_RING_SIZE;
    if (kind == EDITOR_ITEM_TERRAIN)
        ringSize = TERRAIN_RING_SIZE;
    visibleCount = UNIT_RING_SIZE - 1;
    if (kind == EDITOR_ITEM_TERRAIN)
        visibleCount = TERRAIN_RING_SIZE - 1;

    for (i = 0; i < visibleCount; i++)
    {
        entry = &gEditorSelectionEntries[entryIndex];
        entry->flags &= ~ENTRY_VISIBLE;
        entry->spriteSlot = i;
        entry->flags |= ENTRY_REDRAW;
        entry->y = STRIP_START_Y;
        if (gMapEditor->itemKind == EDITOR_ITEM_TERRAIN)
        {
            entry->x = gSelectionEntryXPositions[kind][TERRAIN_MIDDLE_SLOT] << 8;
            entry->targetX = gSelectionEntryXPositions[kind][i];
            entry->speedX = 0;
            entry->item = gEditorSelectableItems[listIndex].item;
        }
        else
        {
            entry->x = gSelectionEntryXPositions[kind][UNIT_MIDDLE_SLOT] << 8;
            entry->targetX = gSelectionEntryXPositions[kind][i];
            entry->speedX = 0;
            entry->item = gEditorSelectableItems[listIndex].item;
        }
        if (kind == EDITOR_ITEM_TERRAIN && ownerBits >= 0)
            entry->item = TERRAIN_TYPE(entry->item) | ownerBits;
        listIndex++;
        if (kind == EDITOR_ITEM_TERRAIN)
        {
            if (listIndex >= TERRAIN_LIST_SIZE)
                listIndex -= TERRAIN_LIST_SIZE;
        }
        else
        {
            if (listIndex >= UNIT_LIST_SIZE)
                listIndex -= UNIT_LIST_SIZE;
        }
        entryIndex++;
        if (entryIndex >= ringSize)
            entryIndex -= ringSize;
    }

    if (kind == EDITOR_ITEM_TERRAIN && ownerBits >= 0)
    {
        SetEditorPropertyArmy(item, army);
        StopEditorSelectionArrows();
    }
}

/*
 * Makes the given army (0 = neutral) the owner of the five properties offered in the editor, and
 * updates the selectable list and the strip entries, starting from the position of the property
 * terrain.
 */
void SetEditorPropertyArmy(s32 terrain, s32 army)
{
    s32 i;
    s32 j;
    s32 listIndex;
    s32 slot;
    s32 listPosition;

    gMapEditor->propertyArmy = army;
    for (i = FIRST_PROPERTY_INDEX; i < TERRAIN_LIST_SIZE; i++)
    {
        s32 propertyKind;
        s32 source;

        propertyKind = i - FIRST_PROPERTY_INDEX;
        source = propertyKind * PROPERTY_ROW_SIZE + army * 2;
        propertyKind++; /* needed to match */
        gEditorSelectableItems[i].item = gEditorPropertyItems[source];
        source++;
        gEditorSelectableItems[i].tile = gEditorPropertyItems[source];
        /* Replaced by the next turn of the loop, except after the last property. */
        gEditorSelectableItems[i + 1].item = army;
    }

    /* Slot of the first property when the given one is in the middle of the strip. */
    switch (TERRAIN_TYPE(terrain))
    {
    case TERRAIN_HQ:
        i = 4;
        break;
    case TERRAIN_CITY:
        i = 3;
        break;
    case TERRAIN_BASE:
        i = 2;
        break;
    case TERRAIN_AIRPORT:
        i = 1;
        break;
    case TERRAIN_PORT:
        i = 0;
        break;
    }

    listIndex = FIRST_PROPERTY_INDEX;
    for (j = 0; j < PROPERTY_KIND_COUNT; j++)
    {
        slot = gMapEditor->firstStripEntry + i;
        if (slot >= TERRAIN_RING_SIZE)
            slot -= TERRAIN_RING_SIZE;
        /* Never used, needed to match. */
        listPosition = gMapEditor->terrainListIndex + i;
        if (listPosition >= TERRAIN_LIST_SIZE)
            listPosition -= PROPERTY_KIND_COUNT;
        gEditorSelectionEntries[slot].item = gEditorSelectableItems[listIndex].item;
        i++;
        listIndex++;
    }
}

/* Stores the army of the units placed in the map editor. */
void SetEditorUnitArmy(s8 army)
{
    gMapEditor->unitArmy = army;
}

/*
 * Fills the list of selectable items with terrains (kind 0) or units (otherwise), using the given
 * army for the properties or for the units.
 */
void BuildEditorSelectableItems(s32 kind, s32 army)
{
    u16 *dst = (u16 *)gEditorSelectableItems;
    s32 item;
    s32 propertyKind;

    if (kind == EDITOR_ITEM_TERRAIN)
    {
        u16 *terrains = gEditorTerrainItems;
        while (*terrains != ITEM_LIST_END)
        {
            item = *terrains++;
            if (TERRAIN_OWNER(item))
            {
                u16 *property;

                switch (TERRAIN_TYPE(item))
                {
                case TERRAIN_HQ:
                    propertyKind = 0;
                    break;
                case TERRAIN_CITY:
                    propertyKind = 1;
                    break;
                case TERRAIN_BASE:
                    propertyKind = 2;
                    break;
                case TERRAIN_AIRPORT:
                    propertyKind = 3;
                    break;
                case TERRAIN_PORT:
                    propertyKind = 4;
                    break;
                }
                property = &gEditorPropertyItems[(army + propertyKind * (ARMY_COUNT + 1)) * 2];
                *dst++ = property[0];
                *dst++ = property[1];
                terrains++;
            }
            else
            {
                *dst++ = item;
                *dst++ = *terrains++;
            }
        }
    }
    else
    {
        u16 *units = gEditorUnitItems;
        army = (army - 1) << UNIT_ARMY_SHIFT;
        while ((item = *units++) != ITEM_LIST_END)
        {
            if (item != EDITOR_SPECIAL_UNIT)
                item |= army;
            *dst++ = item;
            *dst++ = item;
        }
    }
}

/*
 * Writes an item number into the middle entry of the editor's selection strip.
 */
void SetEditorSelectionCenterItem(s32 itemId)
{
    struct MapEditor *editor = gMapEditor;
    s32 firstEntry;
    s32 kind;
    s32 entryIndex;
    s32 listIndex;

    firstEntry = editor->firstStripEntry;
    kind = editor->itemKind;
    entryIndex = firstEntry + UNIT_MIDDLE_SLOT;
    if (kind == EDITOR_ITEM_TERRAIN)
        entryIndex = firstEntry + TERRAIN_MIDDLE_SLOT;
    /* The unit ring is shorter, but the terrain size is used for both. */
    if (entryIndex >= TERRAIN_RING_SIZE)
        entryIndex -= TERRAIN_RING_SIZE;
    /* Never used, needed to match. */
    if (kind == EDITOR_ITEM_TERRAIN)
        listIndex = editor->terrainListIndex + TERRAIN_MIDDLE_SLOT;
    else
        listIndex = editor->unitListIndex + UNIT_MIDDLE_SLOT;
    if (listIndex >= TERRAIN_RING_SIZE)
        listIndex -= TERRAIN_RING_SIZE;
    (entryIndex + gEditorSelectionEntries)->item = itemId;
}

/*
 * Sets the starting heights and animation state of the two small moving sprites, probably arrows,
 * shown around the selected item.
 */
void InitEditorSelectionArrows(void)
{
    gMapEditor->upArrowY = ARROW_Y(120);
    gMapEditor->downArrowY = ARROW_Y(151);
    gMapEditor->pageArrowState = ARROWS_MOVE_APART;
}

/*
 * Moves two small sprites, probably arrows, apart and back together vertically with a pause, and
 * draws them above left and below right of the selected item.
 */
void UpdateEditorSelectionArrows(void)
{
    s32 upperY;
    s32 lowerY;

    switch (gMapEditor->pageArrowState)
    {
    case ARROWS_MOVE_APART:
        upperY = gMapEditor->upArrowY;
        upperY += (ARROW_Y(115) - upperY) >> 3;
        if (upperY <= ARROW_Y(117))
        {
            upperY = ARROW_Y(117);
            gMapEditor->pageArrowState = ARROWS_MOVE_BACK;
        }
        gMapEditor->upArrowY = upperY;
        lowerY = gMapEditor->downArrowY;
        lowerY += (ARROW_Y(156) - lowerY) >> 3;
        if (lowerY >= ARROW_Y(154))
            lowerY = ARROW_Y(154);
        gMapEditor->downArrowY = lowerY;
        break;
    case ARROWS_MOVE_BACK:
        upperY = gMapEditor->upArrowY;
        upperY += (ARROW_Y(122) - upperY) >> 3;
        if (upperY >= ARROW_Y(120))
        {
            upperY = ARROW_Y(120);
            gMapEditor->pageArrowState = ARROWS_PAUSE;
            gMapEditor->arrowPauseTimer = ARROW_PAUSE_FRAMES;
        }
        gMapEditor->upArrowY = upperY;
        lowerY = gMapEditor->downArrowY;
        lowerY += (ARROW_Y(149) - lowerY) >> 3;
        if (lowerY <= ARROW_Y(151))
            lowerY = ARROW_Y(151);
        gMapEditor->downArrowY = lowerY;
        break;
    case ARROWS_PAUSE:
        if (gMapEditor->arrowPauseTimer-- <= 0)
            gMapEditor->pageArrowState = ARROWS_MOVE_APART;
        break;
    }
    upperY = gMapEditor->upArrowY >> 4;
    lowerY = gMapEditor->downArrowY >> 4;
    DrawSprite(100, upperY | SPRITE_SEMI_TRANSPARENT, (s32)gEditorSelectionUpperArrowSprite, 0);
    DrawSprite(134, lowerY | SPRITE_SEMI_TRANSPARENT, (s32)gEditorSelectionLowerArrowSprite, 0);
}

/*
 * Starts the task that animates the two sprites, probably arrows, around the selected item, and
 * keeps its task number in the editor state.
 */
void StartEditorSelectionArrows(void)
{
    gMapEditor->arrowsTaskNumber = CreateTaskGetIndex(&gEditorSelectionArrowsTask, 0);
}

/*
 * Ends the task that animates the two sprites, probably arrows, around the selected item, if it is
 * running.
 */
void StopEditorSelectionArrows(void)
{
    if (gMapEditor->arrowsTaskNumber != -1)
    {
        EndTask(gMapEditor->arrowsTaskNumber);
        gMapEditor->arrowsTaskNumber = -1;
    }
}
