/*
 * Save data: player progress, campaign mission ranks, War Room records, battle saves and
 * the conversion between the game state and the save buffers.
 */

#include "system.h"
#include "text.h"
#include "menu.h"
#include "editor.h"
#include "save.h"
#include "lib.h"

#define PROGRESS_SAVED_FLAG_OFFSET       0x1D3
#define PROGRESS_ANIMATION_OPTION_OFFSET 0x1A
#define CAMPAIGN_RANK_TABLE_A_OFFSET     0xB0
#define CAMPAIGN_RANK_TABLE_B_OFFSET     0x138

#define CAMPAIGN_MISSION_COUNT    0x22
#define FIELD_TRAINING_RANK_COUNT 0x0E
#define WAR_ROOM_MAP_COUNT        0x14
#define WAR_ROOM_RECORD_COUNT     5
#define WAR_ROOM_RECORD_SIZE      8

#define PROGRESS_DATA_SIZE            0x1D4
#define PROGRESS_PACK_PROGRESS_OFFSET 0x320
#define PROGRESS_FLAGS_OFFSET         0x4F4
#define PROGRESS_PACK_SIZE            0x518

#define BATTLE_SAVE_SIZE 0xF38

#define ARMY_COUNT           4
#define UNITS_PER_ARMY       64
#define SAVED_UNITS_PER_ARMY 51   /* the last places of each army are not saved */
#define PLAYER_ENTRY_COUNT   5    /* entry 0 = neutral */
#define SAVED_PLAYERS_OFFSET 0x14 /* place of the players in the battle save */
#define EVENT_COUNT          10
#define ACTION_RULE_COUNT    16
#define TILE_CHANGES_END     0xFFFF

#define FIRST_DESIGNED_MAP 0xA4
#define LAST_DESIGNED_MAP  0xAF

struct PlayerName
{
    u8 value[8];
};

struct WarRoomRecordPair
{
    u32 words[2];
};

struct ProgressFlagsData
{
    u32 words[9];
};

/* The units of the four armies in play, one army after the other. */
struct UnitTable
{
    struct Unit units[ARMY_COUNT * UNITS_PER_ARMY];
};
#define UNIT_TABLE ((struct UnitTable *)gUnitData)

/* The two campaign rank tables of the player progress. */
struct PlayerProgress
{
    u8 filler00[0xB0];
    u8 ranksA[0x88];
    u8 ranksB[0x100];
};

/* The campaign progress and the fields written by a battle restore. */
struct PlayerProgressData
{
    u8 filler00[0x10];
    u32 unk10;
    u32 unk14;
    u8 filler18[8];
    u8 campaignMission;
    u8 campaignRun;
    u8 filler22[2];
    u32 campaignResults[35];
    u8 fillerB0[0x111];
    u8 unk1C1;
};

/* The 16-bit animation option at 0x1A of the player progress. */
struct PlayerProgressAnimation
{
    u8 filler[0x1A];
    u16 animationOption;
};

/* The 12 bytes the save keeps of the weather state. */
struct WeatherStateCopy
{
    u32 a;
    u32 b;
    u32 c;
};

/* The 12 bytes the save keeps of the version text. */
struct VersionTextCopy
{
    u32 a;
    u32 b;
    u32 c;
};

/* Two consecutive words of a dialogue or action rule record. */
struct DialogueRecord8
{
    u32 word1;
    u32 word2;
};

/* Complete view of the battle save buffer with each part typed as it is used. */
struct BattleSaveView
{
    u16 day;
    u16 activePlayer;
    struct CellPosition cursor;
    struct WeatherStateCopy weatherState;
    struct Player players[5];
    struct GameState gameState;
    struct Unit units[ARMY_COUNT * SAVED_UNITS_PER_ARMY];
    struct Event events[10];
    u16 eventsPaused;
    s16 eventKeyOverride;
    s32 eventTriggered[10];
    u8 dialogueSettings[8];
    struct ActionRule actionRules[16];
    u8 defaultActionRule[8];
    u32 dialogueWindowDrawFunction;
    u32 unitMoveEndFunction;
    u32 randomState;
    u8 resumeTurnState;
    u16 mapWidth;
    u16 mapHeight;
    s16 scrollX;
    s16 scrollY;
    u16 scrollState;
    struct SavedTileChange tileChanges[92];
    struct VersionTextCopy saveVersionText;
};

