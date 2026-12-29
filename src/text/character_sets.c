/*
 * Japanese character sets: the two-slot loader state and the functions that request the
 * character lists used by each screen. The tile loader itself is a stub in this version.
 */

#include "text.h"
#include "editor.h"

/* State of the two character slots: characters loaded, their source list and first tile. */
struct CharacterSetsState
{
    u16 characterCounts[2];
    u8 unknown[0x3FC];
    void *sources[2];
    u16 baseTiles[2];
};

extern struct CharacterSetsState gCharacterSetState;

extern u8 gCoNameCharacters;
extern u8 gDesignMapNames;
extern u8 gDigitAndSignCharacters;
extern u8 gEditorMenuCharacters;
extern u8 gFundsCharacters;
extern u8 gKatakanaCharacters;
extern u8 gLoadWordCharacters;
extern u8 gMainMenuCharacters;
extern u8 gMapSelectCharacters;
extern u8 gRuleCharacters;
extern u8 gTerrainNameCharacters;
extern u8 gUnitInfoCharacters;
extern u8 gUnitInfoExtraCharacters;
extern u8 gCampaignCharacters;
extern u8 gArmyNameCharacters1;
extern u8 gArmyNameDigits1;
extern u8 gArmyNameCharacters2;
extern u8 gArmyNameDigits2;
extern u8 gArmyNameCharacters3;
extern u8 gArmyNameDigits3;
extern u8 gArmyNameCharacters4;
extern u8 gArmyNameCharacters5;
extern u8 gArmyNameCharacters6;

/*
 * Emptied function that always returns 0; callers pass a character list, a first tile number, a
 * value, a slot and a mode, and use the result as the next free tile number.
 */
s32 LoadCharacterSetTiles(void)
{
    return 0;
}

/*
 * Asks for a character list to be added to a slot after the characters already counted there
 * (two tiles each); the emptied loader makes it have no effect.
 */
u16 AppendCharactersToSlot(s32 characters, u8 index, u8 plane)
{
    return ((u16 (*)(s32, u16, u8, u8, s32))LoadCharacterSetTiles)(
        characters, gCharacterSetState.baseTiles[index] + gCharacterSetState.characterCounts[index] * 2,
        plane, index, 0);
}

/*
 * Asks for a character list to be added to slot 0 after the characters already counted there;
 * the emptied loader makes it have no effect.
 */
u16 AppendCharacters(s32 characters)
{
    return ((u16 (*)(s32, u16, s32, s32, s32))LoadCharacterSetTiles)(
        characters, gCharacterSetState.baseTiles[0] + gCharacterSetState.characterCounts[0] * 2, 0, 0, 0);
}

/*
 * Resets a character slot, records its character list and first tile number, then calls the
 * emptied loader with mode 0; returns the loader's result, meant as the next free tile number.
 */
u16 LoadCharacterSet(void *characters, u16 base, u16 plane, u16 slot)
{
    gCharacterSetState.characterCounts[slot] = 0;
    gCharacterSetState.sources[slot] = characters;
    gCharacterSetState.baseTiles[slot] = base;
    return ((u16 (*)(void *, u16, u16, u16, s32))LoadCharacterSetTiles)(characters, base, plane, slot, 0);
}

/* Same as LoadCharacterSet, but calls the emptied loader with mode 1. */
u16 LoadCharacterSetAlternate(void *characters, u16 base, u16 plane, u16 slot)
{
    gCharacterSetState.characterCounts[slot] = 0;
    gCharacterSetState.sources[slot] = characters;
    gCharacterSetState.baseTiles[slot] = base;
    return ((u16 (*)(void *, u16, u16, u16, s32))LoadCharacterSetTiles)(characters, base, plane, slot, 1);
}

/*
 * Requests the Japanese characters for yes/no, for the word "load" and for a list that seems to
 * read help, data, whole map, file, which fits the map design menu; unused leftover of the
 * Japanese text system.
 */
u16 LoadEditorMenuCharacters(u16 firstTile)
{
    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    firstTile = LoadCharacterSet(&gLoadWordCharacters, firstTile, 1, 1);
    firstTile = LoadCharacterSet(&gEditorMenuCharacters, firstTile, 0, 0);
    return firstTile;
}

/* Requests the Japanese characters for yes/no and, in both slots, those of the word "load". */
u16 LoadLoadWordCharacters(u16 firstTile)
{
    u8 *characters;

    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    characters = &gLoadWordCharacters;
    firstTile = LoadCharacterSet(characters, firstTile, 1, 1);
    firstTile = LoadCharacterSet(characters, firstTile, 0, 0);
    return firstTile;
}

/*
 * Requests the Japanese characters for yes/no and for the menu screens (digits, then a list that
 * seems to start with "tutorial").
 */
u16 LoadMainMenuCharacters(u16 firstTile)
{
    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    firstTile = LoadCharacterSet(&gMainMenuCharacters, firstTile, 0, 0);
    return firstTile;
}

/*
 * Requests the Japanese characters for yes/no and for the map selection screen (digits, then
 * "start of battle").
 */
u16 LoadMapSelectCharacters(u16 firstTile)
{
    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    firstTile = LoadCharacterSet(&gMapSelectCharacters, firstTile, 0, 0);
    return firstTile;
}

/*
 * Requests the Japanese characters for yes/no and a short list of digits followed by katakana,
 * perhaps the word "campaign".
 */
u16 LoadCampaignCharacters(u16 firstTile)
{
    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    firstTile = LoadCharacterSet(&gCampaignCharacters, firstTile, 0, 0);
    return firstTile;
}

