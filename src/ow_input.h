#ifndef OW_INPUT_H
#define OW_INPUT_H

// This machine's mouse, keyboard and controllers in the open world (ticket 145, docs CONTROLS.md section 1). It makes
// each local player's SNES buttons and OwPad for the next frame. Nothing here is simulation state: only what it returns
// is played, sent and recorded.
#include <stdbool.h>
#include <stdint.h>
#include <SDL.h>
#include "ow_pad.h"

// A local session keeps its assignments across disconnects.
bool OwInputDevices(int players, int pads[4]);
void OwInputStart(int players);
void OwInputDisconnect(int pad);
void OwInputConnect(int pad);
bool OwInputWaiting(int player);
void OwInputObserve(int slot);
void OwInputMouseLeave(void);

// Events. Each returns true if the open world uses that key.
bool OwInputKey(SDL_Keycode key, int mod, bool pressed);
void OwInputMouse(const SDL_Event *event, int x, int y);  // x, y: centred HUD coordinates in P1's picture.
void OwInputPadButton(int pad, int button, bool pressed);  // kGamepadBtn_*, the triggers included.
void OwInputPadAxis(int pad, int axis, int value, int dpad);  // dpad: the left stick as SNES directions.
void OwInputClear(void);
bool OwInputOnPad(void);  // Drawing only: name controller buttons, not keys.
bool OwPromptOnPad(int player);
const char *OwPadName(int player, int button);  // What the player's controller calls it (kGamepadBtn_*).
void OwInputExtent(OwPad *pad);
bool OwInputBack(void);  // Esc: closes the first player's screen. False without one.
int OwInputHover(void);
bool OwInputZoom(void);  // True once for each press of the zoom button.

// Local player `local` of `players` on this machine, who is player `player` in the game. Only reads, so it can run again
// for a frame that has to wait; OwInputDone after a frame that used it drops what counts once (taps, wheel, clicks).
uint16_t OwInputGet(int local, int players, int player, OwPad *pad);
void OwInputDone(void);

// Ticket 274. G, or left on a controller's D-pad, holds the wheel of emotes open; 1 to 8 or the right stick picks.
void OwInputEmote(int emote);  // The first player shows this one.
void OwInputEmotes(OwPad *pad, int local);  // Puts what a local player picked in their controls. It reads only, as OwInputGet.
int OwInputWheel(int player);  // Drawing only: the one their stick points at, 0 for none yet, -1 while it is closed.

#endif
