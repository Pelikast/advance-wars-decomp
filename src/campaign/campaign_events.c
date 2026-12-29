/*
 * Campaign event handlers: script conditions and actions that read the campaign progress,
 * campaign flags and chosen COs, and set the mission capture limit.
 */

#include "menu.h"
#include "campaign.h"
#include "save.h"

/* Campaign flags used by the scripts to choose routes and allies. */
enum
{
    CAMPAIGN_FLAG_0 = 0,
    CAMPAIGN_FLAG_1,
    CAMPAIGN_FLAG_2,
    CAMPAIGN_FLAG_3,
    CAMPAIGN_FLAG_4,
    CAMPAIGN_FLAG_5,
    CAMPAIGN_FLAG_6,
    CAMPAIGN_FLAG_7,
    CAMPAIGN_FLAG_8,
    CAMPAIGN_FLAG_9,
    CAMPAIGN_FLAG_10,
    CAMPAIGN_FLAG_11,
    CAMPAIGN_FLAG_12,
    CAMPAIGN_FLAG_13,
    CAMPAIGN_FLAG_14,
    CAMPAIGN_FLAG_15,
    CAMPAIGN_FLAG_16,
    CAMPAIGN_FLAG_17,
    CAMPAIGN_FLAG_18
};

/* Capture limits used by the missions. */
enum
{
    CAPTURE_LIMIT_12 = 12,
    CAPTURE_LIMIT_15 = 15,
    CAPTURE_LIMIT_16 = 16
};

/* Day thresholds of the mission conditions. */
enum
{
    DAY_8 = 8,
    DAY_10 = 10,
    DAY_12 = 12,
    DAY_14 = 14,
    DAY_16 = 16
};

/* Reasons of a defeat, stored in struct Player. */
#define DEFEAT_REASON_NO_UNITS   0x01
#define DEFEAT_REASON_PROPERTIES 0x40

/* Progress byte that extends the day limits of these missions by four days. */
#define CAMPAIGN_PROGRESS_EXTRA_DAY 0x21

/* Starting unit lists for the COs of players 2 and 3 in the final mission. */
extern void *gPlayer2CoUnitLists[];
extern void *gPlayer3CoUnitLists[];

/*
 * Campaign script condition: triggers the event and sets campaign flag 1 when player 2 lost by
 * having no units left.
 */
void TriggerAndSetFlagIfPlayer2HasNoUnits(void)
{
    if (gPlayers[2].defeatReason & DEFEAT_REASON_NO_UNITS)
    {
        gEventTriggered[0] = 1;
        SetCampaignFlag(CAMPAIGN_FLAG_1, 1);
    }
}

/* Campaign script action that sets campaign flag 0. */
void SetCampaignFlag0(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_0, 1);
}

/* Campaign script action that sets the capture limit to 12. */
void SetCaptureLimitTo12(void)
{
    gGameState.captureLimit = CAPTURE_LIMIT_12;
}

/*
 * Campaign script condition: triggers the event when player 2 lost on the number of properties
 * (goal reached by the enemy, or day limit).
 */
void TriggerIfPlayer2LostByProperties(void)
{
    if (gPlayers[2].defeatReason & DEFEAT_REASON_PROPERTIES)
    {
        gEventTriggered[0] = 1;
    }
}

/* Campaign script condition: triggers the event when player 1's CO is 4. */
void TriggerIfPlayer1IsCo4(void)
{
    if (gPlayers[1].co == 4)
    {
        gEventTriggered[0] = 1;
    }
}

/* Campaign script condition: triggers the event when player 1's CO is 2. */
void TriggerIfPlayer1IsCo2(void)
{
    if (gPlayers[1].co == 2)
    {
        gEventTriggered[0] = 1;
    }
}

/* Campaign script condition: triggers the event when player 1's CO is 1. */
void TriggerIfPlayer1IsCo1(void)
{
    u8 co;

    co = gPlayers[1].co;
    if (co == 1)
    {
        gEventTriggered[0] = co;
    }
}

/*
 * Campaign script condition: second copy of the check that player 1's CO is 2, for another
 * script.
 */
void TriggerIfPlayer1IsCo2B(void)
{
    if (gPlayers[1].co == 2)
    {
        gEventTriggered[0] = 1;
    }
}

/* Campaign script condition: triggers the event when the current day is at most 8. */
void TriggerIfWithinDay8(void)
{
    if ((u32)gCurrentDay <= DAY_8)
    {
        gEventTriggered[0] = 1;
    }
}

/* Campaign script action that sets campaign flag 2. */
u32 SetCampaignFlag2(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_2, 1);
}

/*
 * Campaign script condition: second copy of the check that player 1's CO is 1, for another
 * script.
 */
void TriggerIfPlayer1IsCo1B(void)
{
    u8 co;

    co = gPlayers[1].co;
    if (co == 1)
    {
        gEventTriggered[0] = co;
    }
}

/*
 * Campaign script condition: third copy of the check that player 1's CO is 2, for another
 * script.
 */
