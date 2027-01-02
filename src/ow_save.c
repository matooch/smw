#include "ow_save.h"
#include "ow_scene.h"
#include "ow_village.h"
#include <stdlib.h>
#include <string.h>
#include "ow_gen2.h"
#include "ow_hp.h"
#include "ow_house.h"
#include "ow_items.h"
#include "ow_lesson.h"
#include "ow_rebase.h"
#include "ow_world.h"

static const uint8_t kMagic[5] = { 'S', 'M', 'W', 'O', 'W' }, kRegionMagic[5] = { 'S', 'M', 'W', 'R', 'G' }, kBundleMagic[5] = { 'S', 'M', 'W', 'B', 'N' };
enum { kHead = 5 + 1 + 8 + 4 + 2 + 2 + 2 + 4, kInvBytes = 2 * kOwSlots + 3, kHeadV4 = 5 + 1 + 8 + 8 + 4, kEditBytesV4 = 5 };

static uint32_t Fnv(const uint8_t *p, size_t n) {
  uint32_t h = 2166136261u;
  while (n--)
    h = (h ^ *p++) * 16777619u;
  return h;
}
static void Put(uint8_t *p, uint64_t v, int n) { for (int i = 0; i < n; i++) p[i] = (uint8_t)(v >> 8 * i); }
static uint64_t Get(const uint8_t *p, int n) { uint64_t v = 0; for (int i = 0; i < n; i++) v |= (uint64_t)p[i] << 8 * i; return v; }

static void PutInv(uint8_t *p, const OwSaveData *d) {
  for (int i = 0; i < 4; i++) {
    memcpy(p, d->inv[i].item, kOwSlots), memcpy(p + kOwSlots, d->inv[i].count, kOwSlots), p[2 * kOwSlots] = d->inv[i].selected;
    p[2 * kOwSlots + 1] = d->inv[i].equip, p[2 * kOwSlots + 2] = d->hp[i];
    p += kInvBytes;
  }
}

// Reads the 4 inventories at p into out; a reason if they are not valid.
static const char *GetInv(const uint8_t *p, OwSaveData *out) {
  for (int i = 0; i < 4; i++, p += kInvBytes) {
    memcpy(out->inv[i].item, p, kOwSlots), memcpy(out->inv[i].count, p + kOwSlots, kOwSlots), out->inv[i].selected = p[2 * kOwSlots];
    for (int s = 0; s < kOwSlots; s++)
      if (OwItem(p[s])->kind == kKindKey || (p[s] && OwItem(p[s])->kind == kKindNone) || p[kOwSlots + s] > OwItem(p[s])->max_stack ||
          (p[s] == 0) != (p[kOwSlots + s] == 0))  // Any registry item (review 036: bars, picks, ... from crafting).
        return "bad inventory";
    if (out->inv[i].selected >= kOwHotbar)
      return "bad inventory";
    out->inv[i].equip = p[2 * kOwSlots + 1];
    out->hp[i] = p[2 * kOwSlots + 2];
    if ((out->inv[i].equip && OwItem(out->inv[i].equip)->kind != kKindPowerUp) || out->hp[i] > kOwMaxHp)
      return "bad equip or hp";
  }
  return NULL;
}