/* The packed preview form: size and tiles only, with the tile array at offset 4. */
struct PreviewMap
{
    u16 width;
    u16 height;
    u16 tiles[1];
};

extern u8 gBattleSaveFlagSlot1;
extern u8 gBattleSaveFlagSlot2;
extern u8 gBattleSaveFlagSlot3;
extern u8 gBattleSaveFlagSlot4;

extern u8 gDefaultPlayerName[];
extern struct VersionTextCopy gSaveVersionText;
extern s32 gCampaignProgressBackup[2];
extern u8 gCampaignFlags[4];

extern struct Player gPlayerData[];

/*
 * Sets to 1 the progress byte at 0x1D3, which is 0 in new progress data; called before every save
 * or delete operation.
 */
void MarkProgressSaved(void)
{
    u8 *progress = gPlayerProgress;

    if (progress[PROGRESS_SAVED_FLAG_OFFSET] == 0)
    {
        progress[PROGRESS_SAVED_FLAG_OFFSET] = (u8)(progress[PROGRESS_SAVED_FLAG_OFFSET] + 1);
    }
}

/*
 * Turns CO numbers 1, 2 and 4, very likely the three playable campaign COs, into column 0, 1 or 2
 * of the mission rank tables; returns -1 for any other CO.
 */
s32 GetCampaignCoRankIndex(s32 co)
{
    switch (co)
    {
    case 1:
        return 0;
    case 2:
        return 1;
    case 4:
        return 2;
    default:
        return -1;
    }
}

/*
 * Returns the best result, very likely the rank, stored for mission and CO (1, 2 or 4) in the
 * first or second campaign table; -1 if none.
 */
s32 GetCampaignMissionRank(s32 mission, s32 co, s32 table)
{
    s32 coIndex = GetCampaignCoRankIndex(co);

    if (coIndex == -1)
        return coIndex;

    switch (table)
    {
    case 0:
    default:
        return (s8)((struct PlayerProgress *)gPlayerProgress)->ranksA[coIndex + mission * 4];
    case 1:
        return (s8)((struct PlayerProgress *)gPlayerProgress)->ranksB[coIndex + mission * 4];
    }
}

/*
 * Stores result, very likely the rank, for mission and CO in campaign table 0 or 1 if it beats the
 * stored one; -1 always erases the result.
 */
void SetCampaignMissionRank(s32 mission, s32 co, s32 rank, s32 table)
{
    s32 coIndex = GetCampaignCoRankIndex(co);

    if (coIndex == -1)
        return;

    switch (table)
    {
    case 0:
    default:
        if (rank != -1
            && rank <= (s32)(s8)((struct PlayerProgress *)gPlayerProgress)->ranksA[coIndex + mission * 4])
            return;
        ((struct PlayerProgress *)gPlayerProgress)->ranksA[coIndex + mission * 4] = (u8)rank;
        break;
    case 1:
        if (rank != -1
            && rank <= (s32)(s8)((struct PlayerProgress *)gPlayerProgress)->ranksB[coIndex + mission * 4])
            return;
        ((struct PlayerProgress *)gPlayerProgress)->ranksB[coIndex + mission * 4] = (u8)rank;
        break;
    }
}

/*
 * Resets the player's progress to that of a new game: default name "Advance", campaign values,
 * mission ranks, Field Training ranks, War Room records, battle save flags and unlocks.
 */
