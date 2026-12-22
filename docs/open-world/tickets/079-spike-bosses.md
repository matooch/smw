# 079 — Spike: which stock bosses run in the open world

Phase: 11 · Depends on: 053 · Branch: ow/079-spike-bosses (from ow/int-1222) · Status: todo · Owner: Codex

Read `docs/open-world/STORY.md` §4 and QUESTIONS ST1-ST6.

## Question
Which of SMW's stock boss fights can run inside the open-world window? Candidates: Big Boo, Reznor (with its
rotating platform), Bowser (the clown car), the Koopalings (Mode 7 rooms), Wendy/Lemmy (pipes), Ludwig/Iggy/Larry/
Morton/Roy, and the mid-bosses (Big Boo boss, Chargin' Chuck, Sumo Bro, Banzai Bill). Which need a separate **arena
room**, loaded on entry like SMW's boss doors?

## Method
1. **Spawn each candidate.** For each, try to spawn it in the open-world window, with an `SMW_OW_SPAWN=id,x,y` debug
   env (add it if missing; look at how 050 spawns sprites). Record:
   - Does it run? Does it draw right?
   - Does its fight end (death and the stock "boss defeated" path)?
   - Does it break the window (re-base, camera lock, music, palette, Mode 7)?
2. **Mode 7 bosses.** Find what they need: `UploadMode7KoopaBossesAndLavaAnimation` and their level modes. Estimate
   what an arena room would take: load a stock boss room on entry and return to the world after.
3. **Determinism.** For each one that runs, check the self-check (0 mismatches) and a short online run.

## Output
- `docs/open-world/spikes/S12-bosses.md`: put it in your report as text, because docs are read-only for you. Claude
  will commit it.
  - A table: boss | runs in the window? | problems | self-check | verdict (in-world, arena, or hybrid instead).
  - Frames listed for each tried boss (viewed, never committed).
- Code: only the debug spawn env and any small fixes needed to try them. Keep them behind env vars.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] The table covers every candidate, each with a frame and a verdict.
