# 005 — Load the generated window into the level tile table

Phase: 1 · Depends on: 003, 004 · Branch: ow/005-fill-level · Status: todo

## Goal
In open-world mode the level's tiles are replaced by `OwGenWindow(g_ow_seed)` output, the level's own sprites are not
loaded, and the player starts standing on the surface near column 16.

## Context
- Tile table: `blocks_map16_table_lo` (`g_ram+0xC800`) and `blocks_map16_table_hi` (`g_ram+0x1C800`), filled by
  `LoadLevel()` (`src/smw_05.c:2339`). Layout: read `LmFunc_InitScreenTables` / `L1_Screen_Lo` in `src/lm.c:451,489`
  to get the (x, y) → index formula for a horizontal level (screens of 16×27 tiles).
- Map16 numbers: read `GetMap16RomAddr`/`Lm_GetMap16RomAddr` (`src/lm.c:771–800`). Choose the Map16 numbers for
  grass-top, dirt and stone from the tileset the shell level uses, and air = the level's blank tile (`0x025`).
  Map16 values come only from the user's ROM at run time; commit numbers only, never graphics.
- Sprite list: `LmHook_LoadSpritesOnLevelLoad` (`src/lm.c:239`).
- Player position: `player_xpos`/`player_ypos` (`g_ram+0x94`/`0x96`).

## Files
- create: `src/ow_level.c` (`void OwFillLevelTable(void); uint16 OwTileToMap16(uint8 t);`)
- edit: `src/smw_05.c` (one call at the end of `LoadLevel` when `g_ow_active`), `src/lm.c` (skip sprite list when
  `g_ow_active`), `src/ow_mode.c` (spawn position)
- write: a 3-line comment in `ow_level.c` giving the index formula

## Acceptance
- [ ] `make -j8` builds with no warnings (`-Werror` is on).
- [ ] `make test` passes.
- [ ] `./smw --open-world 1234`: rolling grass terrain to the right as far as the level goes; no level enemies.
- [ ] Screenshots of seed 1234 from two separate launches are identical; seed 99 looks different. Attach both.
- [ ] Walking right to the end and back draws every column correctly (tile streaming works).
- [ ] Mario stands on grass at start, not inside ground.

## Out of scope
Digging, placing, co-op, saving.

## Review (Claude, 2026-12-19)
Implemented by a Sonnet subagent on `ow/005-fill-level` (d2f0cb8), branched from `ow/phase1-int`.
Verdict: **accept, pending the owner's visual checks.**
- 68 lines across 5 files. Line endings are kept.
- The fill runs from `LoadSublevel` after the level's own objects; that is right, because the end of `LoadLevel` would
  be overwritten.
- Sprites are skipped in `src/smw_02.c` (`LoadSpritesOnLevelLoad`, `ParseLevelSpriteList`), not in `lm.c`.
- The screen count is set to 32.
- Mario spawns at column 16 on the surface.
- Trace results:
  - The table matches the generator in all 512×27 cells.
  - The table FNV for seed 1234 is d8affd7f in both runs; seed 99 gives ab1a6c8b.
  - With Right held, Mario walks the whole window with no fall.
  - There are no sprites.
- `make -j8` gives no warnings, `make test` is ok ×3, and the self-check passes.
- **Known limitation:** every solid tile is Map16 0x100, so the dirt and stone look like grass tops. The other
  candidates tried were not solid. Choosing real dirt and stone tiles needs the owner's eyes; it is a follow-up
  that only changes `OwTileToMap16`.
- Assumes a non-Lunar-Magic ROM for the index formula.

## Owner check (2026-12-19)

Passed on ow/010-online-seed, seed 1234: terrain shows with no enemies, X digs, X places, placed blocks can be climbed. Placing/collecting UX still to be designed.
