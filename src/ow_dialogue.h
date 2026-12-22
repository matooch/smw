#ifndef OW_DIALOGUE_H
#define OW_DIALOGUE_H
#include "ow_npc.h"
#include <stdbool.h>

enum { kOwGreetings = 4, kOwNightLine = 1 + kNpcRoles * kOwGreetings,
       kOwTradeLine, kOwBuy, kOwSell, kOwLiveLine, kOwUpgradeLine, kOwUpgrade, kOwTalkSites = 64 };
typedef struct {
  uint32_t npc;
  uint16_t line, cursor;  // Zero line means closed. NPC ids can themselves be zero.
} OwTalk;
typedef struct {
  // One entry per trader visited today. Cave traders share a sentinel
  // NPC id, so include the settlement coordinate in their identity.
  struct OwPurse {
    uint32_t npc;
    int32_t left;
    uint16_t spent[4];
  } purse[kOwTalkSites];
  uint32_t day, used;
  OwTalk player[4];  // Global player numbers, independent of zone slot order.
  int32_t left[kOwTalkSites];
  uint32_t count[kOwTalkSites], next;
} OwDialogue;

static inline bool OwShopOpen(int line) {
  return line == kOwBuy || line == kOwSell || line == kOwUpgrade;
}

void OwTalkStart(OwDialogue *d, int player, int32_t left, const OwNpc *npc, uint32_t clock);
void OwTalkAdvance(OwTalk *talk);
const char *OwTalkText(uint32_t line);

#endif
