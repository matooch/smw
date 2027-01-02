// Frontend only. No UI state travels in a checkpoint or a gameplay hash.
#include "start_screen.h"
#include "config.h"
#include "ow_worlds.h"
#include "ow_world.h"
#include "ow_input.h"
#include "ui_canvas.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

StartScreen g_start;
enum Page { Home, Worlds, New, Actions, Rename, Delete, Join, Password };
static enum Page page;
static OwWorldInfo *worlds;
static int count, selected, row, key, pad = -1;
static bool lower;  // Cell 29 types lowercase letters while it is on.
static char name[27], seed[128], draft[128], *field;
static char player[27];  // What this machine is called online.
static const char *notice;
static const char *const modes[] = {"NORMAL", "EASY", "HARD"};
static const char *const titles[] = {"SUPER MARIO BIOME", "WORLDS", "NEW WORLD", "WORLD", "RENAME", "MOVE TO TRASH?", "JOIN A FRIEND", "PASSWORD"};
static const char letters[] = "ABCDEFGHIJ" "KLMNOPQRST" "UVWXYZ.-_ " "0123456789";

static void Page(enum Page next) {
  page = next;
  row = 0;
  notice = NULL;
}

void StartShow(const char *message) {
  g_start.visible = true;
  g_start.players = 1;
  g_start.joining = false;
  free(worlds);
  count = OwListWorlds(&worlds);
  Page(Home);
  notice = count < 0 ? "CANNOT READ SAVES" : message;
  if (count < 0) count = 0;
}

static int Rows(void) {
  switch (page) {
  case Home: return count ? 6 : 5;
  case Worlds: return count;
  case New: return 9;
  case Actions: return 7;
  case Rename: case Delete: return 2;
  case Password: return 0;
  case Join: return 4;
  }
  return 0;
}

static int Pitch(void) { return page == New ? 11 : page == Actions ? 14 : 18; }
static int VisibleRows(void) { return page == New ? 9 : page == Actions ? 7 : 6; }
static void CycleSize(int direction) {
  g_start.world_size = kOwSmall + (g_start.world_size - kOwSmall + 3 + direction) % 3;
}

static bool PlayerRow(int i) {
  return (page == New && i == 3) || (page == Actions && i == 1);
}

static bool PasswordRow(int i) {
  return (page == New && i == 8) || (page == Actions && i == 6);
}

static const char dots[] = "................................";

static void Label(char *buf, int i, const GameMenu *menu) {
  static const char *const home[] = {"CONTINUE", "WORLDS", "NEW WORLD", "JOIN A FRIEND", "SETTINGS", "QUIT"};
  static const char *const actions[] = {"PLAY", "", "HOST ONLINE", "", "RENAME", "DELETE"};
  if (PasswordRow(i)) {
    snprintf(buf, 64, "PASSWORD  %.24s", *menu->password ? dots + 32 - strlen(menu->password) : "NONE");
    return;
  }
  if (PlayerRow(i)) {
    snprintf(buf, 64, "PLAYERS    < %d >", g_start.players);
    return;
  }
  switch (page) {
  case Password: break;
  case Home: strcpy(buf, home[i + !count]); break;
  case Worlds: strcpy(buf, worlds[i].name); break;
  case Actions:
    if (i == 3) snprintf(buf, 64, "DIFFICULTY   %s", modes[g_start.difficulty]);
    else strcpy(buf, actions[i]);
    break;
  case Delete: strcpy(buf, i ? "MOVE TO TRASH" : "KEEP WORLD"); break;
  case Join:
    if (!i) snprintf(buf, 64, "ADDRESS  %.24s", *menu->address ? menu->address : "AUTO");
    else if (i == 1) snprintf(buf, 64, "PORT     %s", menu->port);
    else if (i == 2) snprintf(buf, 64, "NAME     %s", player);
    else strcpy(buf, "JOIN");
    break;
  case Rename:
  case New:
    if (!i) snprintf(buf, 64, "NAME  %s", *name ? name : "AUTO");
    else if (page == Rename) strcpy(buf, "SAVE NAME");
    else if (i == 1) snprintf(buf, 64, "SEED  %.26s", *seed ? seed : "RANDOM");
    else if (i == 2) snprintf(buf, 64, "DIFFICULTY   %s", modes[g_start.difficulty]);
    else if (i == 4) {
      static const char *const sizes[] = {"SMALL", "MEDIUM", "LARGE"};
      snprintf(buf, 64, "WORLD SIZE  < %s >  %dX%d", sizes[g_start.world_size - kOwSmall],
               OwWorldWidth(g_start.world_size), kOwWorldRows);
    } else if (i == 5) strcpy(buf, g_start.slopes ? "GROUND  < SLOPES >" : "GROUND  < STEPS >");
    else strcpy(buf, i == 6 ? "CREATE AND PLAY" : "CREATE AND HOST ONLINE");
    break;
  }
}

