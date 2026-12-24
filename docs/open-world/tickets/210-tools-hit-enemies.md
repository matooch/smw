# 210 — Every tool hurts a little, and you can hit an enemy that is down

Phase: fixes · Depends on: 192 · Agent: Qwen · Branch: ow/210-tools-hit-enemies · Status: queued 2026-12-24

**Owner:** "Pickaxe tool should hurt enemies, even if a small amount. Many Goombas don't get crushed from being jumped on, so a hit with the axe or other
tool when they are 'down' would be nice."

## Files
- edit: src/ow_edit.c, src/ow_enemy.c, src/ow_items.h or src/ow_items.c, tests/ow_items_test.c, src/coop.c (only the protocol number)
- do not touch anything else. All of these have LF line endings.

## Facts
- Digging tools have `tool.kind == kToolDig` and `tool.damage == 0` (the DIG macro, used in src/ow_items.c rows 40-51, 73-75 and WOOD PICK).
- `OwPlayerEdit` in src/ow_edit.c starts a swing for a digging tool on a new break press (`*swing = (OwSwing){ .item = ..., .left = ..., .side = ...}`).
  Only `kToolMelee` swings call `OwToolAttack`, in the branch above it that returns early.
- `OwToolHitBox(player)` uses `tool.reach`, which is 0 for digging tools.
- `OwToolAttack` and `OwEnemyToolHit` in src/ow_enemy.c skip sprites whose `spr_current_status[k] != 8`. A stomped Goomba lies there with status 9
  (stunned). Status 9 clears `g_ow.spr_hp[k]`, and `OwEnemyToolHit` then uses `OwEnemyHpFor(id)`.
- `OwSwingDamage(tool, hits, k)` in src/ow_items.h makes one swing hit each enemy once, with the bits in `swing->hits`.

## Steps
1. Give digging tools damage 1 and reach 16 in their item data. Check that nothing else reads `damage` or `reach` of a digging tool in a way that
   changes (search `tool.damage` and `tool.reach`; the pack shows "DMG n RANGE n" when damage is not 0: that is wanted).
2. In `OwPlayerEdit`, while a digging tool's swing is active, call `OwToolAttack` with its hit box and `&swing->hits` every frame, without returning:
   digging goes on as before. It must not hurt villagers: do not call `OwFolkAttack` for digging tools.
3. In `OwToolAttack` and `OwEnemyToolHit`, accept status 8 or 9. Everything else that calls them keeps working. A villager's blow
   (`OwEnemyVillagerHit`) may keep to 8 only.
4. An enemy that is down (status 9) and hit by any tool or sword dies from one hit: the same knock-away and reward as a normal kill.
5. Raise the co-op protocol number by one, because old and new versions would play differently.

## Accept
- [ ] `make -j8` without warnings, `make test` passes, with a new check that every kToolDig item has damage 1 and reach 16.
- [ ] A headless run (see /Users/bigman/Github/smw-night/tools/debug-switches.md; SMW_OW_SPAWN, SMW_OW_PADPLAY, SMW_OW_LOG=1) in which a pick hits a Goomba:
      the log has an "ow tool ... hp" line. Paste it.
- [ ] A run with SMW_OW_SELFCHECK=1 with 0 mismatches.
