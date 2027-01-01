#include "ow_dialogue.h"
#include <stdio.h>
#include <string.h>
#include "ow_clock.h"

// Two rows of 28 glyphs each, with the longest words filled in. Four greetings per role, in ow_npc.h order.
static const char *const kLines[kOwLineEnd] = {
  "",
  "Fresh stock! Mind the bees.",
  "I take coins. No more eggs.",
  "See that dent in my cart?\nNever race a rolling stone.",
  "Just in from the hills!",
  "Hear that ring? Good iron.",
  "My first pick is still\nstuck in the ceiling.",
  "Copper bends. Iron holds.",
  "Stand back from the sparks!",
  "Feel that chill? The world\nis losing its warmth.",
  "Mark your way back home.",
  "Hold down when you hand it\nover, and it's a gift.",
  "The hills look different\nby moonlight.",
  "Leave muddy boots outside.",
  "The top bunk is free.",
  "Breakfast is at sunrise.",
  "The beds are soft.\nThe pillows are softer.",
  "It's late. Come back\nin the morning.",
  "Trade?",
  [kOwLiveLine] = "Live here?",
  [kOwUpgradeLine] = "Upgrade?",
  [kOwTraitLine + 2 * kTraitBrave] = "Seen any trouble?\nPoint me at it.",
  "That scar? A Goomba.\nA very sharp one.",
  [kOwTraitLine + 2 * kTraitTimid] = "Oh! It's only you.\nIt is you, right?",
  "Did the bush just move?\nIt moved. I'm going in.",
  [kOwTraitLine + 2 * kTraitCheerful] = "Best day ever!\nYesterday was too!",
  "I named a cloud after you!\nIt rained on Tuesday.",
  [kOwTraitLine + 2 * kTraitGruff] = "What.\nHm. Morning.",
  "You're standing in\nmy sun.",
  [kOwTraitLine + 2 * kTraitGreedy] = "Everything has a price.\nHello is free. Today.",
  "Is that ore in your bag?\nI'm only asking.",
  [kOwTraitLine + 2 * kTraitGenerous] = "Have you eaten?\nEat again anyway.",
  "I made too many socks.\nHold out your arms.",
  [kOwTraitLine + 2 * kTraitLazy] = "I'll wave tomorrow.\nConsider yourself waved.",
  "Work's in the morning.\nWhich one, I didn't say.",
  [kOwTraitLine + 2 * kTraitHardWorking] = "Talk while I hammer.\nI can do both.",
  "Hands idle?\nI have a list.",
  [kOwTraitLine + 2 * kTraitCurious] = "What's under the stone\nunder the stone? Well?",
  "I counted the stairs.\nThere's one too many.",
  [kOwTraitLine + 2 * kTraitNightOwl] = "Is it morning?\nHow awful.",
  "The moon's my favourite\nshopkeeper. Always open.",
  [kOwKeyLine + 3 * kTraitBrave] = "You left without me?\nNext time, knock!",
  "Four keys. I sharpened my\nspoon. I'm ready.",
  "If that castle bites,\nbite it back.",
  [kOwKeyLine + 3 * kTraitTimid] = "It was huge, wasn't it?\nDon't tell me. Tell me.",
  "I hid a second bed under\nmy bed. Just in case.",
  "I'm scared for you.\nThat's new. Usually it's me.",
  [kOwKeyLine + 3 * kTraitCheerful] = "You did it! I made up a\nsong! It's mostly your name.",
  "The wind sings along now!\nIt's flat, but so am I.",
  "Seven! That's all of my\nfingers, nearly!",
  [kOwKeyLine + 3 * kTraitGruff] = "Hm. Not bad.\nDon't get used to that.",
  "Still alive. Good.\nSaves me a funeral.",
  "Come back in one piece.\nThat's an order.",
  [kOwKeyLine + 3 * kTraitGreedy] = "A key? What would one\nfetch, roughly?",
  "Trade is up. Danger sells.\nDo be careful, though.",
  "For you, no charge today.\nDon't make me repeat it.",
  [kOwKeyLine + 3 * kTraitGenerous] = "You look thin. Take these\nberries. All of them.",
  "I baked for the whole\nstreet. And for you, twice.",
  "Whatever's in my house\nis yours. Just come home.",
  [kOwKeyLine + 3 * kTraitLazy] = "Heard you won. I'd clap,\nbut I just sat down.",
  "So much wind. The leaves\nrake themselves. Bliss.",
  "I'd come along, but it's\ndownhill. And then uphill.",
  [kOwKeyLine + 3 * kTraitHardWorking] = "One done. Good. Six more\nand then we rest.",
  "More than half. I fixed\nnine roofs meanwhile.",
  "Finish the job. I'll keep\nsupper warm.",
  [kOwKeyLine + 3 * kTraitCurious] = "Was it stuffed with small\nones? I have a theory.",
  "Is a cloud wet inside?\nDid you lick it? Did you?",
  "A fire that warms a world.\nPlease take notes for me.",
  [kOwKeyLine + 3 * kTraitNightOwl] = "I saw the roots glow at\nmidnight. You missed it.",
  "The stars moved closer.\nI waved. One waved back.",
  "I'll sit up for you.\nI'd be up anyway.",
  [kOwLovedLine + kTraitBrave] = "For me? I'd fight\na Chuck for this.",
  [kOwLovedLine + kTraitTimid] = "Really for me?\nI'll hide it somewhere safe.",
  [kOwLovedLine + kTraitCheerful] = "You remembered! I'm going\nto hum all week!",
  [kOwLovedLine + kTraitGruff] = "Hm. This is good.\nDon't tell anyone I smiled.",
  [kOwLovedLine + kTraitGreedy] = "For free? Say it again.\nSlowly. For free.",
  [kOwLovedLine + kTraitGenerous] = "My favourite! Wait there,\nwe're sharing it.",
  [kOwLovedLine + kTraitLazy] = "You carried it all the way\nhere? I'd have rolled it.",
  [kOwLovedLine + kTraitHardWorking] = "Just what I needed.\nI'll put it to use today.",
  [kOwLovedLine + kTraitCurious] = "How did you know?\nI have to write this down.",
  [kOwLovedLine + kTraitNightOwl] = "I'll look at it tonight,\nwhen it's properly dark.",
  [kOwThanksLine] = "That's kind of you.\nI'll find a use for it.",
  [kOwHatedLine] = "Oh. One of these.\nYou really shouldn't have.",
  [kOwEnoughLine] = "One gift a day is plenty.\nHold on to that one.",
  [kOwKeepLine] = "Keep that.\nYou need it more than I do.",
  [kOwLikesLine] = "You know what I'd love?\n{gift}. Just a bit.",
  [kOwDislikesLine] = "Never bring me {hate}.\nIt's a long story.",
  [kOwNewcomerLine] = "Someone lived here before\nme. Did you know them?",
  [kOwGiftLine] = "Take this for the road.\nNo, I insist. Go on.",
  [kOwCloseLine] = "When the bell rings, I\nstand next to you.",
  [kOwBestLine] = "If you ever build a town,\nsave me the noisy corner.",
  [kOwLostLine] = "I miss {name}.\nI still set the table.",
  [kOwHurtLine] = "That hurt.\nDon't do it again.",
  [kOwOutLine] = "Get out of {town}!\nWe saw what you did!",
  [kOwFineLine] = "Pay {n} coins and we'll\ncall it even?",
  [kOwPoorLine] = "That's not enough.\nWe want {n} coins.",
  [kOwPaidLine] = "You paid. Fine.\nWe're watching you.",
  [kOwFortLine] = "Next is {fort}.\n{n} {way}, {deep}.",
  [kOwUnbuiltLine] = "Next is {fort}.",
  [kOwHintLine] = "Something big moved in\nbelow it. The roots shake.",
  "Spore keep bounces. So does\nIggy. He's proud of a floor.",
  "Sunken fort. Turn the\nvalves and watch the water.",
  "Cloud tower. Wait, count,\njump. Don't look down.",
  "Haunted manor. Half the\ndoors there are liars.",
  "The old fortress has teeth\nin the ceiling. Look up.",
  "Magma citadel. Know your\nway out before you go in.",
  "That's all seven! Look for\na pipe with a keyhole.",
  [kOwCommonLine] = "My beans came up! All of\nthem! Overnight!",
  "The inn smells of bread.\nI'd forgotten that smell.",
  "The well is full again.\nI drank until I sloshed.",
  "Feel that wind? My hat's\nin the next village.",
  "I walked home in the dark\nand nothing ate me!",
  "I leaned on my wall today.\nIt leaned back.",
  "The hearth lit itself.\nIt's time, isn't it?",
  [kOwEndingLine] = "My feet were warm this\nmorning. First time ever.",
  "So who's next?\nNobody? Shame.",
  "I slept. A whole night.\nWith the lamp off!",
  "I'm naming a price list\nafter you. Prices are up.",
  "World's saved.\nNap's back on, then.",
  [kOwCastleLine] = "The gate is open! Bowser\nis awake, and very grumpy.",
  [kOwHouseLine] = "Home needs {gift}.\nOr I'll have to leave.",
  [kOwInviteLine] = "I'd move to {town}.\nShall I pack?",
  [kOwComingLine] = "I'll come some morning.\nHave a house ready!",
  [kOwHauntLine] = "Nobody lives next door.\nNobody snores, too.",
  "Blue lights next door!\nI sleep with a pan now.",
  "Beat all of them in one\nnight, or they're back.",
  [kOwJobLine] = "Is there work for me?\nI have the whole day.",
  [kOwStopLine] = "I can't get on with it:\n{gift}.",
  [kOwWishLine] = "I have a wish:\n{wish}.",
  "Do me a favour?\n{wish}.",
  [kOwProgressLine] = "How is it going?\n{wish}.",
  [kOwGiveLine] = "Is that for me?\nGIVE {wish}?",
  [kOwLaterLine] = "Come back when you\nhave it.",
  [kOwBusyLine] = "You have plenty to do.\nCome back later.",
  [kOwDoneLine] = "That is what I needed.\nThank you kindly!",
  "That is what I needed.\nYou are a true friend!",
  [kOwOpenLine] = "I will trade with you\nnow.",
  "I will work metal for\nyou now.",
  "Ask me anything\nfrom now on.",
  "There is a bed for you\nhere now.",
  [kOwMoreLine] = "I have more for you\nfrom now on.",
  [kOwLessonLine] = "Oh! You fell asleep on the\nroad again. Long journey?",  // Talk.
  "Welcome to {town}.\nWe're low on helping hands.",
  "Cold for the time of year,\nno? The world is cooling.",
  "Bowser sits on the fire at\nthe bottom of the world.",
  "Seven keys lock him in. His\ncrew has every one of them.",
  "First things first. You\ncan't fight with bare hands.",
  "Dig 8 stone and 4 dirt.\nWe'll build you a bench.",  // Dig: this page alone.
  "Good hands! Now open your\nbag and make a bench.",
  "Put it down somewhere flat.\nA bench needs room.",
  "Next, a furnace. 20 stone,\nand a good hot fire.",
  "Stuck in a hole? Put blocks\nunder you as you jump.",
  "See the reddish dots?\nThat's copper. Bring some.",
  "Three ore make one bar.\nTwo bars make a sword.",
  "Now you look like trouble.\nThe good kind.",
  "Sun's going down. Carry a\ntorch or carry regrets.",
  "No coal? Take these four.\nPay me back in stories.",  // In place of the page before.
  "The inn has a bed for you.\nThings look smaller at dawn.",
  "Something big moved in\nunder a hollow stump.",  // And where that is.
  [kOwEggLine] = "A cave hides a spotted egg.\n{n} {way}, {deep}.",
};

