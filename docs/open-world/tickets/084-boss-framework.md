# 084 — Boss framework and Bramblebrow (084a and the fight from 085)

Phase: 7 · Depends on: 080, 083, 079 · Branch: ow/084-boss-framework (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [BOSSES.md](../BOSSES.md) sections 1 and 2; numbers in [BALANCE.md](../BALANCE.md) section 4.4. Arena zones for stock
bosses (section 1.9) are ticket 084b, not this one.

## Steps
1. **`OwBoss`** as in section 1.8, in `g_ow`, snapshotted and hashed, never saved to disk. State tables drive every boss.
2. **Hits:** one `OwBossHit` for stomps, tools, bombs, fireballs and the cape spin, with openings, half damage outside them,
   and the wait times. Player damage through `OwPlayerHurt`.
3. **Fight flow:** entering, wipe, leaving, win, key award (sections 1.2 and 1.3). HP bar with name.
4. **Story save bits** (section 1.8, last item), save version raised, old saves load.
5. **Bramblebrow** complete, section 2, drawn at run time from the player's ROM. Commit nothing ROM-derived. The bramble
   crown can be simple original art for now.
6. **Test arena:** `SMW_OW_BOSS=1` builds the 28 x 8 room near the start, so this doesn't wait for ticket 082. Provide one
   function that starts a fight in a given rectangle for 082 to call.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with the unit tests in section 2.8.
- [ ] A scripted player with no gear wins with stomps only; every state is logged. A second script wipes and retries.
- [ ] Frames of every state viewed.
- [ ] Self-check 0 mismatches; online with two players through a win and a wipe: 0 diverged.
