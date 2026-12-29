/*
 * Event scripts and dialogue tasks: the ten event slots, their per-frame update, the action
 * rules that forbid actions or send them to a script, and the tasks that wait for a dialogue
 * button or a Yes/No answer.
 */

#include "system.h"
#include "text.h"
#include "unit.h"
#include "battle.h"
#include "menu.h"
#include "campaign.h"
#include "save.h"
#include "sound.h"

#define ACTION_RULE_FORBIDDEN 1
#define ACTION_RULE_SCRIPT    2
#define ACTION_RULE_END       0xFF

#define ACTION_KEY_MASKS_END 0xFFFF

#define UNIT_LIST_SET_OWNER 0xFE
#define UNIT_LIST_END       0xFF

/*
 * gCoData seen from the only field used here, the list of the unit types a CO starts with. Each
 * entry runs from this field to the same field of the next CO; needed to match.
 */
struct CoStartingUnits
{
    u8 filler00[0x1C];
    struct
    {
        u8 *unitTypes;
        u8 filler04[sizeof(struct CoData) - 4];
    } byCo[1];
};

/* Entry of a list of units to create, ended by UNIT_LIST_END. */
struct UnitListEntry
{
    u8 x; /* or UNIT_LIST_SET_OWNER, UNIT_LIST_END */
    u8 y; /* the new owner after UNIT_LIST_SET_OWNER */
    u8 type;
    u8 flags;
    u8 hp;
    u8 ammo; /* or FULL_AMMO */
    u8 fuel;
    u8 filler07[3];
    u8 aiRole; /* copied to aiRole of the unit */
    u8 filler0B;
};

extern u16 gActionKeyMasks[];
extern u8 gCoDialogueScript;
extern u16 (*gEventCommandFunctions[])(s16);
extern u8 gYesNoText;

#define MAX_ACTION_RULES 16 /* entries in gActionRules, the last is always the end marker */

#define MAX_AMMO       15 /* largest value of the field, then lowered to the unit type's maximum */
#define FULL_AMMO      99 /* ammo value in a unit list meaning "fill to the maximum" */
#define FULL_HP        100
#define FULL_FUEL      99
#define UNITS_PER_ARMY 64

#define STARTING_UNIT_GROUPS 8 /* lists of positions of a player, and lists of unit types of a CO */
#define POSITION_LIST_END    0xFF
#define UNIT_TYPE_LIST_END   0

#define MOVE_PATH_STOPPED 10   /* movement step meaning the unit was stopped by an enemy */
#define MOVE_PATH_END     4    /* movement step ending the path */
#define MOVE_PATH_NEG_END (-1) /* negative form of the end, never equal to an unsigned step */

#define MAX_EVENTS 10
#define NO_EVENT   (-1) /* event index when none is found */

#define DIALOGUE_TILEMAP_ADDRESS        0x06006000 /* video memory */
#define DIALOGUE_WINDOW_TILEMAP_ADDRESS 0x06006800
#define DIALOGUE_TILEMAP_SIZE           0x400

#define TILEMAP_WIDTH 32

/* Tilemap cells of the Yes/No question; the cursor is two tiles high */
#define TILE_NO_CURSOR     0x174
#define TILE_CURSOR_TOP    0xA1CA
#define TILE_CURSOR_BOTTOM 0xA1CB
#define ANSWER_SPACING     4 /* columns between Yes and No */

#define ANSWER_YES 0
#define ANSWER_NO  1

/*
 * Resets the event system: action rules, running events, event flags and key override, then
 * restores the default dialogue settings and clears the dialogue window.
 */
