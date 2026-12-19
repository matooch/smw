# 007 — X is its own button in open-world mode

Phase: 1 · Depends on: 004 · Branch: ow/007-x-input · Status: todo

## Goal
In open-world mode X no longer acts as run/fire; a per-player helper reports X held/pressed for later tickets.

## Context
- `src/smw_00.c:593–596`: SMW merges X into the Y bit: `io_controller_hold1 = copy | hold2 & 0xC0` and
  `io_controller_press1 = copy | press2 & 0x40`. Bit 0x40 of `io_controller_hold2`/`press2` (`g_ram+0x17/0x18`) is X
  alone; 0x80 is A.
- Players 2–4 are run by swapping RAM contexts (`src/smw_players.c`), and the controller bytes 0x15–0x19 are part
  of each context, so reading `io_controller_press2 & 0x40` while a player is loaded gives that player's X.
- Owner decision: B jump, A spin jump, Y run/grab and use-item; X digs/places (QUESTIONS G1, G1a).

## Files
- edit: `src/smw_00.c` (mask `0x40` out of the hold2/press2 merge when `g_ow.active`; ≤ 4 lines)
- edit: `src/ow_mode.h/.c` (`bool OwXPressed(void); bool OwXHeld(void);` reading the live bytes)

## Acceptance
- [ ] `make -j8` builds with no warnings (`-Werror` is on).
- [ ] Open-world: holding X does not make Mario run; Y still runs and picks up.
- [ ] Without the flag: X still runs exactly as before.
- [ ] Local `--simultaneous-coop 2` with `--open-world`: player 2's X is also no longer run (check by play).

## Out of scope
Doing anything on X.

## Review (Claude, 2026-12-19)
Implemented by a Sonnet subagent on `ow/007-x-input`, branched from `ow/006-ow-state`.
Verdict: **accept, pending the owner's play checks** (30258be).
- X is masked out of the X-into-Y merge on all three input paths:
  - the stock `PollJoypadInputs` (`src/smw_00.c`)
  - `SmwAlternatingReadController` (`src/smw_player_setup.c`; 3–4 local players and online)
  - `SmwStepExtraPlayer` (`src/smw_rtl.c`; simultaneous players 2–4)
- Each path uses `OwMergeMask`. It is the identity when `g_ow.active` is off, so the normal game is unchanged.
- A still merges as before. `OwXHeld` and `OwXPressed` read the raw hold2/press2 bit.
- 14 insertions, 6 deletions. Line endings are kept.
- `make -j8` gives no warnings; `make test` is ok ×3.
- Owner to check:
  - With `--open-world`, holding X walks and holding Y runs.
  - Without the flag, X still runs.
  - Player 2 behaves the same with `--simultaneous-coop 2 --open-world`.

## Owner check (2026-12-19)
**Passes** for player 1 in open-world mode: X walks, Y runs. Co-op player 2 is not checked yet.
