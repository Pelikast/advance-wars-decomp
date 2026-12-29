#ifndef MENU_H
#define MENU_H

/* Menus. */

#include "constants.h"

struct ListCursor;
struct MenuItem;
struct Task;
struct Unit;

/* Every key field is a mask with the bits of the key register: 1 = A, 2 = B, 4 = Select, 8 = Start, 0x10 = Right, 0x20 = Left, 0x40 = Up, 0x80 = Down, 0x100 = R, 0x200 = L; here a set bit means that the key is down */
struct KeyState
{
    /* 0x00 */ u16 held; /* keys down; the first four fields are copies of the unfiltered ones, from which forbidden keys are removed and which events can override */
    /* 0x02 */ u16 repeated; /* newly pressed keys, given again at each auto-repeat */
    /* 0x04 */ u16 pressed; /* newly pressed keys only */
    /* 0x06 */ u16 previousHeld; /* keys down at the previous update */
    /* 0x08 */ u16 unfilteredHeld; /* keys down, not changed by the events; opposite directions pressed together are already removed */
    /* 0x0a */ u16 unfilteredRepeated; /* same as repeated, not changed by the events */
    /* 0x0c */ u16 unfilteredPressed; /* same as pressed, not changed by the events; read by the dialogues */
    /* 0x0e */ u16 unfilteredPreviousHeld; /* same as previousHeld, not changed by the events */
    /* 0x10 */ u16 repeatTimer; /* updates left before the next auto-repeat: 10 for the first one, then 4 */
    /* 0x12 */ u8 filler12[2];
};

/*
 * List of the maps that can be chosen on the map selection screen (0x38 bytes): property counts of the
 * selected map, up to 50 map numbers, current position and last index.
 */
struct MapList
{
    /* 0x00 */ u8 propertyCounts[4]; /* properties of the selected map: terrain types 6, 14, 10 and 11, in this order */
    /* 0x04 */ u8 mapNumbers[0x32]; /* maps of the list, same numbers as mapNumber of struct GameState */
    /* 0x36 */ s8 currentIndex; /* position in mapNumbers of the selected map */
    /* 0x37 */ u8 lastIndex; /* index of the last map of the list, number of maps - 1 */
};

/*
 * One picture of the sprite picture table (8 bytes): where its tiles start in the sprite tiles, its size in
 * tiles and its palette; the first entries are the army pictures, and some functions index the table byte
 * by byte, hence the union.
 */
struct SpritePicture
{
    /* 0x00 */ u16 firstTile; /* tile number in gSpriteTiles, 0x20 bytes per tile */
    /* 0x02 */ u8 width; /* tiles */
    /* 0x03 */ u8 height; /* tiles */
    /* 0x04 */ u8 palette; /* palette number in gSpritePalettes, 0x20 bytes per palette */
    /* 0x05 */ u8 filler05[3];
};

/* Two views of the same 8 bytes */
union SpriteGraphicsData
{
    struct SpritePicture picture; /* normal view */
    u8 bytes[8]; /* for the functions that index the table as an array of bytes; bytes[4] = palette */
};

struct SpriteGraphicsInfo
{
    /* 0x00 */ union SpriteGraphicsData data;
};

/*
 * Working data of the name entry screen: key cursor, cursor colours, typed name, destination, limits of the
 * name and keyboard page.
 */
struct NameEntry
{
    /* 0x00 */ u8 unk00[0x1E]; /* probably unused: the indexed accesses found here seem to be those of typedName */
    /* 0x1e */ s16 cursorColumn; /* key cursor, the keyboard has 15 columns */
    /* 0x20 */ s16 cursorRow; /* key cursor */
    /* 0x22 */ s16 cursorColorTimer; /* color cycle of the key cursor, back to 0 after 120 */
    /* 0x24 */ u16 cursorColorDelay; /* frames before cursorColorTimer advances again */
    /* 0x26 */ s16 caretColorTimer; /* color cycle of the text caret, back to 0 after 120; signed like cursorColorTimer, u16 only when it is increased */
    /* 0x28 */ u16 caretColorDelay; /* frames before caretColorTimer advances again */
    /* 0x2a */ u16 portraitSlide; /* pixels, 0xA0 at the start, or 0xF0 without introduction */
    /* 0x2c */ u8 typedName[0x15]; /* text being typed, ends with 0 */
    /* 0x41 */ u8 initialName[0x15]; /* copy of the name present when the screen opens, ends with 0 */
    /* 0x56 */ u8 filler56[2];
    /* 0x58 */ u8 *destination; /* where the name is read at the start and written at the end */
    /* 0x5c */ bool8 canCancel; /* cancel key available, no introduction or closing dialogue */
    /* 0x5d */ u8 typedLength; /* bytes */
    /* 0x5e */ u8 maxCharacters; /* maximum length in full-width characters */
    /* 0x5f */ u8 maxLength; /* maximum length in bytes, maxCharacters * 2 */
    /* 0x60 */ u8 maxWidth; /* maximum width in pixels, maxCharacters * 8 */
    /* 0x61 */ u8 textColumn; /* column of the name field, in tiles */
    /* 0x62 */ bool8 areCursorsVisible;
    /* 0x63 */ u8 openDialogue; /* dialogue shown, 0 = none */
    /* 0x64 */ u8 unused64; /* 0 at the start, never read */
    /* 0x65 */ u8 caretX; /* pixels from the start of the name field */
    /* 0x66 */ u8 filler66[2];
    /* 0x68 */ u8 keyboardPage; /* bit 0 = page, bit 7 = page being redrawn */
    /* 0x69 */ u8 redrawStep; /* 0 to 4 = keyboard row to redraw, 5 = load the key graphics */
};

/*
 * Work memory of the status screen (property counts, unit list, tab cursor) and of the CO screen (page,
 * player and CO shown, slide of the picture).
 */