// The world and players 1-4.
static size_t PutBody(const OwSaveData *d, uint8_t *out, size_t cap) {
  if (d->no_build.count > kOwMaskWords || d->refill.count > kOwRefillN || d->chests.used > kChestMax || d->folks.villages > kStandingMax)
    return 0;
  size_t nfolk = 0;
  for (int i = 0; i < kFolkMax; i++) nfolk += d->folks.rec[i].used;
  if (d->wells.count > kWellMax || d->wells.pipes > kPipeMax) return 0;
  size_t nyoshi = 0;
  for (int i = 0; i < kYoshiMax; i++) nyoshi += d->yoshis.rec[i].stage != kYoshiNone;
  static uint8_t work[kOwJobsBytes + kOwPlansBytes + 4 + kFlowSaveBytes];
  size_t nwork = OwJobsPut(work, &d->jobs);
  nwork += OwPlansPut(work + nwork, &d->plans);
  memcpy(work + nwork, d->hp_max, 4), nwork += 4;
  nwork += OwFlowPut(work + nwork, &d->flow);
  size_t nhaunt = 0;
  for (int i = 0; i < kHauntMax; i++) nhaunt += d->towns.haunts.rec[i].state != kHauntFree;
  size_t n = kOwWonBytes + kOwSettleBytes + kOwQuestBytes + 3 + 4 + nwork + 5 + nhaunt * kOwHauntBytes + kOwTownBytes + kOwLightBytes + kMapBytes + 1 + 1 + d->wells.pipes * kPipeBytes + 5 + nyoshi * kYoshiBytes + kWellBytes + kSatchelBytes + kFarmBytes + kHead + 4 * (kInvBytes + kOwRecordBytes) + kOwDialogueBytes + kOwClaimBytes + kOwRaidBytes + kOwRefillHeadBytes + (size_t)d->refill.count * kOwRefillEntryBytes +
             4 + d->chests.used * kChestBytes + 2 + 4 + d->no_build.count * kOwMaskBytes + kOwStoryBytes + kOwBedBytes + kOwMarketBytes + kOwBossBytes +
             4 + nfolk * kOwFolkBytes + 4 + d->folks.villages * kOwStandingBytes + kFortSaveBytes + kOwAccBytes + kFortPlaceBytes + 4 + (size_t)d->nregions * 8 + 4;
  if (cap < n)
    return 0;
  uint8_t *p = out;
  memcpy(p, kMagic, 5), p[5] = kOwSaveVersion, p += 6;
  Put(p, d->seed, 8), Put(p + 8, (uint32_t)d->window_x0, 4), Put(p + 12, d->window_y0, 2), Put(p + 14, d->xpos, 2), Put(p + 16, d->ypos, 2), Put(p + 18, d->clock, 4), p += 22;
  PutInv(p, d), p += 4 * kInvBytes;
  for (int i = 0; i < 4; i++, p += kOwRecordBytes) {
    const OwPlayerRecord *r = &d->player[i];
    p[0] = r->zone, p[1] = r->lives;
    Put(p + 2, (uint32_t)r->x0, 4), Put(p + 6, r->y0, 2), Put(p + 8, r->x, 2), Put(p + 10, r->y, 2);
    Put(p + 12, r->coins, 4);
  }
  const OwDialogue *talk = &d->dialogue;
  for (int i = 0; i < 4; i++, p += 8)
    Put(p, talk->player[i].npc, 4), Put(p + 4, talk->player[i].line, 2), Put(p + 6, talk->player[i].cursor, 2);
  for (int i = 0; i < kOwTalkSites; i++, p += 8)
    Put(p, (uint32_t)talk->left[i], 4), Put(p + 4, talk->count[i], 4);
  Put(p, talk->next, 4), p += 4;
  for (int i = 0; i < 4; i++, p += 5)
    Put(p, (uint32_t)d->claims.left[i], 4), p[4] = d->claims.house[i];
  for (int i = 0; i < kOwSavedSeats; i++, p += 12) {
    const OwRaid *r = &d->raids.sites[i];
    Put(p, (uint32_t)r->left, 4), Put(p + 4, r->night, 4), Put(p + 8, r->survivors, 2);
    p[10] = r->keys;
    p[11] = r->horns;
  }
  Put(p, d->raids.forced, 4), p += 4;
  Put(p, d->refill.day, 4), Put(p + 4, d->refill.count, 4), p += 8;  // Ticket 132: the coin block refill table.
  for (uint32_t i = 0; i < d->refill.count; i++, p += 12) {
    const OwRefillEntry *e = &d->refill.e[i];
    Put(p, (uint32_t)e->x, 4), Put(p + 4, (uint32_t)e->y, 4), Put(p + 8, e->day, 4);
  }
  Put(p, d->chests.used, 4), p += 4;
  for (uint32_t i = 0; i < d->chests.used; i++, p += kChestBytes) {
    const OwChest *c = &d->chests.entries[i];
    Put(p, (uint32_t)c->x, 4), Put(p + 4, c->y, 4);
    memcpy(p + 8, c->item, kChestSlots);
    memcpy(p + 8 + kChestSlots, c->count, kChestSlots);
  }
  *p++ = 0, *p++ = 0;  // Version 16 had puzzle parts here.
  Put(p, d->no_build.count, 4), p += 4;
  for (uint32_t i = 0; i < d->no_build.count; i++, p += kOwMaskBytes) {
    const OwMaskWord *w = &d->no_build.words[i];
    Put(p, (uint32_t)w->x, 4), Put(p + 4, w->y, 4), Put(p + 8, w->bits, 4);
  }
  *p++ = d->found;
  *p++ = d->beaten;
  *p++ = d->castle_open;
  for (int i = 0; i < 4; i++)
    *p++ = d->player[i].keys;
  for (int i = 0; i < 4; i++, p += kOwBedEntryBytes) {  // Ticket 133: the bed respawn points.
    Put(p, (uint32_t)d->beds.x[i], 4);
    Put(p + 4, (uint32_t)d->beds.y[i], 4);
    p[8] = d->beds.valid[i] | d->lesson[i] << 1;
  }
  for (int i = 0; i < 4; i++) {
    *p++ = d->inv[i].helm;
    *p++ = d->inv[i].vest;
  }
  Put(p, talk->day, 4), Put(p + 4, talk->used, 4), p += 8;
  for (int i = 0; i < kOwTalkSites; i++, p += 16) {
    const struct OwPurse *a = &talk->purse[i];
    Put(p, a->npc, 4), Put(p + 4, (uint32_t)a->left, 4);
    for (int j = 0; j < 4; j++) Put(p + 8 + j * 2, a->spent[j], 2);
  }
  p[0] = d->gate_open, p[1] = d->bowser_beaten, Put(p + 2, d->minis, 2);
  for (int i = 0; i < 4; i++)
    Put(p + 4 + 2 * i, d->rewards[i], 2), Put(p + 14 + 2 * i, d->rewards[i] >> 16, 2);
  Put(p + 12, d->minis >> 16, 2);
  p += kOwBossBytes;
  Put(p, nfolk, 4), p += 4;  // Ticket 160.
  for (int i = 0; i < kFolkMax; i++) {
    const OwFolk *a = &d->folks.rec[i];
    if (!a->used) continue;
    Put(p, (uint32_t)a->left, 4), Put(p + 4, a->died, 4), Put(p + 8, a->hurt, 4), Put(p + 12, a->day, 4), Put(p + 16, a->gen, 2);
    p[18] = a->home;
    memcpy(p + 19, a->points, 4), memcpy(p + 23, a->did, 4);
    p[27] = a->wound, p[28] = (a->grudge & 15) | a->away << 4;
    memcpy(p + 29, a->tier, 4);
    p += kOwFolkBytes;
  }
  Put(p, d->folks.villages, 4), p += 4;
  for (uint32_t i = 0; i < d->folks.villages; i++, p += kOwStandingBytes) {
    const OwStanding *s = &d->folks.village[i];
    Put(p, (uint32_t)s->left, 4);
    for (int j = 0; j < 4; j++) Put(p + 4 + 4 * j, s->warned[j], 4), Put(p + 20 + 4 * j, s->since[j], 4);
    memcpy(p + 36, s->debt, 4);
  }
  OwFortPut(&d->forts, p), p += kFortSaveBytes;
  for (int i = 0; i < 4; i++, p += 2)
    memcpy(p, d->inv[i].acc, 2);
  Put(p, d->key_clock, 4), p += 4;
  for (int i = 0; i < kFortMax; i++, p += 2)
    Put(p, d->forts.place[i], 2);
  // Empty slots too, so allocation order survives a reload.
  for (int i = 0; i < kFarmMax; i++, p += 16) {
    const OwPlot *a = &d->farm.plots[i];
    Put(p, (uint32_t)a->x, 4), Put(p + 4, a->planted, 4), Put(p + 8, a->watered, 4);
    Put(p + 12, a->y, 2), p[14] = a->seed, p[15] = a->flags;
  }
  for (int i = 0; i < 4; i++, p += 10) {
    const OwMeal *m = &d->farm.meals[i];
    Put(p, m->wait, 2), Put(p + 2, m->mining, 2), Put(p + 4, m->armor, 2), Put(p + 6, m->frost, 2);
    p[8] = m->food, p[9] = m->eating;
  }
  *p++ = d->satchels.difficulty;
  *p++ = d->satchels.used;
  for (int i = 0; i < kSatchelMax; i++, p += kBagBytes) {
    const OwSatchel *b = &d->satchels.bag[i];
    Put(p, (uint32_t)b->x, 4), Put(p + 4, b->born, 4), Put(p + 8, (uint16_t)b->y, 2);
    p[10] = b->owner, p[11] = b->death;
    memcpy(p + 12, b->item, kSatchelSlots);
    memcpy(p + 12 + kSatchelSlots, b->count, kSatchelSlots);
  }
  Put(p, d->wells.count, 4), p += 4;
  for (unsigned i = 0; i < kWellMax; i++, p += 4)
    Put(p, i < d->wells.count ? (uint32_t)d->wells.x[i] : 0, 4);
  *p++ = d->last_key;
  const OwExplored *map = &d->explored;
  Put(p, map->next, 4), p += 4;
  for (int i = 0; i < kMapPages; i++) {
    Put(p, (uint32_t)map->page[i], 4), p += 4;
    for (int j = 0; j < 32; j++, p += 2) Put(p, map->bits[i][j], 2);
  }
  Put(p, map->towns, 4), p += 4;
  for (int i = 0; i < kMapTowns; i++, p += 8)
    Put(p, (uint32_t)map->town_x[i], 4), Put(p + 4, map->town_y[i], 4);
  for (int i = 0; i < 4; i++, p += 8)
    Put(p, (uint32_t)map->pin_x[i], 4), Put(p + 4, map->pin_y[i], 4);
  Put(p, d->yoshis.last_id, 4), p[4] = nyoshi, p += 5;  // Ticket 171a: the dead too, so none comes back.
  for (int i = 0; i < kYoshiMax; i++) {
    const OwYoshi *a = &d->yoshis.rec[i];
    if (!a->stage) continue;
    Put(p, a->id, 4), Put(p + 4, a->born, 4), Put(p + 8, a->fed, 4), Put(p + 12, a->hurt, 4);
    Put(p + 16, (uint32_t)a->home_x, 4), Put(p + 20, (uint32_t)a->home_y, 4), Put(p + 24, (uint32_t)a->x, 4), Put(p + 28, (uint32_t)a->y, 4);
    p[32] = a->stage, p[33] = a->place, p[34] = a->owner, p[35] = a->color, p[36] = a->trait, p[37] = a->name, p[38] = a->meals, p[39] = a->wound;
    Put(p + 40, a->flee, 2), Put(p + 42, a->cooldown, 2);
    p += kYoshiBytes;
  }
  *p++ = d->wells.pipes;
  for (unsigned i = 0; i < d->wells.pipes; i++, p += kPipeBytes)
    Put(p, (uint32_t)d->wells.pipe[i].x, 4), Put(p + 4, (uint32_t)d->wells.pipe[i].y, 4);
  Put(p, (uint32_t)d->pipe_x, 4), p += 4;
  for (int i = 0; i < 4; i++, p += 4) Put(p, d->light_day[i], 4);
  *p++ = d->towns.count;
  for (int i = 0; i < kTownMax; i++) {
    const OwTownSite *s = &d->towns.site[i];
    Put(p, (uint32_t)s->x, 4), Put(p + 4, (uint32_t)s->y, 4), p[8] = s->founder;
    Put(p + 9, s->day, 4), Put(p + 13, s->arrivals, 2), p[15] = s->level, p += 16;
    for (int h = 0; h < kTownHomes; h++, p += kOwHomeBytes) {
      const OwResident *r = &s->home[h];
      Put(p, (uint32_t)r->from, 4), Put(p + 4, (uint32_t)r->bed_x, 4), Put(p + 8, (uint32_t)r->door_x, 4);
      Put(p + 12, (uint32_t)r->bed_y, 2), Put(p + 14, (uint32_t)r->floor, 2), Put(p + 16, r->gen, 2);
      p[18] = r->state, p[19] = r->home, p[20] = r->count, p[21] = r->bad, p[22] = -r->west, p[23] = r->east;
    }
  }
  Put(p, d->towns.haunts.day, 4), p[4] = nhaunt, p += 5;  // Ticket 088c.
  for (int i = 0; i < kHauntMax; i++) {
    const OwHaunt *h = &d->towns.haunts.rec[i];
    if (!h->state) continue;
    Put(p, (uint32_t)h->left, 4), Put(p + 4, (uint32_t)h->x, 4), Put(p + 8, (uint32_t)h->y, 4), Put(p + 12, h->since, 4), Put(p + 16, h->night, 4);
    p[20] = -h->west, p[21] = h->east, p[22] = -h->up, p[23] = h->down, p[24] = h->home, p[25] = h->state, p[26] = h->ghosts, p[27] = h->beaten, p[28] = h->helpers, p[29] = 0;
    p += kOwHauntBytes;
  }
  Put(p, nwork, 4), memcpy(p + 4, work, nwork), p += 4 + nwork;
  *p++ = d->rules;
  *p++ = d->pvp;  // v71 frees the top bit of rules for the nest and wreck.
  *p++ = d->rules2;
  for (int i = 0; i < 4 * kQuestSlots; i++, p += 8) {  // Ticket 231.
    const OwQuestEntry *q = &d->quests.e[i / kQuestSlots][i % kQuestSlots];
    Put(p, (uint32_t)q->left, 4), p[4] = q->home, p[5] = q->tier, p[6] = q->count, p[7] = q->used;
  }
  Put(p, d->settle.day, 4), Put(p + 4, (uint32_t)d->settle.left, 4);  // Ticket 237.
  p[8] = d->settle.here, p[9] = d->settle.news, p[10] = d->settle.trader, p[11] = d->settle.smith, p += kOwSettleBytes;
  for (int i = 0; i <= kOwKeyCount; i++, p += 4) Put(p, d->won_day[i], 4);  // Ticket 269.
  Put(p, d->nregions, 4), p += 4;
  for (uint32_t i = 0; i < d->nregions; i++, p += 8)
    Put(p, (uint32_t)d->regions[i][0], 4), Put(p + 4, (uint32_t)d->regions[i][1], 4);
  Put(p, Fnv(out, n - 4), 4);
  return n;
}

