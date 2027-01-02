#include "game_menu.h"
#include "config.h"
#include "ow_input.h"
#include "ow_mode.h"
#include "ow_look.h"
#include "smw_rtl.h"  // SmwOwZoomMinPct: the zoom cap label (ticket 096).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(_WIN32)
#include <sys/stat.h>
#endif

#ifndef SMW_BUILD_VERSION
#define SMW_BUILD_VERSION "0.1.0-dev"
#endif

enum { kDisplay, kControls, kPlay, kOnline, kAbout, kTabCount };
enum { kRowStart = 44 };
static int RowPitch(const GameMenu *m) { return m->tab == kControls ? 13 : m->tab == kPlay && g_ow.active ? 16 : 18; }
static const char *const kTabs[] = {"Display", "Input", "Play", "Co-op", "About"};
static const char *const kButtons[] = {
  "Up", "Down", "Left", "Right", "Select", "Start", "A", "B", "X", "Y", "L", "R",
};
static const char kSettings[] = "smw-menu.cfg";

static void SaveSettings(const GameMenu *m) {
  FILE *file = fopen(kSettings, "w");
  if (!file)
    return;
#if !defined(_WIN32)
  fchmod(fileno(file), 0600);  // Owner only: the settings file holds the join password. Ignore a failure.
#endif
  fprintf(file, "1 %d %d %d %d", m->framing, m->scale, m->scanlines, m->speed);
  for (int i = 0; i < kGameMenuButtons; i++)
    fprintf(file, " %d", (int)m->bindings[i]);
  fprintf(file, " %d", m->hud_edges);
  for (int i = 0; i < kGameMenuButtons; i++)
    fprintf(file, " %d", m->pad_bindings[i]);
  fprintf(file, " %d", m->ow_zoom);
  for (int i = 0; i < 4; i++)
    fprintf(file, " %d", m->look[i]);
  for (int i = 0; i < 4; i++)
    fprintf(file, " %d", m->extra[i]);
  fprintf(file, "\n%s\n", m->password);
  fclose(file);
}

void GameMenuSavePassword(GameMenu *m, const char *password) {
  strcpy(m->password, password);
  SaveSettings(m);
}

void GameMenuInit(GameMenu *m, int default_scale) {
  *m = (GameMenu){.edit = -1, .scale = default_scale, .speed = 1, .ow_zoom = 100};
  m->address[0] = 0;  // Auto: a host listens on every network, and Join takes the game found on it.
  strcpy(m->port, "47861");
  strcpy(m->campaign, "campaigns/co-op.campaign");
  FILE *file = fopen(kSettings, "r");
  if (!file)
    return;
  int version, framing, scale, scanlines, speed;
  if (fscanf(file, "%d%d%d%d%d", &version, &framing, &scale, &scanlines, &speed) == 5 &&
      version == 1 && (unsigned)framing < 3 && scale >= 1 && scale <= 10 &&
      (unsigned)scanlines < 3 && (unsigned)speed < 3) {
    m->framing = framing;
    m->scale = scale;
    m->scanlines = scanlines;
    m->speed = speed;
    for (int i = 0, key; i < kGameMenuButtons && fscanf(file, "%d", &key) == 1; i++)
      m->bindings[i] = key;
    int hud_edges;
    if (fscanf(file, "%d", &hud_edges) == 1)
      m->hud_edges = hud_edges == 1;
    for (int i = 0, button; i < kGameMenuButtons && fscanf(file, "%d", &button) == 1; i++)
      m->pad_bindings[i] = (unsigned)button <= kGamepadBtn_Count ? button : 0;
    int ow_zoom;  // Older configs have no zoom: keep the 100% default.
    if (fscanf(file, "%d", &ow_zoom) == 1 &&
        (ow_zoom == 100 || ow_zoom == 75 || ow_zoom == 66 || ow_zoom == 50))
      m->ow_zoom = ow_zoom;
    for (int i = 0, look; i < 4 && fscanf(file, "%d", &look) == 1; i++)
      m->look[i] = look > 0 && look <= kLooks ? look : 0;
    for (int i = 0, extra; i < 4 && fscanf(file, "%d", &extra) == 1; i++)
      m->extra[i] = (unsigned)extra < kExtras ? extra : 0;
    char line[64];
    if (fgets(line, sizeof(line), file) && fgets(line, sizeof(line), file)) {
      line[strcspn(line, "\r\n")] = 0;
      if (strlen(line) <= 32) strcpy(m->password, line);
    }
  }
  fclose(file);
}

// The player setup's Online choice: the co-op tab with Host and Join.
void GameMenuOpenOnline(GameMenu *m) {
  m->open = true;
  m->tab = kOnline;
  m->row = 0;
  m->edit = -1;
}

void GameMenuClose(GameMenu *m) {
  m->open = false;
  if (m->tab == kOnline && m->edit >= 0)
    SDL_StopTextInput();
  m->edit = -1;
}

int GameMenuWidth(const GameMenu *m) {
  static const int widths[] = {256, 398, kGameMenuMaxWidth};
  return widths[m->framing];
}

static SDL_Keycode Binding(const GameMenu *m, int row) {
  return m->bindings[row] ? m->bindings[row] : GetKeyboardBinding(kKeys_Controls + row);
}