void InitEvents(void)
{
    s16 i;
    s16 j;

    ResetActionRules(0);
    ClearUnitMoveEndFunction();
    for (i = 0; i < MAX_EVENTS; i++)
        gActiveEvents[i].script = NULL;
    for (j = 0; j < 10; j++)
        gEventTriggered[j] = 0;
    gEventKeys = 0;
    gEventKeyOverride = 0;
    ResumeEvents();
    ClearDialogueTilemap();
    ResetDialogueWindowTilemap();
    gDialogueSettings.paletteNumber = 8;
    gDialogueSettings.portraitCo = 0;
    gDialogueSettings.portraitPicture = 0;
    CopyMemory((s32)gDialogueTilemapBuffer, DIALOGUE_TILEMAP_ADDRESS, DIALOGUE_TILEMAP_SIZE);
    CopyMemory((s32)gDialogueWindowTilemapBuffer, DIALOGUE_WINDOW_TILEMAP_ADDRESS, DIALOGUE_TILEMAP_SIZE);
}

/* Returns 1 if at least one of the ten event places is running a script, otherwise 0. */
u8 IsAnyEventActive(void)
{
    s16 i;

    for (i = 0; i < MAX_EVENTS; i++)
    {
        if (gActiveEvents[i].script != NULL)
            return 1;
    }
    return 0;
}

/*
 * Returns the index of the event started with the given script, or NO_EVENT if there is none;
 * with a null script it finds a free place.
 */
s16 FindEventByScript(void *script)
{
    s16 i;

    for (i = 0; i < MAX_EVENTS; i++)
    {
        if (gActiveEvents[i].script == script)
            return i;
    }
    return NO_EVENT;
}

/*
 * Frees the event at the given address by clearing its script pointer; no caller is known.
 */
void ClearEvent(struct Event *event)
{
    event->script = 0;
}

/* Ends the event of the given index by marking its place as free. */
void EndEvent(s16 eventIndex)
{
    gActiveEvents[eventIndex].script = 0;
}

/* Ends the first event started with the given script and returns its index, or NO_EVENT. */
s32 EndEventByScript(u32 script)
{
    s16 i;

    for (i = 0; i < MAX_EVENTS; i++)
    {
        if ((u32)gActiveEvents[i].script == script)
        {
            EndEvent(i);
            return i;
        }
    }
    return NO_EVENT;
}

/*
 * Starts an event script in a free place and returns the address of its entry, or null if
 * all ten places are used; also restores the standard dialogue window frame.
 */
struct Event *StartEvent(s32 script)
{
    s16 eventIndex;

    ClearDialogueWindowDrawFunction();
    if ((eventIndex = FindEventByScript(NULL)) == NO_EVENT)
        return NULL;
    gActiveEvents[eventIndex].script = (void *)script;
    gActiveEvents[eventIndex].waitFunction = NULL;
    gActiveEvents[eventIndex].command = (void *)script;
    gActiveEvents[eventIndex].delay = 0;
    return &gActiveEvents[eventIndex];
}

/*
 * Runs the commands of the event until one asks to wait; does nothing while the event's delay
 * counter or per-frame function is active.
 */
void RunEventCommands(s16 eventIndex)
{
    u16 (*commandFunction)(s16);

    if (gActiveEvents[eventIndex].script != 0)
    {
        if (gActiveEvents[eventIndex].delay != 0)
        {
            gActiveEvents[eventIndex].delay--;
            if (gActiveEvents[eventIndex].delay != 0)
                return;
        }
        if (gActiveEvents[eventIndex].waitFunction != 0)
            return;
        if (gActiveEvents[eventIndex].script == 0)
            return;
        if (gActiveEvents[eventIndex].command == 0)
            return;
        do
        {
            commandFunction =
                gEventCommandFunctions[((struct EventCommand *)gActiveEvents[eventIndex].command)
                                           ->commandNumber];
        } while (commandFunction(eventIndex) != 0);
    }
}

/* Removes from the key state every key whose action rule is ACTION_RULE_FORBIDDEN. */
void RemoveForbiddenKeys(void)
{
    s16 i;
    struct KeyState *keyState;
    u32 mask;

    for (i = 0; gActionKeyMasks[i] != ACTION_KEY_MASKS_END; i += 2)
    {
        if (GetActionRule((u8)gActionKeyMasks[i]) == ACTION_RULE_FORBIDDEN)
        {
            keyState = gKeyState;
            mask = ~gActionKeyMasks[i + 1];
            keyState->repeated = mask & keyState->repeated;
            keyState->pressed = mask & keyState->pressed;
            keyState->held = mask & keyState->held;
            keyState->previousHeld = mask & keyState->previousHeld;
        }
    }
}

