/*
 * Reading of the keys: turns the state of the buttons into held, newly pressed and auto-repeated keys.
 */

#include "system.h"
#include "menu.h"
#include "versus.h"
#include "link.h"

#define HORIZONTAL_KEYS (KEY_LEFT | KEY_RIGHT)
#define VERTICAL_KEYS   (KEY_UP | KEY_DOWN)
#define ALL_KEYS        0x3FF

/* Auto-repeat times, in updates of the key state. */
#define KEY_REPEAT_DELAY    10
#define KEY_REPEAT_INTERVAL 4

/* The key states of the four linked players come just before the main one in memory. */
#define LINK_PLAYER_COUNT 4
#define KEY_STATE_COUNT   (LINK_PLAYER_COUNT + 1)

extern struct KeyState gMainKeyState;
extern s32 gKeyRepeatDelay2;
extern s32 gKeyRepeatInterval2;

/* Clears the key states of the linked players and the main one, sets the auto-repeat times and selects
 * the main key state. */
void InitKeyStates(void)
{
    s16 i;

    gKeyRepeatDelay2 = KEY_REPEAT_DELAY;
    gKeyRepeatInterval2 = KEY_REPEAT_INTERVAL;

    for (i = 0; i < KEY_STATE_COUNT; i++)
    {
        /* counted back from the main key state: needed to match */
        struct KeyState *keyState = &(&gMainKeyState - LINK_PLAYER_COUNT)[i];

        keyState->previousHeld = 0;
        keyState->held = 0;
        keyState->pressed = 0;
        keyState->repeatTimer = 0;
        keyState->repeated = 0;
        keyState->unfilteredPreviousHeld = 0;
        keyState->unfilteredHeld = 0;
        keyState->unfilteredPressed = 0;
        keyState->unfilteredRepeated = 0;
    }

    gKeyState = &gMainKeyState;
}

/* Updates a key state from the keys that are down now: held, newly pressed, auto-repeated and previous
 * keys. Opposite directions pressed together are ignored. */
void UpdateKeyState(struct KeyState *keyState, s16 keys)
{
    u16 heldKeys;

    if ((keys & HORIZONTAL_KEYS) == HORIZONTAL_KEYS)
    {
        keys ^= HORIZONTAL_KEYS;
    }
    if ((keys & VERTICAL_KEYS) == VERTICAL_KEYS)
    {
        keys ^= VERTICAL_KEYS;
    }

    keyState->unfilteredPreviousHeld = keyState->unfilteredHeld;
    keyState->unfilteredHeld = keys;
    keyState->unfilteredRepeated = (u16)keys & ~keyState->unfilteredPreviousHeld;
    keyState->unfilteredPressed = keyState->unfilteredRepeated;

    /* The auto-repeat only runs while exactly the same keys stay down. */
    heldKeys = keys;
    if (heldKeys != 0 && heldKeys == (u16)keyState->unfilteredPreviousHeld)
    {
        if (--keyState->repeatTimer == 0)
        {
            keyState->unfilteredRepeated = keys;
            keyState->repeatTimer = gKeyRepeatInterval2;
        }
    }
    else
    {
        keyState->repeatTimer = gKeyRepeatDelay2;
    }

    keyState->held = keyState->unfilteredHeld;
    keyState->pressed = keyState->unfilteredPressed;
    keyState->repeated = keyState->unfilteredRepeated;
    keyState->previousHeld = keyState->unfilteredPreviousHeld;
}

/* Reads the buttons, or the combined keys of all linked consoles when link key sharing is active, and
 * updates the main key state. */
void ReadKeys(void)
{
    u16 keys;

    if (gGameState.linkPlay != 0 && ((u8 (*)(void))IsLinkKeySyncActive)() == 1)
    {
        keys = ReadLinkKeys();
        UpdateLinkPlayerKeyStates();
    }
    else
    {
        keys = ALL_KEYS & ~REG_KEYINPUT;
    }
    UpdateKeyState(&gMainKeyState, keys);
}

/* Removes B, Select and Start from the held, auto-repeated and newly pressed keys of a key state. */
void IgnoreBSelectStartKeys(u16 *keys)
{
    s32 mask = ~(KEY_B | KEY_SELECT | KEY_START);

    keys[2] = mask & keys[2];
    keys[1] = mask & keys[1];
    keys[0] = mask & keys[0];
}
