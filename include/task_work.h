#ifndef TASK_WORK_H
#define TASK_WORK_H

/*
 * What each kind of task keeps in its work area, from offset 0x1c of struct Task. The work area is the same
 * memory for every kind of task: union TaskWork gives it the layout of the task that is running.
 */

#include "constants.h"
#include "graphics.h"

struct SpriteGraphicsInfo;
struct Task;

/* ---- used by several files ---- */

/* Work area of a sprite task; also the default layout reset when a task is created */
struct SpriteTaskWork
{
    /* 0x00 */ s16 unk1C;
    /* 0x02 */ s16 unk1E; /* 0 when created */
    /* 0x04 */ s16 unk20; /* 0 when created */
    /* 0x06 */ s16 unk22; /* 0 when created */
    /* 0x08 */ s16 unk24; /* 0 when created */
    /* 0x0a */ u16 animationNumber; /* sprite animation number */
    /* 0x0c */ s32 unk28; /* -1 when created */
    /* 0x10 */ s32 unk2C; /* -1 when created */
    /* 0x14 */ u32 unk30; /* 0xFFFFFFFF when created */
    /* 0x18 */ u32 unk34; /* 0xFFFFFFFF when created */
    /* 0x1c */ s16 commandState; /* progress of the current script command, back to 0 when the command ends */
    /* 0x1e */ s16 unk3A;
    /* 0x20 */ f32 x; /* pixels */
    /* 0x24 */ f32 y; /* pixels */
    /* 0x28 */ f32 unk44;
    /* 0x2c */ f32 unk48;
    /* 0x30 */ f32 speedX; /* pixels per frame */
    /* 0x34 */ f32 speedY; /* pixels per frame */
    /* 0x38 */ f32 accelerationX; /* added to speedX each frame */
    /* 0x3c */ f32 accelerationY; /* added to speedY each frame */
    /* 0x40 */ u32 framesLeft; /* the move command ends when it runs out */
};

/* Work area of a text task, and content of a text state */
struct TextTaskWork
{
    /* 0x00 */ u8 unk1C[4];
    /* 0x04 */ u8 *text; /* current place in the text */
    /* 0x08 */ s32 unk24; /* 0 at the start */
    /* 0x0c */ u16 *tilemap; /* tilemap the text is written to */
    /* 0x10 */ u16 attributes; /* attribute bits given to the text tiles */
    /* 0x12 */ u16 unk2E; /* 0 at the start */
    /* 0x14 */ u8 startX; /* where the text begins */
    /* 0x15 */ u8 startY;
    /* 0x16 */ u8 cursorX; /* where the next character goes, equal to startX at the start */
    /* 0x17 */ u8 cursorY;
    /* 0x18 */ u16 tile; /* current tile number */
    /* 0x1a */ u16 firstTile; /* first tile number reserved for the text */
    /* 0x1c */ u8 playsSound; /* not 0 = a sound for each character */
    /* 0x1d */ u8 unk39; /* 0xFF at the start */
    /* 0x1e */ u8 printSpeed; /* 2 by default */
    /* 0x1f */ u8 filler3B[1];
    /* 0x20 */ void (*updateTilemap)(); /* asks for the tilemap to be copied, background 0 by default */
    /* 0x24 */ u8 pixelOffset; /* where the next character starts in the current tile, in pixels */
};

/* Work area of a menu task; the item table is in the data field of the task */
struct MenuTaskWork
{
    /* 0x00 */ u8 unk1C[8];
    /* 0x08 */ u8 itemStates[0xC]; /* one per item of the table, bit 0 = hidden */
    /* 0x14 */ u8 visibleItems[0xC]; /* item number shown on each row */
    /* 0x20 */ u8 unk3C; /* 0 when created */
    /* 0x21 */ u8 unk3D;
    /* 0x22 */ u8 itemCount; /* items in the table, hidden ones included */
    /* 0x23 */ u8 visibleItemCount; /* rows of the menu */
    /* 0x24 */ u8 cursorRow; /* row of the cursor */
    /* 0x25 */ u8 unk41; /* set to the starting row, like cursorRow */
    /* 0x26 */ u8 unk42[2];
    /* 0x28 */ struct Task *cursorTask;
    /* 0x2c */ s16 x; /* window position, in tiles */
    /* 0x2e */ s16 y;
    /* 0x30 */ u8 menuType; /* 0 = full screen menu, 1 = map menu; selects the end function */
};

/* Work area of an item of the rules screen */
struct RuleItemTaskWork
{
    /* 0x00 */ u8 unk1C[8];
    /* 0x08 */ s16 delay; /* 6 for the first item, 0 for the last */
    /* 0x0a */ u8 unk26[4];
    /* 0x0e */ s16 unk2A; /* one coordinate of the item, 8 less for each item */
    /* 0x10 */ s16 unk2C; /* other coordinate of the item, 0x20 more for each item */
    /* 0x12 */ u8 unk2E[0x10];
    /* 0x22 */ s16 labelTile; /* tile number + 0x6000 (palette 6) */
    /* 0x24 */ s16 iconTile; /* tile number + 0x6000 (palette 6) */
    /* 0x26 */ u8 unk42[4];
    /* 0x2a */ u8 unk46; /* 0 when created */
    /* 0x2b */ u8 unk47; /* read from a table, one value per item */
    /* 0x2c */ u8 currentChoice;
    /* 0x2d */ u8 unk49[2];
    /* 0x2f */ u8 choiceCount;
    /* 0x30 */ void (*drawValue)(); /* draws the current choice */
};

/* Work area of a row of the ranking screen */
struct RankingRowTaskWork
{
    /* 0x00 */ s16 isShiftingDown; /* 1 = the row moves down one place */
    /* 0x02 */ u8 unk1E[0xE];
    /* 0x10 */ s32 y; /* pixels, 8 fractional bits */
    /* 0x14 */ s32 x; /* pixels, 8 fractional bits; starts at the right edge of the screen */
    /* 0x18 */ s32 velocity; /* added to x each frame, new record only */
    /* 0x1c */ s32 acceleration; /* added to velocity each frame */
    /* 0x20 */ u8 unk3C[6];
    /* 0x26 */ s16 delay; /* frames before the row arrives */
    /* 0x28 */ s16 timer; /* 0 when created */
    /* 0x2a */ s16 place; /* place in the ranking, 0 = first */
    /* 0x2c */ s16 unk48; /* 0 when created */
};

