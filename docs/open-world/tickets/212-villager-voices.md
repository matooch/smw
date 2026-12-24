# 212 — Villagers make a sound when they talk

Phase: feel · Depends on: 192 · Agent: Qwen · Branch: ow/212-villager-voices · Status: queued 2026-12-24

**Owner:** "NPC villagers should make some sounds when they talk. Simple."

## Files
- create: src/ow_voice.c, src/ow_voice.h, tests/ow_voice_test.c
- edit: Makefile (only to add the test and its source to the lists; CRLF line endings, keep them), src/ow_mode.c (one call; LF)
- do not touch anything else.

## Facts
- `g_ow.dialogue.player[player]` is an `OwTalk` with `npc` (who) and `line` (0 = not talking). Several lines follow each other in a talk.
- A sound effect plays by writing its number to `io_sound_ch1` or `io_sound_ch3` for one frame (see src/ow_folk_game.c:79 and src/ow_mode.c). A number that is
  already set this frame must not be overwritten: check that the variable is 0 first.
- The simulation runs again in rollback, so the sound must follow from game state only: `g_ow.clock` and the talk. No static variables.

## Steps
1. Pure function `int OwVoice(uint32_t npc, uint8_t line, uint32_t clock);` returns 0 or a sound number. A villager "speaks" in short blips: while a
   line is open, a blip in some of the clock's 6-frame steps, in a rhythm from a hash of npc and line, and quiet after the first moment. As
   there is no state for when a line opened, add a `uint8_t voice` countdown to the per-player talk state only if you must; first see if `OwTalk` or its
   caller already has a timer or a spare byte you can use, and say in the report what you chose. Any new byte must be covered by the save, hash and
   zone lists where `g_ow.dialogue` is (it is copied whole, so a field inside it is covered).
2. Three voices from the hash of npc, using quiet, short stock sounds. Good candidates on io_sound_ch3: 1 (coin) is too loud; try the message-box and
   menu sounds: search src/smw_0*.c for `io_sound_ch3 =` and `io_sound_ch1 =` and choose short clicks. List your choice and why.
3. At most 8 blips per line, never two in a row without a gap. No sound for shop screens, only for spoken lines.
4. Leave the co-op protocol number alone: the merge raises it.
5. Call it once per frame where the talk is handled in src/ow_mode.c, for every player who is talking.

## Accept
- [ ] `make -j8` without warnings, `make test` passes, with tests: same input gives the same output, at most 8 blips per line, different villagers have
      different rhythms, 0 when not talking.
- [ ] A headless run with SMW_OW_FINDVILLAGE=1 and SMW_OW_SCRIPT=50 and SMW_OW_LOG=1, with a log line for each blip (only when SMW_OW_LOG is set). Paste some.
- [ ] A run with SMW_OW_SELFCHECK=1 with 0 mismatches.
