# 202 — Water flows into what you dig

Phase: world · Depends on: 196 · Agent: Codex · Status: queued 2026-12-24 · Read first: [NIGHT.md](../NIGHT.md)

**Owner:** "Water level, when a block is broken next to water it should flow and occupy any void."

## Context
Water is a generated tile (kMatWater, src/ow_gen2.h: "closed basins; they never flow"). Edits go through `OwSetTile` and the journal of the
edit store, one store for all zones.

## Do
- When a block next to water is removed (broken, bombed, a door opened), water moves into the opening: down first, then to the sides, one
  step every few frames so it can be seen running. It fills a void up to the level of the water it came from, never above it.
- Water is not used up: the pool keeps its level. That is simple and stays the same online. To bound it, one opening fills at most 1,500
  cells, stops at the border of generated strongholds, village houses and protected land, and at the edge of the loaded window goes on when
  that part is loaded again.
- The running front is a fixed-size queue in shared state, saved with the world, worked by one zone in a fixed order. A full queue stops
  new openings from flowing, never drops cells in the middle.
- Water that reaches lava turns that lava cell to stone. Torches, plants and coins in its way pop off as if broken. Doors, blocks and beds
  hold it. A block placed in water replaces it; removing that lets water back in.
- Swimming, fish and the look of the surface work in the new water. Lava does not flow (out of scope).

## Accept
- Unit tests on small maps: a hole below, a side tunnel, a U-bend up to the level, the cell limit, a full queue, lava, same result
  whatever order edits arrive in the same frame.
- Runs: dig a tunnel out of a flooded maze and beside a lake; pictures while it runs and after. Save and load in the middle of a flow.
- Self-check, and an online pair with 50-110 ms delay.
