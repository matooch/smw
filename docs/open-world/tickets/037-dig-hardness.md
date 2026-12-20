# 037 — Break with a held Y: mining time, hardness and picks

Phase: 5 · Depends on: 036 · Branch: ow/037-dig-hardness · Status: todo
(Rewritten 2026-12-20 from owner play-test notes: breaking moves from X to a held Y, like hitting in Minecraft.)

## Goal
- **Y breaks, X places.** A fresh Y press while the aim tile is a solid, breakable block starts mining it. Holding Y
  mines for the block's time, and at the end the block breaks into the inventory. Releasing Y, or aiming at another
  tile, cancels it.
- **Y still runs and fires.** Y that was already held (running) never starts mining. A Y press that aims at air, or at
  a block that cannot be broken, goes to the game as before: run, grab, fireball, cape.
- **X only places** (adjacency rules come in 041).
- **Picks and hardness.** A pick in the selected hotbar slot mines faster, and ores need a pick of their tier.
- **Progress bar.** A small bar shows the mining progress.

## Context
- Editing: `OwPlayerEdit` in `src/ow_edit.c`, run per player with that player loaded (`src/smw_rtl.c`, and
  `src/smw_00.c` for player 0). Today X latches dig or place (`OwEditLatch`, `src/ow_aim.c`) with `dig_cooldown`.
- The aim tile comes from `OwAimTarget` (`src/ow_aim.c`). Do not change the aim rules.
- **Pad bits.** For the loaded player, `io_controller_hold1` / `io_controller_press1` hold Y as 0x40. X is merged
  out of Y in open-world mode (`OwMergeMask`), so Y is the real Y button.
- **Masking Y.** Look at how `OwPlayerInput` (`src/ow_mode.c`) masks game input while the inventory is open. While
  this player is mining, Y must be removed from `io_controller_hold1`/`press1` the same way, before SMW's player code
  reads them, so Mario does not run or throw while mining. Find the right spot by checking the order in which
  `OwPlayerInput` and `OwPlayerEdit` run in a frame, and say what you found.
- `OwItem(id)` (036) gives `hardness`, `tool_tier` and `kind`. The selected item is `OwInvSelectedItem(&g_ow.inv[p])`.
- **New state.** Per-player state goes in `g_ow` (`src/ow_mode.h`) **and** in `OwSaveLoad` + `OwHash`
  (`src/ow_mode.c`).
- **Scripts.** The scripted pads in `src/main.c` (`OwScriptPad`) and `OwWalkPad` (`src/ow_mode.c`) dig with X
  today. Change them to dig with a fresh Y press and hold, so the determinism scripts keep digging.

## Files
- edit: `src/ow_edit.c`, `src/ow_aim.c/.h` (if `OwEditLatch` changes), `src/ow_mode.h/.c`, `src/ow_hud.c`,
  `src/ow_items.c/.h` (one pure helper), `tests/ow_items_test.c`, `tests/ow_aim_test.c` (if the latch changes),
  `src/main.c` (`OwScriptPad` only)
- do not touch: everything else

## Spec
- **Pure helper.** `int OwDigFrames(uint8_t block, uint8_t selected_item)` returns -1 if the block cannot be dug:
  hardness 0, or the block's tool_tier is above the pick's tier (bare hands are tier 0). Otherwise it returns
  `hardness` divided by (1 + pick tier), at least 2.
- **State per player.** `mine_x` (uint16, world column), `mine_y` (uint8, row) and `mine_left` (uint8, frames left;
  0 = not mining).
- **Start.** Y is in `press1` this frame, the player state is 0, the inventory is closed, the aim tile is solid, and
  `OwDigFrames` is at least 0. Set `mine_*` and mask Y.
- **Continue.** Y is held and the aim tile is the same. Count `mine_left` down and keep Y masked. At 0, break the tile
  as today and add the item.
- **Cancel.** Y is released, the aim changes or the player gets hurt: `mine_left = 0`.
- **X.** Place only, with today's rules and cooldown. X toward a solid tile does nothing.
- **HUD.** While `mine_left` > 0, draw a 24 x 3 px bar above that player's hearts. It fills as the mining goes on.

## Acceptance
- [ ] No warnings, and `make test` passes, including these `OwDigFrames` cases: dirt bare-handed 8, stone with a
      copper pick 10, iron ore bare-handed -1, iron ore with a copper pick 20, bedrock -1.
- [ ] The scripted dig walk (`SMW_OW_SCRIPT=1`) still digs. With `SMW_OW_LOG`, give the dig count and frames before
      and after the change.
- [ ] A script holding Y while running right never mines; a fresh press facing a wall does. Show the log lines.
- [ ] `SMW_OW_SELFCHECK=1` with the dig script prints only "ok" lines. An online two-instance run with scripts 8/9
      for 60 s has no "diverged".
- [ ] `SMW_SHOT` frame while mining stone shows the bar (PNG path in the report).

## Out of scope
- Crack graphics on the tile.
- The selector (042).
- Placement adjacency (041).
- Mouse (later).

## Review (Claude, 2026-12-20)
Qwen (b293906, 6f7679f). It hit the 90-minute limit with a fix still uncommitted. Verdict: **accept with fix.** The fix was right: a running mine masks Y in `OwPlayerInput` before SMW's player code, with a new `mine_held` field that is saved and hashed. I tested it and committed it (b1a6e86 on ow/037-dig-hardness), changing script 11 to stand still for 40 frames; with only 4, Mario's slide moved the aim off the block.
Checked: grass breaks in 8 frames and the item is added, and the progress bar shows above the hotbar (frame viewed). Self-check walk: 8 ok, 0 mismatches, hole dug. Online scripts 8/9 to frame 2,400: no divergence. `make test` ×10.
**038 started from 6f7679f, before this commit:** merge ow/037-dig-hardness into it when reviewing 038 (it now includes the 036 save fix).
