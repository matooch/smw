# 142 — Torches: craft, place, light

Phase: 5 · Depends on: 108, 141 · Branch: ow/142-torches (from 141) · Status: done · Owner: Codex

## Today
Torches (item 20) are sold and found in chests, but have no recipe, can't be placed and give no light. The day/night and
cave tint is in `src/ow_tint.c`.

## Steps
1. **Recipe.** 1 coal + 1 stalk makes 4 torches, by hand (no station).
2. **Placing.** A torch goes on an air tile that touches solid ground, a wall or a back wall. It is not solid, breaks in
   one hit and drops itself. It breaks when its support is removed. Use a free tile id, saved like any other edit.
3. **Light.** Render only: tiles near a torch are drawn less dark, falling off over about 7 tiles. Lava, lanterns and
   the furnace can use the same function later. Integer math. Nothing enters the snapshot or hash.
4. **Speed.** Measure the cost at 50% zoom with 30 torches on screen. Keep it under 1 ms per frame.
5. **Art.** An original torch tile drawn in code, 2-4 frames. Nothing from the ROM.
6. **Spawns.** No enemy spawns within 8 tiles of a torch (extend 141's position rule, deterministic).

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests for the recipe, support rule and spawn rule.
- [ ] Frames viewed: a dark cave with and without torches, and the surface at night. The time measurement.
- [ ] Place, save, reload: the torch is there. Self-check 0 mismatches; online 8/9 to 3,600: 0 diverged.

## Review (Claude, 2026-12-22)
**Accept.** Merged. Frames viewed. Torches also stand on ledges since the 144 merge. `make test` passes, self-check 0 mismatches, online 0 diverged on the merged build (0a19c42).
