/*
 * Map editor item panel: shows and hides the panel that displays the item being placed.
 */

#include "editor.h"

enum
{
    ITEM_PANEL_HIDDEN = 0,
    ITEM_PANEL_SHOWN = 10
};

/* Brings the item panel back on screen when map editing begins or resumes. */
void ShowEditorItemPanel(void)
{
    gMapEditor->panelHeightState = ITEM_PANEL_SHOWN;
}

/* Puts the item panel away when a preview, menu or event begins. */
void HideEditorItemPanel(void)
{
    gMapEditor->panelHeightState = ITEM_PANEL_HIDDEN;
}
