#ifndef OW_ZONES_H
#define OW_ZONES_H

#include "ow_players.h"
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "ow_pad.h"
#include "ow_order.h"

struct ByteArray;
struct OwSaveData;
void OwZonesExport(struct OwSaveData *save);
void OwZoneFreePlayer(int player);
void OwZoneReturnHome(int player);
int OwZoneLives(int slot);
void OwZoneChangeLives(int slot, int delta);
// Wall-clock counters are presentation diagnostics only, never snapshot state.
typedef struct OwFrameStats {
  bool enabled;
  double run, draw, topology, rebase, spawn, replay, save, net, present;
  unsigned zones, rollbacks, windows, prefetched, holds;
} OwFrameStats;
extern OwFrameStats g_ow_stats;
double OwProfileTime(void);
bool OwZonesOn(void);
void OwZonesStopTerrain(void);
void OwZonesReset(void);
bool OwZonesReady(void);  // Every player has been placed after the boot, so the world can be saved in any game mode.
extern bool g_ow_hidden_draw;  // Render only, including replay.
bool OwZoneMapPosition(int player, int *x, int *y);
bool OwZoneInArena(int player);
int OwZoneLocalPlayer(void);  // Render only.
int OwZonePlayer(int slot);
int OwZoneSlots(void);
void OwZonesRested(void);
bool OwZonesAsleep(int *asleep, int *total);  // How many in the world lie in bed. False: nobody does.
bool OwPrimaryZone(void);  // Shared simulation runs once per round, including after player transfers.
void OwZonesSave(struct ByteArray *out);
void OwZonesLoad(const struct ByteArray *in);
uint32_t OwZonesHash(void);
// Draw hooks main.c gives: draw runs the PPU for the zone that just ran, capture/restore keep the shown zone's image.
typedef struct OwZonesHooks { void (*draw)(int panes); void (*capture)(void); void (*restore)(void); } OwZonesHooks;
// One frame of every zone. inputs: players 1 and 2 in bits 0-23 and the plugged-controller bits as main.c builds them.
void OwZonesOnline(uint32_t pads, const uint16_t extra[kOwPlayers - 2], uint8_t apu, const OwPad ow[kOwPlayers], uint8_t here, const OwOrder *order, bool replay, int local, const OwZonesHooks *hooks);
bool OwZonesReadySnapshot(const struct ByteArray *in);
size_t OwZonesPackWorld(const struct ByteArray *in, uint8_t *out);
bool OwZonesUnpackWorld(const uint8_t *p, size_t n);
void OwZonesFrame(uint32_t inputs, const OwZonesHooks *hooks);
void OwZonesNoteEdit(int wx, int wy, uint8_t tile);  // OwSetTile: an edit at world (wx, wy) in the zone that is running.
void OwZonesSelfCheck(uint32_t inputs);  // SMW_OW_SELFCHECK=1: multi-zone save/load round trip.
bool OwZonesPad(uint32_t *inputs);       // SMW_OW_ZONES_WALK=1: scripted pads for two players; false when not enabled.

#endif
