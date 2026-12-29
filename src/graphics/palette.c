/*
 * Palette buffer updates and palette fades: copies colors to palette memory, and manages
 * the per-palette fade steps and fade colors.
 */

#include "system.h"
#include "graphics.h"
#include "versus.h"

#define PALETTE_COUNT       32
#define COLORS_PER_PALETTE  16
#define PALETTE_BUFFER_SIZE 0x400
#define COLOR_COMPONENT_MAX 0x1F

#define PALETTE_MEMORY       0x05000000
#define PALETTE_OFFSET_MASK  0xFFFE
#define COLOR_GREEN_SHIFT    5
#define COLOR_BLUE_SHIFT     10
#define BYTES_PER_FADE_COLOR 3
#define FADE_OFFSET          0x20
#define FADE_WHITE_OFFSET    0x40

/* Copies the whole palette buffer to palette memory if an update is pending. */
void CopyPendingPalettes(void)
{
    if (gPaletteUpdatePending == 1)
    {
        CopyMemory(gPaletteBuffer, PALETTE_MEMORY, PALETTE_BUFFER_SIZE);
    }
}

/*
 * Sends the palette buffer to palette memory: at once if the screen is blanked, otherwise by
 * queueing a single copy.
 */
void RequestPaletteUpdate(void)
{
    if (gDispCnt.forcedBlank)
    {
        CopyMemory(gPaletteBuffer, PALETTE_MEMORY, PALETTE_BUFFER_SIZE);
        return;
    }
    if (gPaletteUpdatePending == 0)
    {
        QueueCopy(gPaletteBuffer, PALETTE_MEMORY, PALETTE_BUFFER_SIZE);
        gPaletteUpdatePending = 1;
    }
}

/*
 * Copies colors into the palette buffer at byte offset paletteOffset, size size, without
 * requesting a palette update.
 */
void CopyToPaletteBuffer(s32 colors, s32 paletteOffset, u16 size)
{
    CopyMemory16(colors, (PALETTE_OFFSET_MASK & paletteOffset) + (u8 *)gPaletteBuffer, size);
}

/*
 * Copies colors into the palette buffer at byte offset paletteOffset, size size, then requests a
 * palette update.
 */
void LoadPalette(s32 colors, s32 paletteOffset, u16 size)
{
    CopyMemory16(colors, (PALETTE_OFFSET_MASK & paletteOffset) + (u8 *)gPaletteBuffer, size);
    RequestPaletteUpdate();
}

/*
 * Same as CopyToPaletteBuffer: copies colors into the palette buffer without requesting an
 * update.
 */
void CopyToPaletteBufferAlt(s32 colors, s32 paletteOffset, u16 size)
{
    CopyMemory16(colors, (PALETTE_OFFSET_MASK & paletteOffset) + (u8 *)gPaletteBuffer, size);
}

/*
 * Same as LoadPalette: copies colors into the palette buffer and requests an update.
 */
void LoadPaletteAlt(s32 colors, s32 paletteOffset, u16 size)
{
    CopyMemory16(colors, (PALETTE_OFFSET_MASK & paletteOffset) + (u8 *)gPaletteBuffer, size);
    RequestPaletteUpdate();
}

/*
 * Copies colors to both the palette buffer and palette memory at byte offset paletteOffset, size
 * size.
 */
void LoadPaletteImmediately(s32 colors, u16 paletteOffset, u16 size)
{
    u16 offsetCopy;
    u16 sizeCopy;

    offsetCopy = paletteOffset;
    sizeCopy = size;
    CopyMemory16(colors, (u8 *)gPaletteBuffer + ((offsetCopy >> 1) * 2), sizeCopy);
    CopyMemory16(colors, offsetCopy + PALETTE_MEMORY, sizeCopy);
}

/* Stops the fades of all 32 palettes by setting their fade steps to zero. */
void ClearPaletteFades(void)
{
    s32 i;

    for (i = PALETTE_COUNT - 1; i >= 0; i--)
        gPaletteFadeSteps[i] = 0;
}

/*
 * Starts a fade for count palettes from startPalette using the given colors: positive steps fade
 * in from black, negative steps fade out to black.
 */
void StartPaletteFadeWithColors(u16 *colors, u16 startPalette, u16 count, u8 step)
{
    u16 palette;
    u16 colorIndex;
    u8 *colorData;
    s32 bias;

    bias = ((s32)(step << 24) >> 31) & FADE_OFFSET;
    colorData = (u8 *)colors;
    for (palette = startPalette; palette < startPalette + count; palette++)
    {
        gPaletteFadeSteps[palette] = step;
        for (colorIndex = 0; colorIndex < COLORS_PER_PALETTE; colorIndex++)
        {
            u32 index = ((palette << 4) + colorIndex) * BYTES_PER_FADE_COLOR;
            gPaletteFadeColors[0][index] = bias + (COLOR_COMPONENT_MAX & *colorData);
            gPaletteFadeColors[0][index + 1] =
                bias + ((*(u16 *)colorData >> COLOR_GREEN_SHIFT) & COLOR_COMPONENT_MAX);
            gPaletteFadeColors[0][index + 2] =
                bias + ((*(u16 *)colorData >> COLOR_BLUE_SHIFT) & COLOR_COMPONENT_MAX);
            colorData += 2;
        }
    }
}

