# 054 — Generator v2: unbounded width

Phase: 3b · Depends on: 052 · Branch: ow/054-gen-unbounded · Status: todo

## Goal
The world is near-infinite across (BIOMES.md, "World size"; QUESTIONS G9). `OwGenChunk` must generate any chunk
column in ±31,250 (= ±1,000,000 tiles) exactly and seamlessly. Depth stays at `kOwWorld2H` rows.

## Context
- `src/ow_gen2.c/.h`: `kOwWorld2W = 4096`, with bedrock walls at both edges (`kGenWallCols`).
- `src/ow_noise.c`: integer noise. Check every multiply for overflow at x = ±1,000,000: products like
  `x * kOwOne` overflow `int32` and must use `int64_t`.
- `OwHash3` takes ints. Keep it, but make sure negative coordinates hash well (no mirror symmetry around 0).

## Files
- **edit:** `src/ow_gen2.c`, `src/ow_gen2.h`, `src/ow_noise.c`, `src/ow_noise.h` (only where overflow needs it),
  `tests/ow_gen2_test.c`, `tests/ow_noise_test.c`, `tools/ow_preview.c` (an x offset argument)
- **do not touch:** game code (the game still uses the old 2048-wide world until a later ticket)

## Spec
- Remove `kOwWorld2W` and the side walls. Keep the floor bedrock. Chunk x is an `int32` in [-31250, 31249].
- `OwSurface2(seed, x)` and `OwGenChunk` are defined for that whole range.
- No overflow anywhere (use `int64_t` where a product can pass 2^31). No floats.
- The preview tool takes an optional start column: `ow_preview SEED out.bmp SCALE [X0]`.

## Acceptance
- [ ] No warnings, and `make test` passes. All 048/052 proportion asserts still pass at x≈0. New tests:
  - seams: chunks at cx = -31250, -1, 0, 1 and 31249 join their neighbours with no seam (compare the edge columns
    with a chunk generated one column over);
  - the same proportion asserts on a 2048-column sample at x0 = 900,000 and at x0 = -900,000 (each within ±25% of
    the values at 0);
  - no symmetry: `OwSurface2(seed, x) != OwSurface2(seed, -x)` for most x (at least 90% of 1,000 samples).
- [ ] Update the golden hash.
- [ ] Generating 1,000 chunks at random x still takes under 1 s.
