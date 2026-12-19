# 022 — World save and load

Phase: 2 · Depends on: 021 (or 020 at least) · Branch: ow/022-world-save · Status: todo

## Goal
Quitting and starting again with the same seed restores the world's edits, the players' inventories and Mario's
position.

## Context
- Data dir: `SMW_DATA_DIR` or the game folder (see how `saves/` is found in main.c). The file is
  `saves/ow_<seed>.sav`.
- Save = flush the window, then write magic `SMWOW`, version 1, seed, `window_x0`, the store's edits, each player's
  slots and P1's X/Y.
- Load happens at boot, before the window is filled, so the first frame already shows the saved world.
- Save on quit (the normal exit path) and every 5 minutes of play. Writing must not change simulation state other
  than the flush; flushing is idempotent, so it is safe.
- Online: only the host saves and loads. Joiners get the world through the existing checkpoint transfer, which
  already carries `g_ow` (OwSaveLoad). Check the checkpoint size limit with a full store.
- Bad or old files are ignored with a message on stderr. Never crash on them, and never delete them.

## Files
- create: `src/ow_save.c/.h`, `tests/ow_save_test.c` (serialise and parse round trip in memory)
- edit: `src/main.c` (quit hook), `src/ow_mode.c` (load at boot)

## Acceptance
- [ ] No warnings, and `make test` passes.
- [ ] Script: dig 3 holes and collect, quit, relaunch; `SMW_SHOT` shows the holes and the printed slots match.
- [ ] A truncated file gives an stderr message and a fresh world.
- [ ] Online with a joiner: the joiner sees the host's loaded edits.

## Out of scope
Several worlds per seed, or a world picker in the menu.
