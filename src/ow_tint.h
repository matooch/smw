#ifndef OW_TINT_H
#define OW_TINT_H

// Day/night + depth tint (ticket 108). Pure: integer math only, no game headers, no state of its
// own; unit-tested in tests/ow_tint_test.c. Applied render-side only (main.c): the phase comes from
// g_ow.clock and the depth from the camera, so nothing here enters the snapshot or the hash.

// Integer multipliers in 0..256; 256 means unchanged. Apply per channel as c = c * m >> 8.
typedef struct OwTint {
  int r, g, b;
} OwTint;

// phase is OwDayPhase's 0..99; depth_rows is how far below the surface the camera is (<= 0 on the
// surface). Day (0..49) is unchanged; dusk (50..59) ramps down; night (60..89) is darker and bluer;
// dawn (90..99) ramps back up to day. depth_rows beyond 8 multiplies every channel by a further
// factor that falls to about 0.6 at 40 rows and stays there.
OwTint OwTintFor(int phase, int depth_rows);

// Source strength at a tile offset, 0..256. Overlapping lights use max.
enum { kOwLightRadius = 7, kOwLampRadius = 10, kOwLanternRadius = 5 };
int OwLightFalloff(int dx, int dy, int radius);
int OwLightStrength(int dx, int dy);
OwTint OwLitTint(OwTint ambient, int strength);

#endif