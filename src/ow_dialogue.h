#ifndef OW_DIALOGUE_H
#define OW_DIALOGUE_H
#include "ow_npc.h"

enum { kOwGreetings = 4, kOwNightLine = 1 + kNpcRoles * kOwGreetings,
       kOwTradeLine, kOwTalkSites = 64 };
typedef struct {
  uint32_t npc, line;  // Zero line means closed. NPC ids can themselves be zero.
} OwTalk;
typedef struct {
  OwTalk player[4];  // Global player numbers, independent of zone slot order.
  int32_t left[kOwTalkSites];
  uint32_t count[kOwTalkSites], next;
} OwDialogue;

void OwTalkStart(OwDialogue *d, int player, int32_t left, const OwNpc *npc, uint32_t clock);
void OwTalkAdvance(OwTalk *talk, int player);
const char *OwTalkText(uint32_t line);
void OwTradeOpen(int player, uint32_t npc);
#endif
