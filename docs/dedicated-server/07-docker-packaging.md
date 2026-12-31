# 07 — Docker packaging

Phase: 4 · Depends on: 02, 06 · Status: done

## Goal
Provide a reproducible Docker build and run path for the headless dedicated server, with operator-supplied assets and persistent save storage.

## Context
The project has no current Dockerfile. `BUILDING.md` describes native SDL builds. The server still needs the project's game assets and original game data at runtime, but ROMs and private assets must not be baked into a public image. The binary needs a mounted writable save directory.

## Files
- create: `Dockerfile.server`, `.dockerignore` updates if needed, and `docs/dedicated-server/DOCKER.md`
- edit: `README.md` with a link after the run path is real
- do not add ROMs, asset packs, save files, or credentials

## Steps
1. Build the server binary in a reproducible multi-stage image using project-supported build dependencies.
2. Define runtime mount points for operator-provided assets and persistent saves, with clear read/write permissions.
3. Expose the game's TCP port and document firewall/router requirements, the exact command, seed/capacity configuration, and restart behavior.
4. Add a container health check based on a real server-ready signal, not merely process existence.
5. Document which files users must supply and how to verify they are mounted without printing their contents.

## Acceptance
- The image builds from the repository without requiring private assets in the build context.
- The container starts headless with mounted assets and a writable persistent save volume.
- Restarting the container retains the world and player profiles.
- A client outside the container can connect through the documented port.
- No ROM, private asset pack, local save, profile token, or `coop_peers.txt` is in the image or commit.

## Out of scope
Kubernetes, hosted account services, automatic public matchmaking, and publishing an image to a registry.
