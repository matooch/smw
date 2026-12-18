# 001a — Build with Apple clang 21

Phase: 1 · Depends on: 001 · Branch: ow/001a-clang21-build · Status: accepted, title screen check by owner

## Goal
`make -j8` builds again with Apple clang 21, with **no change to game behaviour**.

## Context
- Apple clang 21 (`cc --version`) rejects `smb1/smb1_00.c:963` `if (v5 < 7)`: `v5` is a `bool` from
  `__CFADD__`, so the comparison is always true and `-Werror` turns the warning
  `-Wtautological-constant-out-of-range-compare` into an error. The last good builds (Nov 30 / Dec 1) predate this
  compiler.
- `smb1/` is translated SNES code: do not change its logic. The line probably mistranslates the original, but fixing
  that is out of scope.
- `Makefile` line 7: `CFLAGS:=$(if $(CFLAGS),$(CFLAGS),-O2 -fno-strict-aliasing -Werror )`.

## Files
- edit: `Makefile` only — append `-Wno-tautological-constant-out-of-range-compare` to the default CFLAGS on line 7,
  with a one-line comment naming `smb1/smb1_00.c:963`.

## Acceptance
- [ ] `make clean_obj && make -j8` builds `smw` with no errors (paste the last 5 lines).
- [ ] If another clang-21 error appears in a different file, stop and report it (file:line and warning name); do
  not add further flags without Claude's OK.
- [ ] `make test` passes.
- [ ] `./smw` reaches the title screen (needs `ln -s /Users/bigman/Github/smw/smw_assets.dat .` in the worktree).

## Out of scope
Changing any `.c` file; iOS/Android build files.

## Review (Claude, 2026-12-18)
Verdict: **accept** (branch `ow/001a-clang21-build`, commit b438d40), pending the owner's look at the title screen.
- Diff: one CFLAGS flag plus a comment in `Makefile`, nothing else.
- Re-ran: `make -j8` builds with no compiler warnings (only the old linker note about `__DATA,__common`
  alignment); `make test` → `ok`; `./smw` stays running 8 s with no errors.
- Neither Claude nor the implementer can take screenshots here (`screencapture`: "could not create image from
  display"), so visual checks are the owner's. WORKFLOW: tickets with a visual check name the owner for it.
- Implementer notes worth keeping: a `--no-audio` option would help scripted runs (later, if needed).
