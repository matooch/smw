# 03 — Dedicated session with no server seat

Phase: 2 · Depends on: 01, 02 · Status: todo

## Goal
Allow a dedicated server to coordinate simultaneous open-world sessions while all player seats belong to clients. A one-client session must have one player, not “server plus player.”

## Context
Read `docs/dedicated-server/ROLE.md`. In `src/coop.c`, `JoinedPlayers`, `AssignSeat`, `StartPlay`, `SimNextFrame`, `SimHold`, `SendLocalInput`, `SimCheckHashes`, and `ServeJoiners` assume the listening host is player 0 in several paths. `kOwPlayers` is the maximum seat count. Keep legacy `--coop-host` semantics intact.

## Files
- edit: `src/coop.c`, `src/coop.h`
- edit protocol constants and packet handlers only as needed
- do not edit save serialization in this brief

## Steps
1. Implement server seat allocation across player indices 0 through `players - 1`; the server itself is never included in `JoinedPlayers`.
2. Separate “server is coordinator” checks from “this process owns a local player input” checks. Never index per-player arrays with a server sentinel.
3. Have the server coordinate simultaneous input, rollback, and hash messages without generating an input for itself. Define who produces/validates hashes and how clients behave when the server is the coordinator.
4. Keep open-world seed/rules handoff working and reject incompatible legacy/session combinations clearly.
5. Preserve old host seat-zero behavior and protocol compatibility for existing sessions.

## Acceptance
- One connecting player receives seat 0; two receive seats 0 and 1; the server receives no seat.
- The configured capacity refers only to player profiles and never exceeds `kOwPlayers`.
- Existing `--coop-host` online open-world startup continues to assign its host to seat 0.
- `make -j8` succeeds.
- Logs and status distinguish server process from player numbers.

## Out of scope
Account authentication, profile save/restore, container packaging, alternating play, and non-open-world campaigns.
