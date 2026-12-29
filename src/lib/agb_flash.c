/*
 * Save flash routines: chip identification, reads of bytes and sectors, sector verification and
 * the timeout timer used while polling the chip.
 */

#include "save.h"
#include "lib.h"

#define SAVE_FLASH_BASE             0x0E000000
#define SAVE_FLASH_UNLOCK_ADDRESS_1 0x5555
#define SAVE_FLASH_UNLOCK_ADDRESS_2 0x2AAA
#define SAVE_FLASH_UNLOCK_COMMAND_1 0xAA
#define SAVE_FLASH_UNLOCK_COMMAND_2 0x55
#define SAVE_FLASH_COMMAND_READ_ID  0x90
#define SAVE_FLASH_COMMAND_RESET    0xF0
#define SAVE_FLASH_DELAY            0x157C
#define SAVE_FLASH_CHIP_ID          0x1CC2
#define SAVE_FLASH_TIMEOUT_ERROR    0xC000

#define REG_WAITCNT_LOCAL     (*(vu16 *)0x04000204)
#define REG_IME_LOCAL         (*(vu16 *)0x04000208)
#define REG_IE_LOCAL          (*(vu16 *)0x04000200)
#define FLASH_TIMER_BASE      0x04000100
#define FLASH_TIMER_INTERRUPT (1 << 3)

/* Description of the save flash chip read by IdentifyFlash_1M, with its maker and device ids. */
struct FlashChipInfo
{
    u8 filler00[4];
    u32 sectorSize;
    u8 sectorShift;
    u8 filler09[7];
    u16 writeWaitState;
    u8 filler12[2];
    union
    {
        struct
        {
            u8 makerId;
            u8 deviceId;
        } separate;
        u16 joined;
    } ids;
};

/* Description of one supported save flash chip and its access routines. */
struct FlashChip
{
    u16 (*programSector)(u16, s32);
    u16 (*eraseChip)();
    u16 (*eraseSector)(u16);
    u16 (*pollStatus)(u8, u8 *, u8);
    u16 *maxTimes;
    struct FlashChipInfo info;
};

/* Layout of the 1M flash chip description table, only the sector size and shift are used. */
struct FlashChipLE
{
    u8 filler00[0x18];
    u32 sectorSize;
    u8 sectorShift;
};

extern struct FlashChip *gFlashChips[];
extern u16 *gFlashMaxTimes;
extern u16 gFlashSavedInterruptEnable;
extern u16 gFlashTimeoutCounter;
extern u8 gFlashTimeoutFlag;
extern u8 gFlashTimerNumber;
extern vu16 *gFlashTimerRegister;
extern u8 (*gReadFlashByte)(u8 *);
extern struct FlashChipLE gFlashChipLE;

#define READ_FLASH_1_BUFFER_SIZE  0x20
#define READ_FLASH_BUFFER_SIZE    0x40
#define VERIFY_FLASH_BUFFER_SIZE  0x80
#define FLASH_INFO_CHIP_ID_OFFSET 0x14

/*
 * Puts the save flash chip in ID mode and returns its device ID in the high byte and maker ID in
 * the low byte.
 */
u16 ReadFlashID(void)
{
    u16 chipId;
    u16 readFlash1Buffer[0x20];
    u8 (*readFlash)(u32);
    u16 delay;

    SetReadFlash1(readFlash1Buffer);
    readFlash = (u8 (*)(u32))((u8 *)readFlash1Buffer + 1);
    *(vu8 *)(SAVE_FLASH_BASE + SAVE_FLASH_UNLOCK_ADDRESS_1) = SAVE_FLASH_UNLOCK_COMMAND_1;
    *(vu8 *)(SAVE_FLASH_BASE + SAVE_FLASH_UNLOCK_ADDRESS_2) = SAVE_FLASH_UNLOCK_COMMAND_2;
    *(vu8 *)(SAVE_FLASH_BASE + SAVE_FLASH_UNLOCK_ADDRESS_1) = SAVE_FLASH_COMMAND_READ_ID;
    delay = SAVE_FLASH_DELAY;
    while (delay != 0)
        delay--;
    chipId = readFlash(SAVE_FLASH_BASE + 1) << 8;
    chipId |= readFlash(SAVE_FLASH_BASE);
    *(vu8 *)(SAVE_FLASH_BASE + SAVE_FLASH_UNLOCK_ADDRESS_1) = SAVE_FLASH_UNLOCK_COMMAND_1;
    *(vu8 *)(SAVE_FLASH_BASE + SAVE_FLASH_UNLOCK_ADDRESS_2) = SAVE_FLASH_UNLOCK_COMMAND_2;
    *(vu8 *)(SAVE_FLASH_BASE + SAVE_FLASH_UNLOCK_ADDRESS_1) = SAVE_FLASH_COMMAND_RESET;
    delay = SAVE_FLASH_DELAY;
    while (delay != 0)
        delay--;
    return chipId;
}

