/*
 * The shop items: their status conditions, the building of the list of items for sale, and the
 * unlocking of all items when the save is initialized.
 */

#include "menu.h"
#include "save.h"

#define PROGRESS_STAGE_OFFSET 0x1D
#define END_OF_SHOP_ITEMS     0xFFFFFFFF

enum
{
    SHOP_STATUS_OWNED = -1,
    SHOP_STATUS_UNAVAILABLE = 0,
    SHOP_STATUS_FOR_SALE = 1
};

/* One counter per distinct status function used by the items in the list. */
struct ShopConditionSlot
{
    s32 condition; /* status function of the counted items, 0 when the slot is free */
    u8 count;
    u8 padding[3];
};

extern struct ShopConditionSlot gShopConditionCounts[];

#define MAX_SHOP_ITEM_PRICE      0xFFFE
#define MAX_SHOP_CONDITION_SLOTS 16
#define MAX_SHOP_ITEMS           32
#define MAX_MAP_CATEGORY         8U
#define MAX_MAP                  0xAFU
#define MAX_CO                   0xBU
#define MAX_CAMPAIGN_FLAG        0x12U
#define MAX_UNLOCK_FLAG          6U

/* Status queries return 1 in the low byte of the result when the answer is yes. */
#define QUERY_IS_TRUE(value) (((value) << 0x18) != 0)

/* Always returns 1, the value for an item for sale; no known caller. */
s32 GetAlwaysForSaleStatus(void)
{
    return SHOP_STATUS_FOR_SALE;
}

/* Always returns 0, the value for an item not offered yet; no known caller. */
s32 GetNeverForSaleStatus(void)
{
    return SHOP_STATUS_UNAVAILABLE;
}

/* Shop status of a map sold without condition: owned, otherwise for sale. */
s32 GetMapShopStatusGroup1(void)
{
    if (QUERY_IS_TRUE(((s32 (*)())IsMapOwnedByData)()))
        return SHOP_STATUS_OWNED;
    return SHOP_STATUS_FOR_SALE;
}

/* Shop status of another group of maps sold without condition, counted separately in the list. */
s32 GetMapShopStatusGroup2(void)
{
    if (QUERY_IS_TRUE(((s32 (*)())IsMapOwnedByData)()))
        return SHOP_STATUS_OWNED;
    return SHOP_STATUS_FOR_SALE;
}

/* Shop status of a map in category 5: unavailable until the category is unlocked, owned or for sale. */
s32 GetMapShopStatusNeedingCategory5(s32 mapId)
{
    if (!QUERY_IS_TRUE(IsMapCategoryUnlocked(5)))
        return SHOP_STATUS_UNAVAILABLE;
    if (QUERY_IS_TRUE(IsMapOwnedByData(mapId)))
        return SHOP_STATUS_OWNED;
    return SHOP_STATUS_FOR_SALE;
}

/* Shop status of a map in category 7: unavailable until the category is unlocked, owned or for sale. */
s32 GetMapShopStatusNeedingCategory7(s32 mapId)
{
    if (!QUERY_IS_TRUE(IsMapCategoryUnlocked(7)))
        return SHOP_STATUS_UNAVAILABLE;
    if (QUERY_IS_TRUE(IsMapOwnedByData(mapId)))
        return SHOP_STATUS_OWNED;
    return SHOP_STATUS_FOR_SALE;
}

/* Shop status of a map in category 2: unavailable until the category is unlocked, owned or for sale. */
s32 GetMapShopStatusNeedingCategory2(s32 mapId)
{
    if (!QUERY_IS_TRUE(IsMapCategoryUnlocked(2)))
        return SHOP_STATUS_UNAVAILABLE;
    if (QUERY_IS_TRUE(IsMapOwnedByData(mapId)))
        return SHOP_STATUS_OWNED;
    return SHOP_STATUS_FOR_SALE;
}

/* Shop status of a map in category 3: unavailable until the category is unlocked, owned or for sale. */
s32 GetMapShopStatusNeedingCategory3(s32 mapId)
{
    if (!QUERY_IS_TRUE(IsMapCategoryUnlocked(3)))
        return SHOP_STATUS_UNAVAILABLE;
    if (QUERY_IS_TRUE(IsMapOwnedByData(mapId)))
        return SHOP_STATUS_OWNED;
    return SHOP_STATUS_FOR_SALE;
}

/*
 * Shop status of the last map: unavailable while the progress stage is 2 or less, owned if unlock
 * flag 0 is set, otherwise for sale.
 */
s32 GetLastMapShopStatus(void)
{
    if ((u32)gPlayerProgress[PROGRESS_STAGE_OFFSET] <= 2U)
        return SHOP_STATUS_UNAVAILABLE;
    if (QUERY_IS_TRUE(GetUnlockFlag(0)))
        return SHOP_STATUS_OWNED;
    return SHOP_STATUS_FOR_SALE;
}