/* Work area of the falling meteor; positions and speeds have 12 fractional bits */
struct MeteorTaskWork
{
    /* 0x00 */ u8 unk1C[8];
    /* 0x08 */ s32 startX;
    /* 0x0c */ s32 startY;
    /* 0x10 */ s32 targetX;
    /* 0x14 */ s32 targetY;
    /* 0x18 */ s32 x; /* current position */
    /* 0x1c */ s32 y;
    /* 0x20 */ s32 speedX; /* per frame */
    /* 0x24 */ s32 speedY;
    /* 0x28 */ u8 unk44[8];
    /* 0x30 */ s16 unk4C; /* 0x200 at the start */
    /* 0x32 */ s16 frameCount; /* length of the fall, 51 frames at the start */
    /* 0x34 */ u8 unk50[2];
    /* 0x36 */ u16 savedScrollX; /* map scroll when the fall began */
    /* 0x38 */ u16 savedScrollY;
};

/* ---- system ---- */

struct ScreenTaskWork
{
    u8 filler1C[4];
    s32 (*update)(void);
    s32 (*end)(void);
};

/* What a sprite motion task keeps in its work area, from the step index onward. */
struct SpriteMotionTaskWork
{
    u8 filler1C[0x1c];
    s16 stepIndex;      /* offset list index, 0 until the motion starts */
    u16 filler3A;
    float x;            /* position of the sprite, moved every frame */
    float y;
    float endX;         /* target of an arc move */
    float endY;
    float velocityX;
    float velocityY;
    float accelerationX;
    float accelerationY;
    s32 remainingFrames;
};

/* ---- graphics ---- */

/* Speed and progress of a fade task; the progress counts 1/256 brightness units. */
struct FadeTaskWork
{
    u8 filler1C[2];
    s16 speed;
    s16 progress;
};

/* Speed of a wipe task. */
struct WipeTaskWork
{
    u8 filler1C[2];
    u16 speed;
};

/* What the range opening animation keeps in its task. */
struct RangeExpandTaskWork
{
    u16 filler1C;   /* not used by this animation */
    s16 cellCount;  /* number of cells in the list */
    s16 frame;      /* frames elapsed since the animation started */
};

/* Number of frames since the wipe began. */
struct ScreenWipeTaskWork
{
    u8 filler1C[2];
    u16 counter;
};

/* ---- map ---- */

/* What the range overlay task keeps: its colour choice and the animation frame being shown. */
struct RangeOverlayTaskWork
{
    u8 filler[2];
    s16 color;   /* 0 = green-blue, otherwise red */
    s16 frame;
};

/* What a map scroll task keeps: the start and target scroll positions, the distances to cover,
 * the current index in the speed table and the distance scrolled so far. */
struct MapScrollTaskWork
{
    u8 filler1C[2];
    s16 startX;
    s16 startY;
    u16 targetX;
    u16 targetY;
    s16 distanceX;
    s16 distanceY;
    u16 speedIndex;
    u16 progress;
};

/* What the map overview task keeps after the common task fields. */
struct MapOverviewTaskWork
{
    u8 filler1C[2];
    u16 fadeTimer;                    /* darkening steps up, then brightening steps down */
    struct PixelPosition savedScroll; /* map scroll position when the overview was opened */
};

/* What the weather change script keeps in its task. */
struct WeatherChangeTaskWork
{
    u8 filler1C[4];
    s16 weather;
};

/* Task that blinks the units on the preview of the current map. */
struct MapPreviewUnitBlinkTaskWork
{
    u16 filler1C;
    u16 frameCounter;
};

/* Task that draws the preview of a selected map. */
struct SelectedMapPreviewTaskWork
{
    u16 filler1C;
    u16 mapNumber;
};

/* ---- unit ---- */

/* Work area of the supply task: a value set to 1 when the computer player carries out the action. */
struct SupplyTaskWork
{
    u8 filler1C[4];
    s16 unk04;
};

/* Work of the task that grows a capture sprite to its full size. */
struct CaptureGrowTaskWork
{
    u8 filler00[8];
    s16 growFrame;  /* index into gCaptureSpriteGrowScales */
};

/* What an explosion task keeps after the task header: the map position of the explosion. */
struct UnitExplosionTaskWork
{
    u8 filler1C[2];
    s16 x;
    s16 y;
};

/* What the unload direction selection task keeps in its work area. */
struct UnloadTaskWork
{
    u8 filler1C[2];
    s16 allowedDirections; /* bit of each direction where the carried unit can leave */
    s16 direction;         /* selected direction, 0 to 3 */
    s16 cargoSlot;         /* slot of the carried unit in the transport, 0 or 1 */
    s16 isBlocked;         /* 1 = the unload path is blocked by a hidden enemy */
};

/* What the supply or repair effect of one unit keeps in its task */
struct SupplyEffectTaskWork
{
    u8 filler1C[4];
    u16 x;
    u16 y;
    s32 cost;           /* what is left to count down */
    s32 finalFunds;     /* funds of the player once everything is paid */
    s32 costPerFrame;
    u8 isPaid;          /* 1 = the active player pays */
};

/* What the Supply action keeps in its task */
struct SupplyAdjacentTaskWork
{
    u8 filler1C[2];
    s16 cellIndex;      /* next adjacent cell to supply */
    s16 isAutomatic;    /* probably; 0 = the cursor follows the unit and the action is sent by link */
};

/* What the repair of the units on properties keeps in its task */
struct PropertyRepairTaskWork
{
    u8 filler1C[0x1C];
    u16 unitIndex;      /* next unit of the army to look at */
};

/* Task work for the daily supply task: index of the next unit to check. */
struct DailySupplyTaskWork
{
    u8 filler1C[0x1C];
    u16 unitIndex;
};

/* Task work for the daily fuel task: index of the next unit to check. */
struct DailyFuelTaskWork
{
    u8 filler1C[0x1C];
    s16 unitIndex;
};

/* Task of the short movement sound of a moving unit entry. */
struct UnitMoveSoundTaskWork
{
    u8 filler1C[2];
    s16 movingUnitIndex;
};

/* Task of an effect sprite left by a moving unit. */
struct MoveTrailTaskWork
{
    u8 filler1C[2];
    s16 x; /* map position, pixels */
    s16 y;
};

/* Task that fades out a movement sound and lowers its pitch. */
struct MoveSoundWindDownTaskWork
{
    u8 filler1C[2];
    s16 pitch;
};

/* ---- co ---- */

/* Active player's units visited by the CO Power unit effect task. */
struct CoPowerUnitEffectsTaskWork
{
    u8 filler1C[2];
    s16 delay;
    s16 unused20;
    s16 unitIndex;
};

/* Enemy players and their units visited by the tsunami damage task. */
struct TsunamiDamageTaskWork
{
    u8 filler1C[2];
    s16 unitIndex;
    s16 player;
    s16 delay;
};

/* Cell of the unit hit by the tsunami, for the hit effect task. */
struct TsunamiHitTaskWork
{
    u8 filler1C[2];
    s16 x;
    s16 y;
};

/* Blend steps of the tsunami picture on background 0. */
struct FadeBlendTaskWork
{
    u8 filler1C[2];
    u16 delay;
};

