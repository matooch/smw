#ifndef OW_CAM_H
#define OW_CAM_H

// Open-world vertical camera tuning (debug, owner request 2026-12-20). The defaults are SMW's own rules.
#include <stdbool.h>

typedef struct OwCamTune {
  int up;          // Mario's screen Y (px) above which the camera scrolls up. SMW: 100.
  int down;        // Mario's screen Y below which it scrolls down. SMW: 124.
  int speed_up;    // Most px per frame scrolling up. SMW: 3.
  int speed_down;  // Most px per frame scrolling down. SMW: 5.
  bool follow_air; // Scroll up while Mario is in the air. SMW: false (it waits until he lands).
} OwCamTune;
extern OwCamTune g_ow_cam;

// SMW_OW_CAMY=up,down,speed_up,speed_down,follow_air sets the start values. The camera is part of the simulation:
// online, every machine must use the same values.
void OwCamInit(void);
// SMW_OW_CAMTUNE=1: keys change the values live (offline only). Returns true if the key was used.
bool OwCamKey(int sdl_key, bool pressed);
// The HUD line, or NULL when tuning is off.
const char *OwCamText(void);

#endif
