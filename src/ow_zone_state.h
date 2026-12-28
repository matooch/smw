#ifndef OW_ZONE_STATE_H
#define OW_ZONE_STATE_H
#include "ow_players.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>

enum { kMaxZones = kOwPlayers };  // Everybody can be somewhere else.
typedef struct ZoneMeta {
  uint8_t used, nslots, coop_ok, arena;  // arena: as g_ow.arena.
  int8_t slot_player[kOwPlayers];
  int32_t wx[kOwPlayers], wy[kOwPlayers], x0, y0;
  uint32_t cursor;
} ZoneMeta;

typedef struct Meta {
  uint32_t frame, clock, started, head, restored;
  ZoneMeta zone[kMaxZones];
  uint8_t lives[kOwPlayers];
  uint8_t here, seen, pad[2];  // Ticket 248, a bit per player: who is in the world, and who has a place of their own in it.
} Meta;

// Internal ring format. Each occupied slot has exactly one fixed-size engine image.
// The shared edit store stays outside the ring.
static inline size_t OwZoneBytes(const Meta *m, size_t stride) {
  size_t size = sizeof(*m);
  for (int z = 0; z < kMaxZones; z++)
    if (m->zone[z].used) size += stride;
  return size;
}

static inline void OwZoneTransfer(Meta *m, uint8_t *images[kMaxZones], size_t stride, uint8_t *bytes, int load) {
  if (load) memcpy(m, bytes, sizeof(*m));
  else memcpy(bytes, m, sizeof(*m));
  bytes += sizeof(*m);
  for (int z = 0; z < kMaxZones; z++) {
    if (!m->zone[z].used) continue;
    if (load) memcpy(images[z], bytes, stride);
    else memcpy(bytes, images[z], stride);
    bytes += stride;
  }
}
#endif