void TriggerIfPlayer1IsCo2C(void)
{
    if (gPlayers[1].co == 2)
    {
        gEventTriggered[0] = 1;
    }
}

/*
 * Campaign script condition: triggers the event on day 10 or earlier, or on day 14 or earlier when
 * the extra-day progress flag is set.
 */
s32 TriggerIfWithinDay10Or14(void)
{
    if (gPlayerProgress[CAMPAIGN_PROGRESS_EXTRA_DAY] != 0)
    {
        if (gCurrentDay <= DAY_14)
        {
            gEventTriggered[0] = 1;
        }
    }
    else if (gCurrentDay <= DAY_10)
    {
        return gEventTriggered[0] = 1;
    }
}

/* Campaign script action that sets campaign flag 3. */
u16 SetCampaignFlag3(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_3, 1);
}

/* Campaign script action that sets the capture limit to 15. */
void SetCaptureLimitTo15(void)
{
    gGameState.captureLimit = CAPTURE_LIMIT_15;
}

/* Second copy of TriggerIfPlayer2LostByProperties, for another script. */
void TriggerIfPlayer2LostByPropertiesB(void)
{
    if (gPlayers[2].defeatReason & DEFEAT_REASON_PROPERTIES)
    {
        gEventTriggered[0] = 1;
    }
}

/*
 * Campaign script condition: triggers the event on day 12 or earlier, or on day 16 or earlier when
 * the extra-day progress flag is set.
 */
s32 TriggerIfWithinDay12Or16(void)
{
    if (gPlayerProgress[CAMPAIGN_PROGRESS_EXTRA_DAY] != 0)
    {
        if (gCurrentDay <= DAY_16)
        {
            gEventTriggered[0] = 1;
        }
    }
    else if (gCurrentDay <= DAY_12)
    {
        return gEventTriggered[0] = 1;
    }
}

/* Campaign script action that sets campaign flag 4. */
u16 SetCampaignFlag4(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_4, 1);
}

/*
 * Campaign script condition that sets the event trigger to 0 when campaign flags 2, 3 and 4 are
 * all set, and to 1 otherwise; always returns 1.
 */
s32 TriggerUnlessCampaignFlags2To4Set(void)
{
    u8 flag2Set;
    u8 flag3Set;
    u8 flag4Set;

    flag2Set = GetCampaignFlag(CAMPAIGN_FLAG_2);
    flag3Set = GetCampaignFlag(CAMPAIGN_FLAG_3);
    flag4Set = GetCampaignFlag(CAMPAIGN_FLAG_4);
    if ((flag2Set != 0) && (flag3Set != 0) && (flag4Set != 0))
    {
        gEventTriggered[0] = 0;
        return 1;
    }
    gEventTriggered[0] = 1;
    return 1;
}

/* Campaign script action that sets campaign flag 5. */
u32 SetCampaignFlag5(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_5, 1);
}

/* Campaign script action that sets the capture limit to 16. */
void SetCaptureLimitTo16(void)
{
    gGameState.captureLimit = CAPTURE_LIMIT_16;
}

/* Third copy of TriggerIfPlayer2LostByProperties, for another script. */
void TriggerIfPlayer2LostByPropertiesC(void)
{
    if (gPlayers[2].defeatReason & DEFEAT_REASON_PROPERTIES)
    {
        gEventTriggered[0] = 1;
    }
}

/* Campaign script action that sets the capture limit to 12, for another mission. */
void SetCaptureLimitTo12B(void)
{
    gGameState.captureLimit = CAPTURE_LIMIT_12;
}

/* Campaign script action that sets campaign flag 6. */
s32 SetCampaignFlag6(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_6, 1);
}

/* Fourth copy of TriggerIfPlayer2LostByProperties, for another script. */
void TriggerIfPlayer2LostByPropertiesD(void)
{
    if (gPlayers[2].defeatReason & DEFEAT_REASON_PROPERTIES)
    {
        gEventTriggered[0] = 1;
    }
}

/* Campaign script action that sets campaign flag 7. */
s32 SetCampaignFlag7(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_7, 1);
}

/* Campaign script action that sets campaign flag 8. */
u16 SetCampaignFlag8(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_8, 1);
}

/* Campaign script action that sets campaign flag 9. */
s32 SetCampaignFlag9(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_9, 1);
}

/* Campaign script action that sets campaign flag 10. */
u16 SetCampaignFlag10(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_10, 1);
}

/* Campaign script action that sets campaign flag 11. */
s16 SetCampaignFlag11(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_11, 1);
}

/* Campaign script action that sets campaign flag 12. */
s32 SetCampaignFlag12(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_12, 1);
}

/* Campaign script action that sets campaign flag 13. */
s32 SetCampaignFlag13(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_13, 1);
}

/* Campaign script action that sets the capture limit to 15. */
void SetDayLimitTo15(void)
{
    gGameState.captureLimit = CAPTURE_LIMIT_15;
}

