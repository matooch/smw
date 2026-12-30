# 08 — End-to-end acceptance

Phase: 5 · Depends on: 01–07 · Status: review

## Goal
Verify the dedicated open-world server from a clean data directory through player reconnect and server restart, then close any integration gaps found.

## Context
Follow `docs/dedicated-server/README.md` and `DOCKER.md`. This is an owner-run acceptance brief because it requires the original game data/assets and at least two runnable clients. Do not fabricate results when those inputs are unavailable.

## Files
- edit only files needed to fix demonstrated integration issues
- update `docs/dedicated-server/README.md` and `DOCKER.md` with actual supported commands/results

## Steps
1. Start a fresh server with capacity for at least two players.
2. Join with two distinct profiles. Confirm both get player seats and the server gets none.
3. Move players to different positions, collect different items, and make a shared world edit.
4. Stop and restart the server; reconnect both profiles and confirm their own positions/items and the shared edit return.
5. Change one display username and confirm the same profile returns.
6. Fill the configured capacity, confirm the next profile receives a full response, and confirm no saved profile is overwritten.
7. Repeat the run using the Docker instructions if Docker packaging is available.

## Acceptance
- Each check above has a recorded pass/fail result and environment details.
- Any failed check is fixed or listed as a concrete blocker; documentation does not claim unsupported behavior.
- Existing local play and legacy online co-op remain available.

## Out of scope
Performance benchmarking, public internet security audit, and load testing beyond the configured player limit.
