# Dedicated open-world server briefs

These briefs describe a staged implementation of an online dedicated server for the Biome open world. Give one brief at a time to the local Qwen model, in dependency order. Each brief should land as a small, reviewable change before starting the next one.

For unattended sequential implementation with the configured local llama.cpp model, see [OVERNIGHT.md](OVERNIGHT.md).

## Product contract

- The server owns the shared open world and its durable save data.
- The server is not a playable character and consumes no player seat.
- Up to `kOwPlayers` player profiles can be represented in the world. The server itself does not count toward that limit.
- A player reconnects using a persistent profile credential and sees a username in the game. A display name is not an identity credential: changing the name must not lose or transfer the profile.
- The server restores the joining player's last saved world position, inventory, health, and other existing per-player open-world data. Shared edits, chests, progression, and world time remain part of the shared world save.
- The server runs without a visible window, audio device, keyboard, or controller. The game simulation still runs; this is not a socket-only relay.
- The first supported mode is online simultaneous Biome open-world play. Existing local play and existing online co-op modes keep working.
- Docker must use operator-supplied game assets and persistent save storage. Do not copy ROMs or private assets into a published image.

## Existing implementation facts

- `src/coop.c` implements the network protocol. `CoopSession` currently treats the host as player 0; `AssignSeat` only allocates player seats 1 and above. `StartPlay` marks player 0 as local on the host.
- Open-world online mode is selected by `Open(s)`, currently `g_ow.active && s->simultaneous && !s->campaign`.
- Simultaneous clients each run the whole game and exchange input, rollback, and state-hash messages. The server needs to participate as session coordinator and world-save owner without submitting a player input.
- Open-world saves in `src/ow_saveio.c` already contain shared world data and per-player inventory, health, and `OwPlayerRecord` position data. Zone snapshots are exported by `OwZonesExport` in `src/ow_zones.c`.
- `saves/ow_<seed>/seats.dat` in `src/coop.c` maps existing generated peer IDs to seats. `OwnNumber()` stores the ID on the client machine; it is not a username or an authenticated account.
- Startup and SDL setup live in `src/main.c`. Current desktop startup initializes video and audio and creates a visible window, so a Docker server needs an explicit headless startup path.
- `README.md` documents `--coop-host` and `--coop-join`; update it only after the new behavior is implemented.

## Queue

| Brief | Work | Depends on |
|---|---|---|
| [01](01-server-role-contract.md) | Define server role and protocol invariants in code | — |
| [02](02-headless-runtime.md) | Add headless runtime and server command-line parsing | 01 |
| [03](03-server-session-no-seat.md) | Make the server coordinate sessions without a player seat | 01, 02 |
| [04](04-player-profile-identity.md) | Add persistent profile credentials and display names | 03 |
| [05](05-world-and-player-persistence.md) | Save shared world and restore per-player state | 03, 04 |
| [06](06-disconnect-and-shutdown.md) | Handle reconnects, full sessions, and graceful shutdown | 04, 05 |
| [07](07-docker-packaging.md) | Package and document the server container | 02, 06 |
| [08](08-end-to-end-acceptance.md) | Run the owner acceptance scenario and fix integration gaps | 01–07 |

## Rules for each queued brief

- Read this overview and the target brief before editing.
- Keep changes inside that brief's file list where practical. If implementation reveals a required adjacent change, explain it in the commit and keep the change narrowly scoped.
- Preserve existing co-op protocol behavior for non-server sessions. Bump protocol compatibility only when the wire format actually changes, and keep rejection messages actionable.
- Build the project after code changes. Do not claim a runtime behavior is verified unless it was exercised.
- Do not add credentials, ROMs, `smw_assets.dat`, local save data, or `coop_peers.txt` to commits or container layers.
- Do not silently use a display name as account authentication. Profile restoration must use the persistent credential described by brief 04.
- Finish each brief with changed files, behavior, build result, and remaining limitations. Do not start the next brief automatically.
