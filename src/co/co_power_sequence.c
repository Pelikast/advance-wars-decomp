/*
 * CO Power sequence: the CO portrait slides in and out, the power name appears letter by letter,
 * the background scrolls and blends, then the power is applied and the CO dialogue is shown.
 */

#include "system.h"
#include "unit.h"
#include "co.h"
#include "turn.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"
#include "title.h"
#include "sound.h"

#define SPACE_CHAR             0x20
#define POWER_NAME_SPACE_WIDTH 8
#define POWER_NAME_LETTER_STEP 14

#define VIDEO_MEMORY              0x06000000
#define SPRITE_VIDEO_MEMORY       0x06010000
#define TILE_SIZE                 0x20
#define PALETTE_SIZE              0x20 /* 16 colours */
#define BG_PALETTE_OFFSET(number) ((number) * PALETTE_SIZE)
#define SPRITE_PALETTE(number)    (0x200 + (number) * PALETTE_SIZE)

/* Places of the graphics in video memory and palettes */
#define PORTRAIT_TILE      0x14D
#define PORTRAIT_PALETTE   4
#define LETTER_TILE        0x28D
#define LETTER_PALETTE     3
#define TILES_PER_LETTER   8
#define LETTER_SIZE        (TILES_PER_LETTER * TILE_SIZE)
#define ALPHABET_SIZE      0x3000
#define BAND_TILE          0x272
#define BAND_PALETTE       8
#define BAND_TILES_SIZE    0x800
#define BAND_TILES_ADDRESS ((gBg0Cnt.tilesetBlock << 14) + VIDEO_MEMORY + BAND_TILE * TILE_SIZE)

#define SCALE_NORMAL    0x100 /* sprite scale */
#define SCALE_OFFSCREEN 0x200 /* before a letter appears and after it leaves */

/* Direction of the background bands of a CO, with the sign of the scroll speed */
#define BAND_HORIZONTAL_POSITIVE 0
#define BAND_HORIZONTAL_NEGATIVE 1
#define BAND_VERTICAL_POSITIVE   2
#define BAND_VERTICAL_NEGATIVE   3
#define BAND_SPEED               0x18

#define BLEND_EFFECT_TRANSLUCENT 1
#define BLEND_WEIGHT_MAX         16
#define MUSIC_CO_POWER           0xD0

#define PORTRAIT_X_OFFSCREEN 0x130
#define PORTRAIT_X_IN        0x82
#define PORTRAIT_X_OUT       (-0x80)

/* Sprite attribute words of a letter, in the order returned by GetSpriteTaskAttributes. */
struct SpriteTaskAttributes
{
    u32 attr0And1;
    u32 attr2AndAffine;
};

/* A line the campaign CO says when a power is used: player (0 = any), CO, use count, text. */
struct CampaignCoPowerDialogue
{
    u8 player;
    s8 co;
    u8 useCount;
    u8 filler;
    s32 text;
};

/* An entry of gCoData, seen with the function that runs the CO Power (not named in struct CoData). */
struct CoPowerFunctionData
{
    u8 filler00[0x10];
    void (*applyPower)(void);
    u8 filler14[sizeof(struct CoData) - 0x14];
};

/* Texts of a CO; only the line said when using the power outside the campaign is known. */
struct CoPowerQuote
{
    u8 filler00[8];
    s32 text;
};

extern u8 gPowerNameLetterAnimations[];
extern u8 gPowerNameLetterScript[];
extern const u8 gPowerNameScript[];
extern u8 gPowerNameLetterTiles[];
extern u8 gPowerNameAlphabet[];
extern u8 gCoPowerPortraitScript[];
extern u8 gCoPowerBackgroundScript[];
extern u8 gCoPowerSequenceScript[];
extern u8 gPowerNameLetterPalette;
extern u8 gVerticalBandBackgroundTiles[];
extern u8 gVerticalBandBackgroundTilemap[];
extern u16 gCoPowerPortraitX;
extern u16 gCoPowerPortraitY;
extern u8 gCoPowerPortraitCo;
extern struct CampaignCoPowerDialogue *gCampaignCoPowerDialogues[];

#define FIRST_CAMPAIGN_DIALOGUE_MAP 0x82 /* map of the first entry of gCampaignCoPowerDialogues */
#define DIALOGUE_LIST_END           (-1) /* in place of the CO */

