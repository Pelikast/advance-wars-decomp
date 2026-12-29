/*
 * Loading a saved battle: unpacking it, rebuilding and redrawing its map, and the task that
 * loads the saved battle and sets up the map screen and music.
 */

#include "system.h"
#include "co.h"
#include "menu.h"
#include "editor.h"
#include "save.h"

/* Script of the task that loads a saved battle. */
extern u8 gLoadBattleTask;

/*
 * Recomputes the terrain layer of the whole map from its tiles, then sets up the map screen again,
 * redraws the map and loads the window colours of the active player.
 */
void RebuildLoadedMap(void)
{
    s16 i;
    s16 j;

    for (i = 0; i < gMap->height; i++)
    {
        for (j = 0; j < gMap->width; j++)
        {
            gMap->terrain[gMap->rowOffsets[i] + j] = gTileTerrainTypes[gMap->tiles[gMap->rowOffsets[i] + j]];
        }
    }
    InitMapProperties();
    InitMapScreen();
    RedrawMap();
    LoadWindowPalette(gActivePlayer);
}

/* Unpacks the battle held in the save buffer, then rebuilds and redraws its map. */
void RestoreBattleFromSaveBuffer(void)
{
    UnpackBattleSave();
    RebuildLoadedMap();
}

/*
 * Step of the battle loading task: loads the saved battle whose slot is kept in the task, sets up
 * the map screen and its callbacks, and plays the music of the active player's CO.
 */
void LoadBattleAndShowMap(struct Task *task)
{
    ResetMatchState();
    LoadBattle(task->work.loadBattle.saveSlot);
    RestoreTurnStateAfterLoad();
    InitMapScreen();
    SetMapScreenCallbacks();
    PlayPlayerCoMusic(gActivePlayer);
}

/* Empty function with no known caller. */
void Unused_BattleSave(void)
{
}

/* Starts the task that loads a saved battle and shows its map. */
void StartLoadBattleTask(u16 saveSlot)
{
    struct Task *task = CreateTask(&gLoadBattleTask, 0);

    task->work.loadBattle.saveSlot = saveSlot;
}