static bool RegionListFits(const uint8_t *in, size_t n, size_t pos) {
  if (n < pos + 8) return false;
  uint32_t count = Get(in + pos, 4);
  return count <= 1u << 24 && n == pos + 8 + (size_t)count * 8;
}

static const char *GetSized(const uint8_t *in, size_t n, uint64_t seed, OwSaveData *out, int chest_slots) {
  const size_t chest_bytes = 8 + 2 * chest_slots;
  if (n < 5 + 1 || memcmp(in, kMagic, 5))  // The size check below rejects anything shorter than the header.
    return "not an open-world save (or truncated)";
  if (in[5] >= 1 && in[5] < 4)  // Ticket 102: versions 1-3 describe the old generator's world; their edits mean nothing now.
    return "saved by an older version, for the old world (it is kept as .bad)";
  size_t stride = in[5] == 5 ? 0 : in[5] == 6 ? 12 : kOwRecordBytes;
  size_t records = 4 * stride + (in[5] >= 8 ? kOwDialogueBytes : 0) + (in[5] >= 9 ? kOwClaimBytes : 0) +
                   (in[5] >= 10 ? kOwRaidBytes : 0);
  if (in[5] < 5 || in[5] > kOwSaveVersion || in[5] == 39)  // 39: another branch's.
    return "unknown save version";
  if (n < kHead + records + 4 * kInvBytes + 4 + 4)
    return "not an open-world save (or truncated)";
  size_t offset = kHead + records + 4 * kInvBytes;
  uint32_t refill_n = 0, used = 0;
  bool has_refill = in[5] >= 11;
  // Both branches wrote v11. Prefer the integration branch's refill layout
  // if its region list fits exactly, otherwise try the chest-only layout.
  if (has_refill) {
    refill_n = Get(in + offset + 4, 4);
    if (in[5] == 11) {
      size_t pos = offset + kOwRefillHeadBytes + (size_t)refill_n * kOwRefillEntryBytes;
      has_refill = refill_n <= kOwRefillN && RegionListFits(in, n, pos);
      if (!has_refill) refill_n = 0;
    }
    if (refill_n > kOwRefillN) return "too many refills";
    if (has_refill) offset += kOwRefillHeadBytes + (size_t)refill_n * kOwRefillEntryBytes;
  }
  bool has_beds = in[5] >= 13;
  size_t regions = offset;
  if (in[5] >= 12 || (in[5] == 11 && !has_refill)) {
    if (n < offset + 4) return "truncated tables";
    used = Get(in + offset, 4);
    // Prefer installed v12 when both layouts fit. Ticket 133 wrote beds instead of chests.
    if (in[5] == 12 && (used > kChestMax || !RegionListFits(in, n, offset + 4 + used * chest_bytes))) {
      used = 0;
      has_beds = true;
    } else {
      if (used > kChestMax) return "too many chests";
      regions += 4 + used * chest_bytes;
    }
  }
  if (in[5] >= 16) {
    if (n < regions + 2) return "truncated tables";
    regions += 2 + in[regions + 1] * kOwPartBytes;  // The debug puzzle room of ticket 083 is gone.
  }
  uint32_t words = 0;
  size_t mask = regions;
  if (in[5] >= 15) {
    if (n < mask + 4) return "truncated no-build mask";
    words = Get(in + mask, 4);
    if (words > kOwMaskWords) return "oversized no-build mask";
    regions += 4 + words * kOwMaskBytes;
  }
  size_t story = regions;
  if (in[5] >= 14) regions += kOwStoryBytes;
  size_t beds = regions;
  if (has_beds) regions += kOwBedBytes;
  size_t market = regions;
  if (in[5] >= 17) regions += kOwMarketBytes;
  size_t bosses = regions;
  if (in[5] >= 18) regions += in[5] >= 71 ? kOwBossBytes : 12;
  size_t folks = regions, standings = 0;
  size_t folk_bytes = in[5] >= 61 ? kOwFolkBytes : 29;
  if (in[5] >= 19) {
    if (n < folks + 4 || Get(in + folks, 4) > kFolkMax) return "bad villager count";
    standings = folks + 4 + Get(in + folks, 4) * folk_bytes;
    if (n < standings + 4 || Get(in + standings, 4) > kStandingMax) return "bad village count";
    regions = standings + 4 + Get(in + standings, 4) * kOwStandingBytes;
  }
  size_t forts = regions;
  int nforts = in[5] >= 71 ? kFortMax : in[5] >= 70 ? 14 : in[5] >= 64 ? 13 : in[5] >= 38 ? kFortStory + 3 : kFortStory;  // Three ghost houses came with v38, two more places with v64.
  if (in[5] >= 20) regions += OwFortSaveBytes(nforts);
  size_t acc = regions;
  if (in[5] >= 21) regions += kOwAccBytes;
  size_t places = regions;
  if (in[5] >= 22) regions += 2 * nforts;
  size_t farm = regions;
  if (in[5] >= 23) regions += kFarmBytes;
  int bag_slots = in[5] >= 45 ? kSatchelSlots : kSatchelSlotsOld;  // Ticket 220.
  size_t satchels = 2 + kSatchelMax * (size_t)(12 + 2 * bag_slots);
  if (in[5] >= 24) regions += satchels;
  size_t wells = regions;
  if (in[5] >= 25) regions += kWellBytes;
  size_t last_key = regions;
  if (in[5] >= 27) regions++;
  size_t explored = regions;
  if (in[5] >= 32) regions += kMapBytes;
  size_t yoshis = regions, yoshi_bytes = in[5] >= 68 ? kYoshiBytes : kYoshiOldBytes;
  if (in[5] >= 33) {
    if (n < yoshis + 5 || in[yoshis + 4] > kYoshiMax) return "bad Yoshi count";
    regions += 5 + in[yoshis + 4] * yoshi_bytes;
  }
  size_t pipes = regions;
  if (in[5] >= 34) {
    if (n < pipes + 1 || in[pipes] > kPipeMax) return "bad pipe count";
    regions += 1 + in[pipes] * kPipeBytes;
  }
  size_t light = regions;
  if (in[5] >= 35) regions += kOwLightBytes;
  size_t towns = regions;
  size_t site = in[5] >= 37 ? kOwSiteBytes : 9;  // v36 had no people in them.
  if (in[5] >= 36) regions += 1 + kTownMax * site;
  size_t haunts = regions;
  if (in[5] >= 40) {
    if (n < haunts + 5 || in[haunts + 4] > kHauntMax) return "bad haunted home count";
    regions += 5 + in[haunts + 4] * kOwHauntBytes;
  }
  size_t work = regions, nwork = 0;
  if (in[5] >= 41) {
    if (n < work + 4 || (nwork = Get(in + work, 4)) > n - work - 4) return "bad work";
    regions += 4 + nwork;
  }
  size_t rules = regions;
  if (in[5] >= 71) {
    if (n < rules + 2 || in[rules + 1] > 1) return "bad rules number";
    regions += 2;
  } else if (in[5] >= 60) {
    if (n < rules + 1 || (in[rules] & (in[5] >= 67 ? 127 : 255)) > (in[5] >= 70 ? 127 : in[5] >= 69 ? 31 : 15)) return "bad rules number";
    regions++;
  }
  if (in[5] >= 74) {
    if (n <= regions || (in[regions] & ~kOwSlopes)) return "bad ground rules";
    regions++;
  }
  size_t quests = regions;
  if (in[5] >= 61) {
    if (n < quests + kOwQuestBytes) return "bad quests";
    regions += kOwQuestBytes;
  }
  size_t settle = regions;
  if (in[5] >= 63) {
    if (n < settle + kOwSettleBytes || in[settle + 8] >= 32 || in[settle + 9] > 5 || in[settle + 10] > 5 || in[settle + 11] > 5) return "bad village";
    regions += kOwSettleBytes;
  }
  size_t won = regions;
  if (in[5] >= 70) regions += kOwWonBytes;
  if (!RegionListFits(in, n, regions))
    return "wrong size (truncated or damaged)";
  if (Get(in + n - 4, 4) != Fnv(in, n - 4))
    return "checksum mismatch";
  memset(out, 0, sizeof(*out));
  // Claims, beds and travel destinations must be checked against this
  // save's terrain even when inspecting another world from the menu.
  out->rules = in[5] >= 71 ? in[rules] : in[5] >= 60 ? in[rules] & 127 : 0;
  out->rules2 = in[5] >= 74 ? in[rules + 2] : 0;
  out->pvp = in[5] >= 71 ? in[rules + 1] : in[5] >= 67 && in[rules] >> 7;
  for (int i = 0; in[5] >= 70 && i <= kOwKeyCount; i++) out->won_day[i] = Get(in + won + 4 * i, 4);
  OwWorldSetRules(out->rules);
  out->seed = Get(in + 6, 8);
  out->window_x0 = (int32_t)(uint32_t)Get(in + 14, 4);
  out->window_y0 = (uint16_t)Get(in + 18, 2);
  out->xpos = (uint16_t)Get(in + 20, 2);
  out->ypos = (uint16_t)Get(in + 22, 2);
  out->clock = (uint32_t)Get(in + 24, 4);
  if (out->seed != seed)
    return "saved for a different seed";
  if (out->window_x0 % kOwRebaseCols)
    return "bad window position";
  if (out->window_y0 > kOwWorldRows - kOwWindowH)
    return "bad window row";
  const char *why = GetInv(in + kHead, out);
  if (why)
    return why;
  for (int i = 0; records && i < 4; i++) {
    const uint8_t *q = in + kHead + 4 * kInvBytes + i * stride;
    OwPlayerRecord *r = &out->player[i];
    r->zone = q[0], r->lives = q[1];
    r->x0 = (int32_t)Get(q + 2, 4), r->y0 = Get(q + 6, 2);
    r->x = Get(q + 8, 2), r->y = Get(q + 10, 2);
    if (in[5] >= 7)
      r->coins = (uint32_t)Get(q + 12, 4);
    if (r->zone > kOwPlayers || r->x0 % kOwRebaseCols || r->y0 > kOwWorldRows - kOwWindowH)
      return "bad player window";
  }
  if (in[5] >= 8) {
    const uint8_t *q = in + kHead + 4 * (kInvBytes + stride);
    OwDialogue *talk = &out->dialogue;
    for (int i = 0; i < 4; i++, q += 8) {
      talk->player[i].npc = Get(q, 4);
      // V8 dialogue lines always had zero in their upper two bytes.
      OwTalk *t = &talk->player[i];
      t->line = Get(q + 4, 2);
      t->cursor = Get(q + 6, 2);
      int last = in[5] >= 62 ? kOwLineEnd - 1 : in[5] >= 41 ? kOwWishLine - 1 : in[5] >= 40 ? kOwJobLine - 1 : in[5] >= 37 ? kOwComingLine : in[5] >= 27 ? kOwCastleLine : in[5] >= 21 ? kOwFortLine : in[5] >= 19 ? kOwPaidLine : in[5] >= 10 ? kOwUpgrade : in[5] >= 9 ? kOwLiveLine : kOwSell;
      int limit = in[5] >= 19 ? kPages : 1;
      if (OwShopOpen(t->line)) limit = kOwSlots;
      if (t->line == kOwFortLine && in[5] >= 27) limit = kOwKeyCount + 1;
      if (t->line == kOwHouseLine) limit = kHouseAnswers;
      if (t->line > last || t->cursor >= limit)
        return "bad dialogue line";
    }
    for (int i = 0; i < kOwTalkSites; i++, q += 8) {
      talk->left[i] = (int32_t)(uint32_t)Get(q, 4);
      talk->count[i] = Get(q + 4, 4);
    }
    talk->next = Get(q, 4);
    if (talk->next >= kOwTalkSites)
      return "bad dialogue cursor";
  }
  if (in[5] >= 9) {
    const uint8_t *claim = in + kHead + records + 4 * kInvBytes - kOwClaimBytes - (in[5] >= 10 ? kOwRaidBytes : 0);
    for (int i = 0; i < 4; i++, claim += 5) {
      if (!claim[4]) continue;
      int32_t left = (int32_t)(uint32_t)Get(claim, 4);
      if (left < INT32_MIN + 1024 || left > INT32_MAX - 1024) return "bad village";
      OwVillage v = OwVillageAt(seed, left);
      if (left != v.left || claim[4] > v.count) return "bad house";
      for (int j = 0; j < i; j++)
        if (out->claims.house[j] == claim[4] && out->claims.left[j] == left) return "duplicate house";
      out->claims.left[i] = left;
      out->claims.house[i] = claim[4];
    }
  }
  if (in[5] >= 10) {
    const uint8_t *q = in + kHead + records + 4 * kInvBytes - kOwRaidBytes;
    for (int i = 0; i < kOwSavedSeats; i++, q += 12) {
      OwRaid *r = &out->raids.sites[i];
      r->left = (int32_t)Get(q, 4);
      r->night = Get(q + 4, 4);
      // Former nine-bit mask: older saves have zero in both high bytes.
      r->survivors = Get(q + 8, 2);
      r->keys = q[10];
      r->horns = q[11];
      if (r->keys > 7 || r->horns > 2 || (!r->night && r->survivors)) return "bad raid";
    }
    out->raids.forced = Get(q, 4);
  }
  if (has_refill) {
    const uint8_t *q = in + kHead + records + 4 * kInvBytes;
    out->refill.day = (uint32_t)Get(q, 4), q += 8;
    for (uint32_t i = 0; i < refill_n; i++, q += 12) {
      out->refill.e[i].x = (int32_t)Get(q, 4);
      out->refill.e[i].y = (int32_t)Get(q + 4, 4);
      out->refill.e[i].day = (uint32_t)Get(q + 8, 4);
    }
    out->refill.count = refill_n;
  }
  out->chests.used = used;
  for (uint32_t i = 0; i < used; i++) {
    const uint8_t *q = in + offset + 4 + i * chest_bytes;
    OwChest *c = &out->chests.entries[i];
    c->x = (int32_t)Get(q, 4);
    c->y = (int32_t)Get(q + 4, 4);
    if ((uint32_t)c->y >= kOwWorldRows) return "bad chest row";
    for (uint32_t j = 0; j < i; j++)
      if (out->chests.entries[j].x == c->x && out->chests.entries[j].y == c->y)
        return "duplicate chest";
    memcpy(c->item, q + 8, chest_slots);
    memcpy(c->count, q + 8 + chest_slots, chest_slots);
    for (int j = 0; j < kChestSlots; j++) {
      int id = c->item[j], amount = c->count[j];
      if (OwItem(id)->kind == kKindKey || (!id != !amount) || amount > (id == kChestCoins ? kOwMaxStack : OwItem(id)->max_stack))
        return "bad chest stack";
    }
  }
  for (uint32_t i = 0; i < words; i++) {
    const uint8_t *q = in + mask + 4 + i * kOwMaskBytes;
    OwMaskWord *w = &out->no_build.words[i];
    w->x = (int32_t)Get(q, 4), w->y = (int32_t)Get(q + 4, 4), w->bits = Get(q + 8, 4);
    if ((w->x & 31) || (unsigned)w->y >= kOwWorldRows || !w->bits ||
        (i && (w->y < w[-1].y || (w->y == w[-1].y && w->x <= w[-1].x))))
      return "invalid no-build mask";
  }
  out->no_build.count = words;
  if (in[5] >= 20 && !OwFortGet(&out->forts, in + forts, nforts))
    return "bad stronghold";
  if (in[5] == 20 || in[5] == 21)
    out->forts.place[0] = OwFortChoose(seed, 0, NULL, false);
  for (int i = 0; in[5] >= 22 && i < nforts; i++)
    if ((out->forts.place[i] = Get(in + places + 2 * i, 2)) > 2 * kFortPlaces)
      return "bad stronghold place";
  if (in[5] >= 14) {
    const uint8_t *q = in + story;
    out->found = q[0], out->beaten = q[1], out->castle_open = q[2];
    if (out->found > kOwAllKeys || (out->beaten & ~out->found) ||
        out->castle_open != (out->beaten == kOwAllKeys))
      return "bad story progress";
    for (int i = 0; i < 4; i++) {
      out->player[i].keys = q[3 + i];
      if (out->player[i].keys != out->beaten)
        return "bad shared keys";
    }
  }
  if (in[5] >= 17) {
    const uint8_t *q = in + market;
    for (int i = 0; i < 4; i++) {
      out->inv[i].helm = *q++;
      out->inv[i].vest = *q++;
      if ((out->inv[i].helm && OwItem(out->inv[i].helm)->kind != kKindHelm) ||
          (out->inv[i].vest && OwItem(out->inv[i].vest)->kind != kKindVest)) return "bad armor";
    }
    OwDialogue *d = &out->dialogue;
    d->day = Get(q, 4), d->used = Get(q + 4, 4), q += 8;
    if (d->used > kOwTalkSites) return "bad purse count";
    for (unsigned i = 0; i < d->used; i++, q += 16) {
      struct OwPurse *a = &d->purse[i];
      a->npc = Get(q, 4), a->left = (int32_t)Get(q + 4, 4);
      for (int j = 0; j < 4; j++) {
        a->spent[j] = Get(q + 8 + j * 2, 2);
        if (a->spent[j] > 380) return "bad purse";
      }
    }
  }
  if (in[5] >= 18) {
    const uint8_t *q = in + bosses;
    out->gate_open = q[0], out->bowser_beaten = q[1], out->minis = Get(q + 2, 2) | (in[5] >= 71 ? Get(q + 12, 2) << 16 : 0);
    if (in[5] < 64)  // Three houses then: their "found" bits lay where house four's "beaten" is now.
      out->minis = (out->minis & 15) | (out->minis >> 4 & 7) << 6;  // Where kOwMiniHouse is now.
    if (out->gate_open > out->castle_open || out->bowser_beaten > out->gate_open)
      return "bad boss progress";
    for (int i = 0; i < 4; i++) {
      out->rewards[i] = Get(q + 4 + 2 * i, 2) | (in[5] >= 71 ? Get(q + 14 + 2 * i, 2) << 16 : 0);
      if (out->rewards[i] & ~OwStoryWon(out->beaten, out->gate_open, out->bowser_beaten, out->minis))
        return "reward for an unbeaten boss";
    }
  }
  if (in[5] >= 21) {
    const uint8_t *q = in + acc;
    for (int i = 0; i < 4; i++, q += 2) {
      uint8_t *worn = memcpy(out->inv[i].acc, q, 2);
      if ((worn[0] && OwItem(worn[0])->kind != kKindAccessory) || (worn[1] && OwItem(worn[1])->kind != kKindAccessory) ||
          (worn[0] && worn[0] == worn[1]))
        return "bad accessories";
    }
    out->key_clock = Get(q, 4);
    if (in[5] >= 27) {
      out->last_key = in[last_key];
      if (out->last_key && !(out->last_key == kOwCastle ? out->gate_open : out->beaten & OwStoryBit(out->last_key))) return "bad last key";
    } else if (out->key_clock) {
      // Older worlds did not record order. Assume normal progression.
      for (int i = 1; i <= kOwKeyCount; i++)
        if (out->beaten & OwStoryBit(i)) out->last_key = i;
    }
    // Old guide pages pointed at the current objective without recording its number.
    if (in[5] < 27) {
      int fort = OwStoryNextFort(out->beaten);
      for (int i = 0; i < 4; i++) {
        OwTalk *t = &out->dialogue.player[i];
        if (t->line == kOwFortLine) {
          if (fort) t->cursor = fort;
          else t->line = kOwGateLine;
        }
      }
    }
    if (out->key_clock && !out->beaten)
      return "key without a beaten boss";
  }
  if (in[5] >= 32) {
    OwExplored *map = &out->explored;
    const uint8_t *q = in + explored;
    map->next = Get(q, 4), q += 4;
    if (map->next >= kMapPages - 2) return "bad map page";
    for (int i = 0; i < kMapPages; i++) {
      map->page[i] = (int32_t)Get(q, 4), q += 4;
      for (int j = 0; j < 32; j++, q += 2) map->bits[i][j] = Get(q, 2);
    }
    map->towns = Get(q, 4), q += 4;
    if (map->towns > kMapTowns) return "bad town count";
    for (int i = 0; i < kMapTowns; i++, q += 8) {
      map->town_x[i] = (int32_t)Get(q, 4), map->town_y[i] = Get(q + 4, 4);
      if ((unsigned)map->town_y[i] >= kOwWorldRows) return "bad town row";
    }
    for (int i = 0; i < 4; i++, q += 8) {
      map->pin_x[i] = (int32_t)Get(q, 4), map->pin_y[i] = Get(q + 4, 4);
      if ((unsigned)map->pin_y[i] > kOwWorldRows) return "bad pin row";
    }
  }
  if (in[5] >= 35) {
    out->pipe_x = (int32_t)Get(in + light, 4);
    if (out->pipe_x && (!out->castle_open || out->pipe_x < kOwGen2MinCx * kOwChunk || out->pipe_x >= kOwGen2MaxCx * kOwChunk)) return "bad travel pipe";
    for (int i = 0; i < 4; i++)
      out->light_day[i] = Get(in + light + 4 + 4 * i, 4);
  }
  if (in[5] >= 36) {
    const uint8_t *q = in + towns + 1;
    if (in[towns] > kTownMax) return "bad town count";
    for (int i = 0; i < in[towns]; i++, q += site) {
      int32_t x = (int32_t)Get(q, 4), y = (int32_t)Get(q + 4, 4);
      if (x < kOwGen2MinCx * kOwChunk || x >= kOwGen2MaxCx * kOwChunk || (uint32_t)y >= kOwWorldRows || q[8] >= kOwPlayers ||
          !OwTownAdd(&out->towns, x, y, q[8])) return "bad town";
      OwTownSite *s = &out->towns.site[i];
      s->day = out->clock / kOwDayFrames;
      if (in[5] < 37) continue;
      s->day = Get(q + 9, 4), s->arrivals = Get(q + 13, 2), s->level = q[15];
      if (s->level < 1 || s->level > 3) return "bad town";
      for (int h = 0; h < kTownHomes; h++) {
        const uint8_t *e = q + 16 + h * kOwHomeBytes;
        if (!e[18]) continue;
        OwResident *r = &s->home[h];
        *r = (OwResident){.from = (int32_t)(uint32_t)Get(e, 4), .bed_x = (int32_t)(uint32_t)Get(e + 4, 4), .door_x = (int32_t)(uint32_t)Get(e + 8, 4),
                          .bed_y = Get(e + 12, 2), .floor = Get(e + 14, 2), .gen = Get(e + 16, 2),
                          .state = e[18], .home = e[19], .count = e[20], .bad = e[21], .west = -(int)e[22], .east = e[23]};
        bool lived = r->state == kHomeLived;
        if (r->state > kHomeLived || r->home >= 5 || r->count < 1 || r->count > 5 || r->home >= r->count || r->bad > 2 || e[22] > kTownWalk || e[23] > kTownWalk ||
            (lived && (llabs((long long)r->bed_x - x) > 2 * kTownReach || llabs((long long)r->door_x - x) > 2 * kTownReach ||
                       r->bed_y < 4 || r->bed_y >= kOwWorldRows || r->floor < 4 || r->floor >= kOwWorldRows))) return "bad resident";
      }
    }
  }
  out->towns.haunts.day = in[5] >= 40 ? Get(in + haunts, 4) : out->clock / kOwDayFrames;  // In an older world, homes empty for longer have had their chance.
  for (int i = 0; in[5] >= 40 && i < in[haunts + 4]; i++) {
    const uint8_t *q = in + haunts + 5 + i * kOwHauntBytes;
    OwHaunt h = {.left = (int32_t)(uint32_t)Get(q, 4), .x = (int32_t)(uint32_t)Get(q + 4, 4), .y = (int32_t)(uint32_t)Get(q + 8, 4),
                 .since = Get(q + 12, 4), .night = Get(q + 16, 4), .west = -(int)q[20], .east = q[21], .up = -(int)q[22], .down = q[23],
                 .home = q[24], .state = q[25], .ghosts = q[26], .beaten = q[27], .helpers = q[28]};
    if (h.state < kHauntEmpty || h.state > kHauntCleared || (h.home >= 5 && h.home != kHauntTownHome) || q[20] > 24 || q[21] > 24 || q[22] > 12 || q[23] > 12 ||
        (h.state >= kHauntHaunted ? h.ghosts < 2 || h.ghosts > 3 : h.ghosts > 3) || h.beaten >> 3 || (uint32_t)h.y >= kOwWorldRows ||
        h.x < h.left || (int64_t)h.x - h.left > 2 * kTownReach) return "bad haunted home";
    out->towns.haunts.rec[i] = h;
  }
  if (in[5] >= 41) {
    size_t jobs = OwJobsGet(&out->jobs, in + work + 4, nwork, in[5] == 41 ? 21 : kOwJobBytes);
    size_t used = jobs + (!jobs || in[5] == 41 ? 0 : OwPlansGet(&out->plans, in + work + 4 + jobs, nwork - jobs));
    if (jobs && in[5] >= 44) {  // Ticket 216: the hearts, behind the plans.
      if (nwork < used + 4) return "bad work";
      memcpy(out->hp_max, in + work + 4 + used, 4), used += 4;
    }
    size_t flow = jobs && in[5] >= 50 ? OwFlowGet(&out->flow, in + work + 4 + used, nwork - used) : 0;
    if (!jobs || (in[5] >= 50 && !flow) || used + flow != nwork) return "bad work";
  }
  for (int i = 0; i < 4; i++) {  // Older worlds keep 10 hearts.
    if (in[5] < 44) out->hp_max[i] = kOwMaxHp;
    int max = out->hp_max[i] ? out->hp_max[i] : kOwStartHp;  // 0: never played.
    if (max > kOwMaxHp || out->hp[i] > max) return "bad hearts";
  }
  for (int i = 0; in[5] >= 61 && i < 4 * kQuestSlots; i++) {
    const uint8_t *q = in + quests + 8 * i;
    OwQuestEntry e = {.left = (int32_t)(uint32_t)Get(q, 4), .home = q[4], .tier = q[5], .count = q[6], .used = q[7]};
    if (e.used && ((e.used & 7) < 1 || (e.used & 7) > 4 || e.tier < 1 || e.tier > 4 || e.home >= 5)) return "bad quest";
    out->quests.e[i / kQuestSlots][i % kQuestSlots] = e;
  }
  if (in[5] >= 63) {
    const uint8_t *q = in + settle;
    out->settle = (OwSettle){.day = Get(q, 4), .left = (int32_t)(uint32_t)Get(q + 4, 4), .here = q[8], .news = q[9], .trader = q[10], .smith = q[11]};
  }
  uint32_t count = Get(in + regions, 4);
  const uint8_t *p = in + regions + 4;
  if (has_beds) {  // Ticket 133: the bed respawn points.
    const uint8_t *q = in + beds;
    for (int i = 0; i < 4; i++, q += kOwBedEntryBytes) {
      out->beds.x[i] = (int32_t)(uint32_t)Get(q, 4);
      out->beds.y[i] = (int32_t)(uint32_t)Get(q + 4, 4);
      out->beds.valid[i] = in[5] >= 68 ? q[8] & 1 : q[8];
      out->lesson[i] = in[5] >= 68 ? q[8] >> 1 : 0;
      if ((out->lesson[i] & kLessonStep) >= kLessons || out->lesson[i] > (kLessonTold | kLessonStep)) return "bad lesson";
      if (out->beds.valid[i] > 1 || out->beds.y[i] < 0 || out->beds.y[i] >= kOwWorldRows)
        return "bad bed";
      // Ticket 133 recorded the window row. Recover the generated floor even if
      // the player moved to a different window before saving.
      if (in[5] == 12 && q[8] && out->beds.y[i] < kOwWindowH) {
        int32_t x = out->beds.x[i];
        if (x < INT32_MIN + 1024 || x > INT32_MAX - 1024) return "bad bed";
        OwVillage site = OwVillageAt(seed, x);
        if (!site.count) site = OwOutpostAt(seed, x);
        for (int j = 0; j < site.count; j++)
          if (site.houses[j].left + 1 == x) out->beds.y[i] = site.floor;
      }
    }
  }
  if (standings) {
    const uint8_t *q = in + folks + 4;
    for (uint32_t i = 0; i < Get(in + folks, 4); i++, q += folk_bytes) {
      OwFolk a = {.left = (int32_t)(uint32_t)Get(q, 4), .died = Get(q + 4, 4), .hurt = Get(q + 8, 4), .day = Get(q + 12, 4),
                  .gen = Get(q + 16, 2), .home = q[18], .used = 1, .wound = q[27], .grudge = q[28] & 15, .away = q[28] >> 4};
      memcpy(a.points, q + 19, 4), memcpy(a.did, q + 23, 4);
      if (in[5] >= 61) memcpy(a.tier, q + 29, 4);
      for (int j = 0; j < 4; j++)
        if (a.tier[j] > 4) return "bad villager";
      for (int j = 0; j < 4; j++)
        if (a.points[j] > 100 || (a.did[j] >> 4) > kOwKeyCount) return "bad villager";
      if (a.home >= 5 || (a.away && in[5] < 37) || a.away > a.gen || OwFolkFind(&out->folks, a.left, a.home)) return "bad villager";
      out->folks.rec[i] = a;
    }
    q = in + standings + 4;
    for (uint32_t i = 0; i < Get(in + standings, 4); i++, q += kOwStandingBytes) {
      OwStanding s = {.left = (int32_t)(uint32_t)Get(q, 4)};
      if (OwStandingFind(&out->folks, s.left)) return "duplicate village";
      for (int j = 0; j < 4; j++) s.warned[j] = Get(q + 4 + 4 * j, 4), s.since[j] = Get(q + 20 + 4 * j, 4);
      memcpy(s.debt, q + 36, 4);
      out->folks.village[out->folks.villages++] = s;
    }
  }
  if (in[5] >= 23) {
    const uint8_t *q = in + farm;
    for (int i = 0; i < kFarmMax; i++, q += 16) {
      OwPlot a = {(int32_t)(uint32_t)Get(q, 4), Get(q + 4, 4), Get(q + 8, 4), Get(q + 12, 2), q[14], q[15]};
      if (a.x < kOwGen2MinCx * kOwChunk || a.x >= (kOwGen2MaxCx + 1) * kOwChunk ||
          a.y >= kOwWorldRows || a.flags > 7 || (a.seed && !OwCropProduct(a.seed)) ||
          (a.flags && (!(a.flags & kTilled) || OwPlotAt(&out->farm, a.x, a.y)))) return "bad crop";
      out->farm.plots[i] = a;
    }
    for (int i = 0; i < 4; i++, q += 10) {
      OwMeal m = {Get(q, 2), Get(q + 2, 2), Get(q + 4, 2), Get(q + 6, 2), q[8], q[9]};
      if (m.eating > 40 || (m.eating && !OwFoodHeal(m.food))) return "bad meal";
      out->farm.meals[i] = m;
    }
  }
  if (in[5] >= 24) {
    const uint8_t *q = in + wells - satchels;
    OwSatchels *s = &out->satchels;
    s->difficulty = *q++, s->used = *q++;
    if (s->difficulty > kDeathHard || s->used > kSatchelMax) return "bad satchel header";
    for (int i = 0; i < s->used; i++, q += 12 + 2 * bag_slots) {
      OwSatchel *b = &s->bag[i];
      b->x = (int32_t)Get(q, 4), b->born = Get(q + 4, 4), b->y = (int16_t)Get(q + 8, 2);
      b->owner = q[10], b->death = q[11];
      if (b->owner >= kOwPlayers || b->death > 1) return "bad satchel";
      for (int j = 0; j < bag_slots; j++) {
        uint8_t id = b->item[j] = q[12 + j], n = b->count[j] = q[12 + bag_slots + j];
        if (!id != !n || (id && OwItem(id)->kind == kKindNone) || OwItem(id)->kind == kKindKey || n > OwItem(id)->max_stack)
          return "bad satchel stack";
      }
    }
  }
  if (in[5] >= 25) {
    unsigned nw = Get(in + wells, 4);
    if (nw > kWellMax) return "bad well count";
    for (unsigned i = 0; i < nw; i++)
      if (!OwWellWake(&out->wells, (int32_t)Get(in + wells + 4 + i * 4, 4))) return "bad well";
  }
  if (in[5] >= 33) {
    const uint8_t *q = in + yoshis + 5;
    out->yoshis.last_id = Get(in + yoshis, 4);
    for (int i = 0; i < in[yoshis + 4]; i++, q += yoshi_bytes) {
      out->yoshis.rec[i] = (OwYoshi){.id = Get(q, 4), .born = Get(q + 4, 4), .fed = Get(q + 8, 4), .hurt = Get(q + 12, 4),
          .home_x = (int32_t)Get(q + 16, 4), .home_y = (int32_t)Get(q + 20, 4), .x = (int32_t)Get(q + 24, 4), .y = (int32_t)Get(q + 28, 4),
          .stage = q[32], .place = q[33], .owner = q[34], .color = q[35], .trait = q[36], .name = q[37], .meals = q[38], .wound = q[39]};
      OwYoshi *a = &out->yoshis.rec[i];
      if (in[5] >= 68) {
        a->flee = Get(q + 40, 2), a->cooldown = Get(q + 42, 2);
      } else if (a->stage == kYoshiGrown && a->trait == kYoshiHungry && a->fed > OwYoshiDay(out->clock) + 2) {
        a->fed = OwYoshiDay(out->clock) + 2;
      }
      if (!a->stage || (uint32_t)a->home_y >= kOwWorldRows || a->y < 0 || a->y > kOwWorldRows * 16) return "bad Yoshi";
    }
    if ((why = OwYoshiCheck(&out->yoshis))) return why;
  }
  if (in[5] >= 34)
    for (int i = 0; i < in[pipes]; i++)
      if (!OwPipeAdd(&out->wells, (int32_t)Get(in + pipes + 1 + i * kPipeBytes, 4), (int32_t)Get(in + pipes + 5 + i * kPipeBytes, 4))) return "bad pipe";
  if (count && !(out->regions = malloc((size_t)count * sizeof(*out->regions))))
    return "out of memory";
  out->nregions = count;
  for (uint32_t i = 0; i < count; i++, p += 8) {
    out->regions[i][0] = (int32_t)(uint32_t)Get(p, 4), out->regions[i][1] = (int32_t)(uint32_t)Get(p + 4, 4);
    if (out->regions[i][1] < 0 || out->regions[i][1] >= (in[5] >= 36 ? 2 : 1) * kOwWorldRows / kOwRegionTiles) {  // Walls lie below the world.
      OwSaveFree(out);
      return "bad region list";
    }
  }
  return NULL;
}