int GameMenuKeyCommand(const GameMenu *m, SDL_Keycode key, SDL_Keymod mod) {
  int cmd = FindCmdForSdlKey(key, mod);
  if (!(mod & (KMOD_SHIFT | KMOD_CTRL | KMOD_ALT | KMOD_GUI))) {
    for (int i = 0; i < kGameMenuButtons; i++)
      if (m->bindings[i] == key && key != SDLK_UNKNOWN)
        return kKeys_Controls + i;
  }
  if (cmd >= kKeys_Controls && cmd <= kKeys_Controls_Last && m->bindings[cmd - kKeys_Controls])
    return 0;
  return cmd;
}

// A button bound in the menu plays its control on every pad (each for its own player), and the button smw.ini gave
// that control no longer does.
int GameMenuPadCommand(const GameMenu *m, int player, int button, int cmd) {
  int base = player ? kKeys_ControlsP2 + 12 * (player - 1) : kKeys_Controls;
  for (int i = 0; i < kGameMenuButtons; i++)
    if (m->pad_bindings[i] == button + 1)
      return base + i;
  if (cmd >= base && cmd < base + kGameMenuButtons && m->pad_bindings[cmd - base])
    return 0;
  return cmd;
}

static int PadBinding(const GameMenu *m, int row) {
  return m->pad_bindings[row] ? m->pad_bindings[row] - 1 : GetGamepadBinding(kKeys_Controls + row);
}

// What to call a control in a hint: the button of the controller used last, or `key` after the keyboard.
static const char *Hint(const GameMenu *m, int row, const char *key) {
  return GamepadLast() < 0 ? key : GamepadButtonName(GamepadFamily(GamepadLast()), PadBinding(m, row));
}

// Ticket 223: the difficulty row is the Play page's last; -1 when there is none.
static int DifficultyRow(const GameMenu *m, const GameMenuInfo *info) {
  if (info->online || info->difficulty < 0 || m->at_start) return -1;
  return m->from_start ? 2 : 4;
}

// Ticket 260: after the others.
static int PvpRow(const GameMenu *m, const GameMenuInfo *info) {
  if (info->pvp < 0 || m->at_start) return -1;
  int difficulty = DifficultyRow(m, info);
  return difficulty >= 0 ? difficulty + 1 : info->online ? 3 : m->from_start ? 2 : 4;
}

static int PlayRows(const GameMenu *m, const GameMenuInfo *info) {
  return PvpRow(m, info) >= 0 ? PvpRow(m, info) + 1 : DifficultyRow(m, info) >= 0 ? DifficultyRow(m, info) + 1 : m->from_start ? (m->at_start ? 1 : 2) : info->online ? 3 : 4;
}

// Ticket 264: the page's last rows, after the others. Whose look (only in split screen), then these.
enum { kLookNone, kLookWho, kLookCharacter, kLookColor, kLookExtra };
static int LookRow(const GameMenu *m, const GameMenuInfo *info, int row) {
  int at = row - PlayRows(m, info);
  if (!info->looks || m->tab != kPlay || at < 0) return kLookNone;
  return info->looks > 1 ? kLookWho + at : kLookCharacter + at;
}

static int LookPlayer(const GameMenu *m, const GameMenuInfo *info) {
  return m->look_player < info->looks ? m->look_player : 0;
}

static uint8 Look(const GameMenu *m, const GameMenuInfo *info) {
  int p = LookPlayer(m, info);
  return m->look[p] ? m->look[p] : info->look[p];
}

static int RowCount(const GameMenu *m, const GameMenuInfo *info) {
  switch (m->tab) {
  case kDisplay: return 6;
  case kControls: return kGameMenuButtons;
  case kPlay: return PlayRows(m, info) + (info->looks ? 3 + (info->looks > 1) : 0);
  case kOnline: return m->from_start && !info->online ? 0 : info->online ? 2 : 5;
  default: return 0;
  }
}

static void SetTab(GameMenu *m, int tab) {
  m->tab = (tab + kTabCount) % kTabCount;
  m->row = 0;
  m->notice[0] = 0;
}

static int Cycle(int value, int step, int count) {
  return (value + count + step) % count;
}

// The open-world zoom choices, in menu order (ticket 092).
static const int kZoomPcts[] = {100, 75, 66, 50};

static int NextZoomPct(int pct, int step) {
  int i = 0;
  while (i < countof(kZoomPcts) && kZoomPcts[i] != pct)
    i++;
  return kZoomPcts[Cycle(i, step, countof(kZoomPcts))];
}

void GameMenuCycleZoom(GameMenu *m) {  // The desktop key cycles the open-world zoom and saves it.
  m->ow_zoom = NextZoomPct(m->ow_zoom, 1);
  SaveSettings(m);
}