static void Button(Canvas *c, int x, int y, int w, const char *s, bool active, bool danger) {
  Fill(c, x, y, w, w > 100 && (page == New || page == Actions) ? Pitch() : 16, active ? Gold : Ink);
  int ty = y + (w > 100 && page == New ? 2 : 4);
  if (active && w > 100) UiText(c, x + 3, ty, ">", 1, 1, Ink);
  int left = w > 100 ? 14 : (w - 6 * (int)strlen(s)) / 2;
  UiText(c, x + left, ty, s, (w - left) / 6, 1, active ? Ink : danger ? Rose : Milk);
}

static const char *const commands[] = {"SPACE", "ERASE", "DONE"};
void StartDraw(uint8 *pixels, int pitch, int width, int scale, const GameMenu *menu, const char *found) {
  Canvas c = {pixels, pitch, scale, (width - 256) / 2, 0, 0};
  Fill(&c, -c.offset, 0, width, 224, Ink);
  Plate(&c, 8, 10, 240, 204, false);
  char buf[64];
  UiText(&c, 19, 20, titles[page], 17, 2, Gold);
  Fill(&c, 19, 40, 218, 1, Rim);
  Fill(&c, 19, 187, 218, 1, Rim);
  if (field) {
    int len = (int)strlen(draft);
    bool secret = field == menu->password || field == g_start.answer;
    UiText(&c, 20, 49, secret ? dots + 32 - len : draft + IntMax(0, len - 34), 34, 1, Milk);
    if (secret) UiText(&c, 20, 175, notice ? notice : "EMPTY FOR NO PASSWORD", 36, 1, notice ? Rose : Mint);
    Fill(&c, 21 + 6 * IntMin(34, len), 56, 5, 1, Mint);
    for (int i = 0; i < 40; i++) {
      char ch[3] = {0};
      if (i == 29) strcpy(ch, "Aa");  // The switch between capitals and small letters.
      else ch[0] = lower ? (char)SDL_tolower((unsigned char)letters[i]) : letters[i];
      Button(&c, 19 + i % 10 * 22, 68 + i / 10 * 20, 20, ch, key == i, false);
    }
    for (int i = 0; i < 3; i++)
      Button(&c, 19 + 74 * i, 153, 70, commands[i], key == i + 40, false);
  } else {
    int first = row / VisibleRows() * VisibleRows();
    if (page == Worlds) {
      snprintf(buf, sizeof(buf), "%d / %d", row + 1, count);
      UiText(&c, 233 - 6 * (int)strlen(buf), 26, buf, 18, 1, Mint);
    }
    for (int i = first; i < Rows() && i < first + VisibleRows(); i++) {
      Label(buf, i, menu);
      bool danger = (page == Delete && i) || (page == Actions && i == 5);
      if ((page == Worlds || (page == Home && count && !i)) && worlds[i].problem) {
        strcat(buf, "  X");
        danger = true;
      }
      Button(&c, 19, 48 + (i - first) * Pitch(), 218, buf, row == i, danger);
    }
    const char *reason = notice;
    buf[0] = 0;
    if (page == New || page == Actions) {
      int pads[4];
      bool ready = OwInputDevices(g_start.players, pads);
      for (int p = 0; p < g_start.players; p++) {
        static const char *const family[] = {"XBOX", "SWITCH", "PS5", "PS4"};
        int pad_id = pads[p];
        if (pad_id >= 0)
          snprintf(buf, sizeof(buf), "P%d PAD %d %s", p + 1, pad_id + 1, family[GamepadFamily(pad_id)]);
        else snprintf(buf, sizeof(buf), "P%d %s", p + 1, pad_id == kOwKeyboard ? "MOUSE / KEYS" : "NO PAD");
        UiText(&c, 20 + 110 * (p % 2), 158 + 9 * (p / 2), buf, 18, 1, pad_id == kOwMissingPad ? Rose : Milk);
      }
      static const char *const costs[] = {"YOU LEAVE YOUR PACK WHERE YOU FALL", "DEATH COSTS A FEW COINS", "YOU LEAVE EVERYTHING, FOR ONE DAY"};
      UiText(&c, 20, 149, costs[g_start.difficulty], 36, 1, Milk);
      if (!ready && !reason) reason = "CONNECT MORE CONTROLLERS TO PLAY";
      if (page == Actions) strcpy(buf, worlds[selected].name);
      else strcpy(buf, "LEAVE SEED EMPTY FOR RANDOM");
    } else if (page == Worlds || (page == Home && count && !row)) {
      OwWorldInfo *w = worlds + row;
      if (page == Home) UiText(&c, 20, 158, w->name, 26, 1, Milk);
      if (w->problem) {
        if (!reason) reason = w->problem;
      } else if (w->width) {
        snprintf(buf, sizeof(buf), "DAY %u  %s  %d WIDE  KEYS %u/7", w->day, modes[w->difficulty], w->width, w->keys);
      } else snprintf(buf, sizeof(buf), "DAY %u   %s   KEYS %u/7", w->day, modes[w->difficulty], w->keys);
    } else if (page == Delete) {
      UiText(&c, 20, 158, worlds[selected].name, 26, 1, Milk);
      snprintf(buf, sizeof(buf), "SEED %" PRIu64, worlds[selected].seed);
    } else if (page == Join) {
      snprintf(buf, sizeof(buf), "%.35s", found ? found : "TYPE ADDRESS OR USE AUTO");
    }
    UiText(&c, 20, page == New || page == Actions ? 178 : 172, reason ? reason : buf, 36, 1, reason ? Rose : Mint);
  }
  int family = GamepadFamily(IntMax(pad, 0));
  snprintf(buf, sizeof(buf), "%s %s", pad < 0 ? "ENTER" : GamepadButtonName(family, kGamepadBtn_B), field && pad < 0 ? "DONE" : "SELECT");
  UiText(&c, 20, 196, buf, 16, 1, Mint);
  if (field || page != Home) {
    snprintf(buf, sizeof(buf), "%s BACK", pad < 0 ? "ESC" : GamepadButtonName(family, kGamepadBtn_A));
    UiText(&c, 180, 196, buf, 10, 1, Mint);
  }
}

