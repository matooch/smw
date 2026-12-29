# 04 — Persistent player profile identity

Phase: 2 · Depends on: 03 · Status: todo

## Goal
Give each player a persistent server-side profile identity and a display username. Rejoining with the profile credential restores the same identity even when the display name changes.

## Context
`OwnNumber()` in `src/coop.c` creates a random 64-bit machine-local ID in `saves/player-id`. It is not authentication and is not portable across machines. The dedicated server needs an identity that can safely select one saved player profile. Usernames are public display labels and may be changed; they must not be used as the sole credential.

## Files
- edit: `src/coop.c`, `src/coop.h`
- edit: `src/main.c` only for name/profile prompts or command options, if needed
- create a small profile storage module only if it keeps protocol/session code simpler
- do not change world save format in this brief

## Steps
1. Choose and document a minimal profile credential flow: generate a high-entropy secret on first use, persist it on the client, and send it over the existing connection; do not log it.
2. Add a bounded username field with validation and a clear fallback/prompt appropriate to the existing UI and CLI.
3. Store server-side mapping from credential to stable profile ID and display name using atomic file replacement; reject malformed records and duplicate active credentials safely.
4. Extend handshake messages with versioned profile data and update protocol compatibility/rejection text.
5. Ensure the server never trusts a claimed profile ID from the client; it resolves profile identity from its own credential store.

## Acceptance
- A first-time client obtains a profile credential and username.
- Reconnecting with the same credential resolves the same server profile after a process restart.
- Changing a username leaves the profile and its saved data associated with the same credential.
- Invalid usernames, malformed profile files, and incompatible protocol versions fail safely with useful messages.
- No credential appears in logs or source-controlled files.
- `make -j8` succeeds.

## Out of scope
Password reset, third-party account providers, encryption transport changes, and player-state persistence.