// Chests had 8 slots through version 65, then 32 in a build that still wrote 65. The wrong width fails the size check.
static const char *GetBody(const uint8_t *in, size_t n, uint64_t seed, OwSaveData *out) {
  bool narrow = n > 5 && in[5] <= 65;
  const char *why = GetSized(in, n, seed, out, narrow ? 8 : kChestSlots);
  if (why && narrow && in[5] == 65 && !GetSized(in, n, seed, out, kChestSlots)) why = NULL;
  return why;
}

// Ticket 247. Four seats of everything that is kept for each player: f and the three after it, to t and the three after it.
_Static_assert(kRaidSites == 2 * kOwSavedSeats && kSiteMax == 2 * kOwSavedSeats, "sites must fit two save halves");
static void CopySeats(OwSaveData *to, int t, const OwSaveData *from, int f, bool split_sites) {
#define SEATS(field) memcpy(&to->field[t], &from->field[f], kOwSavedSeats * sizeof(from->field[0]))
  // Before v72 both halves carried the same four shared sites and raids.
  if (split_sites) {
    SEATS(raids.sites), SEATS(plans.site);
  }
  SEATS(player), SEATS(inv), SEATS(hp), SEATS(hp_max), SEATS(rewards), SEATS(light_day), SEATS(lesson);
  SEATS(dialogue.player), SEATS(claims.left), SEATS(claims.house), SEATS(beds.x), SEATS(beds.y), SEATS(beds.valid);
  SEATS(farm.meals), SEATS(explored.pin_x), SEATS(explored.pin_y), SEATS(quests.e), SEATS(plans.slot), SEATS(forts.key);
  for (int i = 0; i < kOwTalkSites; i++) SEATS(dialogue.purse[i].spent);
  for (int i = 0; i < kFortMax; i++) SEATS(forts.save[i].chests);
  for (int i = 0; i < kFolkMax; i++) {  // Both halves hold the same villagers and villages, in the same order.
    SEATS(folks.rec[i].points), SEATS(folks.rec[i].did), SEATS(folks.rec[i].tier);
    to->folks.rec[i].grudge = (to->folks.rec[i].grudge & ~(15 << t)) | (from->folks.rec[i].grudge >> f & 15) << t;
  }
  for (int i = 0; i < kStandingMax; i++)
    SEATS(folks.village[i].warned), SEATS(folks.village[i].since), SEATS(folks.village[i].debt);
#undef SEATS
}

