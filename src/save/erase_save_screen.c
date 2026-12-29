/*
 * Special screen opened by holding L, Right and Select at power-on, probably to erase all save
 * data: its task script prepares the display and its event script asks the question.
 */

#include "system.h"
#include "text.h"
#include "menu.h"
#include "save.h"

#define TILEMAP_BUFFER_SIZE 0x800

#define BG0_TILEMAP_VRAM 0x06007000
#define BG1_TILEMAP_VRAM 0x0600F000
#define BG2_TILEMAP_VRAM 0x06007800
#define BG3_TILEMAP_VRAM 0x0600F800

extern u8 gEraseSaveTaskScript[];
extern u8 gEraseSaveEventScript[];

#define MAP_ICON_PALETTE_OFFSET 0x140 /* palette RAM offset where the map icon palette is loaded */
#define PALETTE_SIZE            0x20  /* one palette: 16 colours, 2 bytes each */

/*
 * Starts the erase-save screen: initializes the game systems, resets the string cache and creates
 * the task that sets up the screen.
 */
void StartEraseSaveScreen(void)
{
    InitGameSystems();
    ResetStringCache(0);
    CreateTask(gEraseSaveTaskScript, 0);
}

/*
 * Sets up the backgrounds, yes/no characters, window graphics, palette and callbacks of the
 * erase-save screen.
 */
void InitEraseSaveScreen(void)
{
    SetupBackgrounds(&gDefaultBackgroundSetup);
    gDispCnt.forcedBlank = 0;
    SetVBlankIrqFlag();
    CommitDisplayRegisters();
    CopyMemory(&gBg0TilemapBuffer, BG0_TILEMAP_VRAM, TILEMAP_BUFFER_SIZE);
    CopyMemory(&gBg1TilemapBuffer, BG1_TILEMAP_VRAM, TILEMAP_BUFFER_SIZE);
    CopyMemory(&gBg2TilemapBuffer, BG2_TILEMAP_VRAM, TILEMAP_BUFFER_SIZE);
    CopyMemory(&gBg3TilemapBuffer, BG3_TILEMAP_VRAM, TILEMAP_BUFFER_SIZE);
    LoadYesNoCharacters_Text(0);
    SetMenuWindowLayers();
    LoadWindowGraphics(0);
    LoadPalette(&gMapIconPalette, 0x140, 0x20);
    ClearFrameCallbacks();
    AddFrameCallback((s32)AnimateArrowTiles);
    SetMainCallback((s32)UpdateMenuFrame);
    SetVBlankCallback((s32)UpdateMenuVBlank);
}

/* Starts the event script of the erase-save screen, probably the question whether to erase the data. */
void ShowEraseSaveQuestion(void)
{
    StartEvent((s32)gEraseSaveEventScript);
}
