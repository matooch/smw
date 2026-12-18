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