struct ScreenWork
{
    /* 0x00 */ u8 filler00[0x24];
    /* 0x24 */ u32 totalPropertyCount; /* status screen: properties of the map */
    /* 0x28 */ u32 propertyCounts[5]; /* status screen: properties of each army */
    /* 0x3c */ u32 propertyPercentages[5]; /* status screen: share of the properties of each army, in percent */
    /* 0x50 */ u8 isStatusTabChanging; /* 1 while the status screen draws the page of a new tab */
    /* 0x51 */ u8 filler51[2];
    /* 0x53 */ u8 unitListPosition; /* scroll position of the unit list, moves together with firstVisibleUnitRow */
    /* 0x54 */ u8 firstVisibleUnitRow; /* first row shown in the unit list */
    /* 0x55 */ u8 unitTypeCount; /* unit types in the unit list, 4 rows visible at once */
    /* 0x56 */ u8 coPage; /* CO screen: 0 = first description, 1 = CO Power, 2 = third description */
    /* 0x57 */ u8 statusTab; /* tab of the status screen: 0 = general, 1 = units */
    /* 0x58 */ u8 filler58[1];
    /* 0x59 */ u8 cursorGlowTimer; /* status tab cursor: 0 to 0x37, the color goes up then down the ramp */
    /* 0x5a */ u8 cursorGlowDelay; /* frames before the glow of the cursor goes on, never negative; read as u8 when it counts down, set to 0 through s8 */
    /* 0x5b */ u8 playerChangeDirection; /* CO screen: 1 = previous player, 2 = next player, 0 = no change */
    /* 0x5c */ u8 leftButtonOffset; /* pixels, set to 8 when going to the previous player, then back to 0 */
    /* 0x5d */ u8 rightButtonOffset; /* pixels, set to 8 when going to the next player, then back to 0 */
    /* 0x5e */ u8 ignoresButtons; /* CO screen: not 0 = wait until the buttons that changed the player are released */
    /* 0x5f */ u8 shownPlayer; /* player number, the active player at the start */
    /* 0x60 */ u8 coPictureOffset; /* slide of the CO picture in pixels: 0x40 more per frame going out, halved each frame coming in */
    /* 0x61 */ u8 coChangePending; /* not 0 while the picture of the previous CO slides out */
    /* 0x62 */ u8 shownCo; /* CO number */
};

/*
 * Working data of the shop screen (0x858 bytes): selection and scroll of the item list, coins shown,
 * tilemap of the list, shopkeeper portrait, current step, items left and greetings.
 */
struct ShopScreen
{
    /* 0x00 */ u8 filler00[0x1E];
    /* 0x1e */ u16 selectedEntry; /* place in the list of items for sale, 0 = first */
    /* 0x20 */ u16 firstVisibleEntry; /* first entry of the list shown on screen */
    /* 0x22 */ u8 filler22[6];
    /* 0x28 */ s32 shownCoins; /* coins shown, counted down after a purchase */
    /* 0x2c */ s32 coinsAfterPurchase; /* value that shownCoins has to reach */
    /* 0x30 */ u8 scrollState; /* scroll of the list under way, 0 = none */
    /* 0x31 */ u8 filler31[1];
    /* 0x32 */ u16 listTilemap[0x400]; /* drawn item list, 32 tiles per row; its visible part is copied to background 0 */
    /* 0x832 */ s16 portraitX; /* pixels, signed because it starts at -0x38 (off screen on the left); often read as u16 */
    /* 0x834 */ u8 step; /* current step of the shop, 0 at the start */
    /* 0x835 */ u8 coinCountNeedsRedraw; /* 1 = draw the coin count again, back to 0 once drawn */
    /* 0x836 */ u8 itemCount; /* items left for sale */
    /* 0x837 */ u8 initialItemCount; /* items for sale when entering the shop */
    /* 0x838 */ u8 unk838; /* 0 at the start, 1 more when the item list begins to open */
    /* 0x839 */ u8 greetingNumber; /* index in the table of greetings; 1 more when the greeting ends */
    /* 0x83a */ u8 unk83A;
    /* 0x83b */ u8 unk83B;
    /* 0x83c */ u8 earlyExit; /* not 0 = the player left during the greeting */
    /* 0x83d */ u8 availableGreetings[20]; /* random greetings whose condition is met, numbered from 0 (greetingNumber - 3) */
    /* 0x851 */ u8 filler851[3];
    /* 0x854 */ s32 unk854;
};

/*
 * Working data of the main menu: animation under way, selected entry, and the entry and position of each of
 * the 4 or 6 slots shown on screen.
 */
struct MainMenu
{
    /* 0x00 */ s32 unk00; /* the accesses seen here may only be address calculations for the arrays below */
    /* 0x04 */ u8 filler04[0x22];
    /* 0x26 */ u16 slotSpacing; /* pixels between two slots, 0xD8 / slotCount */
    /* 0x28 */ s16 scrollDistanceLeft; /* pixels left to scroll, slotSpacing at the start of a scroll */
    /* 0x2a */ u8 isCancelled; /* 0 = no, 1 more when B is pressed in the top menu */
    /* 0x2b */ s8 transitionFlag; /* cleared at the start of a transition between an entry and the title */
    /* 0x2c */ u8 animationState; /* 0 = none, 1 and 2 = scroll after Up and Down, 3 to 6 = opening a submenu, 7 to 10 = back to the parent menu */
    /* 0x2d */ u8 slotCount; /* 4 or 6 */
    /* 0x2e */ u8 entryCount; /* visible entries of the current menu */
    /* 0x2f */ u8 selectedSlot;
    /* 0x30 */ u8 slotEntries[6]; /* entry shown in each slot: low 7 bits = entry number, 0x80 = has a saved game */
    /* 0x36 */ u8 filler36[2];
    /* 0x38 */ s32 slotX[6]; /* pixels, 0x100 = off screen on the right */
    /* 0x50 */ s32 slotY[6]; /* pixels, only the low 8 bits are used to draw */
    /* 0x68 */ s32 slotTargetY[6]; /* pixels, position each slot moves to */
    /* 0x80 */ u8 completionMarks[0x18]; /* by entry number, 0xD = label drawn with palette 13; real length not known, at least 0x18 entries */
};

/*
 * State of the unit information window (0xC bytes): place of the panel and of the help window, unit shown
 * and selected item.
 */
struct UnitInfoWindow
{
    /* 0x00 */ u8 panelX; /* pixels, 0 or 0x80 */
    /* 0x01 */ u8 filler01[1];
    /* 0x02 */ u8 helpX; /* help text window, in tiles */
    /* 0x03 */ u8 helpY; /* help text window, in tiles */
    /* 0x04 */ struct Unit *unit; /* unit shown */
    /* 0x08 */ u8 player; /* player number of the unit, 1 to 4 */
    /* 0x09 */ s8 selectedItem; /* 0 to 0xF, items without help text are skipped */
    /* 0x0a */ s8 shownItem; /* item whose help text is shown, -1 = none yet */
};

