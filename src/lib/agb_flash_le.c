/*
 * Save flash driver for the LE-type chip: erasing, byte programming and blank checking through
 * the flash command sequences.
 */

#include "lib.h"

#define FLASH_BASE                 0x0E000000
#define FLASH_WRITE(offset, value) ((*(vu8 *)(FLASH_BASE + (offset))) = (value))

#define FLASH_CMD_UNLOCK1      0xAA
#define FLASH_CMD_UNLOCK2      0x55
#define FLASH_CMD_ERASE_SETUP  0x80
#define FLASH_CMD_PROGRAM      0xA0
#define FLASH_CMD_CHIP_ERASE   0x10
#define FLASH_CMD_SECTOR_ERASE 0x30
#define FLASH_BLANK            0xFF

#define FLASH_LAST_SECTOR        0xF
#define FLASH_MAX_ERASE_ATTEMPTS 81

#define FLASH_ERROR_INVALID_SECTOR   0x80FF
#define FLASH_ERROR_SECTOR_NOT_BLANK 0x8004

#define FLASH_CMD_ADDR_1           0x5555
#define FLASH_CMD_ADDR_2           0x2AAA
#define FLASH_READ_BUFFER_WORDS    0x20
#define FLASH_ROUTINE_BUFFER_WORDS 0x30
#define FLASH_WAITCNT_MASK         0xFFFC
#define FLASH_DEFAULT_WAIT_STATE   3
#define FLASH_POLL_PROGRAM_BYTE    1
#define FLASH_POLL_SECTOR_ERASE    2
#define FLASH_POLL_CHIP_ERASE      3

/*
 * Sends the chip-erase command to the save flash and waits for it to finish; returns 0 or an
 * error code.
 */
u16 EraseFlashChip_LE(void)
{
    vu8 *unused; /* needed to match */
    u16 flashReadBuffer[FLASH_READ_BUFFER_WORDS];
    u16 pollResult;

    REG_WAITCNT = (REG_WAITCNT & FLASH_WAITCNT_MASK) | gFlashInfo->writeWaitState;
    FLASH_WRITE(FLASH_CMD_ADDR_1, FLASH_CMD_UNLOCK1);
    FLASH_WRITE(FLASH_CMD_ADDR_2, FLASH_CMD_UNLOCK2);
    FLASH_WRITE(FLASH_CMD_ADDR_1, FLASH_CMD_ERASE_SETUP);
    FLASH_WRITE(FLASH_CMD_ADDR_1, FLASH_CMD_UNLOCK1);
    FLASH_WRITE(FLASH_CMD_ADDR_2, FLASH_CMD_UNLOCK2);
    FLASH_WRITE(FLASH_CMD_ADDR_1, FLASH_CMD_CHIP_ERASE);
    SetReadFlash1(flashReadBuffer);
    pollResult = gPollFlashStatus(FLASH_POLL_CHIP_ERASE, (u8 *)FLASH_BASE, FLASH_BLANK);
    REG_WAITCNT = (REG_WAITCNT & FLASH_WAITCNT_MASK) | FLASH_DEFAULT_WAIT_STATE;
    return pollResult;
}

/*
 * Erases one flash sector and waits for it to finish; returns 0x80FF if the sector number is
 * invalid.
 */
u16 EraseFlashSector_LE(u16 sector)
{
    u16 (*unused)(u8 *); /* needed to match */
    u8 *sectorAddress;
    u16 flashReadBuffer[FLASH_READ_BUFFER_WORDS];
    u16 pollResult;

    if (sector > FLASH_LAST_SECTOR)
        return FLASH_ERROR_INVALID_SECTOR;

    REG_WAITCNT = (REG_WAITCNT & ~(3 << 0)) | gFlashInfo->writeWaitState;

    sectorAddress = (u8 *)((sector << gFlashInfo->sectorShift) + FLASH_BASE);

    FLASH_WRITE(FLASH_CMD_ADDR_1, FLASH_CMD_UNLOCK1);
    FLASH_WRITE(FLASH_CMD_ADDR_2, FLASH_CMD_UNLOCK2);
    FLASH_WRITE(FLASH_CMD_ADDR_1, FLASH_CMD_ERASE_SETUP);
    FLASH_WRITE(FLASH_CMD_ADDR_1, FLASH_CMD_UNLOCK1);
    FLASH_WRITE(FLASH_CMD_ADDR_2, FLASH_CMD_UNLOCK2);
    *sectorAddress = FLASH_CMD_SECTOR_ERASE;

    SetReadFlash1(flashReadBuffer);
    pollResult = gPollFlashStatus(FLASH_POLL_SECTOR_ERASE, sectorAddress, FLASH_BLANK);
    REG_WAITCNT = (REG_WAITCNT & ~(3 << 0)) | (3 << 0);
    return pollResult;
}