/* Draws the large picture of the CO using a power at its current sliding position. */
void DrawCoPowerPortrait(void)
{
    /* The hardware keeps 9 bits of the x position and 8 of the y position. */
    DrawSprite((GetCoPortraitXOffset(gCoPowerPortraitCo) + gCoPowerPortraitX) & 0x1FF,
               gCoPowerPortraitY & 0xFF, &gCoPortraitSprite, (PORTRAIT_PALETTE << 12) | PORTRAIT_TILE);
}

/* Copies the portrait position from the task to the drawing variables and queues the portrait. */
void QueueCoPowerPortrait(struct CoPowerPortraitTask *task)
{
    gCoPowerPortraitX = task->x;
    gCoPowerPortraitY = task->y;
    QueueDrawCallback((s32)DrawCoPowerPortrait, 1);
}

/* Places the CO Power portrait off the right side of the screen. */
void InitCoPowerPortraitPosition(struct CoPowerPortraitTask *task)
{
    task->x = PORTRAIT_X_OFFSCREEN;
    task->y = 3;
}

/*
 * Keeps the CO Power portrait in place until the signal in its task is set, then lets the script
 * continue.
 */
void HoldCoPowerPortrait(struct CoPowerPortraitTask *task)
{
    QueueCoPowerPortrait(task);
    if (task->stopRequested != 0)
    {
        task->stopRequested = 0;
        task->updateFunction = NULL;
    }
}

/* Moves the CO Power portrait left by 8 pixels per frame until it reaches its place. */
void SlideCoPowerPortraitIn(struct CoPowerPortraitTask *task)
{
    task->x -= 8;
    if (task->x < PORTRAIT_X_IN)
    {
        task->x = PORTRAIT_X_IN;
        task->updateFunction = NULL;
    }
    QueueCoPowerPortrait(task);
}

/*
 * Moves the CO Power portrait left with increasing speed until it has left the screen or a signal
 * ends the movement.
 */
void SlideCoPowerPortraitOut(struct CoPowerPortraitTask *task)
{
    /* The speed is in 1/256 pixel per frame. */
    task->speedX += 0x80;
    task->x -= (s16)task->speedX / 256;
    if (task->x < PORTRAIT_X_OUT)
    {
        task->x = PORTRAIT_X_OUT;
        task->updateFunction = NULL;
    }
    QueueCoPowerPortrait(task);
    if (task->stopRequested != 0)
    {
        task->stopRequested = 0;
        task->updateFunction = NULL;
    }
}

/*
 * Brings the scale of a letter of the CO Power name back to normal, halving the difference each
 * frame, then turns scaling off.
 */
void AnimatePowerNameLetterIn(void)
{
    s16 scale;

    scale = GetSpriteTaskScaleX(gCurrentTask);
    scale -= (scale - SCALE_NORMAL) / 2;
    if (scale - SCALE_NORMAL == 1)
        scale = SCALE_NORMAL;
    SetSpriteTaskScaleX(gCurrentTask, scale);
    SetSpriteTaskScaleY(gCurrentTask, scale);
    if (scale == SCALE_NORMAL)
    {
        DisableSpriteTaskTransform(gCurrentTask);
        SetSpriteTaskAnimation(gCurrentTask, 1);
        ClearTaskUpdateFunction(gCurrentTask);
    }
}

/* Turns sprite scaling and double size on again for a letter before its leaving animation. */
void PreparePowerNameLetterOut(void)
{
    EnableSpriteTaskTransform(gCurrentTask);
    EnableSpriteTaskDoubleSize(gCurrentTask);
}

/*
 * Raises the scale value of a letter of the CO Power name by 0x20 per frame up to 0x200, then lets
 * its script continue.
 */
void AnimatePowerNameLetterOut(void)
{
    s16 scale;

    SetSpriteTaskAnimation(gCurrentTask, 0);
    scale = GetSpriteTaskScaleX(gCurrentTask);
    scale += 0x20;
    SetSpriteTaskScaleX(gCurrentTask, scale);
    SetSpriteTaskScaleY(gCurrentTask, scale);
    if (scale == SCALE_OFFSCREEN)
        ClearTaskUpdateFunction(gCurrentTask);
}

