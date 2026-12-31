# 01 — Server role contract

Phase: 1 · Depends on: — · Status: done

## Goal
Make the network/session model able to distinguish a dedicated server from a playable host, without changing behavior yet. Document invariants in code comments and a short design note so later briefs do not accidentally assign the server a player seat.

## Context
Read `docs/dedicated-server/README.md`, `src/coop.c`, and `src/coop.h`. Today `s->host` means both “listens for peers” and “owns player 0.” Those responsibilities must be separated. `Open(s)` selects online simultaneous open-world sessions. In that mode every active player supplies input and the host coordinates rollback/hash traffic.

## Files
- edit: `src/coop.c`, `src/coop.h`
- create: `docs/dedicated-server/ROLE.md`
- do not change the wire format or player assignment behavior in this brief

## Steps
1. Trace host-only paths in `src/coop.c` and classify each as listener/session coordinator, player-input owner, hash/checkpoint authority, or save owner.
2. Write a short role table for legacy host, joining client, and dedicated server, including which role owns each action.
3. Add the smallest explicit role representation/API needed for subsequent briefs. Preserve the current meaning of existing host calls and existing startup.
4. Add comments near `CoopSession` documenting that server role must not imply a player seat or local input.

## Acceptance
- Existing call sites continue to compile without changing runtime behavior.
- `ROLE.md` lists all host-only behavior relevant to simultaneous open-world sessions and assigns it to a role.
- No protocol bytes, save layouts, or seat rules change.
- `make -j8` succeeds.

## Out of scope
Headless SDL, CLI flags, usernames, profile persistence, Docker, and wire-protocol changes.
