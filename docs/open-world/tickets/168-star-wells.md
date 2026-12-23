# 168 — Star wells

Phase: 4 · Depends on: 144, 086c · Branch: ow/168-star-wells · Status: accepted, merged · Owner: Codex

Design: [BIOME_SHEETS.md](../BIOME_SHEETS.md) section 4 (landmarks, star well) and its order note, [SCRIPT.md](../SCRIPT.md) (the Wind key). Some
strongholds stand thousands of columns from the start, so players need a fast way back.

## Steps
1. The well as a landmark from the generator, at the density of the design, never in a village, a stronghold or its ways in. The region
   where a world starts always has one within 150 columns of the start.
2. Place wakes it. Awake wells are world state for all players: saved, in snapshots and hashes, a bounded list.
3. Place on an awake well opens a small list of the others, by name and distance; confirm travels there. Not during a raid or a boss fight.
   Use the existing tabbed menu style. Works with mouse, keyboard and controller.
4. After the fourth key every village has one that is awake.
5. Original art as text pixel maps, with a glow at night. Older worlds get wells only where nothing was built.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests for placement over 200 seeds, saving and older files.
- [ ] A script wakes two wells and travels both ways, alone and online with a partner who stays behind: 0 mismatches, 0 diverged.
- [ ] Frames of a well asleep, awake, at night and of the list viewed. Use the next free world file version and protocol after the base's.
