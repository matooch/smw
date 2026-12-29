# 02 — Headless runtime

Phase: 1 · Depends on: 01 · Status: todo

## Goal
Add a dedicated-server command-line mode that starts the existing game simulation without creating a visible window or opening audio. It may initially report that network server mode is not ready; it must not masquerade as an ordinary player host.

## Context
Startup is in `src/main.c`. SDL currently initializes video, audio, and game controllers, creates a window, initializes a renderer, and opens an audio device before the main loop. `CoopOpen` is called after renderer setup. Dedicated mode needs a clearly isolated headless branch while retaining the normal path unchanged.

## Files
- edit: `src/main.c`
- edit: `src/coop.h` only if the role API from brief 01 requires it
- do not alter game simulation or network protocol

## Steps
1. Define and parse a server CLI shape, for example `--coop-server PORT --open-world SEED [--players 1-8]`; reject invalid or conflicting arguments with usage text.
2. Initialize only SDL subsystems needed by the simulation, and skip window, renderer, controller, and audio-device setup for the server role.
3. Ensure the main loop can advance simulation and service networking without draw/present calls.
4. Make missing required assets and invalid startup settings fail with clear stderr messages.
5. Add a startup log that identifies server mode, port, seed, and player capacity without printing credentials.

## Acceptance
- `make -j8` succeeds.
- Invalid server arguments exit before SDL initialization and show usage.
- A valid server command reaches an explicit server startup state in a headless environment; it must not create a player window or request audio.
- Ordinary game startup and existing host/join command lines retain their existing initialization path.

## Out of scope
Accepting players, profile identity, saves, Docker, and replacing the game simulation with a separate relay.
