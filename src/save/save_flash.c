/*
 * Saving and loading of the game data in the 64 KB flash memory: sector headers, owner and
 * save number tables, writing, reading and deletion of save files.
 */

#include "save.h"
#include "lib.h"

#define SAVE_SECTOR_MAGIC   0x73726177
#define SAVE_FORMAT_VERSION 9

/* Owner, pending owner, state, part and end mark of each of the 16 flash sectors. */
struct SaveSectorOwners
{
    u8 owners[16];
    u8 pendingOwners[16];
    u8 flags[16];
    u8 parts[16];
    u8 endMarks[16];
};

/* State flags of the 16 sectors, followed by the part stored in each sector. */
struct SaveSectorFlags
{
    u8 flags[16];
    u8 parts[16];
};

/* Latest save number and write count known for each of the 16 sectors. */
struct SaveSectorSaveNumbers
{
    u32 saveNumbers[16];
    u32 writeCounts[16];
};

extern u32 gNextSaveNumber;
extern union SaveSectorContent gSaveSectorBuffer;
extern u8 gSaveSectorBufferEndMark;
extern u16 gSaveSectorBufferLength;
extern u8 gSaveSectorBufferOwners[16];
extern struct SaveSectorFlags gSaveSectorFlags;
extern struct SaveSectorOwners gSaveSectorOwners;
extern u8 gSaveSectorParts[16];
extern u8 gSaveSectorPendingOwners[16];
extern struct SaveSectorSaveNumbers gSaveSectorSaveNumbers;
extern u8 gSaveSectorUnusedFlags[];

#define SAVE_SECTOR_COUNT       16
#define SAVE_SECTOR_LAST        15
#define SAVE_SECTOR_SIZE        0x1000
#define SAVE_SECTOR_LAST_BYTE   0xFFF
#define SAVE_SECTOR_DATA_SIZE   0xFAD
#define SAVE_SECTOR_OWNERS_SIZE 16
#define SAVE_SECTOR_FREE        0xFF
#define SAVE_ERASED_BYTE        0xFF
#define SAVE_FILE_MAIN          0
#define SAVE_FILE_MAIN_ZERO     0xFF
#define SAVE_FILE_INVALID       0xFF
#define SAVE_MAX_SAVE_NUMBER    0xFFFFFFFF
#define SAVE_NO_SECTOR          0xFFFF
#define SAVE_MARK_55            0x55
#define SAVE_MARK_AA            0xAA
#define SAVE_PART_INDEX_SHIFT   4
#define SAVE_PART_INDEX_MASK    0xF0

#define SAVE_SECTOR_SHIFT 12
#define SAVE_IMAGE_SIZE   0x10000

/*
 * Writes save file fileNumber (size bytes from the save buffer) into the least-written free flash
 * sectors with header, checksum and verification, then rewrites file 0 (the main file); returns 0
 * on success, 1 if no sector is left.
 */
