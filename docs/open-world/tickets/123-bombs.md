# 123 — Bombs

Phase: 5b · Depends on: 120 · Branch: ow/123-bombs (from ow/122-thrown-tools) · Status: todo · Owner: Codex

Read `docs/open-world/TOOLS.md` and the default T3.

## Spec
1. **Item.**
   - BOMB, stacking to 20, with an original icon.
   - Add a new COAL ore (rare, rows 40-150, in `ow_gen2`), placed by the generator. Recipe: 1 coal + 1 iron bar
     → 3 bombs.
   - Traders sell bombs.
2. **Use.** With bombs selected, X places a lit bomb on the aim tile, as a world entity in the simulation, not a
   tile. Y places and lights it the same way.
   - Fuse: 3 s, with a blinking draw.
3. **Blast.**
   - Radius 2, a circle. Breaks blocks that have hardness, and drops them like mining would (or no drops ⓓ: pick
     one and say which).
   - Never breaks bedrock, protected village or outpost blocks, or another player's claimed house (114, T3).
   - Damages enemies (3) and players (2 HP, through the normal damage path) in the radius.
4. **Edits.** The edits go through the normal edit path (`OwSetTile` / the 107 journal), so they're saved and roll
   back.
5. **Script.** An `SMW_OW_SCRIPT` value: place a bomb next to stone, step away, and log the broken tiles.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. A unit test covers the blast mask and the protected-block rule.
- [ ] Frames viewed and listed (never committed): before, the fuse, after.
- [ ] Self-check across a blast: 0 mismatches. A world check after the blast: 0 differing tiles. Online 8/9: 0
      "diverged" by frame 3,600.