/* Work area of the task that writes the CO Power name letter by letter. */
struct PowerNameTaskWork
{
    u8 filler1C[2];
    u16 timer;
    s16 index;          /* position of the next character in the text */
    u16 x;              /* x position of the next letter */
    s16 letterIndex;    /* index of the next letter in the loaded tiles */
    u8 text[0x3A];      /* text to show, null terminated */
};

/* Work area of the task that runs the whole CO Power sequence. */
struct CoPowerSequenceTaskWork
{
    u16 savedMapInputLock;
    u16 timer;
    s16 player;
};

/* Work area of the task that scrolls the CO Power background. */
struct CoPowerBackgroundTaskWork
{
    u8 filler1C[2];
    s16 speedX;
    s16 speedY;
};

/* What the CO Power map effect task keeps in its work area. */
struct CoPowerMapEffectTaskWork
{
    u8 filler1C[2];
    u8 x;
    u8 y;
    u16 tileNumber;
    u16 palette;
    u16 timer;
    s16 unk26;
    s16 transformSlot;
};

/* Work area of a task that animates one army icon on the CO screen. */
struct CoScreenArmyIconTaskWork
{
    u16 playerIndex;
    u16 baseScale;
    u16 angleCounter;
};

/* Work data of the opening animation of the CO cursor. */
struct CoCursorOpeningTaskWork
{
    u8 filler00[2];
    s16 frame;
};

/* What the map impact task keeps in its work area. */
struct MapImpactTaskWork
{
    u8 filler1C[0x10];
    s32 startX;          /* sprite position before the shake, with 12 fractional bits */
    s32 startY;
    s32 x;               /* current sprite position, with 12 fractional bits */
    s32 y;
    u8 filler3C[0x12];
    s16 shakeIndex;      /* current pair of entries in the shake table */
    u16 flashCountdown;  /* frames until the flash task is started */
    u16 baseScrollX;     /* map scroll around which the map is shaken */
    u16 baseScrollY;
};

/* ---- turn ---- */

/* What the day banner task keeps in its work area. */
struct DayBannerTaskWork
{
    u8 filler1C[2];
    s16 timer; /* frames since the banner started, or fade progress */
    u16 x;     /* x position of the next letter */
};

/* What the defeat task keeps after the common task fields. */
struct PlayerDefeatTaskWork
{
    u8 filler00[2];
    s16 player;        /* player number */
    u16 defeatReason;  /* why the player lost */
    s16 unitIndex;     /* index of the next unit to look at */
};

/* Work area of the battle end task: only the current outcome screen flag is used here. */
struct BattleEndTaskWork
{
    u8 filler1C[2];
    u16 unk1E;
};

/* Work area of the sprites of the results screen. */
struct ResultsSpriteTaskWork
{
    u16 index;          /* piece number or tile offset divided by 16 */
    s16 timer;          /* frame counter of the task */
    u8 filler04[8];     /* 0x04 to 0x0b, unknown or task-specific */
    s32 x;              /* fixed-point x position */
    s32 y;              /* fixed-point y position */
    s32 offset;         /* horizontal offset added when sliding out */
};

/* Work area of the tasks that open the results panels and count the score up. */
struct PanelIntroTaskWork
{
    u16 filler1C;
    s16 timer;          /* frame counter of the task */
};

/* Work area of the task that grows the three score bars. */
struct ScoreBarsTaskWork
{
    u16 filler1C;
    u16 timer;          /* height of the bars */
    s16 allDone;        /* set when all three bars are full */
};

/* Work area of the total score counter task: the score being counted up. */
struct TotalScoreCounterTaskWork
{
    u16 index;
    s16 timer;
    s16 score;          /* score currently displayed */
};

/* Work area of the rank display task: its frame counter and the wait before the rank appears. */
struct RankDisplayTaskWork
{
    u16 filler00;
    s16 timer;
    u16 wait;
};

/* Work area of the task that slides the winning CO's large picture in. */
struct VictoryCoPortraitTaskWork
{
    u16 filler1C;
    u16 xOffset;        /* slide-in position, from 0x50 down to 0, in pixels */
};

/* Work area of the property tally task. */
struct PropertyTallyTaskWork
{
    u8 filler1C[0x02];
    s16 state;          /* 0x1e: step of the tally */
    s16 index;          /* 0x20: player or frame being handled */
    s16 soundDone;      /* 0x22: set once the slide-in sound was played */
};

/* Work area of one of the four bouncing result letters. */
struct BouncingLetterTaskWork
{
    u8 filler0[2];
    s16 x;              /* task 0x1e: horizontal position */
    u8 filler2[2];
    s16 index;          /* task 0x22: which of the four letters */
    s16 state;          /* task 0x24: stage of the bounce */
    u8 speed;           /* task 0x26 */
    u8 gravity;         /* task 0x27 */
    u8 bounceCount;     /* task 0x28 */
    u8 timer;           /* task 0x29 */
};

/* Work area of the task that starts the four bouncing result letters. */
struct BouncingBannerTaskWork
{
    u8 filler0[2];
    u16 timer;          /* task 0x1e: frame count of the task */
};

/* ---- battle ---- */

/* What target selection keeps in its task: the selected entry and the number of entries. */
struct TargetSelectionTaskWork
{
    u8 filler1C[2];
    s16 targetIndex;
    u16 targetCount;
};

/* What the map battle task keeps after the common task fields. */
struct MapBattleTaskWork
{
    u8 filler00[2];
    /* Displayed HP of the attacker; before the map battle it holds whether to send the link action. */
    s16 attackerHp;
    s16 defenderHp;
    s16 attackerFinalHp;
    s16 defenderFinalHp;
    u8 filler0A[2];
    s32 unitNumbers[2];       /* unit numbers of the attacker and the defender */
    s32 movingUnitTasks[2];   /* tasks of their moving sprites */
    s16 countdown;
};

/* What the task of a terrain sprite keeps after the common fields. */
struct BattleTerrainSpriteTaskWork
{
    u8 filler1C[0x14];
    u32 side;
    u32 figure;
    u8 filler38[0x28];
};

/* Work of a sprite task that follows one figure of a large unit. */
struct LargeUnitSpriteTaskWork
{
    u8 filler[0x0c];
    u32 lastTile;     /* last tile number loaded */
    u32 unk10;        /* cleared at setup, not used here */
    u32 side;         /* side of the combat screen */
    u32 figure;       /* figure number followed by the sprite */
};

/* What a battle figure sprite task keeps after the common task fields. */
struct BattleFigureAnimTaskWork
{
    u8 filler0[0x0A];
    u16 animationIndex; /* index in gSpriteAnimations */
    u32 frameCounter;   /* hover cycle counter or last main tile frame */
    s32 secondaryFrame; /* last second tile frame, or reset */
    u32 side;
    u32 figure;
    u8 filler1[0x28];
};