s32 WriteSaveFile(u8 fileNumber, s32 unused, s32 size)
{
    s32 lengths[16];
    s32 offsets[16];
    u8 freeSectors[16];
    u8 written[16];
    s32 partCount;
    u8 sector;
    u8 freeCount;
    u8 tries;
    s32 slot;
    s32 i;
    s32 j;
    s32 k;
    u8 sum;

    SetSaveTimerIntr(gSaveTimerNumber, gSaveTimerIntrPtr);
    sector = fileNumber;
    freeCount = 0;
    for (j = 0; j <= 15; j++)
    {
        if (gSaveSectorOwners.owners[j] == fileNumber || gSaveSectorOwners.owners[j] == 0)
            gSaveSectorOwners.pendingOwners[j] = 0xFF;
        else if (gSaveSectorOwners.owners[j] == 0xFF)
        {
            freeSectors[freeCount] = j;
            freeCount++;
        }
        written[j] = 0;
    }
    for (j = 0; j < freeCount - 1; j++)
    {
        for (i = j + 1; i < freeCount; i++)
        {
            if (gSaveSectorSaveNumbers.writeCounts[freeSectors[j]]
                < gSaveSectorSaveNumbers.writeCounts[freeSectors[i]])
            {
                sum = freeSectors[i];
                freeSectors[i] = freeSectors[j];
                freeSectors[j] = sum;
            }
        }
    }
    while (1)
    {
        i = 0;
        for (partCount = 0; size != 0; partCount++)
        {
            k = 0xFAD;
            if (partCount == 0 && sector == 0)
                k -= 0x10;
            if (k > size)
                k = size;
            size -= k;
            lengths[partCount] = k;
            offsets[partCount] = i;
            i += k;
        }
        tries = 0;
        for (i = partCount - 1; i >= 0;)
        {
            if (tries == 0 || tries == 4)
            {
                if (tries != 0)
                {
                    gSaveSectorOwners.flags[slot] |= 2;
                    tries = 0;
                }
                if (freeCount == 0)
                {
                    for (j = 0; j <= 15; j++)
                        gSaveSectorOwners.pendingOwners[j] = gSaveSectorOwners.owners[j];
                    return 1;
                }
                freeCount--;
                slot = freeSectors[freeCount];
            }
            tries++;
            if (gSaveSectorSaveNumbers.writeCounts[slot] != -1)
                gSaveSectorSaveNumbers.writeCounts[slot]++;
            gSaveSectorOwners.pendingOwners[slot] = sector;
            for (k = 0; k <= 0xFFF; k++)
                gSaveSectorBuffer.bytes[k] = 0xFF;
            gSaveSectorBuffer.fields.magic = SAVE_SECTOR_MAGIC;
            if (gSaveSectorOwners.endMarks[slot] == 0x55)
            {
                gSaveSectorBuffer.fields.startMark = 0x55;
                gSaveSectorBuffer.fields.endMark = 0xAA;
            }
            else
            {
                gSaveSectorBuffer.fields.startMark = 0xAA;
                gSaveSectorBuffer.fields.endMark = 0x55;
            }
            gSaveSectorBuffer.fields.version = SAVE_FORMAT_VERSION;
            gSaveSectorBuffer.fields.checksum = 0;
            gSaveSectorBuffer.fields.inverseChecksum = 0xFF;
            gSaveSectorBuffer.fields.saveNumber = gNextSaveNumber;
            gSaveSectorBuffer.fields.part = i * 16 + partCount - 1;
            gSaveSectorBuffer.fields.fileNumber = sector;
            gSaveSectorBuffer.fields.dataOffset = offsets[i];
            for (j = 0; j <= 15; j++)
                gSaveSectorBuffer.fields.writeCounts[j] = gSaveSectorSaveNumbers.writeCounts[j];
            gSaveSectorBuffer.fields.dataLength = lengths[i];
            for (j = 0; j < lengths[i]; j++)
                gSaveSectorBuffer.fields.data[j] = *(u8 *)(gSaveDataBuffer + offsets[i] + j);
            if (i == 0 && sector == 0)
            {
                for (j = 0; j <= 15; j++)
                    gSaveSectorOwners.owners[j] = gSaveSectorOwners.pendingOwners[j];
                if (gNextSaveNumber == 0)
                {
                    for (j = 0; j <= 15; j++)
                    {
                        if (written[j] == 0 && j != slot)
                            gSaveSectorBuffer.fields.owners[j] = 0xFF;
                        else
                            gSaveSectorBuffer.fields.owners[j] = gSaveSectorOwners.owners[j];
                    }
                }
                else
                {
                    for (j = 0; j <= 15; j++)
                        gSaveSectorBuffer.fields.owners[j] = gSaveSectorOwners.owners[j];
                }
            }
            sum = 0;
            for (j = 0; j <= 0xFFF; j++)
                sum += gSaveSectorBuffer.bytes[j];
            gSaveSectorBuffer.fields.checksum = sum;
            gSaveSectorBuffer.fields.inverseChecksum = ~sum;
            ((u16 (*)(u16, void *))ProgramSaveSector)(slot, &gSaveSectorBuffer);
            if (VerifySaveSector(slot, &gSaveSectorBuffer) == 0)
            {
                gSaveSectorOwners.flags[slot] |= 8;
                gSaveSectorOwners.flags[slot] &= ~4;
                gSaveSectorOwners.parts[slot] = gSaveSectorBuffer.fields.part;
                gSaveSectorOwners.endMarks[slot] = gSaveSectorBuffer.fields.endMark;
                gSaveSectorSaveNumbers.writeCounts[slot] = gSaveSectorBuffer.fields.saveNumber;
                tries = 0;
                written[slot] = 1;
                i--;
            }
            else
            {
                gSaveSectorOwners.pendingOwners[slot] = 0xFF;
                gSaveSectorOwners.endMarks[slot] = gSaveSectorBuffer.fields.endMark;
                tries++;
            }
        }
        if (gNextSaveNumber < 0xFFFFFFFF)
            gNextSaveNumber++;
        if (sector == 0)
            return 0;
        sector = 0;
        size = gPrepareMainSaveData(gSaveDataBuffer);
    }
}

