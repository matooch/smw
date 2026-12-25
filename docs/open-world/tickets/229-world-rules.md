# 229 — A number that says which rules a world was made with

Part of: 203 · Agent: Sonnet · Branch: ow/229-world-rules · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Why
New ground and growing villages may only appear in worlds made from now on. Old worlds must stay as they are.

## Files
src/ow_mode.h, src/ow_mode.c, src/ow_world.h, src/ow_world.c, src/ow_save.*, src/ow_saveio.c, src/main.c, src/coop.c, tests/ow_save_test.c

## Steps
1. `uint8_t rules` in the shared state (recipe in QWEN.md) and in the world file. An older file, or one without it: 0. A world that is started new: `kOwRulesNow = 1`. Find where a new world begins: `BeginWorld`
   and the `--open-world SEED` path in src/main.c, and where a found save replaces the state in src/ow_saveio.c.
2. The generator is pure and gets only the seed. Give it the rules through one setter, as `OwFortSetPlaces` does for the strongholds: `void OwWorldSetRules(int rules); int OwWorldRules(void);` in
   src/ow_world.c. Setting another number calls `OwWorldForget()`. Call the setter wherever the state is set or loaded: new world, loaded world, a joiner who gets the world, and `OwZonesLoad` / `OwSaveLoad` on load.
3. Online: the host's number must be with the joiner before anything is generated. See the welcome packet in src/coop.c (byte 7 carries the difficulty in bits 2-3): put the rules into bits 4-7 and mask what
   reads the difficulty.
4. `SMW_OW_RULES=n` (debug) sets the number of a new world. Old scripts (`SMW_OW_SCRIPT` without `SMW_OW_START=1`) start with 0, so that they stay as they are.
5. Nothing uses the number yet.

## Accept
- [ ] Save test: 1 comes back as 1, an older file gives 0.
- [ ] Logs: new world 1; the same world loaded again 1; a copy of an old world (`~/Library/Application Support/SMW/saves/ow_777`, copied, never the original) 0.
- [ ] An online pair (`--coop-host` / `--coop-join`, see debug-switches.md): both print the same number. Self-check run.