/*
 * Each frame, unless events are paused, runs the per-frame function and commands of every active
 * event, removes forbidden keys and, if the key override is on, replaces the player's keys with
 * those chosen by the event.
 */
void UpdateEvents(void)
{
    s16 i;

    if (AreEventsPaused() == 0)
    {
        gEventKeys = 0;
        for (i = 0; i < MAX_EVENTS; i++)
        {
            if (gActiveEvents[i].script != 0)
            {
                if (gActiveEvents[i].waitFunction != 0)
                    gActiveEvents[i].waitFunction(&gActiveEvents[i]);
                RunEventCommands(i);
            }
        }
        RemoveForbiddenKeys();
        if (gEventKeyOverride != 0)
        {
            struct KeyState *keyState = gKeyState;
            u16 keys = gEventKeys;

            keyState->repeated = keys;
            keyState->pressed = keys;
            keyState->held = keys;
            keyState->previousHeld = keys;
            gBattleKeysPressed = 0;
            gBattleKeysHeld = 0;
        }
    }
}

/*
 * Text task function: waits for A or Start, then clears the dialogue text and continues; Start
 * also skips the following texts when that is allowed.
 */
void WaitDialogueButton(struct YesNoChoiceTask *task)
{
    if ((KEY_A | KEY_START) & gKeyState->unfilteredPressed)
    {
        if ((u8)IsTextSkipAllowed() && (KEY_START & gKeyState->unfilteredPressed))
            gTextSkipState = 1;
        ClearDialogueTextArea(task->unk28);
        task->updateTilemap();
        task->updateFunction = 0;
    }
}

/* Ends the running text tasks if the player has chosen to skip the text. */
void EndTextIfSkipped(void)
{
    if (gTextSkipState == 1)
        EndTextTasks();
}

/*
 * Erases the cursor in front of both answers of the Yes/No question, draws it in front of the
 * selected one and calls the task's screen refresh function.
 */
void DrawYesNoCursor(struct YesNoChoiceTask *task)
{
    u16 *tilemap = task->tilemap;

    tilemap[ANSWER_YES * ANSWER_SPACING] = TILE_NO_CURSOR;
    tilemap[ANSWER_YES * ANSWER_SPACING + TILEMAP_WIDTH] = TILE_NO_CURSOR;
    tilemap[ANSWER_NO * ANSWER_SPACING] = TILE_NO_CURSOR;
    tilemap[ANSWER_NO * ANSWER_SPACING + TILEMAP_WIDTH] = TILE_NO_CURSOR;
    tilemap[task->selectedAnswer * ANSWER_SPACING] = TILE_CURSOR_TOP;
    tilemap[task->selectedAnswer * ANSWER_SPACING + TILEMAP_WIDTH] = TILE_CURSOR_BOTTOM;
    task->updateTilemap();
}

/* Draws the words Yes and No in the dialogue window, with the cursor on the current answer. */
void DrawYesNoChoice(struct YesNoChoiceTask *task)
{
    DrawTextImmediately(0, 0, task->tilemap, &gYesNoText, (s32)(u16)(gDialogueSettings.paletteNumber << 0xC),
                        0);
    DrawYesNoCursor(task);
}

/*
 * Moves the cursor between Yes (0) and No (1) with Left and Right; B also selects No, and A
 * stores the answer, clears the text and continues the task.
 */
