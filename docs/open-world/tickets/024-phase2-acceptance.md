# 024 — Phase 2 acceptance run (Claude + owner)

Phase: 2 · Depends on: 013–022 · Branch: feat/open-world · Status: todo

## Checks
- [ ] `make test` passes on a clean checkout. The macOS, iOS and Android builds all build.
- [ ] Walk 3 windows right and back; edits persist (021).
- [ ] Quit and reload restores the edits and inventory (022).
- [ ] The online rollback run with edits across a re-base has no divergence.
- [ ] The save file round-trip test passes.
- [ ] Hotbar, inventory screen and tile looks: owner play test from `/Applications/SMW.app`.
- [ ] No ROM-derived files are tracked.
- [ ] PLAN and QUESTIONS are updated, and Phase 2b and Phase 3 tickets are written.

## Run (Claude, 2026-12-19)
`ow/022-world-save` plus the 023 note (646411e) was fast-forwarded into `feat/open-world` and installed to
`/Applications/SMW.app`.
- [x] `make test` is ok ×8, `make -j8` gives no warnings, and the iOS simulator and Android builds both build.
- [x] Walk across 3+ windows and back, with edits persisting: `SMW_OW_WALK=1` with the self-check (021 review).
- [x] Quit and reload restores edits and inventory (022).
- [x] The online run with edits across re-bases has no divergence: 19,200 frames and 21 re-bases (021). Online
  load-and-join (022).
- [x] The save round-trip test passes (`tests/ow_save_test.c`).
- [ ] Owner play test: hotbar, L+R screen, tile looks, placing feel, local 2P.
- [x] No ROM-derived files are tracked.
- [ ] Phase 2b and 3 tickets: next. Camera build tickets come from S4.