static GameMenuAction Select(GameMenu *m, const GameMenuInfo *info, int step, bool accept) {
  m->notice[0] = 0;
  if (m->tab == kDisplay) {
    if (m->row == 5)
      return accept ? kMenuFullscreen : kMenuNone;
    if (m->row == 4) {
      m->hud_edges = !m->hud_edges;
      SaveSettings(m);
      return kMenuHudChanged;
    }
    if (m->row == 0)
      m->scanlines = Cycle(m->scanlines, step, 3);
    else if (m->row == 1)
      m->scale = Cycle(m->scale - 1, step, 10) + 1;
    else if (m->row == 2)
      m->framing = Cycle(m->framing, step, 3);
    else
      m->ow_zoom = NextZoomPct(m->ow_zoom, step);
    SaveSettings(m);
    return m->row ? kMenuWindowChanged : kMenuNone;
  }
  if (m->tab == kControls && accept) {
    m->edit = m->row;
  } else if (m->tab == kPlay) {
    int row = LookRow(m, info, m->row);
    if (row) {
      if (m->look_player >= info->looks) m->look_player = 0;
      int character = OwLookCharacter(Look(m, info)), color = OwLookColor(Look(m, info));
      if (row == kLookWho) {
        m->look_player = Cycle(m->look_player, step, info->looks);
        return kMenuNone;
      }
      if (row == kLookExtra) {
        m->extra[m->look_player] = Cycle(m->extra[m->look_player], step, kExtras);
        SaveSettings(m);
        return kMenuNone;
      }
      if (row == kLookCharacter) character = Cycle(character, step, SmwHasCharacter(2) ? kLookCharacters : 2);
      else color = Cycle(color, step, kLookColors);
      m->look[m->look_player] = OwLookMake(character, color);
      SaveSettings(m);
      return kMenuNone;
    }
    if (m->row == DifficultyRow(m, info)) {
      m->difficulty = Cycle(info->difficulty, step, 3);
      return kMenuDifficulty;
    }
    if (m->row == PvpRow(m, info)) return kMenuPvp;
    if (m->from_start && m->row == 1) return accept ? kMenuReturn : kMenuNone;
    if (info->online && m->row == 2) {
      if (accept)
        return kMenuGoBack;
      m->slot = Cycle(m->slot % (kCoopOlderCheckpoints + 1), step, kCoopOlderCheckpoints + 1);
      return kMenuNone;
    }
    if (info->online)
      return accept && m->row == 1 ? kMenuCheckpoint : kMenuNone;
    if (m->row == 0) {
      m->speed = Cycle(m->speed, step, 3);
      SaveSettings(m);
    } else if (m->row == 1) {
      int slots = info->local_coop ? kCoopOlderCheckpoints + 1 : 10;
      m->slot = Cycle(m->slot % slots, step, slots);
    } else if (accept) {
      return m->row == 2 ? kMenuSave : kMenuLoad;
    }
  } else if (m->tab == kOnline && accept) {
    if (info->online)
      return m->row == 1 ? kMenuDisconnect : kMenuNone;
    if (!info->can_connect) {
      strcpy(m->notice, "CO-OP UNAVAILABLE FOR THIS GAME");
    } else if (m->row < 3) {
      m->edit = m->row;
      SDL_StartTextInput();
      SDL_SetTextInputRect(&(SDL_Rect){32, 60, 196, 20});
    } else if (!m->port[0] || !m->campaign[0]) {
      strcpy(m->notice, "ENTER PORT AND SAVE PATH");
    } else {
      char *end;
      long port = strtol(m->port, &end, 10);
      if (*end || port < 1 || port > 65535)
        strcpy(m->notice, "PORT MUST BE 1 TO 65535");
      else
        return m->row == 3 ? kMenuHost : kMenuJoin;
    }
  }
  return kMenuNone;
}

static void EditText(GameMenu *m, const SDL_Event *event) {
  char *field = m->edit == 0 ? m->address : m->edit == 1 ? m->port : m->campaign;
  size_t size = m->edit == 0 ? sizeof(m->address) : m->edit == 1 ? sizeof(m->port) : sizeof(m->campaign);
  size_t length = strlen(field);
  if (event->type == SDL_TEXTINPUT) {
    for (const char *text = event->text.text; *text && length + 1 < size; text++)
      if (*text >= 32 && *text <= 126 && (m->edit != 1 || (*text >= '0' && *text <= '9')))
        field[length++] = *text;
    field[length] = 0;
  } else if (event->type == SDL_KEYDOWN) {
    SDL_Keycode key = event->key.keysym.sym;
    if (key == SDLK_BACKSPACE && length)
      field[length - 1] = 0;
    if (key == SDLK_BACKSPACE && (event->key.keysym.mod & (KMOD_CTRL | KMOD_GUI)))
      field[0] = 0;
    if (key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER) {
      SDL_StopTextInput();
      m->edit = -1;
    }
  }
}

static void Rebind(GameMenu *m, SDL_Keycode key) {
  int row = m->edit;
  m->edit = -1;
  if (key == SDLK_ESCAPE)
    return;
  int command = GameMenuKeyCommand(m, key, KMOD_NONE);
  if (key == SDLK_UNKNOWN || (command && command != kKeys_Controls + row)) {
    strcpy(m->notice, "KEY IS ALREADY USED");
    return;
  }
  m->bindings[row] = key;
  SaveSettings(m);
}

// Every pad button already plays a control, so a button another control has swaps with this one's.
static void RebindPad(GameMenu *m, int button) {
  int row = m->edit, old = PadBinding(m, row);
  m->edit = -1;
  if (button < 0)
    return;
  int cmd = GameMenuPadCommand(m, 0, button, FindCmdForGamepadButton(button, 0));
  if (cmd && cmd != kKeys_Controls + row) {
    if (cmd > kKeys_Controls_Last || old < 0) {
      strcpy(m->notice, "BUTTON IS ALREADY USED");
      return;
    }
    m->pad_bindings[cmd - kKeys_Controls] = old + 1;
  }
  m->pad_bindings[row] = button + 1;
  SaveSettings(m);
}

