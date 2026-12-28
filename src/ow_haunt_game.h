#ifndef OW_HAUNT_GAME_H
#define OW_HAUNT_GAME_H
#include "ow_mode.h"

void OwHauntMorningStep(void);  // Once a day, after the towns' mornings. Window edits must be flushed.
void OwHauntStep(void);  // Per zone and frame: the ghosts of the haunted homes near its players.
bool OwHauntSpeaks(const OwNpc *a);  // Someone in g_ow.town lives next to a haunted home.

// The picture. Up to kHauntSeen haunted homes around a column; the light is one cell of each room, and burns at night.
enum { kHauntSeen = 4 };
int OwHauntsSeen(int wx, const OwHaunt *seen[kHauntSeen]);
static inline int OwHauntLightX(const OwHaunt *h) { return h->x + (h->west + h->east) / 2; }
static inline int OwHauntLightY(const OwHaunt *h) { return h->y + h->down - 1; }
// Colors of n pixels in cell row wy >> 4 from (wx, wy), over what was drawn there. door, torch: what stands in the cell.
void OwHauntRun(const OwHaunt *h, int wx, int wy, int n, bool door, bool torch, uint32_t clock, uint16_t *colors);
#endif