/*
 * Detects the save flash chip and installs its program, erase and polling routines; returns 0 if
 * recognised, 1 otherwise.
 */
u16 IdentifyFlash_1M(void)
{
    u16 notFound;
    u16 id;
    struct FlashChip **chip;

    REG_WAITCNT_LOCAL = (REG_WAITCNT_LOCAL & ~3) | 3;
    id = ReadFlashID();
    chip = gFlashChips;
    notFound = 1;
    for (;;)
    {
        if ((*chip)->info.ids.separate.makerId == 0)
            break;
        if (id == *(u16 *)&(*chip)->info.ids.separate)
        {
            notFound = 0;
            break;
        }
        chip++;
    }
    gProgramFlashSector = (*chip)->programSector;
    gEraseFlashChip = (*chip)->eraseChip;
    gEraseFlashSector = (*chip)->eraseSector;
    gPollFlashStatus = (*chip)->pollStatus;
    gFlashMaxTimes = (*chip)->maxTimes;
    gFlashInfo = (struct FlashInfo *)&(*chip)->info;
    return notFound;
}

/*
 * Timer interrupt handler that counts down the flash operation timeout and raises the timeout flag
 * at zero.
 */
void FlashTimerIntr(void)
{
    if (gFlashTimeoutCounter != 0 && --gFlashTimeoutCounter == 0)
        gFlashTimeoutFlag = 1;
}

/*
 * Chooses the hardware timer (0 to 3) used for flash timeouts and stores its interrupt handler at
 * handler; returns 1 if the timer number is invalid.
 */
s32 SetFlashTimerIntr(u8 timer, u32 *handler)
{
    if (timer > 3)
        return 1;
    gFlashTimerNumber = timer;
    gFlashTimerRegister = (vu16 *)((gFlashTimerNumber << 2) + FLASH_TIMER_BASE);
    *handler = (u32)FlashTimerIntr;
    return 0;
}

/*
 * Starts the timeout timer for a flash operation phase, using that phase's entry in the chip's
 * maximum time table.
 */
void StartFlashTimer(u8 phase)
{
    u16 *times;

    times = gFlashMaxTimes + phase * 3;
    gFlashSavedInterruptEnable = REG_IME_LOCAL;
    REG_IME_LOCAL = 1;
    REG_IE_LOCAL |= FLASH_TIMER_INTERRUPT << gFlashTimerNumber;
    gFlashTimeoutFlag = 0;
    gFlashTimeoutCounter = *times++;
    *gFlashTimerRegister++ = *times++;
    *gFlashTimerRegister-- = *times++;
}

/*
 * Stops the flash timeout timer, disables its interrupt and restores the saved interrupt master
 * enable.
 */
void StopFlashTimer(void)
{
    *gFlashTimerRegister++ = 0;
    *gFlashTimerRegister-- = 0;
    REG_IE_LOCAL &= ~(FLASH_TIMER_INTERRUPT << gFlashTimerNumber);
    REG_IME_LOCAL = gFlashSavedInterruptEnable;
}

/* Reads one byte of flash memory; meant to be copied to RAM and run there. */
u8 ReadFlash1(u8 *addr)
{
    return *addr;
}

/*
 * Copies the one-byte flash read routine into the RAM buffer dest and records its address for
 * later calls.
 */