/*
 * Sets the fade step of count palettes starting at number startPalette to step, without changing
 * their fade colors.
 */
void SetPaletteFadeSteps(u16 startPalette, u16 count, u8 step)
{
    s32 *endPtr; /* needed to match */
    s32 end;
    u32 i;

    i = startPalette;
    end = i + count;
    if ((s32)i < end)
    {
        do
        {
            gPaletteFadeSteps[i] = step;
            i += 1;
        } while ((s32)i < *(endPtr = &end));
    }
}

/*
 * Starts a fade of all 32 palettes from their buffered colors with step step: positive goes
 * towards white, negative towards black.
 */
void StartScreenFadeFromNormal(u8 step)
{
    s32 palette;
    s32 colorIndex;

    for (palette = PALETTE_COUNT - 1; palette >= 0; palette--)
    {
        gPaletteFadeSteps[palette] = step;
        for (colorIndex = 0; colorIndex < COLORS_PER_PALETTE; colorIndex++)
        {
            gPaletteFadeColors[0][(palette * COLORS_PER_PALETTE + colorIndex) * BYTES_PER_FADE_COLOR] =
                (gPaletteBuffer[palette * COLORS_PER_PALETTE + colorIndex] & COLOR_COMPONENT_MAX)
                + FADE_OFFSET;
            gPaletteFadeColors[0][(palette * COLORS_PER_PALETTE + colorIndex) * BYTES_PER_FADE_COLOR + 1] =
                ((gPaletteBuffer[palette * COLORS_PER_PALETTE + colorIndex] >> COLOR_GREEN_SHIFT)
                 & COLOR_COMPONENT_MAX)
                + FADE_OFFSET;
            gPaletteFadeColors[0][(palette * COLORS_PER_PALETTE + colorIndex) * BYTES_PER_FADE_COLOR + 2] =
                ((gPaletteBuffer[palette * COLORS_PER_PALETTE + colorIndex] >> COLOR_BLUE_SHIFT)
                 & COLOR_COMPONENT_MAX)
                + FADE_OFFSET;
        }
    }
}

/*
 * Starts a fade of all 32 palettes from black towards their buffered colors, with step step
 * (expected to be positive).
 */
void StartScreenFadeFromBlack(u8 step)
{
    s32 palette;
    s32 colorIndex;

    for (palette = PALETTE_COUNT - 1; palette >= 0; palette--)
    {
        gPaletteFadeSteps[palette] = step;
        for (colorIndex = 0; colorIndex < COLORS_PER_PALETTE; colorIndex++)
        {
            gPaletteFadeColors[0][(palette * COLORS_PER_PALETTE + colorIndex) * BYTES_PER_FADE_COLOR] =
                gPaletteBuffer[palette * COLORS_PER_PALETTE + colorIndex] & COLOR_COMPONENT_MAX;
            gPaletteFadeColors[0][(palette * COLORS_PER_PALETTE + colorIndex) * BYTES_PER_FADE_COLOR + 1] =
                (gPaletteBuffer[palette * COLORS_PER_PALETTE + colorIndex] >> COLOR_GREEN_SHIFT)
                & COLOR_COMPONENT_MAX;
            gPaletteFadeColors[0][(palette * COLORS_PER_PALETTE + colorIndex) * BYTES_PER_FADE_COLOR + 2] =
                (gPaletteBuffer[palette * COLORS_PER_PALETTE + colorIndex] >> COLOR_BLUE_SHIFT)
                & COLOR_COMPONENT_MAX;
        }
    }
}

/*
 * Starts a fade of one palette from its buffered colors with step step: positive goes towards
 * white, negative towards black.
 */
void StartPaletteFadeFromNormal(u8 palette, s8 step)
{
    s8 colorIndex;

    gPaletteFadeSteps[palette] = step;
    for (colorIndex = 0; colorIndex < COLORS_PER_PALETTE; colorIndex++)
    {
        gPaletteFadeColors[0][(palette * COLORS_PER_PALETTE + colorIndex) * BYTES_PER_FADE_COLOR] =
            (gPaletteBuffer[palette * COLORS_PER_PALETTE + colorIndex] & COLOR_COMPONENT_MAX) + FADE_OFFSET;
        gPaletteFadeColors[0][(palette * COLORS_PER_PALETTE + colorIndex) * BYTES_PER_FADE_COLOR + 1] =
            ((gPaletteBuffer[palette * COLORS_PER_PALETTE + colorIndex] >> COLOR_GREEN_SHIFT)
             & COLOR_COMPONENT_MAX)
            + FADE_OFFSET;
        gPaletteFadeColors[0][(palette * COLORS_PER_PALETTE + colorIndex) * BYTES_PER_FADE_COLOR + 2] =
            ((gPaletteBuffer[palette * COLORS_PER_PALETTE + colorIndex] >> COLOR_BLUE_SHIFT)
             & COLOR_COMPONENT_MAX)
            + FADE_OFFSET;
    }
}