/*
 * Placement of the two panels shown over the map (0x14 bytes): side and x position of the CO panel and of
 * the map info panel, and the cell that the info panel describes.
 */
struct MapPanelPlacement
{
    /* 0x00 */ u8 coPanelSide; /* 0 = left, 1 = right */
    /* 0x01 */ u8 filler01[3];
    /* 0x04 */ s32 coPanelX; /* pixels; 3 at rest on the left, 0xA0 at rest on the right */
    /* 0x08 */ u8 infoPanelSide; /* 0 = left, 1 = right */
    /* 0x09 */ u8 filler09[3];
    /* 0x0c */ s32 infoPanelX; /* pixels; 3 at rest on the left, 0x94 at rest on the right */
    /* 0x10 */ u8 infoCellX; /* map cell described by the info panel */
    /* 0x11 */ u8 infoCellY; /* map cell */
};

/*
 * One entry of the main menu (0xC bytes, 25 entries): label graphics, palettes, place of the selection
 * markers and title of the screen it opens.
 */
struct MainMenuEntry
{
    /* 0x00 */ u8 markerInset; /* pixels, moves both selection markers inwards to fit the width of the label */
    /* 0x01 */ u8 filler01[3];
    /* 0x04 */ void *labelGraphics; /* compressed tiles of the label */
    /* 0x08 */ u8 palette; /* palette number in gMenuEntryPalettes, 0x20 bytes each */
    /* 0x09 */ u8 markerGlowPalette; /* row of gMenuCursorGlowColors used by the selection markers, 0x20 bytes each */
    /* 0x0a */ u8 screenTitle; /* index in gScreenTitleGraphics */
};

/*
 * Task of the unit list screen, seen as a whole: the header of struct Task, then in its work area the sort
 * column, cursor, scroll and number of units.
 */
struct UnitListTask
{
    /* 0x00 */ u8 filler00[0x1E]; /* the first 0x1C bytes are the common header of struct Task, the work area follows */
    /* 0x1e */ u8 sortColumn; /* 0 = type, 1 = HP, 2 = fuel, 3 = ammo */
    /* 0x1f */ u8 cursorIndex; /* place of the selected unit in the list, 0 = first */
    /* 0x20 */ u8 scrollIndex; /* place in the list of the unit on the first visible row; 6 rows are visible */
    /* 0x21 */ u8 unitCount; /* units in the list */
    /* 0x22 */ u8 arrowTimer; /* sway of the arrows around the sort column, 0 to 0x1D then back to 0 */
    /* 0x23 */ u8 filler23[5];
    /* 0x28 */ s16 chosenUnit; /* unit number, 0 = none chosen */
};

/*
 * Working data of the Field Training screen: selected entry, scroll and redraw of the map list, state of
 * the screen and small tilemap of the map names.
 */
struct FieldTrainingMenu
{
    /* 0x00 */ u8 filler00[0x1E];
    /* 0x1e */ u16 selectedEntry; /* entry of the map list under the cursor, 0 = first; often read as s16 */
    /* 0x20 */ s16 firstVisibleEntry; /* entry shown on the first of the 4 rows */
    /* 0x22 */ u16 arrowAnimation; /* frame counter of the scroll arrows, 0 to 30 */
    /* 0x24 */ u16 unk24; /* 0 when the screen is set up */
    /* 0x26 */ u8 state; /* 0 = list, 1 = briefing, 2 and 3 = return to the list */
    /* 0x27 */ u8 filler27[1];
    /* 0x28 */ u8 redrawRequest; /* 0 = none, 1 = redraw the list, 2 = scroll up, 3 = scroll down */
    /* 0x29 */ u8 entryCount; /* maps shown in the list */
    /* 0x2a */ u16 describedEntry; /* entry whose description is shown */
    /* 0x2c */ u16 textTilemap[0x1C0]; /* map names before their copy to background 0, 32 tiles per row; 14 rows are cleared, the real size may be larger */
};

/*
 * One item sold in the shop (0x18 bytes): name, price, and the functions that give its status and unlock
 * it.
 */
struct ShopItem
{
    /* 0x00 */ u8 *name; /* probably the text of the name */
    /* 0x04 */ u32 price; /* coins; 0xFFFFFFFF = end of the table */
    /* 0x08 */ s32 (*statusFunction)(); /* called with parameter; returns -1 = owned, 0 = not offered yet, 1 = for sale */
    /* 0x0c */ void (*unlockFunction)(); /* called with parameter, then 1 to unlock the item */
    /* 0x10 */ u32 parameter; /* what the item unlocks, given to both functions */
    /* 0x14 */ void *purchaseMessage; /* text said by the shopkeeper about the item */
};

/*
 * One entry of a main menu table (0x14 bytes): its id, its functions and its links to the submenu and
 * parent menu; id 0xFF ends the table.
 */
struct MenuTreeEntry
{
    /* 0x00 */ u8 id; /* menu entry number, 0xFF = end of the table */
    /* 0x01 */ u8 filler01[3];
    /* 0x04 */ s32 (*getState)(); /* returns 0 = hidden, 1 = visible, 2 = visible with a saved game */
    /* 0x08 */ void (*action)(); /* called when the entry is chosen */
    /* 0x0c */ struct MenuTreeEntry *submenu; /* table opened by this entry, 0 = none */
    /* 0x10 */ struct MenuTreeEntry *parentMenu; /* table to go back to, 0 = none; read from the first entry of the table */
};

/* One entry of the production menu (4 bytes): unit type and whether the active player can afford it. */
struct ProductionListEntry
{
    /* 0x00 */ u8 unitType; /* 0 = end of the list */
    /* 0x01 */ u8 state; /* 0 = affordable, 2 = too expensive */
    /* 0x02 */ u8 filler02[2];
};

/*
 * Description of one terrain type (0x14 bytes, indexed by terrain type): name, defense and picture shown in
 * the terrain information window.
 */
struct TerrainInfo
{
    /* 0x00 */ u8 *name; /* text */
    /* 0x04 */ u8 filler04[4];
    /* 0x08 */ s8 defense; /* percent, 10 per defense star */
    /* 0x09 */ u8 filler09[3];
    /* 0x0c */ void *pictureGraphics; /* compressed tiles; the HQ uses a separate table, by army */
    /* 0x10 */ void *picturePalette; /* 0x60 bytes of colors; the HQ uses a separate table, by army */
};