/*
 * Frees all sectors owned by save file fileNumber (not 0) and rewrites the main file to record it;
 * returns 1 if fileNumber is 0 or the write fails.
 */
s32 DeleteSaveFile(u8 fileNumber)
{
    s32 size;
    s32 i;

    if (fileNumber != SAVE_FILE_MAIN)
    {
        size = gPrepareMainSaveData(gSaveDataBuffer);
        for (i = 0; i <= SAVE_SECTOR_LAST; i++)
        {
            if (gSaveSectorOwners.owners[i] == fileNumber)
            {
                gSaveSectorOwners.pendingOwners[i] |= SAVE_SECTOR_FREE;
                gSaveSectorOwners.owners[i] |= SAVE_SECTOR_FREE;
            }
        }
        return WriteSaveFile(SAVE_FILE_MAIN, gSaveDataBuffer, size);
    }
    return 1;
}

/*
 * Checks save file fileNumber, then reads its sectors and reassembles the data in the save buffer;
 * returns 0 on success, 1 on error.
 */
s32 LoadSaveFile(u8 fileNumber)
{
    u8 savedFlags[16];
    u16 *dataLength;
    s32 i;
    s32 j;

    for (i = 0; i <= 15; i++)
        savedFlags[i] = gSaveSectorFlags.flags[i] & 0x10;
    j = CheckSaveFile(fileNumber);
    for (i = 0; i <= 15; i++)
        gSaveSectorFlags.flags[i] = (gSaveSectorFlags.flags[i] & 0xEF) | savedFlags[i];
    if (j != 0)
        return 1;
    for (i = 0, dataLength = &gSaveSectorBufferLength; i <= 15; i++)
    {
        if (fileNumber == gSaveSectorOwners.owners[i])
        {
            if (ReadSaveSector(i) != 0)
                return 1;
            j = 0;
            if (j < *dataLength)
            {
                do
                {
                    *(u8 *)(gSaveSectorBuffer.fields.dataOffset + gSaveDataBuffer + j) =
                        gSaveSectorBuffer.fields.data[j];
                    j++;
                } while (j < gSaveSectorBuffer.fields.dataLength);
            }
            if ((gSaveSectorBuffer.fields.part & 0xF0) == 0 && fileNumber == 0)
            {
                for (j = 0; j <= 15; j++)
                    gSaveSectorPendingOwners[j] = gSaveSectorBufferOwners[j];
            }
        }
    }
    if (fileNumber == 0)
    {
        for (j = 0; j <= 15; j++)
            gSaveSectorOwners.owners[j] = gSaveSectorOwners.pendingOwners[j];
    }
    return 0;
}

/*
 * Checks that a complete copy of save file fileNumber exists and that its sectors agree with the
 * sector owner table; returns 0 if usable, 1 otherwise.
 */
s32 CheckSaveFile(u8 fileNumber)
{
    u8 savedFileNumber;
    u8 *base;
    u8 *sectorFlags;
    u8 *sectorOwners;
    u8 mask;
    s32 i;

    savedFileNumber = fileNumber;
    if (savedFileNumber == 0xFF)
        return 1;
    if ((FindLatestSaveFile(savedFileNumber) << 0x10) == 0xFFFF0000)
        return 1;

    i = 0;
    base = (u8 *)&gSaveSectorOwners;
    sectorFlags = base + 0x20;
    sectorOwners = base;
    mask = 0x10;

    while (i <= 0xF)
    {
        if ((mask & *(u8 *)(i + (s32)sectorFlags)) == 0)
        {
            if (*sectorOwners == savedFileNumber)
                return 1;
        }
        else
        {
            if (*sectorOwners != savedFileNumber)
                return 1;
        }
        sectorOwners++;
        i++;
    }
    return 0;
}

/*
 * Fills the save buffer with default data, writes the main save file if no initial copy exists,
 * erases sectors left by old main files and marks the other sectors as free.
 */
