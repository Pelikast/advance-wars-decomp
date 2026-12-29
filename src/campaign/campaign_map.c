/*
 * Campaign map screen: mission path, selectable COs, enemy CO panel, briefing dialogue,
 * map scrolling, mission markers and the crosshair animations.
 */

#include "system.h"
#include "text.h"
#include "co.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "link.h"
#include "save.h"
#include "title.h"
#include "sound.h"

#define SCROLL_UP    1
#define SCROLL_DOWN  2
#define SCROLL_LEFT  4
#define SCROLL_RIGHT 8

#define PLAYER_PROGRESS_CURRENT_MISSION 0x20 /* mission number in progress */
#define FIRST_CAMPAIGN_MAP              0x82 /* first campaign mission index in gMapInfos */
#define MISSION_NUMBER_BASE             0x7E /* added to a map number to get its mission number */
#define NO_CO_DEPENDENT_MISSION         0xFF /* mission does not depend on the chosen CO */
#define CAMPAIGN_MAP_PICTURE            0x10 /* picture loading the campaign map background */
#define MAP_SCROLL_CENTER_X             0x7A /* offsets that center a mission in the scroll */
#define MAP_SCROLL_CENTER_Y             0x47
#define CAMPAIGN_MAP_TILES_1            0x06008000 /* VRAM tile data for the campaign map */
#define CAMPAIGN_MAP_TILES_2            0x06010000

/* Working data of the campaign map screen, allocated by StartCampaignMap. */
struct CampaignMapScreen
{
    u8 filler00[0x1E];
    s16 selectedCo; /* CO panel currently selected */
    u8 filler20[4];
    s16 crosshairTimer;     /* 0xFF when the crosshair animation is finished */
    s16 scrolledCo;         /* CO whose mission the map has scrolled to */
    s16 dialogueCo;         /* CO speaking on the map */
    s16 enemyCoPanelOffset; /* horizontal position of the enemy CO panel */
    u16 selectionTimer;     /* countdown used when the selection cursor moves */
    u16 selectionDirection;
    u8 frameCounter;
    u8 briefingState;
    u8 scrollDirection; /* bit mask of the scroll directions */
    u8 scrollStep;
    u16 scrollDistanceX;
    u16 scrollDistanceY;
    s16 scrollTargetX;
    s16 scrollTargetY;
    u8 filler3C[4];
    u16 scrollStartX;
    u16 scrollStartY;
    u8 pathDotTimer;
    u8 pathDotCount;
    u8 pathState;
    u8 selectedScrollActive;
    u8 coCount; /* number of COs that can be chosen */
    u8 delay;
    u8 fastForward; /* 1 = A or B is held */
    u8 enemyCo;
    u8 panelSlideIndex;
    u8 coChoices[3]; /* COs that can be chosen for the mission */
    u16 panelOffsets[3];
    s8 panelSelectedOffsets[3];
    u8 panelsStarted;
    u8 missionNumbers[0x1E];  /* mission number of each cleared mission */
    u8 enemyCoReveal;         /* timer of the enemy CO reveal */
    u8 missionForCoChoice[3]; /* mission played for each selectable CO */
};

/* Entry of the table used to find the mission of a chosen CO, with its first function pointer. */
struct MapBranchFunction
{
    void (*function)(void);
    u8 filler[0x38];
};

/* Selectable COs and enemy CO information of one campaign mission. */
struct MissionCoChoiceInfo
{
    s8 cos[3];
    u8 panelsBeforeBriefing : 1;
    u8 delaysLastCoPanel : 1;
    u8 enemyCo : 3;
    u8 isHidden : 3;
};

/* Position of a mission on the campaign map picture. */
struct MapPosition
{
    s16 x;
    s16 y;
};

/* Position of a mission on the campaign map picture, as read by the path dot code. */
struct UnsignedMapPosition
{
    u16 x;
    u16 y;
};

/* One mission entry of the player progress. */
struct MissionProgressEntry
{
    u32 mapNumber : 8;
    u32 isCleared : 12;
    u32 unused : 12;
};

/* View of the player progress up to the mission entries. */
struct PlayerProgressView
{
    u8 filler00[0x24];
    struct MissionProgressEntry missions[1];
};

/* Briefing dialogue and CO victory dialogues of one campaign mission. */
struct BriefingDialogues
{
    u32 missionBriefing;
    u32 coDialogues[6];
};

extern struct CampaignMapScreen *gCampaignMap;
extern struct MapBranchFunction gMapBranchFunctions[];
extern struct MissionCoChoiceInfo gMissionCoChoices[];
extern struct MapPosition gMissionMapPositions[];
extern u8 gCampaignCoFaceTiles[][0x100];
extern u16 gCampaignMapPanelTilemap;
extern u8 gMissionMarkerFrames[];
extern u8 gCampaignMapSpriteTiles1;
extern u8 gCampaignMapSpriteTiles2;
extern u8 gCampaignMapSpritePalette;
extern u8 gCampaignMapSpriteGraphics;
extern u8 gCampaignMapMarkerPalette;
extern u8 gScrollToSelectedMissionScript;
extern u8 gMissionPathScript;
extern u8 gCoSelectionDialogue;
extern u8 gCoSelectionCursorScript;
extern u8 gCoSelectionCursorSprite;
extern u8 gMissionBriefingEvent;
extern u16 gCoPanelTopRows[];
extern u8 gEnemyCoPanelLabelSprite;
extern u8 gEnemyCoPanelBackgroundSprite;
extern u8 gDialogueWindowTilemap2;
extern u8 gCoPanelSlideScript;
extern u8 gEnemyCoPanelScript;
extern u8 gCoPanelBackgroundSprite;
extern u8 gMissionPathDotsScript;
extern u8 gMissionCrosshairTilemap;
extern u16 gEnemyCoLabelCycleColors[];
extern u8 gMissionCrosshairTiles;
extern u8 gMissionCrosshairScript;
extern u8 gMissionCrosshairColorsScript;
extern u8 gCampaignMapSpritesScript;

#define CAMPAIGN_PATH_STATE_FINISHED        2
#define CAMPAIGN_SELECTION_MOVE_DELAY       0x18
#define CAMPAIGN_SELECTION_WRAP_DELAY       0x30
#define CAMPAIGN_ENEMY_CO_REVEAL_START      0x20
#define CAMPAIGN_ENEMY_CO_PANEL_OFFSCREEN_X 0x80
#define CAMPAIGN_SOUND_PANEL_SLIDE          0x74
#define CAMPAIGN_PANEL_DELAY_1              15
#define CAMPAIGN_PANEL_DELAY_2              30
#define CAMPAIGN_PANEL_DELAY_3              45
#define CAMPAIGN_LAST_PANEL_DELAY           0x3C

