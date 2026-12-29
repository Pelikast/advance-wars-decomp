/*
 * Trigonometry for the map and menus: sine and cosine of an angle in whole degrees,
 * returned as fixed-point numbers where 0x4000 is 1.0.
 */

#include "system.h"

#define FULL_TURN    360
#define HALF_TURN    180
#define QUARTER_TURN 90

/* Sine of whole degrees from 0 to 90, in fixed point where 0x4000 is 1.0. */
extern const s16 gSineTable[];

/*
 * Returns the sine of an angle in whole degrees (any value) as a fixed-point number where 0x4000
 * is 1.0. The angle is normalized to 0..359, then folded into the first quadrant for the table.
 */
s16 GetSin(s32 degrees)
{
    s32 fullCircleAngle;

    while (degrees < 0)
        degrees += FULL_TURN;
    while (degrees >= FULL_TURN)
        degrees -= FULL_TURN;
    fullCircleAngle = degrees;
    if (degrees >= HALF_TURN)
        degrees -= HALF_TURN;
    if (degrees > QUARTER_TURN)
        degrees = HALF_TURN - degrees;
    if (fullCircleAngle >= HALF_TURN)
        return -gSineTable[degrees];
    return gSineTable[degrees];
}

/* Returns the cosine of an angle in whole degrees as a fixed-point number where 0x4000 is 1.0. */
s16 GetCos(s32 angle)
{
    return GetSin(angle + QUARTER_TURN);
}
