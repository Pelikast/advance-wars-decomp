#ifndef TEXT_H
#define TEXT_H

/* Text: fonts, character sets and text printing. */

#include "constants.h"

struct Task;
struct TextState;

/*
 * State of the two character loading slots (0x40C bytes): number of characters, character list and first
 * tile number of each slot.
 */
struct CharacterSetState
{
    /* 0x00 */ u16 characterCounts[2]; /* by slot, characters already counted, two tiles each; 0 when the slot is reset */
    /* 0x04 */ u8 filler004[0x3FC];
    /* 0x400 */ void *characterLists[2]; /* by slot, characters to load */
    /* 0x408 */ u16 firstTiles[2]; /* by slot, first tile number of the characters */
};

/*
 * Cache of the strings already rendered to background 0 tiles (0x230 bytes): texts, place and style of each
 * string, and next free tile.
 */
struct CachedString
{
    /* 0x00 */ u16 firstTile; /* first tile number of the rendered string */
    /* 0x02 */ u8 width; /* columns, 2 tiles each */
    /* 0x03 */ u8 style; /* text style used to render the string */
};

struct StringCache
{
    /* 0x00 */ u8 texts[0x12C]; /* texts one after the other, each ended by 0; a byte 1 marks the end of the list */
    /* 0x12c */ struct CachedString strings[0x40]; /* one per text, in the same order */
    /* 0x22c */ u16 nextFreeTile; /* tile number where the next string will be rendered */
};

/*
 * One item of a menu table (0x20 bytes), reached through the data field of a menu task; the byte accesses
 * at +0x00 and +0x01 of this family are not menu items but the characters of a text (u8 *) read by
 * ProcessTextControlCode and UpdateTextPrinting.
 */
struct MenuItem
{
    /* 0x00 */ u8 action; /* number used by the action rules, 0xFF = end of the table */
    /* 0x01 */ u8 filler01[3];
    /* 0x04 */ s32 (*getState)(void); /* returns a MENU_ITEM_ state */
    /* 0x08 */ u8 filler08[4];
    /* 0x0c */ void (*onHighlight)(u8 item, u8 row, u8 state); /* the cursor arrives on the item */
    /* 0x10 */ void (*onSelect)(u8 item, u8 row, u8 state); /* Select button */
    /* 0x14 */ void (*onConfirm)(u8 item, u8 row, u8 state); /* A button */
    /* 0x18 */ void (*onCancel)(u8 item, u8 row, u8 state); /* B button */
    /* 0x1c */ u8 *text; /* label shown in the menu */
};

/* ---- variables ---- */

extern u16 gDialogueTilemapBuffer[];
extern u8 gTextSkipState;
extern u16 gDialogueWindowVariant;
extern vu16 gCommittedDialogueSlideOffset;
extern s8 gProductionUnitOrder[];
extern u8 gTextTiles;
extern u8 gDebugFontTiles;
extern u8 gYesNoCharacters;
extern u8 gSurrenderDialogueScript;
extern u8 gAlternateSurrenderDialogueScript;
extern u8 gSaveEventScript;
extern u8 gUnitInfoPanelScript;
extern u8 gStatusScreenScript;
extern u8 gSkippableTextScreenTaskScript;
extern u8 gCampaignMapScript;

/* ---- functions ---- */

/* text/tilemap_text.c */
void DrawNumberToTilemap(u16 column, s32 row, u16 number, s16 *tilemap);
void DrawStringToTilemap(u16 column, u16 row, u8 *text, u16 *tilemap);

/* text/debug_text.c */
void LoadDebugFont(void);
void DrawDebugGlyph(u16 x, u16 y, u16 tile);
void DrawDebugChar(u16 x, u16 y, u8 character);
void DrawDebugString(s16 x, u32 y, u8 *string);
void DrawDebugHexNumber(u32 x, s16 y, u32 number);
void DrawDebugNumber(s16 x, u32 y, u32 number);
void HaltWithDebugMessage(u16 x, u16 y, s32 message);

/* text/text_printer.c */
void LoadTextTiles(void);
s32 GetTextCursorTilemapAddress(struct Task *task);
s32 GetTextStartTilemapAddress(struct Task *task);
void DrawFixedWidthText(s32 x, s32 y, u16 *tilemap, u8 *text, u16 attr);
void UpdateTextPause(struct Task *task);
bool8 IsTextWithoutPrompt(u8 *text);
void SetTextSpeedInstant(struct Task *task);
s16 ProcessTextControlCode(struct TextState *state, u16 *tilemapPos);
void PlaceCharacterTiles(struct Task *task, u16 *map);
void UpdateTextPrinting(struct Task *task);
void EndTextPrompts(void);
void InitTextTaskFromPendingState(struct TextState *state);
struct Task *StartInstantText(s16 x, s16 y, s32 tilemap, s32 text, u16 tileAttr, u16 tile);
struct Task *StartInstantTextNextFrame(s16 x, s16 y, s32 tilemap, s32 text, u16 tileAttr, u16 tile);
s32 StartText(u16 x, u16 y, s32 tilemap, s32 text, s16 attr, s32 tile);
void InitTextState(struct TextState *p, u16 x, u16 y, s32 tilemap, s32 text, s32 tileAttr, u16 tile);
s32 IsTextTaskRunning(void);
void EndTextTasks(void);

