# 026 — Hits take HP, not the power-up

Phase: 3 · Depends on: 025 · Branch: ow/026-damage-intercept · Status: todo

## Goal
In open-world mode an enemy hit removes `kOwHitDamage` HP from the hit player, flashes them as invulnerable, and keeps
their power-up. Only a hit that takes HP to 0 calls the original kill.

## Context
- `DamagePlayer_Hurt()` is in `src/smw_00.c` (search `void DamagePlayer_Hurt`). Every enemy, spike and contact hit goes
  through it. Its first `if` already skips hits while `timer_player_hurt` (invulnerability) or the star timer runs.
- The player being hit is the loaded player context: `SmwPlayerCtxLoaded()` (`src/smw_rtl.h`) returns its index 0-3.
- `timer_player_hurt` is SMW's after-hit invulnerability/flash timer. `io_sound_ch1 = 4` is the hurt sound.
- Do **not** call `DamagePlayer_SetHurtAnimationTimer` in open-world mode: it sets `flag_sprites_locked`, which freezes
  the whole world for every player.
- `g_ow.hp[p]` and `OwHpDamage` come from ticket 025 (`src/ow_hp.h`).

## Files
- edit: `src/smw_00.c` (`DamagePlayer_Hurt` only, a few lines; the file is CRLF — keep it CRLF), `src/ow_mode.c/.h`
  (a function `bool OwPlayerHurt(void)` the hook calls, and the debug env below)
- do not touch: everything else

## Steps
1. Add at the top of the inner block of `DamagePlayer_Hurt` (after the existing guard `if`):
   `if (g_ow.active) { OwPlayerHurt(); return; }` — or the equivalent, keeping SMW's code unchanged for normal levels.
2. `OwPlayerHurt` (ow_mode.c): `p = SmwPlayerCtxLoaded()`; `OwHpDamage(&g_ow.hp[p], kOwHitDamage)`; if that returns
   true call `DamagePlayer_Kill()` (027 replaces death with a respawn); otherwise `io_sound_ch1 = 4`,
   `timer_player_hurt = 127`. Leave `player_current_power_up` alone.
3. Debug env `SMW_OW_HURT_EVERY=N`: inside the simulation (where other per-frame OW hooks run, e.g. `OwPlayerInput`
   for player 0), every N frames of the frame counter call the same path for player 0 as a hit would. With
   `SMW_OW_LOG` set, print `ow hurt p0 hp=H` after each hit.

## Acceptance
- [ ] No warnings, `make test` passes.
- [ ] `SMW_OW_HURT_EVERY=200 SMW_OW_LOG=1 ./smw --open-world 1234` (background, ~20 s, then kill the PID): the log shows
      hp 16, 12, 8, 4 roughly every 200 frames (hits during the flash are skipped, so some may be later), then a kill.
- [ ] `SMW_OW_SELFCHECK=1` with `SMW_OW_HURT_EVERY=200`: only "ok" lines.
- [ ] Normal levels (`./smw` without `--open-world`) are unchanged: the diff touches only the `g_ow.active` branch.

## Out of scope
Respawn (027), HUD (028), per-enemy damage values (Phase 4), pits (027).

## Review (Claude, 2026-12-19)
Qwen (953e48f). Verdict: **accept.** The `g_ow.active` branch sits inside SMW's own guard, so hits during the flash or star are skipped; the power-up is untouched and `flag_sprites_locked` is not set. The `SMW_OW_HURT_EVERY` debug hit runs off `snes_frame_counter` (in the snapshot), so replays agree.
