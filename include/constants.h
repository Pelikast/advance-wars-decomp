#ifndef CONSTANTS_H
#define CONSTANTS_H

/* Names shared by all the files: unit and terrain types, flags, sounds, game modes. */

#include "gba.h"

#define TERRAIN_TYPE(cell) ((cell) & 0x1F)   /* cell = value of gMap->terrain */
#define TERRAIN_OWNER(cell) ((cell) & 0xE0)

#define UNIT_FLAG_ACTED 0x01     /* already used this turn */
#define UNIT_FLAG_HIDDEN 0x02    /* not drawn on the map */
#define UNIT_FLAG_CARRIED 0x08   /* on board a transport */
#define UNIT_FLAG_DIVED 0x20

#define DOMAIN_GROUND 0x07       /* domain of struct UnitStats */
#define DOMAIN_AIR 0x10
#define DOMAIN_SEA 0x20

#define GAME_MODE_FIELD_TRAINING 0
#define GAME_MODE_CAMPAIGN 1
#define GAME_MODE_WAR_ROOM 2
#define GAME_MODE_VERSUS 3

#define CONTROLLER_NONE 0        /* controllers of struct GameState */
#define CONTROLLER_HUMAN 1
#define CONTROLLER_COMPUTER 2

#define MENU_FULL_SCREEN 0       /* menuType */
#define MENU_ON_MAP 1
#define MENU_ITEMS_END 0xFF
#define MENU_ITEM_ENABLED 0      /* states of a menu item */
#define MENU_ITEM_HIDDEN 1
#define MENU_ITEM_GREYED_OUT 2

#define SOUND_CONFIRM 0x65
#define SOUND_CANCEL 0x66
#define SOUND_CURSOR 0x67
#define SOUND_ERROR 0x68

#define NO_TASK (-1)
#define SCREEN_WIDTH 240
#define SCREEN_HEIGHT 160

/* HP from 0 to 100 turned into the 0 to 10 shown on screen */
#define DISPLAYED_HP(hp) ((hp) != 0 ? Div((hp) - 1, 10) + 1 : 0)

/* Bonuses now given to a player by the CO; entry 1 of gCoData is used by everyone when CO Powers are off */
#define DEFAULT_CO 1
#define CO_EFFECTS(player) \
    gCoData[gGameState.coPowerRule ? gPlayers[player].co : DEFAULT_CO].effects[gPlayers[player].coPowerState]

/* gBattleSides[side][...]: what the battle animation knows of each side */
enum
{
    SIDE_ARMY,              /* 0 = first army; replaced by the number of the army graphics when the animation is prepared */
    SIDE_UNIT_TYPE,         /* unit number of the combat screen, from 0: index in gBattleUnitInfo */
    SIDE_WEAPON,            /* weapon number of the combat screen */
    SIDE_TERRAIN,           /* terrain type; the owner bits are removed when the animation is prepared */
    SIDE_CO,
    SIDE_HP,                /* 0 to 100, converted to 0 to 10 when the animation is prepared */
    SIDE_FINAL_HP,          /* after the attack, converted like SIDE_HP */
    SIDE_TERRAIN_DEFENSE,
    SIDE_FIELD_COUNT
};

/* gBattleUnitSpriteScripts[unit type][weapon][...] */
enum
{
    SPRITE_SCRIPT,          /* script of the task of the sprite */
    SPRITE_LOAD_TILES,      /* function that loads the tiles of a frame: side, figure, frame */
    SPRITE_CALLBACK,        /* function installed on the sprite task */
    SPRITE_FUNCTION_COUNT
};

/* unit types, names shown by the game */
enum
{
    UNIT_INFANTRY = 1,
    UNIT_MECH = 2,
    UNIT_MEDIUM_TANK = 3,
    UNIT_TANK = 5,
    UNIT_RECON = 6,
    UNIT_APC = 7,
    UNIT_ARTILLERY = 10,
    UNIT_ROCKETS = 11,
    UNIT_ANTI_AIR = 14,
    UNIT_MISSILES = 15,
    UNIT_FIGHTER = 16,
    UNIT_BOMBER = 17,
    UNIT_BATTLE_COPTER = 19,
    UNIT_TRANSPORT_COPTER = 20,
    UNIT_BATTLESHIP = 21,
    UNIT_CRUISER = 22,
    UNIT_LANDER = 23,
    UNIT_SUBMARINE = 24,
};

/* terrain types, names shown by the game */
enum
{
    TERRAIN_OUTSIDE = 0,
    TERRAIN_PLAIN = 1,
    TERRAIN_RIVER = 2,
    TERRAIN_MOUNTAIN = 3,
    TERRAIN_WOOD = 4,
    TERRAIN_ROAD = 5,
    TERRAIN_CITY = 6,
    TERRAIN_SEA = 7,
    TERRAIN_HQ = 8,
    TERRAIN_AIRPORT = 10,
    TERRAIN_PORT = 11,
    TERRAIN_BRIDGE = 12,
    TERRAIN_SHOAL = 13,
    TERRAIN_BASE = 14,
    TERRAIN_REEF = 19,
};

#endif /* CONSTANTS_H */