/*
 * Starts the fade from buffered colors for each of the 32 palettes, one after the other, with the
 * given step.
 */
void StartAllPaletteFadesFromNormal(s8 step)
{
    s8 i;

    for (i = PALETTE_COUNT - 1; i >= 0; i--)
        StartPaletteFadeFromNormal(i, step);
}

/*
 * Starts a fade of one palette from white towards its buffered colors, with step step (expected
 * to be negative).
 */
void StartPaletteFadeFromWhite(u8 palette, s8 step)
{
    s8 colorIndex;

    gPaletteFadeSteps[palette] = step;
    for (colorIndex = 0; colorIndex < COLORS_PER_PALETTE; colorIndex++)
    {
        gPaletteFadeColors[0][(palette * COLORS_PER_PALETTE + colorIndex) * BYTES_PER_FADE_COLOR] =
            (gPaletteBuffer[palette * COLORS_PER_PALETTE + colorIndex] & COLOR_COMPONENT_MAX)
            + FADE_WHITE_OFFSET;
        gPaletteFadeColors[0][(palette * COLORS_PER_PALETTE + colorIndex) * BYTES_PER_FADE_COLOR + 1] =
            ((gPaletteBuffer[palette * COLORS_PER_PALETTE + colorIndex] >> COLOR_GREEN_SHIFT)
             & COLOR_COMPONENT_MAX)
            + FADE_WHITE_OFFSET;
        gPaletteFadeColors[0][(palette * COLORS_PER_PALETTE + colorIndex) * BYTES_PER_FADE_COLOR + 2] =
            ((gPaletteBuffer[palette * COLORS_PER_PALETTE + colorIndex] >> COLOR_BLUE_SHIFT)
             & COLOR_COMPONENT_MAX)
            + FADE_WHITE_OFFSET;
    }
}

/* Starts the fade from white for each of the 32 palettes, with the given step. */
void StartAllPaletteFadesFromWhite(s8 step)
{
    s32 i;

    for (i = PALETTE_COUNT - 1; i >= 0; i--)
        StartPaletteFadeFromWhite(i, step);
}

/*
 * Advances every active palette fade by one step, writes the resulting colors to the palette
 * buffer and requests a palette update.
 */
void UpdatePaletteFades(void)
{
    s32 palette;
    s32 colorIndex;
    s32 index;
    s16 red;
    s16 green;
    s16 blue;

    for (palette = PALETTE_COUNT - 1; palette >= 0; palette--)
    {
        if (gPaletteFadeSteps[palette] != 0)
        {
            for (colorIndex = COLORS_PER_PALETTE - 1; colorIndex >= 0; colorIndex--)
            {
                index = palette * COLORS_PER_PALETTE + colorIndex;
                gPaletteFadeColors[0][index * BYTES_PER_FADE_COLOR] += (u8)gPaletteFadeSteps[palette];
                gPaletteFadeColors[0][index * BYTES_PER_FADE_COLOR + 1] += (u8)gPaletteFadeSteps[palette];
                gPaletteFadeColors[0][index * BYTES_PER_FADE_COLOR + 2] += (u8)gPaletteFadeSteps[palette];

                red = (s8)gPaletteFadeColors[0][index * BYTES_PER_FADE_COLOR] - FADE_OFFSET;
                if (red > COLOR_COMPONENT_MAX)
                    red = COLOR_COMPONENT_MAX;
                if (red < 0)
                    red = 0;
                green = (s8)gPaletteFadeColors[0][index * BYTES_PER_FADE_COLOR + 1] - FADE_OFFSET;
                if (green > COLOR_COMPONENT_MAX)
                    green = COLOR_COMPONENT_MAX;
                if (green < 0)
                    green = 0;
                blue = (s8)gPaletteFadeColors[0][index * BYTES_PER_FADE_COLOR + 2] - FADE_OFFSET;
                if (blue > COLOR_COMPONENT_MAX)
                    blue = COLOR_COMPONENT_MAX;
                if (blue < 0)
                    blue = 0;

                gPaletteBuffer[index] =
                    ((s32)blue << COLOR_BLUE_SHIFT) + ((s32)green << COLOR_GREEN_SHIFT) + red;
            }
        }
    }
    RequestPaletteUpdate();
}
