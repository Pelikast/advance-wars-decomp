/*
 * Progress flags: setting and testing the saved bits for owned maps, unlocked map categories,
 * unlocked COs, campaign progress and other unlock flags.
 */

#include "unit.h"
#include "save.h"

/* Sets or clears the owned bit of a map in the saved owned-maps bit array. */
void SetMapOwned(u32 mapNumber, u8 isOwned)
{
    gProgressFlags.ownedMaps[mapNumber >> 3] =
        (gProgressFlags.ownedMaps[mapNumber >> 3] & ~(1 << (7 & mapNumber))) | (isOwned << (7 & mapNumber));
}

/*
 * Finds the map number for a map data pointer, then sets or clears its owned bit. Used for the
 * maps sold in the shop.
 */
void SetShopMapOwned(s32 mapData, u8 isOwned)
{
    u32 mapNumber = FindMapNumberByData(mapData);

    gProgressFlags.ownedMaps[mapNumber >> 3] =
        (gProgressFlags.ownedMaps[mapNumber >> 3] & ~(1 << (7 & mapNumber))) | (isOwned << (7 & mapNumber));
}

/* Sets or clears a map category flag in the unlocked map categories bit array. */
void SetMapCategoryUnlocked(u32 category, u8 isUnlocked)
{
    gProgressFlags.unlockedMapCategories[category >> 3] =
        (gProgressFlags.unlockedMapCategories[category >> 3] & ~(1 << (7 & category)))
        | (isUnlocked << (7 & category));
}

/* Sets or clears the unlocked bit of a CO. */
void SetCoUnlocked(u32 coNumber, u8 isUnlocked)
{
    gProgressFlags.unlockedCos[coNumber >> 3] =
        (gProgressFlags.unlockedCos[coNumber >> 3] & ~(1 << (7 & coNumber))) | (isUnlocked << (7 & coNumber));
}

/* Sets or clears a campaign progress flag, read to choose the next mission. */
void SetCampaignFlag(u32 flagNumber, u8 isSet)
{
    gProgressFlags.campaignFlags[flagNumber >> 3] =
        (gProgressFlags.campaignFlags[flagNumber >> 3] & ~(1 << (7 & flagNumber)))
        | (isSet << (7 & flagNumber));
}

/* Sets or clears a general unlock flag. */
void SetUnlockFlag(u32 flagNumber, u8 isSet)
{
    gProgressFlags.unlockFlags[flagNumber >> 3] =
        (gProgressFlags.unlockFlags[flagNumber >> 3] & ~(1 << (7 & flagNumber)))
        | (isSet << (7 & flagNumber));
}

/* Returns nonzero if the map is owned. */
u8 IsMapOwned(u32 mapNumber)
{
    u8 flags = gProgressFlags.ownedMaps[mapNumber >> 3];

    return (1 << (7 & mapNumber)) & flags;
}

/*
 * Finds the map number for a map data pointer, then returns nonzero if that map is owned.
 */
s32 IsMapOwnedByData(s32 mapData)
{
    mapData = FindMapNumberByData(mapData);
    return gProgressFlags.ownedMaps[(u32)mapData >> 3] & (1 << (mapData & 7));
}

/* Returns nonzero if the map category is unlocked. */
s32 IsMapCategoryUnlocked(u32 category)
{
    u8 *progressFlags = &gProgressFlags;
    u8 *mapCategoryFlags = (category >> 3) + progressFlags;

    return (1 << (7 & category)) & *mapCategoryFlags;
}

/* Returns nonzero if the CO is unlocked. */
s32 IsCoUnlocked(u32 coNumber)
{
    return gProgressFlags.unlockedCos[coNumber >> 3] & (1 << (7 & coNumber));
}

/* Returns nonzero if the campaign flag is set. */
u8 GetCampaignFlag(s32 flagNumber)
{
    u32 number = flagNumber;
    u8 flags = gProgressFlags.campaignFlags[number >> 3];

    return (1 << (7 & number)) & flags;
}

/* Returns nonzero if the general unlock flag is set. */
u8 GetUnlockFlag(s32 flagNumber)
{
    return gProgressFlags.unlockFlags[(u32)flagNumber >> 3] & (1 << (7 & flagNumber));
}
