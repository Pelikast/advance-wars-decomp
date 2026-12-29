#ifndef VERSUS_H
#define VERSUS_H

/* Versus and War Room: the choice of the map, the rules and the results. */

#include "constants.h"

struct DigitRingDigitTask;
struct RankingCosTask;
struct RankingRowSpriteTask;
struct RulesPageLabelTask;
struct Task;
struct TeamIconTask;

/*
 * Main settings and state of the current game: mode, map, rules, options, weather, link play, then army,
 * controller, CO and team chosen for each player.
 */
struct GameState
{
    /* 0x00 */ u8 unk00; /* set to 1 when the match settings are reset */
    /* 0x01 */ u8 gameMode; /* 0 = Field Training, 1 = Campaign, 2 = War Room, 3 = Versus */
    /* 0x02 */ u8 mapNumber; /* 0xA4 to 0xAF = designed maps */
    /* 0x03 */ u8 savedMapNumber; /* map stored by RememberCurrentMap */
    /* 0x04 */ u8 defeatConditions; /* bit mask of the conditions that defeat a player */
    /* 0x05 */ u8 showsMapInfoPanel; /* 1 by default */
    /* 0x06 */ s8 fixedLuck; /* not 0 = the random luck of a battle is replaced by 5 */
    /* 0x07 */ u8 coPowersEnabled; /* CO Powers allowed; on by default only in War Room and Versus */
    /* 0x08 */ u8 coPowerRule; /* CO Power choice of the rules screen; 0 also clears coPowersEnabled when the players are set up */
    /* 0x09 */ u8 animationOption; /* battle animation option, copied from the player progress by default */
    /* 0x0a */ u8 filler0A[2];
    /* 0x0c */ u8 musicOption; /* kept when the match settings are reset */
    /* 0x0d */ u8 fog; /* fog of war, 0 = none */
    /* 0x0e */ u8 filler0E[2];
    /* 0x10 */ u32 startingFunds[5]; /* by player number 1 to 4, entry 0 is not a player; unsigned like the funds of struct Player, though player 1's entry is often read as s32 */
    /* 0x24 */ u32 unk24; /* 0 by default */
    /* 0x28 */ u32 propertyFunds; /* funds given by each property, 1000 by default */
    /* 0x2c */ u8 weather; /* current weather, 0 = clear */
    /* 0x2d */ u8 weatherMode; /* 0 = clear, 1 = probably random, 3 = other weather chosen in the rules */
    /* 0x2e */ u8 nextWeather; /* weather that StartNextWeather changes to */
    /* 0x2f */ u8 defaultWeather; /* weather chosen in the rules, same values as weather */
    /* 0x30 */ u8 dayLimit; /* 0 = no limit */
    /* 0x31 */ u8 captureLimit; /* number of properties to capture to win, 0 = no limit */
    /* 0x32 */ u8 linkPlay; /* probably link play, 0 = none */
    /* 0x33 */ u8 armies[5]; /* by player number 1 to 4; 1 = first army */
    /* 0x38 */ u8 controllers[5]; /* by player number 1 to 4; 0 = none, 1 = human, 2 = computer */
    /* 0x3d */ u8 cos[5]; /* CO number, by player number 1 to 4 */
    /* 0x42 */ u8 teams[5]; /* team 0 to 3, by player number 1 to 4 */
    /* 0x47 */ u8 noRepairProperty; /* 1 = the map has no base, airport or port; repairs then take no funds */
};

/* Choice number of each rule on the rules screen, not the real rule value */
struct RuleChoices
{
    /* 0x00 */ u8 fog; /* 0 = fog of war, 1 = no fog */
    /* 0x01 */ u8 weather; /* same values as weatherRule */
    /* 0x02 */ s8 propertyFunds; /* funds = (choice + 2) * 500 */
    /* 0x03 */ s8 dayLimit; /* 0 = no limit, otherwise days - 4 */
    /* 0x04 */ s8 captureLimit; /* 0 = no limit, otherwise captureLimit + 1 - minCaptureLimit */
    /* 0x05 */ s8 coPowers; /* 0 = CO Powers allowed, 1 = not allowed */
    /* 0x06 */ u8 animation; /* same values as animationOption */
};

/* The same choices, by rule number or by name */
union RuleChoiceList
{
    u8 byIndex[7]; /* same order as ruleItems of struct MatchSetup */
    struct RuleChoices byName;
};

/* This memory is shared: a few other screens store different things in it, such as task pointers from the first byte */
struct MatchSetup
{
    /* 0x00 */ bool8 fog; /* fog of war */
    /* 0x01 */ bool8 coPowerRule; /* 1 = CO Powers allowed, same as coPowerRule of struct GameState */
    /* 0x02 */ u8 animationOption; /* battle animation option */
    /* 0x03 */ u8 dayLimit; /* 0 = no limit, otherwise 5 to 99 */
    /* 0x04 */ s16 propertyFunds; /* funds given by each property, multiple of 500 */
    /* 0x06 */ u8 weatherRule; /* 0 = probably random, 1 = clear, 2 = weather 2 of struct GameState, 3 = weather 1 of struct GameState */
    /* 0x07 */ u8 captureLimit; /* number of properties to capture to win, 0 = no limit */
    /* 0x08 */ u8 playerCount;
    /* 0x09 */ u8 controllers[4]; /* by player, from 0; 0 = none, 1 = human, 2 = computer */
    /* 0x0d */ u8 armies[4]; /* by player, from 0; 1 = first army */
    /* 0x11 */ u8 teams[4]; /* by player, from 0 */
    /* 0x15 */ u8 minCaptureLimit; /* lowest capture limit that can be chosen on this map */
    /* 0x16 */ u8 maxCaptureLimit; /* highest capture limit that can be chosen on this map */
    /* 0x17 */ u8 selectableCoCount; /* number of entries of selectableCos */
    /* 0x18 */ u8 *selectableCos; /* list of CO numbers, ends with 0xFF */
    /* 0x1c */ u8 coChoices[4]; /* by player, index in selectableCos */
    /* 0x20 */ u8 cos[4]; /* by player, CO number */
    /* 0x24 */ u8 linkPlay; /* 1 = link play */
    /* 0x25 */ u8 localPlayer; /* number of the local player in link play, 0xFF (-1 when read as s8) = no link play */
    /* 0x26 */ u8 setupStep; /* 0 = choice of COs and controllers, 1 = choice of teams */
    /* 0x27 */ u8 filler27[1];
    /* 0x28 */ u16 nextSpriteTile; /* next free sprite tile */
    /* 0x2a */ s16 pulseTimer; /* frame counter, gives the size of the selected rule item */
    /* 0x2c */ u8 isViewOnly; /* 1 = the settings are read from the current battle and its players; versus setup copies gVersusSetupCancelled here */
    /* 0x2d */ u8 runningAnimationCount; /* number of animations under way, 0 = none */
    /* 0x2e */ u8 filler2E[2];
    /* 0x30 */ u8 *description; /* description being shown */
    /* 0x34 */ u8 page; /* page shown, 0 at the start */
    /* 0x35 */ u8 isBackFromRules; /* 1 = the player left the rules with B */
    /* 0x36 */ s8 playerCursor; /* cursor of the player page */
    /* 0x37 */ s8 ruleCursor; /* selected rule, same order as ruleItems */
    /* 0x38 */ struct Task *playerPanels[4]; /* one per player */
    /* 0x48 */ void *teamPanelTasks[4]; /* task of the sign of each player in the team step */
    /* 0x58 */ struct Task *ruleItems[7]; /* fog, weather, funds, day limit, capture limit, CO Powers, animation */
    /* 0x74 */ s8 hasConfirmed[4]; /* by player, 0 = has not confirmed the current step */
    /* 0x78 */ struct Task *readyMarkTasks[4]; /* task of the confirmation mark of each player */
    /* 0x88 */ union RuleChoiceList ruleChoices; /* choice number of each rule */
};