bool GameMenuEvent(GameMenu *m, const GameMenuInfo *info, const SDL_Event *event,
                   int mouse_x, int mouse_y, GameMenuAction *action) {
  *action = kMenuNone;
  SDL_Keycode key = event->type == SDL_KEYDOWN ? event->key.keysym.sym : SDLK_UNKNOWN;
  bool guide = event->type == SDL_CONTROLLERBUTTONDOWN && event->cbutton.button == SDL_CONTROLLER_BUTTON_GUIDE;
  if (event->type == SDL_KEYUP && event->key.keysym.sym == SDLK_ESCAPE)
    return true;
  if (!m->open) {
    if (key != SDLK_ESCAPE && !guide)
      return false;
    if (!guide && event->key.repeat)
      return true;
    m->open = true;
    return true;
  }
  int rows = RowCount(m, info);
  if (m->row >= rows)
    m->row = rows ? rows - 1 : 0;
  if (m->tab == kOnline && m->edit >= 0) {
    EditText(m, event);
  } else if (m->tab == kControls && m->edit >= 0) {
    if (key != SDLK_UNKNOWN)
      Rebind(m, key);
    else if (guide)
      m->edit = -1;
    else if (event->type == SDL_CONTROLLERBUTTONDOWN)
      RebindPad(m, RemapSdlButton(event->cbutton.button));
    else if (event->type == SDL_CONTROLLERAXISMOTION && event->caxis.value >= 16000 &&
             (event->caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT || event->caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT))
      RebindPad(m, event->caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? kGamepadBtn_L2 : kGamepadBtn_R2);
  } else {
    if (event->type == SDL_KEYDOWN && event->key.repeat &&
        (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_TAB))
      return true;
    if (event->type == SDL_CONTROLLERBUTTONDOWN) {
      switch (event->cbutton.button) {
      case SDL_CONTROLLER_BUTTON_DPAD_UP: key = SDLK_UP; break;
      case SDL_CONTROLLER_BUTTON_DPAD_DOWN: key = SDLK_DOWN; break;
      case SDL_CONTROLLER_BUTTON_DPAD_LEFT: key = SDLK_LEFT; break;
      case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: key = SDLK_RIGHT; break;
      case SDL_CONTROLLER_BUTTON_B: key = SDLK_RETURN; break;  // By position, as on a Nintendo pad: right is yes, bottom is back.
      case SDL_CONTROLLER_BUTTON_START:
      case SDL_CONTROLLER_BUTTON_A: key = SDLK_ESCAPE; break;
      case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: SetTab(m, m->tab - 1); break;
      case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: SetTab(m, m->tab + 1); break;
      }
    }
    if (guide || (key == SDLK_ESCAPE && (event->type != SDL_KEYDOWN || !event->key.repeat))) {
      GameMenuClose(m);
    } else if (key == SDLK_TAB) {
      SetTab(m, m->tab + ((event->key.keysym.mod & KMOD_SHIFT) ? -1 : 1));
    } else if (rows && (key == SDLK_UP || key == SDLK_DOWN)) {
      m->row = Cycle(m->row, key == SDLK_UP ? -1 : 1, rows);
      m->notice[0] = 0;
    } else if (rows && (key == SDLK_LEFT || key == SDLK_RIGHT ||
                        key == SDLK_RETURN || key == SDLK_KP_ENTER)) {
      *action = Select(m, info, key == SDLK_LEFT ? -1 : 1, key == SDLK_RETURN || key == SDLK_KP_ENTER);
    } else if (event->type == SDL_MOUSEBUTTONDOWN && event->button.button == SDL_BUTTON_LEFT &&
               mouse_x >= 10 && mouse_x < 246) {
      if (mouse_y >= 10 && mouse_y < 24 && mouse_x >= 162) {
        GameMenuClose(m);
      } else if (mouse_y >= 26 && mouse_y < 40 && (mouse_x - 10) % 48 < 46) {
        SetTab(m, (mouse_x - 10) / 48);
      } else if (mouse_y >= kRowStart && mouse_y < kRowStart + rows * RowPitch(m) &&
                 (mouse_y - kRowStart) % RowPitch(m) < RowPitch(m) - 1) {
        m->row = (mouse_y - kRowStart) / RowPitch(m);
        *action = Select(m, info, 1, true);
      }
    }
  }
  return event->type == SDL_KEYDOWN || event->type == SDL_KEYUP || event->type == SDL_TEXTINPUT ||
         event->type == SDL_MOUSEBUTTONDOWN || event->type == SDL_MOUSEBUTTONUP ||
         event->type == SDL_MOUSEWHEEL || event->type == SDL_CONTROLLERBUTTONDOWN ||
         event->type == SDL_CONTROLLERBUTTONUP || event->type == SDL_CONTROLLERAXISMOTION;
}

#include "ui_canvas.h"