void UpdateYesNoChoice(struct YesNoChoiceTask *task)
{
    s16 currentAnswer = task->selectedAnswer;

    if (currentAnswer != ANSWER_YES)
    {
        if (currentAnswer == ANSWER_NO && (KEY_LEFT & gKeyState->unfilteredPressed))
        {
            task->selectedAnswer = ANSWER_YES;
            DrawYesNoCursor(task);
            PlaySoundEffect(SOUND_CURSOR);
            return;
        }
    }
    else if ((KEY_RIGHT | KEY_B) & gKeyState->unfilteredPressed)
    {
        task->selectedAnswer = ANSWER_NO;
        DrawYesNoCursor(task);
        PlaySoundEffect(SOUND_CURSOR);
        return;
    }
    if (KEY_A & gKeyState->unfilteredPressed)
    {
        gDialogueAnswer = (u16)task->selectedAnswer;
        ClearDialogueTextArea(task->unk28);
        task->updateTilemap();
        ClearTaskUpdateFunction(gCurrentTask);
        PlaySoundEffect(SOUND_CONFIRM);
    }
}

/*
 * Returns the address after the given number of lists, each ended by the byte terminator, whose
 * entries are stride bytes apart.
 */
u8 *SkipLists(u8 *list, u32 terminator, s8 listCount, s32 stride)
{
    u8 *cursor = list;
    u8 endByte = terminator;
    u8 count = listCount;
    u8 step = stride;
    u8 i;

    for (i = 0; i < count; i++)
    {
        while (*cursor != endByte)
            cursor += step;
        cursor++;
    }
    return cursor;
}

/*
 * Creates the starting units of every player, with full HP, fuel and ammo. The map gives eight
 * lists of positions for each player, and the player's CO the types of the units placed there.
 */
void CreateCoStartingUnits(void)
{
    u8 *position;
    u8 *unitType;
    struct Unit *unit;
    struct CoStartingUnits *startingUnits;
    u8 player, group, skippedGroup;
    u8 savedPlayer;
    s32 unitBase;

    if (gMapInfos[gGameState.mapNumber].openingData == NULL)
        return;
    savedPlayer = gActivePlayer;
    position = gMapInfos[gGameState.mapNumber].openingData;
    for (player = 1; player <= gMapInfos[gGameState.mapNumber].playerCount; player++)
    {
        if (gPlayers[player].controller == CONTROLLER_NONE)
        {
            position = SkipLists(position, POSITION_LIST_END, STARTING_UNIT_GROUPS, 2);
            continue;
        }
        gActivePlayer = player;
        gActiveArmyUnitBase = unitBase = (gActivePlayer - 1) * UNITS_PER_ARMY;
        startingUnits = (struct CoStartingUnits *)gCoData;
        unitType = startingUnits->byCo[gGameState.coPowerRule ? gPlayers[player].co : DEFAULT_CO].unitTypes;
        /* The low byte of the first field is the number of sets of groups to skip. */
        for (group = *(u8 *)&gMapInfos[gGameState.mapNumber].fieldTrainingName; group != 0; group--)
        {
            for (skippedGroup = 0; skippedGroup < STARTING_UNIT_GROUPS; skippedGroup++)
            {
                while (*unitType++ != UNIT_TYPE_LIST_END)
                    ;
            }
        }
        for (group = 0; group < STARTING_UNIT_GROUPS; group++)
        {
            while (1)
            {
                if (*position == POSITION_LIST_END)
                {
                    unitType = SkipLists(unitType, UNIT_TYPE_LIST_END, 1, 1);
                    position++;
                    break;
                }
                if (*unitType == UNIT_TYPE_LIST_END)
                {
                    position = SkipLists(position, POSITION_LIST_END, 1, 2);
                    unitType++;
                    break;
                }
                unit = (struct Unit *)CreateUnit(position[0], position[1], *unitType);
                if (unit == NULL)
                    break;
                unit->hp = FULL_HP;
                unit->fuel = FULL_FUEL;
                unit->ammo = MAX_AMMO;
                unit->flags = 0;
                unit->unk09Bit0 = 0;
                unit->unk09Bit1 = 0;
                unit->unk09Bit2 = 0;
                unit->unk09Bit4 = 0;
                unit->aiReservedPlaces = 0;
                unit->aiRoll = 0;
                switch (*unitType)
                {
                case UNIT_INFANTRY:
                case UNIT_MECH:
                    unit->aiRole = 0;
                    break;
                default:
                    unit->aiRole = 4;
                    break;
                }
                if (unit->fuel > gUnitStats[unit->type].maxFuel)
                    unit->fuel = gUnitStats[unit->type].maxFuel;
                if (unit->ammo > gUnitStats[unit->type].maxAmmo)
                    unit->ammo = gUnitStats[unit->type].maxAmmo;
                position += 2;
                unitType++;
            }
        }
    }
    RefreshMapUnits();
    gActivePlayer = savedPlayer;
    gActiveArmyUnitBase = unitBase = (gActivePlayer - 1) * UNITS_PER_ARMY;
}

