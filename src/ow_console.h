#ifndef OW_CONSOLE_H
#define OW_CONSOLE_H

#include <stdbool.h>
#include <stdint.h>
#include <SDL.h>
#include "ow_order.h"

// The command prompt of the open world, on the ~ key: give, spawn, boss, tp, time and so on. It acts for player 1.
// Online the host's go to everyone, as orders (ticket 260). A guest's ask the host (ticket 274), which allows a few.
// SMW_OW_TYPE=file (debug) types each line that is added to the file at the prompt, online too.
// SMW_OW_CONSOLE="400:give torch 20;460:boss lemmy" (debug) runs commands on those frames and prints the answers.
bool OwConsoleOpen(void);     // The game waits while it is open...
bool OwConsolePending(void);  // ...but for the frame that runs a command.
enum { kPromptAlone, kPromptHost, kPromptGuest };
bool OwConsoleEvent(const SDL_Event *event, int online);  // True if the prompt took it.
void OwConsoleTyped(int online);          // Once a frame: SMW_OW_TYPE.
const char *OwConsoleTake(void);         // What was typed online since the last call, or NULL. The game goes on meanwhile.
void OwConsoleSend(const char *command);  // As if typed.
void OwConsoleTell(const char *answer);  // To show under it.

// An order (ow_order.h), called by the round it is for: first the world's own (PVP, DIFFICULTY, TIME), then, in
// OwConsoleRun, the player's. What it answered stays until the next one; empty if that frame's was not the last.
void OwOrderBegin(const OwOrder *order);
void OwOrderEnd(void);
const char *OwOrderAnswer(uint32_t frame);
void OwConsoleRun(int slot);  // From OwPlayerInput, with that player loaded.
void OwConsoleDraw(uint8_t *pixels, int pitch, int width, int pixel_scale);
int OwSayTop(void);  // The first row of the messages now on the screen.
void OwSayDraw(uint8_t *pixels, int pitch, int width, int pixel_scale);  // The last messages (ow_say.h).

// TEMPORARY 305 acceptance, removed before the commit.
void OwConsolePromptTest(int online);

#endif