// The file: the world with players 1-4, then the world again with players 5-8 in their places and no regions, then the size of that
// second half. A version before 65 ends after the first.
size_t OwSaveSerialise(const OwSaveData *d, uint8_t *out, size_t cap) {
  size_t n = PutBody(d, out, cap);
  OwSaveData *rest = n ? malloc(sizeof(*rest)) : NULL;
  if (!rest) return 0;
  *rest = *d;
  CopySeats(rest, 0, d, kOwSavedSeats, true);
  rest->regions = NULL, rest->nregions = 0;
  size_t m = PutBody(rest, out + n, cap - n);
  free(rest);
  if (!m || cap - n - m < 4) return 0;
  Put(out + n + m, m, 4);
  return n + m + 4;
}

static const char *ParseWorld(const uint8_t *in, size_t n, uint64_t seed, OwSaveData *out) {
  if (n < 6 || memcmp(in, kMagic, 5) || in[5] < 65) {
    const char *why = GetBody(in, n, seed, out);
    for (int p = kOwSavedSeats; !why && p < kOwPlayers; p++)  // Players 5-8 are new here.
      out->player[p].keys = out->beaten, out->hp[p] = kOwStartHp;
    return why;
  }
  if (in[5] > kOwSaveVersion) return "unknown save version";
  size_t m = n >= 16 ? Get(in + n - 4, 4) : 0;
  if (!m || m > n - 10) return "wrong size (truncated or damaged)";
  OwSaveData *rest = calloc(1, sizeof(*rest));  // Freed below even if nothing was read into it.
  if (!rest) return "out of memory";
  const char *why = GetBody(in + n - 4 - m, m, seed, rest);
  if (!why && (rest->nregions || in[n - 4 - m + 5] != in[5])) why = "bad second half";
  if (!why && !(why = GetBody(in, n - 4 - m, seed, out))) {
    CopySeats(out, kOwSavedSeats, rest, 0, in[5] >= 72);
    for (int p = kOwSavedSeats; !why && p < kOwPlayers; p++) {
      if (out->player[p].keys != out->beaten || (out->rewards[p] & ~OwStoryWon(out->beaten, out->gate_open, out->bowser_beaten, out->minis))) why = "halves of different worlds";
      for (int j = 0; j < kOwSavedSeats; j++)
        if (out->claims.house[p] && out->claims.house[j] == out->claims.house[p] && out->claims.left[j] == out->claims.left[p]) why = "duplicate house";
    }
    if (why) OwSaveFree(out);
  }
  OwSaveFree(rest);
  free(rest);
  return why;
}

