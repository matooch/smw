# 213 — A long fall hurts

Part of: 205 · Agent: Sonnet · Branch: ow/213-fall-damage · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

**Owner:** "Fall damage should be considered."

## Files
src/ow_hp.h, src/ow_hp.c, tests/ow_hp_test.c, src/ow_mode.h, src/ow_mode.c

## Steps
1. Pure function in ow_hp.c: `int OwFallDamage(int pixels)`. Below 192 (12 tiles) 0; from 192 on 2, and 2 more for every further 64. Test 191, 192, 255, 256, 320.
2. Add `int32_t fall_from;` to `OwActs` (src/ow_mode.h; keep it next to the other int32 fields so there is no hole). It is the world pixel row plus 1 where the
   fast fall began, 0 when not falling. `acts` is already saved, hashed and moved with its slot, so nothing else is needed for the state.
3. In src/ow_mode.c write `static void OwFallStep(int p)` and call it from `OwInputDamage(p)`. World pixel row = `16 * g_ow.window_y0 + (int16)player_ypos`.
   - Reset to 0 and return without harm when: `player_current_state` is not 0, the player swims, climbs, rides a Yoshi, is in a boss room (`g_ow.arena`), or
     the tile at the feet is a liquid. Find the game's own flags in src/variables.h (names with `swimming`, `climbing`, `riding_yoshi`).
   - In the air (`player_in_air_flag`): speed `(int8)player_yspeed`. If it is 0x28 or more and fall_from is 0, note the row. If it is below 0x28, set
     fall_from to 0: a cape glide, a stomp or a bounce ends the fall.
   - On the ground with fall_from set: pixels = row - (fall_from - 1); fall_from = 0; damage = OwFallDamage(pixels), and 0 when
     `g_ow.satchels.difficulty == kDeathEasy`, when the tile under the feet is `kOwCap`, or the player stands on a bounce cap. If damage: call
     `OwPlayerHurt(damage)` and, with `OwHurtLog()`, print "ow fall p%d %d px damage %d".
4. Armor may not remove it below 1; `OwHpDamage` already sees to that.

## Accept
- [ ] Unit test of the table.
- [ ] A headless run that puts the player high in the air (SMW_OW_CONSOLE, `tp X Y`; look at `tp` in src/ow_console.c) so that they fall about 14 tiles onto ground: the log
      line, with damage 2. One of about 8 tiles: no line. One with `SMW_OW_DIFFICULTY=easy`: no harm.
- [ ] Self-check runs, solo and two players.
