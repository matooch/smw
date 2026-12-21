# 091 — Spike: in-game zoom out for the open world

Phase: camera · Depends on: — (best after the vertical re-base) · Branch: ow/091-spike-zoom · Status: done · Owner: Sonnet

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

## Done (Sonnet, 2026-12-21)
Branch `ow/091-spike-zoom`: e442a0e is the prototype, `SMW_OW_ZOOM=75|66|50`, render only. It reuses the co-op extra
rows (grown to 128 per side) and the sharp-bilinear resample, adds `SMW_SHOT_FULL` dumps and sprite probe scenes.
42d8f0a is the note `spikes/S10-zoom.md` on that branch.

## Review (Claude, 2026-12-21)
**Accept.**
- **Checks.** I re-ran zoom off and it is byte-identical to the base at frame 200. I viewed the 50% frame: the world
  draws at half size with enemies, the HUD stays full size, and the area below the 27-row window shows a repeated
  backdrop band. The agent reports:
  - the self-check passes at 100% and 50% with 0 mismatches, and sprites are identical at both;
  - the PPU costs 0.63 ms at 100%, 2.0 ms at 75%, 2.3 ms at 66% and 2.55 ms at 50% on the Mac.
- **Findings:**
  - The simulation's horizontal active range already covers 50%.
  - Only the sprite *draw* band in Y needs widening (`GetDrawInfo`, plus a 16-bit `wideSpriteY` twin). That is
    simulation code, shared with S4's view-camera work.
  - 50% is pixel-perfect at the 2x buffer. 75% and 66% need 4x and 3x render scales to look clean.
- **Not measured:** online play, iPhone, and the 4x/3x scales.
- **Tickets.** S10 proposes 092-098. 093 and 094 are already taken (066), so S10's 093-098 are renumbered
  **095-100**: 095 world edge, 096 wide framings, 097 sprite Y band, 098 extra players in the band, 099 online view
  camera, 100 performance. 092 stays the zoom setting.
