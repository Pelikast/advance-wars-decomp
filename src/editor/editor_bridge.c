/*
 * Map editor checks for sea bridges: whether a cell holds a bridge that crosses sea.
 */

#include "editor.h"

/*
 * Returns 1 if the cell at x, y is a bridge over sea: its terrain is a bridge and
 * IsSeaBridgeTileAt confirms that the bridge tile crosses sea; otherwise returns 0.
 */
s32 IsSeaBridgeAt(s32 x, s32 y)
{
    if (gMap->terrain[gMap->rowOffsets[y] + x] == TERRAIN_BRIDGE && IsSeaBridgeTileAt(x, y))
        return 1;
    return 0;
}