/*
 * Task of an open menu, seen as a whole: the header of struct Task, then in its work area the item table,
 * the state of each item, the visible rows and the cursor.
 */
struct MenuTask
{
    /* 0x00 */ void *script; /* header, same as struct Task */
    /* 0x04 */ void *command; /* current script command */
    /* 0x08 */ void (*updateFunction)(); /* 0 = none */
    /* 0x0c */ void (*endFunction)(); /* 0 = none */
    /* 0x10 */ u16 delay; /* frames to wait */
    /* 0x12 */ u16 isWaitingToRun; /* bit 0 = waiting to run */
    /* 0x14 */ u8 priority; /* low 7 bits = priority, 0x80 = flag */
    /* 0x15 */ u8 filler15[3];
    /* 0x18 */ void *data; /* data given to the task */
    /* 0x1c */ u8 unk1C[4]; /* start of the work area */
    /* 0x20 */ struct MenuItem *items; /* table ended by the action 0xFF */
    /* 0x24 */ u8 itemStates[0xC]; /* by item number, bit 0 = hidden, bit 1 = greyed out */
    /* 0x30 */ u8 visibleItems[0xC]; /* item number shown on each row */
    /* 0x3c */ u8 unk3C; /* 0 when created */
    /* 0x3d */ u8 unk3D;
    /* 0x3e */ u8 itemCount; /* items in the table, hidden ones included */
    /* 0x3f */ u8 visibleItemCount; /* rows of the menu */
    /* 0x40 */ u8 cursorRow; /* row of the cursor */
    /* 0x41 */ u8 initialCursorRow;
    /* 0x42 */ u8 unk42[2];
    /* 0x44 */ struct Task *cursorTask; /* receives the selected row at each frame */
    /* 0x48 */ s16 x; /* window position, in tiles */
    /* 0x4a */ s16 y; /* window position, in tiles */
    /* 0x4c */ u8 menuType; /* 0 = full screen menu, 1 = map menu */
};

/*
 * One entry of the stack of remembered menus (8 bytes): position, cursor row, type and item table of a menu
 * to reopen later.
 */
struct MenuStackEntry
{
    /* 0x00 */ s8 x; /* window position, in tiles */
    /* 0x01 */ s8 y;
    /* 0x02 */ s8 cursorRow; /* row of the cursor when the menu was saved */
    /* 0x03 */ s8 menuType; /* 0 = full screen menu, 1 = map menu */
    /* 0x04 */ struct MenuItem *items; /* item table of the menu */
};

/*
 * One of the 16 counters used while the shop list is built (8 bytes): a status function and the number of
 * items already listed for it.
 */
struct ShopConditionCount
{
    /* 0x00 */ s32 (*statusFunction)(); /* status function shared by the counted items, 0 = free entry */
    /* 0x04 */ u8 itemCount; /* items already listed for this function, 2 at most */
    /* 0x05 */ u8 filler05[3];
};

/* Name tiles and picture palette of one terrain type (4 bytes, indexed by terrain type). */
struct TerrainNameAndPalette
{
    /* 0x00 */ u16 nameTile; /* first tile of the name in the name tiles, 0x20 bytes per tile */
    /* 0x02 */ u16 paletteOffset; /* place of the palette of the terrain picture, in bytes */
};

/*
 * Pictures of one unit type in the unit information window (0x3C bytes, indexed by the type of a unit):
 * sprite shapes, tiles and palettes for each of the five armies.
 */
struct UnitInfoPicture
{
    /* 0x00 */ void *sprites[5]; /* sprite shape, by army of the CO */
    /* 0x14 */ void *tiles[5]; /* compressed tiles, by army of the CO */
    /* 0x28 */ void *palettes[5]; /* by army of the player minus 1, 0x40 bytes loaded; 0 = use the palette of the combat animation */
};

/* ---- variables ---- */

extern u8 gPlayerProgress[];
extern u16 gBg0TilemapBuffer[0x400];
extern u16 gBg1TilemapBuffer[0x400];
extern u16 gBg2TilemapBuffer[0x400];
extern u16 gBg3TilemapBuffer[0x400];
extern struct MapList gMapList;
extern u8 gMapListEntries[];
extern u8 gUnitList[];
extern u8 gUnitListSortDescending;
extern u8 gSkipNameEntryIntro;
extern u8 gVisibleMenuEntries[];
extern u8 gSelectedMenuEntry;
extern u8 gMenuPath[];
extern u16 gBg0ScrollX;
extern u16 gBlendWeightA;
extern struct KeyState gKeyStates[];
extern s16 gBlendWeightB;
extern struct KeyState *gKeyState;
extern s16 gScriptCancelRequested;
extern struct MapPanelPlacement gCoPanelPosition;
extern u8 gUnloadResults[2];
extern s16 gFundsAndDayDrawn;
extern bool8 gSavedGameFlags[6];
extern s32 gIntelMenuRow;
extern s32 gOptionsMenuRow;
extern struct NameEntry *gNameEntry;
extern s8 gUnitTypeListOrder[];
extern u8 gArmyPalettes;
extern u8 gWindowTiles;
extern u8 gNeutralWindowPalette;
extern u16 gMapPreviewTiles[];
extern u8 gMapPreviewPalette;
extern u8 gSpritePalettes;
extern u8 gCommonSpritePalette;
extern u8 gPanelTiles;
extern u8 gMapListCursorColors;
extern u8 gStatusTabCursorTiles;
extern u8 gMenuEntryPalettes;
extern u16 gMissionMarkerCycleColors[];
extern u8 gNameEntryCursorCycleColors[];
extern u8 gWindowTextPalette;
extern u8 gNameEntryPage0KeyTiles;
extern u8 gCampaignRankSpriteTiles;
extern u8 gTextTaskScript;
extern u8 gInstantTextNextFrameTaskScript;
extern u8 gSprite8x8;
extern u8 gSprite16x16;
extern u8 gSprite32x8;
extern u8 gSprite32x16;
extern u8 gMenuTaskScript;
extern struct TerrainInfo gTerrainInfo[];
extern struct TerrainNameAndPalette gTerrainNameAndPaletteOffsets[];
extern u8 gDigitSprite;
extern struct SpriteGraphicsInfo gSpriteGraphicsInfo[];
extern u8 gDefaultBackgroundSetup;
extern u8 gMenuBackgroundScrollTaskScript;
extern u8 gFieldTrainingScript;
extern u8 gWarRoomScript;
extern struct ShopItem gShopItems[];
extern s32 *gArmyNames2[];
extern struct ScreenWork *gScreenWork;
extern u32 gStatusTabCursorArmyColors[];
extern s32 gUnitStatusBarRemainingEndSprites[];
extern u16 gTextFuelSeparator[];
extern u8 *gNameEntryKeyboardRows[10];
extern u8 gNameEntrySpecialKeyScript;
extern u8 gNameEntryPortraitScript;
extern u8 gFontCharacterWidths[];
extern u16 *gBattleUnitPalettes[][5];
extern u8 gCampaignScoreDisplayScript;

