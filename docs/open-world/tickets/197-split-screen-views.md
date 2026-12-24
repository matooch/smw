# 197 — Split screen: the views

Phase: local co-op · Depends on: 196 · Agent: Codex · Status: queued 2026-12-24 · Read first: [NIGHT.md](../NIGHT.md)

**Owner:** split screen for local play. "Also consider four player split screen. Player in each corner. When it's 3 player, player 1 gets the
top half, player 2 and 3 share the lower half."

## Layout
| Players | Panes |
|---|---|
| 1 | Whole screen |
| 2 | Player 1 the top half, player 2 the bottom half |
| 3 | Player 1 the top half; player 2 bottom left, player 3 bottom right |
| 4 | 1 top left, 2 top right, 3 bottom left, 4 bottom right |

While all local players share one zone it is one whole screen, as now. As soon as they are in two or more zones, the full layout for the
number of players appears, one pane each, and stays until all are together again. Players never change panes. Two who share a zone while a
third is away each see that zone in their own pane, centred on themselves as far as that zone's picture reaches. Switch without flicker at
the border: zones already have a wide hysteresis (kSplitDx, kMergeDx in src/ow_zones.c).

## Context
- `OwZonesFrame` runs every zone and draws only `ShownZone()`; `g_local` is player 0 offline, so today the others are not seen once apart.
  `ZonesDraw`, `ZonesCapture`, `ZonesRestore` and `DrawPpuFrameWithPerf` are in src/main.c; `CopyCoopPixels` scales the picture.
- The co-op canvas is 2x (about 796 x 448 at 16:9), so a quarter pane can show a whole native picture (398 x 224) pixel for pixel. Half
  panes are twice as wide as high: show at least 10 tiles of height, use the wide view up to kPpuBufferWidth, and scale the rest.
- Online each machine shows its own player whole. No change there.

## Do
1. Draw each pane from its player's zone every frame: picture, terrain, enemies, day tint, backdrop. Drawing must not change game state: the
   hash with panes equals the hash without them.
2. A 2 px dark line between panes. The three-player layout leaves no unused area.
3. The camera of a pane follows its player as it does on a whole screen.
4. Sound: play the music of player 1's zone and the sound effects of all local zones if that is cheap, else those of player 1's zone. Say
   which.
5. A debug switch that forces the layout for tests, and simple hearts per pane if the HUD does not fit yet: 198 does the rest.

## Accept
- Local walk scripts with 2, 3 and 4 players that part and meet: pictures of every layout, before, during and after. Each pane shows its own
  player.
- Self-check 0 mismatches over 3,600 frames with 4 players. Hash the same with panes on and off.
- Mean frame time with 4 panes under 8 ms (SMW_OW_ZOOM_TIME); solo no slower than before.
- An online pair behaves as before.
