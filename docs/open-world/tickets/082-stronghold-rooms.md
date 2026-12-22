# 082 — Stronghold room files, checker and placement

Phase: 7 · Depends on: 081, 083, 144 · Branch: ow/082-stronghold-rooms (from ow/int-1222 once 144 is merged) · Status: accepted, merged · Owner: Opus

Design: [STRONGHOLDS.md](../STRONGHOLDS.md) sections 1-5. That file is exact; follow it.

## Steps
1. **Fix the 083 parts** as listed in section 1: parts from room files, channels per room, timers that turn the channel off,
   cells that turn solid only when empty, fort keys that can't leave the stronghold.
2. **Room files** (section 2): `assets/forts/1-root-fort.txt` with the nine maps from section 5, `build.py`, and the
   generated `src/ow_fort_data.h`. The checker enforces section 2.3 and is part of `make test`.
3. **State and resets** (section 2.4), fixed size, in `g_ow`, hashed, saved.
4. **Placement** (section 3) for stronghold 1 only: the forced root hollow, the stump, the shaft and the apron. Keep the
   rest table-driven so later strongholds are data.
5. **Fixtures:** key chest, lantern checkpoint, supply chest, exit pipe, way out. Leave the boss gate open until 084.
6. **No skipping** (section 4), including no placing, no take-off and no sprinting inside.
7. Debug switch `SMW_OW_FINDFORT=1` starts on the apron.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. The checker rejects a broken map in a test.
- [ ] A scripted player finishes rooms 1-7 in order. Frames of every room viewed.
- [ ] Each room resets as designed; save and reload halfway keeps finished rooms.
- [ ] Old worlds load with edits and story state kept.
- [ ] Self-check 0 mismatches; online 8/9 to 3,600 and a two-player run through rooms 1-3: 0 diverged.