/*
 * Work data of the map selection screen (Versus, War Room and others): selected entry, layout of the list,
 * animation of the names, slide of the map preview and text buffers.
 */
struct MapSelectWork
{
    /* 0x00 */ u8 filler00[0x1E];
    /* 0x1e */ s16 selectedEntry; /* index in the map list */
    /* 0x20 */ s16 firstVisibleEntry; /* index in the map list of the first row shown */
    /* 0x22 */ u8 filler22[2];
    /* 0x24 */ u16 opponentsSlide; /* slide of the opponents' CO faces, 0 at the start */
    /* 0x26 */ u16 visibleRowCount; /* map names shown at once: 4 in War Room, 6 in the other modes, 7 on the ranking screen */
    /* 0x28 */ u16 firstRowY; /* pixels, cursor position on the first row; 16 pixels per row */
    /* 0x2a */ u16 previewAreaScrollX; /* background 1 scroll that places the area of the map preview, pixels */
    /* 0x2c */ u16 previewAreaScrollY;
    /* 0x2e */ u16 previewWidthLimit; /* preview size above which the map is no longer centered: 0x46 in War Room, 0x4B in the other modes */
    /* 0x30 */ u16 previewHeightLimit; /* 0x50 in War Room, 0x43 in the other modes */
    /* 0x32 */ u16 listSpriteX; /* pixels, sprites beside the list; also read as s16 */
    /* 0x34 */ u16 listSpriteY;
    /* 0x36 */ u16 scrollBarHeight; /* 0x2C for 4 rows, 0x4B for 6, 0x5B for 7 */
    /* 0x38 */ u16 leftArrowShift; /* pixels, 8 when the category changes, then back to 0 */
    /* 0x3a */ u16 rightArrowShift; /* pixels, 8 when the category changes, then back to 0 */
    /* 0x3c */ u8 listTileY; /* tilemap row of the first map name */
    /* 0x3d */ u8 pressedArrow; /* 1 = previous category, 2 = next category, 0 = none */
    /* 0x3e */ s8 textAnimationStep; /* 0 = nothing to do, 1 = redraw, 2 = scroll by one row, 10 to 26 = change of category, negative = counts up to 0 */
    /* 0x3f */ s8 rowsToDraw; /* map names left to draw during a change of category */
    /* 0x40 */ u8 moveDirection; /* 0 = none, 1 = up, 2 = down, 3 = left, 4 = right; bit 0 is also read alone, set = towards the previous entry or category */
    /* 0x41 */ u8 mapLoaded; /* 0 at the start */
    /* 0x42 */ s8 inputLocked; /* 0 = input allowed; the new preview also waits for 0; also read as u8 */
    /* 0x43 */ u8 filler43[1];
    /* 0x44 */ u16 previewSlideOffset; /* pixels left to slide, halved each frame; read as s16 for the division */
    /* 0x46 */ u16 previewScrollY; /* background 1 scroll of the preview once in place, pixels */
    /* 0x48 */ u16 previewScrollX;
    /* 0x4a */ u16 nameTilemap[0x400]; /* map names drawn here before the copy to background 0, 32 entries per row */
    /* 0x84a */ u16 categoryNameTilemap[0x40]; /* same for the category name, 2 rows of 32 entries */
    /* 0x8ca */ u8 recordRankFrame; /* frame of the War Room rank animation */
    /* 0x8cb */ u8 recordRankPause; /* frames left in the pause of that animation */
    /* 0x8cc */ u8 recordRankCounter;
    /* 0x8cd */ u8 previewSlideStep; /* frame of the preview slide, ends at 15 */
    /* 0x8ce */ u8 skipsPreviewCentering; /* when not 0, the preview of a designed map gets a fixed position */
    /* 0x8cf */ u8 isListInputEnabled; /* 0 until the screen is ready */
    /* 0x8d0 */ u8 hidesPropertyCounts; /* 1 while the property counts are not to be drawn */
};

/*
 * Working data of the panel that shows the name and rank of the player: graphics, spin animation, position
 * of its parts and progress of the rank change.
 */
struct PlayerRankPanel
{
    /* 0x00 */ u8 filler00[4];
    /* 0x04 */ u16 tile; /* sprite tile of the panel */
    /* 0x06 */ u16 palette; /* sprite palette of the panel */
    /* 0x08 */ u16 panelType; /* 0 and 1 = opens with a spin, 3 = no player name */
    /* 0x0a */ u16 spinStartX; /* pixels, position of the panel when the spin begins */
    /* 0x0c */ u16 spinStartY; /* pixels */
    /* 0x0e */ s16 spinSpeed; /* 2000 at the start, 1 less each frame; the vertical scale changes by spinSpeed / 40 per frame */
    /* 0x10 */ u16 quarterTurns; /* quarter turns done, the spin ends at 40; low 2 bits = phase of the turn */
    /* 0x12 */ s16 slideX; /* pixels added to spinStartX during the spin, moves towards 100 or -100 */
    /* 0x14 */ u16 x; /* pixels, position used by the parts of the panel */
    /* 0x16 */ u16 y; /* pixels */
    /* 0x18 */ u16 partsFirstTile; /* first tile of the parts (name, title) */
    /* 0x1a */ u16 offsetX; /* pixels, added to the position of all the parts */
    /* 0x1c */ u16 titleOffsetX; /* copy of offsetX used to draw the rank title */
    /* 0x1e */ u16 offsetY; /* pixels, added to the position of all the parts */
    /* 0x20 */ u8 rankChangeStep; /* step of the animation that replaces the rank, 0 at the start */
    /* 0x21 */ u8 iconChangeSignal; /* tells the rank icon to change, 0 at the start */
    /* 0x22 */ bool8 isTitleHidden; /* the rank title is not drawn; only 0 or 1, though accessed as s8 half of the time */
};

/*
 * State of the War Room ranking display: selected map, score digits still arriving, tasks of the five rows
 * and CO of each place.
 */
struct RankingState
{
    /* 0x00 */ s8 mapChanged; /* 1 = another map was selected, the ranking has to reopen; 0 = no change */
    /* 0x01 */ u8 filler01[1];
    /* 0x02 */ u16 mapNumber; /* map whose ranking is shown; War Room maps start at 0x60 */
    /* 0x04 */ u16 arrivingDigitCount; /* score digits still moving to their place */
    /* 0x06 */ u8 filler06[6];
    /* 0x0c */ struct Task *rowTasks[5]; /* rows of the new record screen, by place, 0 = first */
    /* 0x20 */ u8 cos[5]; /* CO number of each place, 0xFF = empty record; unsigned because of 0xFF, though cos[1] is read once as s8 */
};

/*
 * Working data of the battle results screen (0x40 bytes): step of the results panel, coin count, bounce of
 * the winner and loser bands, and progress of the closing animation.
 */