static const uint8 *Glyph(unsigned char ch) {
  static const uint8 upper[][5] = {
    {0x7e,0x09,0x09,0x09,0x7e}, {0x7f,0x49,0x49,0x49,0x36}, {0x3e,0x41,0x41,0x41,0x22},
    {0x7f,0x41,0x41,0x22,0x1c}, {0x7f,0x49,0x49,0x49,0x41}, {0x7f,0x09,0x09,0x09,0x01},
    {0x3e,0x41,0x49,0x49,0x7a}, {0x7f,0x08,0x08,0x08,0x7f}, {0x41,0x41,0x7f,0x41,0x41},
    {0x20,0x40,0x41,0x3f,0x01}, {0x7f,0x08,0x14,0x22,0x41}, {0x7f,0x40,0x40,0x40,0x40},
    {0x7f,0x02,0x0c,0x02,0x7f}, {0x7f,0x04,0x08,0x10,0x7f}, {0x3e,0x41,0x41,0x41,0x3e},
    {0x7f,0x09,0x09,0x09,0x06}, {0x3e,0x41,0x51,0x21,0x5e}, {0x7f,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31}, {0x01,0x01,0x7f,0x01,0x01}, {0x3f,0x40,0x40,0x40,0x3f},
    {0x1f,0x20,0x40,0x20,0x1f}, {0x7f,0x20,0x18,0x20,0x7f}, {0x63,0x14,0x08,0x14,0x63},
    {0x03,0x04,0x78,0x04,0x03}, {0x61,0x51,0x49,0x45,0x43},
  };
  static const uint8 lower[][5] = {
    {0x20,0x54,0x54,0x54,0x78}, {0x7f,0x48,0x44,0x44,0x38}, {0x38,0x44,0x44,0x44,0x28},
    {0x38,0x44,0x44,0x48,0x7f}, {0x38,0x54,0x54,0x54,0x18}, {0x08,0x7e,0x09,0x01,0x02},
    {0x0c,0x52,0x52,0x52,0x3e}, {0x7f,0x08,0x04,0x04,0x78}, {0x00,0x44,0x7d,0x40,0x00},
    {0x20,0x40,0x44,0x3d,0x00}, {0x7f,0x10,0x28,0x44,0x00}, {0x00,0x41,0x7f,0x40,0x00},
    {0x7c,0x04,0x18,0x04,0x78}, {0x7c,0x08,0x04,0x04,0x78}, {0x38,0x44,0x44,0x44,0x38},
    {0x7c,0x14,0x14,0x14,0x08}, {0x08,0x14,0x14,0x18,0x7c}, {0x7c,0x08,0x04,0x04,0x08},
    {0x48,0x54,0x54,0x54,0x20}, {0x04,0x3f,0x44,0x40,0x20}, {0x3c,0x40,0x40,0x20,0x7c},
    {0x1c,0x20,0x40,0x20,0x1c}, {0x3c,0x40,0x30,0x40,0x3c}, {0x44,0x28,0x10,0x28,0x44},
    {0x0c,0x50,0x50,0x50,0x3c}, {0x44,0x64,0x54,0x4c,0x44},
  };
  static const uint8 digits[][5] = {
    {0x3e,0x51,0x49,0x45,0x3e}, {0x00,0x42,0x7f,0x40,0x00}, {0x42,0x61,0x51,0x49,0x46},
    {0x21,0x41,0x45,0x4b,0x31}, {0x18,0x14,0x12,0x7f,0x10}, {0x27,0x45,0x45,0x45,0x39},
    {0x3c,0x4a,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03}, {0x36,0x49,0x49,0x49,0x36},
    {0x06,0x49,0x49,0x29,0x1e},
  };
  static const uint8 symbols[][5] = {
    {0,0,0,0,0}, {0,0x60,0x60,0,0}, {0,0x36,0x36,0,0}, {8,8,8,8,8},
    {0x20,0x10,0x08,0x04,0x02}, {0x02,0x04,0x08,0x10,0x20}, {0x40,0x40,0x40,0x40,0x40},
    {0x02,0x01,0x51,0x09,0x06}, {0x23,0x13,0x08,0x64,0x62}, {0,8,0x14,0x22,0x41},
    {0x41,0x22,0x14,8,0}, {0,0,0x5f,0,0}, {0,0x40,0x20,0,0}, {0,0,0x07,0,0}, {8,8,0x3e,8,8},
  };
  static const char symbol_names[] = " .:-/\\_?%<>!,'+";
  if (ch >= 'A' && ch <= 'Z') return upper[ch - 'A'];
  if (ch >= 'a' && ch <= 'z') return lower[ch - 'a'];
  if (ch >= '0' && ch <= '9') return digits[ch - '0'];
  const char *p = strchr(symbol_names, ch);
  return symbols[p ? p - symbol_names : 7];
}

const uint8 *GameMenuGlyph(unsigned char ch) { return Glyph(ch); }  // For the open-world HUD.