/* Campaign script action that sets campaign flag 14. */
u32 SetCampaignFlag14(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_14, 1);
}

/* Fifth copy of TriggerIfPlayer2LostByProperties, for another script. */
void TriggerIfPlayer2LostByPropertiesE(void)
{
    if (gPlayers[2].defeatReason & DEFEAT_REASON_PROPERTIES)
    {
        gEventTriggered[0] = 1;
    }
}

/* Campaign script action that sets campaign flag 15. */
s8 SetCampaignFlag15(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_15, 1);
}

/* Campaign script action that sets campaign flag 16. */
u32 SetCampaignFlag16(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_16, 1);
}

/* Campaign script action that sets campaign flag 17. */
s32 SetCampaignFlag17(void)
{
    SetCampaignFlag(CAMPAIGN_FLAG_17, 1);
}

/* Campaign script condition: triggers the event when player 1's CO is 2. */
void CheckPlayer1CoIs2(void)
{
    if (gPlayers[1].co == 2)
    {
        gEventTriggered[0] = 1;
    }
}

/* Campaign script condition: triggers the event when player 1's CO is 4. */
void CheckPlayer1CoIs4(void)
{
    if (gPlayers[1].co == 4)
    {
        gEventTriggered[0] = 1;
    }
}

/* Campaign script condition: triggers the event when the CO chosen for player 2 is 5. */
void CheckPlayer2CoIs5(void)
{
    if (gGameState.cos[2] == 5)
    {
        gEventTriggered[0] = 1;
    }
}

/* Campaign script condition: triggers the event when the CO chosen for player 2 is 3. */
void CheckPlayer2CoIs3(void)
{
    if (gGameState.cos[2] == 3)
    {
        gEventTriggered[0] = 1;
    }
}

/* Campaign script condition: triggers the event when the CO chosen for player 3 is 8. */
void CheckPlayer3CoIs8(void)
{
    if (gGameState.cos[3] == 8)
    {
        gEventTriggered[0] = 1;
    }
}

/* Campaign script condition: triggers the event when the CO chosen for player 3 is 6. */
void CheckPlayer3CoIs6(void)
{
    if (gGameState.cos[3] == 6)
    {
        gEventTriggered[0] = 1;
    }
}

/* Campaign script condition: triggers the event when the CO chosen for player 3 is 9. */
void CheckPlayer3CoIs9(void)
{
    if (gGameState.cos[3] == 9)
    {
        gEventTriggered[0] = 1;
    }
}

/*
 * Picks the COs of players 2 and 3, and the army of player 3, from the campaign flags earned so
 * far. Sets campaign flag 18 when flags 14 to 17 are all set.
 */
u8 ChooseAllyCosFromCampaignFlags(void)
{
    u8 flag1;
    u8 flag2;
    u8 flag3;
    u8 flag4;

    flag1 = GetCampaignFlag(CAMPAIGN_FLAG_0);
    flag2 = GetCampaignFlag(CAMPAIGN_FLAG_1);
    gGameState.cos[2] = 2;
    if (flag1 != 0)
    {
        gGameState.cos[2] = 5;
    }
    else if (flag2 != 0)
    {
        gGameState.cos[2] = 3;
    }

    flag1 = GetCampaignFlag(CAMPAIGN_FLAG_14);
    flag2 = GetCampaignFlag(CAMPAIGN_FLAG_15);
    flag3 = GetCampaignFlag(CAMPAIGN_FLAG_16);
    flag4 = GetCampaignFlag(CAMPAIGN_FLAG_17);
    gGameState.cos[3] = 4;
    gGameState.armies[3] = 3;
    if ((flag1 != 0) && (flag2 != 0) && (flag3 != 0) && (flag4 != 0))
    {
        gGameState.cos[3] = 8;
        gGameState.armies[3] = 3;
        SetCampaignFlag(CAMPAIGN_FLAG_18, 1);
    }
    else if (GetCampaignFlag(CAMPAIGN_FLAG_5) != 0)
    {
        gGameState.cos[3] = 6;
        gGameState.armies[3] = 4;
    }
    else
    {
        flag1 = GetCampaignFlag(CAMPAIGN_FLAG_6);
        flag2 = GetCampaignFlag(CAMPAIGN_FLAG_7);
        flag3 = GetCampaignFlag(CAMPAIGN_FLAG_8);
        flag4 = GetCampaignFlag(CAMPAIGN_FLAG_9);
        if ((flag1 != 0) && (flag2 != 0) && (flag3 != 0) && (flag4 != 0))
        {
            gGameState.cos[3] = 9;
            gGameState.armies[3] = 3;
        }
    }
}

/*
 * Campaign script action that creates the starting units belonging to the CO of player 2, then
 * those belonging to the CO of player 3.
 */
void CreateAllyCoUnits(void)
{
    CreateUnitsFromList(gPlayer2CoUnitLists[gPlayers[2].co]);
    CreateUnitsFromList(gPlayer3CoUnitLists[gPlayers[3].co]);
}
