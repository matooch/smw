# 196 — Alone, the world waits while you read

Phase: feel · Depends on: 195 · Agent: Codex · Status: queued 2026-12-24 · Read first: [NIGHT.md](../NIGHT.md)

**Owner:** "When playing solo, if I am in a menu or talking to NPC, the enemies should not progress. They should almost freeze."

## Do
- With exactly one player in the session (offline, one local player), while a pack, crafting, map, chest, well, shop, job, blueprint, bed
  question or talk is open: enemies, their shots, raiders, bosses, thrown things, falling things, stronghold clocks, water, the day clock
  and hurt timers stand still. Drawing goes on: idle animation is fine, so it looks calm and not crashed. The villager being talked to
  may still animate.
- The player cannot be hurt meanwhile, and falls no further. When the screen closes everything goes on from where it was.
- With two or more players, local or online, nothing changes.
- It must follow from game state alone, so the self-check and saves stay exact. `flag_sprites_locked` is what the original uses to
  hold sprites; the open world avoids it for co-op, but solo it may be right. Music plays on.

## Accept
- A script with a Goomba walking at the player and a raid running: open the pack for 300 frames, and all enemy positions, HP and the clock
  are the same before and after. The same for a talk and a shop. With two local players they do move.
- Self-check with 0 mismatches.
