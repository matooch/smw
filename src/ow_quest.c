#include "ow_quest.h"
#include <stdio.h>
#include "ow_npc.h"
#include "ow_rng.h"
#include "ow_spawn.h"

enum { kWood = 23, kStone = 3, kCopperBar = 32, kBread = 114 };

static const OwQuest kSteps[4][3] = {
  {{kQuestDefeat, kOwSprGoomba, 10}, {kQuestBring, kWood, 10}, {kQuestBring, kStone, 8}},
  {{kQuestBring, kCopperBar, 6}, {kQuestDefeat, kOwSprKoopaGreen, 8}, {kQuestBring, kBread, 2}},
  {{kQuestHouse, 0, 1}, {kQuestKeys, 0, 1}},
  {{kQuestKeys, 0, 3}, {kQuestHouse, 0, 2}},
};
static const uint8_t kChoices[4] = {3, 3, 2, 2};

OwQuest OwQuestFor(uint64_t seed, uint32_t who, int role, int tier) {
  int step = tier < 1 ? 0 : tier > 4 ? 3 : tier - 1;
  uint32_t h = OwHash3(seed, (int32_t)who, 230 + step);
  if (role == kNpcGuide) step = 0;  // The guide asks only small things.
  else if (role == kNpcSmith && !step) return kSteps[1][h % 2];  // The smith starts harder: copper bars or Koopas.
  return kSteps[step][h % kChoices[step]];
}

static bool Koopa(int s) { return (s >= kOwSprKoopaGreen && s <= 0x07) || s == 0x09 || s == 0xbd; }

bool OwQuestCounts(OwQuest q, int sprite) {
  if (q.kind != kQuestDefeat) return false;
  if (q.what == kOwSprGoomba) return sprite == kOwSprGoomba || sprite == kOwSprParaGoomba;
  return Koopa(sprite);
}

static const char *Name(OwQuest q) {
  if (q.kind == kQuestDefeat) return q.what == kOwSprGoomba ? "GOOMBAS" : "KOOPAS";
  if (q.kind == kQuestHouse) return "GHOST HOUSES";
  if (q.kind == kQuestKeys) return "KEYS";
  return q.what == kWood ? "WOOD" : q.what == kStone ? "STONE" : q.what == kCopperBar ? "COPPER BARS" : "BREAD";
}

int OwQuestText(OwQuest q, char *out, size_t size) {
  if (q.kind == kQuestHouse && q.n == 1) return snprintf(out, size, "CLEAR A GHOST HOUSE");
  if (q.kind == kQuestKeys && q.n == 1) return snprintf(out, size, "WIN A KEY");
  const char *verb = q.kind == kQuestDefeat ? "DEFEAT" : q.kind == kQuestBring ? "BRING" : q.kind == kQuestHouse ? "CLEAR" : "WIN";
  return snprintf(out, size, "%s %d %s", verb, q.n, Name(q));
}

int OwQuestShort(OwQuest q, int have, char *out, size_t size) {
  return snprintf(out, size, "%s %d/%d", Name(q), have > q.n ? q.n : have < 0 ? 0 : have, q.n);
}