void CreateDefaultSaveData(void)
{
    s32 i;
    s32 j;
    s32 size;

    SetSaveTimerIntr(gSaveTimerNumber, gSaveTimerIntrPtr);
    gNextSaveNumber = 0;
    ((void (*)(void))gInitDefaultSaveData)();
    size = gPrepareMainSaveData(gSaveDataBuffer);
    for (i = 0; i <= 15; i++)
        gSaveSectorFlags.flags[i] &= 0xF7;
    if (FindLatestSaveFile(0xFF) == 0xFFFF)
    {
        WriteSaveFile(0, gSaveDataBuffer, size);
    }
    else
    {
        for (i = 0; i <= 15; i++)
        {
            if (gSaveSectorOwners.flags[i] & 0x10)
            {
                gSaveSectorOwners.flags[i] |= 8;
                gSaveSectorOwners.flags[i] &= 0xEF;
            }
        }
    }
    FindLatestSaveFile(0);
    for (i = 0; i <= 15; i++)
    {
        if ((gSaveSectorOwners.flags[i] & 0x18) == 0 && gSaveSectorOwners.owners[i] == 0)
        {
            for (j = 0; j <= 3; j++)
            {
                ((s32 (*)(u16))EraseSaveSector)(i);
                if (ReadSaveSector(i) != 0)
                {
                    u8 *endMarkPointer;
                    gSaveSectorOwners.endMarks[i] =
                        (endMarkPointer = &gSaveSectorBufferEndMark - 0x7F, endMarkPointer[0x7F]);
                    gSaveSectorOwners.owners[i] = gSaveSectorOwners.pendingOwners[i] = 0xFF;
                    gSaveSectorOwners.flags[i] |= 4;
                    gSaveSectorSaveNumbers.saveNumbers[i] = 0;
                    break;
                }
            }
        }
    }
    for (i = 0; i <= 15; i++)
    {
        if ((gSaveSectorOwners.flags[i] & 0x10) != 0 && (gSaveSectorOwners.flags[i] & 8) == 0
            && gSaveSectorOwners.owners[i] == 0)
        {
            for (j = 0; j <= 3; j++)
            {
                ((s32 (*)(u16))EraseSaveSector)(i);
                if (ReadSaveSector(i) != 0)
                {
                    u8 *endMarkPointer;
                    gSaveSectorOwners.endMarks[i] =
                        (endMarkPointer = &gSaveSectorBufferEndMark - 0xFFF, endMarkPointer[0xFFF]);
                    gSaveSectorOwners.owners[i] = gSaveSectorOwners.pendingOwners[i] = 0xFF;
                    gSaveSectorOwners.flags[i] |= 4;
                    gSaveSectorSaveNumbers.saveNumbers[i] = 0;
                    break;
                }
            }
        }
    }
    for (i = 0; i <= 15; i++)
    {
        if ((gSaveSectorOwners.flags[i] & 8) == 0 && gSaveSectorOwners.owners[i] != 0xFF)
            gSaveSectorOwners.owners[i] = gSaveSectorOwners.pendingOwners[i] = 0xFF;
    }
}

/* Identifies the flash chip and sets the flash-present flag to 1 if it is recognised, 0 otherwise. */
void DetectSaveFlash(void)
{
    gSaveFlashPresent = IdentifyFlash_1M();
    if (!(gSaveFlashPresent << 24))
        gSaveFlashPresent = 1;
    else
        gSaveFlashPresent = 0;
}

/*
 * Reads flash sector sectorNumber into the sector buffer with up to four tries and validates it;
 * returns 0 if good, 4 if the contents are invalid, 1 if the read fails.
 */
s32 ReadSaveSector(u16 sectorNumber)
{
    u8 *buffer;
    s32 tries;
    u16 savedSectorNumber;
    u8 *flags;

    savedSectorNumber = sectorNumber;
    SetSaveTimerIntr(gSaveTimerNumber, gSaveTimerIntrPtr);
    tries = 0;
    buffer = (u8 *)&gSaveSectorBuffer;
    flags = (u8 *)&gSaveSectorFlags;
    do
    {
        ReadSaveSectorBytes(savedSectorNumber, 0, buffer, SAVE_SECTOR_SIZE);
        if (VerifySaveSector(savedSectorNumber, buffer) == 0)
        {
            if (ValidateSaveSector() != 0)
            {
                flags[savedSectorNumber] |= 4;
                return 4;
            }
            flags[savedSectorNumber] &= 0xFA;
            return 0;
        }
        tries++;
    } while (tries <= 3);
    gSaveSectorOwners.flags[savedSectorNumber] |= 1;
    return 1;
}

