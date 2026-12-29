# 06 — Disconnects and graceful shutdown

Phase: 3 · Depends on: 04, 05 · Status: todo

## Goal
Keep player profiles and the shared world consistent across disconnects, reconnects, and normal server shutdown.

## Context
The current co-op implementation has reconnect handling and open-world arrival/leave messages in `src/coop.c`. A dedicated server has no local human to click through a lobby or resolve an occupied profile. Server profile credentials must not be printed. Shutdown must flush the current authoritative save without corrupting it.

## Files
- edit: `src/coop.c`, `src/main.c`, and save code only where necessary
- add a service signal handler only if it is safe with the existing main-loop architecture

## Steps
1. Release active network connections and mark profiles disconnected without deleting their saved records.
2. Support reconnecting the same profile after a brief disconnect without assigning a second seat or duplicating player state.
3. Reject concurrent use of the same profile credential with an actionable message.
4. Handle server full state without changing saved profiles.
5. On normal termination, stop accepting connections, flush authoritative saves, close files/sockets, and exit cleanly. Avoid doing complex save work inside an async signal handler.

## Acceptance
- A disconnected profile can rejoin and recover its existing saved state.
- A duplicate active login cannot control the same player record twice.
- Full capacity does not overwrite or evict saved profiles.
- SIGTERM or normal shutdown produces a usable save and exits without hanging.
- `make -j8` succeeds.

## Out of scope
Crash-proof transactional databases, automatic backups, and hosting-provider orchestration.