/*
 * Requests the characters for yes/no, digits and signs, the names of the playable design maps
 * among the 12 numbered from 0xA4, and katakana.
 */
s32 LoadMapNameCharacters(u16 firstTile)
{
    s32 result;
    s32 mapIndex;
    u32 mapIdShifted;

    result = firstTile;
    result = ((s32 (*)(void *, s32, s32, s32))LoadCharacterSet)(&gYesNoCharacters, result, 0, 0);
    result = ((s32 (*)(void *, s32, s32, s32))LoadCharacterSet)(&gDigitAndSignCharacters, result, 0, 0);
    mapIndex = 0;
    mapIdShifted = 0xA40000;
    do
    {
        if ((IsMapPlayable(mapIdShifted >> 16) << 24) != 0)
        {
            AppendCharacters((mapIndex << 5) + (s32)&gDesignMapNames);
        }
        mapIdShifted += 0x10000;
        mapIndex++;
    } while (mapIndex <= 11);
    AppendCharacters((s32)&gKatakanaCharacters);
    return result;
}

/* Requests only the Japanese characters for yes and no, at tile number firstTile. */
s8 LoadYesNoCharacters(u16 firstTile)
{
    LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
}

/*
 * Requests the characters for yes/no, digits in slot 1, and a list of digits and katakana that may
 * start with an army name.
 */
u16 LoadArmyNameCharacters1(u16 firstTile)
{
    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    firstTile = LoadCharacterSet(&gArmyNameDigits1, firstTile, 1, 1);
    firstTile = LoadCharacterSet(&gArmyNameCharacters1, firstTile, 0, 0);
    return firstTile;
}

/*
 * Requests the characters for yes/no, digits in slot 1, and a second list of digits and katakana
 * that may start with an army name.
 */
u16 LoadArmyNameCharacters2(u16 firstTile)
{
    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    firstTile = LoadCharacterSet(&gArmyNameDigits2, firstTile, 1, 1);
    firstTile = LoadCharacterSet(&gArmyNameCharacters2, firstTile, 0, 0);
    return firstTile;
}

/*
 * Empty function placed among the character loading functions; called when the map screen is set
 * up or returned to.
 */
void LoadMapCharactersStub(void)
{
}

/*
 * Requests the characters for yes/no, digits in slot 1, and a third list of digits and katakana
 * that may start with an army name.
 */
u16 LoadArmyNameCharacters3(u16 firstTile)
{
    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    firstTile = LoadCharacterSet(&gArmyNameDigits3, firstTile, 1, 1);
    firstTile = LoadCharacterSet(&gArmyNameCharacters3, firstTile, 0, 0);
    return firstTile;
}

/*
 * Requests the characters for yes/no and two lists of digits, a slash and kanji that seem to start
 * with "equipment", probably for unit information.
 */
u16 LoadUnitInfoCharacters(u16 firstTile)
{
    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    firstTile = LoadCharacterSet(&gUnitInfoCharacters, firstTile, 0, 0);
    firstTile = LoadCharacterSet(&gUnitInfoExtraCharacters, firstTile, 1, 1);
    return firstTile;
}

/*
 * Requests the characters for yes/no and a list of digits and katakana that may start with an army
 * name.
 */
u16 LoadArmyNameCharacters4(u16 firstTile)
{
    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    firstTile = LoadCharacterSet(&gArmyNameCharacters4, firstTile, 0, 0);
    return firstTile;
}

/*
 * Requests the characters for yes/no and a longer list of digits and katakana that may start with
 * an army name.
 */
u16 LoadArmyNameCharacters5(u16 firstTile)
{
    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    firstTile = LoadCharacterSet(&gArmyNameCharacters5, firstTile, 0, 0);
    return firstTile;
}

/*
 * Requests the characters for yes/no and a short list of digits and katakana that may start with
 * an army name.
 */
u16 LoadArmyNameCharacters6(u16 firstTile)
{
    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    firstTile = LoadCharacterSet(&gArmyNameCharacters6, firstTile, 0, 0);
    return firstTile;
}

/* Requests the Japanese characters for yes/no and those that write the names of the commanders. */
u16 LoadCoNameCharacters(u16 firstTile)
{
    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    firstTile = LoadCharacterSet(&gCoNameCharacters, firstTile, 0, 0);
    return firstTile;
}

/*
 * Requests the Japanese characters for yes/no and a list of digits, a slash and kanji that seems
 * to start with "plain".
 */
u16 LoadTerrainNameCharacters(u16 firstTile)
{
    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    firstTile = LoadCharacterSet(&gTerrainNameCharacters, firstTile, 0, 0);
    return firstTile;
}

/*
 * Requests the Japanese characters for yes/no and, in both slots, a list of digits and katakana
 * that seems to start with "rule"; used by the rule settings screen.
 */
u16 LoadRuleCharacters(u16 firstTile)
{
    u8 *characters;

    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    characters = &gRuleCharacters;
    firstTile = LoadCharacterSet(characters, firstTile, 1, 1);
    firstTile = LoadCharacterSet(characters, firstTile, 0, 0);
    return firstTile;
}

/*
 * Requests the characters for yes/no and those needed to write amounts of money (digits and the
 * dollar sign).
 */
u16 LoadFundsCharacters(u16 firstTile)
{
    firstTile = LoadCharacterSet(&gYesNoCharacters, firstTile, 0, 0);
    firstTile = LoadCharacterSet(&gFundsCharacters, firstTile, 0, 0);
    return firstTile;
}
