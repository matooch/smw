// Ticket 212: villagers make a sound when they talk. A villager "speaks" in short blips: while a
// line is open, one blip in some of the line's 6-frame steps, in a rhythm from a hash of the npc
// and the line. `voice` is the talk's own step counter (the voice byte of OwTalk, counted by
// OwVoiceStep), so the blips follow the line from its first frame, not the whole clock: the line
// opens on a press and the first frame of the line always sounds. Bit 0 of the mask is always set;
// the rest come from the hash, so a line can be short or long, and a bit is only set when the step
// before it is quiet: never two blips in a row without a gap. At most 8 blips per line, and the
// tail of a line goes quiet. Pure and stateless: every blip follows from (npc, line, voice)
// alone, so a rollback replay derives the same sound (WORKFLOW rule 7). Unit-tested in
// tests/ow_voice_test.c.
#include "ow_voice.h"
#include "ow_dialogue.h"
#include "ow_rng.h"

bool OwVoiceLine(uint16_t line) {
  return line && !OwShopOpen(line);  // A shop screen is not a talk.
}

uint32_t OwVoice(uint32_t npc, uint8_t line, uint32_t voice) {
  if (!OwVoiceLine(line) || voice >= kOwVoiceBlips) return 0;
  // A voice per villager: the three stock clicks, one each.
  uint32_t sound = OwHash3(212, (int32_t)npc, 0) % kOwVoices;
  // A rhythm per line: which steps blip. Bit 0 is always set (the first frame of the line sounds,
  // the line opens on a press and the talk is read before the step); the rest come from the hash,
  // so a line can be short or long. A bit is only set when the step before it is quiet: no two
  // blips in a row without a gap. The mask has at most 8 bits.
  uint32_t r = OwHash3(213, (int32_t)line, (int32_t)npc);
  uint32_t mask = 1;
  int bits = 1;
  for (int s = 1; s < kOwVoiceBlips && bits < kOwVoiceBlips; s++)
    if ((r >> s) & 1 && !(mask & (1u << (s - 1)))) mask |= 1u << s, bits++;
  if (!((mask >> voice) & 1)) return 0;
  return sound == 0 ? kOwVoiceLow : sound == 1 ? kOwVoiceMid : kOwVoiceHigh;
}