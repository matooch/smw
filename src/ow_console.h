#ifndef OW_CONSOLE_H
#define OW_CONSOLE_H

#include <stdbool.h>
#include <stdint.h>
#include <SDL.h>
#include "ow_order.h"

// The command prompt of the open world, on the ~ key: give, spawn, boss, tp, time and so on. It acts for player 1.
// Online the host's go to everyone, as orders (ticket 260). A guest has no prompt.
// SMW_OW_CONSOLE="400:give torch 20;460:boss lemmy" (debug) runs commands on those frames and prints the answers.
bool OwConsoleOpen(void);     // The game waits while it is open...
bool OwConsolePending(void);  // ...but for the frame that runs a command.
enum { kPromptAlone, kPromptHost, kPromptGuest };
bool OwConsoleEvent(const SDL_Event *event, int online);  // True if the prompt took it.
const char *OwConsoleTake(void);         // What a host has typed since the last call, or NULL. The game goes on meanwhile.
void OwConsoleSend(const char *command);  // As if typed.
void OwConsoleTell(const char *answer);  // To show under it.

// An order (ow_order.h), called by the round it is for: first the world's own (PVP, DIFFICULTY, TIME), then, in
// OwConsoleRun, the player's. What it answered stays until the next one.
void OwOrderBegin(const OwOrder *order);
void OwOrderEnd(void);
const char *OwOrderAnswer(void);
void OwConsoleRun(int slot);  // From OwPlayerInput, with that player loaded.
void OwConsoleDraw(uint8_t *pixels, int pitch, int width, int pixel_scale);

#endif
