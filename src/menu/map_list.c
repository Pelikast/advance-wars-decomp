/*
 * Map selection list: which maps may be selected, how the list is built for a map category or a
 * game mode, and the unused helpers that fill it with fixed ranges of map numbers.
 */

#include "menu.h"
#include "editor.h"
#include "save.h"

#define MAP_LIST_MAX_INDEX 0x31 /* last index of gMapList.mapNumbers */
#define MAP_INFO_MAX_INDEX 0xAF /* last index of gMapInfos */

/* Map category of each game mode, indexed by game mode. */
extern u8 gMapCategoryByGameMode[];

#define REFUSED_MAP_FIRST   0xA7 /* maps 0xA7 to 0xAF are refused outside link play */
#define REFUSED_MAP_LAST    0xAF
#define MAP_NUMBER_96       0x60 /* first map number written by the unused fill functions */
#define MAP_COUNT_96_TO_109 14
#define MAP_COUNT_96_TO_129 34
#define MAP_COUNT_1_TO_95   95

/*
 * Returns 1 if a map may appear in the map list. In link play its player count must match the
 * requested one; otherwise maps 0xA7 to 0xAF are refused, as are unplayable maps in Versus mode.
 */
u8 IsMapSelectable(u16 mapNumber, u16 playerCount)
{
    if (gGameState.linkPlay != 0)
    {
        if (GetMapPlayerCount(mapNumber) == playerCount)
            goto selectable;
        goto notSelectable;
    }
    if ((u16)(mapNumber - REFUSED_MAP_FIRST) <= 8)
    {
notSelectable:
        return 0;
    }
    if (gGameState.gameMode == GAME_MODE_VERSUS && !IsMapPlayable(mapNumber))
        goto notSelectable;
selectable:
    return 1;
}

/*
 * Fills the map list with up to 50 selectable maps of a category, resets the selected position and
 * stores the last index. Returns 1 if at least one map was found, 0 if none or if the category is
 * locked.
 */
u8 BuildMapList(u8 category)
{
    struct MapInfo *mapInfos;
    u8 *entries;
    u32 categoryKey;
    u8 controlledPlayers;
    u8 mapIndex;
    u8 mapCount;

    controlledPlayers = CountControlledPlayers();
    if (gGameState.gameMode == GAME_MODE_WAR_ROOM || gGameState.gameMode == 4
        || ((u8 (*)(u32))IsMapCategoryUnlocked)(category))
    {
        mapCount = 0;
        mapIndex = 0;
        categoryKey = category << 16;
        mapInfos = gMapInfos;
        entries = gMapListEntries;
        for (;;)
        {
            if (mapInfos[mapIndex].category == categoryKey >> 16
                && IsMapSelectable(mapIndex, controlledPlayers))
                entries[mapCount++] = mapIndex;
            if (mapCount <= MAP_LIST_MAX_INDEX)
            {
                mapIndex++;
                if (mapIndex <= MAP_INFO_MAX_INDEX)
                    continue;
            }
            break;
        }
        if (mapCount != 0)
        {
            gMapList.currentIndex = 0;
            gMapList.lastIndex = mapCount - 1;
            return 1;
        }
    }
    return 0;
}

/* Unused: fills the map list with the 14 maps numbered 96 to 109, whatever the game mode. */
void FillMapListWithMaps96To109(void)
{
    s16 i;

    for (i = 0; i < MAP_COUNT_96_TO_109; i++)
        gMapList.mapNumbers[i] = MAP_NUMBER_96 + i;
    gMapList.currentIndex = 0;
    gMapList.lastIndex = MAP_COUNT_96_TO_109 - 1;
}

/* Unused: fills the map list with the 34 maps numbered 96 to 129, but sets the last index to 13. */
void FillMapListWithMaps96To129(void)
{
    s16 i;

    for (i = 0; i < MAP_COUNT_96_TO_129; i++)
        gMapList.mapNumbers[i] = MAP_NUMBER_96 + i;
    gMapList.currentIndex = 0;
    gMapList.lastIndex = 13;
}

/*
 * Unused: writes the map numbers 1 to 95 into the map list, which is more than the 50 entries it
 * normally holds.
 */
void FillMapListWithMaps1To95(void)
{
    s16 i;

    for (i = 0; i < MAP_COUNT_1_TO_95; i++)
        gMapList.mapNumbers[i] = i + 1;
    gMapList.currentIndex = 0;
    gMapList.lastIndex = MAP_COUNT_1_TO_95 - 1;
}

/* Unused: identical copy of the function that fills the map list with maps 1 to 95. */
void FillMapListWithMaps1To95Copy(void)
{
    s16 i;

    for (i = 0; i < MAP_COUNT_1_TO_95; i++)
        gMapList.mapNumbers[i] = i + 1;
    gMapList.currentIndex = 0;
    gMapList.lastIndex = MAP_COUNT_1_TO_95 - 1;
}

/* Builds the map list with the map category that corresponds to a game mode. */
void BuildMapListForGameMode(u8 gameMode)
{
    BuildMapList(gMapCategoryByGameMode[gameMode]);
}