/* What a combat figure task keeps after the common fields of a task. */
struct BattleFigureSpriteTaskWork
{
    u8 filler1C[0x0C];
    u32 tileOffset;             /* last tile offset loaded for the figure */
    s32 secondPartTileOffset;   /* same for the second part of a two-part figure */
    u32 side;                   /* 0 = left side, 1 = right side */
    u32 figureIndex;            /* index of the figure in its side */
};

/* Work area of the sprite tasks of the battle animation. */
struct BattleSpriteTaskWork
{
    u8 filler00[0x0c];
    u32 impactIndex;
    s32 counter;
    u32 side;
    u32 figure;
};

/* Work of a battle effect sprite task: a counter, then the side and figure it belongs to. */
struct BattleEffectTaskWork
{
    u8 filler00[0x0c];
    u32 counter;        /* frame counter, or x offset added to an impact */
    u8 filler10[4];
    u32 side;           /* 0 = left, 1 = right */
    u32 figure;         /* figure of the side, or index of the impact */
};

/* Work area of the enlarged hit sprite task. */
struct EnlargedBattleHitSpriteTaskWork
{
    u8 filler1C[12];
    u32 elapsedFrames;
    u8 filler2C[4];
    u32 side;
    u32 figure;
};

/* What the sprite task of a battle figure keeps for the large-unit firing handler. */
struct BattleFigureTaskWork
{
    u8 filler00[0x10];
    s32 isFiring;
};

/* ---- menu ---- */

/* What the cursor of a menu keeps in its task. */
struct MenuCursorTaskWork
{
    u8 filler1C[2];
    s16 smoothedY;
    u8 filler20[2];
    s16 row;
    s16 x;         /* first row, in pixels */
    s16 y;
};

/* What the production menu task keeps in its work area after the common task fields. */
struct ProductionMenuTaskWork
{
    u8 filler1C[2];
    s16 top;        /* first list entry shown */
    s16 cursor;     /* selected list entry */
    s16 lastIndex;  /* index of the last entry of the list */
};

/* What a special key sprite task keeps after the common task fields. */
struct NameEntrySpecialKeyTaskWork
{
    u16 keyKind;       /* which special key the sprite represents */
    u16 baseScale;     /* scale before the pulse, 0x100 or 0x110 */
    u16 angle;         /* advances while the key cursor is on the key */
    u16 filler0A;
    u16 originalX;     /* x position before the background scroll is subtracted */
};

struct MenuLabelTaskWork
{
    u8 filler0C[0x0C];
    s32 x;
    s32 y;
};

/* Data kept by the task that animates the opening and closing of the shop list. */
struct ShopListAnimationTaskWork
{
    u8 filler1C[2];
    s16 step;                  /* current step of the animation */
};

/* What a scene fade task keeps: the number of frames elapsed. */
struct SceneFadeTaskWork
{
    u8 filler1C[2];
    s16 frameCounter;
};

/* Work area of the sprite-drawing task used by each rank icon of the grid. */
struct StatsRankIconTaskWork
{
    /* 0x00 */ s16 pictureNumber;
    /* 0x02 */ u8 filler02[6];
    /* 0x08 */ s32 x;
    /* 0x0c */ s32 y;
    /* 0x10 */ u8 filler10[0x16];
    /* 0x26 */ u16 unknown;
    /* 0x28 */ u8 filler28[4];
    /* 0x2c */ u8 paletteNumber;
};

/* Work area of the sprite-drawing task used by the heading above the rank icons. */
struct StatsRankIconHeaderTaskWork
{
    /* 0x00 */ s32 unused00;
    /* 0x04 */ s32 unused04;
    /* 0x08 */ s32 x;
    /* 0x0c */ s32 y;
    /* 0x10 */ u8 filler10[0x10];
    /* 0x20 */ struct SpriteGraphicsInfo *sprite;
    /* 0x24 */ u16 unknown;
};

/* ---- campaign ---- */

/* What the CO panel slide task keeps in its work area: the CO whose panel is sliding in. */
struct CoPanelSlideTaskWork
{
    u8 filler1C[2];
    s16 coIndex;
};

/* What the CO panel sequence task keeps in its work area: delays and whether all panels started. */
struct CoPanelSequenceTaskWork
{
    u8 filler1C[2];
    u16 delay;
    u16 lastDelay;
    u16 started;
};

/* Work area of the mission intro task: banner and portrait positions, flip state and timer. */
struct MissionIntroTaskWork
{
    u8 filler1C[2];
    /* 0x1e */ u16 portraitX;       /* horizontal offset of the CO portrait, slides down to 0 */
    /* 0x20 */ s16 bannerScrollY;   /* vertical scroll of the banner, slides down to 0 */
    /* 0x22 */ u16 timer;           /* frames left before the intro can be skipped */
    /* 0x24 */ s16 flipSpeed;       /* speed of the title flip, starts at 2000 and slows to 1 */
    /* 0x26 */ u16 halfTurns;       /* half turns of the title flip done so far */
    /* 0x28 */ u16 missionNumber;   /* mission number shown on the banner */
};

/* ---- editor ---- */

/* Work area of the task that sets up the map editor: whether the current design is kept. */
struct MapEditorSetupTaskWork
{
    u8 filler1C[2];
    s16 keepMap;   /* 0 = fresh start, not 0 = keep the current design */
};

/* ---- versus ---- */

/* State kept by the rule settings screen task: the selected row and the last one. */
struct RuleSettingsTaskWork
{
    u8 filler1C[2];
    s16 selectedRow;
    s16 lastRow;
};

/* Task work of the flashing sprite that covers the old rank title. */
struct PlayerRankTitleFlashTaskWork
{
    u8 filler1C[2];
    s16 frame;
    s16 paletteIndex;
};

/* Task work of the rank panel spin: the scale used to flip the panel. */
struct PlayerRankPanelSpinTaskWork
{
    u8 filler1C[2];
    s16 scale;          /* target scale, grows by 2 each frame up to 0x100 */
    s16 negativeScale;  /* -scale */
};

/* Task work of a sprite that follows the panel offsets: its starting position. */
struct PlayerRankSpritePositionTaskWork
{
    u8 filler1C[2];
    u16 startX;
    u16 startY;
};

/* State kept by the task that slides the result bands in. */
struct ResultBandsTaskWork
{
    u8 filler[2];
    s16 step;   /* frames of the delay, then the BAND_STEP_ values */
};

