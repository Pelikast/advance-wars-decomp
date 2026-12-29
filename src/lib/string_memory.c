/*
 * String and memory helpers: copy and compare zero-terminated strings, measure a string,
 * and fill or copy a buffer.
 */

#include "lib.h"

/* Copies the zero-terminated string source to destination and returns destination (standard strcpy). */
u8 *CopyString_StringMemory(u8 *destination, const u8 *source)
{
    u8 *write = destination;

    while (*source != 0)
    {
        *write = *source;
        source++;
        write++;
    }
    *write = 0;
    return destination;
}

/*
 * Compares two zero-terminated strings; returns 0 if equal, otherwise the difference of the first
 * differing bytes (standard strcmp).
 */
s32 CompareStrings(u8 *firstString, u8 *second)
{
    s32 firstChar;
    s32 secondChar;
    s32 diff;

    while (1)
    {
        firstChar = *firstString++;
        secondChar = *second++;
        if (firstChar != secondChar)
        {
            diff = firstChar - secondChar;
            break;
        }
        if (firstChar == 0)
        {
            diff = 0;
            break;
        }
    }
    return diff;
}

/* Returns the number of bytes in a string before its terminating zero (standard strlen). */
s32 GetStringLength(u8 *str)
{
    s32 length = 0;

    while (*str++ != 0)
        length++;
    return length;
}

/* Fills count bytes at destination with the byte fillByte and returns destination (standard memset). */
s8 *FillMemory(s8 *destination, s32 fillByte, s32 count)
{
    s32 remainingCount;
    s8 *cursor;

    cursor = destination;
    remainingCount = count - 1;
    if (remainingCount != -1)
    {
        do
        {
            *cursor = fillByte;
            cursor += 1;
            remainingCount -= 1;
        } while (remainingCount != -1);
    }
    return destination;
}

/* Copies count bytes from source to destination, one byte at a time, and returns destination (standard memcpy). */
u8 *CopyMemory_StringMemory(u8 *destination, u8 *source, s32 count)
{
    s32 remaining;
    u8 *read;
    u8 *write;

    read = source;
    write = destination;
    remaining = count - 1;
    if (remaining != -1)
    {
        do
        {
            *write = *read;
            read += 1;
            write += 1;
            remaining -= 1;
        } while (remaining != -1);
    }
    return destination;
}
