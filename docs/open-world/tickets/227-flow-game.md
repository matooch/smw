# 227 — Water flows into what you dig

Part of: 202 · Agent: Sonnet · Branch: ow/227-flow-game · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Files
src/ow_mode.h, src/ow_mode.c, src/ow_edit.c, src/ow_edit.h, src/ow_zones.c, src/ow_save.*, src/ow_saveio.c, src/coop.c, tests/ow_save_test.c

## Facts
- `BreakTile(player, x, y)` in src/ow_edit.c is where every broken block goes: tools, bombs, raiders. x, y are window tiles. `OwDoorToggle` opens doors.
- `OwWriteCastleTile` shows how a tile is written at world coordinates whether or not it is in the loaded window: in the window through the level table plus `OwZonesNoteEdit`, outside through `OwStoreSet`.
- State shared by the zones is stepped once a frame by one zone. Search how `OwJobsStep` or `OwTownStep` makes sure of that and do the same.

## Steps
1. Put `OwFlow flow` (ticket 226) into the shared state: the recipe in QWEN.md, all of its places, with a new save version. Older files: empty.
2. In src/ow_edit.c write the two callbacks. tile: `OwTileAt` inside the window, else `OwWorldTile(&g_ow.edits, g_ow.seed, x, y)`. Return kMatBedrock (so nothing flows there) for rows outside the world, for
   `OwIsNoBuild(x, y)`, and inside houses of villages (`OwCanBuild` tells protected land; read it first). fill: like OwWriteCastleTile, for kMatWater, only over kMatAir.
3. Call `OwFlowOpen` at the end of a successful `BreakTile`, and when a door opens.
4. Step it: 2 cells every frame. Outside the loaded windows it goes on in the same way.
5. Is water drawn and swum in when it is an edit instead of generated? Check `OwTileToMap16(kMatWater)` and `OwMap16ToTile`, and that a saved and loaded edit of water comes back. Fix what is missing.

## Accept
- [ ] A run: find water (`OwGenTile` of a flooded maze, or place the player with `tp`), dig beside it, pictures while it runs and when it has stopped. Log "ow flow open at x,y level n".
- [ ] Save in the middle of a flow and load: it goes on.
- [ ] Self-check over a flow, solo and two players. A broken block away from water changes nothing.