#define PLAYER_PROGRESS_CURRENT_MISSION     0x20
#define NO_CO_DEPENDENT_MISSION             0xFF
#define MAP_SCROLL_CENTER_X                 0x7A
#define MAP_SCROLL_CENTER_Y                 0x47
#define CAMPAIGN_SCROLL_STEPS               120
#define CAMPAIGN_SCROLL_SETTLE              30
#define CAMPAIGN_MAP_DELAY_LIMIT            0x2D
#define CAMPAIGN_PANEL_DELAY_1              15
#define CAMPAIGN_PANEL_DELAY_2              30
#define CAMPAIGN_PANEL_DELAY_3              45
#define CAMPAIGN_LAST_PANEL_DELAY           0x3C
#define CAMPAIGN_SELECTION_MOVE_DELAY       0x18
#define CAMPAIGN_SELECTION_WRAP_DELAY       0x30
#define CAMPAIGN_ENEMY_CO_REVEAL_START      0x20
#define CAMPAIGN_ENEMY_CO_PANEL_OFFSCREEN_X 0x80
#define CAMPAIGN_SOUND_PANEL_SLIDE          0x74

#define SPRITE_X_MASK                  0x1FF
#define SPRITE_Y_MASK                  0xFF
#define MISSION_PATH_DOT_PERIOD        0x1E
#define MISSION_PATH_DOT_LIMIT         0xB4
#define MISSION_PATH_DOT_TASK_PRIORITY 0x7F
#define SOUND_MISSION_PATH_DOT         0x7C
#define CAMPAIGN_MAP_SPRITES_PRIORITY  0x7E
#define CROSSHAIR_TIMER_FINISHED       0xFF
#define CROSSHAIR_TILES_VRAM           0x06000580
#define TILE_MISSION_PATH_DOT          0x386C

/* Returns the address of the small four-tile icon of the given CO. */
void *GetCoIconTiles(s32 co)
{
    return (u8 *)&gCoIconTiles + (u8)co * 0x80;
}

/* Returns the enemy CO of the current campaign mission from the CO list of its map. */
u8 GetMissionEnemyCo(void)
{
    return gMapInfos[gPlayerProgress[0x20] + 0x82].cos[gMissionCoChoices[gPlayerProgress[0x20]].enemyCo - 1];
}

/* Copies the plain tiles shared by the campaign map screen into background and sprite video memory. */
void LoadCampaignMapCommonTiles(void)
{
    CopyMemory(&gPanelTiles, CAMPAIGN_MAP_TILES_1 + 0x100, 0x100);
    CopyMemory(&gMenuSpriteTiles, CAMPAIGN_MAP_TILES_1, 0x100);
    CopyMemory(&gCampaignMapSpriteTiles1, CAMPAIGN_MAP_TILES_2, 0x100);
    CopyMemory(&gCampaignMapSpriteTiles2, CAMPAIGN_MAP_TILES_2 + 0x100, 0x100);
}

/*
 * For each CO that can be chosen, works out which mission would be played and stores its number,
 * or 0xFF when the map does not depend on the CO.
 */
void FindMissionForEachCoChoice(void)
{
    u8 savedMapNumber;
    u8 i;

    savedMapNumber = gGameState.mapNumber;
    i = 0;
    if (i < gCampaignMap->coCount)
    {
        do
        {
            gCampaignMap->missionForCoChoice[i] = NO_CO_DEPENDENT_MISSION;
            gGameState.cos[1] = gCampaignMap->coChoices[i];
            if (gMapBranchFunctions[savedMapNumber].function != NULL)
            {
                gMapBranchFunctions[savedMapNumber].function();
                gCampaignMap->missionForCoChoice[i] = gGameState.mapNumber + MISSION_NUMBER_BASE;
                gGameState.mapNumber = savedMapNumber;
            }
            i++;
        } while (i < gCampaignMap->coCount);
    }
}

/* Centres background 3 on the last cleared mission and loads the campaign map picture. */
void LoadCampaignMapBackground(void)
{
    u8 idx;
    u8 *positions;

    idx = gClearedMissionCount;
    if (idx != 0)
        idx--;
    gBg3ScrollX = gMissionMapPositions[(positions = gCampaignMap->missionNumbers, positions[idx])].x - 0x7A;
    gBg3ScrollY = gMissionMapPositions[positions[idx]].y - 0x47;
    LoadMenuBackground(0x10, 0);
}

/* Starts the dialogue of the selected CO and remembers which CO is speaking. */
void StartSelectedCoDialogue(void)
{
    struct CampaignMapScreen *map;
    struct CoGraphics *graphics;
    u8 *dialogues;
    struct CoGraphics *graphicsTable;
    s32 selectedCo;
    u8 coIndex;
    u8 mission;
    u8 dialogueIndex;
    s32 dialogueOffset;

    ClearDialogueAnswer();
    map = gCampaignMap;
    map->dialogueCo = map->selectedCo;
    dialogues = gMissionBriefingDialogues;
    graphicsTable = gCoGraphics;
    selectedCo = map->selectedCo;
    coIndex = map->coChoices[selectedCo];
    graphics = &graphicsTable[coIndex];
    mission = gPlayerProgress[PLAYER_PROGRESS_CURRENT_MISSION];
    dialogueIndex = graphics->missionDialogueIndex;
    dialogueOffset = (dialogueIndex + mission * 7) << 2;
    dialogues += 4;
    StartEvent(*(void **)(dialogues + dialogueOffset));
}

/* Stops the dialogue of the CO that was speaking on the campaign map and clears the dialogue window. */
void StopSelectedCoDialogue(void)
{
    struct CampaignMapScreen *map;
    struct CoGraphics *graphics;
    u8 *dialogues;
    struct CoGraphics *graphicsTable;
    s32 selectedCo;
    u8 coIndex;
    u8 mission;
    u8 dialogueIndex;
    s32 dialogueOffset;

    EndTaskByScript(&gTextTaskScript);
    dialogues = gMissionBriefingDialogues;
    graphicsTable = gCoGraphics;

    map = gCampaignMap;
    selectedCo = map->dialogueCo;
    coIndex = map->coChoices[selectedCo];

    graphics = &graphicsTable[coIndex];
    mission = gPlayerProgress[PLAYER_PROGRESS_CURRENT_MISSION];
    dialogueIndex = graphics->missionDialogueIndex;

    dialogueOffset = (dialogueIndex + mission * 7) << 2;
    dialogues += 4;
    EndEventByScript(*(s32 *)(dialogues + dialogueOffset));
    ClearDialogueText();
}

/* Makes background 2 translucent over background 3 and the sprites on the campaign map screen. */
void SetupCampaignMapBlend(void)
{
    ResetBlendRegisters();
    gBlendCnt.effect = 1;
    gBlendCnt.firstTargetBg2 = 1;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendCnt.secondTargetSprites = 1;
    gBlendWeightA = 0xF;
    gBlendWeightB = 6;
}