struct BattleResultsScreen
{
    /* 0x00 */ u8 filler00[0x1E];
    /* 0x1e */ s16 panelStep; /* current step of the results panel */
    /* 0x20 */ s16 frameCounter; /* frames, back to 0 at each panel step; also paces the coin count */
    /* 0x22 */ u8 filler22[4];
    /* 0x26 */ u16 earnedCoinsShown; /* rises to the coins earned, then falls to 0 as they join the total */
    /* 0x28 */ u16 secondFrameCounter; /* also back to 0 at each panel step */
    /* 0x2a */ s16 loserBandBounceTarget; /* pixels, scroll position the band moves to during a bounce */
    /* 0x2c */ s16 loserBandBounceSize; /* pixels, -0x12 at first, halved after each bounce */
    /* 0x2e */ s16 winnerBandBounceTarget; /* pixels, scroll position the band moves to during a bounce */
    /* 0x30 */ s16 winnerBandBounceSize; /* pixels, 0x12 at first, halved after each bounce */
    /* 0x32 */ u8 bouncePhase; /* bit 0 selects one of the two alternating movements of the bounce */
    /* 0x33 */ u8 slideOutStep; /* 0 to 6, rows by which the bands have moved off screen at the end */
    /* 0x34 */ u16 rankPanelOffset; /* pixels, 9 bits; horizontal offset of the rank panel, 0 once it has left */
    /* 0x36 */ u16 winnerPortraitRow; /* tiles, goes up with the winner band */
    /* 0x38 */ u16 loserPortraitRow; /* tiles, goes down with the loser band */
    /* 0x3a */ u16 panelColumn; /* tiles, left column of the results panel */
    /* 0x3c */ u8 needsRedraw; /* not 0 = background 0 must be copied again, back to 0 once requested */
    /* 0x3d */ u8 firstCoinsFlag; /* flag about the first coins, exact use not confirmed */
};

/*
 * The five best records of one War Room map (0x28 bytes, indexed by map number minus 0x60), best score
 * first.
 */
struct WarRoomRecord
{
    /* 0x00 */ u8 co; /* CO number */
    /* 0x01 */ u8 filler01[1];
    /* 0x02 */ u16 days; /* probably the days taken, 0 = no record */
    /* 0x04 */ u16 score;
    /* 0x06 */ u8 filler06[2];
};

struct WarRoomMapRecords
{
    /* 0x00 */ struct WarRoomRecord places[5]; /* 0 = first place */
};

/*
 * Result of the last battle: winning and losing players, rank level of the player before and after, coins
 * earned and total coins shown.
 */
struct BattleResults
{
    /* 0x00 */ s8 winners[4]; /* player numbers 1 to 4, -1 = none */
    /* 0x04 */ s8 losers[4]; /* player numbers 1 to 4, -1 = none */
    /* 0x08 */ u8 rankLevel; /* 1 to 96, after the battle */
    /* 0x09 */ u8 previousRankLevel; /* 1 to 96, before the battle */
    /* 0x0a */ u16 earnedCoins; /* from the score of the battle, 0 in Versus */
    /* 0x0c */ u16 totalCoins; /* total shown on the results panel, set to the total before the battle at first */
};

/* Progress of the CO choices of a match setup: number of players and player now choosing a CO. */
struct MatchSetupState
{
    /* 0x00 */ u8 playerCount; /* 2 to 4 in Versus */
    /* 0x01 */ u8 coSelectionPlayer; /* player now choosing a CO, 0 = player 1; equal to playerCount when all have chosen */
};

/*
 * Task of a player panel of the match setup screen, seen as a whole: the header of struct Task, then in its
 * work area the player, the position, the slide under way and the tiles.
 */
struct PlayerPanelTask
{
    /* 0x00 */ u8 filler00[0x1C]; /* header of struct Task */
    /* 0x1c */ u16 playerNumber; /* probably the player number; selects the controller label and the badge */
    /* 0x1e */ u8 filler1E[6];
    /* 0x24 */ u16 delay; /* frames to wait before the panel moves */
    /* 0x26 */ s16 animationStep; /* index in the table of offsets or heights, counts down to 0; probably the speed when the panel leaves the screen */
    /* 0x28 */ s16 x; /* pixels */
    /* 0x2a */ s16 y; /* pixels */
    /* 0x2c */ u8 filler2C[0xC];
    /* 0x38 */ u16 baseY; /* pixels, added to the value of the table to give y */
    /* 0x3a */ u16 velocity; /* added to y each frame while the panel moves */
    /* 0x3c */ u16 acceleration;
    /* 0x3e */ u16 nameTile; /* tile and attributes of the 32x8 text under the portrait, probably the CO name */
    /* 0x40 */ u8 filler40[4];
    /* 0x44 */ u16 portraitTile; /* tile and attributes of the 32x32 CO portrait */
    /* 0x46 */ u8 filler46[2];
    /* 0x48 */ u8 choice;
    /* 0x49 */ u8 drawnChoice; /* choice when the panel was last drawn */
};

/*
 * Task of one part of a ranking row (panel, place label or CO picture), seen as a whole: the header of
 * struct Task, then in its work area the row task it follows, its position, place, sprite and score digits.
 */
struct RankingRowPartTask
{
    /* 0x00 */ void *script; /* same header as struct Task, up to data */
    /* 0x04 */ void *command; /* current script command */
    /* 0x08 */ void (*updateFunction)(); /* 0 = none */
    /* 0x0c */ void (*endFunction)(); /* called when the task ends, 0 = none */
    /* 0x10 */ u16 delay; /* frames to wait */
    /* 0x12 */ u16 isWaitingToRun; /* bit 0 = waiting to run */
    /* 0x14 */ u8 priority; /* low 7 bits = priority, 0x80 = flag */
    /* 0x15 */ u8 filler15[3];
    /* 0x18 */ void *data; /* data given to the task */
    /* 0x1c */ u8 filler1C[4];
    /* 0x20 */ void *rowTask; /* task of the ranking row this part belongs to; the part copies its position */
    /* 0x24 */ s32 x; /* pixels */
    /* 0x28 */ s32 y; /* pixels */
    /* 0x2c */ s32 place; /* place in the ranking, 0 = first */
    /* 0x30 */ u8 filler30[0xC];
    /* 0x3c */ void *spriteShape; /* sprite drawn by DrawTaskSprite; the highlighted panel is recognized by this address */
    /* 0x40 */ u16 tileAttributes; /* tile attributes given to the sprite */
    /* 0x42 */ u8 filler42[2];
    /* 0x44 */ s16 turnStep; /* width of the place label while it turns, 0 = narrowest, 8 = normal width */
    /* 0x46 */ s16 pictureSlot; /* CO picture: 0 = large portrait of the first place, 1 to 4 = small face */
    /* 0x48 */ u8 filler48[1];
    /* 0x49 */ u8 scoreHundreds; /* score digit, 0xFF = not drawn */
    /* 0x4a */ u8 scoreTens; /* score digit, 0xFF = not drawn */
    /* 0x4b */ u8 scoreUnits; /* score digit, 0xFF = not drawn */
};

/*
 * Task of the team sign of one player on the match setup screen, seen as a whole: the header of struct
 * Task, then in its work area the player, delay, position and vertical movement of the sign.
 */