/*
 * Creates the units of a list. An entry starting with UNIT_LIST_SET_OWNER changes the owner of
 * the next units and UNIT_LIST_END ends the list.
 */
void CreateUnitsFromList(struct UnitListEntry *entries)
{
    struct Unit *unit;
    u16 savedPlayer = gActivePlayer;

    for (; entries->x != UNIT_LIST_END; entries++)
    {
        if (entries->x == UNIT_LIST_SET_OWNER)
        {
            gActivePlayer = entries->y;
            gActiveArmyUnitBase = (gActivePlayer - 1) * UNITS_PER_ARMY;
            continue;
        }
        unit = (struct Unit *)CreateUnit(entries->x, entries->y, entries->type);
        if (unit == NULL)
            break;
        unit->hp = entries->hp;
        unit->fuel = entries->fuel;
        if (entries->ammo == FULL_AMMO)
            unit->ammo = MAX_AMMO;
        else
            unit->ammo = entries->ammo;
        unit->flags = entries->flags;
        unit->unk09Bit0 = 0;
        unit->unk09Bit1 = 0;
        unit->unk09Bit2 = 0;
        unit->unk09Bit4 = 0;
        unit->aiReservedPlaces = 0;
        unit->aiRoll = 0;
        unit->aiRole = entries->aiRole;
        if (unit->fuel > gUnitStats[unit->type].maxFuel)
            unit->fuel = gUnitStats[unit->type].maxFuel;
        if (unit->ammo > gUnitStats[unit->type].maxAmmo)
            unit->ammo = gUnitStats[unit->type].maxAmmo;
    }
    RefreshMapUnits();
    gActivePlayer = savedPlayer;
    gActiveArmyUnitBase = (gActivePlayer - 1) * UNITS_PER_ARMY;
}

/*
 * Empties the list of action rules and sets the default rule to defaultRule, used for every
 * action not in the list.
 */
void ResetActionRules(s8 defaultRule)
{
    gActionRules[0].rule = ACTION_RULE_END;
    gDefaultActionRule = defaultRule;
}

/*
 * Adds or replaces the rule of an action, with the script to run for ACTION_RULE_SCRIPT; stops
 * the game if the list grows past 15 entries.
 */
void SetActionRule(u8 rule, u8 action, s32 script)
{
    s32 i;

    for (i = 0; gActionRules[i].rule != ACTION_RULE_END; i++)
    {
        if (gActionRules[i].action == action)
            break;
    }
    if (gActionRules[i].rule == ACTION_RULE_END)
        gActionRules[i + 1].rule = ACTION_RULE_END;
    gActionRules[i].rule = rule;
    gActionRules[i].action = action;
    gActionRules[i].script = (struct EventCommand *)script;
    if (i >= MAX_ACTION_RULES - 1)
    {
        while (1)
            ;
    }
}

/* Gives the same rule to every action in the list, which ends with ACTION_RULE_END. */
void SetActionRules(u8 rule, u8 *actions)
{
    u8 count;

    /* The number of rules is counted but never used. */
    for (count = 0; gActionRules[count].rule != ACTION_RULE_END; count++)
        ;
    while (*actions != ACTION_RULE_END)
        SetActionRule(rule, *actions++, 0);
}

/*
 * Returns the rule of an action (a key or menu item, for example), or the default rule if the
 * action is not in the list.
 */
