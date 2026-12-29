/*
 * Transfer queue: deferred memory copies, clears and decompressions, plus the BIOS copy and
 * decompression helpers that carry them out.
 */

#include "system.h"
#include "text.h"
#include "lib.h"

#define TRANSFER_QUEUE_SIZE 48

/* Operation stored in a transfer queue entry. */
enum
{
    TRANSFER_COPY = 0,
    TRANSFER_COPY_ALWAYS = 1,
    TRANSFER_CPU_SET = 2,
    TRANSFER_DECOMPRESS = 3,
    TRANSFER_CLEAR16 = 4,
    TRANSFER_CLEAR32 = 5
};

/* One queued transfer: source or address, destination, size in bytes and operation. */
struct TransferQueueEntry
{
    u32 src;
    u32 dest;
    volatile u16 size;
    volatile u8 type;
    u8 unused;
};

extern struct TransferQueueEntry gTransferQueue[TRANSFER_QUEUE_SIZE];
extern volatile u16 gTransferQueueCount;
extern void (*gDecompressFunctions[])(u8 *, s32);

/* Palette entry 0, the backdrop color. */
#define BACKDROP_COLOR (*(vu16 *)0x05000000)

/* Bit 24 of a BIOS CpuSet or CpuFastSet count: use the source value for every destination. */
#define BIOS_FILL_FLAG 0x01000000

/* A decompression destination is in VRAM when this offset is at most VRAM_LAST_OFFSET. */
#define VRAM_OFFSET      0xFA000000 /* -0x06000000 */
#define VRAM_LAST_OFFSET 0x17FFF

/*
 * Compression type in the high nibble of the first byte. The routine index has two entries per
 * type: one for normal memory and one for VRAM.
 */
#define DECOMP_TYPE_MASK  0xF0
#define DECOMP_TYPE_SHIFT 3

/* Byte counts narrowed to 16 bits and divided for the BIOS unit counts. */
#define HALFWORD_COUNT(size) ((u32)((size) << 16) >> 17)
#define WORD_COUNT(size)     ((u32)((size) << 16) >> 18)

/* CpuFastSet works in 32-byte blocks. */
#define FAST_COPY_BLOCK_SIZE 32
#define FAST_COPY_MASK       ((FAST_COPY_BLOCK_SIZE - 1) << 16)

/* Positions of the debug text columns on screen. */
#define DEBUG_COUNT_X    8
#define DEBUG_SRC_X      0x40
#define DEBUG_DEST_X     0x84
#define DEBUG_SIZE_X     0x98
#define DEBUG_ROW_Y      8
#define DEBUG_ROW_HEIGHT 8

/* Returns the number of entries waiting in the transfer queue. */
s32 GetTransferQueueCount(void)
{
    return (s16)gTransferQueueCount;
}

/* Returns the sum of the sizes of all entries waiting in the transfer queue. */
s16 GetTransferQueueTotalSize(void)
{
    s16 i;
    u16 total;
    u16 size;

    total = 0;
    if (gTransferQueueCount == 0)
        return 0;
    for (i = gTransferQueueCount - 1; i >= 0; i--)
    {
        size = gTransferQueue[i].size;
        total = size + total;
    }
    return total;
}

/* Sets the transfer queue count to 0 and clears its 48 entries. */
void ClearTransferQueue(void)
{
    u16 i;
    struct TransferQueueEntry *entry;
    vu16 *entrySize;
    vu8 *entryType;
    u16 sizeValue;
    u8 typeValue;

    gTransferQueueCount = 0;
    i = 0;
    do
    {
        entry = &gTransferQueue[i];
        entry->src = 0;
        *(u32 *)((u8 *)&gTransferQueue + 4 + i * 12) = 0;
        entrySize = (vu16 *)&entry->size;
        sizeValue = *entrySize;
        *entrySize = 0;
        entryType = (vu8 *)&entry->type;
        typeValue = *entryType;
        *entryType = 0;
        i++;
    } while (i <= TRANSFER_QUEUE_SIZE - 1);
}

/* Copies size bytes from source to dest in 16-bit units with the BIOS. */
void CopyMemory16(s32 source, s32 dest, s32 size)
{
    CpuSet((void *)source, (void *)dest, HALFWORD_COUNT(size));
}

/*
 * Copies size bytes from source to dest, using the fast BIOS copy when the size is a multiple of 32
 * and the 16-bit copy otherwise.
 */
