/*
 * 3D math for the rotating cube: dot and cross products, cube setup, matrix rotation of its
 * corners and sprite drawing of its faces and corner marks.
 */

#include "system.h"
#include "graphics.h"
#include "versus.h"

extern struct CubeVertex gCubeVertices[8];
extern struct CubeFace gCubeFaces[6];
extern s16 gCubeVertexCoords[];
extern u8 gCubeFaceVertexIndices[];
extern s32 *gCubeFaceSpriteShapes[];
extern s32 gCubePointSpriteShape[];
extern s32 gCubeScaleX;
extern s32 gCubeScaleY;

/* Fixed point of the 3D maths: 0x1000 is 1.0. */
#define FIXED_POINT_ONE   0x1000
#define FIXED_POINT_SHIFT 12

/* Number of corners of the cube, of faces, of corners per face, and of coordinates of a vector. */
#define CUBE_VERTEX_COUNT       8
#define CUBE_FACE_COUNT         6
#define FACE_VERTEX_COUNT       4
#define VECTOR_COORDINATE_COUNT 3

/* Only the first face of the cube is drawn. */
#define DRAWN_FACE_COUNT 1

/* The face sprites use this set of affine parameters. */
#define FACE_TRANSFORM_INDEX_BASE 16

/* 1.0 in the sprite transform matrix, divided by the span of a face edge to scale it. */
#define SPRITE_TRANSFORM_ONE 0x10000

/* The rotated positions have 7 fractional bits. */
#define ROTATED_TO_PIXEL_SHIFT 7

/* Empty function placed among the 3D math routines. */
void Unused_Math3d(void)
{
}

/* Returns the dot product of the 3D vectors first and second (0x1000 is 1.0). */
s32 GetDotProduct(struct Vector3 *first, struct Vector3 *second)
{
    return (first->x * second->x + first->y * second->y + first->z * second->z) >> FIXED_POINT_SHIFT;
}

/* Stores in cross the cross product of the 3D vectors first and second (0x1000 is 1.0). */
void GetCrossProduct(struct Vector3 *first, struct Vector3 *second, struct Vector3 *cross)
{
    s32 srcY;
    s32 srcZ;
    s32 srcX;

    srcY = first->y;
    cross->x = (srcY * second->z - first->z * second->y) >> FIXED_POINT_SHIFT;
    srcZ = first->z;
    cross->y = (second->x * srcZ - first->x * second->z) >> FIXED_POINT_SHIFT;
    srcX = first->x;
    cross->z = (second->y * srcX - second->x * srcY) >> FIXED_POINT_SHIFT;
}

/*
 * Returns the 2D cross product of the vectors (firstX, firstY) and (secondX, secondY); its sign
 * tells on which side of the first the second lies.
 */
s32 GetCrossProduct2D(s32 firstX, s32 firstY, s32 secondX, s32 secondY)
{
    return secondY * firstX - secondX * firstY;
}

/*
 * Loads the 8 corners and the 6 faces of the cube from their tables: the corner positions are
 * given in whole units and scaled to fixed point, the face indices are copied as they are, and
 * each face gets its sprite tile attribute from the first six parameters. The two scales are kept
 * in fixed point too.
 */
void InitCube(u16 tileAttribute0, u16 tileAttribute1, u16 tileAttribute2, u16 tileAttribute3,
              u16 tileAttribute4, u16 tileAttribute5, u16 scaleX, u16 scaleY)
{
    s16 *coords = gCubeVertexCoords;
    u8 *faceIndices = gCubeFaceVertexIndices;
    s32 i;
    s32 j;

    for (i = 0; i < CUBE_VERTEX_COUNT; i++)
    {
        for (j = 0; j < VECTOR_COORDINATE_COUNT; j++)
        {
            ((s32 *)&gCubeVertices[i].position)[j] = *coords++ << FIXED_POINT_SHIFT;
        }
    }
    for (i = 0; i < CUBE_FACE_COUNT; i++)
    {
        for (j = 0; j < FACE_VERTEX_COUNT; j++)
        {
            gCubeFaces[i].vertexIndices[j] = *faceIndices++;
        }
    }
    gCubeFaces[0].tileAttribute = tileAttribute0;
    gCubeFaces[1].tileAttribute = tileAttribute1;
    gCubeFaces[2].tileAttribute = tileAttribute2;
    gCubeFaces[3].tileAttribute = tileAttribute3;
    gCubeFaces[4].tileAttribute = tileAttribute4;
    gCubeFaces[5].tileAttribute = tileAttribute5;
    gCubeScaleX = scaleX << FIXED_POINT_SHIFT;
    gCubeScaleY = scaleY << FIXED_POINT_SHIFT;
}

