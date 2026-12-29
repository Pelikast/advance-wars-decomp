/*
 * Floating-point trigonometry: sine and cosine computed by reducing the angle to the nearest
 * multiple of pi and evaluating a Taylor series, plus the absolute value.
 */

#include "lib.h"

#define MATH_PI      3.14159265358979323846
#define MATH_EPSILON 1.1920929e-7

/* Coefficients of the alternating Taylor terms of sin(x), from x^3 to x^17. */
#define SIN_COEFF_3  (-1.666666666667e-1)
#define SIN_COEFF_5  (8.333333333333e-3)
#define SIN_COEFF_7  (-1.984126984127e-4)
#define SIN_COEFF_9  (2.755731922399e-6)
#define SIN_COEFF_11 (-2.505210838544e-8)
#define SIN_COEFF_13 (1.605904383682e-10)
#define SIN_COEFF_15 (-7.647163731820e-13)
#define SIN_COEFF_17 (2.811457254346e-15)

/* Coefficients of the alternating Taylor terms of cos(x), from x^4 to x^16. */
#define COS_COEFF_4  (4.166666666667e-2)
#define COS_COEFF_6  (-1.388888888889e-3)
#define COS_COEFF_8  (2.480158730159e-5)
#define COS_COEFF_10 (-2.755731922399e-7)
#define COS_COEFF_12 (2.087675698787e-9)
#define COS_COEFF_14 (-1.147074559773e-11)
#define COS_COEFF_16 (4.779477332387e-14)

/* Returns the sine of an angle in radians, computed with a polynomial series. */
f32 CalcSinRadians(f32 x)
{
    s32 halfTurns;
    f32 square;

    halfTurns = (s32)(x / MATH_PI + (x >= 0.0f ? 0.5 : -0.5));
    x = x - halfTurns * MATH_PI;
    if (GetAbsoluteFloat(x) > MATH_EPSILON)
    {
        square = x * x;
        x += x
             * (f32)(square
                     * (SIN_COEFF_3
                        + square
                              * (SIN_COEFF_5
                                 + square
                                       * (SIN_COEFF_7
                                          + square
                                                * (SIN_COEFF_9
                                                   + square
                                                         * (SIN_COEFF_11
                                                            + square
                                                                  * (SIN_COEFF_13
                                                                     + square
                                                                           * (SIN_COEFF_15
                                                                              + square * SIN_COEFF_17))))))));
    }
    if (halfTurns & 1)
        return -x;
    return x;
}

/* Returns the cosine of an angle in radians, computed with a polynomial series. */
f32 CalcCosRadians(f32 x)
{
    s32 halfTurns;
    f32 y;
    f32 seriesTail;

    halfTurns = x / MATH_PI + (x >= 0.0f ? 0.5 : -0.5);
    x = x - halfTurns * MATH_PI;
    y = x * x;
    seriesTail =
        y * y
        * (COS_COEFF_4
           + y
                 * (COS_COEFF_6
                    + y
                          * (COS_COEFF_8
                             + y
                                   * (COS_COEFF_10
                                      + y * (COS_COEFF_12 + y * (COS_COEFF_14 + y * COS_COEFF_16))))));
    x = 1.0 - y * 0.5f + seriesTail;
    if (halfTurns & 1)
        return -x;
    return x;
}

/* Returns the absolute value of a floating-point number. */
f32 GetAbsoluteFloat(f32 number)
{
    if (number < 0.0f)
        return -number;
    return number;
}
