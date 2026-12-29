/*
 * Campaign mission branching: moves the current map number to the next mission or to the variant
 * of the chosen CO, and updates the campaign unlock flags.
 */

#include "campaign.h"
#include "save.h"

/* Offsets from a mission to each CO's variant, and from a variant to the common next mission. */
extern u8 gMissionVariantOffsets[];
extern u8 gMissionVariantExitOffsets[];

/* Indices of the campaign flags used for mission branching and unlock checks. */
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
    CAMPAIGN_FLAG_14 = 14,
    CAMPAIGN_FLAG_15,
    CAMPAIGN_FLAG_16,
    CAMPAIGN_FLAG_17,
    CAMPAIGN_FLAG_18
};

/* Adds 1 to the current map number; used when a campaign map leads straight to the next one. */
void AdvanceToNextMission(void)
{
    gGameState.mapNumber += 1;
}

/*
 * Adds 4 to the current map number when the CO of player 1 is CO 2; used for a mission variant.
 */
void SelectMissionVariantForSecondCo(void)
{
    if (gGameState.cos[1] == 2)
        gGameState.mapNumber += 4;
}

/* Moves the current map number forward by 1 if campaign flag 1 is set, otherwise by 6. */
void SelectNextMissionByFlag1(void)
{
    if (GetCampaignFlag(CAMPAIGN_FLAG_1))
        gGameState.mapNumber += 1;
    else
        gGameState.mapNumber += 6;
}

/* Adds 5 to the current map number, skipping the maps in between. */
void AdvanceFiveMissions(void)
{
    gGameState.mapNumber += 5;
}

/* Adds the offset of the current CO's mission variant to the current map number. */
void SelectMissionVariantForCo(void)
{
    gGameState.mapNumber += gMissionVariantOffsets[gGameState.cos[1]];
}

/* Adds the offset from the current CO's variant back to the next mission common to all COs. */
void LeaveMissionVariantForCo(void)
{
    gGameState.mapNumber += gMissionVariantExitOffsets[gGameState.cos[1]];
}

/*
 * Moves the current map number forward by 1 if campaign flags 2, 3 and 4 are all set, otherwise by
 * 4.
 */
void SelectNextMissionByFlags2To4(void)
{
    u8 isFlag2Set;
    u8 isFlag3Set;
    u8 isFlag4Set;

    isFlag2Set = GetCampaignFlag(CAMPAIGN_FLAG_2);
    isFlag3Set = GetCampaignFlag(CAMPAIGN_FLAG_3);
    isFlag4Set = GetCampaignFlag(CAMPAIGN_FLAG_4);
    if (isFlag2Set != 0 && isFlag3Set != 0 && isFlag4Set != 0)
        gGameState.mapNumber += 1;
    else
        gGameState.mapNumber += 4;
}

/* Moves the current map number forward by 1 if campaign flag 18 is set, otherwise by 2. */
void SelectNextMissionByFlag18(void)
{
    if (GetCampaignFlag(CAMPAIGN_FLAG_18))
        gGameState.mapNumber += 1;
    else
        gGameState.mapNumber += 2;
}

/*
 * Checks groups of campaign flags (0; 14 to 17; 5; 6 to 9) after a campaign battle and, for each
 * complete group, sets unlock flag 1, 5, 3 or 4.
 */
void UpdateCampaignUnlocks(void)
{
    u8 fourthFlagSet;
    u8 thirdFlagSet;
    u8 secondFlagSet;
    u8 firstFlagSet;

    if (GetCampaignFlag(CAMPAIGN_FLAG_0))
        SetUnlockFlag(1, 1);

    firstFlagSet = GetCampaignFlag(CAMPAIGN_FLAG_14);
    secondFlagSet = GetCampaignFlag(CAMPAIGN_FLAG_15);
    thirdFlagSet = GetCampaignFlag(CAMPAIGN_FLAG_16);
    fourthFlagSet = GetCampaignFlag(CAMPAIGN_FLAG_17);
    if (firstFlagSet != 0 && secondFlagSet != 0 && thirdFlagSet != 0 && fourthFlagSet != 0)
        SetUnlockFlag(5, 1);

    if (GetCampaignFlag(CAMPAIGN_FLAG_5))
        SetUnlockFlag(3, 1);

    firstFlagSet = GetCampaignFlag(CAMPAIGN_FLAG_6);
    secondFlagSet = GetCampaignFlag(CAMPAIGN_FLAG_7);
    thirdFlagSet = GetCampaignFlag(CAMPAIGN_FLAG_8);
    fourthFlagSet = GetCampaignFlag(CAMPAIGN_FLAG_9);
    if (firstFlagSet != 0 && secondFlagSet != 0 && thirdFlagSet != 0 && fourthFlagSet != 0)
        SetUnlockFlag(4, 1);
}