/*
 * Computes the rotated position of the 8 cube corners from angles in degrees around the X, Y and Z
 * axes, applied in that order.
 */
void RotateCube(s16 angleX, s32 angleY, s32 angleZ)
{
    struct Matrix3D matrixX;
    struct Matrix3D matrixY;
    struct Matrix3D matrixZ;
    struct CubeVertex *vertices;
    struct Matrix3D *rotation;
    struct CubeVertex *vertex;
    struct Vector3 *rotatedPosition;
    s32 i;

    SetRotationMatrixX(&matrixX, angleX);
    SetRotationMatrixY(&matrixY, angleY);
    SetRotationMatrixZ(&matrixZ, angleZ);
    MultiplyMatrices(&matrixX, &matrixY, &matrixY);
    MultiplyMatrices(&matrixY, &matrixZ, &matrixZ);
    rotation = &matrixZ;
    vertices = gCubeVertices;
    rotatedPosition = &vertices[0].rotatedPosition;
    vertex = vertices;
    i = 7;
    do
    {
        RotateVector(vertex, rotation, (struct Vector3D *)rotatedPosition);
        rotatedPosition += 2;
        vertex++;
        i -= 1;
    } while (i >= 0);
}

/*
 * Draws the rotated cube around screen position x, y: the first face as a deformed sprite with a
 * mark at its center, then a mark at each of the 8 corners.
 */
void DrawCube(s32 x, s32 y)
{
    s32 i;
    struct CubeVertex *corners[4];
    s32 sx, sy, scaleX01, scaleY01, scaleX02, scaleY02;

    for (i = 0; i < DRAWN_FACE_COUNT; i++)
    {
        corners[0] = &gCubeVertices[gCubeFaces[i].vertexIndices[0]];
        corners[1] = &gCubeVertices[gCubeFaces[i].vertexIndices[1]];
        corners[2] = &gCubeVertices[gCubeFaces[i].vertexIndices[2]];
        corners[3] = &gCubeVertices[gCubeFaces[i].vertexIndices[3]];
        sx = (corners[0]->rotatedPosition.x + corners[1]->rotatedPosition.x + corners[2]->rotatedPosition.x
              + corners[3]->rotatedPosition.x)
             >> 9;
        sy = (corners[0]->rotatedPosition.y + corners[1]->rotatedPosition.y + corners[2]->rotatedPosition.y
              + corners[3]->rotatedPosition.y)
             >> 9;
        DrawSprite(x + sx, y + sy, gCubePointSpriteShape, 0);
        scaleX01 =
            SPRITE_TRANSFORM_ONE / ((corners[1]->rotatedPosition.x - corners[0]->rotatedPosition.x) >> 5);
        scaleY01 =
            SPRITE_TRANSFORM_ONE / ((corners[1]->rotatedPosition.y - corners[0]->rotatedPosition.y) >> 5);
        scaleX02 =
            SPRITE_TRANSFORM_ONE / ((corners[2]->rotatedPosition.x - corners[0]->rotatedPosition.x) >> 5);
        scaleY02 =
            SPRITE_TRANSFORM_ONE / ((corners[2]->rotatedPosition.y - corners[0]->rotatedPosition.y) >> 5);
        /* the cast is needed to match: the shared prototype takes u16 parameters */
        ((s32 (*)(s32, s32, s32, s32, s32))SetSpriteTransformMatrix)(
            i + FACE_TRANSFORM_INDEX_BASE, (s16)scaleX01, (s16)scaleX02, (s16)scaleY01, (s16)scaleY02);
        DrawSprite(x + (sx -= 0x20), y + (sy -= 0x20), gCubeFaceSpriteShapes[i], gCubeFaces[i].tileAttribute);
    }
    for (i = 0; i < CUBE_VERTEX_COUNT; i++)
    {
        s32 tx = gCubeVertices[i].rotatedPosition.x >> ROTATED_TO_PIXEL_SHIFT;
        s32 ty = gCubeVertices[i].rotatedPosition.y >> ROTATED_TO_PIXEL_SHIFT;

        DrawSprite(x + tx, y + ty, gCubePointSpriteShape, 0);
    }
}