void CopyMemory(s32 source, s32 dest, s32 size)
{
    u32 shiftedSize;

    shiftedSize = size << 16;
    if (FAST_COPY_MASK & shiftedSize)
    {
        CpuSet((void *)source, (void *)dest, shiftedSize >> 17);
        return;
    }
    CpuFastSet((void *)source, (void *)dest, shiftedSize >> 18);
}

/* Copies size bytes from source to dest with the fast BIOS copy, which works in blocks of 32 bytes. */
void CopyMemoryFast(s32 source, s32 dest, s32 size)
{
    CpuFastSet((void *)source, (void *)dest, WORD_COUNT(size));
}

/*
 * Decompresses source into a temporary buffer of size bytes, copies the result to dest, then frees
 * the buffer.
 */
void DecompressViaTempBuffer(s32 source, s32 dest, s32 size)
{
    s32 buffer;

    buffer = (s32)AllocateMemory(size);
    Decompress((u8 *)source, buffer);
    ((s32 (*)(s32, s32, u16))CopyMemory)(buffer, dest, (s16)size);
    FreeMemory(buffer);
}

/*
 * Decompresses data at once by passing the current arguments straight to Decompress, without
 * using the transfer queue.
 */
void DecompressNow(void)
{
    ((s32 (*)())Decompress)();
}

/*
 * Decompresses data from source to dest, choosing the BIOS routine from the type in the data header
 * and from whether the destination is in video memory.
 */
void Decompress(u8 *source, s32 dest)
{
    s32 indexOffset;

    if ((u32)(dest + VRAM_OFFSET) <= VRAM_LAST_OFFSET)
        indexOffset = 0;
    else
        indexOffset = 1;
    gDecompressFunctions[indexOffset + ((u32)(DECOMP_TYPE_MASK & (u32)*source) >> DECOMP_TYPE_SHIFT)](source,
                                                                                                      dest);
}

/*
 * Adds a decompression (source, dest) to the transfer queue; returns its index, or -1 if the
 * 48-entry queue is full.
 */
s16 QueueDecompress(u32 source, u32 dest)
{
    if (gTransferQueueCount == TRANSFER_QUEUE_SIZE)
        return -1;

    gTransferQueue[(s16)gTransferQueueCount].src = source;
    gTransferQueue[(s16)gTransferQueueCount].dest = dest;
    gTransferQueue[(s16)gTransferQueueCount].type = TRANSFER_DECOMPRESS;
    gTransferQueueCount++;
    return gTransferQueueCount - 1;
}

/*
 * Queues zero-filling of a memory area (address, size in bytes) by 16-bit writes; returns the
 * index or -1 if the queue is full.
 */
s32 QueueClear16(u32 address, s32 size)
{
    s32 index;

    if (gTransferQueueCount != TRANSFER_QUEUE_SIZE)
    {
        gTransferQueue[(s16)gTransferQueueCount].src = address;
        gTransferQueue[(s16)gTransferQueueCount].size = size;
        gTransferQueue[(s16)gTransferQueueCount].type = TRANSFER_CLEAR16;
        gTransferQueueCount++;
        index = (s16)(gTransferQueueCount - 1);
    }
    else
    {
        index = -1;
    }
    return index;
}

/*
 * Queues zero-filling of a memory area (address, size in bytes) by fast 32-bit writes; returns the
 * index or -1 if the queue is full.
 */
s32 QueueClear32(u32 address, s32 size)
{
    if (gTransferQueueCount == TRANSFER_QUEUE_SIZE)
        return -1;

    gTransferQueue[(s16)gTransferQueueCount].src = address;
    gTransferQueue[(s16)gTransferQueueCount].size = size;
    gTransferQueue[(s16)gTransferQueueCount].type = TRANSFER_CLEAR32;
    gTransferQueueCount++;
    return (s16)(gTransferQueueCount - 1);
}

/*
 * Queues a memory copy (source, dest, size in bytes), or does it at once when immediate mode is on;
 * returns the index or -1 if the queue is full.
 */
s32 QueueCopy(const void *source, void *dest, u16 size)
{
    if (gCopyImmediately != 0)
    {
        CopyMemory((s32)source, (s32)dest, size);
        return 0;
    }
    if (gTransferQueueCount == TRANSFER_QUEUE_SIZE)
        return -1;

    gTransferQueue[(s16)gTransferQueueCount].src = (u32)source;
    gTransferQueue[(s16)gTransferQueueCount].dest = (u32)dest;
    gTransferQueue[(s16)gTransferQueueCount].size = size;
    gTransferQueue[(s16)gTransferQueueCount].type = TRANSFER_COPY;
    gTransferQueueCount++;
    return (s16)(gTransferQueueCount - 1);
}

