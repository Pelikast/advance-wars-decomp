/*
 * Help screens of the map editor: loading the button icons, drawing the two help pages,
 * running the help task and animating the page arrows.
 */

#include "system.h"
#include "text.h"
#include "battle.h"
#include "menu.h"
#include "editor.h"
#include "sound.h"

#define EDITOR_MODE_HELP 8

enum
{
    HELP_STATE_START = 0,
    HELP_STATE_MAP_CONDITIONS = 1,
    HELP_STATE_CONTROLS_START = 10,
    HELP_STATE_CONTROLS = 11,
    HELP_STATE_CLOSE = 0x5A
};

/* Graphics, text and task scripts used only by the map editor help. */
extern u8 gAButtonIconSprite[];
extern u8 gAButtonIconTiles[];
extern u8 gBButtonIconSprite[];
extern u8 gBButtonIconTiles[];
extern u8 gEditorHelpCharacters[];
extern s32 gEditorHelpTaskScript[];
extern s32 gHelpDownArrowTaskScript[];
extern u8 gHelpLabelTiles[];
extern u8 gHelpOpenTerrainMenuText[];
extern u8 gHelpOpenUnitMenuText[];
extern u8 gHelpOverheadMapText[];
extern u8 gHelpPageArrowSprite[];
extern u8 gHelpPageArrowTiles[];
extern u8 gHelpPlaceItemText[];
extern u8 gHelpSelectItemText[];
extern s32 gHelpUpArrowTaskScript[];
extern u8 gHowToPlayHeadingText[];
extern u8 gHowToPlayLine1Text[];
extern u8 gHowToPlayLine2Text[];
extern u8 gLButtonIconSprite[];
extern u8 gLButtonIconTiles[];
extern u8 gMapConditionsHeadingText[];
extern u8 gMapConditionsLine1Text[];
extern u8 gMapConditionsLine2Text[];
extern u8 gOverheadMapButtonIconSprite[];
extern u8 gOverheadMapButtonIconTiles[];
extern u8 gRButtonIconSprite[];
extern u8 gRButtonIconTiles[];

#define EDITOR_TILE_COLUMNS       (SCREEN_WIDTH / 8)
#define EDITOR_TILE_ROWS          (SCREEN_HEIGHT / 8)
#define EDITOR_TILE_BYTES         0x20
#define EDITOR_EMPTY_TILE         0x174
#define EDITOR_EMPTY_BG2_TILE     0x33F
#define EDITOR_SPRITE_ATTR        0xD000
#define EDITOR_HELP_WINDOW_WIDTH  26
#define EDITOR_HELP_WINDOW_HEIGHT 15
#define EDITOR_HELP_LABEL_X       0x15
#define EDITOR_HELP_LABEL_Y       0x10

#define A_BUTTON_ICON_VRAM     0x060145A0
#define B_BUTTON_ICON_VRAM     0x06014620
#define L_BUTTON_ICON_VRAM     0x060146A0
#define R_BUTTON_ICON_VRAM     0x06014720
#define OVERHEAD_MAP_ICON_VRAM 0x060147A0
#define PAGE_ARROW_VRAM        0x060148A0
#define HELP_LABEL_VRAM        0x060155A0

#define HELP_UP_ARROW_REST            0x100
#define HELP_UP_ARROW_TARGET          0xB0
#define HELP_UP_ARROW_LIMIT           0xD0
#define HELP_UP_ARROW_BOUNCE_TARGET   0x120
#define HELP_DOWN_ARROW_REST          0x800
#define HELP_DOWN_ARROW_TARGET        0x850
#define HELP_DOWN_ARROW_LIMIT         0x830
#define HELP_DOWN_ARROW_BOUNCE_TARGET 0x7E0
#define HELP_ARROW_PAUSE_FRAMES       30

#define HELP_ARROW_STATE_OUT   0
#define HELP_ARROW_STATE_BACK  10
#define HELP_ARROW_STATE_PAUSE 20

/*
 * Queues the copy to sprite video memory of the button icons and the page arrow used by the map
 * editor help.
 */