void InitProgressData(void)
{
    u8 i, j;

    *(struct PlayerName *)gPlayerProgress = *(struct PlayerName *)gDefaultPlayerName;
    gPlayerProgress[0x1E] = 0xC;
    gPlayerProgress[0x1F] = 0;
    gPlayerProgress[0x20] = 0;
    *(s32 *)(gPlayerProgress + 0x10) = 0;
    *(s32 *)(gPlayerProgress + 0x14) = 0;
    *(u16 *)(gPlayerProgress + 0xAC) = 0;
    *(u16 *)(gPlayerProgress + 0xAE) = 0;
    gPlayerProgress[0x1D] = 0;
    gPlayerProgress[0x1C0] = 0;
    gPlayerProgress[0x1C1] = 0;
    gPlayerProgress[0x1C2] = 0;
    gPlayerProgress[0x1C3] = 0;
    gPlayerProgress[0x1C] = 0;
    *(u16 *)(gPlayerProgress + 0x18) = 9;
    *(u16 *)(gPlayerProgress + PROGRESS_ANIMATION_OPTION_OFFSET) = 1;
    gPlayerProgress[0x21] = 0;
    gPlayerProgress[0x24] = 0;
    *(u32 *)(gPlayerProgress + 0x24) &= 0xFFF000FF;

    for (i = 0; i < CAMPAIGN_MISSION_COUNT; i++)
    {
        SetCampaignMissionRank(i, 1, -1, 0);
        SetCampaignMissionRank(i, 2, -1, 0);
        SetCampaignMissionRank(i, 4, -1, 0);
        SetCampaignMissionRank(i, 1, -1, 1);
        SetCampaignMissionRank(i, 2, -1, 1);
        SetCampaignMissionRank(i, 4, -1, 1);
    }

    for (i = 0; i < FIELD_TRAINING_RANK_COUNT; i++)
        gFieldTrainingRanks[i] |= 0xFF;

    for (i = 0; i < WAR_ROOM_MAP_COUNT; i++)
    {
        for (j = 0; j < WAR_ROOM_RECORD_COUNT; j++)
        {
            gWarRoomRecords[i].places[j].days = 0;
            gWarRoomRecords[i].places[j].score = 0;
            gWarRoomRecords[i].places[j].co = 0;
        }
    }

    InitUnlockFlags();
    gPlayerProgress[PROGRESS_SAVED_FLAG_OFFSET] = 0;
}

/*
 * Copies the War Room records, the player's progress and the unlock flags to buffer for saving;
 * returns the size, 0x518.
 */
s32 PackProgressData(u8 *buffer)
{
    u8 i;
    u8 j;
    u32 offset;

    for (i = 0; i < WAR_ROOM_MAP_COUNT; i++)
    {
        for (j = 0; j < WAR_ROOM_RECORD_COUNT; j++)
        {
            offset = j * WAR_ROOM_RECORD_SIZE + (i * WAR_ROOM_RECORD_COUNT * WAR_ROOM_RECORD_SIZE);
            *(struct WarRoomRecordPair *)(buffer + offset) =
                *(struct WarRoomRecordPair *)((u8 *)gWarRoomRecords + offset);
        }
    }
    CopyMemory_StringMemory(buffer + PROGRESS_PACK_PROGRESS_OFFSET, gPlayerProgress, PROGRESS_DATA_SIZE);
    *(struct ProgressFlagsData *)(buffer + PROGRESS_FLAGS_OFFSET) =
        *(struct ProgressFlagsData *)&gProgressFlags;
    return PROGRESS_PACK_SIZE;
}

/*
 * Restores the War Room records, the player's progress and the unlock flags from buffer, putting
 * the animation option back to 1 if it is above 3; returns the size, 0x518.
 */