const char *OwSaveParse(const uint8_t *in, size_t n, uint64_t seed, OwSaveData *out) {
  int previous = OwWorldRules();
  const char *why = ParseWorld(in, n, seed, out);
  OwWorldSetRules(previous);
  return why;
}

void OwSaveFree(OwSaveData *d) {
  free(d->regions);
  d->regions = NULL, d->nregions = 0;
}

const char *OwSaveParseV4(const uint8_t *in, size_t n, uint64_t seed, OwSaveData *out, OwEdit *edits, uint32_t *count) {
  if (n < 5 + 1 || memcmp(in, kMagic, 5) || in[5] != 4)
    return "not a version 4 save";
  if (n < kHeadV4 + 4 * kInvBytes + 4 + 4)
    return "not an open-world save (or truncated)";
  uint32_t c = (uint32_t)Get(in + kHeadV4 + 4 * kInvBytes, 4);
  if (c > kOwV4MaxEdits || n != kHeadV4 + 4 * kInvBytes + 4 + (size_t)c * kEditBytesV4 + 4)
    return "wrong size (truncated or damaged)";
  if (Get(in + n - 4, 4) != Fnv(in, n - 4))
    return "checksum mismatch";
  memset(out, 0, sizeof(*out));
  out->seed = Get(in + 6, 8);
  out->window_x0 = (int32_t)Get(in + 14, 2);
  out->window_y0 = (uint16_t)Get(in + 16, 2);
  out->xpos = (uint16_t)Get(in + 18, 2);
  out->ypos = (uint16_t)Get(in + 20, 2);
  out->clock = (uint32_t)Get(in + 22, 4);
  if (out->seed != seed)
    return "saved for a different seed";
  if (out->window_x0 % kOwRebaseCols || out->window_x0 > 2048 - kOwWindowW)
    return "bad window position";
  if (out->window_y0 > kOwWorldRows - kOwWindowH)
    return "bad window row";
  const char *why = GetInv(in + kHeadV4, out);
  if (why)
    return why;
  const uint8_t *p = in + kHeadV4 + 4 * kInvBytes + 4;
  for (uint32_t i = 0; i < c; i++, p += kEditBytesV4) {
    OwEdit e = { (int32_t)Get(p, 2), (int32_t)Get(p + 2, 2), p[4], { 0, 0, 0 } };
    if (e.x >= 2048 || e.y >= kOwWorldRows || e.tile > kMatBedrock || (i && (e.x << 16 | e.y) <= (edits[i - 1].x << 16 | edits[i - 1].y)))
      return "bad edit list";
    edits[i] = e;
  }
  *count = c;
  return NULL;
}

