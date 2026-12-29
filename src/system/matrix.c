/*
 * 3D transformation matrices used by the rotating ring of digits: vector rotation, matrix
 * multiplication, identity and copy, and rotations around the three axes.
 */

#include "system.h"
#include "versus.h"

#define MATRIX_SHIFT 12
#define MATRIX_ONE   0x1000

/* GetSin and GetCos return a 16-bit value with 0x4000 for 1.0, while matrices use 0x1000. */
#define SIN_COS_FRACTION_BITS 14
/* Sign-extending a 16-bit angle value to the top of a word, then scaling it down to matrix units. */
#define ANGLE_SIGN_BITS       16
#define ANGLE_TO_MATRIX_SHIFT (ANGLE_SIGN_BITS + SIN_COS_FRACTION_BITS - MATRIX_SHIFT)

/* Multiplies a vector by the rotation part of a matrix; the translation is ignored. */
void RotateVector(struct Vector3D *vector, struct Matrix3D *matrix, struct Vector3D *rotated)
{
    s32 vectorX;
    s32 vectorY;
    s32 vectorZ;

    vectorX = vector->x;
    rotated->x = (vectorX * matrix->rotation[0][0] + vector->y * matrix->rotation[1][0]
                  + vector->z * matrix->rotation[2][0])
                 >> MATRIX_SHIFT;
    vectorY = vector->y;
    vectorZ = vector->z;
    rotated->y = (vectorX * matrix->rotation[0][1] + vectorY * matrix->rotation[1][1]
                  + vectorZ * matrix->rotation[2][1])
                 >> MATRIX_SHIFT;
    rotated->z = (vectorX * matrix->rotation[0][2] + vectorY * matrix->rotation[1][2]
                  + vectorZ * matrix->rotation[2][2])
                 >> MATRIX_SHIFT;
}

/*
 * Combines two transformation matrices with their translations. The product may be one of the
 * inputs, in which case the calculation goes through a scratch matrix first.
 */
void MultiplyMatrices(struct Matrix3D *first, struct Matrix3D *second, struct Matrix3D *product)
{
    struct Matrix3D scratch;
    struct Matrix3D *output;

    if (first == product || second == product)
    {
        output = &scratch;
    }
    else
    {
        output = product;
    }
    output->rotation[0][0] =
        (first->rotation[0][0] * second->rotation[0][0] + first->rotation[0][1] * second->rotation[1][0]
         + first->rotation[0][2] * second->rotation[2][0])
        >> MATRIX_SHIFT;
    output->rotation[0][1] =
        (first->rotation[0][0] * second->rotation[0][1] + first->rotation[0][1] * second->rotation[1][1]
         + first->rotation[0][2] * second->rotation[2][1])
        >> MATRIX_SHIFT;
    output->rotation[0][2] =
        (first->rotation[0][0] * second->rotation[0][2] + first->rotation[0][1] * second->rotation[1][2]
         + first->rotation[0][2] * second->rotation[2][2])
        >> MATRIX_SHIFT;
    output->rotation[1][0] =
        (first->rotation[1][0] * second->rotation[0][0] + first->rotation[1][1] * second->rotation[1][0]
         + first->rotation[1][2] * second->rotation[2][0])
        >> MATRIX_SHIFT;
    output->rotation[1][1] =
        (first->rotation[1][0] * second->rotation[0][1] + first->rotation[1][1] * second->rotation[1][1]
         + first->rotation[1][2] * second->rotation[2][1])
        >> MATRIX_SHIFT;
    output->rotation[1][2] =
        (first->rotation[1][0] * second->rotation[0][2] + first->rotation[1][1] * second->rotation[1][2]
         + first->rotation[1][2] * second->rotation[2][2])
        >> MATRIX_SHIFT;
    output->rotation[2][0] =
        (first->rotation[2][0] * second->rotation[0][0] + first->rotation[2][1] * second->rotation[1][0]
         + first->rotation[2][2] * second->rotation[2][0])
        >> MATRIX_SHIFT;
    output->rotation[2][1] =
        (first->rotation[2][0] * second->rotation[0][1] + first->rotation[2][1] * second->rotation[1][1]
         + first->rotation[2][2] * second->rotation[2][1])
        >> MATRIX_SHIFT;
    output->rotation[2][2] =
        (first->rotation[2][0] * second->rotation[0][2] + first->rotation[2][1] * second->rotation[1][2]
         + first->rotation[2][2] * second->rotation[2][2])
        >> MATRIX_SHIFT;
    output->translationX =
        ((first->rotation[0][0] * second->translationX + first->rotation[1][0] * second->translationY
          + first->rotation[2][0] * second->translationZ)
         >> MATRIX_SHIFT)
        + first->translationX;
    output->translationY =
        ((first->rotation[0][1] * second->translationX + first->rotation[1][1] * second->translationY
          + first->rotation[2][1] * second->translationZ)
         >> MATRIX_SHIFT)
        + first->translationY;
    output->translationZ =
        ((first->rotation[0][2] * second->translationX + first->rotation[1][2] * second->translationY
          + first->rotation[2][2] * second->translationZ)
         >> MATRIX_SHIFT)
        + first->translationZ;
    if (output == &scratch)
    {
        CopyMatrix(&scratch, product);
    }
}

