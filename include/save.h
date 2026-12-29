#ifndef SAVE_H
#define SAVE_H

/* Save data. */

#include "constants.h"
#include "ai.h"
#include "campaign.h"
#include "map.h"
#include "turn.h"
#include "versus.h"

struct CellPosition;
struct Event;
struct GameState;
struct Player;
struct Task;
struct Unit;

/* One map cell whose tile differs from the original map */
struct SavedTileChange
{
    /* 0x00 */ u8 x; /* map cell */
    /* 0x01 */ u8 y; /* map cell */
    /* 0x02 */ u16 tile; /* map tile number, 0xFFFF = end of the list */
};

/* Battle in progress */
struct BattleSave
{
    /* 0x00 */ u16 day;
    /* 0x02 */ u16 activePlayer;
    /* 0x04 */ struct CellPosition cursor;
    /* 0x08 */ u8 weatherState[0xC]; /* copy of gWeatherState, which may be shorter */
    /* 0x14 */ struct Player players[5]; /* entry 0 = neutral */
    /* 0x21c */ struct GameState gameState;
    /* 0x264 */ struct Unit units[4][51]; /* only the first 51 of the 64 places of each army are saved */
    /* 0xbf4 */ struct Event events[10];
    /* 0xce4 */ u16 eventsPaused;
    /* 0xce6 */ s16 eventKeyOverride;
    /* 0xce8 */ s32 eventTriggered[10];
    /* 0xd10 */ u8 dialogueSettings[8]; /* copy of gDialogueSettings */
    /* 0xd18 */ u8 actionRules[16][8]; /* copy of gActionRules, 8 bytes each */
    /* 0xd98 */ u8 defaultActionRule[8]; /* copy of gDefaultActionRule */
    /* 0xda0 */ void (*dialogueWindowDrawFunction)();
    /* 0xda4 */ void (*unitMoveEndFunction)();
    /* 0xda8 */ u32 randomState;
    /* 0xdac */ u8 resumeTurnState; /* turn state on resuming: 0 = state 10, 1 = state 11 */
    /* 0xdad */ u8 fillerDAD[1];
    /* 0xdae */ u16 mapWidth; /* cells */
    /* 0xdb0 */ u16 mapHeight; /* cells */
    /* 0xdb2 */ s16 scrollX; /* pixels */
    /* 0xdb4 */ s16 scrollY; /* pixels */
    /* 0xdb6 */ u16 scrollState; /* copy of scrollState of struct MapData */
    /* 0xdb8 */ struct SavedTileChange tileChanges[92]; /* built-in maps only */
    /* 0xf28 */ u8 saveVersionText[4]; /* start of the version text, its full length is not known */
};

/* Packed map: design map slot, or original layout of a map; a preview uses only the size and the tiles */
struct DesignMap
{
    /* 0x00 */ u16 width; /* cells */
    /* 0x02 */ u16 height; /* cells */
    /* 0x04 */ u16 tiles[600]; /* map tile numbers, row after row without gaps; 30 x 20 cells for a design map */
    /* 0x4b4 */ u8 name[0x10];
    /* 0x4c4 */ u8 unk4C4; /* 0 when the map is packed */
    /* 0x4c5 */ u8 playerCount; /* number of HQs, or 0 when the caller does not ask for it */
    /* 0x4c6 */ u8 playerArmies[5]; /* by player number 1 to 4 */
    /* 0x4cb */ u8 propertyCount; /* properties of the map, neutral ones included */
    /* 0x4cc */ u8 largestPropertyCount; /* properties of the owner that has the most, neutral included, plus 1 */
    /* 0x4cd */ u8 units[600]; /* one per cell: low 6 bits = unit type, high 2 bits = army, 0 = no unit */
};

/* Main save file; only the parts read when the campaign progress is restored are known */
struct MainSave
{
    /* 0x00 */ u8 filler000[0x340];
    /* 0x340 */ u8 campaignMission; /* goes to +0x20 of gPlayerProgress */
    /* 0x341 */ u8 campaignRun; /* index in the best campaign scores, goes to +0x21 of gPlayerProgress */
    /* 0x342 */ u8 filler342[2];
    /* 0x344 */ u32 campaignResults[35]; /* one entry per mission (number, days, score), goes to +0x24 of gPlayerProgress */
    /* 0x3d0 */ u8 filler3D0[0x111];
    /* 0x4e1 */ u8 unk4E1; /* goes to +0x1C1 of gPlayerProgress */
    /* 0x4e2 */ u8 filler4E2[0x2F];
    /* 0x511 */ u8 campaignFlags[4];
};

/* The contents depend on the kind of save */
union SaveContents
{
    struct BattleSave battle;
    struct DesignMap designMap;
    struct MainSave mainSave;
};