s32 UnpackProgressData(u8 *buffer)
{
    u8 i;
    u8 j;
    u32 offset;

    for (i = 0; i < WAR_ROOM_MAP_COUNT; i++)
    {
        for (j = 0; j < WAR_ROOM_RECORD_COUNT; j++)
        {
            offset = j * WAR_ROOM_RECORD_SIZE + (i * WAR_ROOM_RECORD_COUNT * WAR_ROOM_RECORD_SIZE);
            *(struct WarRoomRecordPair *)((u8 *)gWarRoomRecords + offset) =
                *(struct WarRoomRecordPair *)(buffer + offset);
        }
    }
    CopyMemory_StringMemory(gPlayerProgress, buffer + PROGRESS_PACK_PROGRESS_OFFSET, PROGRESS_DATA_SIZE);
    if ((u32) * (u16 *)(gPlayerProgress + PROGRESS_ANIMATION_OPTION_OFFSET) > 3U)
    {
        *(u16 *)(gPlayerProgress + PROGRESS_ANIMATION_OPTION_OFFSET) = 1;
    }
    *(struct ProgressFlagsData *)&gProgressFlags =
        *(struct ProgressFlagsData *)(buffer + PROGRESS_FLAGS_OFFSET);
    return PROGRESS_PACK_SIZE;
}

/*
 * Deletes the saved battle of slot (nothing if 0) and, in Campaign mode, also backs up two
 * campaign progress values.
 */
void DeleteBattleSave(u8 slotArg)
{
    u8 slot = slotArg;

    if (slot != 0)
    {
        MarkProgressSaved();
        DeleteSaveFile(slot);
        if (gGameState.gameMode == GAME_MODE_CAMPAIGN)
        {
            BackupCampaignProgress();
        }
    }
}

/* Returns the address of the state byte of battle save slot (1 to 4). */
u8 *GetBattleSaveFlagPointer(s8 slotNumber)
{
    s32 slot = slotNumber;

    switch (slot)
    {
    case 1:
        return &gBattleSaveFlagSlot1;
    case 2:
        return &gBattleSaveFlagSlot2;
    case 3:
        return &gBattleSaveFlagSlot3;
    case 4:
        return &gBattleSaveFlagSlot4;
    }
    return (u8 *)slot;
}

/* Returns the state byte of battle save slot (1 to 4); it is 0 before the first save. */
s8 GetBattleSaveFlag(s8 slot)
{
    return (s8)*GetBattleSaveFlagPointer(slot);
}

/* Sets the state byte of battle save slot (1 to 4) to value. */
void SetBattleSaveFlag(s8 slot, u8 value)
{
    *GetBattleSaveFlagPointer(slot) = value;
}

/*
 * Returns the battle save slot (1 to 4) of game mode (0 to 3, among them Field Training, Campaign
 * and War Room); -1 for any other mode.
 */
s32 GetBattleSaveSlot(u32 gameMode)
{
    u8 mode = gameMode;

    switch (mode)
    {
    case 0:
        return 1;
    case 1:
        return 2;
    case 2:
        return 3;
    case 3:
        return 4;
    default:
        return -1;
    }
}

/*
 * Saves the battle in progress to slot, unless link play forbids it, also storing the map if it is
 * a designed one; resumeTurnState chooses the turn state in which the battle resumes.
 */
void SaveBattle(u16 slotArg, u8 resumeTurnState)
{
    struct GameState *state;
    s32 slotByte;
    u32 shiftedSlot;
    u16 slot = slotArg;

    if (slot != 0)
    {
        state = &gGameState;
        if (state->linkPlay == 0)
        {
            MarkProgressSaved();
            shiftedSlot = ((u32)slot) << 0x18;
            slotByte = (s8)(shiftedSlot >> 0x18);
            if ((GetBattleSaveFlag(slotByte) << 0x18) == 0)
            {
                SetBattleSaveFlag(slotByte, 1);
            }
            if ((u32)(u8)(state->mapNumber + 0x5C) <= 0xBU)
            {
                SaveDesignMap(3, (s32)gMap->name, 1);
            }
            PackBattleSave(resumeTurnState);
            WriteSaveFile((u8)(shiftedSlot >> 0x18), (s32)&gSaveBuffer, BATTLE_SAVE_SIZE);
            if (state->gameMode == GAME_MODE_CAMPAIGN)
            {
                BackupCampaignProgress();
            }
        }
    }
}

/*
 * Loads the saved battle of the given slot and restores the game from it, including the stored map
 * if it is a designed one, then rebuilds the map screen.
 */