/* Writes the byte at byteSource to the flash address flashDestination and waits for the chip to confirm it. */
u16 ProgramFlashByte_LE(u8 *byteSource, u8 *flashDestination)
{
    FLASH_WRITE(FLASH_CMD_ADDR_1, FLASH_CMD_UNLOCK1);
    FLASH_WRITE(FLASH_CMD_ADDR_2, FLASH_CMD_UNLOCK2);
    FLASH_WRITE(FLASH_CMD_ADDR_1, FLASH_CMD_PROGRAM);
    *flashDestination = *byteSource;
    return gPollFlashStatus(FLASH_POLL_PROGRAM_BYTE, flashDestination, *byteSource);
}

/*
 * Erases a flash sector with retries and an erase check, erases it again for safety, then writes
 * it byte by byte from source.
 */
u16 ProgramFlashSector_LE(u16 sector, u8 *source)
{
    u16 copySize;
    u16 operationResult;
    u16 verifyRoutineBuffer[FLASH_ROUTINE_BUFFER_WORDS];
    u16 *verifyRoutineSource;
    u16 *verifyRoutineDestination;
    u32 unused; /* needed to match */
    u8 *flashDestination;
    u8 eraseAttempts;
    u8 eraseCount;
    u8 eraseIndex;

    if (sector > FLASH_LAST_SECTOR)
        return FLASH_ERROR_INVALID_SECTOR;
    flashDestination = (u8 *)(sector << gFlashInfo->sectorShift) + FLASH_BASE;
    verifyRoutineSource = (u16 *)((u32)VerifyFlashCoreFF ^ 1);
    verifyRoutineDestination = verifyRoutineBuffer;
    copySize = (u32)VerifyFlashErase - (u32)VerifyFlashCoreFF;
    while (copySize != 0)
    {
        *verifyRoutineDestination++ = *verifyRoutineSource++;
        copySize -= 2;
    }
    eraseAttempts = 0;
    while (1)
    {
        operationResult = EraseFlashSector_LE(sector);
        if (operationResult == 0)
        {
            operationResult = VerifyFlashErase(flashDestination, (u8 *)verifyRoutineBuffer + 1);
            if (operationResult == 0)
                break;
        }
        if (++eraseAttempts == FLASH_MAX_ERASE_ATTEMPTS)
            return operationResult;
    }
    eraseCount = 1;
    if (eraseAttempts != 0)
        eraseCount = 6;
    for (eraseIndex = 1; eraseIndex <= eraseCount; eraseIndex++)
        EraseFlashSector_LE(sector);
    SetReadFlash1(verifyRoutineBuffer);
    REG_WAITCNT = (REG_WAITCNT & ~FLASH_DEFAULT_WAIT_STATE) | gFlashInfo->writeWaitState;
    gFlashBytesRemaining = gFlashInfo->sectorSize;
    while (gFlashBytesRemaining != 0)
    {
        operationResult = ProgramFlashByte_LE(source, flashDestination);
        if (operationResult != 0)
            break;
        gFlashBytesRemaining--;
        source++;
        flashDestination++;
    }
    REG_WAITCNT = (REG_WAITCNT & ~FLASH_DEFAULT_WAIT_STATE) | FLASH_DEFAULT_WAIT_STATE;
    return operationResult;
}

/*
 * Checks that a whole flash sector starting at addr reads 0xFF; returns the number of bytes left
 * at the first mismatch, or 0 if fully erased.
 */
u32 VerifyFlashCoreFF(u8 *addr)
{
    u32 remaining;

    for (remaining = gFlashInfo->sectorSize; remaining != 0; remaining--)
    {
        if (*addr++ != FLASH_BLANK)
            break;
    }
    return remaining;
}

/*
 * Runs the given erase-check routine (a RAM copy) on a sector and returns 0x8004 if the sector is
 * not blank, else 0.
 */
u32 VerifyFlashErase(u8 *sectorAddr, u32 (*verifyErase)(u8 *))
{
    if (verifyErase(sectorAddr) != 0)
        return FLASH_ERROR_SECTOR_NOT_BLANK;
    return 0;
}

/*
 * Erases a flash sector once, without the blank check or repeated erases of ProgramFlashSector_LE,
 * then writes it byte by byte from source.
 */
u16 ProgramFlashSectorWithoutEraseCheck(u16 sector, u8 *source)
{
    u8 *flashDestination;
    u16 operationResult;
    u16 flashReadBuffer[FLASH_READ_BUFFER_WORDS];

    if (sector > FLASH_LAST_SECTOR)
    {
        return FLASH_ERROR_INVALID_SECTOR;
    }
    if ((operationResult = EraseFlashSector_LE(sector)) != 0)
    {
        return operationResult;
    }
    SetReadFlash1(flashReadBuffer);
    REG_WAITCNT = (REG_WAITCNT & ~(3 << 0)) | gFlashInfo->writeWaitState;
    gFlashBytesRemaining = gFlashInfo->sectorSize;
    flashDestination = (u8 *)((sector << gFlashInfo->sectorShift) + FLASH_BASE);
    while (gFlashBytesRemaining != 0)
    {
        operationResult = ProgramFlashByte_LE(source, flashDestination);
        if (operationResult != 0)
        {
            break;
        }
        --gFlashBytesRemaining;
        source++;
        flashDestination++;
    }
    REG_WAITCNT = (REG_WAITCNT & ~(3 << 0)) | (3 << 0);
    return operationResult;
}