struct TeamSignTask
{
    /* 0x00 */ void *script; /* header, same as struct Task */
    /* 0x04 */ void *command; /* current script command */
    /* 0x08 */ void (*updateFunction)(); /* 0 = none */
    /* 0x0c */ void (*endFunction)(); /* called when the task ends, 0 = none */
    /* 0x10 */ u16 delay; /* frames to wait, used by the task script */
    /* 0x12 */ u16 isWaitingToRun; /* bit 0 = waiting to run */
    /* 0x14 */ u8 priority; /* low 7 bits = priority, 0x80 = flag */
    /* 0x15 */ u8 filler15[3];
    /* 0x18 */ void *data; /* data given to the task */
    /* 0x1c */ u16 player; /* index in the team numbers of the match setup */
    /* 0x1e */ u8 filler1E[6];
    /* 0x24 */ u16 startDelay; /* frames left before the sign starts to slide */
    /* 0x26 */ s16 slideFramesLeft; /* also the index in the table of slide offsets; the slide ends at 0 */
    /* 0x28 */ u16 x; /* pixels */
    /* 0x2a */ u16 y; /* pixels, read as signed to test whether the sign has left the screen */
    /* 0x2c */ u8 filler2C[0xC];
    /* 0x38 */ u16 restY; /* pixels, place of the sign at the end of the slide */
    /* 0x3a */ u16 speedY; /* pixels per frame, negative = up; used when the sign leaves the screen */
    /* 0x3c */ u16 accelerationY; /* added to speedY each frame */
};

/*
 * One line of the rule settings screen (0x1C bytes, table ended by an empty label): label, address and size
 * of the value, limits, step and texts of the values.
 */
struct RuleSetting
{
    /* 0x00 */ u8 *label; /* text shown, 0 = end of the table */
    /* 0x04 */ u8 textStyleFlags[3]; /* by animationOption of struct GameState: 0 = drawn with text style 1, other = text style 0 */
    /* 0x07 */ u8 valueSize; /* bytes, 1 or 4 */
    /* 0x08 */ void *value; /* address of the setting, a u8 or a 32-bit value according to valueSize */
    /* 0x0c */ u32 minimum;
    /* 0x10 */ u32 maximum;
    /* 0x14 */ u32 step; /* added or removed at each key press */
    /* 0x18 */ u8 **valueTexts; /* text of each value, 0 = the value is shown as a number */
};

/*
 * Task of a whole row of the ranking screen, followed by the tasks of its parts: the header of struct Task,
 * then the work area described by struct RankingRowTaskWork, with the screen position of the row.
 */
struct RankingRowTask
{
    /* 0x00 */ void *script; /* header of struct Task, down to data */
    /* 0x04 */ void *command;
    /* 0x08 */ void (*updateFunction)();
    /* 0x0c */ void (*endFunction)();
    /* 0x10 */ u16 delay; /* frames to wait, used by the task script */
    /* 0x12 */ u16 isWaitingToRun; /* bit 0 = waiting to run */
    /* 0x14 */ u8 priority;
    /* 0x15 */ u8 filler15[3];
    /* 0x18 */ void *data;
    /* 0x1c */ u16 isShiftingDown; /* 0 when created, not 0 once the row starts to shift down */
    /* 0x1e */ u8 filler1E[6];
    /* 0x24 */ s32 screenX; /* pixels, the parts of the row are placed from it */
    /* 0x28 */ s32 screenY; /* pixels */
    /* 0x2c */ s32 y; /* pixels, 8 fractional bits */
    /* 0x30 */ s32 x; /* pixels, 8 fractional bits; starts at the right edge of the screen */
    /* 0x34 */ s32 velocity; /* added to x each frame, new record only */
    /* 0x38 */ s32 acceleration; /* added to velocity each frame */
    /* 0x3c */ u8 unk3C[6];
    /* 0x42 */ s16 arrivalDelay; /* frames before the row arrives; its parts are drawn once it is 0 */
    /* 0x44 */ s16 timer; /* 0 when created */
    /* 0x46 */ s16 place; /* place in the ranking, 0 = first */
    /* 0x48 */ s16 unk48; /* 0 when created */
    /* 0x4a */ u8 filler4A[2];
};

/*
 * Task of a player panel of the rules screen, seen as a whole: the header of struct Task, then in its work
 * area the player, slide, position and tiles; probably the same layout as struct PlayerPanelTask, which has
 * the same size.
 */
struct RulesPlayerPanelTask
{
    /* 0x00 */ void *script; /* header of struct Task, down to data */
    /* 0x04 */ void *command;
    /* 0x08 */ void (*updateFunction)();
    /* 0x0c */ void (*endFunction)();
    /* 0x10 */ u16 delay;
    /* 0x12 */ u16 isWaitingToRun;
    /* 0x14 */ u8 priority;
    /* 0x15 */ u8 filler15[3];
    /* 0x18 */ void *data;
    /* 0x1c */ u16 player; /* player number */
    /* 0x1e */ u8 filler1E[6];
    /* 0x24 */ u16 slideDelay; /* frames to wait before the slide */
    /* 0x26 */ s16 slideStep; /* index in the slide offset table, counts down; the slide in ends below 0 */
    /* 0x28 */ s16 x; /* pixels; signed because the slide out ends when it is below 0, though often read as u16 */
    /* 0x2a */ s16 y; /* pixels */
    /* 0x2c */ u16 targetX; /* final x of the slide in, pixels */
    /* 0x2e */ u8 filler2E[2];
    /* 0x30 */ s32 speedX; /* slide out, pixels per frame */
    /* 0x34 */ s32 accelerationX; /* added to speedX each frame */
    /* 0x38 */ u8 filler38[6];
    /* 0x3e */ u16 coLabelTile; /* tile and palette of the small CO label */
    /* 0x40 */ u8 filler40[4];
    /* 0x44 */ u16 coPictureTile; /* tile and palette of the CO picture */
    /* 0x46 */ u8 filler46[2];
    /* 0x48 */ u8 team; /* team chosen for this player */
    /* 0x49 */ u8 drawnTeam; /* team of the icon now drawn */
};

/*
 * Task of one rule of the rules screen that slides in and out horizontally, seen as a whole: the header of
 * struct Task, then in its work area the slide, position, tiles and value drawing function of the rule.
 */
struct HorizontalRuleItemTask
{
    /* 0x00 */ void *script; /* header of struct Task, down to data */
    /* 0x04 */ void *command;
    /* 0x08 */ void (*updateFunction)();
    /* 0x0c */ void (*endFunction)();
    /* 0x10 */ u16 delay;
    /* 0x12 */ u16 isWaitingToRun;
    /* 0x14 */ u8 priority;
    /* 0x15 */ u8 filler15[3];
    /* 0x18 */ void *data;
    /* 0x1c */ u8 filler1C[8]; /* start of the work area */
    /* 0x24 */ u16 slideDelay; /* frames before the slide starts; tested as s16 */
    /* 0x26 */ s16 slideStep; /* index in gSlideInOffsets, counts down; the slide in ends below 0 */
    /* 0x28 */ u16 x; /* pixels; compared as s16, the slide out ends beyond 0xF0 */
    /* 0x2a */ u16 y; /* pixels; the label is drawn 8 pixels higher */
    /* 0x2c */ u16 targetX; /* final x of the slide in, pixels */
    /* 0x2e */ u8 filler2E[2];
    /* 0x30 */ s32 slideSpeed; /* slide out, pixels per frame */
    /* 0x34 */ s32 slideAcceleration; /* added to slideSpeed each frame */
    /* 0x38 */ u8 filler38[6];
    /* 0x3e */ u16 labelTile; /* tile number and palette of the label sprite */
    /* 0x40 */ u16 iconTile; /* tile number and palette of the icon sprite */
    /* 0x42 */ u8 filler42[4];
    /* 0x46 */ u8 isIconScaled; /* 0 = normal icon sprite, otherwise affine sprite */
    /* 0x47 */ u8 filler47[5];
    /* 0x4c */ void (*drawValue)(); /* draws the current value of the rule, receives the task */
};