/*
 * Checks the magic number, start and end marks, checksum and version of the sector in the sector
 * buffer; returns 0 if valid, 1 otherwise.
 */
s32 ValidateSaveSector(void)
{
    u8 sum;
    s32 i;

    if (gSaveSectorBuffer.fields.magic != SAVE_SECTOR_MAGIC)
        return 1;
    if (gSaveSectorBuffer.fields.startMark == SAVE_MARK_55)
    {
        if (gSaveSectorBuffer.fields.endMark != SAVE_MARK_AA)
            return 1;
    }
    else if (gSaveSectorBuffer.fields.startMark == SAVE_MARK_AA)
    {
        if (gSaveSectorBuffer.fields.endMark != SAVE_MARK_55)
            return 1;
    }
    else
    {
        return 1;
    }
    sum = 0;
    for (i = 0; i <= SAVE_SECTOR_LAST_BYTE; i++)
        sum += gSaveSectorBuffer.bytes[i];
    if (gSaveSectorBuffer.fields.checksum != sum)
        return 1;
    if (gSaveSectorBuffer.fields.inverseChecksum != (u8)~sum)
        return 1;
    if (gSaveSectorBuffer.fields.version != SAVE_FORMAT_VERSION)
        return 1;
    return 0;
}

/*
 * Finds the newest complete copy of save file fileNumber (0xFF means the main file with save
 * number 0), flags its sectors and returns one of them, or 0xFFFF if there is none.
 */
u16 FindLatestSaveFile(u16 fileNumber)
{
    u8 partCounts[16];
    u8 ownerIds[16];
    s32 selectedSector;
    s32 i;
    s32 j;
    u16 targetFileNumber;
    u32 bestSaveNumber;

    targetFileNumber = fileNumber;
    if (fileNumber == SAVE_FILE_MAIN_ZERO)
        targetFileNumber = SAVE_FILE_MAIN;
    for (i = 0; i <= SAVE_SECTOR_LAST; i++)
    {
        ownerIds[i] = gSaveSectorOwners.owners[i];
        gSaveSectorOwners.flags[i] &= 0xEF;
    }
    for (;;)
    {
        selectedSector = -1;
        for (i = 0; i <= SAVE_SECTOR_LAST; i++)
        {
            if (ownerIds[i] == targetFileNumber
                && (fileNumber != SAVE_FILE_MAIN_ZERO || gSaveSectorSaveNumbers.saveNumbers[i] == 0))
            {
                if (selectedSector == -1)
                {
                    selectedSector = i;
                    for (j = 0; j <= SAVE_SECTOR_LAST; j++)
                    {
                        partCounts[j] = 0;
                        gSaveSectorFlags.flags[j] &= 0xEF;
                    }
                    partCounts[gSaveSectorParts[i] >> SAVE_PART_INDEX_SHIFT]++;
                    gSaveSectorFlags.flags[i] |= 0x10;
                }
                else if (selectedSector > -1)
                {
                    if (gSaveSectorSaveNumbers.saveNumbers[selectedSector]
                        > gSaveSectorSaveNumbers.saveNumbers[i])
                        continue;
                    if (gSaveSectorSaveNumbers.saveNumbers[selectedSector]
                        == gSaveSectorSaveNumbers.saveNumbers[i])
                    {
                        partCounts[gSaveSectorParts[i] >> SAVE_PART_INDEX_SHIFT]++;
                        gSaveSectorFlags.flags[i] |= 0x10;
                    }
                    else
                    {
                        selectedSector = i;
                        for (j = 0; j <= SAVE_SECTOR_LAST; j++)
                        {
                            partCounts[j] = 0;
                            gSaveSectorFlags.flags[j] &= 0xEF;
                        }
                        partCounts[gSaveSectorParts[i] >> SAVE_PART_INDEX_SHIFT]++;
                        gSaveSectorFlags.flags[i] |= 0x10;
                    }
                }
            }
        }
        if (selectedSector == -1)
            return SAVE_NO_SECTOR;
        j = gSaveSectorParts[selectedSector] & 0xF;
        j++;
        for (i = 0; i < j; i++)
            if (partCounts[i] != 1)
                break;
        if (i == j)
        {
            for (; i <= SAVE_SECTOR_LAST; i++)
                if (partCounts[i] != 0)
                    break;
            if (i == SAVE_SECTOR_COUNT)
                return selectedSector;
        }
        bestSaveNumber = gSaveSectorSaveNumbers.saveNumbers[selectedSector];
        for (i = 0; i <= SAVE_SECTOR_LAST; i++)
        {
            if (ownerIds[i] == targetFileNumber && gSaveSectorSaveNumbers.saveNumbers[i] == bestSaveNumber)
                ownerIds[i] |= SAVE_SECTOR_FREE;
            gSaveSectorOwners.flags[i] &= 0xEF;
        }
    }
}