/* text/character_sets.c */
s32 LoadCharacterSetTiles(void);
u16 AppendCharactersToSlot(s32 characters, u8 index, u8 plane);
u16 AppendCharacters(s32 characters);
u16 LoadCharacterSet(void *characters, u16 base, u16 plane, u16 slot);
u16 LoadCharacterSetAlternate(void *characters, u16 base, u16 plane, u16 slot);
u16 LoadEditorMenuCharacters(u16 firstTile);
u16 LoadLoadWordCharacters(u16 firstTile);
u16 LoadMainMenuCharacters(u16 firstTile);
u16 LoadMapSelectCharacters(u16 firstTile);
u16 LoadCampaignCharacters(u16 firstTile);
s32 LoadMapNameCharacters(u16 firstTile);
s8 LoadYesNoCharacters(u16 firstTile);
u16 LoadArmyNameCharacters1(u16 firstTile);
u16 LoadArmyNameCharacters2(u16 firstTile);
void LoadMapCharactersStub(void);
u16 LoadArmyNameCharacters3(u16 firstTile);
u16 LoadUnitInfoCharacters(u16 firstTile);
u16 LoadArmyNameCharacters4(u16 firstTile);
u16 LoadArmyNameCharacters5(u16 firstTile);
u16 LoadArmyNameCharacters6(u16 firstTile);
u16 LoadCoNameCharacters(u16 firstTile);
u16 LoadTerrainNameCharacters(u16 firstTile);
u16 LoadRuleCharacters(u16 firstTile);
u16 LoadFundsCharacters(u16 firstTile);

/* text/text.c */
s8 LoadYesNoCharacters_Text(u16 base);
s8 LoadDigitAndKatakanaCharacters(u16 base);
s8 LoadPlayerCountCharacters(u16 base);
void DrawTextImmediately(s16 column, s16 row, u16 *tilemap, void *text, u16 palette, u16 style);
void DrawNumber(s16 x, s16 y, u16 *base, u32 n, u16 pal, u16 digitSet);
void DrawNumberFixedTiles(s16 x, s16 y, u16 *base, s32 n, u16 pal);
void ClearTextSkipState(void);
s32 IsTextSkipAllowed(void);
s32 AdvanceTextPosition(struct Task *task, s32 pixels);

/* text/dialogue_display.c */
void SwitchLayersForTopDialogue(void);
void SwitchLayersForBottomDialogue(void);
void SwitchLayersForDialogue(void);
void PauseEvents(void);
void ResumeEvents(void);
s16 AreEventsPaused(void);
void ClearDialogueText(void);
void ClearDialogueTilemap(void);
void ClearDialogueTextArea(u32 address);
void ResetDialogueWindowTilemap(void);

/* text/string_cache.c */
void InitDigitStringCache(void);
void ResetStringCache(s32 baseTile);
void CacheString(u8 *string, s32 style);
void CacheStringList(u8 *strings, s32 style);
s32 RenderStringTiles(u8 *string, s32 destination, s32 style);
s32 AdvanceTextPen(s32 distance);
void PrintCachedString(void *stateArg, s32 tilemap, u16 style);
s32 DrawCachedString(s32 tilemap, u8 *string, s32 tileOffset, s32 style);
void DrawStringTilemap(u16 *dest, s16 tile, s32 count);

/* text/map_dialogue.c */
void ReturnToModeSelectMenu(void);
void ExitMapToModeSelectMenu(void);
void StartExitMapTask(void);
void StartSurrenderDialogue(void);
void SetPlayerSurrendered(u8 player);
void SurrenderActivePlayerAndPause(void);
void SurrenderActivePlayer(void);
void StartAlternateSurrenderDialogue(void);
void StartSaveBattleDialogue(void);
void SaveCurrentBattle(void);
void CopyBytes_MapDialogue(u8 *source, u8 *destination, s32 count);
void ShowDialogueTilemapsOnMap(void);
void QueueSuspendDialogueWindowDisplay(void);
void QueueResumeDialogueWindowDisplay(void);
void StartSaveEvent(void);
void EndSaveEvent(void);
u8 IsSaveEventScript(s32 script);

/* text/font_render.c */
s32 RenderCharacterTiles(u8 character, u16 *tiles, s32 offset, s32 color);

#endif /* TEXT_H */
