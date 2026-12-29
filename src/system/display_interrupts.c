/*
 * Display interrupt control: installation, enabling and disabling of the HBlank and VBlank
 * interrupt handlers, either immediately or through the deferred callback queue.
 */

#include "system.h"

#define DISPSTAT_VBLANK_IRQ 0x0008 /* bit 3 of the display status */
#define DISPSTAT_HBLANK_IRQ 0x0010 /* bit 4 of the display status */

#define HBLANK_INTERRUPT_INDEX 1 /* index of the HBlank handler in the interrupt handler table */

enum
{
    INTERRUPT_DISABLE = 1, /* SetEnabledInterrupts mode that masks the given interrupts */
    INTERRUPT_ENABLE = 2   /* SetEnabledInterrupts mode that unmasks the given interrupts */
};

/* Sets the horizontal blank interrupt bit in the buffered display status. */
void SetHBlankIrqFlag(void)
{
    gDispStat |= DISPSTAT_HBLANK_IRQ;
}

/* Clears the horizontal blank interrupt bit and masks the interrupt. */
void DisableHBlankInterrupt(void)
{
    gDispStat &= ~DISPSTAT_HBLANK_IRQ;
    SetEnabledInterrupts(INTERRUPT_DISABLE, ~IRQ_HBLANK);
}

/*
 * Installs handler as the horizontal blank handler and unmasks the interrupt. The display status
 * bit is set later by a deferred callback.
 */
void StartHBlankHandlerDeferred(s32 handler)
{
    SetInterruptHandler_Interrupt(HBLANK_INTERRUPT_INDEX, (void *)handler);
    SetEnabledInterrupts(INTERRUPT_ENABLE, IRQ_HBLANK);
    QueueDeferredCallback((s32)SetHBlankIrqFlag);
}

/* Queues a deferred callback that will disable the horizontal blank interrupt. */
void StopHBlankHandlerDeferred(void)
{
    QueueDeferredCallback((s32)DisableHBlankInterrupt);
}

/*
 * Installs handler as the horizontal blank handler, unmasks the interrupt and sets its bit in the
 * buffered display status at once.
 */
void StartHBlankHandler(s32 handler)
{
    SetInterruptHandler_Interrupt(HBLANK_INTERRUPT_INDEX, (void *)handler);
    SetEnabledInterrupts(INTERRUPT_ENABLE, IRQ_HBLANK);
    SetHBlankIrqFlag();
}

/* Disables the horizontal blank interrupt immediately. */
void StopHBlankHandler(void)
{
    DisableHBlankInterrupt();
}

/* Unmasks the vertical blank interrupt and sets its bit in the buffered display status. */
void EnableVBlankInterrupt(void)
{
    gDispStat |= DISPSTAT_VBLANK_IRQ;
    REG_DISPSTAT = *(u16 *)&gDispStat;
    SetEnabledInterrupts(INTERRUPT_ENABLE, IRQ_VBLANK);
}

/* Disables the vertical blank interrupt in the display status and in the interrupt mask. */
void DisableVBlankInterrupt(void)
{
    s8 *dispStat = &gDispStat;

    *dispStat &= ~DISPSTAT_VBLANK_IRQ;
    REG_DISPSTAT = *(u16 *)dispStat;
    SetEnabledInterrupts(INTERRUPT_DISABLE, ~IRQ_VBLANK);
}
