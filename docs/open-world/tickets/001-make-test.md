# 001 — ROM-free `make test` target

Phase: 1 · Depends on: none · Branch: ow/001-make-test · Status: done (accepted)

## Goal
`make test` builds and runs every `tests/*_test.c` as its own small program with no ROM, no SDL and no
`smw_assets.dat`, and exits non-zero if any test fails.

## Context
- `Makefile` has `all`, `clean`, `clean_obj`, `clean_gen`; the game links SDL via `sdl2-config`. Tests must not.
- Owner approved in-repo ROM-free tests (QUESTIONS W3).
- Later tickets add `src/ow_*.c` modules that are pure C (only `<stdint.h>`, `<string.h>`, `<stdlib.h>`).

## Files
- create: `tests/test.h` (a tiny `CHECK(cond)` macro that prints file:line and counts failures, and `TEST_MAIN`)
- create: `tests/smoke_test.c` (one passing check, proves the harness)
- edit: `Makefile` (add `test` target and `tests/*.o` cleaning only)
- edit: `.gitignore` (ignore `/tests/bin/`)
- do not touch: everything else

## Steps
1. `tests/test.h`: `static int g_fail; #define CHECK(c) ...` and `#define TEST_MAIN(body) int main(void){ body; if(g_fail) {printf("%d failed\n", g_fail); return 1;} puts("ok"); return 0; }`.
2. Makefile `test` target: for each `tests/X_test.c`, compile `tests/X_test.c` plus every `src/ow_*.c` that exists
   (use `$(wildcard src/ow_*.c)`) with `$(CC) -O1 -Wall -Werror -I. -Isrc` into `tests/bin/X_test`, run it, stop on
   the first failure. No `sdl2-config` in this target.
3. `.PHONY: test`.

## Acceptance
- [ ] `make -j8` builds with no warnings (`-Werror` is on).
- [ ] `make test` prints `ok` for `smoke_test` and exits 0.
- [ ] Change the smoke check to fail: `make test` exits non-zero and prints the file:line. Revert.
- [ ] `git status` shows no files under `tests/bin/`.

## Out of scope
Game-level tests, CI, any `src/` change.

## Review (Claude, 2026-12-18)
Verdict: **accept** (branch `ow/001-make-test`, commits 6fdb790, 21b08f2). Owner merges into `feat/open-world`.
- Re-ran: `make test` → `ok`, exit 0; `git status` clean; `tests/bin/` ignored.
- `make -j8` failure confirmed pre-existing and unrelated: Apple clang 21 rejects `smb1/smb1_00.c:963`
  (`bool < 7`, `-Wtautological-constant-out-of-range-compare` under `-Werror`). Tracked as ticket 001a.
- Nits, not blocking: files lack a final newline; `TEST_MAIN(body)` breaks on top-level commas in the body
  (e.g. `int a = 1, b = 2;`) — write one declaration per statement in tests.