/* Creates the animated sprite of one letter of the CO Power name at x, using a loaded tile. */
void CreatePowerNameLetter(s32 x, s32 letter)
{
    s8 task;
    struct SpriteTaskAttributes attributes;
    struct SpriteTaskAttributes newAttributes;
    u32 tile;

    task = CreateSpriteTaskFromSet(&gPowerNameLetterScript, 0, &gPowerNameLetterAnimations, 0, 0);
    GetSpriteTaskAttributes((s32 *)&attributes, task);
    newAttributes = attributes;
    /* Replace the palette (bits 12-15), then the tile number (bits 0-9). */
    newAttributes.attr2AndAffine = (newAttributes.attr2AndAffine & ~0xF000) | (LETTER_PALETTE << 12);
    tile = (letter * TILES_PER_LETTER + LETTER_TILE) & 0x3FF;
    newAttributes.attr2AndAffine = (newAttributes.attr2AndAffine & ~0x3FF) | tile;
    /* The two words are passed as one structure; needed to match. */
    ((void (*)(s16, struct SpriteTaskAttributes))SetSpriteTaskAttributes)(task, newAttributes);
    SetSpriteTaskPosition(task, x + 20, SCREEN_HEIGHT / 2);
    EnableSpriteTaskTransform(task);
    EnableSpriteTaskDoubleSize(task);
    SetSpriteTaskScaleX(task, SCALE_OFFSCREEN);
    SetSpriteTaskScaleY(task, SCALE_OFFSCREEN);
}

/*
 * Makes the letters of the CO Power name appear one after the other, moving 14 pixels per letter
 * and 8 per space, until the text ends.
 */
void UpdatePowerNameLetters(struct Task *task)
{
    u16 timer;
    u8 character;
    u8 isSpace;

    do
    {
        isSpace = FALSE;
        timer = task->work.powerName.timer;
        task->work.powerName.timer = timer + 1;
        if ((s16)timer > 1)
        {
            task->work.powerName.timer = 0;
            character = task->work.powerName.text[task->work.powerName.index];
            if (character != 0)
            {
                if (character == SPACE_CHAR)
                {
                    task->work.powerName.index++;
                    task->work.powerName.x += POWER_NAME_SPACE_WIDTH;
                    task->work.powerName.timer = 2; /* no wait before the next letter */
                    isSpace = TRUE;
                }
                else
                {
                    CreatePowerNameLetter((s16)task->work.powerName.x, task->work.powerName.letterIndex);
                    task->work.powerName.index++;
                    task->work.powerName.x += POWER_NAME_LETTER_STEP;
                    task->work.powerName.letterIndex++;
                }
            }
            else
            {
                task->updateFunction = NULL;
            }
        }
    } while (isSpace);
}

/* Starts the task that shows the CO Power name letter by letter and copies the text into it. */
void StartPowerNameAnimation(u8 *text)
{
    struct Task *task;
    u8 i;

    task = CreateTask(&gPowerNameScript, 0);
    for (i = 0; text[i] != 0; i++)
        task->work.powerName.text[i] = text[i];
    task->work.powerName.text[i] = 0;
}

/*
 * Decompresses the large alphabet and copies to sprite memory the tiles of each letter of the text,
 * skipping spaces.
 */
void LoadPowerNameLetterTiles(u8 *text)
{
    s32 alphabetTiles;
    u16 letterCount;
    u16 i;
    u16 j;

    alphabetTiles = (s32)AllocateMemory(ALPHABET_SIZE);
    Decompress(gPowerNameLetterTiles, alphabetTiles);
    letterCount = 0;
    for (i = 0; text[i] != 0; i++)
    {
        if (text[i] != SPACE_CHAR)
        {
            for (j = 0; gPowerNameAlphabet[j] != 0; j++)
            {
                if (text[i] == gPowerNameAlphabet[j])
                {
                    CopyMemory(j * LETTER_SIZE + alphabetTiles,
                               SPRITE_VIDEO_MEMORY
                                   + (letterCount * TILES_PER_LETTER + LETTER_TILE) * TILE_SIZE,
                               LETTER_SIZE);
                    break;
                }
            }
            letterCount++;
        }
    }
    FreeMemory(alphabetTiles);
}

/* Scrolls background 0 each frame by the horizontal and vertical speeds of the task. */
void ScrollCoPowerBackground(struct Task *task)
{
    *(vu16 *)&gBg0ScrollX += (u16)task->work.coPowerBackground.speedX;
    *(volatile s16 *)&gBg0ScrollY += (u16)task->work.coPowerBackground.speedY;
}

/*
 * Prepares the CO Power display for the player in the task: portrait, name letters, moving band
 * background and its direction, blending and music.
 */