u8 GetActionRule(u8 action)
{
    u8 i;

    for (i = 0; gActionRules[i].rule != ACTION_RULE_END; i++)
    {
        if (gActionRules[i].action == action)
            return gActionRules[i].rule;
    }
    return gDefaultActionRule;
}

/*
 * Returns the rule of an action: 0 for action 0, ACTION_RULE_END if it is not in the list. For
 * ACTION_RULE_SCRIPT, also sends the first event to the script linked to the action and turns on
 * the key override.
 */
u8 ApplyActionRule(u8 action)
{
    u8 i;
    u8 rule;

    if (action == 0)
        return 0;
    for (i = 0; gActionRules[i].rule != ACTION_RULE_END; i++)
    {
        if (gActionRules[i].action == action)
            break;
    }
    if (i < MAX_ACTION_RULES - 1)
        rule = gActionRules[i].rule;
    else
        rule = gDefaultActionRule;
    if (rule == ACTION_RULE_SCRIPT)
    {
        if (gActionRules[i].script != NULL)
            gActiveEvents[0].command = gActionRules[i].script;
        EnableEventKeyOverride();
    }
    return rule;
}

/*
 * Starts the common dialogue script with the given text, the portrait of a CO and a picture,
 * and holds up normal play on the map.
 */
void StartCoDialogue(s32 text, s32 portraitCo, s32 portraitPicture)
{
    gDialogueSettings.portraitCo = portraitCo;
    gDialogueSettings.portraitPicture = portraitPicture;
    LockMapInput();
    StartEvent((s32)&gCoDialogueScript)->text = (u8 *)text;
}

/* Returns 1 if the common CO dialogue script is running, otherwise 0. */
u32 IsCoDialogueActive(void)
{
    return FindEventByScript(&gCoDialogueScript) != NO_EVENT;
}

/* Gives battles their normal random luck. */
void DisableFixedLuck(void)
{
    gGameState.fixedLuck = 0;
}

/* Replaces the random luck of battles by a fixed value, so that their result is known. */
void EnableFixedLuck(void)
{
    gGameState.fixedLuck = 1;
}

/* Allows CO Powers. */
void AllowCoPowers(void)
{
    gGameState.coPowersEnabled = 1;
}

/* Forbids CO Powers. */
void ForbidCoPowers(void)
{
    gGameState.coPowersEnabled = 0;
}

/* Sets the given function as the one that draws the dialogue window instead of the standard frame. */
void SetDialogueWindowDrawFunction(s32 function)
{
    gDialogueWindowDrawFunction = function;
}

/* Removes the special dialogue window drawing function, so that the standard frame is used. */
void ClearDialogueWindowDrawFunction(void)
{
    gDialogueWindowDrawFunction = 0;
}

/* Sets the given function as the one to call when a unit finishes its move. */
void SetUnitMoveEndFunction(s32 function)
{
    gUnitMoveEndFunction = function;
}

/* Removes the function called when a unit finishes its move and releases one lock on map input. */
void ClearUnitMoveEndFunction(void)
{
    gUnitMoveEndFunction = 0;
    UnlockMapInput();
}

/*
 * After a unit's move, unless the active player is the computer, calls the function set for
 * this moment, if any, and locks map input if it returns a nonzero value.
 */
void CallUnitMoveEndFunction(void)
{
    if (gPlayers[gActivePlayer].controller != CONTROLLER_COMPUTER && gUnitMoveEndFunction != 0
        && ((u8 (*)(void))gUnitMoveEndFunction)() != 0)
    {
        LockMapInput();
    }
}

/*
 * Returns 1 if the list of movement steps contains the step for an enemy stopping the path
 * before its end, otherwise 0; no caller is known.
 */
s32 IsMovePathStoppedByEnemy(void)
{
    u8 *step = gMoveDirections;

    while (1)
    {
        switch (*step++)
        {
        case MOVE_PATH_STOPPED:
            return 1;
        case MOVE_PATH_END:
        case MOVE_PATH_NEG_END:
            return 0;
        }
    }
}
