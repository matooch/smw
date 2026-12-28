// Day/night + depth tint (ticket 108). See ow_tint.h. Integer math only (WORKFLOW rule 7).
#include "ow_tint.h"

enum {
  kNightR = 120,  // Night: darker and bluer than day (about 120, 130, 190).
  kNightG = 130,
  kNightB = 190,
  kDuskStart = 50,  // Phases 0..49 day, 50..59 dusk, 60..89 night, 90..99 dawn.
  kNightStart = 60,
  kDawnStart = 90,
  kDepthDim = 154,   // The depth factor's floor: about 0.6 of unchanged (153.6 rounded).
  kDepthFull = 8,    // No depth dimming down to 8 rows below the surface.
  kDepthMax = 40     // The depth dimming is complete at 40 rows and stays there.
};

// Linear step from `from` towards `to` over 10 steps (step 1..10); integer only.
static int Ramp(int from, int to, int step) {
  return from + (to - from) * step / 10;
}

OwTint OwTintFor(int phase, int depth_rows) {
  if (phase < 0)
    phase = 0;
  if (phase > 99)
    phase = 99;
  int r, g, b;
  if (phase < kDuskStart) {  // Day: unchanged.
    r = g = b = 256;
  } else if (phase < kNightStart) {  // Dusk: ramps down to night over 10 steps; step 10 is night.
    int t = phase - kDuskStart + 1;  // 1..10.
    r = Ramp(256, kNightR, t), g = Ramp(256, kNightG, t), b = Ramp(256, kNightB, t);
  } else if (phase < kDawnStart) {  // Night.
    r = kNightR, g = kNightG, b = kNightB;
  } else {  // Dawn: ramps back up to day over 10 steps; phase 99 is exactly day.
    int t = phase - kDawnStart + 1;  // 1..10.
    r = Ramp(kNightR, 256, t), g = Ramp(kNightG, 256, t), b = Ramp(kNightB, 256, t);
  }
  if (depth_rows > kDepthFull) {  // Underground: everything darker with depth, to ~0.6 and no further.
    int d = depth_rows > kDepthMax ? kDepthMax : depth_rows;
    int f = 256 + (kDepthDim - 256) * (d - kDepthFull) / (kDepthMax - kDepthFull);
    r = r * f >> 8, g = g * f >> 8, b = b * f >> 8;
  }
  return (OwTint){r, g, b};
}

int OwLightStrength(int dx, int dy) {
  return OwLightFalloff(dx, dy, kOwLightRadius);
}

int OwLightFalloff(int dx, int dy, int radius) {
  int r2 = radius * radius;
  int d2 = dx * dx + dy * dy;
  if (d2 >= r2) return 0;
  int weight = (r2 - d2) * 256 / r2;
  return weight * weight >> 8;
}

OwTint OwLitTint(OwTint ambient, int strength) {
  return (OwTint){ambient.r + ((256 - ambient.r) * strength >> 8),
                  ambient.g + ((256 - ambient.g) * strength >> 8),
                  ambient.b + ((256 - ambient.b) * strength >> 8)};
}
