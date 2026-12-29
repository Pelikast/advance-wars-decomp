/*
 * Random number generator: seeds and advances the global random state, and rolls a
 * percentage chance.
 */

#include "system.h"

#define ROLL_RANGE    10000U
#define PERCENT_SCALE 100

/* Sets the state of the random number generator. */
void SeedRandom(s32 seed)
{
    gRandomState = seed;
}

/* Advances the random number generator and returns its new state. */
u32 GetRandomNumber(void)
{
    u32 rn = (u32)gRandomState * 4 + 2;

    rn *= (u32)gRandomState * 4 + 3;
    gRandomState = rn >> 2;
    return gRandomState;
}

/* Returns 1 with the given percentage of chance, otherwise 0. */
s32 RollPercentChance(u16 percent)
{
    if ((u32)(GetRandomNumber() % ROLL_RANGE) < (u32)(percent * PERCENT_SCALE))
        return 1;
    return 0;
}
