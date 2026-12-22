# 122 — Thrown tools: hammer and boomerang

Phase: 5b · Depends on: 120, 121 · Branch: ow/122-thrown-tools (from ow/121-sword) · Status: done · Owner: Codex

Read `docs/open-world/TOOLS.md` and the default T2: a cooldown, not ammo.

## Spec
1. **Hammer.**
   - Y throws a hammer in an arc, like a Hammer Bro's. Reuse SMW's hammer projectile if a player-owned version can
     be made (an extended sprite slot, the way the fireball works). Otherwise write a small integer projectile in
     the open-world code, drawn with the game's own hammer graphics at runtime. Nothing ROM-derived is committed.
   - It damages the first enemy it touches (121's damage path, damage 2) and breaks weak blocks: glass, dirt,
     grass and plants. Never protected, village or bedrock blocks.
   - Cooldown: 2 s per player.
2. **Boomerang.**
   - Y throws it forward. It flies out for about 6 tiles, then returns to the thrower, and is caught on touch.
   - It damages enemies on both legs (damage 1, once per enemy per leg).
   - Dropped items it touches ride back with it, if item drops exist as entities. If not, skip this and say so.
   - One boomerang per player in flight at a time.
3. Both are simulation state (saved, hashed). Add recipes and an icon for each.
4. **Script.** An `SMW_OW_SCRIPT` value: throw a hammer at an enemy and at a dirt block, then throw a boomerang.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. A unit test covers the projectile paths (deterministic arcs and
      the boomerang return).
- [ ] Frames viewed and listed (never committed): a hammer in flight, a broken block, a boomerang returning.
- [ ] Self-check during throws: 0 mismatches. Online 8/9: 0 "diverged" by frame 3,600.

## Done and review (Codex via the overnight queue, Claude review, 2026-12-22)
The queue committed 4b86553, marked UNREVIEWED, gate pass. **Accept.**
- **Script 20 log:** a hammer kills a Koopa ("hp 2 -> 0 killed") and breaks a dirt tile, and the boomerang is caught
  back.
- **Checks:** self-check: 0 mismatches. Online: 0 divergences.
- **My frame (440):** a hammer in flight in an arc above a Koopa.