void SetUpCoPowerScreen(struct Task *task)
{
    u8 player;
    struct Task *background;

    player = task->work.coPowerSequence.player;
    gCoPowerPortraitCo = gPlayers[task->work.coPowerSequence.player].co;

    Decompress(gCoGraphics[gPlayers[player].co].portraitGraphics,
               SPRITE_VIDEO_MEMORY + PORTRAIT_TILE * TILE_SIZE);
    LoadPalette(GetCoPalette(gPlayers[task->work.coPowerSequence.player].co),
                SPRITE_PALETTE(PORTRAIT_PALETTE), PALETTE_SIZE);

    task->data = CreateTask(&gCoPowerPortraitScript, 1);

    LoadPowerNameLetterTiles((u8 *)gCoPowerNames[GetCoGraphicsId(gPlayers[player].co)]);
    LoadPalette(&gPowerNameLetterPalette, SPRITE_PALETTE(LETTER_PALETTE), PALETTE_SIZE);

    switch (gCoData[gGameState.coPowerRule ? gPlayers[player].co : DEFAULT_CO].bandDirection)
    {
    case BAND_HORIZONTAL_POSITIVE:
    case BAND_HORIZONTAL_NEGATIVE:
        QueueCopy(&gBandBackgroundTiles, BAND_TILES_ADDRESS, BAND_TILES_SIZE);
        DrawTilemapRect(&gBg0TilemapBuffer, &gBandBackgroundTilemap, 0, 0, (BAND_PALETTE << 12) | BAND_TILE);
        break;
    case BAND_VERTICAL_POSITIVE:
    case BAND_VERTICAL_NEGATIVE:
        QueueCopy(&gVerticalBandBackgroundTiles, BAND_TILES_ADDRESS, BAND_TILES_SIZE);
        DrawTilemapRect(&gBg0TilemapBuffer, &gVerticalBandBackgroundTilemap, 0, 0,
                        (BAND_PALETTE << 12) | BAND_TILE);
        break;
    }

    LoadPalette(GetCoGraphicsId(gGameState.coPowerRule ? gPlayers[player].co : DEFAULT_CO) * PALETTE_SIZE
                    + &gCoBandPalettes,
                BG_PALETTE_OFFSET(BAND_PALETTE), PALETTE_SIZE);

    RequestBg0TilemapUpdate();
    background = CreateTask(&gCoPowerBackgroundScript, 0);

    switch (gCoData[gGameState.coPowerRule ? gPlayers[player].co : DEFAULT_CO].bandDirection)
    {
    case BAND_HORIZONTAL_POSITIVE:
        background->work.coPowerBackground.speedX = BAND_SPEED;
        background->work.coPowerBackground.speedY = 0;
        break;
    case BAND_HORIZONTAL_NEGATIVE:
        background->work.coPowerBackground.speedX = -BAND_SPEED;
        background->work.coPowerBackground.speedY = 0;
        break;
    case BAND_VERTICAL_POSITIVE:
        background->work.coPowerBackground.speedX = 0;
        background->work.coPowerBackground.speedY = BAND_SPEED;
        break;
    case BAND_VERTICAL_NEGATIVE:
        background->work.coPowerBackground.speedX = 0;
        background->work.coPowerBackground.speedY = -BAND_SPEED;
        break;
    }

    SetDefaultLayers();

    gBlendCnt.effect = BLEND_EFFECT_TRANSLUCENT;
    gBlendCnt.firstTargetBg0 = 1;
    gBlendCnt.secondTargetBg1 = 1;
    gBlendCnt.secondTargetBg2 = 1;
    gBlendCnt.secondTargetBg3 = 1;
    gBlendCnt.secondTargetSprites = 1;

    gBlendWeightA = 0;
    gBlendWeightB = BLEND_WEIGHT_MAX;
    PlayMusic(MUSIC_CO_POWER);
}

/*
 * Gradually blends in the CO Power background, then starts the power name animation and signals the
 * portrait to slide in.
 */
void FadeInCoPowerScreen(struct Task *task)
{
    u16 timer;

    timer = task->work.coPowerSequence.timer;
    *(u16 *)&task->work.coPowerSequence.timer = timer + 1; /* cast needed to match */
    if ((s16)timer > 2)
    {
        gBlendWeightA += 1;
        gBlendWeightB--;
        task->work.coPowerSequence.timer = 0;
    }
    if (*(vu16 *)&gBlendWeightA == BLEND_WEIGHT_MAX / 2)
    {
        task->updateFunction = NULL;
        StartPowerNameAnimation((u8 *)gCoPowerNames[gPlayers[task->work.coPowerSequence.player].co]);
        ((struct CoPowerPortraitTask *)task->data)->stopRequested++;
    }
}

