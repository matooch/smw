# 035 — World preview image tool

Phase: 3b · Depends on: 034 · Branch: ow/035-gen-preview · Status: todo

## Goal
A command-line tool that draws a whole generated world to an image, one pixel per tile, so the generator can be judged
by eye without playing.

## Context
- `src/ow_gen2.h` (034): `OwGenChunk`, `OwMat`, `OwBiomeAt`. The world is `kOwWorld2W x kOwWorld2H`.
- BMP writing already exists in `src/frame_dump.c` (013); copy its header-writing approach (do not link the game).
- No ROM data is read or written.

## Files
- create: `tools/ow_preview.c`
- edit: `Makefile`: a target `ow_preview` that builds `tools/ow_preview` from `tools/ow_preview.c src/ow_gen2.c
  src/ow_noise.c src/ow_rng.c` only (CRLF file: keep CRLF). It is not part of `all`.
- do not touch: everything else

## Spec
- `tools/ow_preview SEED OUT.bmp [scale]`: 4096 x 512 image (scale 1) or downscaled by an integer.
- One fixed color per material (sky blue air above the surface, dark gray air below it, greens, browns, grays, and bright
  ore colors), and a 4-pixel band at the top colored by `OwBiomeAt`.
- Prints the material counts.

## Acceptance
- [ ] No warnings; `make test` passes; `make ow_preview` builds.
- [ ] `tools/ow_preview 1 /private/tmp/ow035-1.bmp` and seeds 2 and 3 run; convert each with
      `sips -s format png` next to it and list the PNG paths in the report.
- [ ] Also write a 2x zoom crop of the area under the spawn: `tools/ow_preview 1 OUT.bmp crop X Y W H` (crop mode),
      e.g. 256 x 128 tiles around column 2048, row 100.

## Out of scope
Game changes, interactive viewers.

## Review (Claude, 2026-12-20)
Qwen (b90ba3c). Verdict: **accept.** `make ow_preview` builds only the pure generator files. Whole-world and crop images work, with biome bands on top, and the counts print. Nit: the crop image has an unused black margin on the right and bottom.
