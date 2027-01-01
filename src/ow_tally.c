#include <string.h>
#include "ow_tally.h"

static void Totals(int *n, const OwInv *v, uint32_t coins) {
  memset(n, 0, kTallyKinds * sizeof(*n));
  for (int i = 0; i < kOwSlots; i++)
    if (v->item[i] < kTallyKinds) n[v->item[i]] += v->count[i];
  if (v->hcount && v->hitem < kTallyKinds) n[v->hitem] += v->hcount;
  const uint8_t worn[] = {v->equip, v->helm, v->vest, v->acc[0], v->acc[1]};
  for (int i = 0; i < (int)sizeof(worn); i++)
    if (worn[i] < kTallyKinds) n[worn[i]]++;
  n[0] = (int)coins;
}

static void Drop(OwTally *t, int i) {
  memmove(&t->line[i], &t->line[i + 1], (--t->lines - i) * sizeof(*t->line));
}

static void Add(OwTally *t, int item, int n, uint32_t clock) {
  int i = 0, oldest = 0;
  while (i < t->lines && t->line[i].item != item) i++;
  if (i == t->lines) {
    if (t->lines == kTallyLines) {
      for (int j = 1; j < kTallyLines; j++)
        if ((int32_t)(t->line[j].at - t->line[oldest].at) < 0) oldest = j;
      Drop(t, oldest);
    }
    i = t->lines++;
    t->line[i] = (OwTallyLine){(uint8_t)item, 0, clock};
  }
  t->line[i].n += n;
  t->line[i].at = clock;
}

void OwTallyUpdate(OwTally *t, uint32_t clock, const OwInv *v, uint32_t coins, bool muted, bool hidden) {
  int now[kTallyKinds];
  Totals(now, v, coins);
  int32_t passed = (int32_t)(clock - t->clock);
  if (!t->live || passed > kTallyGap || passed < -kTallyGap) {
    memset(t, 0, sizeof(*t));
    memcpy(t->have, now, sizeof(now));
    t->clock = clock, t->live = true, t->muted = muted;
    return;
  }
  for (int i = t->lines - 1; i >= 0; i--) {
    if (hidden) t->line[i].at += passed;
    if ((int32_t)(clock - t->line[i].at) >= kTallyShow) Drop(t, i);
  }
  bool quiet = muted || t->muted;  // The last purchase can land on the frame that closes the screen.
  t->clock = clock, t->muted = muted;
  for (int k = 0; k < kTallyKinds; k++) {
    int d = now[k] - t->have[k];
    t->have[k] = now[k];
    if (!d || quiet) continue;
    // shortcut: a rollback takes a gain back and returns it within half a second; using up a fresh find and getting
    // another that fast goes uncounted too. Telling those apart would need the simulation to report pickups.
    if (d < 0) {
      if (t->got[k] && (int32_t)(clock + 1 - t->got[k]) < kTallyRollback) t->owed[k] -= d, t->lost[k] = clock + 1;
      continue;
    }
    if (t->owed[k] && (int32_t)(clock + 1 - t->lost[k]) < kTallyRollback) {
      int back = d < t->owed[k] ? d : t->owed[k];
      d -= back, t->owed[k] -= back;
    } else
      t->owed[k] = 0;
    if (!d) continue;
    t->got[k] = clock + 1;
    Add(t, k, d, clock);
  }
}