size_t OwRegionSerialise(uint64_t seed, int rx, int ry, const OwEdit *e, uint32_t n, uint8_t *out, size_t cap) {
  size_t size = 5 + 1 + 8 + 4 + 4 + 4 + (size_t)n * 3 + 4;
  if (cap < size || n > kOwRegionMaxEdits)
    return 0;
  uint8_t *p = out;
  memcpy(p, kRegionMagic, 5), p[5] = kOwRegionVersion;
  Put(p + 6, seed, 8), Put(p + 14, (uint32_t)rx, 4), Put(p + 18, (uint32_t)ry, 4), Put(p + 22, n, 4);
  p += 26;
  for (uint32_t i = 0; i < n; i++, p += 3)
    p[0] = (uint8_t)(e[i].x - rx * kOwRegionTiles), p[1] = (uint8_t)(e[i].y - ry * kOwRegionTiles), p[2] = e[i].tile;
  Put(p, Fnv(out, size - 4), 4);
  return size;
}

const char *OwRegionParse(const uint8_t *in, size_t n, uint64_t seed, int *rx, int *ry, OwEdit *out, uint32_t *count) {
  if (n < 5 + 1 + 8 + 4 + 4 + 4 + 4 || memcmp(in, kRegionMagic, 5))
    return "not a region file (or truncated)";
  if (in[5] != kOwRegionVersion)
    return "unknown region version";
  uint32_t c = (uint32_t)Get(in + 22, 4);
  if (c > kOwRegionMaxEdits || n != 26 + (size_t)c * 3 + 4)
    return "wrong size (truncated or damaged)";
  if (Get(in + n - 4, 4) != Fnv(in, n - 4))
    return "checksum mismatch";
  if (Get(in + 6, 8) != seed)
    return "saved for a different seed";
  *rx = (int32_t)(uint32_t)Get(in + 14, 4), *ry = (int32_t)(uint32_t)Get(in + 18, 4);
  if (*ry < 0 || *ry >= 2 * kOwWorldRows / kOwRegionTiles)
    return "bad region";
  const uint8_t *p = in + 26;
  for (uint32_t i = 0; i < c; i++, p += 3) {
    OwEdit e = { *rx * kOwRegionTiles + p[0], *ry * kOwRegionTiles + p[1], p[2], { 0, 0, 0 } };
    // Region v1 used 63..65 for foliage. These are tile bytes, never story keys.
    if (e.tile >= 63 && e.tile <= 65) e.tile = kMatTuft + e.tile - 63;
    // Water: a valve in the Sunken fort writes it as edits.
    bool known = *ry >= kOwWorldRows / kOwRegionTiles ? OwItemWall(e.tile) :
        OwFoliage(e.tile) || OwHillBody(e.tile) || OwNaturalMaterial(e.tile) || OwCraftedBlock(e.tile) || e.tile == kOwTorch || e.tile == kMatCastleStone || e.tile == kMatWater || e.tile == kMatPipe || e.tile == kMatSpikes || e.tile == kOwCoinBlock || e.tile == kOwUsedBlock;
    if (!known || (i && (p[0] << 8 | p[1]) <= (p[-3] << 8 | p[-2])))
      return "bad edit list";
    out[i] = e;
  }
  *count = c;
  return NULL;
}

