# 012 — Phase 1 acceptance run (Claude + owner, not the local model)

Phase: 1 · Depends on: 001–011 · Branch: feat/open-world · Status: todo

## Goal
Confirm PLAN Phase 1 is done before any Phase 2 ticket starts.

## Checks
- [ ] `make test` green on a clean checkout of `feat/open-world`.
- [ ] macOS build; Windows TCC build (`run_with_tcc.bat`) if available; `ios/build.sh` and `android/build.sh` build.
- [ ] Same seed → same first screen on two launches (screenshot compare).
- [ ] Local 2P: both players dig and place.
- [ ] Online 2P on one Mac, 3,600 frames scripted or played, no divergence; `SMW_OW_SELFCHECK` clean.
- [ ] Owner play-test from `/Applications/SMW.app`.
- [ ] `git log feat/open-world` contains no ROM-derived files (`git ls-files | grep -E '\.(sfc|smc)$|smw_assets.dat'`
  is empty).
- [ ] PLAN/QUESTIONS updated with what Phase 1 taught; Phase 2 tickets written.

## Run (Claude, 2026-12-19)
`ow/010-online-seed` (32898ec) was fast-forwarded into `feat/open-world` on the owner's say-so and checked out clean
at `/Users/bigman/Github/smw-ow-012`.
- [x] `make test` passes ok ×4 on the clean checkout, and `make -j8` gives no warnings.
- [x] macOS build passes. `ios/build.sh` (simulator) and `android/build.sh` both build. Windows TCC is not run: there
  is no Windows machine.
- [~] Same seed gives the same world. The level-table hash matched across launches in 005 (d8affd7f for seed 1234).
  No screenshots were compared.
- [ ] Local 2P digging and placing: owner to check.
- [x] Online 2P on one Mac, scripted, ran 4,200+ frames with no divergence and 0 waits on both sides. The
  `SMW_OW_SELFCHECK` offline run was clean at 360, 720 and 1080. The self-check does not run in co-op mode.
- [ ] Owner play-test from `/Applications/SMW.app`: needs an install of this build.
- [x] No ROM-derived files are tracked.
- [ ] PLAN/QUESTIONS lessons and Phase 2 tickets: next.
