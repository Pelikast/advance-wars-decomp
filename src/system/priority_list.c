/*
 * Priority list: entries sorted by ascending priority, stored in a fixed array and linked in
 * order. It is used for the tasks that run every frame.
 */

#include "system.h"

#define PRIORITY_LIST_FLAG_FIRST_REMOVED 0x01 /* bit 0 of flags: the first entry was removed during a walk */
#define PRIORITY_LIST_MAX_PRIORITY       255  /* highest priority byte, after which shifts clamp */

/* Returns the index of the first unused entry of a priority list, or -1 if it is full. */
s32 FindFreeEntryIndex(struct PriorityList *list)
{
    struct PriorityListEntry *entry;
    s32 i;

    entry = list->entries;
    for (i = 0; i < list->capacity; entry++, i++)
    {
        if (entry->value == 0)
            return i;
    }
    return -1;
}

/*
 * Fills the unused entry index with a value and a priority and links it into the priority list in
 * ascending order, after entries of equal priority; returns the index, or -1 if it is in use.
 */
s32 InsertEntryAtIndex(struct PriorityList *list, s32 index, s32 entryValue, s32 priority)
{
    struct PriorityListEntry *current = list->firstEntry;
    struct PriorityListEntry *previous = NULL;

    if (((struct PriorityListEntry *)list->entries)[index].value != 0)
    {
        return -1;
    }
    ((struct PriorityListEntry *)list->entries)[index].value = entryValue;
    ((struct PriorityListEntry *)list->entries)[index].priority = priority;
    if (list->entryCount != 0)
    {
        struct PriorityListEntry *entries = list->entries;
        for (;;)
        {
            if (current->priority > priority)
            {
                if (previous == NULL)
                {
                    list->firstEntry = &entries[index];
                }
                else
                {
                    previous->next = &entries[index];
                }
                entries[index].next = current;
                break;
            }
            if (current->next == NULL)
            {
                entries[index].next = NULL;
                current->next = &entries[index];
                break;
            }
            previous = current;
            current = current->next;
        }
    }
    else
    {
        ((struct PriorityListEntry *)list->entries)[index].next = NULL;
    }
    do
    {
        list->entryCount++;
    } while (0);
    return index;
}

/*
 * Empties the priority list and gives it the entry storage, which holds the given number of
 * entries of 12 bytes.
 */
void InitPriorityList(struct PriorityList *list, struct PriorityListEntry *entries, s32 count)
{
    struct PriorityListEntry *entry;
    s32 capacity;
    s32 zero;

    entry = entries;
    capacity = count;
    count = 0;
    list->flags = count;
    list->currentEntry = count;
    list->capacity = capacity;
    list->entryCount = count;
    list->entries = entry;
    list->firstEntry = entry;
    if (capacity > 0)
    {
        zero = 0;
        count = capacity;
        do
        {
            entry->value = zero;
            entry++;
            count -= 1;
        } while (count != 0);
    }
}

/*
 * Moves to the first entry of a priority list and returns its value (the function, for tasks), or
 * 0 if the list is empty.
 */
s32 GetFirstEntryValue(struct PriorityList *list)
{
    s32 firstValue;

    if (list->entryCount != 0)
    {
        list->flags = list->flags & (u8)~PRIORITY_LIST_FLAG_FIRST_REMOVED;
        list->currentEntry = list->firstEntry;
        firstValue = ((struct PriorityListEntry *)list->firstEntry)->value;
    }
    else
    {
        firstValue = 0;
    }
    return firstValue;
}

/*
 * Moves to the next entry of a priority list and returns its value, or 0 at the end; restarts at
 * the head if the current first entry was just removed.
 */
s32 GetNextEntryValue(struct PriorityList *list)
{
    struct PriorityListEntry *current;
    struct PriorityListEntry *next;

    current = list->currentEntry;
    if (current != NULL)
    {
        if (list->flags & 1)
        {
            list->flags = list->flags & 0xFE;
            return GetFirstEntryValue(list);
        }
        next = current->next;
        list->currentEntry = next;
        if (next != NULL)
        {
            return next->value;
        }
        goto block_5;
    }
block_5:
    return 0;
}

/*
 * Adds a value with a priority to the priority list using a free entry; returns its index, or -1
 * if the list is full.
 */
s32 AddEntry(struct PriorityList *list, s32 entryValue, s32 priority)
{
    s32 index = FindFreeEntryIndex(list);

    if (index == -1)
        return index;
    return InsertEntryAtIndex(list, index, entryValue, priority);
}

/*
 * Unlinks entry index from a priority list and marks it unused, keeping any walk in progress valid;
 * returns 0, or -1 if the entry was unused.
 */
s32 RemoveEntry(struct PriorityList *list, s32 index)
{
    struct PriorityListEntry *entries;
    struct PriorityListEntry *currentEntry;
    struct PriorityListEntry *entry;
    s32 i;

    if (((struct PriorityListEntry *)list->entries)[index].value == 0 || index == -1)
        return -1;

    ((struct PriorityListEntry *)list->entries)[index].value = 0;
    i = 0;
    entries = list->entries;
    currentEntry = list->currentEntry;

    if (i < list->capacity)
    {
        struct PriorityListEntry *base = entries;
        s32 k = index * 3;
        entry = entries;
        do
        {
            if (entry->value != 0 && entry->next == (struct PriorityListEntry *)((u8 *)entries + k * 4))
            {
                if (entry->next == currentEntry)
                    list->currentEntry = entry;
                entry->next = ((struct PriorityListEntry *)(k * 4 + (u8 *)base))->next;
                list->entryCount--;
                return 0;
            }
            entry++;
            i++;
        } while (i < list->capacity);
    }

    if (list->firstEntry == currentEntry)
        list->flags |= PRIORITY_LIST_FLAG_FIRST_REMOVED;

    if (--list->entryCount != 0)
        list->firstEntry = entries[index].next;
    else
        list->firstEntry = entries;

    return 0;
}

