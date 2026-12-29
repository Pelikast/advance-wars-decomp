/*
 * AT-type flash chip driver: erase the chip or one sector, program sectors, and handle
 * 4 KB blocks made of 32 small sectors.
 */

#include "lib.h"

#define FLASH_BASE     0x0E000000
#define FLASH_UNLOCK_1 (*(vu8 *)(FLASH_BASE + 0x5555))
#define FLASH_UNLOCK_2 (*(vu8 *)(FLASH_BASE + 0x2AAA))

/* Parameters of an AT-type flash chip used by the small-sector routines. */
struct FlashATDriver
{
    u8 filler_00[0x18];
    u32 sectorSize;
    u8 sectorShift;
    u8 filler_1D[0x07];
    u16 waitState;
};

extern const struct FlashATDriver gFlashDriverAtSmallSectors;
extern const struct FlashATDriver gFlashDriverAt4KBSectors;

#define FLASH_VAL_UNLOCK_1           0xAA
#define FLASH_VAL_UNLOCK_2           0x55
#define FLASH_VAL_ERASE_COMMAND      0x80
#define FLASH_VAL_PROGRAM_COMMAND    0xA0
#define FLASH_VAL_CHIP_ERASE_COMMAND 0x10
#define FLASH_ERASED_BYTE            0xFF

#define FLASH_ERROR_MASK                0xFF00
#define FLASH_ERROR_ERASE               2
#define FLASH_ERROR_SECTOR_OUT_OF_RANGE 0x80FF

#define MAX_BLOCK_NUMBER  15 /* 4 KB blocks are numbered 0 to 15 */
#define SECTORS_PER_BLOCK 32 /* small sectors in one 4 KB block */
#define SECTOR_RETRIES    2

#define WAITCNT_FLASH_MASK 0xFFFC
#define WAITCNT_FASTEST    3

/*
 * Sends the chip-erase command to the small-sector AT flash and waits for it to finish;
 * returns 0 or an error code.
 */
u16 EraseFlashChip_AT(void)
{
    u32 unused[2]; /* needed to match: present in the stack frame, never used */
    u16 status;
    u16 readFlash1Buffer[0x20];

    SetReadFlash1(readFlash1Buffer);

    REG_WAITCNT = (REG_WAITCNT & WAITCNT_FLASH_MASK) | gFlashDriverAtSmallSectors.waitState;

    FLASH_UNLOCK_1 = FLASH_VAL_UNLOCK_1;
    FLASH_UNLOCK_2 = FLASH_VAL_UNLOCK_2;
    FLASH_UNLOCK_1 = FLASH_VAL_ERASE_COMMAND;
    FLASH_UNLOCK_1 = FLASH_VAL_UNLOCK_1;
    FLASH_UNLOCK_2 = FLASH_VAL_UNLOCK_2;
    FLASH_UNLOCK_1 = FLASH_VAL_CHIP_ERASE_COMMAND;

    status = gPollFlashStatus(3, (u8 *)FLASH_BASE, FLASH_ERASED_BYTE);

    REG_WAITCNT = (REG_WAITCNT & WAITCNT_FLASH_MASK) | WAITCNT_FASTEST;

    return status;
}

/*
 * Erases one small AT-type flash sector by writing 0xFF over all of it, with interrupts
 * disabled during the write.
 */
u16 EraseFlashSector_AT(u16 sector)
{
    u32 i;
    u8 *dest;
    u16 status;
    u16 ime;

    dest = (u8 *)((sector << gFlashDriverAtSmallSectors.sectorShift) + FLASH_BASE);
    ime = REG_IME;
    REG_IME = 0;
    FLASH_UNLOCK_1 = FLASH_VAL_UNLOCK_1;
    FLASH_UNLOCK_2 = FLASH_VAL_UNLOCK_2;
    FLASH_UNLOCK_1 = FLASH_VAL_PROGRAM_COMMAND;
    for (i = gFlashDriverAtSmallSectors.sectorSize; i != 0; i--)
    {
        *dest++ = FLASH_ERASED_BYTE;
    }
    dest--; /* the status is polled at the last byte written */
    REG_IME = ime;
    status = gPollFlashStatus(1, dest, FLASH_ERASED_BYTE);
    if (status != 0)
    {
        status = (status & FLASH_ERROR_MASK) | FLASH_ERROR_ERASE;
    }
    return status;
}

