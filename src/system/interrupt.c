/*
 * System interrupt handling: copies the default handler table into place and assigns handlers
 * to individual interrupt sources.
 */

#include "system.h"
#include "lib.h"

extern u8 gDefaultInterruptHandlers2[];
extern s32 gInterruptHandlers[];

#define INTERRUPT_HANDLERS_SIZE 0x3D

/* Empty placeholder function. */
void nullsub_800F064(void)
{
}

/* Empty placeholder function. */
void nullsub_800F068(void)
{
}

/*
 * Copies the default interrupt handler table into gInterruptHandlers and sets the main interrupt
 * routine.
 */
void InitInterruptHandlers(s32 mainHandler)
{
    CopyMemory_StringMemory(gDefaultInterruptHandlers2, (u8 *)gInterruptHandlers, INTERRUPT_HANDLERS_SIZE);
    gInterruptVector = mainHandler;
}

/* Stores handler as the routine called for the given interrupt number. */
void SetInterruptHandler(u16 interruptNumber, s32 handler)
{
    gInterruptHandlers[interruptNumber] = handler;
}
