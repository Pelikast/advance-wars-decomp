/* End of a multiboot transfer: waits until the console has sent its data. */

#include "link.h"

#define SIO_BUSY 0x0080 /* a transfer is in progress */

#define SEND_WAIT_TIMEOUT 31068 /* number of reads of the busy bit */

#define SEND_DONE_DELAY 600

/*
 * Waits, with a time limit, until the link port is no longer busy, then waits a short extra delay.
 */
void WaitMultiBootSendDone(void)
{
    s32 timeout = 0;

    if (REG_SIOCNT & SIO_BUSY)
    {
        do
        {
            timeout++;
            if (timeout > SEND_WAIT_TIMEOUT)
                break;
        } while (REG_SIOCNT & SIO_BUSY);
    }
    MultiBootWaitCycles(SEND_DONE_DELAY);
}
