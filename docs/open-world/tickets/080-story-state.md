# 080 — Story state: keys, beaten bosses, castle open

Phase: 11 · Depends on: 036 · Branch: ow/080-story-state · Status: done · Owner: Codex

Read `docs/open-world/STORY.md` §1, §4 and §5.

## Spec
1. **Story state in `g_ow`**, saved in `world.dat` and hashed:
   - per world: each stronghold's state (unfound, found, beaten), the beaten bosses, and whether Bowser's castle is
     open;
   - per global player (117's records): keys held.
   Use a save version bump that keeps older saves loading.
2. **Key items.** Items 64-70 are keys 1-7 (STORY §4). They stack to 1, can't be dropped, crafted, sold, or put in
   chests. Give each an original icon.
3. **The castle.** It opens when **a** player holds all 7 keys. Check STORY §5 and QUESTIONS for multiplayer (shared
   or per player) and follow the default there.
4. **API.** `OwStoryGiveKey(player, n)`, `OwStoryHasKey`, `OwStoryCastleOpen`, `OwStoryBossBeaten(n)`. Debug:
   `SMW_OW_KEYS=mask` gives keys at start.
5. **HUD.** On the inventory screen, a row of 7 key slots, lit when held.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. A unit test covers the rules (the castle opens at 7, keys can't
      be dropped) and the save round trip with an older-version load.
- [ ] A frame of the inventory with `SMW_OW_KEYS=0x55` (4 keys lit), viewed, never committed.
- [ ] Self-check: 0 mismatches. Online 8/9: 0 "diverged".

## Done and review (Codex via the queue, Claude review, 2026-12-22)
The queue committed d15ff12: story state, keys 64-70 in their own slots, save v14. **Accept.**
- **Codex's checks:** 37 tests pass. The saved story bytes are checked. Self-check: 0 mismatches. Online, with and
  without keys: 0 divergences.
- **Keys:** per ST3, awarding a key updates every player's record.
- **My frame:** the inventory with `SMW_OW_KEYS=0x55`: keys 1, 3, 5 and 7 lit, as numbered colored badges (stand-in
  art; art request 090).
