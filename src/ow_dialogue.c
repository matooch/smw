#include "ow_dialogue.h"
#include "ow_clock.h"

// Four greetings per role, in ow_npc.h order. Keep each row within 28 glyphs.
static const char *const kLines[] = {
  "",
  "Fresh stock! Mind the bees.",
  "I take coins. No more eggs.",
  "See that dent in my cart?\nNever race a rolling stone.",
  "Just in from the hills!",
  "Hear that ring? Good iron.",
  "My first pick is still\nstuck in the ceiling.",
  "Copper bends. Iron holds.",
  "Stand back from the sparks!",
  "The nearest minion boss?\nStill charting that trail.",
  "Mark your way back home.",
  "Dig steps on the way down.",
  "The hills look different\nby moonlight.",
  "Leave muddy boots outside.",
  "The top bunk is free.",
  "Breakfast is at sunrise.",
  "The beds are soft.\nThe pillows are softer.",
  "It's late. Come back\nin the morning.",
  "Trade?",
};

const char *OwTalkText(uint32_t line) {
  if (line == kOwUpgradeLine) return "Upgrade?";
  return line == kOwLiveLine ? "Live here?" : line <= kOwTradeLine ? kLines[line] : "";
}

void OwTalkStart(OwDialogue *d, int player, int32_t left, const OwNpc *npc, uint32_t clock) {
  // Bounded FIFO for an unbounded world. Never alias two villages on a hash collision.
  int i = 0;
  while (i < kOwTalkSites && (!d->count[i] || d->left[i] != left))
    i++;
  if (i == kOwTalkSites) {
    i = d->next;
    d->next = (i + 1) % kOwTalkSites;
    d->left[i] = left;
    d->count[i] = 0;
  }
  uint32_t line = 1 + npc->role * kOwGreetings + (npc->id + d->count[i]) % kOwGreetings;
  d->player[player] = (OwTalk){npc->id, OwIsNight(clock) ? kOwNightLine : line, 0};
  if (++d->count[i] == 0)
    d->count[i] = kOwGreetings;  // Preserve the cycle and reserve zero for unused sites.
}

void OwTalkAdvance(OwTalk *talk) {
  if (talk->line && talk->line <= kOwGreetings) {
    talk->line = kOwTradeLine;
    return;
  }
  if (talk->line > kNpcSmith * kOwGreetings && talk->line <= (kNpcSmith + 1) * kOwGreetings)
    talk->line = kOwUpgradeLine;
  else if (talk->line == kOwUpgradeLine)
    talk->line = kOwUpgrade;
  else if (talk->line > kNpcInnkeeper * kOwGreetings && talk->line < kOwNightLine)
    talk->line = kOwLiveLine;
  else if (talk->line == kOwTradeLine)
    talk->line = kOwBuy;  // Keep the trader id and the conversation freeze.
  else
    *talk = (OwTalk){0};
}
