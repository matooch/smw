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
