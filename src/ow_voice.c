// Ticket 212: villagers make a sound when they talk. A villager "speaks" in short blips: while a
// line is open, one blip in some of the clock's 6-frame steps, in a rhythm from a hash of the npc
// and the line. The first blip is the first frame of the line (the line opens on a press, and the
// talk is read before the step), then blips and quiet steps alternate: never two in a row without
// a gap. At most 8 blips per line, and the tail of a line goes quiet. Pure and stateless: every
// blip follows from (npc, line, clock) alone, so a rollback replay derives the same sound
// (WORKFLOW rule 7). Unit-tested in tests/ow_voice_test.c.
#include "ow_voice.h"
#include "ow_dialogue.h"
#include "ow_rng.h"

bool OwVoiceLine(uint16_t line) {
  return line && !OwShopOpen(line);  // A shop screen is not a talk.
}

uint32_t OwVoice(uint32_t npc, uint8_t line, uint32_t clock) {
  if (!OwVoiceLine(line)) return 0;
  // A voice per villager: the three stock clicks, one each.
  uint32_t voice = OwHash3(212, (int32_t)npc, 0) % kOwVoices;
  // A rhythm per line: which steps blip, and where the talk ends. Bit 0 is always set (the first
  // frame of the line sounds, the line opens on a press and the talk is read before the step);
  // the rest come from the hash, so a line can be short or long. A bit is only set when the step
  // before it is quiet: no two blips in a row without a gap. The mask has at most 8 steps.
  uint32_t r = OwHash3(213, (int32_t)line, (int32_t)npc);
  uint32_t mask = 1;
  int bits = 1;
  for (int s = 1; s < kOwVoiceBlips && bits < kOwVoiceBlips; s++)
    if ((r >> s) & 1 && !(mask & (1u << (s - 1)))) mask |= 1u << s, bits++;
  uint32_t step = clock / kOwVoiceStep;
  if (step >= kOwVoiceBlips || !((mask >> step) & 1)) return 0;
  return voice == 0 ? kOwVoiceLow : voice == 1 ? kOwVoiceMid : kOwVoiceHigh;
}