/*
 * Queues a memory copy (source, dest, size in bytes) even when immediate mode is on; entry type 1,
 * carried out exactly like type 0.
 */
s32 QueueCopyAlways(u32 source, u32 dest, u16 size)
{
    if (gTransferQueueCount == TRANSFER_QUEUE_SIZE)
        return -1;

    gTransferQueue[(s16)gTransferQueueCount].src = source;
    gTransferQueue[(s16)gTransferQueueCount].dest = dest;
    gTransferQueue[(s16)gTransferQueueCount].size = size;
    gTransferQueue[(s16)gTransferQueueCount].type = TRANSFER_COPY_ALWAYS;
    gTransferQueueCount++;
    return (s16)(gTransferQueueCount - 1);
}

/*
 * Queues a memory copy (source, dest, size in bytes) to be done with the BIOS CpuSet routine.
 */
s32 QueueCpuCopy(u32 source, u32 dest, u16 size)
{
    if (gTransferQueueCount == TRANSFER_QUEUE_SIZE)
        return -1;

    gTransferQueue[(s16)gTransferQueueCount].src = source;
    gTransferQueue[(s16)gTransferQueueCount].dest = dest;
    gTransferQueue[(s16)gTransferQueueCount].size = size;
    gTransferQueue[(s16)gTransferQueueCount].type = TRANSFER_CPU_SET;
    gTransferQueueCount++;
    return (s16)(gTransferQueueCount - 1);
}

/*
 * Carries out all queued copies, clears and decompressions from last to first, empties the queue,
 * then sets the backdrop color to black; does nothing if the queue is empty.
 */
void FlushTransferQueue(void)
{
    volatile u16 zero16;
    u32 zero32;

    if (gTransferQueueCount == 0)
        return;
    gTransferQueueCount--;
    while ((s16)gTransferQueueCount >= 0)
    {
        switch (gTransferQueue[(s16)gTransferQueueCount].type)
        {
        case TRANSFER_COPY:
        case TRANSFER_COPY_ALWAYS:
            CopyMemory(gTransferQueue[(s16)gTransferQueueCount].src,
                       gTransferQueue[(s16)gTransferQueueCount].dest,
                       gTransferQueue[(s16)gTransferQueueCount].size);
            break;
        case TRANSFER_CPU_SET:
            CpuSet((void *)gTransferQueue[(s16)gTransferQueueCount].src,
                   (void *)gTransferQueue[(s16)gTransferQueueCount].dest,
                   gTransferQueue[(s16)gTransferQueueCount].size >> 1);
            break;
        case TRANSFER_DECOMPRESS:
            Decompress((u8 *)gTransferQueue[(s16)gTransferQueueCount].src,
                       gTransferQueue[(s16)gTransferQueueCount].dest);
            break;
        case TRANSFER_CLEAR16:
            zero16 = 0;
            CpuSet((void *)&zero16, (void *)gTransferQueue[(s16)gTransferQueueCount].src,
                   (gTransferQueue[(s16)gTransferQueueCount].size >> 1) | BIOS_FILL_FLAG);
            break;
        case TRANSFER_CLEAR32:
            zero32 = 0;
            CpuFastSet(&zero32, (void *)gTransferQueue[(s16)gTransferQueueCount].src,
                       (gTransferQueue[(s16)gTransferQueueCount].size >> 2) | BIOS_FILL_FLAG);
            break;
        }
        gTransferQueueCount--;
    }
    ClearTransferQueue();
    BACKDROP_COLOR = 0;
}

/*
 * Debug display: draws in hexadecimal the number of queued transfers, then the source, destination
 * and a value computed from size and type for the first four entries.
 */
void DrawTransferQueueDebug(void)
{
    s32 i;

    DrawDebugHexNumber(DEBUG_COUNT_X, 0, (s16)gTransferQueueCount);
    for (i = 0; i < 4; i++)
    {
        ((void (*)(u32, u16, u32))DrawDebugHexNumber)(DEBUG_SRC_X, i * DEBUG_ROW_HEIGHT + DEBUG_ROW_Y,
                                                      gTransferQueue[i].src);
        ((void (*)(u32, u16, u32))DrawDebugHexNumber)(DEBUG_DEST_X, i * DEBUG_ROW_HEIGHT + DEBUG_ROW_Y,
                                                      gTransferQueue[i].dest);
        ((void (*)(u32, u16, u32))DrawDebugHexNumber)(DEBUG_SIZE_X, i * DEBUG_ROW_HEIGHT + DEBUG_ROW_Y,
                                                      gTransferQueue[i].size * (gTransferQueue[i].type + 1)
                                                          * 2);
    }
}