/*
 * Reads all 16 sectors to rebuild the tables of owners, save numbers and write counts; if no valid
 * main file is found and checkMode is 0, creates default save data.
 */
void ScanSaveSectors(s32 checkMode)
{
    s32 i;
    s32 k;
    s32 latestSector;

    latestSector = -1;
    for (k = 0; k < SAVE_SECTOR_COUNT; k++)
        gSaveSectorSaveNumbers.writeCounts[k] = 0;
    gNextSaveNumber = 0;

    for (i = 0; i <= SAVE_SECTOR_LAST; i++)
    {
        gSaveSectorOwners.owners[i] = gSaveSectorOwners.pendingOwners[i] = SAVE_SECTOR_FREE;
        gSaveSectorOwners.flags[i] = 0;
        if (ReadSaveSector(i) == 0)
        {
            gSaveSectorSaveNumbers.saveNumbers[i] = gSaveSectorBuffer.fields.saveNumber;
            gSaveSectorOwners.owners[i] = gSaveSectorOwners.pendingOwners[i] =
                gSaveSectorBuffer.fields.fileNumber;
            gSaveSectorOwners.parts[i] = gSaveSectorBuffer.fields.part;
            if (latestSector == -1
                || (latestSector > -1
                    && (gSaveSectorSaveNumbers.saveNumbers[latestSector] < gSaveSectorBuffer.fields.saveNumber
                        || (gSaveSectorSaveNumbers.saveNumbers[latestSector]
                                == gSaveSectorBuffer.fields.saveNumber
                            && gSaveSectorOwners.parts[latestSector] > gSaveSectorBuffer.fields.part))))
            {
                latestSector = i;
                for (k = 0; k < SAVE_SECTOR_COUNT; k++)
                    gSaveSectorSaveNumbers.writeCounts[k] = gSaveSectorBuffer.fields.writeCounts[k];
                gNextSaveNumber = gSaveSectorBuffer.fields.saveNumber + 1;
            }
        }
        gSaveSectorOwners.endMarks[i] = gSaveSectorBuffer.fields.endMark;
    }

    if (latestSector == -1)
    {
        if (checkMode == 0)
            CreateDefaultSaveData();
    }
    else
    {
        latestSector = FindLatestSaveFile(SAVE_FILE_MAIN);
        if (latestSector == SAVE_NO_SECTOR)
        {
            for (i = 0; i < SAVE_SECTOR_COUNT; i++)
                gSaveSectorOwners.owners[i] = gSaveSectorOwners.pendingOwners[i] = SAVE_SECTOR_FREE;
            if (checkMode == 0)
                CreateDefaultSaveData();
        }
        else
        {
            k = latestSector;
            for (i = 0; i < SAVE_SECTOR_COUNT; i++)
            {
                if ((gSaveSectorFlags.flags[i] & 0x10)
                    && gSaveSectorFlags.parts[i] < gSaveSectorFlags.parts[k])
                    k = i;
            }
            ReadSaveSector(k);
            for (i = 0; i < SAVE_SECTOR_COUNT; i++)
                gSaveSectorOwners.owners[i] = gSaveSectorOwners.pendingOwners[i] =
                    gSaveSectorBuffer.fields.owners[i];
        }
    }
}

/*
 * Writes the whole 64 KB save image from RAM to flash, sector by sector with verification, then
 * rescans the sectors; returns 0 on success, 1 on failure.
 */
s32 WriteSaveImageToFlash(void)
{
    s32 i;
    s32 j;
    u8 *sectorBuffer;

    if (gSaveFlashPresent != 1)
    {
        return 1;
    }
    SetSaveTimerIntr(gSaveTimerNumber, gSaveTimerIntrPtr);
    i = 0;
    sectorBuffer = (u8 *)&gSaveSectorBuffer;
    do
    {
        CopySaveBytes((i << SAVE_SECTOR_SHIFT) + &gSaveImage, (u8 *)&gSaveSectorBuffer, SAVE_SECTOR_SIZE);
        for (j = 0; j <= 3; j++)
        {
            ((u16 (*)(u16, s32))ProgramSaveSector)((u16)i, sectorBuffer);
            if (VerifySaveSector((u16)i, sectorBuffer) == 0)
            {
                break;
            }
        }
        if (j == 4)
        {
            return 1;
        }
        i++;
    } while (i <= SAVE_SECTOR_LAST);
    ScanSaveSectors(1);
    return 0;
}