// The step's first page. Lessons end at the last page of their step.
int OwLessonLine(int step) {
  static const uint8_t first[] = {0, 0, 6, 7, 8, 9, 11, 12, 13, 16, 17};
  return kOwLessonLine + first[step];
}

const char *OwTalkText(uint32_t line) {
  return line < kOwLineEnd && kLines[line] ? kLines[line] : "";
}

void OwTalkFill(char *out, size_t size, const char *text, const OwTalkWords *w) {
  size_t n = 0;
  char number[12];
  snprintf(number, sizeof(number), "%u", (unsigned)w->n);
  const struct { const char *token, *value; } words[] = {
    {"{town}", w->town}, {"{name}", w->name}, {"{n}", number}, {"{gift}", w->gift}, {"{hate}", w->hate},
    {"{fort}", w->fort}, {"{way}", w->way}, {"{deep}", w->deep}, {"{wish}", w->wish}};
  while (*text && n + 1 < size) {
    const char *value = NULL;
    for (size_t i = 0; *text == '{' && i < sizeof(words) / sizeof(*words); i++)
      if (!strncmp(text, words[i].token, strlen(words[i].token))) {
        value = words[i].value;
        text += strlen(words[i].token);
        break;
      }
    if (!value) out[n++] = *text++;
    else while (*value && n + 1 < size) out[n++] = *value++;
  }
  out[n] = 0;
}

