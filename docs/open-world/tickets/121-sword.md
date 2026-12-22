# 121 — Sword: melee attack

Phase: 5b · Depends on: 120 · Branch: ow/121-sword (from ow/120-tool-framework) · Status: done · Owner: Codex

Read `docs/open-world/TOOLS.md` and the default T1: no PvP.

## Spec
1. **Items.** SWORD in 4 tiers (copper-gold), with damage 1/2/3/4 and an original icon. Add recipes: 2 bars at the
   bench. Add the copper sword to traders' stock (113).
2. **Attack.**
   - With a sword selected, a Y press swings it (120's swing timer). Y never mines with a sword.
   - Any enemy whose hit box overlaps `OwToolHitBox` during the active frames takes damage once per swing, through
     the HP path in `src/ow_enemy.c`. Add `OwEnemySwordHit(k, damage)` next to the stomp and fireball hooks.
   - Knockback pushes the enemy away from Mario. Use SMW's own knockback or speed fields; integers only.
   - Killed enemies die the usual SMW way (score, coin drop if any).
3. **Plants.** A swing cuts grass tufts, plants and vines in the hit box: the decor tiles (`OwDecorate`) become air,
   with no drops.
4. **Players.** Swords never hurt players (T1).
5. **Script.** An `SMW_OW_SCRIPT` value that equips a sword, walks to an enemy (spawn one with the existing debug
   spawn if there is one) and kills it with swings.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. A unit test covers damage per tier and once-per-swing.
- [ ] The log shows enemy HP dropping and a kill. Frames of the swing and the hit are viewed and listed (never
      committed).
- [ ] Self-check during the fight: 0 mismatches. Online 8/9: 0 "diverged" by frame 3,600.

## Done and review (Codex via the overnight queue, Claude review, 2026-12-22)
The queue committed 22aa4c1, marked UNREVIEWED, gate pass. **Accept.**
- **Fight:** in the scripted fight the log shows a spawn, then "sword ... hp 2 -> 1" and a kill.
- **My frame (324):** Mario swings a brown sword arc at a Koopa.
- **Merge clash:** this uses `SMW_OW_SCRIPT=19`, which 114 (settling) also uses. Renumber one of them when
  `ow/114-settling` and this branch are merged.