/* Erases a 4 KB block (0-15) of an AT-type chip as 32 small sectors, trying each one up to twice. */
u16 EraseFlash4KB_AT(u16 sector)
{
    u16 i;
    u16 sectorIndex;
    u16 status;
    u16 readFlash1Buffer[0x20];
    u16 retry;

    if (sector > MAX_BLOCK_NUMBER)
    {
        return FLASH_ERROR_SECTOR_OUT_OF_RANGE;
    }

    SetReadFlash1(readFlash1Buffer);
    REG_WAITCNT = (REG_WAITCNT & ~(3 << 0)) | gFlashDriverAtSmallSectors.waitState;

    sectorIndex = sector << 5;

    for (i = 0; i < SECTORS_PER_BLOCK; i++)
    {
        retry = SECTOR_RETRIES;
        while (retry != 0)
        {
            status = EraseFlashSector_AT(sectorIndex);
            if (status == 0)
            {
                break;
            }
            retry--;
        }
        sectorIndex++;
        if (status != 0)
        {
            break;
        }
    }

    REG_WAITCNT = (REG_WAITCNT & ~(3 << 0)) | (3 << 0);
    return status;
}

/*
 * Writes one small AT-type flash sector from source, with interrupts disabled during the write,
 * and waits for the chip to confirm it.
 */
u16 ProgramFlashSector_AT(u16 sector, u8 *source)
{
    u32 i;
    u8 *dest;
    u16 ime;

    dest = (u8 *)((sector << gFlashDriverAtSmallSectors.sectorShift) + FLASH_BASE);
    ime = REG_IME;
    REG_IME = 0;
    FLASH_UNLOCK_1 = FLASH_VAL_UNLOCK_1;
    FLASH_UNLOCK_2 = FLASH_VAL_UNLOCK_2;
    FLASH_UNLOCK_1 = FLASH_VAL_PROGRAM_COMMAND;
    for (i = gFlashDriverAtSmallSectors.sectorSize; i != 0; i--)
    {
        *dest++ = *source++;
    }
    dest--; /* the status is polled at the last byte written, compared with its source */
    source--;
    REG_IME = ime;
    return gPollFlashStatus(1, dest, *source);
}

/*
 * Writes a 4 KB block (0-15) of an AT-type chip from source, one small sector at a time, trying
 * each one up to twice.
 */
u16 ProgramFlash4KB_AT(u16 sector, u8 *source)
{
    u16 sectorIndex;
    u16 status;
    u16 readFlash1Buffer[0x20];
    u16 retry;

    if (sector > MAX_BLOCK_NUMBER)
    {
        return FLASH_ERROR_SECTOR_OUT_OF_RANGE;
    }

    SetReadFlash1(readFlash1Buffer);
    REG_WAITCNT = (REG_WAITCNT & ~(3 << 0)) | gFlashDriverAtSmallSectors.waitState;

    sectorIndex = sector << 5;
    gFlashBytesRemaining = gFlashDriverAt4KBSectors.sectorSize;

    while (gFlashBytesRemaining != 0)
    {
        retry = SECTOR_RETRIES;
        while (retry != 0)
        {
            status = ProgramFlashSector_AT(sectorIndex, source);
            if (status == 0)
            {
                break;
            }
            retry--;
        }
        if (status != 0)
        {
            break;
        }
        gFlashBytesRemaining -= gFlashDriverAtSmallSectors.sectorSize;
        source += gFlashDriverAtSmallSectors.sectorSize;
        sectorIndex++;
    }

    REG_WAITCNT = (REG_WAITCNT & ~(3 << 0)) | (3 << 0);
    return status;
}
