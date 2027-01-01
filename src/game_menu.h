#pragma once

#include <SDL.h>
#include "types.h"
#include "coop.h"

enum { kGameMenuButtons = 12, kGameMenuMaxWidth = 524 };

typedef enum GameMenuAction {
  kMenuNone, kMenuWindowChanged, kMenuHudChanged, kMenuFullscreen, kMenuSave, kMenuLoad,
  kMenuHost, kMenuJoin, kMenuDisconnect, kMenuCheckpoint, kMenuReturn, kMenuDifficulty, kMenuPvp, kMenuGoBack,
} GameMenuAction;

typedef struct GameMenu {
  bool from_start, at_start;
  bool open, checkpoint_waiting, hud_edges;
  unsigned checkpoint_after;
  int tab, row, edit;
  int difficulty;  // What the last kMenuDifficulty asks for.
  int framing, scale, scanlines, speed, slot;
  int ow_zoom;  // Open-world zoom percent: 100, 75, 66 or 50 (render only; SMW_OW_ZOOM overrides).
  uint8 look[4];    // Ticket 264: how the players of this machine look (ow_look.h), 0 until they choose.
  uint8 extra[4];
  int look_player;  // Whose look the rows show.
  SDL_Keycode bindings[kGameMenuButtons];
  uint8 pad_bindings[kGameMenuButtons];  // A pad button + 1 for each control, or 0 for smw.ini's.
  char password[33];
  char address[128], port[6], campaign[256];
  char notice[40];
} GameMenu;

typedef struct GameMenuInfo {
  bool online, can_connect;
  bool local_coop;      // Simultaneous play here: the save slots are its last checkpoints.
  int checkpoint_age;   // Online, in seconds: of the checkpoint `slot` chooses, or -1.
  unsigned protocol, saved_frame, saved_turn;
  int difficulty;  // Of the open world being played here, or -1: no such row.
  int pvp;         // Ticket 260: whether players can hurt each other, or -1: not this machine's to say.
  int looks;       // Players at this machine who can choose a look, or 0: no such rows.
  uint8 look[4];   // What they look like now, if they have not chosen.
  const char *online_status;
  const char *host_address, *host_tailscale, *host_port;  // Of the game hosted here, else empty.
  const char *found_host;  // A co-op game found on the local network, or NULL.
} GameMenuInfo;

void GameMenuSavePassword(GameMenu *m, const char *password);
void GameMenuInit(GameMenu *menu, int default_scale);
void GameMenuClose(GameMenu *menu);
void GameMenuOpenOnline(GameMenu *menu);
// The desktop key (G): cycle the open-world zoom setting and save it.
void GameMenuCycleZoom(GameMenu *menu);
int GameMenuWidth(const GameMenu *menu);
int GameMenuKeyCommand(const GameMenu *menu, SDL_Keycode key, SDL_Keymod mod);
int GameMenuPadCommand(const GameMenu *menu, int player, int button, int cmd);
bool GameMenuEvent(GameMenu *menu, const GameMenuInfo *info, const SDL_Event *event,
                   int mouse_x, int mouse_y, GameMenuAction *action);
void GameMenuDraw(const GameMenu *menu, const GameMenuInfo *info, uint8 *pixels,
                  int pitch, int width, int pixel_scale);
// The bar shown at the bottom while a level is paused: what Start, Select and X do.
void GameMenuDrawPauseHint(const GameMenu *menu, uint8 *pixels, int pitch, int width, int pixel_scale, bool can_leave);
// The bar shown on the title and file screens while a co-op game is found on the network.
void GameMenuDrawLobby(const GameMenu *menu, uint8 *pixels, int pitch, int width, int pixel_scale, const CoopLobbyInfo *lobby);
void GameMenuDrawNotice(uint8 *pixels, int pitch, int width, int pixel_scale, const char *text);
void GameMenuDrawJoinHint(const GameMenu *menu, uint8 *pixels, int pitch, int width, int pixel_scale, const char *host);