/* Prepares the campaign map: mission path, CO choices, enemy CO, all graphics and palettes, blending and music. */
void LoadCampaignMapScreen(void)
{
    u8 i;
    u8 co;

    LoadYesNoCharacters_Text(0x44);
    SetupBackgrounds(&gDefaultBackgroundSetup);
    ResetStringCache(0);
    gCampaignMap->selectedCo = 0;
    gCampaignMap->selectionTimer = 0;
    gCampaignMap->selectionDirection = 0;
    gCampaignMap->delay = 0;
    gCampaignMap->panelsStarted = 0;
    gCampaignMap->enemyCoReveal = 0;
    ClearBg0TilemapBuffer();
    ClearBg1TilemapBuffer();
    ClearBg2TilemapBuffer();
    ClearBg3TilemapBuffer();
    gClearedMissionCount = 0;
    while (1)
    {
        gCampaignMap->missionNumbers[gClearedMissionCount] =
            ((struct PlayerProgressView *)gPlayerProgress)->missions[gClearedMissionCount].mapNumber;
        if (((struct PlayerProgressView *)gPlayerProgress)->missions[gClearedMissionCount].isCleared == 0)
            break;
        gClearedMissionCount++;
    }
    ResetMissionPathDots();
    LoadCampaignMapBackground();
    gCampaignMap->coCount = 1;
    co = gMissionCoChoices[gPlayerProgress[PLAYER_PROGRESS_CURRENT_MISSION]].cos[0];
    gCampaignMap->coChoices[0] = co;
    if (gMissionCoChoices[gPlayerProgress[PLAYER_PROGRESS_CURRENT_MISSION]].cos[1] >= 0)
    {
        co = gMissionCoChoices[gPlayerProgress[PLAYER_PROGRESS_CURRENT_MISSION]].cos[1];
        gCampaignMap->coCount++;
    }
    gCampaignMap->coChoices[1] = co;
    if (gMissionCoChoices[gPlayerProgress[PLAYER_PROGRESS_CURRENT_MISSION]].cos[2] >= 0)
    {
        co = gMissionCoChoices[gPlayerProgress[PLAYER_PROGRESS_CURRENT_MISSION]].cos[2];
        gCampaignMap->coCount++;
    }
    gCampaignMap->coChoices[2] = co;
    FindMissionForEachCoChoice();
    gCampaignMap->enemyCo = GetMissionEnemyCo();
    CopyMemory(GetCoIconTiles(gCampaignMap->coChoices[0]), 0x06010DA0, 0x80);
    CopyMemory(GetCoIconTiles(gCampaignMap->coChoices[1]), 0x06010E20, 0x80);
    CopyMemory(GetCoIconTiles(gCampaignMap->coChoices[2]), 0x06010EA0, 0x80);
    if (gPlayerProgress[0x21] != 0)
    {
        co = 3;
        i = 5;
    }
    else
    {
        co = 0;
        i = 4;
    }
    LoadScreenTitle(i, 0x28, 0xC, co);
    DrawTilemapRect(&gBg2TilemapBuffer, &gCampaignMapPanelTilemap, 0, 1, 0x2008);
    LoadPalette(&gPanelPalette, 0x40, 0x20);
    for (i = 0; i < gCampaignMap->coCount; i++)
    {
        LoadPalette(GetCoPalette(gCampaignMap->coChoices[i]), i * 0x20 + 0x2A0, 0x20);
        CopyMemory(gCampaignCoFaceTiles[gCoGraphics[gCampaignMap->coChoices[i]].missionDialogueIndex],
                   i * 0x100 + 0x06010200, 0x100);
    }
    CopyMemory(gMissionMarkerTiles[gMissionMarkerFrames[0xC]], 0x06010A00, 0x200);
    LoadPalette(&gCoIconPalette, 0x360, 0x20);
    LoadCoFaceTiles(gCampaignMap->enemyCo, 0x7D);
    if (gMissionCoChoices[gPlayerProgress[PLAYER_PROGRESS_CURRENT_MISSION]].isHidden == 0)
    {
        CopyMemory(GetCoIconTiles(gCampaignMap->enemyCo), 0x06010F20, 0x80);
        LoadCoSpritePalette(gCampaignMap->enemyCo, 8);
    }
    else
    {
        CopyMemory(gMissionMarkerTiles[gMissionMarkerFrames[1]], 0x06010F20, 0x80);
        LoadPalette(&gBlackPalette, 0x300, 0x20);
        CopyMemory(gMissionMarkerTiles[gMissionMarkerFrames[0]], 0x060111A0, 0x100);
        LoadPalette(&gCommonSpritePalette, 0x240, 0x20);
    }
    LoadPalette(&gPanelPalette, 0x320, 0x20);
    CopyMemory(gMissionMarkerTiles[gMissionMarkerFrames[2]], 0x060112A0, 0x1C0);
    LoadPalette(&gCampaignMapMarkerPalette, 0x340, 0x20);
    CopyMemory(gMissionMarkerTiles[gMissionMarkerFrames[3]], 0x06010C00, 0x80);
    CopyMemory(gMissionMarkerTiles[gMissionMarkerFrames[7]], 0x06010C80, 0x80);
    ((s32 (*)(void *, s32))DecompressNow)(&gCampaignMapSpriteGraphics, 0x06010D00);
    LoadPalette(&gCampaignMapSpritePalette, 0x260, 0x20);
    LoadPalette(&gCampaignMapSpritePalette, 0x280, 0x20);
    CopyMemory(gMissionMarkerTiles[gMissionMarkerFrames[0xB]], 0x06010D80, 0x20);
    LoadRankEmblemGraphics(0xA3, 0, 0xD);
    LoadPalette(&gSharedSpritePalette, 0x3A0, 0x20);
    RequestBg0TilemapUpdate();
    RequestBg1TilemapUpdate();
    RequestBg2TilemapUpdate();
    RequestBg3TilemapUpdate();
    SetupCampaignMapBlend();
    if (gCampaignMap->missionNumbers[gClearedMissionCount] == 0x20)
        PlayMusic(0xDC);
    else
        PlayMusic(0xCE);
}

/*
 * If the mission depends on the chosen CO, starts the tasks that scroll the map to that mission
 * and draw the dotted path to it.
 */
void StartScrollToSelectedMission(void)
{
    gCampaignMap->briefingState = 0;
    if (gCampaignMap->missionForCoChoice[0] != NO_CO_DEPENDENT_MISSION)
    {
        gCampaignMap->pathState = 1;
        CreateTask(&gScrollToSelectedMissionScript, 0);
        CreateTask(&gMissionPathScript, 0);
    }
}

/*
 * Lets the player pick a CO on the campaign map with up/down while that CO's dialogue asks for
 * confirmation, then stores the chosen CO in the game state once the answer is Yes.
 */
