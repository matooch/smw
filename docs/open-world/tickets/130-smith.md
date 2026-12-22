# 130 — The smith: upgrade tools with ore

Phase: villages · Depends on: 112, 113, 120 · Branch: ow/130-smith · Status: todo · Owner: Codex

`VILLAGES.md` §2: the smith upgrades picks and armor with ores. Armor doesn't exist yet, so this ticket covers tools
only.

## Spec
1. **Talking.** The smith role (111/112) gets an "Upgrade?" line. Confirming opens an upgrade screen like 113's trade
   screen, reusing its drawing and input.
2. **Upgrades.** The screen lists the player's tools (picks, shovels, axes, swords, hammers) that have a next tier.
   - Cost: 3 bars of the next tier's metal plus coins (e.g. 20 × the tier). A copper pick, 3 iron bars and 40 coins
     make an iron pick.
   - The upgraded tool replaces the old one in the same inventory slot.
   - Refuse when bars or coins are missing, with a line.
3. **State.** Saved, hashed, per player, deterministic online, like trading. The player is frozen while the screen is
   open.
4. **Script.** Add an `SMW_OW_SCRIPT` value: find a smith, open the screen, upgrade a copper pick (give the bars and
   coins with a debug env).

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. Unit-test the upgrade rules (cost, refusal, slot replacement).
- [ ] Frames viewed and listed (never committed): the upgrade screen, before and after.
- [ ] Self-check: 0 mismatches. Online 8/9 at a village with the same env on both machines: 0 "diverged".