static void Edit(char *s) {
  field = s;
  strcpy(draft, s);
  key = 0;
  lower = false;
  SDL_StartTextInput();
}

void StartAskPassword(const char *reason) {
  Page(Password);
  g_start.visible = true;
  g_start.answer[0] = 0;
  notice = reason;
  Edit(g_start.answer);
}

static void Append(char ch, GameMenu *m) {
  size_t len = strlen(draft);
  if (ch < 32 || ch > 126) return;
  if ((field == name || field == player) && (len >= sizeof(name) - 1 || (!SDL_isalpha(ch) && !strchr(letters, ch)))) return;
  if ((field == m->password || field == g_start.answer) && len >= 32) return;
  if (field == m->port && (len >= 5 || !SDL_isdigit(ch))) return;
  if (len + 1 < sizeof(draft)) draft[len] = ch, draft[len + 1] = 0;
}

static StartAction Launch(StartAction action) {
  OwWorldInfo w;
  if (!OwInspectWorld(worlds[selected].seed, &w) || w.problem) {
    notice = w.problem ? w.problem : "WORLD UNAVAILABLE";
    return StartNone;
  }
  g_start.seed = w.seed;  // The difficulty is what the page shows (ticket 223).
  return action;
}

static StartAction Choose(GameMenu *m) {
  int pads[4];
  // The device line already explains what is missing. Check before creating a save.
  if (((page == New && row == 6) || (page == Actions && !row)) && !OwInputDevices(g_start.players, pads))
    return StartNone;
  if (PasswordRow(row)) {
    Edit(m->password);
    return StartNone;
  }
  switch (page) {
  case Password: break;
  case Home:
    switch (row + !count) {
    case 0:
      selected = 0;
      if (worlds[0].problem) notice = worlds[0].problem;
      else Page(Actions), g_start.difficulty = worlds[0].difficulty;
      break;
    case 1:
      if (!count) notice = "NO WORLDS YET";
      else Page(Worlds);
      break;
    case 2:
      *name = *seed = 0;
      g_start.difficulty = 0;
      g_start.world_size = kOwSmall;
      g_start.slopes = false;
      Page(New);
      break;
    case 3: snprintf(player, sizeof(player), "%s", CoopOwnName()), Page(Join); break;
    case 4: return StartSettings;
    case 5: return StartQuit;
    }
    break;
  case Worlds:
    if (worlds[row].problem) {
      notice = worlds[row].problem;
    } else {
      selected = row;
      Page(Actions);
      g_start.difficulty = worlds[selected].difficulty;
    }
    break;
  case Actions:
    if (!row || row == 2) return Launch(row ? StartHost : StartPlay);
    if (row == 3) g_start.difficulty = (g_start.difficulty + 1) % 3;
    else if (worlds[selected].legacy) notice = "PLAY ONCE TO UPGRADE FIRST";
    else if (row == 4) strcpy(name, worlds[selected].name), Page(Rename);
    else Page(Delete);
    break;
  case Delete:
    if (!row) Page(Actions);
    else if (OwTrashWorld(worlds[selected].seed)) StartShow("MOVED TO TRASH");
    else notice = "CANNOT MOVE WORLD";
    break;
  case Rename:
    if (!row) Edit(name);
    else if (OwNameWorld(worlds[selected].seed, name)) StartShow(NULL);
    else notice = "CANNOT SAVE NAME";
    break;
  case New:
    if (!row) Edit(name);
    else if (row == 1) Edit(seed);
    else if (row == 2) g_start.difficulty = (g_start.difficulty + 1) % 3;
    else {
      if (*seed) g_start.seed = OwTextSeed(seed);
      else {
        FILE *f = fopen("/dev/urandom", "rb");
        bool ok = f && fread(&g_start.seed, sizeof(g_start.seed), 1, f) == 1;
        if (f) fclose(f);
        // Windows has no such file. A world's seed is no secret: the clocks will do.
        if (!ok) g_start.seed = ((uint64_t)time(NULL) << 32 ^ SDL_GetPerformanceCounter()) * UINT64_C(0x9e3779b97f4a7c15);
      }
      notice = OwCreateWorld(g_start.seed, name);
      if (!notice) return row == 7 ? StartCreateHost : StartCreate;
    }
    break;
  case Join:
    if (!row) Edit(m->address);
    else if (row == 1) Edit(m->port);
    else if (row == 2) Edit(player);
    else if (!CoopSetOwnName(player)) notice = "CANNOT SAVE YOUR NAME";
    else if (!atoi(m->port) || atoi(m->port) > 65535) notice = "INVALID PORT";
    else return StartJoin;
    break;
  }
  return StartNone;
}

