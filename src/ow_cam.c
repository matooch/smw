// Open-world vertical camera tuning (debug). See ow_cam.h; used by HandleStandardLevelCameraScroll_00F7F4.
#include "ow_cam.h"
#include <stdio.h>
#include <stdlib.h>
#include <SDL.h>

OwCamTune g_ow_cam = {100, 124, 3, 5, false};
static bool g_tune;

void OwCamInit(void) {
  const char *s = getenv("SMW_OW_CAMY");
  int v[5] = {g_ow_cam.up, g_ow_cam.down, g_ow_cam.speed_up, g_ow_cam.speed_down, g_ow_cam.follow_air};
  if (s)
    sscanf(s, "%d,%d,%d,%d,%d", &v[0], &v[1], &v[2], &v[3], &v[4]);
  g_ow_cam = (OwCamTune){v[0], v[1], v[2], v[3], v[4] != 0};
  g_tune = getenv("SMW_OW_CAMTUNE") != NULL;
}

static int Clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

bool OwCamKey(int key, bool pressed) {
  if (!g_tune)
    return false;
  OwCamTune *c = &g_ow_cam;
  switch (key) {
  case SDLK_LEFTBRACKET: if (pressed) c->up -= 4; break;
  case SDLK_RIGHTBRACKET: if (pressed) c->up += 4; break;
  case SDLK_SEMICOLON: if (pressed) c->down -= 4; break;
  case SDLK_QUOTE: if (pressed) c->down += 4; break;
  case SDLK_COMMA: if (pressed) c->speed_up--, c->speed_down--; break;
  case SDLK_PERIOD: if (pressed) c->speed_up++, c->speed_down++; break;
  case SDLK_SLASH: if (pressed) c->follow_air = !c->follow_air; break;
  case SDLK_BACKSLASH: if (pressed) *c = (OwCamTune){100, 124, 3, 5, false}; break;
  default: return false;
  }
  c->up = Clamp(c->up, 16, 200);
  c->down = Clamp(c->down, c->up, 200);  // down below up would make the camera fight itself.
  c->speed_up = Clamp(c->speed_up, 1, 16);
  c->speed_down = Clamp(c->speed_down, 1, 16);
  if (pressed)
    printf("ow cam: SMW_OW_CAMY=%d,%d,%d,%d,%d\n", c->up, c->down, c->speed_up, c->speed_down, c->follow_air), fflush(stdout);
  return true;
}

const char *OwCamText(void) {
  static char s[64];
  if (!g_tune)
    return NULL;
  snprintf(s, sizeof(s), "CAM UP %d DN %d SPD %d/%d AIR %s", g_ow_cam.up, g_ow_cam.down, g_ow_cam.speed_up,
           g_ow_cam.speed_down, g_ow_cam.follow_air ? "ON" : "OFF");
  return s;
}