struct SaveBuffer
{
    /* 0x00 */ union SaveContents contents; /* battle, packed map or main save file */
};

/* Every field is a bit array: flag n is bit (n & 7) of byte (n >> 3) */
struct ProgressFlags
{
    /* 0x00 */ u8 unlockedMapCategories[3]; /* probably map categories, flags 0 to 8 */
    /* 0x03 */ u8 ownedMaps[0x17]; /* by map number */
    /* 0x1a */ u8 unlockedCos[3]; /* by CO number */
    /* 0x1d */ u8 campaignFlags[4]; /* read to choose the next mission */
    /* 0x21 */ u8 unlockFlags[3]; /* other unlock flags */
};

/*
 * State of the 16 sectors of the save flash memory (0x50 bytes): one table of 16 bytes for each kind of
 * information, indexed by sector number.
 */
struct SaveSectorTable
{
    /* 0x00 */ u8 owners[16]; /* save file number owning the sector, 0 = main file, 0xFF = free */
    /* 0x10 */ u8 pendingOwners[16]; /* owners being prepared, same values as owners */
    /* 0x20 */ u8 statusFlags[16]; /* 4 = erased, 8 = probably to be kept, 0x10 = probably part of the save file copy last found */
    /* 0x30 */ u8 partNumbers[16]; /* which part of the save file the sector holds */
    /* 0x40 */ u8 endMarks[16]; /* last byte of the sector */
};

/*
 * One 4 KB sector of the save flash memory, as assembled or read back in RAM: header with checksum and save
 * number, write counts of all the sectors, a piece of a save file, owners of the sectors and end mark; also
 * seen as plain bytes for the checksum and the copies.
 */
struct SaveSectorFields
{
    /* 0x00 */ u32 magic; /* always 0x73726177 */
    /* 0x04 */ u8 startMark; /* 0x55 or 0xAA, always the opposite of endMark */
    /* 0x05 */ u8 version; /* save format version, must be 9 */
    /* 0x06 */ u8 checksum; /* 8-bit sum of the bytes of the sector */
    /* 0x07 */ u8 inverseChecksum; /* bitwise inverse of checksum */
    /* 0x08 */ u32 saveNumber; /* goes up with each save, the highest is the newest */
    /* 0x0c */ u8 part; /* which part of the save file is stored here; high 4 bits are 0 in the sector whose owners table is used when loading */
    /* 0x0d */ u8 fileNumber; /* save file the sector belongs to, 0 = main file */
    /* 0x0e */ u16 dataOffset; /* place of the data in the save buffer, in bytes */
    /* 0x10 */ u32 writeCounts[16]; /* number of writes of each of the 16 sectors, used to spread wear */
    /* 0x50 */ u16 dataLength; /* bytes used in data */
    /* 0x52 */ u8 data[0xF9D]; /* piece of the save file */
    /* 0xfef */ u8 owners[16]; /* save file stored in each of the 16 sectors, 0xFF = free */
    /* 0xfff */ u8 endMark; /* 0xAA when startMark is 0x55, 0x55 when it is 0xAA */
};

/* The same 4 KB, by field or byte by byte */
union SaveSectorContent
{
    struct SaveSectorFields fields;
    u8 bytes[0x1000]; /* whole sector, for the checksum, the writing and the verification */
};

struct SaveSector
{
    /* 0x00 */ union SaveSectorContent content; /* fields or plain bytes */
};

/*
 * Counters of the 16 sectors of the save flash memory (0x80 bytes): save number held by each sector, then
 * number of writes of each sector.
 */
struct SaveSectorCounters
{
    /* 0x00 */ u32 saveNumbers[16]; /* save number of each sector, 0 = none; the highest is the newest */
    /* 0x40 */ u32 writeCounts[16]; /* number of writes of each sector, used to spread wear */
};

/*
 * Copy of two values of the player progress (8 bytes), kept so that they can be put back when the campaign
 * progress is restored.
 */
struct CampaignProgressBackup
{
    /* 0x00 */ s32 unk00; /* copy of the value at 0x10 of the player progress */
    /* 0x04 */ s32 totalPoints; /* copy of the points total, at 0x14 of the player progress */
};

/* ---- variables ---- */

extern u8 gFieldTrainingRanks[];
extern s32 (*gPrepareMainSaveData)(s32);
extern s32 gInitDefaultSaveData;
extern s32 gSaveDataBuffer;
extern u8 gSaveTimerNumber;
extern s32 gSaveTimerIntrPtr;
extern u8 gSaveFlashPresent;
extern u8 gUnitData[];
extern struct ProgressFlags gProgressFlags;
extern struct SaveBuffer gSaveBuffer;
extern s16 gEventsPaused;
extern s8 gDefaultActionRule;
extern struct SaveBuffer *gPreviewMap;
extern u16 (*gProgramFlashSector)(u16, s32);
extern u16 (*gEraseFlashChip)();
extern u16 (*gEraseFlashSector)(u16);