void UpdateCampaignCoSelection(void)
{
    u8 coMoved;
    s32 activeEvent;

    coMoved = 0;
    if (gCampaignMap->missionForCoChoice[0] != NO_CO_DEPENDENT_MISSION
        && gCampaignMap->pathState != CAMPAIGN_PATH_STATE_FINISHED)
        return;

    switch (gCampaignMap->briefingState)
    {
    case 0:
        StartEvent(&gCoSelectionDialogue);
        gCampaignMap->briefingState++;
        break;

    case 1:
        if ((u8)IsAnyEventActive() != 0)
            return;
        CreateTask(&gCoSelectionCursorScript, 0);
        StartSelectedCoDialogue();
        gCampaignMap->panelsStarted++;
        gCampaignMap->briefingState++;
        break;

    case 2:
        if (gCampaignMap->coCount > 1 && gCampaignMap->selectionTimer == 0)
        {
            if (gKeyState->pressed & KEY_UP)
            {
                if (gCampaignMap->selectedCo != 0)
                {
                    gCampaignMap->selectedCo = gCampaignMap->selectedCo - 1;
                    gCampaignMap->selectionTimer = CAMPAIGN_SELECTION_MOVE_DELAY;
                    gCampaignMap->selectionDirection = coMoved;
                }
                else
                {
                    gCampaignMap->selectedCo = gCampaignMap->coCount - 1;
                    gCampaignMap->selectionTimer = CAMPAIGN_SELECTION_WRAP_DELAY;
                    gCampaignMap->selectionDirection++;
                }
                coMoved = 1;
                PlaySoundEffect(SOUND_CURSOR);
            }
            if (gKeyState->pressed & KEY_DOWN)
            {
                if (gCampaignMap->selectedCo < gCampaignMap->coCount - 1)
                {
                    gCampaignMap->selectedCo++;
                    gCampaignMap->selectionTimer = CAMPAIGN_SELECTION_MOVE_DELAY;
                    gCampaignMap->selectionDirection++;
                }
                else
                {
                    gCampaignMap->selectedCo = 0;
                    gCampaignMap->selectionTimer = CAMPAIGN_SELECTION_WRAP_DELAY;
                    gCampaignMap->selectionDirection = 0;
                }
                coMoved = 1;
                PlaySoundEffect(SOUND_CURSOR);
            }
            if (coMoved == 1)
            {
                StopSelectedCoDialogue();
                StartSelectedCoDialogue();
            }
        }
        activeEvent = (u8)IsAnyEventActive();
        if (activeEvent != 0)
            return;
        PlaySoundEffect(0x71);
        if (gDialogueAnswer == 1)
        {
            StopSelectedCoDialogue();
            StartSelectedCoDialogue();
            return;
        }
        EndTaskByScript(&gScrollToSelectedMissionScript);
        gCampaignMap->briefingState = activeEvent;
        gGameState.cos[1] = gCampaignMap->coChoices[(s16)gCampaignMap->selectedCo];
        ClearTaskUpdateFunction(gCurrentTask);
        return;

    default:
        return;
    }
}

/* Starts the mission briefing once, then ends its own step when no event is active any more. */
void ShowMissionBriefing(void)
{
    u8 anyEvent;

    if (gCampaignMap->briefingState == 0)
    {
        StartEvent(&gMissionBriefingEvent);
        gCampaignMap->briefingState++;
        return;
    }
    anyEvent = IsAnyEventActive();
    if (anyEvent == 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
        gCampaignMap->briefingState = anyEvent;
    }
}

/* Draws the cursor beside the selected CO panel of the campaign map, sliding it to its new row. */
void DrawCoSelectionCursor(void)
{
    u16 y;

    if (gCampaignMap->selectionTimer != 0)
        gCampaignMap->selectionTimer = gCampaignMap->selectionTimer / 2;
    if (gCampaignMap->selectionDirection == 0)
        y = gCampaignMap->selectionTimer
            + (gCoPanelTopRows[gCampaignMap->coCount - 1] + gCampaignMap->selectedCo * 3) * 8;
    else
        y = (gCoPanelTopRows[gCampaignMap->coCount - 1] + gCampaignMap->selectedCo * 3) * 8
            - gCampaignMap->selectionTimer;
    DrawSprite(0, (s16)y, (s32 *)&gCoSelectionCursorSprite, 0xB050);
}

/* Cycles eight colours of the campaign CO selection cursor and queues its drawing. */
void UpdateCoSelectionCursor(void)
{
    u16 i;
    u32 frame;

    frame = ((gFrameCounter % 120U) << 14) >> 16;
    for (i = 0; i <= 7; i++)
    {
        LoadPaletteAlt(((s32)(frame + i) % 15) * 2 + &gCampaignCursorCycleColors,
                       (u32)((i << 17) + 0x03700000) >> 16, 2);
    }
    QueueDrawCallback(&DrawCoSelectionCursor + 1, 0);
}

/* Sets the state that replaces the hidden CO's name and fades in the enemy CO portrait. */
void StartEnemyCoReveal(void)
{
    gCampaignMap->enemyCoReveal = CAMPAIGN_ENEMY_CO_REVEAL_START;
}

/*
 * Draws the enemy CO panel on the right of the campaign map (portrait, name, label, translucent
 * background) and fades in the portrait when a hidden CO is revealed.
 */
void UpdateEnemyCoPanel(void)
{
    u32 revealState;

    DrawSprite((s16)(gCampaignMap->enemyCoPanelOffset + 0xC3), 0x40, &gSprite32x8, 0xB079);
    if (gMissionCoChoices[gPlayerProgress[PLAYER_PROGRESS_CURRENT_MISSION]].isHidden != 0
        && gCampaignMap->enemyCoReveal == 0)
        DrawSprite((s16)(gCampaignMap->enemyCoPanelOffset + 0xCB), 0x20, &gSprite16x32, 0x208D);
    DrawSprite((s16)((gCampaignMap->enemyCoPanelOffset + 0xC2) | 0x1000), 0x20, &gSprite32x32, 0x807D);
    DrawSprite((s16)(gCampaignMap->enemyCoPanelOffset + 0x90), 0x38, &gEnemyCoPanelLabelSprite, 0x95);
    DrawSprite((s16)(gCampaignMap->enemyCoPanelOffset + 0x90), 0x438, &gEnemyCoPanelBackgroundSprite, 0x9000);
    revealState = gCampaignMap->enemyCoReveal >> 5;
    switch (revealState)
    {
    case 1:
        ((s32 (*)(void *, s32))DecompressNow)(GetCoIconTiles(gCampaignMap->enemyCo), 0x06010F20);
        ClearPaletteFades();
        StartPaletteFadeWithColors((u16 *)GetCoPalette(gCampaignMap->enemyCo), 0x18, 1, 1);
        gCampaignMap->enemyCoReveal += 0x20;
    case 2:
        UpdatePaletteFades();
        gCampaignMap->enemyCoReveal += 1;
        if (gCampaignMap->enemyCoReveal == 0)
            gCampaignMap->enemyCoReveal += 0x20;
        return;
    }
}

/*
 * Draws the 30x6 dialogue window into its tilemap buffer and sets the blend values that make it
 * see-through; called from dialogue scripts.
 */
void SetupTranslucentDialogueWindow(void)
{
    DrawTilemapRect(&gDialogueWindowTilemapBuffer, &gDialogueWindowTilemap2, 0, 0, 0x2000);
    gDialogueBlendCnt.effect = 1;
    gDialogueBlendCnt.firstTargetBg2 = 1;
    gDialogueBlendCnt.secondTargetBg3 = 1;
    gDialogueBlendCnt.secondTargetSprites = 1;
    gDialogueBlendWeightA = 0xF;
    gDialogueBlendWeightB = 6;
}

/* Start of the task that slides in one CO panel: stores the panel number and plays a sound. */
void StartCoPanelSlide(struct Task *task)
{
    task->work.coPanelSlide.coIndex = gCampaignMap->panelSlideIndex;
    PlaySoundEffect(CAMPAIGN_SOUND_PANEL_SLIDE);
}

/*
 * Reduces the horizontal offset of the task's CO panel by a third each frame and ends the step
 * when it is in place.
 */