void LoadBattle(u16 slotArg)
{
    u16 slot = slotArg;

    if (slot != 0)
    {
        ((s32 (*)(u8, void *))LoadSaveFile)((u8)slot, &gSaveBuffer);
        UnpackBattleSave();
        if ((u32)(u8)(gGameState.mapNumber + 0x5C) <= 0xBU)
        {
            LoadDesignMapTiles(3, (s32)gMap->name);
        }
        RebuildLoadedMap();
    }
}

/*
 * Returns 1 if the slot holds a usable saved battle whose version text matches this build of the
 * game, otherwise 0.
 */
s32 IsBattleSaveValid(u16 slotArg)
{
    u16 slot = slotArg;
    struct SaveBuffer *buffer = &gSaveBuffer;
    u8 slotByte;

    if (slot != 0)
    {
        slotByte = (u8)slot;
        if (CheckSaveFile(slotByte) == 0)
        {
            ((s32 (*)(u8, void *))LoadSaveFile)(slotByte, buffer);
            if (CompareStrings(buffer->contents.battle.saveVersionText, (u8 *)&gSaveVersionText) == 0)
                return 1;
        }
    }
    return 0;
}

/*
 * Writes the player's progress, records and unlocks to the main save file (number 0), then
 * refreshes the list of designed maps.
 */
void SaveProgress(void)
{
    MarkProgressSaved();
    WriteSaveFile(0, (s32)&gSaveBuffer, PackProgressData(&gSaveBuffer));
    RefreshDesignMapList();
}

/*
 * Reads the main save file (number 0) and, if it is good, restores the player's progress, records
 * and unlocks from it.
 */
void LoadProgress(void)
{
    if (((s32 (*)(s32, void *))LoadSaveFile)(0, &gSaveBuffer) == 0)
    {
        UnpackProgressData(&gSaveBuffer);
    }
}

/*
 * Returns 1 if the progress byte at 0x1D3 is still 0, meaning that nothing has been saved yet,
 * otherwise 0; used through tables of functions.
 */
s32 IsProgressNeverSaved(void)
{
    if (gPlayerProgress[PROGRESS_SAVED_FLAG_OFFSET] != 0)
        return 0;
    return 1;
}

/*
 * Keeps a copy of the two progress values at 0x10 and 0x14 (the second is the points total) so
 * that they can be restored later.
 */
void BackupCampaignProgress(void)
{
    s32 *backup = &gCampaignProgressBackup;
    u8 *progress = gPlayerProgress;

    backup[0] = *(s32 *)(progress + 0x10);
    backup[1] = *(s32 *)(progress + 0x14);
}

/*
 * Puts campaign progress (mission, campaign number, flags) back to its last saved state from the
 * main save file, and the values at 0x10 and 0x14 from their backup copy.
 */
void RestoreCampaignProgress(void)
{
    s32 i;
    struct MainSave *save = &gSaveBuffer.contents.mainSave;

    if (((s32 (*)(u8, void *))LoadSaveFile)(0, save) == 0)
    {
        for (i = 0; i < 4; i++)
            gCampaignFlags[i] = save->campaignFlags[i];
        for (i = 0; i < 35; i++)
            ((struct PlayerProgressData *)gPlayerProgress)->campaignResults[i] = save->campaignResults[i];
        gPlayerProgress[0x20] = save->campaignMission;
        gPlayerProgress[0x21] = save->campaignRun;
        *(s32 *)(gPlayerProgress + 0x10) = gCampaignProgressBackup[0];
        *(s32 *)(gPlayerProgress + 0x14) = gCampaignProgressBackup[1];
        gPlayerProgress[0x1C1] = save->unk4E1;
    }
}

/*
 * Fills the save buffer with the battle in progress: day, active player, cursor, weather, game
 * state, events, players, units, version text and, for built-in maps, the map tiles that differ
 * from the original; resumeTurnState chooses the turn state on resuming.
 */
