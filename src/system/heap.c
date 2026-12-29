/*
 * Heap allocation: creates the main heap, allocates and frees blocks, and reallocates memory,
 * including cleared and aligned allocations.
 */

#include "system.h"
#include "lib.h"

#define HEAP_ALIGNMENT         0x10
#define HEAP_BLOCK_HEADER_SIZE 0x10

struct HeapBlock
{
    struct HeapBlock *next;
    u32 size;
    u32 used;
    u32 reserved;
};

extern struct HeapBlock *gHeap2;
extern struct HeapBlock *gReallocatedBlock;

/*
 * Turns the memory at start, size bytes long, into a heap holding one free block aligned to 16
 * bytes; returns the address of the block, or -1 if the memory is too small.
 */
s32 CreateHeap(s32 start, u32 size)
{
    struct HeapBlock *block;
    s32 offset;
    s32 result;

    if (size > 0x1F)
    {
        block = (struct HeapBlock *)((start + HEAP_ALIGNMENT - 1) & ~(HEAP_ALIGNMENT - 1));
        offset = (s32)block - start;
        size -= offset;
        block->next = NULL;
        block->size = size - HEAP_BLOCK_HEADER_SIZE;
        block->used = 0;
        block->reserved = size;
        result = (s32)block;
    }
    else
    {
        result = -1;
    }
    return result;
}

/*
 * Sets up the main heap by calling CreateHeap and remembers it in gHeap2; returns 0 on success
 * or -1 on failure.
 */
s32 InitHeap(void)
{
    struct HeapBlock **heap = &gHeap2;
    s32 result;

    result = ((s32 (*)())CreateHeap)();
    *heap = (struct HeapBlock *)result;
    if (result == -1)
    {
        return result;
    }
    return 0;
}

/*
 * Reserves requestedSize bytes in heap using the smallest free block that fits, splitting the
 * block when enough room is left; returns the memory, or NULL.
 */
void *AllocateFromHeap(struct HeapBlock *heap, u32 requestedSize)
{
    struct HeapBlock *best;
    struct HeapBlock *node;
    struct HeapBlock *bestNext;
    struct HeapBlock *next;
    u32 bestSize;
    u32 size;
    u32 total;

    best = NULL;
    node = heap;
    size = (requestedSize + HEAP_ALIGNMENT - 1) & ~(HEAP_ALIGNMENT - 1);
    total = size + HEAP_BLOCK_HEADER_SIZE;
    bestSize = 0;
    bestNext = NULL;
    if (size == 0)
    {
        return NULL;
    }
    for (;;)
    {
        if (node->used == 0)
        {
            if (node->size >= size)
            {
                if (bestSize > node->size || bestSize == 0)
                {
                    best = node;
                    bestSize = node->size;
                    bestNext = best->next;
                }
            }
        }
        next = node->next;
        if (next == NULL)
        {
            break;
        }
        node = next;
    }
    if (bestSize != 0)
    {
        if (bestSize >= size + 2 * HEAP_BLOCK_HEADER_SIZE)
        {
            best->next = (struct HeapBlock *)((u8 *)best + total);
            best->size = size;
            best->used = 1;
            node = best->next;
            node->next = bestNext;
            node->size = bestSize - total;
            node->used = 0;
        }
        else
        {
            best->next = bestNext;
            best->size = bestSize;
            best->used = 1;
        }
        return (u8 *)best + HEAP_BLOCK_HEADER_SIZE;
    }
    return NULL;
}

/*
 * Reserves size bytes in the main heap; returns the memory, or NULL if there is no heap or no
 * room.
 */
void *AllocateMemory(s32 size)
{
    if (gHeap2 == (struct HeapBlock *)-1)
    {
        return NULL;
    }
    return AllocateFromHeap(gHeap2, size);
}

/*
 * Gives memory back to heap and merges it with free neighbouring blocks; returns 1 if the memory
 * was NULL or already free, otherwise 0.
 */
s32 FreeToHeap(struct HeapBlock *heap, void *memory)
{
    struct HeapBlock *node;
    struct HeapBlock *best;
    struct HeapBlock *next;
    u32 size;

    if (memory == NULL)
    {
        return 1;
    }
    node = (struct HeapBlock *)((u8 *)memory - HEAP_BLOCK_HEADER_SIZE);
    best = node;
    if (node->used == 0)
    {
        return 1;
    }
    next = node->next;
    size = node->size;
    node = next;
    if (node != NULL && node->used == 0)
    {
        size += HEAP_BLOCK_HEADER_SIZE + node->size;
        next = node->next;
    }
    node = heap;
    for (;;)
    {
        if (node->next == best)
        {
            if (node->used == 0)
            {
                best = node;
                size += HEAP_BLOCK_HEADER_SIZE + best->size;
            }
            break;
        }
        if (node > best)
        {
            break;
        }
        if (node->next == NULL)
        {
            break;
        }
        node = node->next;
    }
    node = best;
    node->next = next;
    node->size = size;
    node->used = 0;
    return 0;
}

/* Gives memory back to the main heap. */
void FreeMemory(void *memory)
{
    if (gHeap2 != (struct HeapBlock *)-1)
    {
        FreeToHeap(gHeap2, memory);
    }
}

/*
 * Changes the size of memory to newSize bytes, moving and copying it if needed; allocates when
 * memory is NULL and frees when newSize is 0.
 */