/*
 * Copies all 16 flash sectors to the 64 KB save image in RAM with verification; returns 0 on
 * success, 1 on failure.
 */
s32 ReadSaveImageFromFlash(void)
{
    s32 i;
    s32 j;
    u8 *sectorBuffer;

    if (gSaveFlashPresent != 1)
    {
        return 1;
    }
    SetSaveTimerIntr(gSaveTimerNumber, gSaveTimerIntrPtr);
    i = 0;
    sectorBuffer = (u8 *)&gSaveSectorBuffer;
    do
    {
        for (j = 0; j <= 3; j++)
        {
            ReadSaveSectorBytes((u16)i, 0, sectorBuffer, SAVE_SECTOR_SIZE);
            if (VerifySaveSector((u16)i, sectorBuffer) == 0)
            {
                break;
            }
        }
        if (j == 4)
        {
            return 1;
        }
        CopySaveBytes((u8 *)&gSaveSectorBuffer, (i << SAVE_SECTOR_SHIFT) + &gSaveImage, SAVE_SECTOR_SIZE);
        i++;
    } while (i <= SAVE_SECTOR_LAST);
    return 0;
}

/*
 * Resets the sector tables and overwrites all 16 flash sectors with 0xFF; returns 0 on success, 1
 * on failure or if there is no flash.
 */
s32 ClearAllSaveData(void)
{
    s32 i;
    s32 j;
    u8 *endMarkPointer;

    if (gSaveFlashPresent == 1)
    {
        SetSaveTimerIntr(gSaveTimerNumber, gSaveTimerIntrPtr);
        for (i = 0; i <= SAVE_SECTOR_LAST; i++)
        {
            gSaveSectorOwners.owners[i] = gSaveSectorOwners.pendingOwners[i] = SAVE_SECTOR_FREE;
            gSaveSectorOwners.flags[i] = 0;
            gSaveSectorOwners.parts[i] = 0;
            gSaveSectorSaveNumbers.saveNumbers[i] = gSaveSectorSaveNumbers.writeCounts[i] = 0;
            endMarkPointer = &gSaveSectorBufferEndMark;
            FillErasedBytes((s8 *)&gSaveSectorBuffer, SAVE_SECTOR_SIZE);
            for (j = 0; j <= 3; j++)
            {
                ((u16 (*)(u16, s32))ProgramSaveSector)((u16)i, (s32)&gSaveSectorBuffer);
                if (VerifySaveSector((u16)i, (u8 *)&gSaveSectorBuffer) == 0)
                {
                    break;
                }
            }
            if (j == 4)
            {
                return 1;
            }
            gSaveSectorOwners.endMarks[i] = *endMarkPointer;
        }
        return 0;
    }
    return 1;
}

/*
 * Sets up timer timerNumber for flash timeouts and stores its interrupt handler at handler; without
 * flash it only checks the timer number (returns 1 if invalid).
 */
u16 SetSaveTimerIntr(u8 timerNumber, u32 *handler)
{
    u8 savedTimerNumber = timerNumber;

    if (gSaveFlashPresent == 1)
    {
        return SetFlashTimerIntr(savedTimerNumber, handler);
    }
    if (savedTimerNumber <= 3)
    {
        return 0;
    }
    return 1;
}

/*
 * Erases the whole flash chip, or fills the 64 KB save image in RAM with 0xFF if there is no
 * flash.
 */
u16 EraseSaveMemory(void)
{
    s32 eraseResult;

    if (gSaveFlashPresent != 1)
    {
        FillErasedBytes((s8 *)&gSaveImage, SAVE_IMAGE_SIZE);
        eraseResult = 0;
    }
    else
    {
        eraseResult = gEraseFlashChip();
    }
    return eraseResult;
}

/*
 * Erases the given sector in flash, or in the RAM save image if there is no flash; returns 0 on
 * success.
 */
