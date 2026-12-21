# 105 — Co-op: players too far apart vertically

Phase: 3b · Depends on: 103 · Branch: ow/105-coop-vertical-spread (from ow/deep-zoom-int) · Status: dropped (owner: independent players, see 106) · Owner: —

## Problem
The 27-row window can't hold two players more than about 17 rows apart. Then the vertical re-base holds (it logs
`ow rebase y: held, players on rows ...` in `src/ow_level.c`), and the deeper player can't dig past table row 25.

## Fix
- Use the existing co-op rescue bubble (`src/smw_rtl.c`: `bubbled`, the bubble that floats a lagging player back to
  the leader).
- When the vertical re-base would hold because of the spread, bubble the player who is **not** player 0 (the
  "leader"), the same way a player left far behind horizontally is bubbled.
- Read how the horizontal "too far behind" check decides to bubble, and add the vertical case next to it.
- It runs in simulation, so it must be deterministic and integer-only, with no new state unless needed. If new
  state is needed, add it to the snapshot and hash the way the existing co-op fields are.
- Once the bubble brings the player back within the band, the re-base resumes.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] Self-check walk: 0 mismatches
      (`rm -rf saves; SMW_OW_SELFCHECK=1 SMW_OW_WALK=1 SMW_SHOT=2400:...:quit ./smw --open-world 1`).
- [ ] Online, run from the repo folder:
      `SMW_OW_GIVE=2 SMW_OW_SCRIPT=16 ./smw --coop-host 127.0.0.1 47861 --simultaneous --open-world 1234` on the
      host, and `SMW_OW_SCRIPT=9 ./smw --coop-join 127.0.0.1 47861` on the joiner.
      - The host digs down and the joiner stays up.
      - The log shows the joiner bubbled instead of a lasting "held".
      - 0 "diverged" lines in both logs by frame 3,600.