void LoadEditorButtonIconTiles(void)
{
    QueueCopy(gAButtonIconTiles, A_BUTTON_ICON_VRAM, EDITOR_TILE_BYTES * 4);
    QueueCopy(gBButtonIconTiles, B_BUTTON_ICON_VRAM, EDITOR_TILE_BYTES * 4);
    QueueCopy(gLButtonIconTiles, L_BUTTON_ICON_VRAM, EDITOR_TILE_BYTES * 4);
    QueueCopy(gRButtonIconTiles, R_BUTTON_ICON_VRAM, EDITOR_TILE_BYTES * 4);
    QueueCopy(gOverheadMapButtonIconTiles, OVERHEAD_MAP_ICON_VRAM, EDITOR_TILE_BYTES * 8);
    QueueCopy(gHelpPageArrowTiles, PAGE_ARROW_VRAM, EDITOR_TILE_BYTES * 2);
}

/*
 * Writes the first help page of the map editor: conditions for a valid map and the modes where
 * designed maps can be played.
 */
void DrawMapConditionsHelpPage(void)
{
    FillTilemapRect(gBg0TilemapBuffer, 0, 0, EDITOR_TILE_COLUMNS, EDITOR_TILE_ROWS, EDITOR_EMPTY_TILE);
    DrawTextImmediately(3, 3, gBg0TilemapBuffer, gMapConditionsHeadingText, 0x8000, 0);
    DrawTextImmediately(4, 5, gBg0TilemapBuffer, gMapConditionsLine1Text, 0x8000, 0);
    DrawTextImmediately(4, 7, gBg0TilemapBuffer, gMapConditionsLine2Text, 0x8000, 0);
    DrawTextImmediately(3, 9, gBg0TilemapBuffer, gHowToPlayHeadingText, 0x8000, 0);
    DrawTextImmediately(4, 0xB, gBg0TilemapBuffer, gHowToPlayLine1Text, 0x8000, 0);
    DrawTextImmediately(4, 0xD, gBg0TilemapBuffer, gHowToPlayLine2Text, 0x8000, 0);
    RequestBg0TilemapUpdate();
}

/*
 * Writes the second help page of the map editor, which explains what each button does, and loads
 * the button icons.
 */
void DrawEditorControlsHelpPage(void)
{
    DrawTextImmediately(8, 4, gBg0TilemapBuffer, gHelpPlaceItemText, 0x8000, 0);
    DrawTextImmediately(8, 6, gBg0TilemapBuffer, gHelpSelectItemText, 0x8000, 0);
    DrawTextImmediately(8, 8, gBg0TilemapBuffer, gHelpOpenUnitMenuText, 0x8000, 0);
    DrawTextImmediately(8, 0xA, gBg0TilemapBuffer, gHelpOpenTerrainMenuText, 0x8000, 0);
    DrawTextImmediately(8, 0xC, gBg0TilemapBuffer, gHelpOverheadMapText, 0x8000, 0);
    RequestBg0TilemapUpdate();
    LoadEditorButtonIconTiles();
}

/*
 * Runs the two-page help screen of the map editor: Down and Up change page; A, B or Select closes
 * it, and the script flag is set unless B was pressed.
 */
