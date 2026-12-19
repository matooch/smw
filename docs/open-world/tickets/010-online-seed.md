# 010 — Online: host's seed reaches every machine

Phase: 1 · Depends on: 006, 008 · Branch: ow/010-online-seed · Status: todo

## Goal
`./smw --coop-host 127.0.0.1 47861 --simultaneous --open-world 1234` and a plain `--coop-join` play the same
generated world together; digging/placing stays in sync.

## Context
- `src/coop.c`: `kProtocolVersion = 14` (line 56); `kWelcomePacket` with `kWelcomeSize = 7` (lines 63, 99, 995,
  1038); the welcome packet and campaign header carry the play mode. Add the open-world flag + 8-byte seed the same
  way and bump the protocol to 15.
- `main.c:724–747` parses `--coop-host … --simultaneous`; allow `--open-world SEED` there.
- Joiners must set `g_ow` before the first checkpoint loads, as `SmwOnlineSetParty` does for `g_simultaneous_coop`
  (`src/smw_player_setup.c:460`).
- Block edits need no packets: they come from inputs inside the simulation (PLAN §2.7).

## Files
- edit: `src/coop.c`, `src/main.c`, `src/ow_mode.c`; README's online section gets one sentence for `--open-world`

## Acceptance
- [ ] `make -j8` builds with no warnings (`-Werror` is on).
- [ ] `make test` passes.
- [ ] Two instances on one Mac: both show the same terrain; each player digs and places; the other sees it.
- [ ] Determinism: the WORKFLOW §6 two-instance run (3,600 frames) shows no "Game state diverged".
- [ ] Kill and restart the joiner: it rejoins at the shared checkpoint with the edits present.
- [ ] Non-open-world online simultaneous and alternating co-op still work (protocol 15 on both ends).
- [ ] `SMW_COOP_STATS=1` output for a 1-minute digging session pasted in the report.

## Out of scope
Headless server and drop-in join (Phase 2b).

## Review (Claude, 2026-12-19)
Implemented by a Sonnet subagent on `ow/010-online-seed` (32898ec), branched from `ow/009-place`.
Verdict: **accept, pending the owner's two-machine check.**
- Protocol 15. The welcome packet carries the open-world flag (byte 7) and the 8-byte seed. The joiner sets `g_ow`
  before any checkpoint loads.
- `--open-world SEED` works inside the `--coop-host` option list. `SMW_OW_SCRIPT=1|2` is a 9-line scripted pad in
  main.c, active only with the env var.
- Results from two instances on one Mac, with a plain joiner:
  - Tile writes were identical on both.
  - 4,800 frames passed with no divergence and 0 waits.
  - Rejoin with `--campaign` resumed from the frame-1800 checkpoint with the edits present.
  - Plain simultaneous and alternating online co-op still connect.
- `make -j8` gives no warnings and `make test` is ok ×4.
- Rejoin without `--campaign` ends the session; that was already the behaviour before 010.