/*
 * Returns the index of the entry currently being visited in a priority list, or -1 if there is
 * none.
 */
u32 GetCurrentEntryIndex(struct PriorityList *list)
{
    s32 current;

    current = (s32)list->currentEntry;
    if (current == 0)
    {
        return -1U;
    }
    return (u32)(current - (s32)list->entries) / sizeof(struct PriorityListEntry);
}

/*
 * Returns the priority of the entry currently being visited in a priority list, or -1 if there is
 * none.
 */
s32 GetCurrentEntryPriority(struct PriorityList *list)
{
    struct PriorityListEntry *current;

    current = list->currentEntry;
    if (current == NULL)
    {
        return -1U;
    }
    return current->priority;
}

/*
 * Returns the largest entryPriority number stored in the entries of a entryPriority list, without checking
 * whether they are in use.
 */
u8 GetMaxEntryPriority(struct PriorityList *list)
{
    u8 maxPriority;
    s32 capacity;
    s32 entryPriority;
    u32 entriesLeft;
    struct PriorityListEntry *entry;

    maxPriority = 0;
    entry = list->entries;
    capacity = list->capacity;
    if (maxPriority < capacity)
    {
        entriesLeft = capacity;
        do
        {
            entryPriority = entry->priority;
            if (maxPriority < entryPriority)
            {
                maxPriority = entryPriority;
            }
            entry++;
            entriesLeft -= 1;
        } while (entriesLeft != 0);
    }
    return maxPriority;
}

/*
 * Adds a signed amount to the priority byte of every used entry of the priority list, clamping
 * each result to 0-255.
 */
void ShiftAllEntryPriorities(struct PriorityList *list, s32 delta)
{
    struct PriorityListEntry *entry;
    s32 i;

    entry = list->entries;
    for (i = 0; i < list->capacity; entry++, i++)
    {
        if (entry->value != 0)
        {
            if (delta >= 0)
            {
                if (entry->priority + delta >= PRIORITY_LIST_MAX_PRIORITY)
                    entry->priority = PRIORITY_LIST_MAX_PRIORITY;
                else
                    entry->priority += delta;
            }
            else
            {
                if (entry->priority + delta < 0)
                    entry->priority = 0;
                else
                    entry->priority += delta;
            }
        }
    }
}

/*
 * Takes an entry out of the priority list, shifts the priority of all the others by the given
 * amount, then puts the entry back with its old priority; returns its index, or -1 on failure.
 */
s32 ShiftOtherEntryPriorities(struct PriorityList *list, s32 index, s32 delta)
{
    struct PriorityListEntry saved;
    struct PriorityListEntry *entry;
    s32 entries;
    s32 entryValue;
    s32 zero;

    zero = 0;
    entries = (s32)list->entries;
    entry = (struct PriorityListEntry *)(((index * 2) * 6) + entries);
    entryValue = entry->value;
    if (entryValue != zero)
    {
        saved.value = entryValue;
        saved.priority = entry->priority;
        if (RemoveEntry(list, index) == 0)
        {
            ShiftAllEntryPriorities(list, delta);
            return InsertEntryAtIndex(list, index, saved.value, saved.priority);
        }
    }
    return -1;
}

/* Returns the priority byte of an entry in the priority list, or -1 if the entry is unused. */
u32 GetEntryPriority(struct PriorityList *list, s32 index)
{
    struct PriorityListEntry *entry;
    u32 entries;

    entries = (u32)list->entries;
    entry = (struct PriorityListEntry *)(index * 0xC + entries);
    if (entry->value == 0)
    {
        return -1U;
    }
    return entry->priority;
}

/*
 * Changes the priority of an entry by removing it from the priority list and inserting it again
 * at the same index; returns the index, or -1 on failure.
 */
s32 SetEntryPriority(struct PriorityList *list, s32 index, s32 priority)
{
    struct PriorityListEntry saved;
    s32 entryValue;

    entryValue = ((struct PriorityListEntry *)list->entries)[index].value;
    if (entryValue != 0)
    {
        saved.value = entryValue;
        if (RemoveEntry(list, index) == 0)
        {
            return InsertEntryAtIndex(list, index, saved.value, priority);
        }
    }
    return -1;
}

/*
 * Meant to change the priority of an entry by a relative amount by removing and reinserting it,
 * but the old priority is read from a stack entry that is never filled in; no direct caller.
 */
s32 AdjustEntryPriority(struct PriorityList *list, s32 index, s32 delta)
{
    struct PriorityListEntry saved;
    s32 entryValue;

    entryValue = ((struct PriorityListEntry *)list->entries)[index].value;
    if (entryValue != 0)
    {
        saved.value = entryValue;
        if (RemoveEntry(list, index) == 0)
        {
            return InsertEntryAtIndex(list, index, saved.value, saved.priority + delta);
        }
    }
    return -1;
}

/*
 * Walks the linked priority list looking for the entry whose stored entryValue equals the given one
 * and returns its index, or -1 if it is not found.
 */
u32 FindEntryIndex(struct PriorityList *list, s32 entryValue)
{
    struct PriorityListEntry *entry;

    if (list->entryCount == 0)
        return -1U;

    entry = list->firstEntry;
    do
    {
        if (entry == NULL)
            return -1U;
        if (entry->value == entryValue)
            return (u32)((u8 *)entry - (u8 *)list->entries) / 12U;
        entry = entry->next;
    } while (1);
}