void PackBattleSave(u8 resumeTurnState)
{
    struct BattleSaveView *save = (struct BattleSaveView *)&gSaveBuffer;
    s16 i;
    s16 j;
    s16 k;

    if (resumeTurnState)
        save->resumeTurnState = 1;
    else
        save->resumeTurnState = 0;
    save->randomState = gRandomState;
    save->cursor = gCursorPosition;
    save->day = gCurrentDay;
    save->activePlayer = gActivePlayer;
    CopyMemory_StringMemory((u8 *)&save->gameState, (u8 *)&gGameState, sizeof(struct GameState));
    save->weatherState = *(struct WeatherStateCopy *)&gWeatherState;
    for (i = 0; i < EVENT_COUNT; i++)
    {
        if (IsSaveEventScript((s32)gActiveEvents[i].script))
            save->events[i].script = 0;
        else
            save->events[i] = gActiveEvents[i];
    }
    for (i = 0; i < EVENT_COUNT; i++)
        save->eventTriggered[i] = gEventTriggered[i];
    save->eventsPaused = gEventsPaused;
    save->eventKeyOverride = gEventKeyOverride;
    *(struct DialogueRecord8 *)save->dialogueSettings = *(struct DialogueRecord8 *)&gDialogueSettings;
    for (i = 0; i < 45; i++)
        ; /* does nothing, needed to match */
    for (i = 0; i < ACTION_RULE_COUNT; i++)
        save->actionRules[i] = gActionRules[i];
    *(struct DialogueRecord8 *)save->defaultActionRule = *(struct DialogueRecord8 *)&gDefaultActionRule;
    save->dialogueWindowDrawFunction = (u32)gDialogueWindowDrawFunction;
    save->unitMoveEndFunction = (u32)gUnitMoveEndFunction;
    save->mapWidth = gMap->width;
    save->mapHeight = gMap->height;
    save->scrollX = gMap->scrollX;
    save->scrollY = gMap->scrollY;
    save->scrollState = gMap->scrollState;
    if (gGameState.mapNumber < FIRST_DESIGNED_MAP || gGameState.mapNumber > LAST_DESIGNED_MAP)
    {
        LoadPreviewMap(gGameState.mapNumber);
        i = 0;
        for (k = 0; k < gMap->width; k++)
        {
            for (j = 0; j < gMap->height; j++)
            {
                if (gMap->tiles[gMap->rowOffsets[j] + k]
                    != ((struct PreviewMap *)gPreviewMap)->tiles[gMap->rowOffsets[j] + k])
                {
                    save->tileChanges[i].tile = gMap->tiles[gMap->rowOffsets[j] + k];
                    save->tileChanges[i].x = k;
                    save->tileChanges[i].y = j;
                    i++;
                }
            }
        }
        save->tileChanges[i].tile = TILE_CHANGES_END;
        FreePreviewMap();
    }
    for (i = 0; i < PLAYER_ENTRY_COUNT; i++)
    {
        /* address of save->players[i] in two steps: needed to match */
        u8 *savedPlayer = (u8 *)save + i * sizeof(struct Player);
        u8 *player = (u8 *)&gPlayerData[i];

        CopyMemory_StringMemory(savedPlayer + SAVED_PLAYERS_OFFSET, player, sizeof(struct Player));
    }
    for (i = 0; i < ARMY_COUNT; i++)
    {
        for (j = 0; j < SAVED_UNITS_PER_ARMY; j++)
            save->units[i * SAVED_UNITS_PER_ARMY + j] = UNIT_TABLE->units[i * UNITS_PER_ARMY + j];
    }
    save->saveVersionText = gSaveVersionText;
}

/*
 * Restores the battle from the save buffer: day, active player, weather, game state, events,
 * players, units, scrolling and, for built-in maps, the map name, player count and original tiles
 * with the saved changes applied.
 */