/* ---- functions ---- */

/* menu/menu.c */
void DisableHardwareWindow0(void);
void EnableHardwareWindow0(s16 x, s16 y, s16 width, s16 height);
void HandleMenuButtons(struct MenuTask *menu);
void RunMenuItemHighlightFunction(struct MenuTask *menu);
s32 MoveMenuCursor(struct MenuTask *menu);
void ClearBg0Tilemap(void);
void DrawMenuItems(struct MenuTask *menu);
void HighlightInitialMenuItem(struct MenuTask *menu);
void UpdateMenu(struct MenuTask *menu);
void ClearMenuTextAndCursor(struct MenuTask *menu);
void CleanUpFullScreenMenu(struct MenuTask *menu);
void CleanUpMapMenu(struct MenuTask *menu);
void InitMenuCursor(struct Task *task);
void UpdateMenuCursor(struct Task *task);
s32 GetMenuItemStateEnabled(void);
s32 GetMenuItemStateGreyedOut(void);
s32 GetMenuItemStateHidden(void);
void CloseMenuFromItem(void);
void CloseMenuOnCancel(void);
void CloseMenuOnCancelUnlessUnloaded(void);
s32 GetTextWidth(u8 *text);
u16 GetTextWidthInTiles(u8 *text);
void RefreshMenu(void);
struct MenuTask *OpenSubmenuAtRow(struct MenuItem *items, u16 x, u16 y, u16 menuType, u16 row);
struct MenuTask *OpenMenuAtRow(struct MenuItem *items, u16 x, u16 y, u16 menuType, u16 row);
struct MenuTask *CreateMenu(struct MenuItem *items, u16 x, u16 y, u16 menuType, u16 row);
u8 OpenMenu(struct MenuItem *items, u16 x, u16 y, u16 menuType);
u8 OpenSubmenu(struct MenuItem *items, u16 x, u16 y, u16 menuType);
u16 CloseMenu(void);
s32 MoveListCursorUp(struct ListCursor *list);
s32 MoveListCursorDown(struct ListCursor *list);
void DrawWindowTopRow(u16 *tilemap, s16 width);
void DrawWindowMiddleRow(u16 *tilemap, s16 width, s16 pattern);
void DrawWindowBottomRow(u16 *tilemap, s16 width);
void DrawWindow(s16 x, s16 y, s16 width, u16 height);
void DrawWindowInDialogueBuffer(s16 x, s16 y, u16 width, u16 height);
void RestoreDefaultLayers(void);
void LoadWindowPalette(u16 player);
void LoadPlayerArmyPalette(u16 player);
void LoadWindowGraphics(u16 player);
void LoadFirstArmyWindowGraphics(void);
void ResetMenuStack(void);
void PushCurrentMenu(void);
void ReopenPreviousMenu(void);
void HangForever(void);

/* menu/map_info_panel.c */
void QueueMapInfoPanel(void);
void DrawMapInfoPanel(void);
void DrawDamageForecast(s16 x, s16 y, s16 side);
void DrawPropertyCounters(s16 x, s16 y, s16 side);
u8 GetMapInfoPanelSize(u8 x, u8 y);
void SetMapInfoPanelCell(void);
void SlideMapInfoPanelRight(void);
void SlideMapInfoPanelLeft(void);
void UpdateMapInfoPanelPosition(void);
void DrawHiddenCargoIcon(s16 x, s16 y, s32 cargoIndex);
void DrawMapInfoUnitIcon(s16 x, s16 y, s16 unitType, s16 owner, u8 cargo, u8 capturePoints, u8 flags,
                         s16 slot);
void DrawMapInfoNumber(u16 x, u16 y, s16 number);
void DrawHiddenHpMark(u16 x, u16 y);
void ResetMapPanelPositions(void);

/* menu/funds_and_day_display.c */
void DrawFundsAndDay(s16 x);
void DrawFundsAndDayOnPlayerSide(void);
void DrawFundsAndDayAwayFromCursor(void);
void QueueFundsAndDay(void);
void Unused_FundsAndDayDisplay(void);
void DrawNumberFirstFont(s16 x, s16 y, u32 number);
void DrawNumberSecondFont(s16 x, s16 y, u32 number);

/* menu/map_menu_commands.c */
void CancelMapMenu(void);
void CancelOptionsMenu(s32 unused, u8 row);
void CancelIntelMenu(s32 unused, u8 row);
s32 GetRulesCommandState(void);
s32 GetDeleteCommandState(void);
u8 IsSavingDisabled(void);
s32 GetSaveCommandState(void);
s32 GetSurrenderCommandState(void);
u8 GetIntelCommandState(void);
s32 GetExitMapCommandState(void);
s32 GetNonzeroAnimationModeCommandState(void);
s32 GetAnimationMode0CommandState(void);
s32 GetAnimationMode1CommandState(void);
s32 GetAnimationMode2CommandState(void);
s32 GetAnimationMode3CommandState(void);
s32 GetMusicOnCommandState(void);
s32 GetMusicOffCommandState(void);
void ChooseHintCommand(void);
void ChooseDeleteCommand(s32 unused, u8 row);
s32 GetHintCommandState(void);
s32 GetCoPowerCommandState(void);
s32 GetUnitListCommandState(void);
u8 GetWaitCommandState(void);
u8 GetJoinCommandState(void *menu);
s32 GetCaptureAvailability(void);
s32 GetAlternateCaptureCommandState(void);
s32 GetCaptureCommandState(void);
s32 GetFireCommandState(void);
s32 GetDisabledFireCommandState(void *menu);
s32 IsIndirectFireImpossible(void);
s32 GetLoadCommandState(void);
s32 GetUnloadFirstUnitCommandState(void);
s32 GetUnloadSecondUnitCommandState(void);
s32 GetSupplyCommandState(void);
s32 GetDiveCommandState(void);
s32 GetSurfaceCommandState(void);
void ChooseOptionsCommand(void);
void ChooseIntelCommand(void);
void ChooseCoCommand(s32 unused, u8 row);
void ChooseStatusCommand(s32 unused, u8 row);
void ChooseRulesCommand(s32 unused, u8 row);