s32 ReallocateMemory(u8 *memory, u32 newSize)
{
    u32 size;
    struct HeapBlock *block;
    struct HeapBlock *next;
    u32 total;
    u32 added;
    u8 *split;
    struct HeapBlock *newBlock;

    size = newSize;
    if (memory == NULL)
    {
        return (s32)AllocateMemory(size);
    }
    if (size == 0)
    {
        FreeMemory(memory);
        return 0;
    }
    size = (size + HEAP_ALIGNMENT - 1) & ~(HEAP_ALIGNMENT - 1);
    block = (struct HeapBlock *)(memory - HEAP_BLOCK_HEADER_SIZE);
    gReallocatedBlock = block;
    if (block->used == 0)
    {
        return 0;
    }
    next = block->next;
    total = block->size;
    gReallocatedBlock = next;
    if (next != NULL && next->used == 0)
    {
        added = total + HEAP_BLOCK_HEADER_SIZE;
        total = added + next->size;
        next = next->next;
    }
    gReallocatedBlock = block;
    if (size > total)
    {
        block = (struct HeapBlock *)AllocateMemory(size);
        if (block == NULL)
        {
            return 0;
        }
        CopyMemory_StringMemory((u8 *)block, memory, size);
        FreeMemory(memory);
        return (s32)block;
    }
    if (size + 2 * HEAP_BLOCK_HEADER_SIZE < total)
    {
        split = memory + size;
        newBlock = (struct HeapBlock *)(split + HEAP_BLOCK_HEADER_SIZE);
        block->next = newBlock;
        block->size = size;
        gReallocatedBlock = newBlock;
        *(void **)(split + HEAP_BLOCK_HEADER_SIZE) = next;
        newBlock->size = total - size - HEAP_BLOCK_HEADER_SIZE;
        newBlock->used = 0;
    }
    else
    {
        block->next = next;
        block->size = total;
    }
    return (s32)memory;
}

/*
 * Reserves count * size bytes in the main heap and fills them with zeros; returns NULL on
 * failure.
 */
s8 *AllocateClearedMemory(s32 count, s32 size)
{
    s32 total;
    s32 i;
    s8 *memory;
    s8 *ptr;

    if ((gHeap2 == (struct HeapBlock *)-1)
        || ((total = count * size, memory = AllocateMemory(total), memory == NULL)))
    {
        return NULL;
    }
    ptr = memory;
    i = total - 1;
    if (i != -1)
    {
        do
        {
            *ptr = 0;
            ptr += 1;
            i -= 1;
        } while (i != -1);
    }
    return memory;
}

/*
 * Reserves size bytes in the main heap at an address that is a multiple of align; returns NULL
 * on failure.
 */
u32 *AllocateAlignedMemory(s32 align, u32 size)
{
    struct HeapBlock *best;
    u32 *data;
    struct HeapBlock *cur;
    u32 *bestNext;
    u32 *p;
    u32 bestSize;
    s32 mask;

    best = NULL;
    data = NULL;
    cur = gHeap2;
    if (cur == (struct HeapBlock *)-1 || size == 0)
    {
        return NULL;
    }
    if (align <= HEAP_ALIGNMENT)
    {
        return (u32 *)AllocateMemory(size);
    }
    size = (size + HEAP_ALIGNMENT - 1) & ~(HEAP_ALIGNMENT - 1);
    bestSize = 0;
    bestNext = NULL;
    mask = -align;
    while (1)
    {
        if (cur->used == 0)
        {
            p = (u32 *)((u32)((u8 *)cur + (align + HEAP_ALIGNMENT - 1)) & mask);
            if (p >= (u32 *)(cur + 1) && (u32)p + size < (u32)cur + cur->size)
            {
                if (bestSize > cur->size || bestSize == 0)
                {
                    data = p;
                    best = cur;
                    bestSize = cur->size;
                    bestNext = (u32 *)cur->next;
                }
            }
        }
        if (cur->next != NULL)
        {
            cur = cur->next;
        }
        else
        {
            break;
        }
    }
    if (bestSize != 0)
    {
        if (best != gHeap2)
        {
            if ((s32)data - (s32)best <= 2 * HEAP_BLOCK_HEADER_SIZE)
            {
                if (data - (u32 *)best > 0xF)
                {
                    cur = gHeap2;
                    while (cur->next != NULL)
                    {
                        if (cur->next == best)
                        {
                            cur->next = (struct HeapBlock *)(data - HEAP_BLOCK_HEADER_SIZE);
                            cur->size += HEAP_BLOCK_HEADER_SIZE;
                            break;
                        }
                        cur = cur->next;
                    }
                }
            }
            else
            {
                cur = best;
                cur->next = (struct HeapBlock *)(data - 4);
                cur->size = (s32)data - (s32)best - 2 * HEAP_BLOCK_HEADER_SIZE;
                cur->used = 0;
            }
        }
        else
        {
            cur = best;
            cur->next = (struct HeapBlock *)(data - 4);
            cur->size = (data - (u32 *)best) * sizeof(u32) - 2 * HEAP_BLOCK_HEADER_SIZE;
            cur->used = 0;
        }
        p = data - 4;
        if (bestSize >= size + 2 * HEAP_BLOCK_HEADER_SIZE)
        {
            ((struct HeapBlock *)p)->next = (struct HeapBlock *)((u32)data + size);
            ((struct HeapBlock *)p)->size = size;
            ((struct HeapBlock *)p)->used = 1;
            cur = ((struct HeapBlock *)p)->next;
            cur->next = (struct HeapBlock *)bestNext;
            cur->size = bestSize - size - (data - (u32 *)best) * sizeof(u32);
            cur->used = 0;
        }
        else
        {
            ((struct HeapBlock *)p)->next = (struct HeapBlock *)bestNext;
            ((struct HeapBlock *)p)->size = bestNext - data;
            ((struct HeapBlock *)p)->used = 1;
        }
        return data;
    }
    return NULL;
}
