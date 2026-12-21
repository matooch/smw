# 075 — Placed blocks drawn from their packs

Phase: 5/9 · Depends on: 070, the merged 036-042 chain · Branch: ow/075-placed-block-art · Status: todo · Owner: Qwen

## Goal
The bench, furnace, brick and glass (OwItem 24-27) draw from their packs when placed. Today they have Map16 0
(TILESET_PIPELINE §5, item 2).
- The bench and furnace keep one silhouette at every mask.
- Brick and glass autotile with 47 configurations and keep hard, constructed edges.
- Glass is see-through: its transparent pixels show layer 2.
- Collision is solid for all four, unless a later ticket makes the bench a platform.

## Acceptance
- [ ] Place each block in the open, against stone and in a row. Frames viewed against the explorer.
- [ ] Mining them returns the item. Self-check: 0 mismatches.