/* menu/map_menu.c */
void CycleAnimationOption(u8 menuItem, u8 menuRow, u8 menuState);
void ToggleMusicOption(void);
void ChooseSurrenderCommand(s32 menuItem, u8 menuRow);
void ChooseInstantVictoryCommand(s32 menuItem, u8 menuRow);
void ChooseAlternateSurrenderCommand(s32 menuItem, u8 menuRow);
void ChooseCoPowerCommand(void);
void ChooseUnitListCommand(s32 menuItem, s32 menuRow, u8 state);
void ChooseEndTurnCommand(void);
void CycleWeather(void);
void ChooseSaveCommand(s32 menuItem, s32 menuRow, u8 state);
void ChooseLoadBattleCommand(void);
void ChooseWaitCommand(void);
void ChooseCaptureCommand(void);
void ChooseLoadCommand(void);
void ChooseJoinCommand(void);
void ChooseSupplyCommand(void);
void ChooseUnloadFirstCargoCommand(void);
void ChooseUnloadSecondCargoCommand(void);
void ChooseDiveCommand(void);
void ChooseSurfaceCommand(void);
void ChooseSellUnitCommand(void);
void ChooseFireIntoFogCommand(void);
void ChooseFireCommand(s32 menuItem, s32 menuRow, u8 state);
void LoadMenuIconTiles(void);
s32 GetOptionHelpWindowX(void);
void ShowOptionHelpText(s32 helpText);
void ClearOptionHelpWindow(void);
void ShowBattleAndCaptureAnimationHelp(void);
void ShowBattleAnimationHelp(void);
void ShowPlayerBattleAnimationHelp(void);
void ShowNoAnimationHelp(void);
void HideOptionHelp(void);
void OpenMapMenu(void);
void ReopenPreviousMapMenu(void);
void OpenOptionsMenu(void);
void OpenIntelMenu(void);
void RestoreMapScreen(void);
void ClearTaskScriptFlag(void);
void OpenUnitActionMenu(void);

/* menu/production_menu.c */
void OpenProductionMenu(s16 x, s16 y);
void BuildProductionList(u8 domain);
void ClearProductionMenuRows(void);
void LoadProductionMenuCharacters(void);
void DrawProductionMenuRows(s16 firstRow);
void InitProductionMenu(void);
void RedrawProductionMenuRows(u16 firstRow);
void ScrollProductionMenu(struct Task *task);
void UpdateProductionMenu(void);
void FinishProductionMenu(void);
void ShowUnitLimitMessage(void);

/* menu/main_menu_choices.c */
void StartFieldTraining(void);
void StartCampaign(void);
void StartWarRoom(void);
void StartVersus(void);
void ResumeSavedBattle(void);
void CloseMenuWithoutAction(void);
void OpenShop(void);
void OpenMapSelect(void);
void StartDesignMaps(void);
void OpenMultiPakLink(void);
void ChooseMapSetup(void);
void LoadMainMenuGraphics(void);

/* menu/map_list.c */
u8 IsMapSelectable(u16 mapNumber, u16 playerCount);
u8 BuildMapList(u8 category);
void FillMapListWithMaps96To109(void);
void FillMapListWithMaps96To129(void);
void FillMapListWithMaps1To95(void);
void FillMapListWithMaps1To95Copy(void);
void BuildMapListForGameMode(u8 gameMode);

/* menu/menu_screen_setup.c */
s16 GetRankFromScore(s16 score);
void SetupMapSelectGraphics(void);
void PrepareMapSelectScreen(void);
u16 PrepareMapSelectScreenCopy(void);
void Unused_MenuScreenSetup(void);
void PrepareMenuScreen(void);
void ShowMenuBackground(void);
void ScrollMenuBackground(void);
void ShowScrollingMenuBackground(void);
void StopMenuBackgroundScroll(void);

/* menu/unit_info_window.c */
void DrawUnitInfoAmmoAndRange(void);
void DrawUnitInfoSprites(void);
void CopyUnitInfoPictureTiles(void);
void DrawUnitInfoStats(u8 x, struct Unit *unit);
void DrawUnitInfoWeaponNames(u8 x, struct Unit *unit);
void DrawUnitInfoWindow(void);
void ShowUnitInfoWindow(void);
void QueueUnitInfoSprites(void);
void ClearScreenForUnitInfo(void);
void ShowUnitDescriptionWindow(void);
void QueueUnitDescriptionSprites(void);
void ClearTextAndRestoreMapScreen(void);
void EndUnitInfoPanel(void);
void DrawUnitInfoCursor(void);
void InitUnitInfoHelp(void);
void UpdateUnitInfoHelp(void);
void OpenUnitInfoWindow(struct Unit *unit);
void OpenUnitTypePreview(u8 unitType);
void ChangeUnitInfoPanelType(u8 unitType);
void ChangeUnitTypePreview(u8 unitType);
void DrawWeaponTargetIcon(u8 slot, u8 targetClass, u8 rating, s8 labelOffset);
void DrawWeaponTargetIcons(void);

/* menu/mode_select.c */
void InitVictoryMessageScreen(void);
void ShowVictoryMessage(void);
void OpenSaveScreenForCurrentMode(void);
void StartVictoryMessageScreen(void);
u8 IsVictoryMessageScreenRunning(void);
void StartCampaignEnding(void);
u8 IsCampaignEndingRunning(void);
void RefreshSubmenuEntry(void);
void OpenModeSelectMenu(void);
void ReopenModeSelectMenu(void);
void OpenMultiPakLink_ModeSelect(void);
void OpenSinglePakLink_ModeSelect(void);
void OpenMapTrade_ModeSelect(void);
void OpenModeSelectMenuAfterSave(void);
void SetupOnePlayerVersus(void);
void SetupTwoPlayerVersus(void);
void SetupThreePlayerVersus(void);
void SetupFourPlayerVersus(void);
void StartVersus_ModeSelect(void);
void SelectVersus(void);
void SelectFieldTraining(void);
void SelectCampaign(void);

