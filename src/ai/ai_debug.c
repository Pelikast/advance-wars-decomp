/*
 * AI debug view: a freely moving cursor that prints the AI data of the unit under the cursor and
 * of its two loaded units while Select is held; A returns to the saved AI state.
 */

#include "system.h"
#include "text.h"
#include "map.h"
#include "co.h"
#include "menu.h"
#include "editor.h"
#include "ai.h"

/* Saved AI state to return to when the debug view is closed with A. */
extern s16 gAiStateBeforeDebugView;

/* Text and formats printed by the debug view. */
extern u8 gDebugUnitHeaderText[];
extern u8 gDebugPsqFormat[];
extern u8 gDebugAsqFormat[];
extern u8 gDebugUsqFormat[];
extern u8 gDebugCptFormat[];
extern u8 gDebugValueFormat[];

/* Hardware registers of DMA3: source, destination and control, in that order. */
#define DMA3_ADDRESS 0x040000D4

/* Start of the tile data in video memory, where the debug font tiles are copied. */
#define VRAM_BASE 0x06000000

/* DMA3 control: transfer enabled, 0x100 halfwords. */
#define DMA3_CONTROL_FONT_TILES 0x80000100

/*
 * The AI debug view shows the AI flags byte of a unit as three groups of 3, 3 and 2 bits, while
 * struct Unit splits the same byte into fields of other widths.
 */
#define UNIT_AI_FLAG_BYTE(unit)   (((u8 *)(unit))[9])
#define AI_FLAGS_GROUP_0_2(flags) (((u32)(flags) << 29) >> 29)
#define AI_FLAGS_GROUP_3_5(flags) (((u32)(flags) << 26) >> 29)
#define AI_FLAGS_GROUP_6_7(flags) (((u32)(flags)) >> 6)

/*
 * Debug view where the cursor moves freely. While Select is held it prints the AI data of the
 * unit under the cursor and of its two loaded units; A returns to the saved AI state.
 */
void UpdateAiUnitDebugView(void)
{
    struct Unit *firstCargo;
    struct Unit *secondCargo;
    u8 unitNumber;
    vu32 *dma;

    firstCargo = NULL;
    secondCargo = NULL;

    UpdateCursorDriftOffset();
    MoveCursorWithKeys();
    ScrollMapToCursor();
    DrawMapCursor(0);

    if ((gMap->scrollState & 0xF) == 0)
    {
        if (gKeyState->pressed == KEY_A)
        {
            gAiState = gAiStateBeforeDebugView;
            SetDefaultLayers();
            ClearBg0TilemapBuffer();
            RequestBg0TilemapUpdate();
            dma = (vu32 *)DMA3_ADDRESS;
            dma[0] = (u32)&gTextTiles;
            dma[1] = VRAM_BASE;
            dma[2] = DMA3_CONTROL_FONT_TILES;
            dma[2];
            return;
        }

        if ((gKeyState->held & KEY_SELECT) != 0)
        {
            unitNumber =
                gMap->units[gMap->rowOffsets[gCursorPosition.value.cell.y] + gCursorPosition.value.cell.x];
            if (unitNumber != 0)
            {
                gSelectedUnitId = unitNumber;
                gSelectedUnit = &gUnits[gSelectedUnitId];

                if (gSelectedUnit->cargo[0] != 0)
                    firstCargo = &gUnits[gSelectedUnit->cargo[0]];
                if (gSelectedUnit->cargo[1] != 0)
                    secondCargo = &gUnits[gSelectedUnit->cargo[1]];

                DebugPrint(2, 4, gDebugUnitHeaderText);
                DebugPrint(2, 5, gDebugPsqFormat, AI_FLAGS_GROUP_0_2(UNIT_AI_FLAG_BYTE(gSelectedUnit)));
                DebugPrint(2, 6, gDebugAsqFormat, AI_FLAGS_GROUP_3_5(UNIT_AI_FLAG_BYTE(gSelectedUnit)));
                DebugPrint(2, 7, gDebugUsqFormat, AI_FLAGS_GROUP_6_7(UNIT_AI_FLAG_BYTE(gSelectedUnit)));
                DebugPrint(2, 8, gDebugCptFormat, gSelectedUnit->aiRole);

                if (firstCargo != NULL)
                {
                    DebugPrint(9, 5, gDebugValueFormat, AI_FLAGS_GROUP_0_2(UNIT_AI_FLAG_BYTE(firstCargo)));
                    DebugPrint(9, 6, gDebugValueFormat, AI_FLAGS_GROUP_3_5(UNIT_AI_FLAG_BYTE(firstCargo)));
                    DebugPrint(9, 7, gDebugValueFormat, AI_FLAGS_GROUP_6_7(UNIT_AI_FLAG_BYTE(firstCargo)));
                    DebugPrint(9, 8, gDebugValueFormat, firstCargo->aiRole);
                }

                if (secondCargo != NULL)
                {
                    DebugPrint(0xE, 5, gDebugValueFormat, AI_FLAGS_GROUP_0_2(UNIT_AI_FLAG_BYTE(secondCargo)));
                    DebugPrint(0xE, 6, gDebugValueFormat, AI_FLAGS_GROUP_3_5(UNIT_AI_FLAG_BYTE(secondCargo)));
                    DebugPrint(0xE, 7, gDebugValueFormat, AI_FLAGS_GROUP_6_7(UNIT_AI_FLAG_BYTE(secondCargo)));
                    DebugPrint(0xE, 8, gDebugValueFormat, secondCargo->aiRole);
                }
            }
        }
    }

    QueueMapInfoPanel();
    QueueCoPanel(0);
}