/* Work area of a ranking row, old or new; its panel, CO picture and place label follow it. */
struct RecordRowTaskWork
{
    u16 isShiftingDown;         /* 1 for a moment, tells the parts that the row starts to move down */
    u8 filler1E[6];
    s32 screenX;                /* pixels */
    s32 screenY;                /* pixels */
    s32 y;                      /* pixels, 8 fractional bits */
    s32 x;                      /* pixels, 8 fractional bits; only for the new record */
    s32 velocity;               /* added to x each frame */
    s32 acceleration;
    u8 filler3C[6];
    s16 arrivalDelay;           /* frames before the row arrives; its parts are drawn once it is 0 */
    s16 timer;                  /* progress of the current slide or shift */
    s16 place;                  /* 0 = first */
    u8 soundPlayedOrExitPlace;  /* arrival: 1 after the bounce sound; exit: place found from the height */
};

/* Work area of the task that runs the whole screen. */
struct NewRecordScreenTaskWork
{
    u8 filler1C[0x26];
    s16 delay;                  /* frames before the next action */
};

/* Work of the task that draws the sign sliding between the two sides of the setup screen. */
struct SetupSlidingSignTaskWork
{
    u8 filler1C[8];
    s32 x;
    s32 y;
    s32 lastSide;
    u8 filler30[4];
    s32 velocityX;
    s32 accelerationX;
    u16 *sprite;   /* picture shown, kept when the sign leaves */
    u8 filler40[4];
    s16 timer;
};

/* Work area of a player panel task: only the position of the panel is used here. */
struct PlayerPanelTaskWork
{
    u8 filler[0x0C];
    s16 x;
    s16 y;
};

/* Work area of a player sign task: its position on screen. */
struct PlayerSignTaskWork
{
    u8 filler[0x0C];
    s16 x;
    s16 y;
};

/* What the confirmation mark of a player keeps in its task. */
struct ReadyMarkTaskWork
{
    u16 spriteIndex;
    u8 filler02[8];
    s16 timer;
    u16 x;
    u16 y;
};

/* Position of a player panel, kept in its task work area. */
struct PanelPositionTaskWork
{
    u8 filler1C[0x0C];
    s16 x;
    s16 y;
};

/* Countdown of the transition between two player setup steps. */
struct SetupStepTransitionTaskWork
{
    u8 filler1C[0x0A];
    u16 countdown;
};

/* State of one rule item shown on the rules screen, kept in its task work area. */
struct RuleItemCursorTaskWork
{
    u8 filler1C[0x0C];
    s16 x;
    s16 y;
    u8 filler2C[0x1A];
    u8 isSelected;
    u8 wrapsAround;
    u8 choice;
    u8 previousChoice;
    u8 filler4A;
    u8 choiceCount;
};

/* What the rank text intro task keeps after the common task fields. */
struct RankTextTaskWork
{
    u8 filler1C[2];
    s16 frame;   /* counts the frames since the intro started */
    u16 wait;    /* frames waited before the intro starts */
};

/* What the task script that follows the rank text keeps after the common task fields. */
struct RankTextTimerTaskWork
{
    u8 filler1C[0x26];
    u16 timer;   /* frames left for the following script */
};

/* ---- link ---- */

/* Task that draws the list of link players. */
struct LinkPlayerListTaskWork
{
    u16 portraitSlide; /* pixels, grows until the CO picture is in place */
};

/* Task that shows the title of a link screen. */
struct LinkScreenTitleTaskWork
{
    u8 filler00[2];
    s16 firstTile;
    s16 spritePalette;
    s16 titleNumber;
};

/* Task that sends or receives a block of data over the link. */
struct LinkDataTransferTaskWork
{
    u8 filler00[0x13];
    u8 progress; /* percentage of the data already transferred */
};

/* Task of the unit that walks along with the progress of a map transfer. */
struct MapTransferUnitTaskWork
{
    u8 filler00[2];
    s16 x;
    s16 y;
    s16 targetX;
};

/* Counters of the link screen fades, in the task work area. */
struct LinkFadeTaskWork
{
    u16 spritePaletteCounter; /* frames left in the sprite palette fade */
    u16 screenCounter;        /* frames left in the screen fade */
};

/* Work of the task that sends or receives a design map. */
struct MapTransferTaskWork
{
    u8 mapSlot; /* design map slot being exchanged */
};

/* Work of the single pak link task. */
struct SinglePakLinkTaskWork
{
    u8 filler1C[2];
    s16 state;
};

/* Work area of a link data send or receive task. */
struct LinkDataTaskWork
{
    u8 filler1C[4];
    s32 (*progressCallback)(void *);   /* optional, called after each packet */
    u8 *data;                          /* source of the sent data, destination of the received data */
    u8 dataType;                       /* kind of data sent, first byte of the header */
    u8 filler29;
    u16 packetCount;                   /* number of packets to send or receive */
    u16 currentPacket;                 /* number of packets processed so far */
    u8 lastPacketSize;                 /* bytes used in the last, partial packet */
    s8 progressPercent;                /* percentage of the transfer done */
    u8 filler30[0x30];
};

/* ---- save ---- */

/* What the battle loading task keeps after the common task fields. */
struct LoadBattleTaskWork
{
    u8 filler1C[2];
    u16 saveSlot;
};

/* Work area of the task that runs the save screen shown after a battle. */
struct SaveScreenTaskWork
{
    u16 filler1C;
    u16 saveSlot;   /* battle save slot number, 0 if none */
};

/* ---- title ---- */

/* One CO introduction scene keeps its duration and its two background scroll speeds. */
struct CoIntroSceneTaskWork
{
    u8 filler1C[0x18];
    s32 bg2ScrollSpeed;
    s32 bg0ScrollSpeed;
    u8 filler20[6];
    u16 timer;
};

/* The fade from white counts down in frames and derives the blend brightness from it. */
struct FadeFromWhiteTaskWork
{
    u8 filler1C[0x26];
    u16 timer;
};

/* The band window opening follows a table of half-heights, one entry per frame. */
struct BandWindowOpeningTaskWork
{
    u8 filler1C[0x28];
    s16 halfHeightIndex;
};

/* One letter of a CO name, swung into place, then held and accelerated off the screen. */
struct CoNameLetterTaskWork
{
    u16 index;
    u8 filler02[6];
    s32 x;
    s32 y;
    s32 amplitude;
    u8 filler14[4];
    s32 velocity;
    s32 acceleration;
    const void *sprite;
    u16 attr;
    s16 waitTimer;
    s16 unk44;
    s16 angle;
};

/* A moving coloured shadow of one CO name letter. */
struct CoNameLetterShadowTaskWork
{
    u8 filler1C[4];
    struct Task *letter;
    u8 filler08[0x18];
    const void *sprite;
    u16 attr;
    u8 filler26[2];
    s16 countdown;
};

/* The tall animated sprite strip of a CO introduction scene. */
struct CoIntroStripTaskWork
{
    u16 index;
    u8 filler1E[6];
    s32 x;
    s32 y;
    u8 filler2C[8];
    s32 velocity;
    s32 acceleration;
    u8 filler3C[6];
    s16 delay;
    s16 step;
};