StartAction StartEvent(const SDL_Event *e, int x, int y, GameMenu *m) {
  SDL_Keycode k = SDLK_UNKNOWN;
  if (e->type == SDL_KEYDOWN) {
    k = e->key.keysym.sym;
    if (e->key.repeat && k != SDLK_BACKSPACE) return StartNone;
    pad = -1;
  } else if (e->type == SDL_CONTROLLERBUTTONDOWN) {
    pad = IntMax(0, GamepadLast());
    switch (e->cbutton.button) {
    case SDL_CONTROLLER_BUTTON_B: k = SDLK_RETURN; break;  // By position, as in the game menu.
    case SDL_CONTROLLER_BUTTON_A: k = SDLK_ESCAPE; break;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: k = SDLK_PAGEUP; break;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: k = SDLK_PAGEDOWN; break;
    case SDL_CONTROLLER_BUTTON_DPAD_UP: k = SDLK_UP; break;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: k = SDLK_DOWN; break;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: k = SDLK_LEFT; break;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: k = SDLK_RIGHT; break;
    }
  } else if (e->type == SDL_CONTROLLERAXISMOTION && e->caxis.axis <= 1) {
    static int held[2];
    int axis = e->caxis.axis, dir = (e->caxis.value > 18000) - (e->caxis.value < -18000);
    if (held[axis] == dir) return StartNone;
    held[axis] = dir;
    if (!dir) return StartNone;
    pad = IntMax(0, GamepadLast());
    k = axis ? (dir > 0 ? SDLK_DOWN : SDLK_UP) : (dir > 0 ? SDLK_RIGHT : SDLK_LEFT);
  } else if (e->type == SDL_MOUSEWHEEL && e->wheel.y) {
    k = e->wheel.y > 0 ? SDLK_UP : SDLK_DOWN;
  } else if (e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEMOTION) {
    bool click = e->type == SDL_MOUSEBUTTONDOWN;
    if (!click && abs(e->motion.xrel) + abs(e->motion.yrel) < 3) return StartNone;
    pad = -1;
    if (click && (e->button.button == SDL_BUTTON_RIGHT || (x >= 174 && x < 240 && y >= 189 && y < 211)))
      k = SDLK_ESCAPE;
    else if (!click || e->button.button == SDL_BUTTON_LEFT) {
      if (x < 19 || x >= 237) return StartNone;
      if (field) {
        if (y >= 68 && y < 148) key = (y - 68) / 20 * 10 + (x - 19) / 22;
        else if (y >= 153 && y < 169) key = 40 + (x - 19) / 74;
        else return StartNone;
      } else {
        int i = row / VisibleRows() * VisibleRows() + (y - 48) / Pitch();
        if (y < 48 || y >= 48 + VisibleRows() * Pitch() || i >= Rows()) return StartNone;
        if (row != i && (click || page != Home)) notice = NULL;
        row = i;
      }
      if (click) k = SDLK_RETURN;
    }
  }
  int dy = (k == SDLK_DOWN) - (k == SDLK_UP), dx = (k == SDLK_RIGHT) - (k == SDLK_LEFT);
  bool ok = k == SDLK_RETURN || k == SDLK_KP_ENTER;
  if (field) {
    if (e->type == SDL_TEXTINPUT) {
      // Keep UTF-8 seed bytes intact even for characters absent from the pixel font.
      if (field == seed) {
        if (strlen(draft) + strlen(e->text.text) < sizeof(draft)) strcat(draft, e->text.text);
      } else {
        for (const char *p = e->text.text; *p; p++) Append(*p, m);
      }
    }
    if (dy) {
      int line = ((key < 40 ? key / 10 : 4) + dy + 5) % 5;
      int col = key < 40 ? key % 10 : (key - 40) * 4;
      key = line == 4 ? 40 + col / 4 : line * 10 + col;
    }
    if (dx) key = (key + dx + 43) % 43;
    if (k == SDLK_ESCAPE || (ok && (key == 42 || e->type == SDL_KEYDOWN))) {
      if (ok && field == m->password) GameMenuSavePassword(m, draft);
      else if (ok) strcpy(field, draft);
      memset(draft, 0, sizeof(draft));
      SDL_StopTextInput();
      field = NULL;
      if (page == Password) {
        g_start.visible = false;
        notice = NULL;
        return ok ? StartRetry : StartCancel;
      }
    } else if (k == SDLK_BACKSPACE || (ok && key == 41)) {
      size_t n = strlen(draft);
      if (n) {
        do { n--; } while (n && (draft[n] & 0xc0) == 0x80);
        draft[n] = 0;
      }
    } else if (ok) {
      if (key == 29) lower = !lower;
      else Append(key == 40 ? ' ' : lower ? (char)SDL_tolower((unsigned char)letters[key]) : letters[key], m);
    }
  } else if (k == SDLK_ESCAPE) {
    if (page == Actions) Page(Worlds), row = selected;
    else if (page == Rename || page == Delete) Page(Actions);
    else Page(Home);
  } else if (page == Worlds && (k == SDLK_PAGEUP || k == SDLK_PAGEDOWN || dx)) {
    int step = k == SDLK_PAGEUP || dx < 0 ? -6 : 6;
    row = IntMax(0, IntMin(count - 1, row + step));
    notice = NULL;
  } else if (dy || k == SDLK_w || k == SDLK_s) {
    row = (row + Rows() + (dy ? dy : k == SDLK_s ? 1 : -1)) % Rows();
    notice = NULL;
  } else if (page == New && (row == 4 || row == 5) && (dx || ok || k == SDLK_SPACE)) {
    if (row == 4) CycleSize(dx ? dx : 1);
    else g_start.slopes = !g_start.slopes;
    notice = NULL;
  } else if (PlayerRow(row) && (dx || ok || k == SDLK_SPACE)) {
    g_start.players = (g_start.players + 3 + (dx ? dx : 1)) % 4 + 1;
    notice = NULL;
  } else if (dx && ((page == New && row == 2) || (page == Actions && row == 3))) {
    g_start.difficulty = (g_start.difficulty + 3 + dx) % 3;
  } else if (ok || k == SDLK_SPACE) {
    notice = NULL;
    return Choose(m);
  }
  return StartNone;
}
