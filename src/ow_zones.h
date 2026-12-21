#ifndef OW_ZONES_H
#define OW_ZONES_H

// Spike 106 (SMW_OW_ZONES=1, offline): one simulation per zone, swapped each frame; see
// docs/open-world/spikes/S11-independent-players.md. Prototype only.
#include <stdint.h>
#include <stdbool.h>

bool OwZonesOn(void);                    // SMW_OW_ZONES=1, open world, offline simultaneous play.
// Draw hooks main.c gives: draw runs the PPU for the zone that just ran, capture/restore keep the shown zone's image.
typedef struct OwZonesHooks { void (*draw)(void); void (*capture)(void); void (*restore)(void); } OwZonesHooks;
// One frame of every zone. inputs: players 1 and 2 in bits 0-23 and the plugged-controller bits as main.c builds them.
void OwZonesFrame(uint32_t inputs, const OwZonesHooks *hooks);
void OwZonesNoteEdit(int wx, int wy, uint8_t tile);  // OwSetTile: an edit at world (wx, wy) in the zone that is running.
void OwZonesSelfCheck(uint32_t inputs);  // SMW_OW_SELFCHECK=1: multi-zone save/load round trip.
bool OwZonesPad(uint32_t *inputs);       // SMW_OW_ZONES_WALK=1: scripted pads for two players; false when not enabled.

#endif
