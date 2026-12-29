/*
 * Sprite queue: a linked list of sprite entries sorted by priority, with
 * insertion, removal and reset.
 */

#include "graphics.h"

/* One node of the sprite queue. */
struct SpriteQueueNode
{
    struct SpriteQueueEntry *entry;
    struct SpriteQueueNode *next;
    s16 priority;
};

/* Number of queued entries and first node of the sprite queue. */
struct SpriteQueueList
{
    s16 count;
    u8 padding[2];
    struct SpriteQueueNode *first;
};

extern struct SpriteQueueNode gSpriteQueueNodes[];
extern struct SpriteQueueNode gSpriteQueueFreeNodes[];
extern struct SpriteQueueList gSpriteQueue2;

/* Highest index of the sprite queue node array. */
#define SPRITE_QUEUE_MAX_INDEX 0x80

/* Resets the sprite queue to empty and clears the entry of every node. Always returns 0. */
s32 ResetSpriteQueue(void)
{
    s16 i;
    struct SpriteQueueList *queue;

    for (i = 0; i <= SPRITE_QUEUE_MAX_INDEX; i++)
    {
        gSpriteQueueNodes[i].entry = NULL;
    }

    queue = &gSpriteQueue2;
    queue->first = NULL;
    queue->count = 0;
    gSpriteQueueNodes[0].next = NULL;
    return 0;
}

/*
 * Removes the first node of the sorted sprite queue and returns its entry as a
 * 32-bit value, or 0 if the queue is empty.
 */
s32 TakeNextQueuedSprite(void)
{
    struct SpriteQueueList *queue = &gSpriteQueue2;
    struct SpriteQueueNode *node = queue->first;

    if (node == NULL)
        return 0;
    queue->first = node->next;
    return (s32)node->entry;
}

/*
 * Inserts an entry in the sorted sprite queue by priority, before nodes of
 * equal priority. Returns 0, or -1 if the queue is full.
 */
s16 InsertInSpriteQueue(struct SpriteQueueEntry *entry, s16 priority)
{
    struct SpriteQueueNode *node;
    struct SpriteQueueNode *curr;
    struct SpriteQueueNode *prev;
    struct SpriteQueueNode *dummyNode;

    if (gSpriteQueue2.count > SPRITE_QUEUE_MAX_INDEX)
        return -1;

    node = &gSpriteQueueFreeNodes[gSpriteQueue2.count];
    node->entry = entry;
    node->priority = priority;

    curr = gSpriteQueueFreeNodes - 1;
    prev = NULL;

    while (1)
    {
        if (priority <= curr->priority)
        {
            node->next = curr;
            if (prev != NULL)
            {
                prev->next = node;
                node->next = curr;
                break;
            }
        }
        if (curr->next == NULL)
        {
            node->next = NULL;
            curr->next = node;
            break;
        }
        prev = curr;
        curr = curr->next;
    }

    gSpriteQueue2.count++;
    dummyNode = gSpriteQueueFreeNodes - 1;
    gSpriteQueue2.first = dummyNode->next;
    return 0;
}