/* menu/main_menu.c */
void SelectWarRoom(void);
void SetupVersusPlayers(u8 playerCount);
void OpenWarRoomMapSelect(void);
void ShowWarRoomStats(void);
void ShowCampaignStats(void);
void OpenBattleMapsShop(void);
void OpenDesignMaps(void);
void StartWarRoom_MainMenu(void);
void StartFieldTraining_MainMenu(void);
void ResetCampaignProgress(void);
s32 IsAdvanceCampaignRequested(void);
void StartNewCampaign(void);
void StartCampaign_MainMenu(void);
s32 GetAlwaysVisibleEntryState(void);
s32 CanContinueVersus(void);
s32 CanContinueFieldTraining(void);
s32 CanContinueCampaign(void);
s32 CanContinueWarRoom(void);
s32 GetFieldTrainingEntryState(void);
s32 GetCampaignEntryState(void);
s32 GetWarRoomEntryState(void);
s32 GetVersusEntryState(void);
s32 ReturnOne_MainMenu(void);
s32 GetStatsEntryState(void);
s32 GetBattleMapsEntryState(void);
s32 GetDesignMapsEntryState(void);
void RunSelectedMainMenuAction(void);
void UpdateSavedGameFlags(void);
void BuildVisibleMenuEntries(struct MenuTreeEntry *entries, u8 *list);
void SetRootMainMenu(void);
void InitMainMenuEntries(void);
u8 HasVisibleSubmenu(u8 entryId);
u8 EnterSubmenu(u8 entryId);
s32 HasParentMenu(void);
s32 ReturnToParentMenu(void);
s32 FindMenuEntryIndex(u8 id);

/* menu/shop_items.c */
s32 GetAlwaysForSaleStatus(void);
s32 GetNeverForSaleStatus(void);
s32 GetMapShopStatusGroup1(void);
s32 GetMapShopStatusGroup2(void);
s32 GetMapShopStatusNeedingCategory5(s32 mapId);
s32 GetMapShopStatusNeedingCategory7(s32 mapId);
s32 GetMapShopStatusNeedingCategory2(s32 mapId);
s32 GetMapShopStatusNeedingCategory3(s32 mapId);
s32 GetLastMapShopStatus(void);
s32 GetMapCategoryShopStatus(void);
s32 GetCoShopStatusNeedingCo11(void);
s32 GetCoShopStatusNeedingFlag1(void);
s32 GetCoShopStatusNeedingProgress(void);
s32 GetCoShopStatusNeedingFlag3(void);
s32 GetCoShopStatusNeedingFlag4(void);
s32 GetCoShopStatusNeedingFlag5(void);
s32 GetCoShopStatusNeedingCos5To9(void);
s32 GetAlwaysOwnedStatus(void);
s32 GetCampaignFlagShopStatus(void);
void InitUnlockFlags(void);
s32 CountShopItemForCondition(s32 condition);
void BuildShopItemList(u8 *list);
s32 HasUnownedShopItem(void);
void UnlockShopItem(u8 item);
void UnlockAllShopItems(void);

/* menu/status_screen.c */
void DrawStatusScreenHeader(void);
void DrawStatusScreenSprites(void);
void InitStatusScreen(void);
void DrawUnitStatusRows(void);
void SortUnitStatusByCount(void);
void SortUnitStatusBySurvivalRate(void);
void RedrawUnitStatusRows(void);
void ScrollUnitStatusList(void);
void DrawUnitStatusBars(void);
void UpdateUnitStatusScreen(void);
void InitUnitStatusScreen(void);
void InitStatusScreenTabs(void);
void ResetStatusTabCursorGlow(void);
void UpdateStatusTabCursorGlow(void);
void UpdateStatusScreenTabs(void);
void DrawStatusTabCursor(void);
void StartStatusTabCursor(void);
void EndStatusTabCursor(void);
void OpenStatusOrCoScreen(void);

/* menu/terrain_info.c */
void DrawTerrainMoveCosts(u8 windowX, u8 terrain);
void ClearTerrainMoveCosts(s32 windowX);
void DrawTerrainInfoText(u8 windowX, u8 terrain);
void DrawTerrainInfoSprites(u8 windowX, u8 terrain);
void DrawTerrainInfoCursor(void);
void UpdateTerrainInfoInput(void);
void LoadTerrainInfoWindow(void);
void DrawTerrainInfoWindow(void);
void PrepareMapForTerrainInfo(void);
void ResetTerrainInfoStringCache(void);
void StopTerrainInfoDrawTask(void);
void OpenTerrainInfoWindow(u16 terrainCell);

/* menu/unit_list.c */
void BuildSortedUnitList(struct UnitListTask *task, s32 sortColumn);
u16 GetUnitCargoDepth(struct UnitListTask *list, u16 unitId);
u16 GetCargoBranchType(struct UnitListTask *list, u16 unitId, u16 depth, u16 start);
void DrawUnitListRows(struct UnitListTask *task);
void RefreshUnitList(struct UnitListTask *task);
void LoadArmyEmblemGraphics(u16 player, s16 spriteTile);

/* menu/unit_list_screen.c */
void InitUnitListScreen(struct UnitListTask *task);
void ResetUnitListCursorFlash(struct UnitListTask *task);
void UpdateUnitListCursorFlash(struct UnitListTask *task);
void UpdateUnitListInput(struct UnitListTask *task);
void DrawUnitListArrows(struct UnitListTask *task);
void UpdateUnitListCursorAndSprites(struct UnitListTask *task);
void UpdateUnitListScreen(struct UnitListTask *task);
void RedrawMapAndClearText(void);
void ResetStringCacheToStart(void);
void MoveCursorToListedUnit(struct UnitListTask *task);
void OpenUnitListScreen(void);

/* menu/menu_background.c */
void StartMenuBackgroundScroll_MenuBackground(void);
void LoadMenuBackground_MenuBackground(u16 tileBase, u16 paletteBank, u8 paletteSet);

