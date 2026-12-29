/*
 * Runtime startup support: runs the C global constructors once and sets up
 * the global destructor list to be run at exit.
 */

#include "link.h"
#include "lib.h"

/* A pointer to the slot holding the next global destructor. */
typedef void (**DestructorCursor)();

/*
 * the header declares gNextGlobalDestructor as a byte, but it is really the
 * cursor into the destructor list.
 */
#define DESTRUCTOR_CURSOR (*(DestructorCursor *)&gNextGlobalDestructor)

/*
 * Global constructor list: entry 0 is the number of constructors, or -1 when
 * the list is terminated by a null entry instead.
 */
extern s32 gGlobalConstructors[];

/* Set once the global constructors have run. */
extern s32 gGlobalConstructorsDone;

/* Calls each function in the global destructor list until a null entry is reached. */
void RunGlobalDestructors(void)
{
    DestructorCursor cursor;

    if (*DESTRUCTOR_CURSOR != NULL)
    {
        do
        {
            cursor = DESTRUCTOR_CURSOR;
            DESTRUCTOR_CURSOR = cursor + 1;
            (*cursor)();
        } while (*DESTRUCTOR_CURSOR != NULL);
    }
}

/*
 * Calls the global constructors from last to first, then registers the global
 * destructor routine with atexit.
 */
void RunGlobalConstructors(void)
{
    s32 count;
    s32 index;

    count = gGlobalConstructors[0];
    if (count == -1)
    {
        count = 0;
        while (gGlobalConstructors[count + 1] != 0)
            count++;
    }
    index = count;
    if (index != 0)
    {
        for (; index != 0; index--)
        {
            do
            {
                ((void (*)(void))gGlobalConstructors[index])();
            } while (0); /* needed to match */
        }
    }
    /* Add the Thumb bit to the destructor function pointer. */
    atexit((void *)((u8 *)&RunGlobalDestructors + 1));
}

/* Runs the global constructors the first time it is called and does nothing afterwards. */
void RunGlobalConstructorsOnce(void)
{
    if (gGlobalConstructorsDone == 0)
    {
        gGlobalConstructorsDone = 1;
        RunGlobalConstructors();
    }
}