/* The fade to black stores its blend strength at 0x44 of its task work. */
struct FadeToBlackTaskWork
{
    u8 filler1C[0x28];
    u16 strength;
};

/* Work area of the fade tasks of the opening picture. */
struct OpeningFadeTaskWork
{
    u8 filler1C[0x28];
    u16 frame; /* 0x44 */
};

/* Work area of the task that zooms into the opening picture. */
struct OpeningZoomTaskWork
{
    u8 filler1C[0x14];
    s32 scale;     /* 0x30: current scale, 0x200 is normal size */
    s32 scaleStep; /* 0x34: added to the scale every frame */
    u8 filler38[0xa];
    u16 timer;     /* 0x42: frames before the fade-out starts */
};

/* Work area of the task that starts the opening music after a delay. */
struct OpeningMusicTaskWork
{
    u8 filler1C[0x26];
    u16 timer; /* 0x42 */
};

/* Work area of a letter that shrinks away during the opening text. */
struct ShrinkingLetterTaskWork
{
    u8 filler1C[8];
    s32 x;         /* 0x24: horizontal offset from the centre, fixed point */
    s32 y;         /* 0x28: vertical offset from the centre, fixed point */
    s32 scale;     /* 0x2c: current scale, 0x200 is double size */
    u8 filler30[0xc];
    void *sprite;  /* 0x3c: sprite data */
    u16 tile;      /* 0x40: tile and palette value */
    u8 filler42[2];
    u16 timer;     /* 0x44: frames left */
};

/* Work area of a letter of the final opening text. */
struct FlyingLetterTaskWork
{
    u8 filler1C[8];
    s32 x;         /* 0x24 */
    s32 y;         /* 0x28 */
    u8 filler2C[4];
    s32 velocityX; /* 0x30 */
    s32 velocityY; /* 0x34 */
    u8 filler38[4];
    void *sprite;  /* 0x3c */
    u16 tile;      /* 0x40 */
    u8 filler42[2];
    s16 timer;     /* 0x44 */
    s16 angle;     /* 0x46: flight angle */
};

/* Work area of the opening sprite that accelerates across the text scene. */
struct AcceleratingSpriteTaskWork
{
    u8 filler1C[0xc];
    s32 y;            /* 0x28 */
    u8 filler2C[4];
    s32 x;            /* 0x30 */
    s32 velocity;     /* 0x34 */
    s32 acceleration; /* 0x38 */
    u8 filler3C[4];
    u16 tile;         /* 0x40 */
    u8 filler42[2];
    s16 timer;        /* 0x44 */
};

/* Work area of the group of three translucent sprites of the text scene. */
struct TranslucentSpritesTaskWork
{
    u8 filler1C[0x14];
    s32 tileAndPalette[3]; /* 0x30 */
    u8 filler3C[8];
    s16 timer;             /* 0x44 */
    u8 filler46[3];
    u8 y[3];               /* 0x49 */
};

/* Work area of the task that runs the opening text scene. */
struct OpeningTextSceneTaskWork
{
    u8 filler1C[0x26];
    u16 duration; /* 0x42: total length of the scene in frames */
    s16 frame;    /* 0x44: current frame */
};

/* Work area of the task that reveals a band with a white flash. */
struct BandFlashTaskWork
{
    u16 fromLeft;      /* 1 = window opens from the left edge */
    u8 filler02[6];
    s32 x;             /* current x of the moving edge */
    s32 y;             /* center line of the band */
    s32 halfHeight;    /* current half height of the band */
    u8 filler14[4];
    s32 stepX;         /* x added each frame */
    u8 filler1C[0x0C];
    s16 timer;         /* frames left in the current phase */
};

/* Work area of a scene that plays the bands one after another. */
struct BandsSceneTaskWork
{
    u8 filler1C[0x26];
    s16 duration;   /* frames left in the scene */
    s16 timer;      /* frame counter used to start the effects */
};

/* Work area of the animation that turns the bands into three lines. */
struct BandLinesTaskWork
{
    u8 filler1C[0x14];
    s32 topY;
    s32 middleY;
    s32 bottomY;
    u8 filler20[0x08];
    s16 timer;
};

/* Work area of a flipping column task and of the scene task that owns the countdown. */
struct FlippingColumnTaskWork
{
    u8 filler00[8];
    s32 x;                 /* position of the column */
    s32 y;
    s32 angle;             /* turning angle in degrees, 0 to 90 */
    s32 centerX;           /* fixed point used by the stretching column */
    u8 filler18[4];
    s32 isActive;
    s32 sprite;            /* sprite data of the turning face */
    u16 tileBase;
    u16 countdown;         /* frames left before the scene ends */
    s16 delay;             /* frames of delay before this column starts turning */
    u8 filler2A[2];
    u8 transformIndex;     /* affine transform number of the column */
};

/* What one turning column keeps in its task. */
struct OpeningColumnTaskWork
{
    u8 filler00[8];
    s32 x;          /* horizontal position on the screen */
    s32 y;          /* vertical offset */
    s32 angle;      /* turning angle, 0 to MAX_COLUMN_ANGLE */
    u8 filler14[8];
    s32 scale;      /* size of the column, copied into the sprite transform */
    s32 shape;      /* sprite data of the turning face */
    s16 start;      /* position given at creation */
    u8 filler26[2];
    s16 delay;      /* angle offset of this column */
    u8 filler2A[2];
    s8 index;       /* which of the columns this is */
};

/* What the scene that holds the turning columns keeps in its task. */
struct OpeningColumnsSceneTaskWork
{
    u8 filler1C[4];
    struct Task *columns[15];
    s16 angle;      /* shared turning angle, changed with Left and Right */
};

/* What the black fade task keeps in its task. */
struct OpeningBlackFadeTaskWork
{
    u8 filler00[0x14];
    s32 brightness; /* current darkness, 0 to 16 */
    s32 step;       /* darkness added each frame */
    s32 target;     /* darkness at which the fade ends */
};

/* What an opening scene task keeps in its task. */
struct OpeningSceneTaskWork
{
    u8 filler00[0x26];
    u16 duration;   /* frames left in the scene */
    u16 counter;    /* frame or step counter of the scene */
};

/* What the CO band task keeps in its task. */
struct OpeningCoBandTaskWork
{
    u16 coId;       /* which CO is shown */
    u8 filler02[0x12];
    s32 mode;       /* 0 = backgrounds 0 and 1, otherwise 2 and 3 */
    u8 filler18[0x0E];
    u16 duration;   /* frames left in the reveal or darkening step */
    u16 counter;    /* step counter of the reveal */
};