void UpdateCoPanelSlide(struct Task *task)
{
    u16 panelOffset;

    panelOffset = gCampaignMap->panelOffsets[task->work.coPanelSlide.coIndex];
    gCampaignMap->panelOffsets[task->work.coPanelSlide.coIndex] = panelOffset - panelOffset / 3;
    panelOffset = gCampaignMap->panelOffsets[task->work.coPanelSlide.coIndex] / 3;
    if (panelOffset == 0)
    {
        gCampaignMap->panelOffsets[task->work.coPanelSlide.coIndex] = panelOffset;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Slides in the available CO panels one after another every 15 frames, holding back the last one,
 * with a music change, for some missions; returns 1 when all have been started.
 */
u8 ShowCoPanelsInSequence(void)
{
    struct Task *task = &gTasks[gCurrentTask];
    s32 allStarted;
    s16 delay;
    s32 panel;

    allStarted = 0;
    if (task->work.halfwords[3] == 0)
    {
        delay = task->work.halfwords[1];
        switch (delay)
        {
        case 15:
            gCampaignMap->panelSlideIndex = 0;
        case 30:
        case 45:
            CreateTask(&gCoPanelSlideScript, 0);
            panel = gCampaignMap->panelSlideIndex + 1;
            gCampaignMap->panelSlideIndex = panel;
            if ((u8)panel
                == (gCampaignMap->coCount - (u32)gMissionCoChoices[gPlayerProgress[0x20]].delaysLastCoPanel))
            {
                task->work.halfwords[3]++;
                if (gMissionCoChoices[gPlayerProgress[0x20]].delaysLastCoPanel == 0)
                    allStarted = 1;
            }
            break;
        }
        task->work.halfwords[1]++;
    }
    else
    {
        if ((u16)task->work.halfwords[2] == 0x3C)
        {
            PlayMusic(0xDE);
            CreateTask(&gCoPanelSlideScript, 0);
            allStarted = 1;
        }
        task->work.halfwords[2]++;
    }
    return allStarted;
}

/*
 * Places the enemy CO panel off screen, starts the task that draws it and plays a sound, before
 * the mission briefing.
 */
void OpenEnemyCoPanel(void)
{
    gCampaignMap->enemyCoPanelOffset = CAMPAIGN_ENEMY_CO_PANEL_OFFSCREEN_X;
    gCampaignMap->briefingState = 0;
    CreateTask(&gEnemyCoPanelScript, 0);
    PlaySoundEffect(CAMPAIGN_SOUND_PANEL_SLIDE);
}

/*
 * Slides in the enemy CO panel, then plays the current mission's briefing dialogue and shows the
 * playable CO panels before or after it depending on the mission.
 */
void UpdateMissionBriefing(void)
{
    struct BriefingDialogues *dialogues;

    if (gCampaignMap->enemyCoPanelOffset != 0)
    {
        if (gCampaignMap->fastForward != 0)
            gCampaignMap->enemyCoPanelOffset -= 6;
        else
            gCampaignMap->enemyCoPanelOffset -= 4;
        if (gCampaignMap->enemyCoPanelOffset > 0)
            return;
        gCampaignMap->enemyCoPanelOffset = 0;
    }
    if (gCampaignMap->enemyCoPanelOffset != 0)
        return;
    switch (gCampaignMap->briefingState)
    {
    case 0:
        if (gMissionCoChoices[gPlayerProgress[0x20]].panelsBeforeBriefing)
        {
            if (ShowCoPanelsInSequence() != 0)
                gCampaignMap->briefingState++;
        }
        else
        {
            gCampaignMap->briefingState++;
        }
        break;
    case 1:
        dialogues = (struct BriefingDialogues *)gMissionBriefingDialogues;
        StartEvent(dialogues[gPlayerProgress[0x20]].missionBriefing);
        LoadPalette(&gWindowTextPalette, 0x100, 0x20);
        LoadPalette(&gMapIconPalette, 0x140, 0x20);
        gCampaignMap->briefingState++;
        break;
    case 2:
        AnimateArrowTiles();
        if (IsAnyEventActive() != 0)
            return;
        EndTaskByScript(&gTextTaskScript);
        dialogues = (struct BriefingDialogues *)gMissionBriefingDialogues;
        EndEventByScript(dialogues[gPlayerProgress[0x20]].missionBriefing);
        FillTilemapRect(&gBg0TilemapBuffer, 0, 0xE, 0x1E, 6, 0x174);
        RequestBg0TilemapUpdate();
        gCampaignMap->briefingState++;
        break;
    case 3:
        if (gMissionCoChoices[gPlayerProgress[0x20]].panelsBeforeBriefing == 0)
        {
            if (ShowCoPanelsInSequence() != 0)
                gCampaignMap->briefingState++;
        }
        else
        {
            gCampaignMap->briefingState++;
        }
        break;
    case 4:
        ClearTaskUpdateFunction(gCurrentTask);
        break;
    }
}

/*
 * Draws the translucent background strip of each available CO panel on the left of the campaign
 * map.
 */
void DrawCoPanelBackgrounds(void)
{
    s16 i;
    s16 y;

    y = gCoPanelTopRows[gCampaignMap->coCount - 1];
    for (i = 0; i < gCampaignMap->coCount; i++)
    {
        DrawSprite((-gCampaignMap->panelOffsets[i]) & 0x1FF, (y * 8) | 0x400,
                   (s32 *)&gCoPanelBackgroundSprite, 0x9008);
        y += 3;
    }
}

/* Places every available CO panel off screen and clears its selection offset. */
void ResetCoPanelOffsets(void)
{
    u8 i;

    i = 0;
    if (i < gCampaignMap->coCount)
    {
        do
        {
            gCampaignMap->panelOffsets[i] = 0x40;
            gCampaignMap->panelSelectedOffsets[i] = 0;
            i++;
        } while (i < gCampaignMap->coCount);
    }
}

/*
 * Draws and animates the campaign map's sprites: title, CO panels with ranks already earned,
 * markers of next and cleared missions; also notes whether A or B is held to speed things up.
 */
void UpdateCampaignMapSprites(void)
{
    s16 i;
    s16 y;
    u16 coForRank;
    u16 cycleColorIndex;
    u16 id;
    u32 markerFrame;
    u16 ox;
    u16 oy;
    u16 tile;

    DrawScreenTitle(0x28, 0xC);
    y = gCoPanelTopRows[gCampaignMap->coCount - 1] - 1;
    for (i = 0; i < gCampaignMap->coCount; i++)
    {
        DrawSprite((0x10 - gCampaignMap->panelOffsets[i]) & 0x1FF,
                   (gCoPanelTopRows[gCampaignMap->coCount - 1] + i * 3) * 8 + 6, &gSprite32x8,
                   (i * 4 + 0x6D) | 0xB000);
        if (gCampaignMap->panelsStarted != 0)
        {
            if (gCampaignMap->selectedCo == i)
            {
                if ((gCampaignMap->panelSelectedOffsets[i] += 4) > 0x24)
                    gCampaignMap->panelSelectedOffsets[i] = 0x24;
            }
            else
            {
                if ((gCampaignMap->panelSelectedOffsets[i] -= 6) < 0)
                    gCampaignMap->panelSelectedOffsets[i] = 0;
            }
        }
        DrawSprite((-gCampaignMap->panelOffsets[i] + gCampaignMap->panelSelectedOffsets[i]) & 0x1FF, y * 8,
                   &gSprite32x16, (i * 8 + 0x10) | ((i + 5) << 12));
        if (gCampaignMap->missionForCoChoice[0] == 0xFF)
            id = gCampaignMap->missionNumbers[gClearedMissionCount];
        else
            id = gCampaignMap->missionForCoChoice[i];
        switch (i)
        {
        case 0:
            coForRank = gMissionCoChoices[id].cos[0];
            break;
        case 1:
            coForRank = gMissionCoChoices[id].cos[1];
            break;
        case 2:
            coForRank = gMissionCoChoices[id].cos[2];
            break;
        }
        id = GetCampaignMissionRank(id, coForRank, gPlayerProgress[0x21]);
        if (id <= 5)
            ((s32 (*)(s16, u16, u16, u16, s32, s32))DrawRankEmblems)(
                (-gCampaignMap->panelOffsets[i] + gCampaignMap->panelSelectedOffsets[i] + 0x1D) & 0x1FF,
                y * 8 - 1, 5 - id, 1, 0xA3, 0xD);
        y += 3;
    }
    QueueDrawCallback((u8 *)DrawCoPanelBackgrounds + 1, 0x7F);
    if (gCampaignMap->frameCounter > 0x17)
        gCampaignMap->frameCounter = 0;
    markerFrame = (gCampaignMap->frameCounter / 6u) << 24;
    gCampaignMap->frameCounter++;
    CopyMemory(gMissionMarkerTiles[gMissionMarkerFrames[(markerFrame >> 24) + 3]], 0x06010C00, 0x80);
    CopyMemory(gMissionMarkerTiles[gMissionMarkerFrames[(markerFrame >> 24) + 7]], 0x06010C80, 0x80);
    ox = -gBg3ScrollX;
    oy = -gBg3ScrollY;
    i = gClearedMissionCount;
    if (gCampaignMap->missionForCoChoice[0] == 0xFF)
    {
        tile = 0x60;
        if (gCampaignMap->pathState <= 1)
            tile = 0x68;
        DrawSprite((gMissionMapPositions[gCampaignMap->missionNumbers[i]].x + ox) & 0x1FF,
                   (gMissionMapPositions[gCampaignMap->missionNumbers[i]].y + oy) & 0xFF, &gSprite16x16,
                   tile | 0x3800);
    }
    else
    {
        for (i = 0; i < gCampaignMap->coCount; i++)
        {
            id = 3;
            tile = 0x60;
            if (i != gCampaignMap->selectedCo || gCampaignMap->pathState <= 1)
                tile = 0x68;
            else
                id = 4;
            DrawSprite((gMissionMapPositions[gCampaignMap->missionForCoChoice[i]].x + ox) & 0x1FF,
                       (gMissionMapPositions[gCampaignMap->missionForCoChoice[i]].y + oy) & 0xFF,
                       &gSprite16x16, tile | (id << 12) | 0x800);
        }
        cycleColorIndex = (gFrameCounter % 120) / 4 % 15;
        LoadPaletteAlt(&gMissionMarkerCycleColors[cycleColorIndex], 0x29C, 2);
    }
    if (i != 0)
    {
        for (i = gClearedMissionCount - 1; i >= 0; i--)
            DrawSprite((gMissionMapPositions[gCampaignMap->missionNumbers[i]].x + ox) & 0x1FF,
                       (gMissionMapPositions[gCampaignMap->missionNumbers[i]].y + oy) & 0xFF, &gSprite16x16,
                       0x3864);
    }
    id = (gFrameCounter % 120) / 4;
    for (i = 0; i < 8; i++)
        ((s32 (*)(void *, u16, s32))LoadPaletteAlt)(&gEnemyCoLabelCycleColors[(id + i) % 15],
                                                    (i + 1) * 2 + 0x340, 2);
    gCampaignMap->fastForward = 0;
    if (gKeyState->held & 3)
        gCampaignMap->fastForward++;
}

/*
 * Waits about 45 frames before the next step of the campaign map, six times faster while A or B is
 * held.
 */
void WaitCampaignMapDelay(void)
{
    if (gCampaignMap->fastForward != 0)
        gCampaignMap->delay = gCampaignMap->delay + 6;
    else
        gCampaignMap->delay = gCampaignMap->delay + 1;
    if ((u32)gCampaignMap->delay > CAMPAIGN_MAP_DELAY_LIMIT)
    {
        gCampaignMap->delay = 0;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Computes the directions and distances between the current background scroll and the target
 * scroll position on the campaign map.
 */
void ComputeCampaignMapScroll(void)
{
    gCampaignMap->scrollDirection = 0;
    gCampaignMap->scrollDistanceX = gBg3ScrollX;
    if ((s16)gBg3ScrollX > (s16)gCampaignMap->scrollTargetX)
    {
        gCampaignMap->scrollDirection |= SCROLL_LEFT;
        gCampaignMap->scrollDistanceX = gCampaignMap->scrollDistanceX - gCampaignMap->scrollTargetX;
    }
    else
    {
        gCampaignMap->scrollDirection |= SCROLL_RIGHT;
        gCampaignMap->scrollDistanceX = gCampaignMap->scrollTargetX - gCampaignMap->scrollDistanceX;
    }

    gCampaignMap->scrollDistanceY = gBg3ScrollY;
    if ((s16)gBg3ScrollY > (s16)gCampaignMap->scrollTargetY)
    {
        gCampaignMap->scrollDirection |= SCROLL_UP;
        gCampaignMap->scrollDistanceY = gCampaignMap->scrollDistanceY - gCampaignMap->scrollTargetY;
    }
    else
    {
        gCampaignMap->scrollDirection |= SCROLL_DOWN;
        gCampaignMap->scrollDistanceY = gCampaignMap->scrollTargetY - gCampaignMap->scrollDistanceY;
    }
}

/*
 * Advances the campaign map's scroll towards its target over 120 steps, six times faster when A or
 * B is held or when several missions are offered.
 */
void StepCampaignMapScroll(void)
{
    struct CampaignMapScreen *map;
    u8 *stepPtr;
    s32 stepValue;
    s32 cappedStep;
    u16 progressX;
    u16 progressY;

    map = gCampaignMap;
    if (map->missionForCoChoice[0] == NO_CO_DEPENDENT_MISSION && map->fastForward == 0)
    {
        stepPtr = &map->scrollStep;
        stepValue = *stepPtr + 1;
    }
    else
    {
        stepPtr = &map->scrollStep;
        stepValue = *stepPtr + 6;
    }
    *stepPtr = stepValue;

    cappedStep = gCampaignMap->scrollStep;
    if ((u32)cappedStep > CAMPAIGN_SCROLL_STEPS - 2)
        cappedStep = CAMPAIGN_SCROLL_STEPS - 1;

    progressX = (u16)((s16)gCampaignMap->scrollDistanceX * (cappedStep + 1) / CAMPAIGN_SCROLL_STEPS);
    if (gCampaignMap->scrollDirection & SCROLL_LEFT)
        gBg3ScrollX = gCampaignMap->scrollStartX - progressX;
    if (gCampaignMap->scrollDirection & SCROLL_RIGHT)
        gBg3ScrollX = gCampaignMap->scrollStartX + progressX;

    progressY = (u16)((s16)gCampaignMap->scrollDistanceY * (cappedStep + 1) / CAMPAIGN_SCROLL_STEPS);
    if (gCampaignMap->scrollDirection & SCROLL_UP)
        gBg3ScrollY = gCampaignMap->scrollStartY - progressY;
    if (gCampaignMap->scrollDirection & SCROLL_DOWN)
        gBg3ScrollY = gCampaignMap->scrollStartY + progressY;
}

/*
 * If a mission has already been cleared, sets the scroll target to the next mission and starts
 * drawing the dotted path to it.
 */
void StartScrollToNextMission(void)
{
    struct CampaignMapScreen *map;
    struct MapPosition *tbl;
    u8 idx;
    s16 targetX;
    u8 initialStep;
    u16 scrollValue;

    if (gClearedMissionCount != 0)
    {
        map = gCampaignMap;
        tbl = gMissionMapPositions;
        idx = gClearedMissionCount;
        targetX = tbl[map->missionNumbers[idx]].x - MAP_SCROLL_CENTER_X;
        initialStep = 0;
        map->scrollTargetX = targetX;
        idx = gClearedMissionCount;
        map->scrollTargetY = tbl[map->missionNumbers[idx]].y - MAP_SCROLL_CENTER_Y;
        scrollValue = gBg3ScrollX;
        map->scrollStartX = scrollValue;
        scrollValue = gBg3ScrollY;
        map->scrollStartY = scrollValue;
        map->scrollStep = initialStep;
        ComputeCampaignMapScroll();
        CreateTask(&gMissionPathScript, 0);
    }
}

/*
 * Scrolls the campaign map to the next mission and ends the step when done, or at once if no
 * mission has been cleared.
 */
void UpdateScrollToNextMission(void)
{
    if (gClearedMissionCount == 0)
    {
        ClearTaskUpdateFunction(gCurrentTask);
        return;
    }
    StepCampaignMapScroll();
    if ((u32)gCampaignMap->scrollStep > CAMPAIGN_SCROLL_STEPS + CAMPAIGN_SCROLL_SETTLE)
        ClearTaskUpdateFunction(gCurrentTask);
}

/* Sets the scroll target to the mission tied to the currently selected CO and starts the scroll. */
void StartScrollToSelectedMission_CampaignMap(void)
{
    struct CampaignMapScreen *map;
    u8 mission;

    gCampaignMap->selectedScrollActive = 1;
    map = gCampaignMap;
    map->scrolledCo = map->selectedCo;
    mission = map->missionForCoChoice[(s16)map->selectedCo];
    map->scrollTargetX = gMissionMapPositions[mission].x - MAP_SCROLL_CENTER_X;
    map->scrollTargetY = gMissionMapPositions[mission].y - MAP_SCROLL_CENTER_Y;
    map->scrollStartX = gBg3ScrollX;
    map->scrollStartY = gBg3ScrollY;
    map->scrollStep = 0;
    ComputeCampaignMapScroll();
}

/*
 * Restarts the campaign map scroll when the selected CO changes and advances it until that CO's
 * mission is reached.
 */
void UpdateScrollToSelectedMission(void)
{
    if (gCampaignMap->scrolledCo != gCampaignMap->selectedCo)
        StartScrollToSelectedMission_CampaignMap();
    if (gCampaignMap->selectedScrollActive != 0)
    {
        StepCampaignMapScroll();
        if ((u32)gCampaignMap->scrollStep > CAMPAIGN_SCROLL_STEPS + CAMPAIGN_SCROLL_SETTLE)
            gCampaignMap->selectedScrollActive = 0;
    }
}

/*
 * Draws the visible dots of the path between the last cleared mission and the next or selected
 * one.
 */
void DrawMissionPathDots(void)
{
    u16 scrollX, scrollY;
    u16 lastCleared, i, dotIndex;
    u8 fromMission, toMission;
    u16 dotX, dotY;

    scrollX = -gBg3ScrollX;
    scrollY = -gBg3ScrollY;
    lastCleared = gClearedMissionCount - 1;
    fromMission = gCampaignMap->missionNumbers[lastCleared];
    if (gCampaignMap->missionForCoChoice[0] == NO_CO_DEPENDENT_MISSION)
        toMission = gCampaignMap->missionNumbers[lastCleared + 1];
    else
        toMission = gCampaignMap->missionForCoChoice[gCampaignMap->selectedCo];
    for (i = 0; i < gCampaignMap->pathDotCount; i++)
    {
        struct UnsignedMapPosition *tbl;
        struct UnsignedMapPosition *posA;
        struct UnsignedMapPosition *posB;

        dotIndex = i + 1;
        tbl = (struct UnsignedMapPosition *)gMissionMapPositions;
        posA = &tbl[fromMission];
        posB = &tbl[toMission];
        dotX = posA->x + dotIndex * ((u16)(posB->x / 6) - (u16)(posA->x / 6));
        dotY = posA->y + dotIndex * ((u16)(posB->y / 6) - (u16)(posA->y / 6)) + 0xA;
        DrawSprite((dotX + scrollX) & SPRITE_X_MASK, (dotY + scrollY) & SPRITE_Y_MASK, &gSprite8x8,
                   TILE_MISSION_PATH_DOT);
    }
}

/* Ends the task that draws the dotted path between missions. */
void StopMissionPathDots(void)
{
    EndTaskByScript((void *)&gMissionPathDotsScript);
}

/*
 * Clears the dotted path's timer and dot count, and marks the path as finished if no mission has
 * been cleared yet.
 */
void ResetMissionPathDots(void)
{
    gCampaignMap->pathDotTimer = 0;
    gCampaignMap->pathDotCount = 0;
    if (gClearedMissionCount != 0)
    {
        gCampaignMap->pathState = 0;
        return;
    }
    gCampaignMap->pathState = CAMPAIGN_PATH_STATE_FINISHED;
}

/*
 * Adds a dot to the path between missions every 30 frames with a sound, up to five, then marks the
 * path as finished; faster while A or B is held.
 */
void UpdateMissionPathDots(void)
{
    u16 i;
    u32 iterations;

    iterations = (gCampaignMap->fastForward != 0) ? 6 : 1;
    for (i = 0; i < iterations; i++)
    {
        switch (gCampaignMap->pathDotTimer)
        {
        case 0:
            CreateTask(&gMissionPathDotsScript, MISSION_PATH_DOT_TASK_PRIORITY);
        case 2 * MISSION_PATH_DOT_PERIOD:
        case 3 * MISSION_PATH_DOT_PERIOD:
        case 4 * MISSION_PATH_DOT_PERIOD:
        case MISSION_PATH_DOT_PERIOD:
            PlaySoundEffect(SOUND_MISSION_PATH_DOT);
            gCampaignMap->pathDotCount = gCampaignMap->pathDotCount + 1;
            break;
        }
        gCampaignMap->pathDotTimer = gCampaignMap->pathDotTimer + 1;
    }
    if ((u32)gCampaignMap->pathDotTimer > MISSION_PATH_DOT_LIMIT)
    {
        gCampaignMap->pathState = CAMPAIGN_PATH_STATE_FINISHED;
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/*
 * Draws lines step by step from the screen edges to the centre of the campaign map, then a 4x4
 * target frame around the mission.
 */
void DrawMissionCrosshair(void)
{
    u8 i;
    u32 steps;

    steps = gCampaignMap->fastForward ? 2 : 1;
    for (i = 0; i < steps; i++)
    {
        switch (gCampaignMap->crosshairTimer)
        {
        case 0:
            gBg1TilemapBuffer[0x120] = 0x303D;
        case 1:
        case 2:
        case 3:
        case 4:
            gBg1TilemapBuffer[gCampaignMap->crosshairTimer + 0x121] = 0x303D;
            gBg1TilemapBuffer[0x15E - gCampaignMap->crosshairTimer] = 0x303C;
            RequestBg1TilemapUpdate();
            break;
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
        case 10:
        case 11:
        case 12:
            gBg1TilemapBuffer[gCampaignMap->crosshairTimer + 0x121] = 0x303D;
            gBg1TilemapBuffer[0x15E - gCampaignMap->crosshairTimer] = 0x303C;
            gBg1TilemapBuffer[(gCampaignMap->crosshairTimer - 5) * 32 + 0x10] = 0x303E;
            gBg1TilemapBuffer[(0x18 - gCampaignMap->crosshairTimer) * 32 + 0xF] = 0x303F;
            RequestBg1TilemapUpdate();
            break;
        case 13:
            DrawTilemapRect(gBg1TilemapBuffer, (u16 *)&gMissionCrosshairTilemap, 0xE, 8, 0x302C);
            RequestBg1TilemapUpdate();
            ClearTaskUpdateFunction(gCurrentTask);
            break;
        }
        gCampaignMap->crosshairTimer++;
    }
    if (gCampaignMap->crosshairTimer > 0xE)
        ClearTaskUpdateFunction(gCurrentTask);
}

/* Sets the crosshair animation counter back to zero before the crosshair is erased. */
void ResetMissionCrosshairTimer(void)
{
    gCampaignMap->crosshairTimer = 0;
}

/*
 * Erases the target frame, then the crosshair's lines step by step from the centre to the screen
 * edges.
 */
void EraseMissionCrosshair(void)
{
    u32 steps;
    u8 i;

    steps = gCampaignMap->fastForward ? 2 : 1;
    for (i = 0; i < steps; i++)
    {
        switch (gCampaignMap->crosshairTimer)
        {
        case 0:
            FillTilemapRect(gBg1TilemapBuffer, 0xE, 8, 4, 4, 0x174);
            RequestBg2TilemapUpdate();
            break;
        case 3:
        case 6:
        case 9:
        case 12:
        case 15:
        case 18:
        case 21:
        case 24:
            FillTilemapRect(gBg1TilemapBuffer, (u16)(0xD - (gCampaignMap->crosshairTimer - 3) / 3), 9, 1, 1,
                            0x174);
            FillTilemapRect(gBg1TilemapBuffer, (u16)((gCampaignMap->crosshairTimer - 3) / 3 + 0x12), 0xA, 1,
                            1, 0x174);
            FillTilemapRect(gBg1TilemapBuffer, 0x10, (u16)(7 - (gCampaignMap->crosshairTimer - 3) / 3), 1, 1,
                            0x174);
            FillTilemapRect(gBg1TilemapBuffer, 0xF, (u16)((gCampaignMap->crosshairTimer - 3) / 3 + 0xC), 1, 1,
                            0x174);
            RequestBg1TilemapUpdate();
            break;
        case 27:
        case 30:
        case 33:
        case 36:
        case 39:
            FillTilemapRect(gBg1TilemapBuffer, (u16)(0xD - (gCampaignMap->crosshairTimer - 3) / 3), 9, 1, 1,
                            0x174);
            FillTilemapRect(gBg1TilemapBuffer, (u16)((gCampaignMap->crosshairTimer - 3) / 3 + 0x12), 0xA, 1,
                            1, 0x174);
            RequestBg1TilemapUpdate();
            break;
        }
        gCampaignMap->crosshairTimer++;
    }
    if (gCampaignMap->crosshairTimer > 0x28)
    {
        FillTilemapRect(gBg1TilemapBuffer, 0, 9, 1, 1, 0x174);
        RequestBg1TilemapUpdate();
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Stops the crosshair's colour cycling and marks the crosshair animation as finished (0xFF). */
void FinishMissionCrosshair(void)
{
    StopMissionCrosshairColors();
    gCampaignMap->crosshairTimer = CROSSHAIR_TIMER_FINISHED;
}

/*
 * Loads the crosshair tiles and starts its animation, or marks it as finished at once when several
 * missions are offered.
 */
void StartMissionCrosshair(void)
{
    struct CampaignMapScreen *map = gCampaignMap;

    map->crosshairTimer = 0;
    if (map->missionForCoChoice[0] == NO_CO_DEPENDENT_MISSION)
    {
        ((s32 (*)(void *, s32))DecompressNow)(&gMissionCrosshairTiles, CROSSHAIR_TILES_VRAM);
        CreateTask(&gMissionCrosshairColorsScript, 0);
        CreateTask(&gMissionCrosshairScript, 0);
        return;
    }
    map->crosshairTimer = CROSSHAIR_TIMER_FINISHED;
}

/* Ends the current step once the crosshair animation is marked as finished. */
void WaitMissionCrosshair(void)
{
    if (gCampaignMap->crosshairTimer == CROSSHAIR_TIMER_FINISHED)
        ClearTaskUpdateFunction(gCurrentTask);
}

/* Cycles eight colours of background palette 3, used by the campaign map's crosshair. */
void CycleMissionCrosshairColors(void)
{
    u32 frame;
    u8 colorIndex;
    u8 i;

    frame = ((gFrameCounter % 120U) << 14) >> 16;
    for (i = 0; i <= 7; i++)
    {
        colorIndex = ((s32)(frame + i) % 15) * 2;
        if ((u32)colorIndex > 0xF)
            colorIndex -= 0xF;
        LoadPaletteAlt(&gCampaignCursorCycleColors + colorIndex * 2, (u32)(((i + 1) << 17) + 0x600000) >> 16,
                       2);
    }
}

/* Ends the task that cycles the crosshair's colours. */
void StopMissionCrosshairColors(void)
{
    EndTaskByScript((void *)&gMissionCrosshairColorsScript);
}

/* Ends the task that draws the enemy CO panel on the campaign map. */
void StopEnemyCoPanel(void)
{
    EndTaskByScript((void *)&gEnemyCoPanelScript);
}

/* Ends the task that draws the campaign CO selection cursor. */
void StopCoSelectionCursor(void)
{
    EndTaskByScript((void *)&gCoSelectionCursorScript);
}

/* Starts the task that draws the campaign map's CO panels and mission markers. */
void StartCampaignMapSprites(void)
{
    CreateTask(&gCampaignMapSpritesScript, CAMPAIGN_MAP_SPRITES_PRIORITY);
}

/* Ends the task that draws the campaign map's CO panels and mission markers. */
void StopCampaignMapSprites(void)
{
    EndTaskByScript((void *)&gCampaignMapSpritesScript);
}

/* Allocates the campaign map screen's working data and starts its main task script. */
void StartCampaignMap(void)
{
    gCampaignMap = AllocateMemory(sizeof(struct CampaignMapScreen));
    CreateTask(&gCampaignMapScript, 0);
}

/* Frees the campaign map screen's working data. */
void FreeCampaignMap(void)
{
    FreeMemory((s32)gCampaignMap);
}
