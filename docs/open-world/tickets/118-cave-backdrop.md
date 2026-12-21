# 118 — Caves show a dark rock backdrop, not the sky (render only)

Phase: 9 · Depends on: 070b, 104 · Branch: ow/118-cave-backdrop (from ow/int-1221) · Status: done · Owner: Qwen

## Problem
Air below the surface shows layer 2, the sky-and-hills backdrop, so caves look open to the sky (102 review).

## Fix
- **What becomes a cave pixel.** In the open-world picture, a layer-1 transparent pixel becomes a cave pixel when
  its world tile is air (`OwTileAt` / `OwWorldTile`) and its world row is more than 2 rows below the surface of that
  column (`OwSurface2(seed, x)`). Rows outside the window are included, as in 104.
- **What it shows.** A dark rock backdrop instead of layer 2: a flat dark colour with a simple 16×16 integer
  pattern, generated in code, never ROM-derived. For example, base RGB (28, 24, 36) with a subtle checker of
  ±4 per channel.
- **Where.** Do this in render code where 070b's path B writes direct colour (`src/ow_render.c` /
  `src/ow_terrain_render.c`), or where layer 2 is composed, whichever is simpler. Say which in the report.
- **Day/night.** The tint (108) still applies on top. Ticket 108 is not merged into `ow/int-1221` yet, so just keep
  the order compatible: backdrop first, tint later.
- **Render only:** nothing in `g_ram`, the snapshot or the hash changes. With `SMW_OW_TERRAIN=0`, keep today's
  behavior.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] Surface frame 200 (`rm -rf saves; SMW_OW_WALK=1 SMW_SHOT=200:...:quit ./smw --open-world 1`) is byte-identical
      to `ow/int-1221`, as long as no cave is visible there. If one is, explain the difference.
- [ ] A dig into a cave (`SMW_OW_GIVE=2 SMW_OW_SCRIPT=16 SMW_SHOT=4000:...`) and a 50% zoom frame
      (`SMW_OW_ZOOM=50 SMW_SHOT_FULL=1`) show the dark backdrop in caves and sky above ground. Frames are viewed
      and listed, never committed.
- [ ] Self-check during the dig: 0 mismatches.

## Done (Qwen via the runner, 2026-12-21, 36 min)
622b399: the dark rock backdrop for air more than 2 rows below the surface.

## Review (Claude, 2026-12-21)
**Accept.**
- The surface at frame 200 is byte-identical to `ow/int-1221`.
- I viewed a dig: the cave and the shaft show a dark purple backdrop, not the sky.
- Dig self-check: 0 mismatches.
- Note: a dug shaft also counts as cave (it's air below the surface). That's fine.
- Merged into `ow/int-1221b`.
