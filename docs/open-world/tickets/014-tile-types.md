# 014 — Distinct tiles for grass, dirt and stone

Phase: 2 · Depends on: 013 · Branch: ow/014-tile-types · Status: todo

## Goal
Grass, dirt and stone each use a different solid Map16 tile that looks right, and the game can tell them apart, so
digging knows what was dug.

## Context
- `OwTileToMap16` (`src/ow_level.c`) maps every solid tile to 0x100 today, because 0x100 is the only tile proven
  solid. `OwSetTile` (`src/ow_edit.c`) supports only 0x25 and 0x100.
- Ticket 005: Map16 numbers depend on the level's tileset; the boot level is `0x01` (read `ow_mode.c`).
- A Map16 tile's behaviour comes from its "acts like" setting. Find the table in the source and read it for the
  candidates. Candidates to try: cement block 0x130 for stone, and grass-tileset ground fill tiles for dirt. The
  tiles must be solid on all sides.
- `smw_assets.dat` is ROM-derived: read it locally if needed, but never copy its bytes into the repo, the tests or
  the report.
- Use 013's `SMW_SHOT` to check the look; put the PNGs in the report (outside the repo).

## Files
- edit: `src/ow_level.c` (`OwTileToMap16`, plus a new `OwMap16ToTile`), `src/ow_edit.c` (`OwSetTile` accepts any
  Map16 that `OwTileToMap16` returns), `src/ow_level.h`

## Acceptance
- [ ] Builds with no warnings, and `make test` passes.
- [ ] Mario stands on, and is blocked by, all three tile types from every side. Check by script or by the existing
  scripted pads.
- [ ] Digging each type still works, and placing still works.
- [ ] A PNG from `SMW_SHOT` shows the grass top, the dirt below it and the stone deeper down as three distinct looks.
- [ ] The §6 two-instance determinism run passes.
- [ ] Manual (owner): the tiles look right.

## Out of scope
New art and other tilesets.
