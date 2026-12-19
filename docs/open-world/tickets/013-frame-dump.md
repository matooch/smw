# 013 — Frame dump tool (`SMW_SHOT`)

Phase: 2 · Depends on: Phase 1 · Branch: ow/013-frame-dump · Status: todo

## Goal
The game can write its rendered frame to an image file, so agents and Claude can check visuals without a screenshot.

## Context
- main.c (~line 400) draws port overlays (`GameMenuDraw…`) into `pixel_buffer` after the PPU renders. The dump
  goes after those, so it shows exactly what the player sees.
- Agents cannot take screenshots on this Mac. Claude can read PNG files: `sips -s format png in.bmp --out out.png`.

## Files
- create: `src/frame_dump.c/.h` (BMP writer, no new dependencies)
- edit: `src/main.c` (read the env var once; ≤ 10 lines at the draw site)

## Spec
- `SMW_SHOT=FRAME:PATH` writes frame FRAME (counted from 1, in drawn frames) to PATH as a 24-bit BMP.
- `SMW_SHOT=FRAME:PATH:quit` also exits with code 0 right after writing.
- `SMW_SHOT_EVERY=N:DIR` writes `DIR/frame_NNNNNN.bmp` every N frames.
- Size: the game's native width × height (`g_snes_width` × 224), not the window scale. Read the pixel format from the
  draw code; don't guess.
- The env vars are read once. With them unset nothing changes.

## Acceptance
- [ ] `make -j8` gives no warnings, and `make test` passes.
- [ ] `SMW_SHOT=300:/tmp/a.bmp:quit ./smw --open-world 1234` exits 0 and writes a BMP. `sips` converts it to a PNG,
  and the PNG shows the open-world level with Mario.
- [ ] Two runs with the same command give byte-identical BMPs, which is the same-seed check from 012.
- [ ] Plain `./smw` with no env var: unchanged.

## Out of scope
Video capture and the menu.

## Review (Claude, 2026-12-19)
Qwen did this unattended through `tools/ow-night.sh` (the first runner trial) on `ow/013-frame-dump` (3ccc0ef), in
36 minutes. The runner's checks all passed. Verdict: **accept.**
- `src/frame_dump.c/.h` holds a plain BMP writer. `main.c` gets 5 lines, after the overlays, and stays CRLF.
- I ran it myself: two `SMW_SHOT=300:…:quit` runs gave byte-identical 172,086-byte BMPs, which is the 012 same-seed
  check. The PNG shows the level with Mario.
