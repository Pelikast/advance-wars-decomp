/*
 * Routines copied from ROM into internal RAM, and the wrappers that call them.
 */

#include "system.h"
#include "lib.h"

/* Control value for CpuSet: copy 32-bit words. */
#define CPU_SET_32_BIT 0x04000000

extern u8 gRamCode;
extern u8 gRamCodeEnd;
extern u8 gRamCodeSource;
extern u8 gRamDrawSprite;
extern u8 gRamDrawMapPreviewPass2[];

extern void gRamDrawText(s32, s32, u16);
extern void gRamUnusedRoutine(s32, u16, u16);
extern void gRamDrawMapPreviewPass1(void *);

/*
 * Copies the block of routines from ROM into internal RAM, in 32-bit words.
 */
void LoadRamCode(void)
{
    u8 *source = &gRamCodeSource;
    u8 *destination = &gRamCode;
    s32 size;

    size = &gRamCodeEnd - destination;
    if (size < 0)
    {
        size += 3;
    }
    /* The count field holds the number of 32-bit words, size / 4. */
    CpuSet(source, destination, ((u32)(size << 9) >> 0xB) | CPU_SET_32_BIT);
}

/*
 * Draws the preview of the loaded map into tiles at source: first of two passes, done by a routine
 * in internal RAM.
 */
void DrawMapPreviewPass1(void *source)
{
    void (*func)(void *) = gRamDrawMapPreviewPass1;

    func(source);
}

/* Second pass of the drawing of the map preview. */
void DrawMapPreviewPass2(void *source)
{
    void (*ramFunc)(void *) = (void (*)(void *))gRamDrawMapPreviewPass2;

    ramFunc(source);
}

/* Calls a routine in internal RAM with one word and two 16-bit values; no caller is known. */
void CallUnusedRamRoutine(s32 destination, u16 width, u16 height)
{
    void (*func)(s32, u16, u16);

    func = gRamUnusedRoutine;
    func(destination, width, height);
}

/*
 * Draws a sprite for this frame through the internal RAM routine: x and y position, sprite data,
 * and its attributes.
 */
void DrawSprite(s16 x, s16 y, s32 data, u16 attributes)
{
    u8 *drawSpriteRoutine = &gRamDrawSprite;

    ((s32 (*)(s16, s16, s32, u16)) & (*drawSpriteRoutine))(x, y, data, attributes);
}

/*
 * Draws text through a routine in internal RAM, from a text state, a place in the tilemap and a
 * style; no caller is known.
 */
void DrawTextWithRamRoutine(s32 textState, s32 tilemapDestination, u16 c)
{
    void (*func)(s32, s32, u16);

    func = gRamDrawText;
    func(textState, tilemapDestination, c);
}