static const char *RowValue(const GameMenu *m, const GameMenuInfo *info, int row, char *buf, size_t size) {
  switch (m->tab) {
  case kDisplay:
    switch (row) {
    case 0: return (const char *const[]){"Off", "Soft", "Strong"}[m->scanlines];
    case 1:
      snprintf(buf, size, "%d x %d", GameMenuWidth(m) * m->scale, 224 * m->scale);
      return buf;
    case 2: return (const char *const[]){"Original", "16:9 native", "21:9 native"}[m->framing];
    case 3: {
      // Ticket 096: the applied zoom is capped to the smallest that fits this framing; say so next to
      // the chosen value ("50% (67% at 16:9)"). The Original framing never caps (its minimum is 43).
      int min_pct = SmwOwZoomMinPct(GameMenuWidth(m));
      if (m->ow_zoom < min_pct) {
        static const char *const framing_names[] = {"", "16:9", "21:9"};
        snprintf(buf, size, "%d%% (%d%% at %s)", m->ow_zoom, min_pct, framing_names[m->framing]);
      } else {
        snprintf(buf, size, "%d%%", m->ow_zoom);
      }
      return buf;
    }
    case 4: return m->hud_edges ? "Screen edges" : "Classic position";
    }
    break;
  case kControls:
    return m->edit == row ? "Press a key or button" : SDL_GetKeyName(Binding(m, row));
  case kPlay:
    switch (LookRow(m, info, row)) {
    case kLookWho: snprintf(buf, size, "P%d", m->look_player < info->looks ? m->look_player + 1 : 1); return buf;
    case kLookCharacter: return kLookCharacterNames[OwLookCharacter(Look(m, info))];
    case kLookExtra: return kExtraNames[m->extra[LookPlayer(m, info)]];
    case kLookColor: return kLookColorNames[OwLookColor(Look(m, info))];
    }
    if (row == DifficultyRow(m, info)) return (const char *const[]){"Normal", "Easy", "Hard"}[info->difficulty];
    if (row == PvpRow(m, info)) return info->pvp ? "On" : "Off";
    if (row == 0)
      return info->online ? "1x" : (const char *const[]){"50%", "100%", "200%"}[m->speed];
    if (info->online && row == 2) {
      if (info->checkpoint_age < 0)
        return "None";
      snprintf(buf, size, "%d: %d:%02d ago", m->slot % (kCoopOlderCheckpoints + 1) + 1, info->checkpoint_age / 60, info->checkpoint_age % 60);
      return buf;
    }
    if (info->local_coop && row == 1) {
      int back = m->slot % (kCoopOlderCheckpoints + 1);
      snprintf(buf, size, back ? "%d back" : "Newest", back);
      return buf;
    }
    if (!m->from_start && !info->online && row == 1) {
      snprintf(buf, size, "%d", m->slot + 1);
      return buf;
    }
    break;
  case kOnline:
    if (info->online)
      return row == 0 ? info->online_status : "";
    if (row == 0 && !m->address[0] && m->edit != 0)
#ifdef __APPLE__
      return info->found_host ? info->found_host : "Auto (searching)";
#else
      return "Auto";  // Hosts listen on every network; joining needs the address typed (no discovery here yet).
#endif
    if (row < 3)
      return row == 0 ? m->address : row == 1 ? m->port : m->campaign;
    break;
  }
  return "";
}

static const char *RowLabel(const GameMenu *m, const GameMenuInfo *info, int row) {
  static const char *const display[] = {"Scan lines", "Resolution", "Viewport", "Zoom", "HUD placement",
                                        "Toggle fullscreen"};
  static const char *const play[] = {"Game speed", "Save slot", "Save snapshot", "Load snapshot"};
  static const char *const online[] = {"Address", "Port", "Save path", "Host game", "Join game"};
  switch (m->tab) {
  case kDisplay: return display[row];
  case kControls: return kButtons[row];
  case kPlay: if (LookRow(m, info, row)) return (const char *const[]){"Player", "Character", "Color", "Extra"}[LookRow(m, info, row) - 1];
    return row == PvpRow(m, info) ? "PvP" : row == DifficultyRow(m, info) ? "Difficulty" : m->from_start && row == 1 ? "Save and quit" : info->online && row == 1 ? "Make checkpoint" :
      info->online && row == 2 ? "Go back to" : info->local_coop && row ? (const char *const[]){"Checkpoint", "Save checkpoint", "Load checkpoint"}[row - 1] : play[row];
  case kOnline: return info->online ? (row == 0 ? "Status" : "Disconnect") : online[row];
  default: return "";
  }
}