/* What the zooming picture and backdrop tasks keep in their task. */
struct OpeningZoomViewTaskWork
{
    u8 filler00[8];
    union { s32 value; u16 low; } x; /* position written whole, read as halfword */
    union { s32 value; u16 low; } y;
    u8 filler10[0x16];
    u16 duration;   /* frames left on screen */
    s16 counter;    /* zoom step */
};

/* What the white fade task keeps in its task. */
struct OpeningWhiteFadeTaskWork
{
    u8 filler00[0x28];
    s16 counter;    /* fade steps left */
};

/* What the opening skip task keeps in its task. */
struct OpeningSkipTaskWork
{
    u8 filler1C[0x10];
    s32 field2C;
    u8 filler30[0x18];
    u8 clearBg1Counter; /* raised while the CO scene is running */
};

/* What a credits battle scene task keeps:timers for its fades and its scene length. */
struct CreditsBattleTaskWork
{
    u8 filler00[0x26];
    s16 fadeInTimer;
    s16 battleTimer;
};

/* What a credits screen task keeps: index of the next battle and a 16-bit timer. */
struct CreditsScreenTaskWork
{
    u16 battleIndex;
    u8 filler02[0x26];
    s16 timer;
};

/* What a campaign result screen task keeps: fade frame counter and timer. */
struct CampaignRankScreenTaskWork
{
    u8 filler00[0x26];
    u16 fadeCounter;
    s16 timer;
};

/* What a final result title sprite task keeps: position, sprite and zoom/bounce state. */
struct TitleLetterTaskWork
{
    u8 filler00[8];
    s32 x;
    s32 y;
    s32 screenY;
    u8 filler14[0x0C];
    s32 sprite;
    u16 tileAttr;     /* first tile and palette of the sprite */
    s16 delay;
    s16 bounceIndex;
    s16 extraScale;   /* added to 1.0, halved each frame of the zoom until it is 0 */
    u8 matrixIndex;   /* sprite transform matrix used by the zoom */
};

/* Work area of the sliding overall campaign rank panel task. */
struct RankPanelTaskWork
{
    u8 filler00[8];
    s32 x;
    s32 y;
    u8 filler10[0x10];
    s32 sprite;
    u16 tileAttr;     /* first tile and palette of the sprite */
    u8 filler26[2];
    s16 positionIndex;
};

/* Work area of a score digit task. */
struct ScoreDigitTaskWork
{
    s16 digit;
    u8 filler02[6];
    s32 x;
    s32 y;
    s32 screenY;
    u8 filler14[0x12];
    s16 delay;
    s16 bounceIndex;
    s16 filler2A;
    u8 matrixIndex;   /* sprite transform matrix used by the zoom */
};

/* Work area of the staff credits task: page number, fade level and page timer. */
struct StaffCreditsTaskWork
{
    u16 pageIndex;
    u8 filler02[0x24];
    s16 fadeLevel;
    s16 timer;
};

/* Work area shared by the title screen tasks: main screen, logo parts and prompt. */
struct TitleTaskWork
{
    u16 flag;             /* palette cycling enabled, or first logo impact played */
    u8 filler02[10];
    s32 y;                /* y position of a logo part */
    u8 filler0C[4];
    s32 xFixed;           /* x position in 8.8 fixed point */
    s32 xVelocity;
    s32 xAcceleration;
    u8 filler20[6];
    u16 timer;            /* idle, palette cycle or music timer */
    u16 counter;          /* fade, slide or blend counter */
};

/* ---- sound ---- */

/* What the music fade-out task keeps in its work area. */
struct MusicFadeOutTaskWork
{
    u8 filler1C[2];
    u16 frameCount;
};

/* ---- misc ---- */

/* Work area of the debug map setup task: current selection and sub-screen state. */
struct MapSetupTaskWork
{
    u16 unk00;
    s16 selection;
    s16 victoryReason;
    u8 filler06[0x16];
    u16 selectedPlayer;
};

/* Work area of the debug FLAG CONTROL task. */
struct DebugFlagControlTaskWork
{
    u8 filler1C[2];
    s16 flagIndex;
};

/* Work area of the debug EDIT task: selected row, then the progress values shown. */
struct DebugProgressEditorTaskWork
{
    u8 filler1C[2];
    u8 cursor;
    u8 filler1F;
    u16 values[8];
};

/* Work area of the debug BACKUP UTL task. */
struct DebugBackupUtilityTaskWork
{
    u8 filler1C[2];
    u16 timer;
    s16 selection;
};

/* Work area of the task that watches for the debug screen shortcuts: frames Select is held. */
struct DebugShortcutTaskWork
{
    u8 filler1C[2];
    u16 selectHoldTime;
};

/* What the debug player menu task keeps in its work area. */
struct DebugPlayerMenuTaskWork
{
    u8 filler1C[2];
    s16 player;   /* player whose data is edited, 1 to 4 */
    s16 line;     /* selected line, DEBUG_LINE_CONTROLLER to DEBUG_LINE_SORT */
};