void SetReadFlash1(u16 *dest)
{
    u16 i;
    u16 *routineSrc;

    gReadFlashByte = (u8 (*)(u8 *))((s32)dest + 1);

    routineSrc = (u16 *)ReadFlash1;
    routineSrc = (u16 *)((s32)routineSrc ^ 1);

    i = ((u32)SetReadFlash1 - (u32)ReadFlash1) >> 1;

    while (i != 0)
    {
        *dest++ = *routineSrc++;
        i--;
    }
}

/*
 * Waits until the flash byte at addr equals lastData; returns 0, or 0xC000 combined with the phase
 * on timeout.
 */
u16 PollingSR_512k_COMMON(u8 phase, u8 *addr, u8 lastData)
{
    u16 status;

    status = 0;
    StartFlashTimer(phase);
    while (1)
    {
        if (gReadFlashByte(addr) == lastData)
            break;
        if (gFlashTimeoutFlag)
        {
            if (gReadFlashByte(addr) == lastData)
                break;
            if (*(u16 *)((u8 *)gFlashInfo + 0x14) == SAVE_FLASH_CHIP_ID)
                *(vu8 *)(SAVE_FLASH_BASE + SAVE_FLASH_UNLOCK_ADDRESS_1) = SAVE_FLASH_COMMAND_RESET;
            status = phase | SAVE_FLASH_TIMEOUT_ERROR;
            break;
        }
    }
    StopFlashTimer();
    return status;
}

/* Copies size bytes from flash to dest; meant to be copied to RAM and run there. */
void ReadFlash_Core(u8 *src, u8 *dest, u32 size)
{
    while (size-- != 0)
    {
        *dest++ = *src++;
    }
}

/*
 * Reads size bytes from a flash sector, starting at offset, into dest, using a read routine copied
 * to the stack.
 */
void ReadFlash(u16 sector, u32 offset, u8 *dest, u32 size)
{
    u8 *flashAddress;
    u16 i;
    u16 buf[0x40];
    u16 *funcSrc;
    u16 *funcDst;
    void (*func)(u8 *, u8 *, u32);

    REG_WAITCNT_LOCAL = (REG_WAITCNT_LOCAL & ~3) | 3;
    funcSrc = (u16 *)ReadFlash_Core;
    funcSrc = (u16 *)((u32)funcSrc ^ 1);
    funcDst = buf;
    i = ((u32)ReadFlash - (u32)ReadFlash_Core) >> 1;
    while (i != 0)
    {
        *funcDst++ = *funcSrc++;
        i--;
    }
    func = (void (*)(u8 *, u8 *, u32))((u32)buf + 1);
    flashAddress = (u8 *)SAVE_FLASH_BASE + (sector << gFlashChipLE.sectorShift) + offset;
    func(flashAddress, dest, size);
}

/*
 * Compares source data with flash; returns 0 if identical, otherwise the address of the first
 * differing flash byte.
 */
u32 VerifyFlashSector_Core(u8 *expected, u8 *flash, u16 size)
{
    while (size-- != 0)
    {
        if (*flash++ != *expected++)
        {
            return (u32)(flash - 1);
        }
    }
    return 0;
}

/*
 * Checks that a whole flash sector matches expected; returns 0 if identical, otherwise the address of
 * the first difference.
 */
s32 VerifyFlashSector(u16 sector, u8 *expected)
{
    s32 addr;
    u16 i;
    u16 code[0x80];
    u16 *routineSrc;
    u16 *routineDst;
    u16 size;
    s32 (*func)(u8 *, s32, u16);
    s32 mismatchAddress;

    REG_WAITCNT_LOCAL = (REG_WAITCNT_LOCAL & ~3) | 3;

    routineSrc = (u16 *)((u32)VerifyFlashSector_Core + 1);
    routineSrc = (u16 *)((u32)routineSrc ^ 1);
    routineDst = code;
    i = (u16)((((u32)VerifyFlashSector + 1) - ((u32)VerifyFlashSector_Core + 1)) >> 1);

    while (i != 0)
    {
        *routineDst++ = *routineSrc++;
        i--;
    }

    func = (s32 (*)(u8 *, s32, u16))((u8 *)code + 1);
    addr = (sector << gFlashChipLE.sectorShift) + SAVE_FLASH_BASE;
    size = gFlashChipLE.sectorSize;
    mismatchAddress = func(expected, addr, size);
    return mismatchAddress;
}