/*
 * Task of one item of the rules screen that slides in and out vertically, seen as a whole: the header of
 * struct Task, then in its work area the slide, position, tiles and value drawing function of the item.
 */
struct VerticalRuleItemTask
{
    /* 0x00 */ void *script; /* header of struct Task, down to data */
    /* 0x04 */ void *command;
    /* 0x08 */ void (*updateFunction)();
    /* 0x0c */ void (*endFunction)();
    /* 0x10 */ u16 delay;
    /* 0x12 */ u16 isWaitingToRun;
    /* 0x14 */ u8 priority;
    /* 0x15 */ u8 filler15[3];
    /* 0x18 */ void *data;
    /* 0x1c */ u8 filler1C[8]; /* start of the work area */
    /* 0x24 */ u16 slideDelay; /* frames before the slide starts; tested as s16 */
    /* 0x26 */ s16 slideStep; /* index in gRuleItemEntryOffsets, counts down; the slide in ends below 0 */
    /* 0x28 */ u16 x; /* pixels */
    /* 0x2a */ u16 y; /* pixels; the label is drawn 8 pixels higher */
    /* 0x2c */ u8 filler2C[0xC];
    /* 0x38 */ u16 targetY; /* final y of the slide in, pixels */
    /* 0x3a */ u16 slideSpeed; /* slide out, pixels per frame, added to y modulo 0x10000 */
    /* 0x3c */ u16 slideAcceleration; /* added to slideSpeed each frame */
    /* 0x3e */ u16 labelTile; /* tile number and palette of the label sprite */
    /* 0x40 */ u16 iconTile; /* tile number and palette of the icon sprite */
    /* 0x42 */ u8 filler42[4];
    /* 0x46 */ u8 isIconScaled; /* 0 = normal icon sprite, otherwise scalable sprite */
    /* 0x47 */ u8 filler47[5];
    /* 0x4c */ void (*drawValue)(); /* draws the current value of the item, receives the task */
};

/*
 * Task of one score digit of the ranking screen, seen as a whole: the header of struct Task, then in its
 * work area the digit, its position and its animation timer.
 */
struct ScoreDigitTask
{
    /* 0x00 */ void *script; /* header, same as struct Task */
    /* 0x04 */ void *command; /* current script command */
    /* 0x08 */ void (*updateFunction)(); /* 0 = none */
    /* 0x0c */ void (*endFunction)(); /* 0 = none */
    /* 0x10 */ u16 delay; /* frames to wait */
    /* 0x12 */ u16 isWaitingToRun; /* bit 0 = waiting to run */
    /* 0x14 */ u8 priority; /* low 7 bits = priority, 0x80 = flag */
    /* 0x15 */ u8 filler15[3];
    /* 0x18 */ void *data; /* data given to the task */
    /* 0x1c */ u16 digit; /* digit shown, 4 sprite tiles each */
    /* 0x1e */ u8 filler1E[6];
    /* 0x24 */ s32 x; /* pixels, 0x78 is added when drawn */
    /* 0x28 */ s32 y; /* pixels, 0x58 is added when drawn */
    /* 0x2c */ u8 filler2C[0x18];
    /* 0x44 */ u16 timer; /* set to 8 when the exit starts, then 1 less each frame; also gives the height of the digit, used as s16 */
};

/*
 * 3D vector or position (0xC bytes), used for the rotating ring of digits and as the result of
 * RotateVector.
 */
struct Vector3D
{
    /* 0x00 */ s32 x;
    /* 0x04 */ s32 y;
    /* 0x08 */ s32 z; /* depth, used for the perspective */
};

/* ---- variables ---- */

extern struct WarRoomMapRecords gPreviousWarRoomRecords;
extern struct WarRoomMapRecords gWarRoomRecords[];
extern u8 gPlayerRankPanelReady;
extern struct BattleResults gBattleResults;
extern struct RankingState gRankingState;
extern s8 gVersusSetupCancelled;
extern u16 gBg2ScrollY;
extern u16 gBg3ScrollY;
extern u16 gPaletteBuffer[0x200];
extern s16 gBg1ScrollX;
extern s16 gBg1ScrollY;
extern u16 gBg2ScrollX;
extern struct GameState gGameState;
extern u8 gPlayerControllers[5];
extern u8 gSharedSpritePalette;
extern u8 gPlayerRankIconTiles;
extern u8 gPlayerRankPanelPalettes;
extern u8 gMissionMarkerTiles[][0x20];
extern u8 gMapListScrollBarTiles;
extern u8 gMapSelectTitleTilemap;
extern u8 gRankingRowTilemap;
extern u8 gMapListScrollBarPalette;
extern u8 gRankEmblemPalette;
extern u8 gPlayerRankTitleFlashPalette;
extern u8 gPlayerRankTitlePalette;
extern u8 gPanelPalette;
extern u16 gRuleLabelTiles[];
extern u16 gRuleIconTiles[];
extern u8 gRulesScreenSpriteTiles;
extern u16 gRankingHighlightColors[0x30];
extern u8 gSetupTitleWindowTilemap;
extern u8 gRuleDescriptionWindowTilemap;
extern u8 gSprite32x32;
extern u8 gSprite16x32;
extern struct MatchSetupState *gMatchSetupState;
extern struct MapSelectWork *gMapSelectWork;
extern u8 gScrollBarSegmentSprite;
extern s32 *gScrollBarEndSprites[];
extern u8 gMapSelectScreenTaskScript;
extern char *gPlayerRankTitleGroupGraphics[];
extern u8 gBlackPalette;
extern s32 gRankingPlaceSprites[];
extern u8 gRankingRowSuffixSprite;
extern u8 gDigitSprite2;
extern u16 gRankingCoPortraitSprite[0x400];
extern u8 gRankingCoPortraitTurningSprite;
extern u16 gRankingCoFaceSprite[0x400];
extern u8 gRankingCoFaceTurningSprite;
extern u8 gRankingCoNameSprite;
extern u8 gScoreDigitTaskScript;
extern struct MatchSetup *gScreenWork2;
extern u16 gRuleChoiceCounts[];
extern u32 gRuleValueDrawFunctions[];
extern u8 gRuleWrapFlags[];
extern u8 gDroppingPlayerSignScript;
extern u8 gRisingTeamSignScript;
extern u8 gPlayerPanelScript;
extern u8 gPlayerPanelDropToTeamStepScript;
extern u8 gPlayerPanelDropToCoStepScript;
extern u8 gReadyMarkScript;
extern u8 gSetupScreenCancelScript;
extern u8 gVersusSetupScript;

/* ---- functions ---- */

/* versus/player_progress.c */
void UnitMoveEndStub(void);
void IncrementDay(void);
void AddPoints(u32 points);
u32 SpendPoints(u32 points);
s32 GetSpendablePoints(void);
void RecordBestFieldTrainingResult(s32 unused, s32 bestResult);
void RecordWarRoomScore(u8 co, u16 mapNumber, u16 score, u16 days);

