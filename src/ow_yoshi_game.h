#ifndef OW_YOSHI_GAME_H
#define OW_YOSHI_GAME_H

// Yoshis in the running game (ticket 171a). The records and their rules are in ow_yoshi.c, the looks in ow_yoshi_draw.c.
#include <stdbool.h>
#include <stdint.h>
#include "ow_use.h"

struct Ppu;
void OwYoshiBoot(void);   // SMW_OW_RAISE=1, after the saved world is in.
void OwYoshiStep(void);   // Every in-level frame of every zone.
void OwYoshiLeave(int slot);  // The loaded zone's player goes out of the world: his Yoshi stands where he was.
void OwYoshiAfter(void);  // Once the zone's sprites have run.
bool OwYoshiScorch(int slot);  // True if thrown clear of the hit.
bool OwRidingTrait(int trait);
void OwYoshiTongue(int k, int x, int y);
bool OwYoshiUse(int p, const OwUse *target);   // NULL keeps proximity or mouse selection.
const char *OwYoshiNoteText(int player, uint32_t *color);  // Global player. NULL: nothing to say. For the picture only.
void OwYoshiDrawLine(struct Ppu *ppu, uint32_t *line, int y);
const uint8_t *SmwYoshiTile(int pose, bool body, int *dx, int *dy);  // smw_01.c

void OwYoshiScript(int script, uint32_t *pad);  // SMW_OW_SCRIPT=170 to 179.

#endif
