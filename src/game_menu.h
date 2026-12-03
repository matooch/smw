#pragma once

#include <SDL.h>
#include "types.h"

enum { kGameMenuButtons = 12, kGameMenuMaxWidth = 524 };

typedef enum GameMenuAction {
  kMenuNone, kMenuWindowChanged, kMenuHudChanged, kMenuFullscreen, kMenuSave, kMenuLoad,
  kMenuHost, kMenuJoin, kMenuDisconnect, kMenuCheckpoint,
} GameMenuAction;

typedef struct GameMenu {
  bool open, checkpoint_waiting, hud_edges;
  unsigned checkpoint_after;
  int tab, row, edit;
  int framing, scale, scanlines, speed, slot;
  SDL_Keycode bindings[kGameMenuButtons];
  uint8 pad_bindings[kGameMenuButtons];  // A pad button + 1 for each control, or 0 for smw.ini's.
  char address[128], port[6], campaign[256];
  char notice[40];
} GameMenu;

typedef struct GameMenuInfo {
  bool online, can_connect;
  unsigned protocol, saved_frame, saved_turn;
  const char *online_status;
} GameMenuInfo;

void GameMenuInit(GameMenu *menu, int default_scale);
void GameMenuClose(GameMenu *menu);
void GameMenuOpenOnline(GameMenu *menu);
int GameMenuWidth(const GameMenu *menu);
int GameMenuKeyCommand(const GameMenu *menu, SDL_Keycode key, SDL_Keymod mod);
int GameMenuPadCommand(const GameMenu *menu, int player, int button, int cmd);
bool GameMenuEvent(GameMenu *menu, const GameMenuInfo *info, const SDL_Event *event,
                   int mouse_x, int mouse_y, GameMenuAction *action);
void GameMenuDraw(const GameMenu *menu, const GameMenuInfo *info, uint8 *pixels,
                  int pitch, int width, int pixel_scale);
