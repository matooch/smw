# 205 — Ground that can kill you

Phase: world · Depends on: 200, 202 · Agent: Codex · Status: queued 2026-12-24 · Read first: [NIGHT.md](../NIGHT.md), then tickets 164 and 192

**Owner:** "Overworld and pockets of underworld need more platforming that has stakes, where you die or get hurt. Areas you need to jump and platform
where if you fall, you die. Fall damage should be considered, or at the bottoms of some pits are spikes or lava. Deep pits that reach some
areas in the overworld, and you must jump through the trees to avoid them. This is Mario after all."

## Do
In worlds with the new rules number only (NIGHT.md, hard rule 3); add it if ticket 203 is not in your tree.
1. **Chasms on the surface**, 14-40 columns wide and 20 or more rows deep, about one per 350 columns, never within 120 columns of the first
   spawn or within 24 of a village, stronghold, ghost house or well. Bottoms: spikes, lava, or (one in four) a way into a cavern with water to
   land in. Each has a route over it made of things from src/ow_scene.c: treetops, giant mushrooms, hills, blocks, vines, moving platforms if
   cheap. By style: forest treetops, desert pillars over spikes, snow ice ledges, night mushrooms, sky clouds.
2. **Chambers underground**: in some caverns, a lava or spike floor with ledges, ropes and blocks across, and a coin block or ore vein at the far
   side as the reason to cross.
3. **Every crossing can be done** by small Mario without a power-up, with a run: gaps at most 5 tiles, steps up at most 4. Prove it with a
   test that searches the reachable places over many seeds. Two difficulties: near spawn wide platforms, farther out narrow ones.
4. **Spikes**, a new tile: 2 hearts on touch from any side they point to, with the usual moment of safety; breakable with a pick. They kill
   nobody at once. Original pixel art, clear at 50% zoom.
5. **Fall damage**: from 12 tiles up one heart, and one more for each 4 tiles. None into water, onto a bounce cap, a cloud or an enemy, with the cape
   spread, on a rope or vine, or riding Yoshi. Easy difficulty: none. A small dust puff and sound on a hard landing.
6. A way out of every pit that doesn't kill: a vine, steps or a passage.
7. Players can still build across or dig down. Enemies don't walk into the pits in a stream.

## Accept
- The reachability test over 50 seeds, distances to spawn and villages, and the count per 6,000 columns.
- Old worlds: the same ground as before for a world without the number (compare tile hashes over 10,000 columns).
- Pictures of one chasm per style and two chambers. A scripted crossing, a fall onto spikes, a fall into lava, a fall of 12 and 20 tiles.
- Self-check and online pair.
