/*
 * CO power meter: resets the meter of a player.
 */

#include "co.h"

/*
 * Empties the CO power meter of a player; called only through its address, stored in data tables.
 */
void ResetCoPowerMeter(u8 player)
{
    SetCoPowerMeter(player, 0);
}
