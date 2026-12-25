# 226 — Water that flows: the rules

Part of: 202 · Agent: Sonnet · Branch: ow/226-flow-rules · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

**Owner:** "When a block is broken next to water it should flow and occupy any void."

## Files
new: src/ow_flow.h, src/ow_flow.c, tests/ow_flow_test.c. Pure: no game headers. Nothing in the game calls it yet.

## The rules
- Water isn't used up: the pool it comes from keeps its level.
- An opening next to water starts a flow. Its *level* is the top row of the water it came from: from the touching water cell go up while there is water. Water never gets above that row.
- Only empty cells fill. One opening fills at most 1,500 cells.

## Steps
1. State, without padding holes, all fixed size:
   `enum { kFlowQueue = 2048, kFlowOpenings = 8, kFlowMost = 1500 };`
   a cell {int32 x; int16 y; uint8 opening; uint8 pad}, an opening {int16 level; uint16 left; uint16 queued; uint8 used, pad}, and the queue as a ring {cell[], head, count}.
2. `typedef struct OwFlowWorld { int (*tile)(int x, int y); bool (*fill)(int x, int y); } OwFlowWorld;` tile gives a material id (src/ow_gen2.h), fill sets water and says whether it worked.
3. `void OwFlowOpen(OwFlow *f, const OwFlowWorld *w, int x, int y)`: called after the block at (x, y) has gone. Looks above, left and right for kMatWater. None: nothing. Otherwise the level is the highest
   row among them (each followed upwards, at most 64 rows). For water to the left or right the cell itself is at that height or lower, so it fills. Take a free opening; none free, or the queue has no
   room for `kFlowMost` more cells: nothing happens. Fill (x, y), push it.
4. A cell is filled when it is PUSHED, so it is never pushed twice, and `left` goes down by one with each. That is why the queue can't overflow.
5. `void OwFlowStep(OwFlow *f, const OwFlowWorld *w)`: takes one cell from the head and tries its neighbours in this order: below, left, right, above. A neighbour is filled and pushed when its tile is
   kMatAir, its row is at or below the level (row >= level) and the opening has some left. An opening without queued cells is free again.
6. Order must not depend on anything but the state: no pointers compared, no static data.

## Accept
- [ ] Unit tests on small maps written as strings: a hole below a pool; a side tunnel; a U-bend that rises to the level and not above; a closed room fills completely; the 1,500 limit in a huge room; 9 openings at
      once; an opening without water does nothing; the same state gives the same result twice.