void GameMenuDraw(const GameMenu *m, const GameMenuInfo *info, uint8 *pixels,
                  int pitch, int width, int pixel_scale) {
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  Plate(&c, 4, 5, 248, 214, false);
  UiText(&c, 12, 14, info->online ? "MENU / ONLINE" : "MENU", 22, 1, Gold);
  Fill(&c, 162, 10, 84, 14, Ink);
  int pad = GamepadLast(), family = pad < 0 ? 0 : GamepadFamily(pad);
  char resume[16], select[48];
  snprintf(resume, sizeof(resume), "%s %s", pad < 0 ? "ESC /" : GamepadButtonName(family, kGamepadBtn_A), m->at_start ? "BACK" : "RESUME");
  snprintf(select, sizeof(select), "%s %s pages   %s select", GamepadButtonName(family, kGamepadBtn_L1),
           GamepadButtonName(family, kGamepadBtn_R1), GamepadButtonName(family, kGamepadBtn_B));
  UiText(&c, 168, 14, resume, 12, 1, Mint);
  for (int i = 0; i < kTabCount; i++) {
    int x = 10 + i * 48;
    Fill(&c, x, 26, 46, 14, Ink);
    if (m->tab == i) Fill(&c, x, 38, 46, 2, Gold);
    UiText(&c, x + 2, 30, kTabs[i], 7, 1, m->tab == i ? Gold : Milk);
  }
  for (int row = 0; row < RowCount(m, info); row++) {
    int y = kRowStart + row * RowPitch(m);
    bool chosen = row == m->row;
    Fill(&c, 10, y, 236, RowPitch(m) - 1, chosen ? Gold : Ink);
    y += (RowPitch(m) - 13) / 2;
    if (chosen) UiText(&c, 12, y + 3, ">", 1, 1, Ink);
    UiText(&c, 21, y + 3, RowLabel(m, info, row), 19, 1, chosen ? Ink : Milk);
    char value_buf[32];
    const char *value = RowValue(m, info, row, value_buf, sizeof(value_buf));
    int x = m->tab == kOnline && !info->online ? 84 : m->tab == kControls ? 65 : 122;
    int max_chars = (m->tab == kControls && m->edit != row ? 175 : 241) - x;
    max_chars /= 6;
    if (m->tab == kControls && m->edit != row)
      UiText(&c, 181, y + 3, GamepadButtonName(GamepadFamily(IntMax(GamepadLast(), 0)), PadBinding(m, row)), 10, 1, chosen ? Ink : Fog);
    size_t len = strlen(value);
    if (m->tab == kOnline && !info->online && m->edit == row && len > (size_t)max_chars)
      value += len - max_chars;
    UiText(&c, x, y + 3, value, max_chars, 1, chosen ? Ink : Fog);
  }
  if (m->tab == kPlay && info->looks) {
    int top = kRowStart + IntMax(0, RowCount(m, info) * RowPitch(m) - 80);
    uint32 look[24 * 40];
    SmwLookPicture(OwLookCharacter(Look(m, info)), OwLookColor(Look(m, info)), m->extra[LookPlayer(m, info)], look);
    for (int i = 0; i < 24 * 40; i++)
      if (look[i]) Fill(&c, 198 + i % 24 * 2, top + i / 24 * 2, 2, 2, look[i]);
  }
  if (m->from_start && m->tab == kOnline && !info->online) {
    UiText(&c, 17, 49, "Host or join from the start screen", 37, 1, Milk);
  } else if (m->tab == kOnline && info->online && info->host_address[0]) {
    char value[40];
    UiText(&c, 17, 90, "Friends join with this address:", 37, 1, Milk);
    UiText(&c, 17, 103, info->host_address, 15, 2, Gold);
    snprintf(value, sizeof(value), "Port %s", info->host_port);
    UiText(&c, 17, 123, value, 37, 1, Gold);
    if (info->host_tailscale[0]) {
      snprintf(value, sizeof(value), "On Tailscale: %s", info->host_tailscale);
      UiText(&c, 17, 138, value, 37, 1, Mint);
    }
    static const char *const how[2][3] = {
      {"This works in the same network. To", "play over the internet, everyone", "installs Tailscale. Then host again."},
      {"At home, use the big address. Over", "the internet, friends in your", "Tailscale network use the green one."},
    };
    for (int i = 0; i < 3; i++)
      UiText(&c, 17, 153 + 10 * i, how[info->host_tailscale[0] != 0][i], 37, 1, Fog);
    UiText(&c, 17, 183, "Untested: forward the router port.", 37, 1, Fog);
  } else if (m->tab == kAbout) {
    char value[40];
    UiText(&c, 17, 49, "Build " SMW_BUILD_VERSION, 37, 1, Milk);
    snprintf(value, sizeof(value), "Co-op protocol %u", info->protocol);
    UiText(&c, 17, 66, value, 37, 1, Fog);
  } else if (m->tab == kPlay && info->online && info->saved_frame) {
    char value[40];
    snprintf(value, sizeof(value), "Saved frame %u / turn %u", info->saved_frame, info->saved_turn);
    UiText(&c, 17, kRowStart + RowCount(m, info) * RowPitch(m) + 8, value, 37, 1, Fog);
  }
  char actions[48];
  if (g_ow.active && m->tab == kControls)
    snprintf(actions, sizeof(actions), "%s run/use   %s talk   %s place", OwPadName(0, kGamepadBtn_X),
             OwPadName(0, kGamepadBtn_B), OwPadName(0, kGamepadBtn_L2));
  bool completed = m->tab == kPlay && m->checkpoint_waiting && info->saved_frame > m->checkpoint_after;
  const char *hint = completed ? "Checkpoint saved to both players" : m->notice[0] ? m->notice : m->edit >= 0 ?
      (m->tab == kOnline ? "Enter done / Ctrl-Backspace clear" : "Esc cancel") :
      m->tab == kDisplay ? "Native view with level background" :
      g_ow.active && m->tab == kControls ? (OwInputOnPad() ? actions : "Right click use/place   R talk") :
      pad >= 0 ? select :
      m->tab == kControls ? "Keyboard and pad / Enter to change" :
      "Tab pages / Arrows / Enter select";
  UiText(&c, 14, 206, hint, 38, 1, m->notice[0] ? Gold : Fog);
}