/* Shop status of an entry of the unlock category array: owned or for sale. */
s32 GetMapCategoryShopStatus(void)
{
    if (QUERY_IS_TRUE(((s32 (*)())IsMapCategoryUnlocked)()))
        return SHOP_STATUS_OWNED;
    return SHOP_STATUS_FOR_SALE;
}

/*
 * Shop status of a CO: owned if already unlocked, for sale once CO 11 is unlocked and the progress
 * stage is above 3, otherwise unavailable.
 */
s32 GetCoShopStatusNeedingCo11(void)
{
    if (QUERY_IS_TRUE(((s32 (*)())IsCoUnlocked)()))
        return SHOP_STATUS_OWNED;
    if (QUERY_IS_TRUE(IsCoUnlocked(11)) && (u32)gPlayerProgress[PROGRESS_STAGE_OFFSET] > 3U)
        return SHOP_STATUS_FOR_SALE;
    return SHOP_STATUS_UNAVAILABLE;
}

/*
 * Shop status of a CO: owned if already unlocked, for sale once unlock flag 1 is set and the
 * progress stage is above 2, otherwise unavailable.
 */
s32 GetCoShopStatusNeedingFlag1(void)
{
    if (QUERY_IS_TRUE(((s32 (*)())IsCoUnlocked)()))
        return SHOP_STATUS_OWNED;
    if (QUERY_IS_TRUE(GetUnlockFlag(1)) && (u32)gPlayerProgress[PROGRESS_STAGE_OFFSET] > 2U)
        return SHOP_STATUS_FOR_SALE;
    return SHOP_STATUS_UNAVAILABLE;
}

/*
 * Shop status of a CO: owned if already unlocked, for sale once the progress stage is above 2,
 * otherwise unavailable.
 */
s32 GetCoShopStatusNeedingProgress(void)
{
    if (QUERY_IS_TRUE(((s32 (*)())IsCoUnlocked)()))
        return SHOP_STATUS_OWNED;
    if ((u32)gPlayerProgress[PROGRESS_STAGE_OFFSET] > 2U)
        return SHOP_STATUS_FOR_SALE;
    return SHOP_STATUS_UNAVAILABLE;
}

/*
 * Shop status of a CO: owned if already unlocked, for sale once unlock flag 3 is set and the
 * progress stage is above 2, otherwise unavailable.
 */
s32 GetCoShopStatusNeedingFlag3(void)
{
    if (QUERY_IS_TRUE(((s32 (*)())IsCoUnlocked)()))
        return SHOP_STATUS_OWNED;
    if (QUERY_IS_TRUE(GetUnlockFlag(3)) && (u32)gPlayerProgress[PROGRESS_STAGE_OFFSET] > 2U)
        return SHOP_STATUS_FOR_SALE;
    return SHOP_STATUS_UNAVAILABLE;
}

/*
 * Shop status of a CO: owned if already unlocked, for sale once unlock flag 4 is set and the
 * progress stage is above 2, otherwise unavailable.
 */
s32 GetCoShopStatusNeedingFlag4(void)
{
    if (QUERY_IS_TRUE(((s32 (*)())IsCoUnlocked)()))
        return SHOP_STATUS_OWNED;
    if (QUERY_IS_TRUE(GetUnlockFlag(4)) && (u32)gPlayerProgress[PROGRESS_STAGE_OFFSET] > 2U)
        return SHOP_STATUS_FOR_SALE;
    return SHOP_STATUS_UNAVAILABLE;
}

/*
 * Shop status of a CO: owned if already unlocked, for sale once unlock flag 5 is set and the
 * progress stage is above 2, otherwise unavailable.
 */
s32 GetCoShopStatusNeedingFlag5(void)
{
    if (QUERY_IS_TRUE(((s32 (*)())IsCoUnlocked)()))
        return SHOP_STATUS_OWNED;
    if (QUERY_IS_TRUE(GetUnlockFlag(5)) && (u32)gPlayerProgress[PROGRESS_STAGE_OFFSET] > 2U)
        return SHOP_STATUS_FOR_SALE;
    return SHOP_STATUS_UNAVAILABLE;
}

/*
 * Shop status of a CO: owned if already unlocked, for sale once COs 5 to 9 are all unlocked,
 * otherwise unavailable.
 */
s32 GetCoShopStatusNeedingCos5To9(void)
{
    if (QUERY_IS_TRUE(((s32 (*)())IsCoUnlocked)()))
        return SHOP_STATUS_OWNED;
    if (QUERY_IS_TRUE(IsCoUnlocked(5)) && QUERY_IS_TRUE(IsCoUnlocked(6)) && QUERY_IS_TRUE(IsCoUnlocked(7))
        && QUERY_IS_TRUE(IsCoUnlocked(8)) && QUERY_IS_TRUE(IsCoUnlocked(9)))
        return SHOP_STATUS_FOR_SALE;
    return SHOP_STATUS_UNAVAILABLE;
}

