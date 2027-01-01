#include "test.h"
#include "ow_emote.h"
#include "ow_look.h"
#include "ow_pad.h"

static void Run(void) {
  CHECK(kOwPadEmote >= kLooks);  // A look and an emote share the record's byte.
  for (int i = 1; i <= kOwEmotes; i++) {
    OwPad pad = {.slot = kOwPadLook | (kOwPadEmote + i)};
    uint8_t bytes[kOwPadBytes];
    OwPadWrite(bytes, &pad);
    CHECK(OwPadRead(bytes).slot == pad.slot);
    CHECK(OwEmoteNamed(kOwEmoteNames[i]) == i && OwEmoteNamed((char[]){'0' + i, 0}) == i);
    int right, down, drawn = 0;
    OwEmoteAt(i, &right, &down);
    CHECK(OwEmoteToward(32767 * right, 32767 * down) == i);
    for (int k = 0; k < kEmoteWide * kEmoteHigh; k++) drawn += OwEmotePixel(i, k % kEmoteWide, k / kEmoteWide) != 0;
    CHECK(drawn > 20);
  }
  const uint8_t bad[] = {kOwPadLook, kOwPadLook | kOwPadEmote, kOwPadLook | (kOwPadEmote + kOwEmotes + 1), 255};
  for (int i = 0; i < 4; i++) CHECK(!OwPadRead((uint8_t[kOwPadBytes]){0, bad[i]}).slot);
  CHECK(OwEmoteNamed("love") == 6 && !OwEmoteNamed("") && !OwEmoteNamed("9") && !OwEmoteNamed("0") && !OwEmoteNamed("HEARTS") && !OwEmoteNamed("HEAR"));
  CHECK(!OwEmoteToward(9000, -9000) && OwEmoteToward(-32768, -32768) == 8 && OwEmoteToward(3000, -30000) == 1);

  int frames = 0;
  for (uint16_t e = OwEmoteStart(8); e; e = OwEmoteNext(e), frames++) CHECK(e >> 8 == 8);
  CHECK(frames == kOwEmoteFrames && !OwEmoteNext(0));
}

TEST_MAIN(Run())
