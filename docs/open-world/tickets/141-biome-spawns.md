# 141 — Enemies by biome, and enemies inside caves

Phase: 4 · Depends on: 040, 050, 055 · Branch: ow/141-biome-spawns (from ow/int-1222) · Status: done · Owner: Codex

## Today
- `OwSpawnGameStep` (`src/ow_spawn_game.c`) always calls `OwSpawnPick` with `kOwBiomePlains, false`. Only Goombas,
  green Koopas and Rexes ever appear. The forest, desert, snow and cave tables in `src/ow_spawn.c` are unused.
- It spawns only in the air above the first solid row of the window, so nothing spawns inside a cave.

## Steps
1. **Biome.** A pure function in `ow_spawn.c` maps a world column and row to a table. Forest uses the forest table.
   Desert and snow come from the plains variants in `ow_gen2.c`. Kingdom, sky and night use plains for now: their own
   tables come later from a biome sheet. Below the surface band (`OwLayerAt`), use the underground table.
2. **Cave positions.** When the player is underground, pick a column as today, then find a floor near the player's row:
   an air tile with 2 free rows and solid ground below, at most 10 rows away. It must be outside the camera view, or
   behind solid tiles in the column. No position means no spawn.
3. **Sprites.** Swooper hangs from a ceiling, so give it a ceiling position. Check that every sprite in every table
   appears with correct graphics. Leave out any that don't and list them in your report.
4. **Limits stay:** caps, rates, no day spawns in villages, none in outposts, none on no-build or castle-stone cells.
5. **Zones and online:** everything read must be in the snapshot or pure.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests for the biome mapping and the cave position rule.
- [ ] With `SMW_OW_LOG=1`: a run in each of plains, forest, desert, snow and a cave spawns from the right table. Frames
      viewed for each sprite.
- [ ] Self-check: 0 mismatches on the surface and in a cave. Online 8/9 to 3,600: 0 diverged.

## Done and review (Codex, Claude review, 2026-12-22)
43f295f, plus a follow-up from Claude. **Accept with a gap.** Merged into `ow/int-1222`.
- **Works:** each surface biome uses its own table, and enemies spawn on cave floors.
- **Gap:** Rex, Monty Mole, Buzzy Beetle, Dry Bones and Swooper have wrong graphics in the open world, because their
  tiles are in sprite banks that aren't loaded. Codex left them out. Ticket 153 brings them back.
- **Follow-up:** that left Chargin' Chuck, the toughest enemy, as the only one in caves. Caves now mix Spinies, red Koopas
  and Bob-ombs, with Chuck rare.
- **My checks on the merged build:** `make test` passes; surface and cave self-checks 0 mismatches; online to 3,600,
  0 diverged.