/* ---- functions ---- */

/* save/save_data.c */
void MarkProgressSaved(void);
s32 GetCampaignCoRankIndex(s32 co);
s32 GetCampaignMissionRank(s32 mission, s32 co, s32 table);
void SetCampaignMissionRank(s32 mission, s32 co, s32 rank, s32 table);
void InitProgressData(void);
s32 PackProgressData(u8 *buffer);
s32 UnpackProgressData(u8 *buffer);
void DeleteBattleSave(u8 slotArg);
u8 *GetBattleSaveFlagPointer(s8 slotNumber);
s8 GetBattleSaveFlag(s8 slot);
void SetBattleSaveFlag(s8 slot, u8 value);
s32 GetBattleSaveSlot(u32 gameMode);
void SaveBattle(u16 slotArg, u8 resumeTurnState);
void LoadBattle(u16 slotArg);
s32 IsBattleSaveValid(u16 slotArg);
void SaveProgress(void);
void LoadProgress(void);
s32 IsProgressNeverSaved(void);
void BackupCampaignProgress(void);
void RestoreCampaignProgress(void);
void PackBattleSave(u8 resumeTurnState);
void UnpackBattleSave(void);

/* save/battle_save.c */
void RebuildLoadedMap(void);
void RestoreBattleFromSaveBuffer(void);
void LoadBattleAndShowMap(struct Task *task);
void Unused_BattleSave(void);
void StartLoadBattleTask(u16 saveSlot);

/* save/save.c */
void InitSaveSystem(s32 prepareMainSaveData, s32 initDefaultSaveData, s32 saveDataBuffer, s8 saveTimerNumber,
                    s32 saveTimerIntrPtr);

/* save/save_flash.c */
s32 WriteSaveFile(u8 fileNumber, s32 unused, s32 size);
s32 DeleteSaveFile(u8 fileNumber);
s32 LoadSaveFile(u8 fileNumber);
s32 CheckSaveFile(u8 fileNumber);
void CreateDefaultSaveData(void);
void DetectSaveFlash(void);
s32 ReadSaveSector(u16 sectorNumber);
s32 ValidateSaveSector(void);
u16 FindLatestSaveFile(u16 fileNumber);
void ScanSaveSectors(s32 checkMode);
s32 WriteSaveImageToFlash(void);
s32 ReadSaveImageFromFlash(void);
s32 ClearAllSaveData(void);
u16 SetSaveTimerIntr(u8 timerNumber, u32 *handler);
u16 EraseSaveMemory(void);
u16 EraseSaveSector(s16 sector);
u16 ProgramSaveSector(s16 sector, s32 buffer);
void *VerifySaveSector(u16 sector, u8 *sectorData);
void ReadSaveSectorBytes(u16 sector, s32 offset, s32 dest, s32 size);
void CopySaveBytes(u8 *sourceBytes, u8 *destBytes, s32 byteCount);
void FillErasedBytes(s8 *dest, s32 byteCount);

/* save/erase_save_screen.c */
void StartEraseSaveScreen(void);
void InitEraseSaveScreen(void);
void ShowEraseSaveQuestion(void);

/* save/progress_flags.c */
void SetMapOwned(u32 mapNumber, u8 isOwned);
void SetShopMapOwned(s32 mapData, u8 isOwned);
void SetMapCategoryUnlocked(u32 category, u8 isUnlocked);
void SetCoUnlocked(u32 coNumber, u8 isUnlocked);
void SetCampaignFlag(u32 flagNumber, u8 isSet);
void SetUnlockFlag(u32 flagNumber, u8 isSet);
u8 IsMapOwned(u32 mapNumber);
s32 IsMapOwnedByData(s32 mapData);
s32 IsMapCategoryUnlocked(u32 category);
s32 IsCoUnlocked(u32 coNumber);
u8 GetCampaignFlag(s32 flagNumber);
u8 GetUnlockFlag(s32 flagNumber);

/* save/save_screen.c */
void ClearBattleSaveFlag(u8 slot);
void StartSaveScreen(s32 slot, s32 endCallback);
u32 IsSaveScreenRunning(void);
void InitSaveScreen(void);
void StartSaveScreenEvent(struct Task *task);
void ClearSaveScreenCallbacks(void);
void CallSaveScreenEndCallback(struct Task *task);
void DeleteFinishedBattleSave(struct Event *event);
void PlaySaveScreenSound(void);

#endif /* SAVE_H */
