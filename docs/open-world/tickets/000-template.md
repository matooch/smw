# NNN — Title

Phase: N · Depends on: NNN, NNN · Branch: ow/NNN-short-name · Status: todo | in progress | review | done

## Goal
One or two sentences: what is true when this is done.

## Context
Facts the implementer needs: functions, RAM variables, file:line pointers, earlier tickets.

## Files
- create: src/ow_xxx.c, src/ow_xxx.h
- edit:   src/main.c (only the `--open-world` argument parse)
- do not touch: everything else

## Steps
1. …
2. …

## Acceptance
- [ ] `make -j8` builds with no warnings (`-Werror` is on).
- [ ] `make test` passes (once it exists — QUESTIONS W3).
- [ ] <ticket-specific command and expected output>
- [ ] Determinism (simulation tickets only): §6 hash run passes.
- [ ] Manual (owner — the agents cannot take screenshots on this Mac): <one thing to look at, if any>

## Out of scope
Things the implementer must not do in this ticket.