/* Sets a matrix to identity, with no translation. */
void SetIdentityMatrix(struct Matrix3D *matrix)
{
    matrix->rotation[0][0] = MATRIX_ONE;
    matrix->rotation[0][1] = 0;
    matrix->rotation[0][2] = 0;
    matrix->rotation[1][0] = 0;
    matrix->rotation[1][1] = MATRIX_ONE;
    matrix->rotation[1][2] = 0;
    matrix->rotation[2][0] = 0;
    matrix->rotation[2][1] = 0;
    matrix->rotation[2][2] = MATRIX_ONE;
    matrix->translationX = 0;
    matrix->translationY = 0;
    matrix->translationZ = 0;
}

/* Copies a matrix, including its translation. */
void CopyMatrix(struct Matrix3D *source, struct Matrix3D *dest)
{
    dest->rotation[0][0] = source->rotation[0][0];
    dest->rotation[0][1] = source->rotation[0][1];
    dest->rotation[0][2] = source->rotation[0][2];
    dest->rotation[1][0] = source->rotation[1][0];
    dest->rotation[1][1] = source->rotation[1][1];
    dest->rotation[1][2] = source->rotation[1][2];
    dest->rotation[2][0] = source->rotation[2][0];
    dest->rotation[2][1] = source->rotation[2][1];
    dest->rotation[2][2] = source->rotation[2][2];
    dest->translationX = source->translationX;
    dest->translationY = source->translationY;
    dest->translationZ = source->translationZ;
}

/* Sets the 3x3 part of a matrix to a rotation around the X axis. */
void SetRotationMatrixX(struct Matrix3D *matrix, s16 angle)
{
    s16 cosValue;
    s16 savedAngle;
    s32 sinShifted;
    s32 sinValue;
    u16 cosRaw;

    savedAngle = angle;
    cosRaw = (u16)((s32)(GetCos(savedAngle) << ANGLE_SIGN_BITS) >> ANGLE_TO_MATRIX_SHIFT);
    sinShifted = GetSin(savedAngle) << ANGLE_SIGN_BITS;
    matrix->rotation[0][0] = MATRIX_ONE;
    matrix->rotation[0][1] = 0;
    matrix->rotation[0][2] = 0;
    matrix->rotation[1][0] = 0;
    cosValue = (s16)cosRaw;
    matrix->rotation[1][1] = cosValue;
    sinValue = sinShifted >> ANGLE_TO_MATRIX_SHIFT;
    matrix->rotation[1][2] = 0 - sinValue;
    matrix->rotation[2][0] = 0;
    matrix->rotation[2][1] = sinValue;
    matrix->rotation[2][2] = cosValue;
}

/* Sets the 3x3 part of a matrix to a rotation around the Y axis. */
void SetRotationMatrixY(struct Matrix3D *matrix, s16 angle)
{
    s16 cosValue;
    s16 savedAngle;
    s32 sinShifted;
    s32 sinValue;
    u16 cosRaw;

    savedAngle = angle;
    cosRaw = (u16)((s32)(GetCos(savedAngle) << ANGLE_SIGN_BITS) >> ANGLE_TO_MATRIX_SHIFT);
    sinShifted = GetSin(savedAngle) << ANGLE_SIGN_BITS;
    cosValue = (s16)cosRaw;
    matrix->rotation[0][0] = cosValue;
    matrix->rotation[0][1] = 0;
    sinValue = sinShifted >> ANGLE_TO_MATRIX_SHIFT;
    matrix->rotation[0][2] = 0 - sinValue;
    matrix->rotation[1][0] = 0;
    matrix->rotation[1][1] = MATRIX_ONE;
    matrix->rotation[1][2] = 0;
    matrix->rotation[2][0] = sinValue;
    matrix->rotation[2][1] = 0;
    matrix->rotation[2][2] = cosValue;
}

/* Sets the 3x3 part of a matrix to a rotation around the Z axis. */
void SetRotationMatrixZ(struct Matrix3D *matrix, s16 angle)
{
    s16 cosValue;
    s16 savedAngle;
    s32 sinShifted;
    s32 sinValue;
    u16 cosRaw;

    savedAngle = angle;
    cosRaw = (u16)((s32)(GetCos(savedAngle) << ANGLE_SIGN_BITS) >> ANGLE_TO_MATRIX_SHIFT);
    sinShifted = GetSin(savedAngle) << ANGLE_SIGN_BITS;
    cosValue = (s16)cosRaw;
    matrix->rotation[0][0] = cosValue;
    sinValue = sinShifted >> ANGLE_TO_MATRIX_SHIFT;
    matrix->rotation[0][1] = 0 - sinValue;
    matrix->rotation[0][2] = 0;
    matrix->rotation[1][0] = sinValue;
    matrix->rotation[1][1] = cosValue;
    matrix->rotation[1][2] = 0;
    matrix->rotation[2][0] = 0;
    matrix->rotation[2][1] = 0;
    matrix->rotation[2][2] = MATRIX_ONE;
}
