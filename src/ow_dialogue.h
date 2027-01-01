#ifndef OW_DIALOGUE_H
#define OW_DIALOGUE_H
#include "ow_players.h"
#include "ow_npc.h"
#include "ow_story.h"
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
       kOwFortLine,  // cursor holds the named stronghold number.
       kOwUnbuiltLine, kOwHintLine, kOwGateLine = kOwHintLine + kOwKeyCount,
       kOwCommonLine, kOwEndingLine = kOwCommonLine + kOwKeyCount,
       kOwBraveEnd, kOwTimidEnd, kOwGreedyEnd, kOwLazyEnd,
       kOwEggLine,  // Ticket 171a: where the first Yoshi egg is.
       kOwCastleLine,  // Ticket 089a: the guide, once Larry is beaten.
       kOwHouseLine,  // Ticket 190: cursor holds what their house needs.
       kOwInviteLine, kOwComingLine,
       kOwHauntLine,  // Ticket 088c, three: a neighbour of a haunted home.
       kOwJobLine = kOwHauntLine + 3, kOwStopLine,  // Ticket 191. Stop: what their job lacks is read from its record.
       // Ticket 233, quests. cursor 1: the villager's trade follows.
       kOwWishLine, kOwProgressLine = kOwWishLine + 2, kOwGiveLine, kOwLaterLine, kOwBusyLine,
       kOwDoneLine, kOwOpenLine = kOwDoneLine + 2, kOwMoreLine = kOwOpenLine + kNpcRoles,
       // Ticket 268: the guide's lessons, in the order of ow_lesson.h. OwLessonLine has the first page of each.
       kOwLessonLine = kOwMoreLine + 1, kOwLessonEnd = kOwLessonLine + 18,
       kOwLineEnd = kOwLessonEnd, kOwTalkSites = 64 };
enum { kPageNone, kPageGift, kPageClose, kPageBest, kPageLost, kPages };
typedef struct {
  uint32_t npc;
  uint16_t line, cursor;  // Zero line means closed. NPC ids can themselves be zero. Cursor: the row in a shop, the page (kPage) to come in a talk.
  uint8_t voice;          // Ticket 212: the 6-frame step of the open line, counted by OwVoiceStep; the blips follow the line, not the clock.
  uint8_t pad[3];         // Snapshots and hashes take the bytes: no hidden padding.
} OwTalk;
typedef struct {
  // One entry per trader visited today. Cave traders share a sentinel
  // NPC id, so include the settlement coordinate in their identity.
  struct OwPurse {
    uint32_t npc;
    int32_t left;
    uint16_t spent[kOwPlayers];
  } purse[kOwTalkSites];
  uint32_t day, used;
  OwTalk player[kOwPlayers];  // Global player numbers, independent of zone slot order.
  int32_t left[kOwTalkSites];
  uint32_t count[kOwTalkSites], next;
} OwDialogue;

static inline bool OwShopOpen(int line) {
  return line == kOwBuy || line == kOwSell || line == kOwUpgrade;
}

// How a villager feels about the player who talks to them.
typedef struct {
  OwPersona who;
  uint8_t level, news, page;  // news is the key number, or zero.
  bool ending;
  bool newcomer;  // Moved into a dead villager's house and hasn't met this player.
} OwTalkMood;

int OwTalkNews(OwFolk *f, int player, const OwStory *story, uint32_t clock);
void OwTalkStart(OwDialogue *d, int player, int32_t left, const OwNpc *npc, uint32_t clock, const OwTalkMood *mood);
void OwTalkAdvance(OwTalk *talk, int role, int fort);  // 1-7, or zero for the gate.
int OwLessonLine(int step);
const char *OwTalkText(uint32_t line);  // With its tokens.

// What the tokens stand for: {town} {name} {n} {gift} {hate} {fort} {way} {deep}. Longest values: 13 letters, 5 digits.
typedef struct {
  const char *town, *name, *gift, *hate;
  uint32_t n;
  const char *fort, *way, *deep;
  const char *wish;  // {wish}: the quest, at most 24 letters.
} OwTalkWords;
void OwTalkFill(char *out, size_t size, const char *text, const OwTalkWords *w);

#endif
