/*
 * Key input: reads the buttons (active low), keeps the held, newly pressed and auto-repeated
 * key masks, and handles the delay and interval of key repeat.
 */

#include "system.h"

#define INPUT_KEY_MASK              0x3FF
#define KEY_REPEAT_DELAY_DEFAULT    20
#define KEY_REPEAT_INTERVAL_DEFAULT 6

extern u16 gHeldKeys;
extern u16 gNewKeys;
extern u16 gRepeatedKeys;
extern u16 gKeyRepeatTimer;
extern u16 gKeyRepeatDelay;
extern u16 gKeyRepeatInterval;

/* Sets the default key repeat timing (delay 20, interval 6) and clears all key states. */
void InitKeyInput(void)
{
    SetKeyRepeatTiming(KEY_REPEAT_DELAY_DEFAULT, KEY_REPEAT_INTERVAL_DEFAULT);
    gKeyRepeatTimer = gKeyRepeatDelay;
    gPreviousKeys = 0;
    gHeldKeys = 0;
    gNewKeys = 0;
    gRepeatedKeys = 0;
}

/*
 * Sets the delay before a held key starts repeating and the interval between repeats.
 */
void SetKeyRepeatTiming(s16 delay, s16 interval)
{
    gKeyRepeatDelay = delay;
    gKeyRepeatInterval = interval;
}

/* Reads the buttons and updates the held, newly pressed and auto-repeated key states. */
void ReadKeyInput(void)
{
    s32 keyInput;
    u32 repeatTimer;
    u16 keys;

    keyInput = INPUT_KEY_MASK ^ REG_KEYINPUT;
    gHeldKeys = keyInput;
    gNewKeys = keyInput & ~gPreviousKeys;
    *(u32 *)&gRepeatedKeys = *(u32 *)&gNewKeys; /* 32-bit copy, needed to match */
    keys = keyInput;
    if (keys != 0 && keys == gPreviousKeys)
    {
        repeatTimer = gKeyRepeatTimer - 1;
        gKeyRepeatTimer = repeatTimer;
        if ((u16)repeatTimer == 0) /* the repeat timer ran out */
        {
            *(u32 *)&gRepeatedKeys = *(u32 *)&gHeldKeys; /* 32-bit copy, needed to match */
            gKeyRepeatTimer = gKeyRepeatInterval;
        }
    }
    else
    {
        gKeyRepeatTimer = gKeyRepeatDelay;
    }
    gPreviousKeys = keyInput;
}
