#ifndef OW_HUD_H
#define OW_HUD_H

// Open-world hotbar HUD (ticket 016). Display only: reads g_ow, draws into the frame like the GameMenuDraw* overlays,
// never writes game state. Draws the hotbars of players first .. first+count-1 (at most 4) in their own corners.
#include <stdint.h>
#include "ow_panes.h"

struct OwInv;
void OwHudLandmark(int player, int kind, int x, int y, int number);
void OwHudSpoils(int player, int count, int item, int gems, int coins);  // Ticket 269: what a rematch paid.
void OwHudCraft(int player, int recipe);
void OwHudLoss(int player, uint32_t coins, const struct OwInv *before, const struct OwInv *after);
extern OwPane g_ow_online_crop;  // Relative to the native screen.
void OwHudReset(void);
uint16_t OwItemIconColor(int item, int x, int y);  // A pixel of the 16 x 16 icon as kCropColors has them, 0 where it is clear.
void OwMapDraw(uint8_t *pixels, int pitch, int width, int scale, int local, int players);
void OwPaneDraw(uint8_t *pixels, int pitch, int slot, int width, OwPane crop);
void OwHudToScreen(int x, int y, int *sx, int *sy);
void OwHudDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count, int local);

// Ticket 145, for the mouse, as the last frame was drawn: the picture's width, and the row or slot of the local player's
// open screen at picture position (x, y): its number + 1 as OwPlayerInput reads OwPad.cell, or 0.
int OwHudMenuHit(int x, int y);
int OwHudWidth(void);
int OwHudClick(int x, int y);  // Script pad bits for the field controls, zero outside.
int OwHudCell(int x, int y);

// Inventory screen (ticket 017) of player p, if open. Display only.
void OwInvUiDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int p);

#endif
