/*
 * Starts the opening sequence from the title screen.
 */

#include "title.h"

extern s8 gOpeningUnusedFlag;

/* Clears an otherwise unused flag and starts the opening sequence. */
void ResetAndStartOpening(void)
{
    gOpeningUnusedFlag = 0;
    StartOpening_Opening();
}