size_t OwBundleStart(uint8_t *buf) { return memcpy(buf, kBundleMagic, 5), 5; }

size_t OwBundleAdd(uint8_t *buf, size_t used, const uint8_t *piece, size_t n) {
  Put(buf + used, n, 4);
  memcpy(buf + used + 4, piece, n);
  return used + 4 + n;
}

// Version 43 grew trees. Not where someone has built or dug: there the air, or the hill behind, stays.
static void KeepClear(OwWorldEdits *store, uint64_t seed, const OwEdit *e) {
  OwGrove g;
  uint8_t t;
  if (!OwGroveNear(seed, e->x, e->y % kOwWorldRows, &g)) return;
  for (int y = g.top; y < g.ground; y++)
    for (int x = g.l; x <= g.r; x++)
      if ((t = OwGenTile(seed, x, y), t == kMatWood || t == kMatLeaf || t == kMatLeafTop || t == kMatLedge) && !OwStoreFind(store, x, y, &t))
        OwStoreSet(store, x, y, OwHillBody(OwGenTile(seed, g.l - 1, y)) ? OwGenTile(seed, g.l - 1, y) : OwHillBody(OwGenTile(seed, g.r + 1, y)) ? OwGenTile(seed, g.r + 1, y) : kMatAir);
}

const char *OwBundleParse(const uint8_t *in, size_t n, uint64_t seed, OwSaveData *out, OwWorldEdits *store) {
  static OwEdit edits[kOwRegionMaxEdits];
  if (n < 5 + 4 || memcmp(in, kBundleMagic, 5))
    return "not an open-world save bundle";
  size_t at = 5;
  uint32_t region = 0;
  bool world = false, old = false;
  while (at < n) {
    uint32_t len;
    if (n - at < 4 || (len = (uint32_t)Get(in + at, 4), n - at - 4 < len))
      return "bundle truncated";
    const uint8_t *piece = in + at + 4;
    at += 4 + len;
    if (!world) {
      const char *why = OwSaveParse(piece, len, seed, out);
      if (why)
        return why;
      world = true;
      old = piece[5] < 43;
      continue;
    }
    int rx, ry;
    uint32_t count;
    const char *why = OwRegionParse(piece, len, seed, &rx, &ry, edits, &count);
    if (why) {
      OwSaveFree(out);
      return why;
    }
    // ReadFolder sends one piece per listed region in world.dat order.
    if (region >= out->nregions || rx != out->regions[region][0] || ry != out->regions[region][1]) {
      OwSaveFree(out);
      return "unexpected bundle region";
    }
    region++;
    for (uint32_t i = 0; i < count; i++)
      OwStoreLoadEdit(store, edits[i].x, edits[i].y, edits[i].tile);
    for (uint32_t i = 0; old && i < count; i++) KeepClear(store, seed, &edits[i]);
  }
  if (!world) return "bundle has no world file";
  if (region != out->nregions) {
    OwSaveFree(out);
    return "bundle missing regions";
  }
  return NULL;
}