u16 EraseSaveSector(s16 sector)
{
    u16 savedSector;
    u16 sectorNumber;

    savedSector = sector;
    sectorNumber = savedSector;
    if (gSaveFlashPresent == 1)
    {
        return gEraseFlashSector(savedSector);
    }
    if (savedSector <= SAVE_SECTOR_LAST)
    {
        FillErasedBytes((s8 *)((sectorNumber << SAVE_SECTOR_SHIFT) + &gSaveImage), SAVE_SECTOR_SIZE);
        return 0;
    }
    return 1;
}

/*
 * Writes the 4 KB at buffer to the given sector in flash, or in the RAM save image if there is no
 * flash; returns 0 on success.
 */
u16 ProgramSaveSector(s16 sector, s32 buffer)
{
    u16 savedSector;

    savedSector = sector;
    if (gSaveFlashPresent == 1)
    {
        return gProgramFlashSector(savedSector, buffer);
    }
    if (savedSector <= SAVE_SECTOR_LAST)
    {
        ((s32 (*)(u16))EraseSaveSector)(savedSector);
        CopySaveBytes((u8 *)buffer, (u8 *)((savedSector << SAVE_SECTOR_SHIFT) + (u32)&gSaveImage),
                      SAVE_SECTOR_SIZE);
        return 0;
    }
    return 1;
}

/*
 * Compares the given sector of the flash (or of the RAM save image) with the data at sectorData;
 * returns 0 if identical, otherwise the address of the first difference.
 */
void *VerifySaveSector(u16 sector, u8 *sectorData)
{
    u8 firstByte;
    s32 index;
    u16 sectorNumber;
    u8 *sectorStart;
    u8 *currentByte;
    u8 *imageBase;
    u16 sectorCopy;
    u8 byte;
    s32 limit;

    sectorNumber = sector;
    if (gSaveFlashPresent == 1)
    {
        return (void *)((s32 (*)(u16))VerifyFlashSector)(sectorNumber);
    }
    sectorCopy = sectorNumber;
    firstByte = *sectorData;
    index = 0;
    imageBase = &gSaveImage;
    sectorStart = (sectorCopy << SAVE_SECTOR_SHIFT) + imageBase;
    if ((*sectorStart) == firstByte)
    {
        limit = SAVE_SECTOR_LAST_BYTE;
        currentByte = sectorStart;
        do
        {
            currentByte += 1;
            index += 1;
            if (index > limit)
            {
                break;
            }
            byte = *currentByte;
            if (byte != (*(sectorData + index)))
            {
                break;
            }
        } while (1);
    }
    if (index == SAVE_SECTOR_SIZE)
    {
        return (void *)0;
    }
    return sectorData + index;
}

/*
 * Reads size bytes from the given sector at offset into dest, from flash or from the RAM save
 * image.
 */
void ReadSaveSectorBytes(u16 sector, s32 offset, s32 dest, s32 size)
{
    u16 sectorCopy;
    u32 sectorOffset;
    u8 *imagePointer;

    sectorCopy = sector;
    if (gSaveFlashPresent == 1)
    {
        ((s32 (*)(u16, s32))ReadFlash)(sectorCopy, offset);
        return;
    }
    sectorOffset = (u32)sectorCopy << SAVE_SECTOR_SHIFT;
    imagePointer = &gSaveImage + offset;
    CopySaveBytes((u8 *)(sectorOffset + (u32)imagePointer), (u8 *)dest, size);
}

/* Copies byteCount bytes from sourceBytes to destBytes, one byte at a time. */
void CopySaveBytes(u8 *sourceBytes, u8 *destBytes, s32 byteCount)
{
    s32 remainingBytes;
    u8 *destCursor;
    u8 *srcCursor;

    destCursor = destBytes;
    remainingBytes = byteCount;
    srcCursor = sourceBytes;
    if (remainingBytes != 0)
    {
        do
        {
            *destCursor = *srcCursor;
            srcCursor += 1;
            destCursor += 1;
            remainingBytes -= 1;
        } while (remainingBytes != 0);
    }
}

/* Fills byteCount bytes at dest with 0xFF, the value of erased flash. */
void FillErasedBytes(s8 *dest, s32 byteCount)
{
    s32 remainingBytes;
    u8 *destCursor;

    destCursor = dest;
    remainingBytes = byteCount;
    if (remainingBytes != 0)
    {
        do
        {
            *destCursor = SAVE_ERASED_BYTE;
            destCursor += 1;
            remainingBytes -= 1;
        } while (remainingBytes != 0);
    }
}
