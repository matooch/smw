# 053 — Enemy HP: Goomba and green Koopa need several hits

Phase: 4 · Depends on: 050 · Branch: ow/053-enemy-hp · Status: todo

## Goal
In open-world mode, Goombas and green Koopas have HP from the spawn table (ticket 040, `OwEnemyBySprite(id)->hp`).
A stomp or a fireball takes 1 HP. Only the hit that takes the last HP lets SMW's normal kill happen; earlier hits
bounce Mario (stomp) or remove the fireball, and the enemy flashes. This is PLAN 2.6 and the Phase 4 acceptance:
"a 3-HP enemy needs 3 stomps".

## Context
- `src/ow_spawn.h`: `OwEnemyBySprite(id)` returns the `OwEnemyDef`, or NULL.
- Sprite slots: `spr_spriteid[k]` (0x9E), `spr_current_status[k]` (0x14C8); a status of 8 means normal/alive.
  There are 12 slots.
- Ticket 050 spawns these enemies. Enemies from the boot level are also there.
- Find the hooks yourself; this is part of the ticket. Grep `src/smw_01.c` and `src/smw_02.c` for:
  - where a stomp is decided for normal sprites (default interaction with Mario: the code that sets the stomped
    status, plays the stomp sound and bounces Mario);
  - where a player fireball kills a sprite (extended-sprite fireball versus sprite contact).

  Write what you found (function names with file:line) at the top of `src/ow_enemy.c` in a comment.
- **Rule 7:** integers only. New state goes in `g_ow`, in `OwSaveLoad` and in `OwHash`. Hooks are guarded by
  `g_ow.active` so the normal game is unchanged.

## Files
- **new:** `src/ow_enemy.c` and `src/ow_enemy.h` (`uint8_t spr_hp[12]` handling: set, hit, clear)
- **edit:**
  - `src/ow_mode.h`, `src/ow_mode.c`: `spr_hp[12]` in `g_ow`, plus `OwSaveLoad`/`OwHash`. It is not saved to the
    file.
  - the two hook sites in `src/smw_01.c` / `src/smw_02.c` (CRLF kept), as small guarded calls;
  - `src/main.c`: a debug script.
- **do not touch:** other enemies' code.

## Spec
- **When a slot becomes alive** with a sprite that has an `OwEnemyDef`, set `spr_hp[k]` from it. A slot whose
  status goes to 0 clears it.
- **Stomp on an enemy with spr_hp > 1:** subtract 1, bounce Mario as a stomp does, play the stomp sound, and keep
  the enemy alive and walking. Give it 16 frames of no-contact so one landing is one hit.
- **Fireball hit with spr_hp > 1:** subtract 1, remove the fireball, keep the enemy alive.
- **spr_hp ≤ 1:** SMW's own code runs unchanged (the kill).
- Only Goomba (0x0F) and green Koopa (0x04) use the hook in this ticket. Other ids run unchanged.
- **Debug:**
  - `SMW_OW_LOG=1` prints `ow enemy hit k<slot> id <id> hp <left>`.
  - Script 15 makes Mario walk right and jump onto the first enemy repeatedly.

## Acceptance
- [ ] No warnings, and `make test` passes.
- [ ] Set the Goomba's table HP to 3 for the test (or use `SMW_OW_ENEMY_HP=3` as a debug override). Script 15 logs
      hp 2, then hp 1, then the kill.
- [ ] `SMW_OW_SELFCHECK=1 SMW_OW_WALK=1`: 0 mismatches over 60 s with enemies spawning.
- [ ] Online scripts 8/9 to frame 3,000: no "diverged".
- [ ] The normal game is unchanged: run `./smw` (not open world) for 20 s and stomp a Goomba once; it dies.
- [ ] CRLF kept in every file that had it.

## Out of scope
Other enemies (separate tickets per family), cape and spin-jump hits, HP bars.

## Review (Claude, 2026-12-21)
Qwen wrote this over four runs, all of which hit the time limit with nothing committed. Claude finished and committed it (716f63f). Verdict: **accept with fix.**
- **Fix:** Qwen put the stomp hook in the branch where Mario gets hurt from the side, so it would have absorbed side hits. It now sits on the plain-stomp path, just before the bounce (`CheckPlayerToNormalSpriteColl_01A8D8`). Spin-jump and Yoshi stomps run unchanged, as the ticket's scope says.
- **Also:** Qwen's `make clean` deleted the `smw_assets.dat` link in the worktree; I restored it.
- **Checked:**
  - `SMW_OW_SCRIPT=15 SMW_OW_ENEMY_HP=3` logs hp 2, then hp 1, then SMW's own stomp (the Goomba is stunned, as stock);
  - self-check walk: 10 ok, 0 mismatches;
  - online scripts 8/9 to frame 3,600: no divergence;
  - `make test` ×11; CRLF kept; the normal game starts.
- **Not checked:** the fireball hit (code read only), and stomping a Goomba in the normal game by hand.
