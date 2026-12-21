# 091 — Spike: in-game zoom out for the open world

Phase: camera · Depends on: — (best after the vertical re-base) · Branch: ow/091-spike-zoom · Status: todo · Owner: Claude/Sonnet

## Question
The owner wants an in-game zoom, so that Mario and the world tiles draw smaller (for example 75%, 66% or 50%). Can
it be done, at what cost, and what are the limits?

## What exists
- **Local co-op zoom** (`src/smw_rtl.c` `SmwLocalCoopZoomQ8`, `src/main.c` `CopyCoopPixels`). It renders up to
  `kLocalCoopZoomRows` = 16 extra rows above and below the screen and resamples with sharp bilinear. It is capped
  near 12%, needs 2 players, and the target eases once per frame.
- **Wide layer 1:** `wideForegroundTile` draws layer 1 from the level table beyond the 256 columns.
  `kPpuExtraLeftRight` = 172 allows a picture up to 600 wide.
- **Limits:**
  - The open-world window is 27 rows (432 px) tall. A 50% view of the 224-line screen needs 448 rows.
  - SMW only runs sprites near the camera.
  - The HUD and status bar must stay full size.

## Answer with
`spikes/S10-zoom.md`, covering:
- **Prototype.** Build it behind `SMW_OW_ZOOM=75|66|50` in offline play: extra rows and columns rendered, and the
  picture resampled with the existing sharp bilinear.
- **Layers.** Does layer 2 (the background) scale with the world, or stay put as a parallax backdrop?
- **Sprites.** Map where they freeze or vanish at each zoom. Propose a wider active range that is identical for every
  player, since it is simulation state.
- **Pixel art.** Compare frames at 75, 66 and 50. Recommend which levels to offer.
- **Frame time** on the Mac at each level, plus an iPhone estimate.
- **Online.** Is zoom render-only per player (no hash effect), or does the active range have to change in the
  simulation? Connect this to the PLAN §2.3 per-player view camera (spike S4).
- **Build tickets.** Propose them.

## Acceptance
- [ ] Frames at each level viewed locally and never committed. The self-check walk with zoom on gives 0 mismatches.
- [ ] With zoom off, the build is byte-identical to the base (`cmp` of a frame dump).
