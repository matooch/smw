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