void UnpackBattleSave(void)
{
    s16 i, j, x, y;
    struct BattleSaveView *save = (struct BattleSaveView *)&gSaveBuffer;

    if (save->resumeTurnState != 0)
        gTurnState = 11;
    else
        gTurnState = 10;

    gRandomState = save->randomState;
    gCursorPosition = save->cursor;
    gCurrentDay = save->day;
    gActivePlayer = save->activePlayer;
    gActivePlayerOwnerBits = save->activePlayer << 5;
    gActiveArmyUnitBase = (*(vu16 *)&gActivePlayer - 1) << 6;
    gMovementPlayer = save->activePlayer;
    CopyMemory_StringMemory((u8 *)&gGameState, (u8 *)&save->gameState, sizeof(struct GameState));
    *(struct WeatherStateCopy *)&gWeatherState = save->weatherState;
    ((struct PlayerProgressAnimation *)gPlayerProgress)->animationOption = gGameState.animationOption;

    for (i = 0; i < EVENT_COUNT; i++)
        gActiveEvents[i] = save->events[i];
    for (i = 0; i < EVENT_COUNT; i++)
        gEventTriggered[i] = save->eventTriggered[i];
    gEventsPaused = save->eventsPaused;
    gEventKeyOverride = save->eventKeyOverride;
    *(struct DialogueRecord8 *)&gDialogueSettings = *(struct DialogueRecord8 *)save->dialogueSettings;
    for (i = 0; i < ACTION_RULE_COUNT; i++)
        gActionRules[i] = save->actionRules[i];
    *(struct DialogueRecord8 *)&gDefaultActionRule = *(struct DialogueRecord8 *)save->defaultActionRule;
    gDialogueWindowDrawFunction = save->dialogueWindowDrawFunction;
    gUnitMoveEndFunction = save->unitMoveEndFunction;

    gMap->width = save->mapWidth;
    gMap->height = save->mapHeight;
    gMap->scrollX = save->scrollX;
    gMap->scrollY = save->scrollY;
    gMap->scrollCellX = (s16)gMap->scrollX / 16;
    gMap->scrollCellY = (s16)gMap->scrollY / 16;
    gMap->previousScrollX = gMap->scrollX;
    gMap->previousScrollY = gMap->scrollY;
    gMap->scrollState = save->scrollState;

    if (gGameState.mapNumber < FIRST_DESIGNED_MAP || gGameState.mapNumber > LAST_DESIGNED_MAP)
    {
        gMap->playerCount = GetMapPlayerCount(gGameState.mapNumber);
        CopyString(gMap->name, GetMapName(gGameState.mapNumber));
        LoadPreviewMap(gGameState.mapNumber);
        InitMapRowOffsets();
        for (x = 0; x < gMap->width; x++)
        {
            for (y = 0; y < gMap->height; y++)
            {
                gMap->tiles[gMap->rowOffsets[y] + x] =
                    ((struct PreviewMap *)gPreviewMap)->tiles[gMap->rowOffsets[y] + x];
            }
        }
        FreePreviewMap();
        if (gGameState.mapNumber < FIRST_DESIGNED_MAP || gGameState.mapNumber > LAST_DESIGNED_MAP)
        {
            for (i = 0; save->tileChanges[i].tile != TILE_CHANGES_END; i++)
            {
                gMap->tiles[gMap->rowOffsets[save->tileChanges[i].y] + save->tileChanges[i].x] =
                    save->tileChanges[i].tile;
            }
        }
    }

    for (i = 0; i < PLAYER_ENTRY_COUNT; i++)
    {
        struct Player *players = gPlayerData;

        /* address of save->players[i] in two steps: needed to match */
        CopyMemory_StringMemory((u8 *)&players[i],
                                (u8 *)save + i * sizeof(struct Player) + SAVED_PLAYERS_OFFSET,
                                sizeof(struct Player));
    }

    for (i = 0; i < ARMY_COUNT; i++)
    {
        for (j = 0; j < SAVED_UNITS_PER_ARMY; j++)
            UNIT_TABLE->units[i * UNITS_PER_ARMY + j] = save->units[i * SAVED_UNITS_PER_ARMY + j];
    }
}