/* versus/player_score.c */
u8 GetRandomSelectableCo(void);
void FillEmptyPlayersWithComputer(void);
u8 CountControlledPlayers(void);
u16 CalculateBattleScore(u8 player);
u8 CalculateSpeedScore(u8 player);
u8 CalculatePowerScore(u8 player);
s32 CalculateTechniqueScore(u8 player);
void UpdatePlayerScores(void);
void AddScoreStub(u8 player, u16 score);
void AddToUnusedPlayerCounter(u8 player, u16 amount);
void CountUnitDestroyedThisTurn(u8 player);
void AddCaptureScore(u8 playerNumber, s32 isHeadquarters);
void AddSpeedScore(u8 player, u8 mapNumber);
s32 GetArmyUnitTileBase(s32 index);

/* versus/match_settings.c */
void SetDefaultPlayerSetup(void);
void nullsub_803A2B4(void);
void nullsub_803A2B8(void);
u8 CountRuleSettings(void);
s32 GetRuleSettingValue(u8 settingIndex);
void SetRuleSettingValue(u8 settingIndex, s32 arg1);
void DrawRuleSettings(void);
void InitRuleSettingsScreen(struct Task *task);
void UpdateRuleSettingsScreen(struct Task *task);
void ApplyRuleSettings(void);
void StartRuleSettingsScreen(void);
s32 HasPlayerOneTeamWon(void);
void BattleEndStub(void);

/* versus/match_setup.c */
void BackupProgressFlags(void);
void RestoreProgressFlags(void);
void SetDefaultVersusRules(void);
void ResetMatchSettings(void);
void ChooseTwoPlayers(void);
void ChooseThreePlayers(void);
void ChooseFourPlayers(void);
void CancelPlayerCountChoice(void);
void Unused_MatchSetup1(void);
void SetDefaultPlayerSettings(void);
void InitMatchSetupScreen(void);
void MatchSetupStub(void);
void ResetCoSelectionPlayer(void);
void StopTaskUpdate_MatchSetup1(struct Task *task);
void StoreCoChoiceAndAdvance(void);
void CheckCoSelectionCancelled(void);
void Unused_MatchSetup2(void);
void StopTaskUpdate_MatchSetup2(struct Task *task);
void FillMatchWithComputerPlayers(void *arg0, void *arg1);
void StopTaskUpdate_MatchSetup3(struct Task *task);
void SetCoSelectionPlayerNumber(void);
void LoadMatchSettings(struct MatchSetup *setup);
void ApplyMatchSettings(void);
void StartMatchSetup(void);
u32 IsMatchSetupRunning(void);

/* versus/map_select.c */
void InitMenuTilesAndScroll(void);
void ResetSavedMapSelections(void);
void ResetFirstMapCategorySelection(void);
void SetMapSelectLayout(void);
void DrawMapListEntry(u16 firstEntry, u16 textPalette, u8 row);
void DrawMapCategoryName(u16 textPalette);
void UpdateMapListText(u16 visibleRows, u16 firstEntry, u16 textPalette);
void DrawWarRoomBestRecord(u16 entry);
void LoadMapOpponentCoFaces(void);
void DrawMapOpponentCoFaces(void);
void CenterMapPreview(void);
void LockMapListInput(void);
void LoadSelectedMapForPreview(void);
void DrawMapPreviewTiles(void);
void FinishMapPreviewTiles(void);
void DrawMapPreviewTilemap(void);
void FinishMapPreview(void);
void CancelMapPreview(void);
void StartMapPreview(u8 skipPositioning);
void InitMapListCursor(u16 x, u16 y);
void UpdateMapListCursor(u16 x, u16 y);
void LoadMenuBackground(u16 tile, u16 palette);
void LoadRankEmblemGraphics(u16 firstTile, u16 secondTile, u16 palette);
void DrawRankEmblems(s16 x, s16 y, u16 firstIndex, u16 count, u16 firstTile, u16 palette);
void SetMapListPosition(u8 selectedEntry, u8 firstVisibleEntry);
void SaveMapListSelection(void);
void SaveMapListScroll(void);
void LoadMapSelectBackground(void);
void InitMapSelectScreen(void);
void ScheduleMapPreview(void);
void SetupMapSelectBlending(void);
void SetMapListMoveDirection(u8 direction);
void UpdateMapListInput(void);
u8 GetSelectedMapId(void);
void UpdateMapSelectConfirm(void);
void DrawMapListScrollBar(void);
void UpdateMapSelectList(void);
void DrawMapSelectSprites(void);
void DrawMapListCursor(void);
void StartMapPreviewWhenListStops(void);
void PlaceLoadedMapPreview(void);
void InitMapPreviewSlide(void);
void SlideMapPreviewIn(void);
void SlideMapPreviewOut(void);
void FadeInMapPreview(void);
void StartMapSelectScreen(void);
void StopMapSelectScreen(void);
void StartMapSelectSpritesTask(void);
void StartMapListCursorTask(void);
void StopMapSelectTasks(void);
void AdvanceRankAnimation(u16 frame);
void DrawRecordRank(void);
void EnableMapListInput(void);
void StartMapSelect(void);

/* versus/player_rank_panel.c */
void StretchPlayerRankTitleFlash(void);
void HidePlayerRankTitle(void);
void FlashNewPlayerRankTitle(struct Task *task);
u8 UpdatePlayerRankChange(void);
void PlayPlayerRankIconSound(void);
void WaitPlayerRankIconChange(void);
void ShrinkOldPlayerRankIcon(void);
void GrowNewPlayerRankIcon(void);
void FinishPlayerRankChange(void);
void CreatePlayerRankIcon(u16 x, u16 y, u16 tile);
void SetPlayerRankPanelOffset(s16 x, s16 y);
u16 GetPlayerRankPanelOffsetX(void);
void DrawPlayerRankTitle(void);
void UpdatePlayerRankTitle(void);
void RenderPlayerNameTiles(u16 tileBase);
void LoadPlayerRankPanelName(void);
void DrawPlayerRankPanelName(void);
void StartPlayerRankPanelNameTask(void);
void CreatePlayerRankPanelParts(void);
void PlayPlayerRankPanelSpinSound(void);
void InitPlayerRankPanelMotion(void);
void UpdatePlayerRankPanelSpin(void);
void SignalPlayerRankPanelReady(void);
void SlidePlayerRankPanelLeft(void);
void InitPlayerRankSpritePosition(void);
void UpdatePlayerRankSpritePosition(void);
void AllocatePlayerRankPanel(void);
void FreePlayerRankPanel(void);
void CreatePlayerRankPanel(u16 x, u16 y, u16 tile, u32 palette, s32 panelType);
void LoadPlayerRankNumberTiles(u16 tileBase, u16 level);
void LoadPlayerRankIconTiles(u16 level, u16 tileBase);
void LoadPlayerRankTitleGraphics(u16 level, u16 tileBase);
void LoadPlayerRankPanelGraphics(s16 tile, u32 palette, u32 flags);
void ClosePlayerRankPanel(void);
void InitPlayerRankPanel(u16 tile, u16 palette, u8 previous);
void FreePlayerRankPanelBuffer(void);

