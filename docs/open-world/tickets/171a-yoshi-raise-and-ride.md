# 171a — Raise a Yoshi and ride it

Phase: 6 · Depends on: 160, 162, 163 · Branch: ow/171a-yoshi (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [FARMING.md](../FARMING.md) section 4, [F7](../spikes/F7-yoshi.md) (approach B and its five steps; the code there wasn't merged),
[BALANCE.md](../BALANCE.md) 3.1 (nest, trough, fence).

## Steps
1. One record per Yoshi in the shared world state, with an ID that never changes: owner, home, name, color, a trait from the seed,
   age, food, HP, place, alive. Saved, hashed, in the snapshot. Death is final, also after a reload.
2. The nest and trough become blocks. An egg put in a nest at a home (a claimed house or within reach of a bed) hatches after 2 days. A
   baby is fed three times, once a day at most, and is grown then. Up to 6 per home: 2, plus 2 per trough.
3. At home they are drawn from the records and stay near the nest, inside fences. Feeding by hand: berries and food.
4. Riding: the stock Yoshi exists only while someone rides. One outing per player. Hungry ones refuse. Getting off anywhere leaves it
   standing there until its owner takes it or whistles for it at home. Lava, enemies and hits cost it HP; it can't be lost otherwise.
5. A rider who splits off into another zone takes the Yoshi along, exactly once; a merge brings it back. If there is no free place, it
   returns to the record. Never two of one, never none.
6. A way to get the first egg: a rare chest item below ground, and each world has one within 600 columns of the start that the
   innkeeper mentions.
7. For testing: a debug switch that gives a grown Yoshi and an egg.

Left for 171b: what traits do, fleeing and rescue, raids on pens, selling eggs, names given by players.

## Acceptance
- [ ] Egg to ride in one script with the clock moved on. Ride, tongue, jump, swim, dismount, mount again, die: alone and with two online
      players who each ride and split up and meet again, with delay: 0 mismatches, 0 diverged; each ID exists exactly once in every frame.
- [ ] Save and reload: at home, while riding, standing outside, after a death. Older worlds load.
- [ ] Six at home drawn without slowdown. Frames viewed: egg, baby, grown in each color, riding for Mario, Luigi and both Toads.
- [ ] Strongholds, arenas, star wells and pipes with a Yoshi: he waits outside or comes along, never gets lost. The stock campaign is
      unchanged.
