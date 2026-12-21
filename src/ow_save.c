#include "ow_save.h"
#include <string.h>
#include "ow_gen2.h"
#include "ow_hp.h"
#include "ow_items.h"
#include "ow_rebase.h"
#include "ow_world.h"

static const uint8_t kMagic[5] = { 'S', 'M', 'W', 'O', 'W' };
enum { kHead = 5 + 1 + 8 + 8 + 4, kInvBytes = 2 * kOwSlots + 3, kEditBytes = 5 };  // Version 4 (ticket 102): window_y0, edits with a u16 row.

static uint32_t Fnv(const uint8_t *p, size_t n) {
  uint32_t h = 2166136261u;
  while (n--)
    h = (h ^ *p++) * 16777619u;
  return h;
}
static void Put(uint8_t *p, uint64_t v, int n) { for (int i = 0; i < n; i++) p[i] = (uint8_t)(v >> 8 * i); }
static uint64_t Get(const uint8_t *p, int n) { uint64_t v = 0; for (int i = 0; i < n; i++) v |= (uint64_t)p[i] << 8 * i; return v; }

size_t OwSaveSerialise(const OwSaveData *d, uint8_t *out, size_t cap) {
  size_t n = kHead + 4 * kInvBytes + 4 + (size_t)d->edits.count * kEditBytes + 4;
  if (cap < n || d->edits.count > kOwMaxEdits)
    return 0;
  uint8_t *p = out;
  memcpy(p, kMagic, 5), p[5] = kOwSaveVersion, p += 6;
  Put(p, d->seed, 8), Put(p + 8, d->window_x0, 2), Put(p + 10, d->window_y0, 2), Put(p + 12, d->xpos, 2), Put(p + 14, d->ypos, 2), Put(p + 16, d->clock, 4), p += 20;
  for (int i = 0; i < 4; i++) {
    memcpy(p, d->inv[i].item, kOwSlots), memcpy(p + kOwSlots, d->inv[i].count, kOwSlots), p[2 * kOwSlots] = d->inv[i].selected;
    p[2 * kOwSlots + 1] = d->inv[i].equip, p[2 * kOwSlots + 2] = d->hp[i];
    p += kInvBytes;
  }
  Put(p, d->edits.count, 4), p += 4;
  for (uint32_t i = 0; i < d->edits.count; i++, p += kEditBytes)
    Put(p, d->edits.e[i].x, 2), Put(p + 2, d->edits.e[i].y, 2), p[4] = d->edits.e[i].tile;
  Put(p, Fnv(out, n - 4), 4);
  return n;
}

const char *OwSaveParse(const uint8_t *in, size_t n, uint64_t seed, OwSaveData *out) {
  if (n < 5 + 1 || memcmp(in, kMagic, 5))  // The size check below rejects anything shorter than the header.
    return "not an open-world save (or truncated)";
  if (in[5] >= 1 && in[5] < kOwSaveVersion)  // Ticket 102: versions 1-3 describe the old generator's world; their edits mean nothing now.
    return "saved by an older version, for the old world (it is kept as .bad)";
  if (in[5] != kOwSaveVersion)
    return "unknown save version";
  if (n < kHead + 4 * kInvBytes + 4 + 4)
    return "not an open-world save (or truncated)";
  uint32_t count = (uint32_t)Get(in + kHead + 4 * kInvBytes, 4);
  if (count > kOwMaxEdits || n != kHead + 4 * kInvBytes + 4 + (size_t)count * kEditBytes + 4)
    return "wrong size (truncated or damaged)";
  if (Get(in + n - 4, 4) != Fnv(in, n - 4))
    return "checksum mismatch";
  memset(out, 0, sizeof(*out));
  out->seed = Get(in + 6, 8);
  out->window_x0 = (uint16_t)Get(in + 14, 2);
  out->window_y0 = (uint16_t)Get(in + 16, 2);
  out->xpos = (uint16_t)Get(in + 18, 2);
  out->ypos = (uint16_t)Get(in + 20, 2);
  out->clock = (uint32_t)Get(in + 22, 4);
  if (out->seed != seed)
    return "saved for a different seed";
  if (out->window_x0 % kOwRebaseCols || out->window_x0 > kOwWorldW - kOwWindowW)
    return "bad window position";
  if (out->window_y0 > kOwWorldRows - kOwWindowH)
    return "bad window row";
  const uint8_t *p = in + kHead;
  for (int i = 0; i < 4; i++, p += kInvBytes) {
    memcpy(out->inv[i].item, p, kOwSlots), memcpy(out->inv[i].count, p + kOwSlots, kOwSlots), out->inv[i].selected = p[2 * kOwSlots];
    for (int s = 0; s < kOwSlots; s++)
      if ((p[s] && OwItem(p[s])->kind == kKindNone) || p[kOwSlots + s] > OwItem(p[s])->max_stack ||
          (p[s] == 0) != (p[kOwSlots + s] == 0))  // Any registry item (review 036: bars, picks, ... from crafting).
        return "bad inventory";
    if (out->inv[i].selected >= kOwHotbar)
      return "bad inventory";
    out->inv[i].equip = p[2 * kOwSlots + 1];
    out->hp[i] = p[2 * kOwSlots + 2];
    if ((out->inv[i].equip && OwItem(out->inv[i].equip)->kind != kKindPowerUp) || out->hp[i] > kOwMaxHp)
      return "bad equip or hp";
  }
  p += 4;
  out->edits.count = count;
  for (uint32_t i = 0; i < count; i++, p += kEditBytes) {
    OwEdit e = { (uint16_t)Get(p, 2), (uint16_t)Get(p + 2, 2), p[4], 0 };
    if (e.x >= kOwWorldW || e.y >= kOwWorldRows || e.tile >= kMatCount || (i && (uint32_t)(e.x << 16 | e.y) <= (uint32_t)(out->edits.e[i - 1].x << 16 | out->edits.e[i - 1].y)))
      return "bad edit list";
    out->edits.e[i] = e;
  }
  return NULL;
}