/* versus/battle_results.c */
s32 GetPlayerRankLevel(u8 usePreviousLevel);
void SplitResultBandScrollHBlank(void);
void CommitResultBandScroll(void);
void StartResultBandsSlideIn(void);
void UpdateResultBandsSlideIn(void);
void LoadCoinGraphics(u16 tile, u16 palette);
void DrawCoinCount(u16 tile, u16 palette, u16 coinCount, u16 x, u16 y, u8 drawNumber, u16 numberTile);
void InitBattleResultsScreen(void);
void AdvanceResultPanelStep(void);
s16 WaitResultPanelFrames(s32 frames);
s16 CountUpEarnedCoins(void);
u16 TransferEarnedCoinsToTotal(void);
void UpdateResultPanel(void);
void DrawResultPanelCounters(void);
void StartFirstCoinsMessage(void);
void WaitForFirstCoinsMessage(void);
void WaitForPlayerRankChange(void);
void WaitForResultConfirm(void);
void InitResultScreenSlideOut(void);
void UpdateResultScreenSlideOut(void);
void WaitForNewRecordScreen(void);
void InitResultPortraitPositions(void);
void DrawResultPortraits(void);
void StartResultPortraitsTask(void);
void EndResultDisplayTasks(void);
void CreateResultRankPanel(void);
void AllocateBattleResultsData(void);
void SkipResultRankChangeByMode(void);
void StartBattleResultsScreen(void);
void FreeBattleResultsData(void);

/* versus/war_room_ranking.c */
void BackupRankingRecords(void);
void DrawRankingRowSlideEffect(s32 x, s32 y);
u32 GetRankingCoFaceTile(s32 place);
void LoadRankingCoSprite(s32 place, s32 co);
void LoadRankingGraphics(void);
void LoadAllRankingCoSprites(void);
void SetRankingCosFromMapRecords(void);
void SetRankingCosFromPreviousRecords(void);
void StartWarRoomMapSelect(void);
u32 IsWarRoomMapSelectActive(void);
void HandleWarRoomMapSelectCancel(void);
void WaitForRankingRowsEnd(void);
void InitWarRoomMapSelect(void);
void StartWarRoomRanking(void);
void ClearKeyInput(void);
void DrawTaskSprite(struct RankingRowPartTask *task);
void CreateRankingRow(s32 y, s32 place, s32 delay);
void UpdateRankingRowSlideIn(struct RankingRowSpriteTask *task);
void StartRankingRowSlideOut(struct RankingRowSpriteTask *task);
void UpdateRankingRowSlideOut(void *rowTask);
void InitScreenTitle(void *titleTask);
void UpdateScreenTitle(void *titleTask);
void CreateScreenTitle(s32 title, s32 tile, s32 palette);
void EndScreenTitle(void);
void PadDigitTilesForScaling(u32 srcTile, u32 destTile);
void DrawDigitInPerspective(s32 posX, s32 posY, s32 posZ, s32 scaleSlot, s32 digit);
void UpdateDigitRingRotation(void);
void UpdateDigitRingDigit(struct DigitRingDigitTask *task);
void CreateDigitRing(void);
void SetWarRoomRankingMap(s16 mapNumber);
void StartRankingCosOpen(struct RankingCosTask *task);
void UpdateRankingCosOpen(struct RankingCosTask *task);
void DrawRankingCos(void);
void StartRankingCosClose(struct RankingCosTask *task);
void UpdateRankingCosClose(struct RankingCosTask *task);
void ReopenRankingCos(void);
void SplitNumberIntoDigits(s32 number, u8 *hundreds, u8 *tens, s8 *units);
void UpdateScoreDigitZoomIn(void *effectPtr);
void StartScoreDigitExit(struct ScoreDigitTask *task);

/* versus/ranking.c */
void AnimateScoreDigitExit(struct ScoreDigitTask *scoreDigit);
void AnimateZeroScoreDigitEntry(struct ScoreDigitTask *scoreDigit);
void CreateRankingScoreDigits(void);
void CloseRankingScoreDigits(void);

/* versus/new_record_screen.c */
s32 FindChangedRankingPlace(void);
void UpdateRankingRowCo(struct RankingRowPartTask *part);
void AnimateRankingRowCoTurnOut(struct RankingRowPartTask *part);
void AnimateRankingRowCoTurnIn(struct RankingRowPartTask *part);
void CreateRankingRowCo(struct Task *rowTask, s32 pictureSlot);
void UpdateRankingRowPlace(struct RankingRowPartTask *part);
void AnimateRankingRowPlaceTurnOut(struct RankingRowPartTask *part);
void AnimateRankingRowPlaceTurnIn(struct RankingRowPartTask *part);
void CreateRankingRowPlace(struct Task *rowTask);
void DrawHighlightedRankingPanel(struct RankingRowPartTask *part);
void CreateHighlightedRankingPanel(struct Task *rowTask);
void UpdateRankingRowPanel(struct RankingRowPartTask *part);
void CreateRankingRowPanel(struct Task *rowTask,s32 score, u8 isHighlighted);
void UpdateRankingRowSlideIn_NewRecordScreen(struct Task *task);
void StartRankingRowShift(struct Task *task);
void AnimateRankingRowShift(struct Task *task);
void FinishRankingRowShift(struct Task *task);
struct Task *CreateRankingRow_NewRecordScreen(s32 place, s32 delay);
void UpdateNewRecordRow(struct Task *task);
void CreateNewRecordRow(s32 place, s32 delay);
void InitNewRecordScreen(void);
void InsertNewRecordRow(s32 place);
void CycleRankingHighlightPalette(void);
void SkipRankingRowSlideIn(struct Task *task);
void ScrollNewRecordScreen(struct Task *task);
void ShowNewRecordAfterDelay(struct Task *task);
void WaitForKeyOnNewRecordScreen(struct Task *task);
void StartRankingRowsExit(struct Task *task);
void EndNewRecordScreenTasks(struct Task *task);
void StartNewRecordScreenIfNeeded(void);
bool8 IsNewRecordScreenActive(void);
void InitRankingRowExit(struct Task *task);
void AnimateRankingRowExit(struct Task *task);

/* versus/versus_setup.c */
void RouteKeysToPlayers(void);
void DrawUpArrow(s32 x, s32 y);
void DrawDownArrow(s32 x, s32 y);
void DrawCursorCorners(s32 x, s32 y, s32 width, s32 height);
void DrawCoPortraitCursor(s32 x, s32 y);
void DrawControllerCursor(s32 x, s32 y);
void DrawPlayerPanelCursor(s32 cursor);
void DrawRuleItem(struct VerticalRuleItemTask *item);
void StartRuleItemExit(void);
void UpdateRuleItemExit(struct VerticalRuleItemTask *item);
void StartRuleItemEntry(struct VerticalRuleItemTask *item);
void UpdateRuleItemEntry(struct VerticalRuleItemTask *item);
void DrawOnOffRuleValue(struct VerticalRuleItemTask *item);
void DrawWeatherRuleValue(struct VerticalRuleItemTask *item);
void DrawFundsRuleValue(struct VerticalRuleItemTask *item);
void DrawDayLimitRuleValue(struct VerticalRuleItemTask *item);
void DrawCaptureLimitRuleValue(struct VerticalRuleItemTask *item);
void DrawBattleAnimationRuleValue(struct VerticalRuleItemTask *item);
void CreateRuleItems(void);
void RemoveRuleItems(s32 acceleration);
void InitRisingTeamSign(struct TeamSignTask *sign, s32 x, s32 player, s32 delay);
void DrawTeamSign(struct TeamSignTask *sign);
void UpdateTeamSignRise(struct TeamSignTask *sign);
void StartTeamSignExitUp(struct TeamSignTask *sign);
void UpdateTeamSignExitUp(struct TeamSignTask *sign);
void StartTeamSignExitDown(struct TeamSignTask *sign);
void UpdateTeamSignExitDown(struct TeamSignTask *sign);
void InitDroppingTeamSign(struct TeamSignTask *sign, s32 x, s32 player, s32 delay);
void UpdateTeamSignDrop(struct TeamSignTask *sign);
void DrawControllerLabel(s32 x, s32 y, s32 player);
void DrawPlayerBadge(s32 x, s32 y, s32 player);
void DrawPlayerPanel(struct PlayerPanelTask *panel);
void StartPlayerPanelMove(struct PlayerPanelTask *panel);
void UpdatePlayerPanelMoveUp(struct PlayerPanelTask *panel);
void UpdatePlayerPanelMoveDown(struct PlayerPanelTask *panel);
void StartPlayerPanelEntry(struct PlayerPanelTask *panel);
void UpdatePlayerPanelEntry(struct PlayerPanelTask *panel);
void CreateRisingTeamSign(struct PlayerPanelTask *panel);

