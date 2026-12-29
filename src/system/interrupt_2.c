/*
 * Interrupt setup and control: installs the default handler table and the interrupt routine copied
 * to RAM, then updates the enabled interrupt mask in the IE and IME hardware registers.
 */

#include "system.h"

#define HANDLER_TABLE_HALFWORDS 30      /* default handler table, copied as halfwords */
#define INTR_ROUTINE_HALFWORDS  0x100   /* size of intr_main, copied as halfwords */
#define IE_MASTER_ENABLE        0x10000 /* bit 16 of IE: enables interrupts globally */

enum
{
    INTERRUPT_MODE_REPLACE = 0, /* set the mask to the given flags */
    INTERRUPT_MODE_KEEP = 1,    /* keep only the given flags */
    INTERRUPT_MODE_ADD = 2      /* add the given flags */
};

extern void *gDefaultInterruptHandlers[];
extern void *gInterruptHandlers2[];
extern u8 gInterruptMainRam[];
extern u32 gEnabledInterrupts;

/* Empty function used as the default handler for interrupts. */
void nullsub_807ADB0(void)
{
}

/*
 * Disables interrupts, installs the default handlers, copies the main interrupt routine to RAM and
 * points the interrupt vector to it.
 */
void InitInterrupts(void)
{
    SetEnabledInterrupts(INTERRUPT_MODE_REPLACE, 0);
    CopyHalfwordsWithDma3(gDefaultInterruptHandlers, gInterruptHandlers2, HANDLER_TABLE_HALFWORDS);
    CopyHalfwordsWithDma3(intr_main, gInterruptMainRam, INTR_ROUTINE_HALFWORDS);
    gInterruptVector = (s32)gInterruptMainRam;
}

/* Sets the function called for the interrupt source at the given index of the handler table. */
void SetInterruptHandler_Interrupt(s32 index, void *handler)
{
    gInterruptHandlers2[index] = handler;
}

/*
 * Changes the enabled-interrupt mask (replace it, keep only the given flags, or add the given
 * flags) and applies the result to the IE and IME registers.
 */
void SetEnabledInterrupts(s32 mode, u32 flags)
{
    switch (mode)
    {
    case INTERRUPT_MODE_REPLACE:
        gEnabledInterrupts = flags;
        break;
    case INTERRUPT_MODE_KEEP:
        gEnabledInterrupts &= flags;
        break;
    case INTERRUPT_MODE_ADD:
        gEnabledInterrupts |= flags;
        break;
    }
    REG_IE = gEnabledInterrupts;
    if (gEnabledInterrupts & IE_MASTER_ENABLE)
        REG_IME = 1;
    else
        REG_IME = 0;
}