void GameMenuDrawPauseHint(const GameMenu *m, uint8 *pixels, int pitch, int width, int pixel_scale, bool can_leave) {
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  const char *const kHints[3][2] = {{Hint(m, 5, "Start"), " to play"}, {Hint(m, 4, "Select"), " to leave level"}, {Hint(m, 8, "X"), " to open menu"}};
  // One line when Select can't leave the level; otherwise Start and Select, then X below.
  int lines = can_leave ? 2 : 1, top = 224 - 4 - lines * 10;
  Fill(&c, 0, top, 256, 224 - top, Plum);
  Fill(&c, 0, top, 256, 1, Gold);
  for (int line = 0; line < lines; line++) {
    int first = line == 0 ? 0 : 2, last = can_leave ? (line == 0 ? 1 : 2) : 2, chars = 0;
    for (int i = first; i <= last; i++)
      if (i != 1 || can_leave)
        chars += (int)(strlen(kHints[i][0]) + strlen(kHints[i][1])) + (chars ? 3 : 0);
    int x = (256 - chars * 6) / 2, y = top + 4 + line * 10;
    for (int i = first; i <= last; i++) {
      if (i == 1 && !can_leave)
        continue;
      if (x != (256 - chars * 6) / 2)
        x += 3 * 6;
      UiText(&c, x, y, kHints[i][0], 16, 1, Gold);
      x += 6 * (int)strlen(kHints[i][0]);
      UiText(&c, x, y, kHints[i][1], 32, 1, Milk);
      x += 6 * (int)strlen(kHints[i][1]);
    }
  }
}

// The online lobby: each player's place, filled as they join. The game starts by itself when all are in.
void GameMenuDrawLobby(const GameMenu *m, uint8 *pixels, int pitch, int width, int pixel_scale, const CoopLobbyInfo *lobby) {
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  int joined = 0;
  for (int p = 0; p < kOwPlayers; p++)
    joined += lobby->joined >> p & 1;
  if (m->from_start)
    Fill(&c, -c.offset, 0, width, 224, Ink);
  int places = lobby->open ? 0 : lobby->players;
  bool tell = lobby->host && lobby->address[0];
  int h = 52 + 12 * places + 14 * tell, top = (224 - h) / 2;
  if (m->from_start) {
    Plate(&c, 24, top, 208, h, false);
  } else {
    Fill(&c, 24, top, 208, h, 0xf0111c2b);
    Fill(&c, 24, top, 208, 1, 0xffffcc73);
    Fill(&c, 24, top + h - 1, 208, 1, 0xffffcc73);
  }
  const char *title = lobby->host ? "HOSTING ONLINE GAME" : "ONLINE GAME";
  UiText(&c, 128 - 3 * (int)strlen(title), top + 8, title, 32, 1, 0xffffcc73);
  char line[40];
  if (lobby->open)
    snprintf(line, sizeof(line), "JOINING...");
  else if (lobby->starting)
    snprintf(line, sizeof(line), "STARTING...");
  else
    snprintf(line, sizeof(line), "WAITING FOR PLAYERS %d/%d", joined, lobby->players);
  UiText(&c, 128 - 3 * (int)strlen(line), top + 20, line, 40, 1, 0xfff3ebd9);
  for (int p = 0; p < places; p++) {
    int y = top + 36 + 12 * p;
    bool in = lobby->joined >> p & 1;
    snprintf(line, sizeof(line), "P%d %s", p + 1, lobby->names[p]);
    UiText(&c, 40, y, line, 20, 1, in ? 0xfff3ebd9 : 0xff7d8590);
    const char *state = !in ? "WAITING" : p == lobby->local_player ? "YOU" : "READY";
    UiText(&c, 216 - 6 * (int)strlen(state), y, state, 10, 1, p == lobby->local_player ? 0xffffcc73 : in ? 0xff8fd18a : 0xff7d8590);
  }
  if (tell) {
    snprintf(line, sizeof(line), "YOUR IP %s  PORT %s", lobby->address, lobby->port);
    UiText(&c, 128 - 3 * (int)strlen(line), top + h - 28, line, 40, 1, 0xffffcc73);
  }
  static const char kLeave[] = " TO LEAVE";
  const char *leave = !m->from_start ? Hint(m, 7, "B") : GamepadLast() < 0 ? "ESC" :
      GamepadButtonName(GamepadFamily(GamepadLast()), kGamepadBtn_A);
  int x = 128 - 3 * (int)(strlen(leave) + strlen(kLeave));
  UiText(&c, x, top + h - 12, leave, 10, 1, 0xffffcc73);
  UiText(&c, x + 6 * (int)strlen(leave), top + h - 12, kLeave, 20, 1, 0xff7d8590);
}

void GameMenuDrawNotice(uint8 *pixels, int pitch, int width, int pixel_scale, const char *text) {
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  int w = 6 * (int)strlen(text);
  Fill(&c, 128 - w / 2 - 6, 44, w + 12, 13, 0xe0111c2b);
  UiText(&c, 128 - w / 2, 47, text, 40, 1, 0xffffcc73);
}

void GameMenuDrawJoinHint(const GameMenu *m, uint8 *pixels, int pitch, int width, int pixel_scale, const char *host) {
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  char text[48];
  snprintf(text, sizeof(text), " to join %.32s", host);
  const char *join = Hint(m, 8, "X");
  int top = 224 - 14, x = (256 - 6 * (int)(strlen(join) + strlen(text))) / 2;
  Fill(&c, 0, top, 256, 14, 0xff111c2b);
  Fill(&c, 0, top, 256, 1, 0xffffcc73);
  UiText(&c, x, top + 4, join, 10, 1, 0xffffcc73);
  UiText(&c, x + 6 * (int)strlen(join), top + 4, text, 42, 1, 0xfff3ebd9);
}
