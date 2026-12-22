#ifndef OW_DIALOGUE_H
#define OW_DIALOGUE_H
#include "ow_npc.h"
#include <stdbool.h>
#include <stddef.h>

// Line numbers are saved with a world: only add at the end.
enum { kOwGreetings = 4, kOwNightLine = 1 + kNpcRoles * kOwGreetings,
       kOwTradeLine, kOwBuy, kOwSell, kOwLiveLine, kOwUpgradeLine, kOwUpgrade,
       // Ticket 160. Two everyday lines a trait, three about the keys (after 1, 4 and 7), one for a gift they love.
       kOwTraitLine, kOwKeyLine = kOwTraitLine + 2 * kTraits, kOwLovedLine = kOwKeyLine + 3 * kTraits,
       kOwPersonLine = kOwLovedLine + kTraits,
       kOwThanksLine = kOwPersonLine, kOwHatedLine, kOwEnoughLine, kOwKeepLine,  // Gifts.
       kOwLikesLine, kOwDislikesLine, kOwNewcomerLine,
       kOwGiftLine, kOwCloseLine, kOwBestLine, kOwLostLine,  // Second pages, in OwTalkMood.page order.
       kOwHurtLine, kOwOutLine, kOwFineLine, kOwPoorLine, kOwPaidLine,
       kOwLineEnd, kOwTalkSites = 64 };
enum { kPageNone, kPageGift, kPageClose, kPageBest, kPageLost, kPages };
typedef struct {
  uint32_t npc;
  uint16_t line, cursor;  // Zero line means closed. NPC ids can themselves be zero. Cursor: the row in a shop, the page (kPage) to come in a talk.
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

// How a villager feels about the player who talks to them.
typedef struct {
  OwPersona who;
  uint8_t level, keys, page;
  bool newcomer;  // Moved into a dead villager's house and hasn't met this player.
} OwTalkMood;

void OwTalkStart(OwDialogue *d, int player, int32_t left, const OwNpc *npc, uint32_t clock, const OwTalkMood *mood);
void OwTalkAdvance(OwTalk *talk, int role);
const char *OwTalkText(uint32_t line);  // With its tokens.

// What the tokens stand for: {town} {name} {n} {gift} {hate}. Longest values: 12 letters, 5 digits.
typedef struct {
  const char *town, *name, *gift, *hate;
  uint32_t n;
} OwTalkWords;
void OwTalkFill(char *out, size_t size, const char *text, const OwTalkWords *w);

#endif