/* menu/field_training_menu.c */
void DrawFieldTrainingMapList(u16 rowCount, u16 firstEntry, u16 palette);
void InitFieldTrainingCursor(u16 x, u16 y);
void DrawFieldTrainingCursor(u16 x, u16 y);
void DrawFieldTrainingScrollBar(void);
void StartFieldTrainingDescription(u16 entry);
void StopFieldTrainingDescription(void);
void StartFieldTrainingBriefing(u16 entry);
void StopFieldTrainingBriefing(u16 entry);
void SetupFieldTrainingBlending(void);
void InitFieldTrainingScreen(void);
void StartFieldTrainingIntro(void);
void WaitFieldTrainingIntro(void);
void UpdateFieldTrainingListInput(void);
void UpdateFieldTrainingScreen(void);
void WaitFieldTrainingExitDialogue(void);
void DrawFieldTrainingSprites(void);
void StartFieldTrainingSprites(void);
void StopFieldTrainingSprites(void);

/* menu/name_entry_screen.c */
u8 GetNameEntryKeyCharacter(u8 index);
void InitNameEntrySpecialKey(void);
void UpdateNameEntrySpecialKey(void);
void CreateNameEntrySpecialKey(u16 x, u16 y, u16 tiles, u16 palette, u8 keyKind);
void InitNameEntryScreen(void);
void TypeSelectedNameCharacter(void);
void TerminateEnteredName(void);
void ClearEnteredName(void);
s32 SubmitEnteredName(void);

/* menu/name_entry.c */
void DrawEnteredName(u8 caretAdjust);
void UpdateNameEntryInput(void);
void UpdateNameEntryKeyboard(void);
void DrawNameEntryCursors(void);
void StartNameEntryCursorTask(void);
void ShowNameEntryPrompt(void);
void WaitNameEntryPrompt(void);
void ShowNameEntryIntroDialogue(void);
void WaitNameEntryIntroDialogue(void);
void SlideNameEntryKeyboardIn(void);
void DrawNameEntryPortrait(void);
void CheckSkipNameEntryIntro(void);
void CheckSkipNameEntryOutro(void);
void SlideNameEntryKeyboardOut(void);
void WaitNameEntryOutroDialogue(void);
void EndNameEntryTasks(void);
void AllocateNameEntry(void);
void StartNameEntry(s32 destination, u8 maxCharacters);
void StartCancellableNameEntry(s32 destination, u8 maxCharacters);
void FreeNameEntry(void);
u32 IsNameEntryRunning(void);
void StartSkippableTextScreen(void);

/* menu/main_menu_2.c */
void LoadScreenTitle(u16 titleIndex, u16 tile, u16 palette, s32 slideFlags);
void DrawScreenTitle(u16 tile, u16 palette);
s32 HasTopRankInAllFieldTrainingMaps(void);
s32 HasTopRankInAllWarRoomMaps(void);
s32 HasCompletedAllCampaigns(void);
s32 HasClearedAllWarRoomMaps(void);
void UpdateMenuCompletionMarks(void);
void ClearMenuTransitionFlag(void);
void SwitchMenuEntryToTitlePicture(void);
void BeginTitleToMenuEntry(void);
void SwitchTitleToMenuEntryPicture(void);
void BeginMenuEntryToTitle(void);
void RestoreSelectedMenuEntry(void);
void ShrinkMenuLabelWidth(void);
void GrowMenuLabelWidth(void);
void InitMenuLabelMovement(void);
void MoveMenuLabelToTitlePosition(void);
void MoveMenuLabelToEntryPosition(void);
void StartMenuEntryToTitleAnimation(u16 x, u16 y, u16 palette);
void StartTitleToMenuEntryAnimation(u16 x, u16 y, u16 palette);
void ClearMenuDescription(void);
void PrintMenuDescription(void);
void RestartMenuDescription(void);
void LoadMenuEntrySlot(u8 slot, u8 entry);
void DrawMenuSelectionCursor(void);
void SetupMainMenuBlending(void);
void UpdateMenuEntryX(u16 slot);
s32 GetMenuEntryX(u16 slot);
void ResetMenuDepth(void);
void SetupMenuEntrySlots(u16 startMode);
void InitMainMenuScreen(void);
void UpdateMainMenuAnimation(void);
void UpdateMainMenuInput(void);
void SignalMainMenuCancelled(void);
void DrawMainMenu(void);
void UpdateMainMenuDisplay(void);
void StartMainMenuDisplayTask(void);
void EndMainMenuDisplayTask(void);
void StartMenuBackgroundScroll_MainMenu(void);
void StartMainMenu(void);
void SetTopMenuEntry(u16 entry);

/* menu/shop_screen.c */
s32 IsShopItemAlwaysAvailable(void);
s32 IsUnlockFlag0Set(void);
void StartShopMessage(void *script);
void CloseShopMessage(void);
void LoadShopCursorGraphics(void);
void DrawShopCursor(u16 x, u16 y);
void DrawShopItemRow(u8 column, u8 row, u16 *tilemap, u16 item, s32 palette);
void DrawShopItemList(u16 extraLines, u16 firstItem);
void UpdateShopListScroll(void);
void LoadShopScreen(void);
void SetupShopWindowAndBlend(void);
u16 SlideShopkeeperPortraitOut(void);
u16 SlideShopkeeperPortraitIn(void);
void MoveShopCursor(void);
void StartShopGreeting(void);
void WaitForShopGreeting(void);
void ResetShopListOpening(struct Task *task);
void AnimateShopListOpening(struct Task *task);
void AnimateShopListClosing(struct Task *task);
void HighlightSelectedShopItem(void);
void AnimateShopItemGlow(void);
void UnhighlightSelectedShopItem(void);
void UpdateShopScreen(void);
void WaitForShopMessage(void);
void StartShopExitQuestion(void);
void CheckShopExitAnswer(void);
void DrawShopSprites(void);
void StartShopSpritesTask(void);
void CloseShopScreen(void);
void StartShopBackgroundScroll(void);
void CheckNothingBought(void);
void StartShopScreen(void);

/* menu/menu_transition.c */
void SetupTranslucentPanels(void);
void StartSceneFadeToWhite(void);
void UpdateSceneFade(struct Task *task);
void SetMenuCallbacks(void);
void StartMenuBackgroundFadeFromWhite(void);

/* menu/stats_screen.c */
void CreateStatsRankIconHeader(void);
void EndStatsRankIconHeader(void);
void DrawStatsRankIcon(void *task);
void CreateStatsRankIcon(s32 x, s32 y, s32 pictureNumber, s32 storedValue);
void CreateStatsRankIcons(s32 x, s32 y);
void EndStatsRankIcons(void);
void InitStatsScreen(void);
void DrawCampaignScore(s32 scoreIndex, u32 value);

#endif /* MENU_H */
