/*
 * Campaign score screen: displays the player's two campaign scores, the rank of the selected one,
 * and lets the player switch between them with Up and Down.
 */

#include "system.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "versus.h"
#include "title.h"
#include "sound.h"

/* Offset in the player progress of the two campaign scores. */
#define CAMPAIGN_SCORES_OFFSET 0xAC

#define CAMPAIGN_SCORE_ARROW_X      40
#define CAMPAIGN_SCORE_UP_ARROW_Y   95
#define CAMPAIGN_SCORE_DOWN_ARROW_Y 151

/* Sound played when switching between the two campaign scores. */
#define SOUND_SWITCH_SCORE 0x64

extern u8 gCampaignScoreArrowBobOffsets[];
extern u32 gCampaignScoreUpArrowLastFrame;
extern s16 gCampaignScoreUpArrowLastX;
extern s16 gCampaignScoreUpArrowLastY;
extern u8 gCampaignScoreUpArrowSprite;

extern u32 gCampaignScoreDownArrowLastFrame;
extern s16 gCampaignScoreDownArrowLastX;
extern s16 gCampaignScoreDownArrowLastY;
extern u8 gCampaignScoreDownArrowSprite;

extern u8 gCampaignScoreScreenScript[];

#define CAMPAIGN_SCORE_BOB_FRAME_SHIFT 3
#define CAMPAIGN_SCORE_BOB_FRAME_MASK  3

/*
 * Draws the upper selection arrow of the campaign score screen, smoothed with its position on the
 * previous frame and bobbing up and down.
 */
void DrawCampaignScoreUpArrow(s32 x, s32 y)
{
    s32 xSum;
    s32 ySum;

    if (gCampaignScoreUpArrowLastFrame == gFrameCounter - 1)
    {
        xSum = gCampaignScoreUpArrowLastX + x;
        x = xSum / 2;
        ySum = gCampaignScoreUpArrowLastY + y;
        y = ySum / 2;
    }
    DrawSprite((s16)x,
               (s16)(y
                     - gCampaignScoreArrowBobOffsets[(gFrameCounter >> CAMPAIGN_SCORE_BOB_FRAME_SHIFT)
                                                     & CAMPAIGN_SCORE_BOB_FRAME_MASK]),
               &gCampaignScoreUpArrowSprite, 0);
    gCampaignScoreUpArrowLastFrame = gFrameCounter;
    gCampaignScoreUpArrowLastX = (s16)x;
    gCampaignScoreUpArrowLastY = (s16)y;
}

/*
 * Draws the lower selection arrow of the campaign score screen, smoothed with its position on the
 * previous frame and bobbing up and down.
 */
void DrawCampaignScoreDownArrow(s32 x, s32 y)
{
    s32 xSum;
    s32 ySum;

    if (gCampaignScoreDownArrowLastFrame == gFrameCounter - 1)
    {
        xSum = gCampaignScoreDownArrowLastX + x;
        x = xSum / 2;
        ySum = gCampaignScoreDownArrowLastY + y;
        y = ySum / 2;
    }
    DrawSprite((s16)x,
               (s16)(y
                     + gCampaignScoreArrowBobOffsets[(gFrameCounter >> CAMPAIGN_SCORE_BOB_FRAME_SHIFT)
                                                     & CAMPAIGN_SCORE_BOB_FRAME_MASK]),
               &gCampaignScoreDownArrowSprite, 0);
    gCampaignScoreDownArrowLastFrame = gFrameCounter;
    gCampaignScoreDownArrowLastX = (s16)x;
    gCampaignScoreDownArrowLastY = (s16)y;
}

/*
 * Draws the two selection arrows and, when Up or Down is pressed, switches between the two
 * campaign scores and restarts the task that displays them.
 */
void UpdateCampaignScoreSelection(void)
{
    DrawCampaignScoreUpArrow(CAMPAIGN_SCORE_ARROW_X, CAMPAIGN_SCORE_UP_ARROW_Y);
    DrawCampaignScoreDownArrow(CAMPAIGN_SCORE_ARROW_X, CAMPAIGN_SCORE_DOWN_ARROW_Y);
    if (gKeyState->pressed & (KEY_UP | KEY_DOWN))
    {
        ClearTaskUpdateFunctionsByScript(&gCampaignScoreDisplayScript);
        gCampaignScoreScreen.selectedScore = (gCampaignScoreScreen.selectedScore + 1) & 1;
        CreateTask(&gCampaignScoreDisplayScript, 0);
        PlaySoundEffect(SOUND_SWITCH_SCORE);
    }
}

/*
 * Updates the campaign score screen each frame: allows switching scores when two are available,
 * and leaves the screen when B is pressed.
 */
void UpdateCampaignScoreScreen(void)
{
    if (gCampaignScoreScreen.scoreCount == 2)
    {
        UpdateCampaignScoreSelection();
    }
    if (gKeyState->pressed & KEY_B)
    {
        PlaySoundEffect(SOUND_CANCEL);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Closes the score display, the player rank panel, the icons, the title and the header of the
 * campaign score screen.
 */
void CloseCampaignScoreScreen(void)
{
    ClearTaskUpdateFunctionsByScript(&gCampaignScoreDisplayScript);
    ClosePlayerRankPanel();
    EndStatsRankIcons();
    EndScreenTitle();
    EndStatsRankIconHeader();
}

/* Starts the task script that runs the campaign score screen. */
void StartCampaignScoreScreen(void)
{
    CreateTask(&gCampaignScoreScreenScript, 1);
}

/* Returns true while a task running the campaign score screen script exists. */
bool8 IsCampaignScoreScreenActive(void)
{
    return FindTaskByScript((s32)gCampaignScoreScreenScript) != -1;
}

/* Shows the rank text that matches the currently scoreIndex campaign score. */
void ShowSelectedCampaignRank(void)
{
    u8 *progress = &gPlayerProgress;
    int scoreOffset = CAMPAIGN_SCORES_OFFSET;
    u8 scoreIndex = gCampaignScoreScreen.selectedScore;

    ((s32 (*)(u16))ShowRankTextForScore)(*(u16 *)(scoreIndex * 2 + (progress + scoreOffset)));
}

/* Draws the label and value of the currently scoreIndex campaign score. */
void DrawSelectedCampaignScore(void)
{
    u8 *progress = &gPlayerProgress;
    int scoreOffset = CAMPAIGN_SCORES_OFFSET;
    u8 scoreIndex = gCampaignScoreScreen.selectedScore;

    DrawCampaignScore(scoreIndex, *(u16 *)(scoreIndex * 2 + (progress + scoreOffset)));
}