/* The layout depends on the kind of task */
union TaskWork
{
    struct SpriteTaskWork sprite;
    struct TextTaskWork text;
    struct MenuTaskWork menu;
    struct RuleItemTaskWork ruleItem;
    struct RankingRowTaskWork rankingRow;
    struct MeteorTaskWork meteor;
    u8 bytes[0x44]; /* generic access for the other kinds of task */
    s8 signedBytes[0x44]; /* same, for the bytes read as signed */
    s16 halfwords[0x22];
    s32 words[0x11];
    struct ScreenTaskWork screen;
    struct SpriteMotionTaskWork spriteMotion;
    struct FadeTaskWork fade;
    struct WipeTaskWork wipe;
    struct RangeExpandTaskWork rangeExpand;
    struct ScreenWipeTaskWork screenWipe;
    struct RangeOverlayTaskWork rangeOverlay;
    struct MapScrollTaskWork mapScroll;
    struct MapOverviewTaskWork mapOverview;
    struct WeatherChangeTaskWork weatherChange;
    struct MapPreviewUnitBlinkTaskWork mapPreviewUnitBlink;
    struct SelectedMapPreviewTaskWork selectedMapPreview;
    struct SupplyTaskWork supply;
    struct CaptureGrowTaskWork captureGrow;
    struct UnitExplosionTaskWork unitExplosion;
    struct UnloadTaskWork unload;
    struct SupplyEffectTaskWork supplyEffect;
    struct SupplyAdjacentTaskWork supplyAdjacent;
    struct PropertyRepairTaskWork propertyRepair;
    struct DailySupplyTaskWork dailySupply;
    struct DailyFuelTaskWork dailyFuel;
    struct UnitMoveSoundTaskWork unitMoveSound;
    struct MoveTrailTaskWork moveTrail;
    struct MoveSoundWindDownTaskWork moveSoundWindDown;
    struct CoPowerUnitEffectsTaskWork coPowerUnitEffects;
    struct TsunamiDamageTaskWork tsunamiDamage;
    struct TsunamiHitTaskWork tsunamiHit;
    struct FadeBlendTaskWork fadeBlend;
    struct PowerNameTaskWork powerName;
    struct CoPowerSequenceTaskWork coPowerSequence;
    struct CoPowerBackgroundTaskWork coPowerBackground;
    struct CoPowerMapEffectTaskWork coPowerMapEffect;
    struct CoScreenArmyIconTaskWork coScreenArmyIcon;
    struct CoCursorOpeningTaskWork coCursorOpening;
    struct MapImpactTaskWork mapImpact;
    struct DayBannerTaskWork dayBanner;
    struct PlayerDefeatTaskWork playerDefeat;
    struct BattleEndTaskWork battleEnd;
    struct ResultsSpriteTaskWork resultsSprite;
    struct PanelIntroTaskWork panelIntro;
    struct ScoreBarsTaskWork scoreBars;
    struct TotalScoreCounterTaskWork totalScoreCounter;
    struct RankDisplayTaskWork rankDisplay;
    struct VictoryCoPortraitTaskWork victoryCoPortrait;
    struct PropertyTallyTaskWork propertyTally;
    struct BouncingLetterTaskWork bouncingLetter;
    struct BouncingBannerTaskWork bouncingBanner;
    struct TargetSelectionTaskWork targetSelection;
    struct MapBattleTaskWork mapBattle;
    struct BattleTerrainSpriteTaskWork battleTerrainSprite;
    struct LargeUnitSpriteTaskWork largeUnitSprite;
    struct BattleFigureAnimTaskWork battleFigureAnim;
    struct BattleFigureSpriteTaskWork battleFigureSprite;
    struct BattleSpriteTaskWork battleSprite;
    struct BattleEffectTaskWork battleEffect;
    struct EnlargedBattleHitSpriteTaskWork enlargedBattleHitSprite;
    struct BattleFigureTaskWork battleFigure;
    struct MenuCursorTaskWork menuCursor;
    struct ProductionMenuTaskWork productionMenu;
    struct NameEntrySpecialKeyTaskWork nameEntrySpecialKey;
    struct MenuLabelTaskWork menuLabel;
    struct ShopListAnimationTaskWork shopListAnimation;
    struct SceneFadeTaskWork sceneFade;
    struct StatsRankIconTaskWork statsRankIcon;
    struct StatsRankIconHeaderTaskWork statsRankIconHeader;
    struct CoPanelSlideTaskWork coPanelSlide;
    struct CoPanelSequenceTaskWork coPanelSequence;
    struct MissionIntroTaskWork missionIntro;
    struct MapEditorSetupTaskWork mapEditorSetup;
    struct RuleSettingsTaskWork ruleSettings;
    struct PlayerRankTitleFlashTaskWork playerRankTitleFlash;
    struct PlayerRankPanelSpinTaskWork playerRankPanelSpin;
    struct PlayerRankSpritePositionTaskWork playerRankSpritePosition;
    struct ResultBandsTaskWork resultBands;
    struct RecordRowTaskWork recordRow;
    struct NewRecordScreenTaskWork newRecordScreen;
    struct SetupSlidingSignTaskWork setupSlidingSign;
    struct PlayerPanelTaskWork playerPanel;
    struct PlayerSignTaskWork playerSign;
    struct ReadyMarkTaskWork readyMark;
    struct PanelPositionTaskWork panelPosition;
    struct SetupStepTransitionTaskWork setupStepTransition;
    struct RuleItemCursorTaskWork ruleItemCursor;
    struct RankTextTaskWork rankText;
    struct RankTextTimerTaskWork rankTextTimer;
    struct LinkPlayerListTaskWork linkPlayerList;
    struct LinkScreenTitleTaskWork linkScreenTitle;
    struct LinkDataTransferTaskWork linkDataTransfer;
    struct MapTransferUnitTaskWork mapTransferUnit;
    struct LinkFadeTaskWork linkFade;
    struct MapTransferTaskWork mapTransfer;
    struct SinglePakLinkTaskWork singlePakLink;
    struct LinkDataTaskWork linkData;
    struct LoadBattleTaskWork loadBattle;
    struct SaveScreenTaskWork saveScreen;
    struct CoIntroSceneTaskWork coIntroScene;
    struct FadeFromWhiteTaskWork fadeFromWhite;
    struct BandWindowOpeningTaskWork bandWindowOpening;
    struct CoNameLetterTaskWork coNameLetter;
    struct CoNameLetterShadowTaskWork coNameLetterShadow;
    struct CoIntroStripTaskWork coIntroStrip;
    struct FadeToBlackTaskWork fadeToBlack;
    struct OpeningFadeTaskWork openingFade;
    struct OpeningZoomTaskWork openingZoom;
    struct OpeningMusicTaskWork openingMusic;
    struct ShrinkingLetterTaskWork shrinkingLetter;
    struct FlyingLetterTaskWork flyingLetter;
    struct AcceleratingSpriteTaskWork acceleratingSprite;
    struct TranslucentSpritesTaskWork translucentSprites;
    struct OpeningTextSceneTaskWork openingTextScene;
    struct BandFlashTaskWork bandFlash;
    struct BandsSceneTaskWork bandsScene;
    struct BandLinesTaskWork bandLines;
    struct FlippingColumnTaskWork flippingColumn;
    struct OpeningColumnTaskWork openingColumn;
    struct OpeningColumnsSceneTaskWork openingColumnsScene;
    struct OpeningBlackFadeTaskWork openingBlackFade;
    struct OpeningSceneTaskWork openingScene;
    struct OpeningCoBandTaskWork openingCoBand;
    struct OpeningZoomViewTaskWork openingZoomView;
    struct OpeningWhiteFadeTaskWork openingWhiteFade;
    struct OpeningSkipTaskWork openingSkip;
    struct CreditsBattleTaskWork creditsBattle;
    struct CreditsScreenTaskWork creditsScreen;
    struct CampaignRankScreenTaskWork campaignRankScreen;
    struct TitleLetterTaskWork titleLetter;
    struct RankPanelTaskWork rankPanel;
    struct ScoreDigitTaskWork scoreDigit;
    struct StaffCreditsTaskWork staffCredits;
    struct TitleTaskWork title;
    struct MusicFadeOutTaskWork musicFadeOut;
    struct MapSetupTaskWork mapSetup;
    struct DebugFlagControlTaskWork debugFlagControl;
    struct DebugProgressEditorTaskWork debugProgressEditor;
    struct DebugBackupUtilityTaskWork debugBackupUtility;
    struct DebugShortcutTaskWork debugShortcut;
    struct DebugPlayerMenuTaskWork debugPlayerMenu;
};

#endif /* TASK_WORK_H */
