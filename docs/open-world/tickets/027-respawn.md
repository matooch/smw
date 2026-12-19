# 027 — Death respawns at the spawn point

Phase: 3 · Depends on: 026 · Branch: ow/027-respawn · Status: todo

## Goal
In open-world mode, a player whose HP reaches 0, or who falls into a pit, or is crushed, does not die or end the level:
they reappear standing at the spawn point with full HP and a few seconds of invulnerability. Works for any player in
local and online co-op.

## Context
- Every death goes through `DamagePlayer_PitFall()` in `src/smw_00.c` (`DamagePlayer_Kill` calls it; the pit check
  `PlayerState00_CheckPlayerPitFall` calls it directly). In co-op it then tries `SmwTryBubbleCurrentPlayer()`; in
  single player it sets `player_current_state = 9` (death). Both must be skipped in open-world mode.
- The loaded player is `SmwPlayerCtxLoaded()`. Player variables (`player_xpos`, `player_ypos`, `player_xspeed`,
  `player_yspeed`, `player_current_state`, `timer_player_hurt`) are the loaded player's.
- World columns vs window: the level table holds the window starting at world column `g_ow.window_x0`
  (`src/ow_mode.h`, ticket 020/021). Window column = world column - window_x0, and `player_xpos = column * 16`.
- Tiles in the window: see how `src/ow_edit.c` reads a tile at (column, row) and tells solid from air; reuse that.
- 18 rows of 16 px are the playable height; check how 005/020 place Mario at the start (`OwBoot`, the save's xpos/ypos)
  for the right y of "standing on a tile".

## Files
- edit: `src/smw_00.c` (`DamagePlayer_PitFall` only, one guarded call at its top; CRLF), `src/ow_mode.c/.h`
- do not touch: everything else

## Spec
- `g_ow.spawn_x` (uint16, world column), set in `OwBoot` from the start position, and in OwSaveLoad + OwHash.
- `void OwRespawn(void)` for the loaded player:
  1. Target column: `spawn_x` if it is inside the current window, else the window column nearest to it.
  2. Search outward from the target (t, t+1, t-1, t+2, …) for the first column with at least one solid tile; stand the
     player on top of the topmost solid tile of that column.
  3. `OwHpFill`, `player_xspeed = player_yspeed = 0`, `player_current_state = 0`, `timer_player_hurt = 127`.
- `DamagePlayer_PitFall`: `if (g_ow.active) { OwRespawn(); return; }` first.
- `OwPlayerHurt` (026) at 0 HP now ends in the same respawn (it calls Kill → PitFall → OwRespawn, or OwRespawn directly).
- With `SMW_OW_LOG` set print `ow respawn pP x=X y=Y`.

## Acceptance
- [ ] No warnings, `make test` passes.
- [ ] `SMW_OW_HURT_EVERY=200 SMW_OW_LOG=1 ./smw --open-world 1234` for ~40 s: hits go 16…4, then a respawn line, then hits
      start again from 16. The game never goes to the death screen or the map (`SMW_SHOT=2400:/private/tmp/ow027.bmp`
      shows the level, Mario standing).
- [ ] `SMW_OW_WALK=1 SMW_OW_SELFCHECK=1` plus `SMW_OW_HURT_EVERY=150`: only "ok" lines.
- [ ] Two-instance online run (host `--coop-host 127.0.0.1 PORT --simultaneous --open-world 1234`, joiner
      `--coop-join 127.0.0.1 PORT`, both with `SMW_OW_HURT_EVERY=150`, ~60 s): no "diverged" in either log.

## Out of scope
Pit damage instead of a full death, a spawn-point block, lives, drop-on-death.

## Review (Claude, 2026-12-19)
Qwen (878ad99). Verdict: **accept.** Every death goes through `DamagePlayer_PitFall` → `OwRespawn`: the spawn column (or the nearest window column), then the first column with a solid tile, standing on its topmost solid tile, full HP, invulnerable. My checks: self-check with walk + hurts every 150 frames + cape equipped, 0 mismatches; online two-instance run (scripts 8/9, hurts, fire equipped) to frame 3,000, 0 divergence. Note: the spawn is the boot position, so after loading a save it is where the save was made; a real spawn point (bed/flag block) is a later ticket.
