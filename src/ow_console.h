#ifndef OW_CONSOLE_H
#define OW_CONSOLE_H

#include <stdbool.h>
#include <stdint.h>
#include <SDL.h>

// The command prompt of the open world, on the ~ key: give, spawn, boss, tp, time and so on. It acts for player 1.
// Not online: a command changes this game only, and the others' would go on without it.
// SMW_OW_CONSOLE="400:give torch 20;460:boss lemmy" (debug) runs commands on those frames and prints the answers.
bool OwConsoleOpen(void);     // The game waits while it is open...
bool OwConsolePending(void);  // ...but for the frame that runs a command.
bool OwConsoleEvent(const SDL_Event *event, bool online);  // True if the prompt took it.
void OwConsoleRun(int slot);  // From OwPlayerInput, with that player loaded.
void OwConsoleDraw(uint8_t *pixels, int pitch, int width, int pixel_scale);

#endif