void UpdateEditorHelp(void)
{
    u16 state;

    if (gMapEditor->isModeStarting != 0)
    {
        gMapEditor->isModeStarting = 0;
        gMapEditor->modeState = 0;
        gBg0ScrollY = 0;
        gBg0ScrollX = 0;
        DrawWindow(2, 2, EDITOR_HELP_WINDOW_WIDTH, EDITOR_HELP_WINDOW_HEIGHT);
        ResetStringCache(0);
        AppendCharacters(gEditorHelpCharacters);
    }
    if (gKeyState->pressed & (KEY_A | KEY_B | KEY_SELECT))
    {
        gMapEditor->modeState = HELP_STATE_CLOSE;
    }
    state = gMapEditor->modeState;
    switch (state)
    {
    case HELP_STATE_START:
        ResetStringCache(0);
        gMapEditor->modeState++;
        DrawMapConditionsHelpPage();
        StartHelpPageArrow(1);
        /* fall through */
    case HELP_STATE_MAP_CONDITIONS:
        if (gKeyState->pressed & KEY_DOWN)
        {
            gMapEditor->modeState = HELP_STATE_CONTROLS_START;
            FillTilemapRect(gBg0TilemapBuffer, 0, 0, EDITOR_TILE_COLUMNS, EDITOR_TILE_ROWS,
                            EDITOR_EMPTY_TILE);
            RequestBg0TilemapUpdate();
            EndHelpPageArrow();
            PlaySoundEffect(SOUND_CURSOR);
        }
        break;
    case HELP_STATE_CONTROLS_START:
        ResetStringCache(0);
        gMapEditor->modeState++;
        DrawEditorControlsHelpPage();
        StartHelpPageArrow(0);
        /* fall through */
    case HELP_STATE_CONTROLS:
        if (gKeyState->pressed & KEY_UP)
        {
            gMapEditor->modeState = HELP_STATE_START;
            FillTilemapRect(gBg0TilemapBuffer, 0, 0, EDITOR_TILE_COLUMNS, EDITOR_TILE_ROWS,
                            EDITOR_EMPTY_TILE);
            RequestBg0TilemapUpdate();
            EndHelpPageArrow();
            PlaySoundEffect(SOUND_CURSOR);
        }
        DrawSprite(0x20, 0x420, gAButtonIconSprite, EDITOR_SPRITE_ATTR);
        DrawSprite(0x20, 0x430, gBButtonIconSprite, EDITOR_SPRITE_ATTR);
        DrawSprite(0x20, 0x440, gLButtonIconSprite, EDITOR_SPRITE_ATTR);
        DrawSprite(0x20, 0x450, gRButtonIconSprite, EDITOR_SPRITE_ATTR);
        DrawSprite(0x20, 0x460, gOverheadMapButtonIconSprite, EDITOR_SPRITE_ATTR);
        break;
    }
    if (gMapEditor->modeState == HELP_STATE_CLOSE)
    {
        if (!(gKeyState->pressed & KEY_B))
        {
            gScriptCancelRequested = 1;
        }
        EndHelpPageArrow();
        FillTilemapRect(gBg0TilemapBuffer, 0, 0, EDITOR_TILE_COLUMNS, EDITOR_TILE_ROWS, EDITOR_EMPTY_TILE);
        FillTilemapRect(gBg2TilemapBuffer, 0, 0, EDITOR_TILE_COLUMNS, EDITOR_TILE_ROWS,
                        EDITOR_EMPTY_BG2_TILE);
        RequestBg0TilemapUpdate();
        RequestBg2TilemapUpdate();
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    DrawSprite(gMapEditor->submenuLabelX, (s16)(0x400 | (u16)gMapEditor->submenuLabelY),
               &gEditorSubmenuLabelSprite, EDITOR_SPRITE_ATTR);
}

/*
 * Menu handler of the map editor that loads the help label, closes the current menu and starts the
 * help screen task.
 */
void OpenEditorHelp(void)
{
    struct MapEditor *editor;

    SetEditorMode(EDITOR_MODE_HELP);
    QueueCopy(gHelpLabelTiles, HELP_LABEL_VRAM, EDITOR_TILE_BYTES * 4);
    editor = gMapEditor;
    editor->submenuLabelX = EDITOR_HELP_LABEL_X;
    editor->submenuLabelY = EDITOR_HELP_LABEL_Y;
    PushCurrentMenu();
    CloseMenu();
    CreateTask(gEditorHelpTaskScript, 0);
    SetEditorMode(EDITOR_MODE_HELP);
}

/*
 * Resets the animation state and the starting heights of the up and down page arrows of the editor
 * help.
 */
void InitHelpPageArrows(void)
{
    struct MapEditor *editor = gMapEditor;

    editor->upArrowY = HELP_UP_ARROW_REST;
    editor->downArrowY = HELP_DOWN_ARROW_REST;
    editor->pageArrowState = HELP_ARROW_STATE_OUT;
}

/* Animates and draws the bouncing up arrow at the top of the second editor help page. */
void UpdateHelpUpArrow(void)
{
    s32 y;

    switch (gMapEditor->pageArrowState)
    {
    case HELP_ARROW_STATE_OUT:
        y = gMapEditor->upArrowY;
        y += (HELP_UP_ARROW_TARGET - y) >> 3;
        if (y <= HELP_UP_ARROW_LIMIT)
        {
            y = HELP_UP_ARROW_LIMIT;
            gMapEditor->pageArrowState = HELP_ARROW_STATE_BACK;
        }
        gMapEditor->upArrowY = y;
        break;
    case HELP_ARROW_STATE_BACK:
        y = gMapEditor->upArrowY;
        y += (HELP_UP_ARROW_BOUNCE_TARGET - y) >> 3;
        if (y >= HELP_UP_ARROW_REST)
        {
            y = HELP_UP_ARROW_REST;
            gMapEditor->pageArrowState = HELP_ARROW_STATE_PAUSE;
            gMapEditor->arrowPauseTimer = HELP_ARROW_PAUSE_FRAMES;
        }
        gMapEditor->upArrowY = y;
        break;
    case HELP_ARROW_STATE_PAUSE:
        if (gMapEditor->arrowPauseTimer-- <= 0)
        {
            gMapEditor->pageArrowState = HELP_ARROW_STATE_OUT;
        }
        break;
    }
    y = gMapEditor->upArrowY >> 4;
    DrawSprite(0x2078, y | 0x400, gHelpPageArrowSprite, EDITOR_SPRITE_ATTR);
}

/* Animates and draws the bouncing down arrow at the bottom of the first editor help page. */
void UpdateHelpDownArrow(void)
{
    s32 scale;

    switch (gMapEditor->pageArrowState)
    {
    case HELP_ARROW_STATE_OUT:
        scale = gMapEditor->downArrowY;
        scale += (HELP_DOWN_ARROW_TARGET - scale) >> 3;
        if (scale >= HELP_DOWN_ARROW_LIMIT)
        {
            scale = HELP_DOWN_ARROW_LIMIT;
            gMapEditor->pageArrowState = HELP_ARROW_STATE_BACK;
        }
        gMapEditor->downArrowY = scale;
        break;
    case HELP_ARROW_STATE_BACK:
        scale = gMapEditor->downArrowY;
        scale += (HELP_DOWN_ARROW_BOUNCE_TARGET - scale) >> 3;
        if (scale <= HELP_DOWN_ARROW_REST)
        {
            scale = HELP_DOWN_ARROW_REST;
            gMapEditor->pageArrowState = HELP_ARROW_STATE_PAUSE;
            gMapEditor->arrowPauseTimer = HELP_ARROW_PAUSE_FRAMES;
        }
        gMapEditor->downArrowY = scale;
        break;
    case HELP_ARROW_STATE_PAUSE:
        if (gMapEditor->arrowPauseTimer-- <= 0)
            gMapEditor->pageArrowState = HELP_ARROW_STATE_OUT;
        break;
    }
    scale = gMapEditor->downArrowY >> 4;
    DrawSprite(0x78, scale | 0x400, gHelpPageArrowSprite, EDITOR_SPRITE_ATTR);
}

/*
 * Starts the task that animates the help page arrow (down arrow if isDownArrow is not 0, up arrow
 * otherwise) and remembers its task number.
 */
void StartHelpPageArrow(s32 isDownArrow)
{
    s32 *script;

    script = gHelpUpArrowTaskScript;
    if (isDownArrow != 0)
    {
        script = gHelpDownArrowTaskScript;
    }
    gMapEditor->arrowsTaskNumber = CreateTaskGetIndex(script, 0);
}

/* Ends the help page arrow task if one is running and marks it as absent. */
void EndHelpPageArrow(void)
{
    if (gMapEditor->arrowsTaskNumber != -1)
    {
        EndTask(gMapEditor->arrowsTaskNumber);
        gMapEditor->arrowsTaskNumber = -1;
    }
}