/* Sets the signal of the portrait task so that it goes to its next step. */
void SignalCoPowerPortrait(struct Task *task)
{
    struct CoPowerPortraitTask *portrait;

    portrait = task->data;
    portrait->stopRequested++;
}

/* Gradually blends out the CO Power background, then stops its scrolling and clears background 0. */
void FadeOutCoPowerScreen(struct Task *task)
{
    u16 timer;

    timer = task->work.coPowerSequence.timer;
    task->work.coPowerSequence.timer = timer + 1;
    if ((s16)timer > 8)
    {
        gBlendWeightA--;
        gBlendWeightB++;
        task->work.coPowerSequence.timer = 0;
    }
    if (gBlendWeightA == 0)
    {
        task->updateFunction = NULL;
        EndTaskByScript(&gCoPowerBackgroundScript);
        ClearBg0TilemapBuffer();
        RequestBg0TilemapUpdate();
    }
}

/*
 * Empties the power meter of the player in the task, then runs the power function of that player's
 * CO from the CO table.
 */
void ApplyCoPower(struct Task *task)
{
    struct CoPowerFunctionData *coData;
    u8 *firstFunction;
    s32 offset;

    SetCoPowerMeter(task->work.coPowerSequence.player, 0);

    /* Calls coData[co].applyPower(); the address in two steps is needed to match. */
    coData = (struct CoPowerFunctionData *)gCoData;
    offset = gPlayers[task->work.coPowerSequence.player].co * sizeof(struct CoPowerFunctionData);
    firstFunction = (u8 *)&coData->applyPower;
    (*(void (**)(void))(offset + firstFunction))();
}

/* Plays the theme music of the active player's CO again near the end of the CO Power sequence. */
void PlayActivePlayerCoMusic(void)
{
    PlayPlayerCoMusic(gActivePlayer);
}

/* Loads the window tiles and colours of the active player again at the end of the sequence. */
void ReloadActivePlayerWindowGraphics(void)
{
    LoadWindowGraphics(gActivePlayer);
}

/* Shows dialogue text as spoken by the active player's CO. */
void ShowActiveCoDialogue(s32 text)
{
    StartCoDialogue(text, gPlayers[gActivePlayer].co, 0);
}

/*
 * Shows the line the CO says when using a power: in campaign mode from a list chosen by map, CO and
 * use count, in the other game modes the CO's usual line on the first use only.
 */
void StartCoPowerDialogue(struct Task *task)
{
    struct CampaignCoPowerDialogue *dialogue;

    task->work.coPowerSequence.savedMapInputLock = gMapInputLockCount;
    if (gGameState.gameMode == GAME_MODE_FIELD_TRAINING)
        return;

    if (gGameState.gameMode == GAME_MODE_CAMPAIGN)
    {
        dialogue = gCampaignCoPowerDialogues[gGameState.mapNumber - FIRST_CAMPAIGN_DIALOGUE_MAP];
        if (dialogue == NULL)
            return;

        for (; dialogue->co != DIALOGUE_LIST_END; dialogue++)
        {
            if (dialogue->co == gPlayers[gActivePlayer].co
                && dialogue->useCount == GetCoPowerUseCount(gActivePlayer)
                && (dialogue->player == 0 || dialogue->player == gActivePlayer))
            {
                ShowActiveCoDialogue(dialogue->text);
                return;
            }
        }
    }
    else if (GetCoPowerUseCount(gActivePlayer) == 1)
    {
        ShowActiveCoDialogue(
            ((struct CoPowerQuote *)gCoData[gPlayers[gActivePlayer].co].dialogueTexts)->text);
    }
}

/*
 * Holds the CO Power sequence until the map input lock counter is back to the value saved before
 * the CO's line was started, which means that the dialogue is closed.
 */
void WaitForCoPowerDialogue(struct Task *task)
{
    if (task->work.coPowerSequence.savedMapInputLock == gMapInputLockCount)
        ClearTaskUpdateFunction(gCurrentTask);
}

/* Starts the whole CO Power sequence (dialogue, portrait, name, effect) for a player. */
void StartCoPowerSequence(u8 player)
{
    struct Task *task;

    task = CreateTask(&gCoPowerSequenceScript, 0);
    task->work.coPowerSequence.player = player;
}