/* versus/versus_player_panel.c */
void InitPlayerPanelExitUp(struct PlayerPanelTask *task);
void UpdatePlayerPanelExitUp(struct PlayerPanelTask *task);
void InitPlayerPanelExitDown(struct PlayerPanelTask *task);
void UpdatePlayerPanelExitDown(struct PlayerPanelTask *task);
void InitPlayerPanelDropToTeamStep(struct PlayerPanelTask *task);
void UpdatePlayerPanelDropToTeamStep(struct PlayerPanelTask *task);
void InitPlayerPanelDropToCoStep(struct PlayerPanelTask *task);
void UpdatePlayerPanelDropToCoStep(struct PlayerPanelTask *task);
s32 GetPlayerPanelX(s32 player);
void CreatePlayerPanelsOnOpening(void);
void CreatePlayerPanelsForTeamStep(void);
void CreatePlayerPanelsForCoStep(void);
void RemovePlayerPanels(void);

/* versus/versus_setup_screen.c */
void UpdateSetupSlidingSign(struct Task *task);
void InitSetupSlidingSignExit(struct Task *task);
void UpdateSetupSlidingSignExit(struct Task *task);
void CreateSetupSlidingSign(void);
void EndSetupSlidingSign(void);
void DrawSetupCornerSprite(void);
void InitVersusSetup(void);
void ConvertRulesToChoices(void);
void ConvertChoicesToRules(void);
void ScrollSetupBackground(void);
void DoNothingAtVersusSetupStart(void);
void OpenVersusSetupScreen(void);

/* versus/versus_player_setup.c */
void MoveSetupCursor(s32 count);
void TogglePlayerController(void);
void ChangePlayerCo(s32 player, u16 keys, u8 playSound);
void UpdateLinkPlayersCo(void);
void UpdateSelectedPlayerPanel(void);
void DrawPlayerPanelSelection(void);
void StartPlayerPanelExitDown(struct Task *task);
void StartPlayerPanelExitUp(struct Task *task);
void UpdateCoStep(void);
void DrawTeamCursor(void);
void ChangePlayerTeam(u16 keys, s32 player, u8 playSound);
void StartPlayerPanelReturnToCoStep(struct Task *task);
void StartPlayerSignExit(struct Task *task);
void UpdateTeamStep(void);
void UpdatePlayerSetupStep(void);
void InitReadyMark(struct Task *task);
void DrawReadyMark(struct Task *task);
void UpdateReadyMarkAppearing(struct Task *task);
void UpdateReadyMarkDisappearing(struct Task *task);
void CreateReadyMark(s32 player, s32 x, s32 y);

/* versus/versus_setup_2.c */
void CancelReadyMark(u32 player);
void HandleCoChoiceConfirmation(void);
void HandleTeamChoiceConfirmation(void);
void StartSetupStepTransition(struct Task *task);
void UpdateCoSelectionEndTransition(struct Task *task);
void UpdateTeamSelectionEndTransition(struct Task *task);
void UpdateTeamSelection(void);
void UpdateCoSelection(void);
void UpdatePlayerSetupStep_VersusSetup(void);
void UpdatePlayerSetup(void);
void DrawRuleChoiceArrows(s32 rule);
void MoveRuleCursor(void);
void ChangeRuleChoice(struct Task *task);
void MarkSelectedRule(void);
void UpdateRulesScreen(void);
void UpdateVersusSetupColors(void);
void UpdateVersusSetupHelpText(void);
void UpdateVersusSetup(void);
void CloseVersusSetup(void);
void FinishVersusSetup(void);
void StartVersusSetup(void);
void StartCancelledVersusSetup(void);
bool8 IsVersusSetupActive(void);

/* versus/rank_text.c */
void UpdateRankTextIntro(struct Task *task);
void ShowRankTextForScore(s16 score);
void SetRankTextFollowupTimer(struct Task *task);

/* versus/rules_screen.c */
void DrawUpArrow_RulesScreen(s32 x, s32 y);
void DrawDownArrow_RulesScreen(s32 x, s32 y);
void DrawSelectionCorners(s32 x, s32 y, s32 width, s32 height);
void DrawRuleItem_RulesScreen(struct HorizontalRuleItemTask *item);
void BeginRuleItemSlideOut(void);
void SlideOutRuleItem(struct HorizontalRuleItemTask *item);
void BeginRuleItemSlideIn(struct HorizontalRuleItemTask *item);
void SlideInRuleItem(struct HorizontalRuleItemTask *item);
void CreateRuleItems_RulesScreen(void);
void DismissRuleItems(void);
void UpdateTeamIcon(struct TeamIconTask *icon);
void DrawPlayerPanel_RulesScreen(struct RulesPlayerPanelTask *panel);
void BeginPlayerPanelSlideOut(void);
void SlideOutPlayerPanel(struct RulesPlayerPanelTask *panel);
void BeginPlayerPanelSlideIn(struct RulesPlayerPanelTask *panel);
void SlideInPlayerPanel(struct RulesPlayerPanelTask *panel);
void CreatePlayerPanels(void);
void DismissPlayerPanels(void);
void UpdateRulesPageLabel(struct RulesPageLabelTask *panel);
void BeginRulesPageLabelSlideOut(struct RulesPageLabelTask *panel);
void SlideOutRulesPageLabel(struct RulesPageLabelTask *panel);
void CreateRulesPageLabel(void);
void DismissRulesPageLabel(void);
void InitRulesScreenState(void);
void ConvertRulesToChoices_RulesScreen(void);
void ScrollRulesBackground(void);
void InitRulesScreen(void);
void MovePlayerSetupCursor(void);
void DrawPlayerSetupCursor(void);
void ChangePlayerCoChoice(void);
void ChangePlayerTeamChoice(void);
void ChangePlayerSetupChoice(void);
void UpdatePlayerSetupPage(void);
void DrawRuleValueArrows(s32 rule);
void MoveRuleCursor_RulesScreen(void);
void ChangeRuleValue(struct Task *task);
void MarkSelectedRule_RulesScreen(void);
void UpdateRulesPage(void);
void PulseRulesCursorColor(void);
void UpdateRuleDescription(void);
void UpdateRulesScreen_RulesScreen(void);
void CloseRulesScreen(void);
void EndRulesScreenTitle(void);
void StartRulesScreen(void);
void StartRulesScreenViewOnly(void);
bool8 IsRulesScreenOpen(void);

#endif /* VERSUS_H */
