#pragma once
#include "game_menu.h"

typedef enum StartAction {
  StartNone, StartRetry, StartCancel, StartPlay, StartCreate, StartCreateHost, StartHost, StartJoin, StartSettings, StartQuit
} StartAction;

typedef struct StartScreen {
  char answer[33];
  bool enabled, visible, joining, fresh;  // fresh: a new world that has no file yet.
  uint64_t seed;
  unsigned difficulty;
  bool slopes;
  int world_size;  // Generation rules selected for a new world.
  int players;  // At this machine.
} StartScreen;

extern StartScreen g_start;
void StartAskPassword(const char *reason);
void StartShow(const char *message);
void StartDraw(uint8 *pixels, int pitch, int width, int scale, const GameMenu *menu, const char *found);
StartAction StartEvent(const SDL_Event *event, int x, int y, GameMenu *menu);
