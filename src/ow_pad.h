#ifndef OW_PAD_H
#define OW_PAD_H

// Open-world controls (ticket 145): what one player sends each frame beside the 12 SNES buttons. Pure, unit-tested
// in tests/ow_pad_test.c. Each machine makes its own from its mouse, keys, pad and camera, before the simulation;
// the simulation only sees this record, so every machine runs the same frame.
#include <stdint.h>
#include <stdbool.h>

enum {
  kOwActBreak = 1, kOwActPlace = 2, kOwActPower = 4, kOwActInv = 8, kOwActCraft = 16, kOwActDrop = 32,
  kOwActMap = 64, kOwActButtons = 127,
  kOwActAim = 128,  // ax, ay hold. Without it the target is the block in front of the player.
};

// All zero is "nothing pressed, aim in front". Bytes only: no padding, so it is copied and compared as it is.
typedef struct OwPad {
  uint8_t act;     // Held kOwAct* bits.
  uint8_t slot;    // Hotbar 1-8, map zoom in/out 1/2, or 0. Or a look, accessory or emote, see below.
  uint8_t cell;    // Pointer on an open screen: the row or slot under it + 1, or 0 (see OwHudCell).
  int8_t ax, ay;   // Target relative to OwAimAnchor, or a drag in pixels while on the map. kOwPadStepped: for OwAimStepped.
  uint8_t half_lo, half_hi, half_height;  // Visible half extents in world pixels. The top bit of half_hi: kOwPadStepped.
} OwPad;

enum { kOwPadBytes = 8, kOwPadStepped = 128, kOwPadLook = 128 };  // kOwPadLook in slot: the rest is how the player wants to look (ow_look.h).
enum { kOwPadExtra = 192 };  // Slot 192 + accessory ID, including zero to take it off.
enum { kOwPadEmote = 112 };  // Or, from here on, what they show over their head (ow_emote.h).
void OwPadWrite(uint8_t *bytes, const OwPad *pad);
OwPad OwPadRead(const uint8_t *bytes);  // Any bytes give a valid record.

// Scripted pads (SMW_OW_SCRIPT and friends) are one number: the SNES buttons in bits 0-11, kOwAct* from bit 12 and the
// hotbar slot from bit 20.
enum { kPadBreak = kOwActBreak << 12, kPadPlace = kOwActPlace << 12, kPadPower = kOwActPower << 12,
       kPadMap = kOwActMap << 12, kPadInv = kOwActInv << 12, kPadCraft = kOwActCraft << 12, kPadSlot = 1 << 20 };
OwPad OwPadFromScript(uint32_t pad);

// The picture is the world at zoom_q8 extra rows (1/256 row) above and below its 224, on a canvas whose native 256
// columns are centred in `width`. Canvas pixel (x, y) to native screen pixels, and back (for the outline).
void OwCanvasToScreen(int width, int zoom_q8, int x, int y, int *sx, int *sy);
void OwScreenToCanvas(int width, int zoom_q8, int sx, int sy, int *x, int *y);
int OwTileOf(int px);  // Floor division by 16.

// Aim offset for the tile at window tile (tx, ty) from the anchor tile (cx, cy), clamped to what the record holds.
void OwPadAim(OwPad *pad, int tx, int ty, int cx, int cy);

// A controller's selector (ticket 192). Each push of the right stick (SDL axis range) moves it one tile, a held one goes
// on; it stays where it is put, and turns around with the player.
typedef struct OwSelector { int8_t ahead, down; uint8_t dir, wait; } OwSelector;
enum { kSelectorDelay = 18, kSelectorRepeat = 7 };
void OwSelectorStep(OwSelector *s, int x, int y, bool facing_right);  // Once a frame.
void OwPadSelector(OwPad *pad, const OwSelector *s);

// Ticket 215: who holds what. `connected` has a bit per controller 0-3; pads[p] is player p's controller, or one of these.
// With fewer controllers than players, P1 has mouse and keyboard. False: two or more too few.
enum { kOwKeyboard = -1, kOwMissingPad = -2, kOwWaitingPad = -3 };
bool OwPadSeats(int players, unsigned connected, int pads[4]);

#endif
