# 165 — Small known faults

Phase: 7 · Depends on: 156, 162, 164 · Branch: ow/165-small-faults · Status: accepted, merged · Owner: Codex

## Steps
1. **Floating tree crowns.** When the last trunk tile that holds a crown is cut, the crown's leaf and cap tiles vanish too and
   give what they would give when broken by hand. Trees, giant mushrooms and platforms with a trunk. Bounded work per cut; edits go through the
   normal edit path, so saves, zones and online agree. Player-placed blocks are never removed.
2. **Prompts name the wrong buttons.** Dialogue, shop and chest prompts still say A and B. They must name the input that works now
   ([CONTROLS.md](../CONTROLS.md)), for keyboard and mouse or for the controller, whichever the player used last. Local display only.
3. **Coins from the same enemy twice.** An enemy that hides in its shell and comes back out pays its coins and drop again on every knock-out.
   It must pay once per spawn. Keep the state in the snapshot and hash.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests for 1 and 3.
- [ ] Frames: a tree before and after, a giant mushroom, the three prompts with keyboard and with controller.
- [ ] Self-check with scripts 50 and 54, online scripts 8/9 to frame 3600: 0 mismatches, 0 diverged.