/* Always returns -1, the value for an item already owned; no known caller. */
s32 GetAlwaysOwnedStatus(void)
{
    return SHOP_STATUS_OWNED;
}

/* Shop status based on a campaign flag: owned if the flag is set, otherwise for sale. */
s32 GetCampaignFlagShopStatus(void)
{
    if (QUERY_IS_TRUE(((s32 (*)())GetCampaignFlag)()))
        return SHOP_STATUS_OWNED;
    return SHOP_STATUS_FOR_SALE;
}

/*
 * Resets the saved unlocks: unlocks all map categories, maps and COs, clears the campaign and
 * unlock flags, then locks again everything sold in the shop, except category 5, which stays
 * unlocked.
 */
void InitUnlockFlags(void)
{
    u8 i;

    i = 0;
    do
    {
        SetMapCategoryUnlocked(i, 1);
        i++;
    } while ((u32)i <= MAX_MAP_CATEGORY);

    i = 0;
    do
    {
        SetMapOwned(i, 1);
        i++;
    } while ((u32)i <= MAX_MAP);

    i = 0;
    do
    {
        SetCoUnlocked(i, 1);
        i++;
    } while ((u32)i <= MAX_CO);

    i = 0;
    do
    {
        SetCampaignFlag(i, 0);
        i++;
    } while ((u32)i <= MAX_CAMPAIGN_FLAG);

    i = 0;
    do
    {
        SetUnlockFlag(i, 0);
        i++;
    } while ((u32)i <= MAX_UNLOCK_FLAG);

    i = 0;
    while (gShopItems[i].price != END_OF_SHOP_ITEMS)
    {
        gShopItems[i].unlockFunction(gShopItems[i].parameter, 0);
        i++;
    }

    SetMapCategoryUnlocked(5, 1);
}

/*
 * Counts one more item for the status function condition and returns 1, or returns 0 if two items
 * using that function are already listed or the 16 counters are taken.
 */
s32 CountShopItemForCondition(s32 condition)
{
    struct ShopConditionSlot *slot;
    s32 i;

    i = 0;
    slot = gShopConditionCounts;
loop:
    if (slot->condition == 0)
    {
        slot->condition = condition;
        goto add;
    }
    if (slot->condition == condition)
    {
        if ((u32)slot->count > 1U)
            goto full;
add:
        slot->count++;
        return 1;
    }
    slot++;
    i++;
    if (i > 0xF)
    {
full:
        return 0;
    }
    goto loop;
}

/*
 * Writes to list the numbers of the items now for sale, at most two per status function and at
 * most 32 in all, followed by the menu items end marker.
 */
void BuildShopItemList(u8 *list)
{
    s32 i;
    s32 itemCount;

    for (i = 0; i < MAX_SHOP_CONDITION_SLOTS; i++)
    {
        gShopConditionCounts[i].condition = 0;
        gShopConditionCounts[i].count = 0;
    }
    itemCount = 0;
    i = 0;
    while (itemCount <= MAX_SHOP_ITEMS - 1 && gShopItems[i].price != END_OF_SHOP_ITEMS)
    {
        if (gShopItems[i].statusFunction(gShopItems[i].parameter) == SHOP_STATUS_FOR_SALE)
        {
            if ((u8)CountShopItemForCondition((s32)gShopItems[i].statusFunction) != 0)
            {
                list[itemCount] = i;
                itemCount++;
            }
        }
        i++;
    }
    list[itemCount] = MENU_ITEMS_END;
}

/*
 * Returns 1 if at least one shop item is not owned yet, whether for sale or not offered yet,
 * otherwise 0.
 */
s32 HasUnownedShopItem(void)
{
    s32 i;
    s32 status;

    if (gShopItems[0].price == END_OF_SHOP_ITEMS)
        goto fail;
    i = 0;
    do
    {
        status = gShopItems[i].statusFunction(gShopItems[i].parameter);
        if (status != SHOP_STATUS_OWNED)
            return 1;
        i++;
    } while (gShopItems[i].price != (u32)status);
fail:
    return 0;
}

/* Unlocks shop item number item by calling its unlock function with its parameter and the value 1. */
void UnlockShopItem(u8 item)
{
    gShopItems[item].unlockFunction(gShopItems[item].parameter, 1);
}

/* Unlocks every shop item whose price is MAX_SHOP_ITEM_PRICE or less; used by the debug functions. */
void UnlockAllShopItems(void)
{
    u8 i;

    i = 0;
    while (gShopItems[i].price != END_OF_SHOP_ITEMS)
    {
        if (gShopItems[i].price <= MAX_SHOP_ITEM_PRICE)
            gShopItems[i].unlockFunction(gShopItems[i].parameter, 1);
        i++;
    }
}
