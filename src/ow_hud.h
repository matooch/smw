#ifndef OW_HUD_H
#define OW_HUD_H

// Open-world hotbar HUD (ticket 016). Display only: reads g_ow, draws into the frame like the GameMenuDraw* overlays,
// never writes game state. Draws the hotbars of players first .. first+count-1 (at most 4) along the bottom edge.
#include <stdint.h>

struct OwInv;
void OwHudLoss(int player, uint32_t coins, const struct OwInv *before, const struct OwInv *after);
void OwMapDraw(uint8_t *pixels, int pitch, int width, int scale, int local, int players);
void OwHudDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count);

// Ticket 145, for the mouse, as the last frame was drawn: the picture's width, and the row or slot of the local player's
// open screen at picture position (x, y): its number + 1 as OwPlayerInput reads OwPad.cell, or 0.
int OwHudWidth(void);
enum { kOwCellTab = 250 };  // Cells from here are the inventory screen's tabs.
int OwHudCell(int x, int y);

// Inventory screen (ticket 017) of player p, if open. Display only.
void OwInvUiDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int p);

// Selector (ticket 042) of player p: the outline on the tile their next action hits - the block Y would break,
// or the air tile X would place. Display only.
void OwSelectorDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int p);

// Name tags (ticket 137) above the heads of the villagers near the local player: "PIP - TRADER"
// on a dark plate, in the overlay pass after the world and before the HUD. Display only.
void OwNpcTagsDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count);

// Village-name banner (ticket 138): "MOSSDALE" - or "OUTPOST: DEEPHOLLOW" - near the top of the
// screen for 180 frames when a local player's column enters a village or a cavern outpost.
// Display only: its state is a file static, never g_ow, the snapshot or the hash.
void OwVillageBannerDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count);

#endif