// Shared simulation state: turning a page can change when a shop opens.
int OwTalkNews(OwFolk *f, int player, const OwStory *s, uint32_t clock) {
  int key = s->last_key;
  if (!s->key_clock || clock + 1 - s->key_clock >= kOwKeyTalkDays * kOwDayFrames ||
      !OwStoryBit(key) || (f->did[player] >> 4) == key)
    return 0;
  f->did[player] = (f->did[player] & 15) | (key << 4);
  return key;
}

// `n` counts this villager's talks. Strangers mix small talk and work; people who know the player say more of themselves.
static int Greeting(const OwNpc *npc, const OwTalkMood *mood, uint32_t n) {
  const uint8_t *trait = mood->who.trait;
  int role = 1 + npc->role * kOwGreetings, first = kOwTraitLine + 2 * trait[0], second = kOwTraitLine + 2 * trait[1];
  if (mood->news) {
    int key = mood->news;
    return key % 3 == 1 ? kOwKeyLine + 3 * trait[0] + key / 3 : kOwCommonLine + key - 1;
  }
  if (mood->ending) {
    switch (trait[0]) {
      case kTraitBrave: return kOwBraveEnd;
      case kTraitTimid: return kOwTimidEnd;
      case kTraitGreedy: return kOwGreedyEnd;
      case kTraitLazy: return kOwLazyEnd;
      default: return kOwEndingLine;
    }
  }
  if (mood->newcomer) return kOwNewcomerLine;
  if (mood->level == kLevelStranger) return n & 1 ? role + n / 2 % kOwGreetings : first + (n >> 1 & 1);
  switch (n % 9) {
    case 0: return first;
    case 1: return kOwLikesLine;
    case 2: return second;
    case 3: case 7: return role + n / 9 % kOwGreetings;
    case 4: return first + 1;
    case 5: return kOwDislikesLine;
    case 6: return second + 1;
    default: return first;
  }
}

