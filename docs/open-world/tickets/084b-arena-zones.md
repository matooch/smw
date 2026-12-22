# 084b — Arena zones, proven with Lemmy's pipe room

Phase: 7 · Depends on: 085, 117 · Branch: ow/084b-arena-zones (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [BOSSES.md](../BOSSES.md) sections 1.2-1.9 and 5 (Lemmy), [spikes/S12-bosses.md](../spikes/S12-bosses.md).

## Steps
1. An arena is a zone whose level is a stock boss room (section 1.9): enter, leave, death, wipe, win. Every stock ending is caught.
2. Lemmy's pipe room (084c): boss bar over the stock hit counter, damage from tools and power-ups.
3. A debug switch, `SMW_OW_ARENA=lemmy`, starts beside a gate that leads in. No stronghold uses it yet.
4. Write down what Iggy (tilting platform, Mode 7) will need on top.

## Acceptance
- [ ] Win, lose and restart, by script, alone and with two players online: 0 diverged, self-check 0.
- [ ] One player in the arena while the other walks the world: both work, and both come back together after.
- [ ] Quitting inside the arena saves the player at the gate. The normal campaign's Lemmy is unchanged.
