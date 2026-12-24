# 200 — Death costs your things

Phase: balance · Depends on: 199 · Agent: Codex · Status: queued 2026-12-24 · Read first: [NIGHT.md](../NIGHT.md)

**Owner:** "Death should be more punishing. When you die, your inventory gets left behind where you died, you respawn back at your base (if you
have established a home at a village), otherwise at the original spawn point. Lesser difficulty can disable loose inventory, but baseline you
should."

## Do
| Difficulty | Left behind | Coins lost | Bag stays |
|---|---|---|---|
| Easy | Nothing | A tenth | - |
| Normal (default) | Pack, belt and what is in hand; worn things stay on | A quarter | 2 days |
| Hard | Worn things too | Half | 1 day |

Keys and key items always stay. This replaces the steps by number of keys in `OwDeathLoss` (src/ow_satchel.c).

- **Where you wake:** your claimed house in a village or your bed in a town of your own, else a bed you slept in, else the world's first
  spawn. In a stronghold or a boss room a lit lantern still brings you back there. Everything else as in OwRespawn (src/ow_mode.c).
- **Getting it back:** the bag lies where the player died, or at the nearest safe place to stand: never in lava, in a pit without a floor,
  or inside a wall; in strongholds at the entrance of the room (as now). It is marked on the map with an arrow at the screen's edge
  when near. Others in the party can pick it up. A second death never deletes the newest bag of any player.
- **Difficulty** can be changed for an existing world from its row on the start screen and in the pause menu (offline and by the host). Each
  choice shows one line of what it does. The host's choice holds for everyone.
- A short message after waking: what was left and where ("YOUR BAG IS 120 WEST").

## Accept
- Unit tests for the table, for bags that expire and for 32 full bags.
- Runs on each difficulty: die on the surface, in lava, in a deep pit, in a stronghold; with a home, a bed and neither. Collect the bag.
- Old worlds load with the difficulty they had. Self-check and online pair.