void OwTalkStart(OwDialogue *d, int player, int32_t left, const OwNpc *npc, uint32_t clock, const OwTalkMood *mood) {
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
  bool asleep = OwIsNight(clock) && !OwHasTrait(&mood->who, kTraitNightOwl);
  // Key news can arrive after today's first talk. The page that hands over a gift needs a gift.
  int page = mood->page;
  if (mood->news && page == kPageNone && mood->level >= kLevelClose)
    page = mood->level == kLevelBest ? kPageBest : kPageClose;
  d->player[player] = (OwTalk){npc->id, asleep ? kOwNightLine : Greeting(npc, mood, npc->who % 36 + d->count[i]), asleep ? 0 : page};
  if (++d->count[i] == 0)
    d->count[i] = 36;  // Preserve the cycle and reserve zero for unused sites.
}

// A talk goes greeting, second page, then what the villager does for a living.
void OwTalkAdvance(OwTalk *talk, int role, int fort) {
  int line = talk->line, next = 0;
  if (line == kOwOutLine) next = kOwFineLine;
  else if (line == kOwTradeLine) next = kOwBuy;  // Keep the trader id and the conversation freeze.
  else if (line == kOwUpgradeLine) next = kOwUpgrade;
  else if (line == kOwFortLine) next = talk->cursor ? kOwHintLine + talk->cursor - 1 : 0;
  else if (line >= kOwLessonLine) {
    int page = line - kOwLessonLine;
    if (page < 6 || page == 9 || page == 13) next = line + 1;
    else if (page == 17) next = fort ? kOwFortLine : 0;
  }
  else if (line >= kOwWishLine) next = !talk->cursor ? 0 : role == kNpcTrader ? kOwTradeLine : role == kNpcSmith ? kOwUpgradeLine : role == kNpcInnkeeper ? kOwLiveLine : fort ? kOwFortLine : kOwGateLine;
  else if (talk->cursor && !OwShopOpen(line) && line != kOwHouseLine) next = kOwGiftLine + talk->cursor - 1;
  else if (line < kOwNightLine || (line >= kOwTraitLine && line < kOwLovedLine) || (line >= kOwLikesLine && line <= kOwLostLine) || line >= kOwCommonLine)
    next = role == kNpcTrader ? kOwTradeLine : role == kNpcSmith ? kOwUpgradeLine : role == kNpcInnkeeper ? kOwLiveLine : fort ? kOwFortLine : kOwGateLine;
  *talk = next ? (OwTalk){talk->npc, next, next == kOwFortLine ? fort : 0} : (OwTalk){0};
  talk->voice = 0;  // Ticket 212: the new line starts at its first frame, so its first blip sounds.
}
