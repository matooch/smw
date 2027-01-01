#include "ow_input.h"
#include "ow_mode.h"
#include "ow_aim.h"
#include "ow_edit.h"
#include "ow_level.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ow_hud.h"
#include "ow_belt.h"
#include "ow_emote.h"
#include "ow_zones.h"
#include "common_rtl.h"
#include "smw_rtl.h"
#include "variables.h"
#include "config.h"

// Buttons are kept as scripted pads are written: SNES bits 0-11, kOwAct* from bit 12 (ow_pad.h).
enum {
  kJump = 0x1, kRun = 0x2, kUp = 0x10, kDown = 0x20, kLeft = 0x40, kRight = 0x80, kDirs = 0xf0, kSpin = 0x100,
  kDrop = kOwActDrop << 12, kZoom = 1 << 24, kNextSlot = 1 << 25, kPrevSlot = 1 << 26, kRunToggle = 1 << 27,
};

enum { kWheelShut, kWheelOpen, kWheelLeft };  // Left: the stick is still out, and must not move the selector.

typedef struct Device {
  uint32_t held, tap;  // tap: pressed since the last frame, so a press shorter than a frame still counts.
  int steps;           // Hotbar steps to the right, or rows down on a screen.
  int tabs;            // Tabs to the right on the inventory screen.
  uint8_t slot, cell;
  uint8_t dirs;        // Left stick.
  bool run;            // Left stick click.
  int rx, ry;
  OwSelector at;       // The selector; every player's starts in front of them.
  bool right;          // Its player faces right, as of the last frame.
  uint8_t wheel, toward, emote;  // The wheel of emotes: kWheel*, where the stick points, and what was picked.
  uint32_t yes, back;  // What the right and the bottom button did when they went down: a screen gives them other jobs.
} Device;

static Device g_keys, g_pads[kMaxLocalPlayers] = {{.at.ahead = 1}, {.at.ahead = 1}, {.at.ahead = 1}, {.at.ahead = 1}};
static int g_mouse_x, g_mouse_y;
static bool g_mouse;        // The mouse was used last; false after its player used a controller.
static bool g_zoom, g_map[kMaxLocalPlayers];
static int g_drag_x, g_drag_y;

static bool g_pack[kMaxLocalPlayers], crafting, dragging, release_pending;
static int drag_x, drag_y, drop_cell, hover;
int OwInputHover(void) { return g_mouse && !OwInputOnPad() ? hover : 0; }

void OwInputExtent(OwPad *pad) {
  int half = g_ow_online_crop.w ? g_ow_online_crop.h * 128 : 112 * 256 + SmwLocalCoopZoomQ8();
  int w = (OwHudWidth() * half + 224 * 256 - 1) / (224 * 256);
  pad->half_lo = w;
  pad->half_hi = w >> 8;
  pad->half_height = (half + 255) / 256;
}

static bool g_on_pad;       // Player 1 used a controller last: prompts name its buttons.
static bool g_screen[kMaxLocalPlayers];  // Local player has a screen open, as of the last frame.

// Send the highlighted pack cell on close. Hover itself is local and never read by simulation.
static void PackFocus(void) {
  int cell = OwInputHover();
  if (g_pack[0] && !g_map[0] && !crafting && cell && cell <= kOwSlots) g_keys.cell = cell;
}

bool OwInputBack(void) {
  if (!g_screen[0]) return false;
  PackFocus();
  g_keys.tap |= kSpin;
  return true;
}
static bool g_row_gap;      // A frame without a direction between two wheel rows, so each is a new press.
static int g_players = 1, g_last_pad;
static int g_seat[kMaxLocalPlayers];  // The player each local one is in the game.

static const struct { SDL_Keycode key; uint32_t bit; } kKeys[] = {
  {SDLK_m, kPadMap}, {SDLK_UP, kUp}, {SDLK_DOWN, kDown}, {SDLK_LEFT, kLeft}, {SDLK_RIGHT, kRight},
  {SDLK_w, kUp}, {SDLK_s, kDown}, {SDLK_a, kLeft}, {SDLK_d, kRight}, {SDLK_SPACE, kJump},
  {SDLK_LSHIFT, kRun}, {SDLK_RSHIFT, kRun}, {SDLK_r, kSpin}, {SDLK_f, kPadPower},
  {SDLK_e, kPadInv}, {SDLK_c, kPadCraft}, {SDLK_q, kDrop}, {SDLK_z, kZoom}, {SDLK_v, kPadPlace},
};

// Buttons go by position, as on a Nintendo pad whatever the controller's own letters: kGamepadBtn_A bottom, B right, X left, Y top.
static const uint32_t kPadBits[kGamepadBtn_Count] = {
  [kGamepadBtn_DpadRight] = kPadMap, [kGamepadBtn_A] = kJump, [kGamepadBtn_B] = kSpin, [kGamepadBtn_X] = kRun, [kGamepadBtn_Y] = kPadInv,
  [kGamepadBtn_L3] = kRunToggle, [kGamepadBtn_R3] = kPadPower, [kGamepadBtn_L1] = kPrevSlot, [kGamepadBtn_R1] = kNextSlot,
  [kGamepadBtn_L2] = kPadPlace, [kGamepadBtn_R2] = kPadBreak, [kGamepadBtn_DpadUp] = kZoom, [kGamepadBtn_DpadDown] = kDrop,
};

static void Press(Device *d, uint32_t bit, bool pressed) {
  if (!pressed) {
    d->held &= ~bit;
    return;
  }
  if (d->held & bit)
    return;  // Key repeat.
  d->held |= bit;
  d->tap |= bit;
  g_zoom |= (bit & kZoom) != 0;
  d->run ^= (bit & kRunToggle) != 0;
  d->steps += ((bit & kNextSlot) != 0) - ((bit & kPrevSlot) != 0);
}

bool OwInputKey(SDL_Keycode key, int mod, bool pressed) {
  if (pressed && (mod & (KMOD_CTRL | KMOD_ALT | KMOD_GUI)))
    return false;  // The window and debug keys.
  if (pressed && (key == SDLK_e || key == SDLK_r)) PackFocus();
  if (pressed) g_on_pad = false, hover = 0;
  if (g_pack[0] && (key == SDLK_PAGEUP || key == SDLK_PAGEDOWN || key == SDLK_x || key == SDLK_RETURN)) {
    if (pressed) g_keys.cell = key == SDLK_x ? kPackSplit : key == SDLK_RETURN ? kPackMove :
                               key == SDLK_PAGEUP ? kPackPrev : kPackNext;
    return true;
  }
  if (key == SDLK_x) {
    if (pressed && !g_screen[0]) g_keys.cell = kPackInteract;
    return true;
  }
  if (pressed && key == SDLK_v) g_mouse = false;  // Place by proximity without a pointer.
  if (key == SDLK_TAB && g_screen[0]) {
    g_keys.tabs += pressed ? mod & KMOD_SHIFT ? -1 : 1 : 0;
    return true;
  }
  if (key == SDLK_g) {
    g_keys.wheel = pressed && !g_screen[0] ? kWheelOpen : kWheelShut;
    return true;
  }
  if (pressed && g_keys.wheel && key >= SDLK_1 && key <= SDLK_8) {
    OwInputEmote(key - SDLK_1 + 1);
    g_keys.wheel = kWheelShut;
    return true;
  }
  if (key >= SDLK_1 && key <= SDLK_8) {
    if (g_pack[0]) return true;
    if (pressed)
      g_keys.slot = key - SDLK_1 + 1;
    return true;
  }
  for (size_t i = 0; i < sizeof(kKeys) / sizeof(kKeys[0]); i++)
    if (kKeys[i].key == key) {
      Press(&g_keys, kKeys[i].bit, pressed);
      return true;
    }
  return false;
}

static int LocalSlot(int player) {  // The slot of a player in the zone on screen, or -1.
  for (int s = 0; s < OwZoneSlots() && s < kOwPlayers; s++)
    if (OwZonePlayer(s) == player)
      return s;
  return -1;
}

void OwInputMouseLeave(void) {
  hover = 0;
  if (g_mouse) g_keys.held &= ~(kPadBreak | kPadPlace);
  dragging = g_mouse = false;
  g_drag_x = g_drag_y = 0;
}

void OwInputMouse(const SDL_Event *event, int x, int y) {
  if (event->type == SDL_MOUSEMOTION && g_on_pad && abs(x - g_mouse_x) <= 3 && abs(y - g_mouse_y) <= 3)
    return;
  if (event->type != SDL_MOUSEBUTTONUP) g_on_pad = false;
  if (event->type == SDL_MOUSEWHEEL) {
    static float turned;
    static uint32_t last;
#if SDL_VERSION_ATLEAST(2, 0, 18)
    hover = 0;
    float y_step = event->wheel.preciseY;
#else
    float y_step = event->wheel.y;
#endif
    g_keys.steps -= OwWheelStep(&turned, &last, SDL_GetTicks(), y_step);
    return;
  }
  if (g_screen[0] && !g_pack[0] && event->type == SDL_MOUSEMOTION)
    hover = OwHudCell(x, y);
  if (g_pack[0]) {
    int cell = OwHudCell(x, y);
    if (event->type == SDL_MOUSEMOTION) {
      if (abs(x - g_mouse_x) > 3 || abs(y - g_mouse_y) > 3 || g_mouse) hover = cell;
    } else if (event->type == SDL_MOUSEBUTTONDOWN) {
      hover = cell;
      if (event->button.button == SDL_BUTTON_LEFT) {
        dragging = !g_map[0] && !crafting && cell > 0 && cell <= kOwSlots + kOwGearCells;
        drag_x = x;
        drag_y = y;
        g_keys.cell = cell;
        if (cell) g_keys.slot = kPackClick;
        else if (!g_map[0] && !crafting) g_keys.slot = kPackRelease;
      } else if (event->button.button == SDL_BUTTON_RIGHT) {
        g_keys.cell = cell && cell <= kOwSlots + kOwGearCells && !g_map[0] && !crafting ? cell : kPackCancel;
        g_keys.slot = kPackRight;
        return;
      }
    } else if (event->type == SDL_MOUSEBUTTONUP && event->button.button == SDL_BUTTON_LEFT) {
      if (dragging && (abs(x - drag_x) > 3 || abs(y - drag_y) > 3)) {
        drop_cell = cell;
        release_pending = true;
      }
      dragging = false;
    }
  }
  g_mouse = true;
  if (event->type == SDL_MOUSEBUTTONDOWN && event->button.button == SDL_BUTTON_LEFT)
    g_drag_x = g_drag_y = 0;
  if (g_map[0] && (g_keys.held & kPadBreak)) {
    g_drag_x += g_mouse_x - x;
    g_drag_y += g_mouse_y - y;
  }
  g_mouse_x = x;
  g_mouse_y = y;
  if (event->type != SDL_MOUSEBUTTONDOWN && event->type != SDL_MOUSEBUTTONUP)
    return;
  uint32_t bit = event->button.button == SDL_BUTTON_LEFT ? kPadBreak : event->button.button == SDL_BUTTON_RIGHT ? kPadPlace : 0;
  bool pressed = event->type == SDL_MOUSEBUTTONDOWN;
  if (pressed && !g_screen[0] && bit) {
    int click = OwHudClick(x, y);
    if (click) {
      if (bit == kPadBreak) {
        if (click >= kPadSlot) g_keys.slot = click / kPadSlot;
        else g_keys.tap |= click;
      }
      return;  // No world action from a field control.
    }
  }
  if (g_pack[0] && pressed && (!g_map[0] || g_keys.cell)) return;
  if (pressed && bit == kPadBreak)  // The row under this click; a list may scroll before the button is up.
    g_keys.cell = OwHudCell(x, y);
  Press(&g_keys, bit, pressed);
}

static int assigned[4];

bool OwInputDevices(int players, int pads[4]) {
  unsigned connected = 0;
  for (int i = 0; i < kMaxLocalPlayers; i++) connected |= (unsigned)GamepadConnected(i) << i;
  return OwPadSeats(players, connected, pads);
}

void OwInputStart(int players) {
  g_players = players;
  OwInputDevices(players, assigned);
  g_on_pad = assigned[0] >= 0 && (players > 1 || GamepadLast() >= 0);
  g_last_pad = g_on_pad ? assigned[0] : 0;
  OwInputMouseLeave();
  memset(g_screen, 0, sizeof(g_screen));
  memset(g_pack, 0, sizeof(g_pack));
  memset(g_map, 0, sizeof(g_map));
}

static int PadPlayer(int pad) {
  if (g_players == 1) return pad == assigned[0] ? 0 : pad;
  for (int p = 0; p < g_players; p++)
    if (assigned[p] == pad) return p;
  return kMaxLocalPlayers;
}

bool OwInputWaiting(int player) {
  return g_players > 1 && player < g_players && assigned[player] == kOwWaitingPad;
}

void OwInputDisconnect(int pad) {
  int p = PadPlayer(pad);
  g_pads[pad] = (Device){.at.ahead = 1};
  if (g_players > 1 && p < g_players) assigned[p] = kOwWaitingPad;
}

void OwInputConnect(int pad) {
  if (g_players == 1) {
    assigned[0] = pad;
    return;
  }
  for (int p = 0; p < g_players; p++)
    if (assigned[p] == kOwWaitingPad || assigned[p] == kOwMissingPad) {
      assigned[p] = pad;
      if (!p) g_last_pad = pad;
      return;
    }
}

void OwInputPadButton(int pad, int button, bool pressed) {
  Device *d = &g_pads[pad];
  int p = PadPlayer(pad);
  if (p == 0 && pressed)
    g_mouse = false, g_on_pad = true, g_last_pad = pad;
  if (pressed && p < kMaxLocalPlayers && g_pack[p]) {
    if (button == kGamepadBtn_L2 || button == kGamepadBtn_R2) {
      d->cell = button == kGamepadBtn_L2 ? kPackPrev : kPackNext;
      return;
    }
    if (!g_map[p] && (button == kGamepadBtn_X || button == kGamepadBtn_Y)) {
      d->cell = button == kGamepadBtn_Y ? kPackSplit : kPackQuick;
      return;
    }
  }
  if (button >= kGamepadBtn_DpadUp && button <= kGamepadBtn_DpadRight) {
    uint32_t dir = kUp << (button - kGamepadBtn_DpadUp);
    if (!pressed || (p < kMaxLocalPlayers && g_screen[p])) {
      Press(d, dir, pressed);
      if (pressed)
        return;
    }
  }
  if (button == kGamepadBtn_DpadLeft) {
    if (pressed) {
      d->wheel = kWheelOpen, d->toward = 0;
    } else if (d->wheel == kWheelOpen) {
      if (d->toward) d->emote = d->toward;
      d->wheel = kWheelLeft;
    }
    return;
  }
  uint32_t bit = kPadBits[button];
  if (button == kGamepadBtn_A || button == kGamepadBtn_B) {  // On a screen the right one says yes and the bottom one goes back.
    uint32_t *did = button == kGamepadBtn_A ? &d->back : &d->yes;
    if (pressed)
      *did = p < kMaxLocalPlayers && g_screen[p] ? bit ^ kJump ^ kSpin : bit;
    bit = *did;
  }
  if (pressed && (bit & (kPrevSlot | kNextSlot)) && p < kMaxLocalPlayers && g_screen[p])
    d->tabs += bit & kNextSlot ? 1 : -1;
  else
    Press(d, bit, pressed);
}

void OwInputPadAxis(int pad, int axis, int value, int dpad) {
  Device *d = &g_pads[pad];
  if (axis == SDL_CONTROLLER_AXIS_RIGHTX)
    d->rx = value;
  else if (axis == SDL_CONTROLLER_AXIS_RIGHTY)
    d->ry = value;
  d->dirs = dpad;
  if ((value > 12000 || value < -12000) && PadPlayer(pad) == 0)
    g_mouse = false, g_on_pad = true, g_last_pad = pad;
}

void OwInputClear(void) {  // Everything held; a toggled run stays.
  g_drag_x = g_drag_y = 0;
  dragging = release_pending = false;
  hover = 0;
  g_keys = (Device){0};
  for (int i = 0; i < kMaxLocalPlayers; i++)
    g_pads[i] = (Device){ .run = g_pads[i].run, .at = g_pads[i].at };
}

bool OwInputOnPad(void) { return g_on_pad; }

// Additional local players have only controllers. Online, our sole local player can have any index.
bool OwPromptOnPad(int player) { return g_on_pad || (g_players > 1 && player != 0); }

const char *OwPadName(int player, int button) {
  int pad = g_last_pad;
  for (int i = 0; g_players > 1 && player && i < kMaxLocalPlayers; i++)
    if (PadPlayer(i) == player)
      pad = i;
  return GamepadButtonName(GamepadFamily(pad), button);
}

bool OwInputZoom(void) {
  bool z = g_zoom;
  g_zoom = false;
  return z;
}

// SMW_OW_PADPLAY="300+Y;304-Y;400>32767,0;404>0,0;500=128;560=0": a controller for tests, by frame. + and - press and let go
// B, Y, A, X, L (place), R (break) or E (emotes, left on the D-pad); > is the right stick, = the left one as SNES directions. Each step logs where the selector is.
static void PadPlay(void) {
  static const char names[] = "BYAXLRE";
  static const uint8_t buttons[] = {kGamepadBtn_A, kGamepadBtn_X, kGamepadBtn_B, kGamepadBtn_Y, kGamepadBtn_L2, kGamepadBtn_R2, kGamepadBtn_DpadLeft};
  static int last = -1;
  if (last == snes_frame_counter) return;
  last = snes_frame_counter;
  for (const char *s = getenv("SMW_OW_PADPLAY"); s; s = strchr(s, ';') ? strchr(s, ';') + 1 : NULL) {
    int frame, n = 0, a = 0, b = 0;
    char what;
    if (sscanf(s, "%d%c%n", &frame, &what, &n) != 2 || (frame != last && frame + 2 != last)) continue;
    if (frame + 2 == last) {
      int tx, ty, cx, cy, x = (int16)player_xpos;
      OwAimAnchor(x, (int16)player_ypos, &cx, &cy);
      if (OwPlayerTarget(0, &tx, &ty)) printf("ow padplay f%d %.12s: at %d,%d faces %s, selector %+d,%+d on tile %d, window %d,%d\n", frame, s, g_ow.window_x0 + cx, g_ow.window_y0 + cy, player_facing_direction & 1 ? "right" : "left", tx - cx, ty - cy, OwTileAt(g_ow.window_x0 + tx, ty), g_ow.window_x0, g_ow.window_y0), fflush(stdout);
      continue;
    }
    sscanf(s + n, "%d,%d", &a, &b);
    if (what == '>') OwInputPadAxis(0, SDL_CONTROLLER_AXIS_RIGHTX, a, g_pads[0].dirs), OwInputPadAxis(0, SDL_CONTROLLER_AXIS_RIGHTY, b, g_pads[0].dirs);
    else if (what == '=') g_pads[0].dirs = a, g_on_pad = true;
    else if (strchr(names, s[n])) OwInputPadButton(0, buttons[strchr(names, s[n]) - names], what == '+');
  }
}

// Only P1's zone is loaded while sampling local input. Remember the
// controls each other player saw when their zone was last presented.
typedef struct InputView {
  bool level, screen, pack, right;
  int page, selected;
} InputView;
static InputView views[kMaxLocalPlayers];

static InputView ReadView(int slot, int player) {
  const OwInv *v = &g_ow.inv[slot];
  bool screen = g_ow.acts[slot].bed_question || v->open || g_ow.dialogue.player[player].line ||
                g_ow.chests.menu[player].index || g_ow.well_menu[player].open;
  return (InputView){misc_game_mode == 20, screen, v->open, *SmwPlayerCtxByte(slot, &player_facing_direction) & 1,
                     v->page, v->selected};
}

void OwInputObserve(int slot) {
  int p = OwZonePlayer(slot);
  if (p >= kMaxLocalPlayers) return;
  views[p] = ReadView(slot, p);
  g_map[p] = g_ow.map.cursor[p].open;
  g_screen[p] = g_map[p] || views[p].screen;
  g_pack[p] = g_map[p] || views[p].pack;
  if (!p) crafting = views[p].page;
}

uint16_t OwInputGet(int local, int players, int player, OwPad *pad) {
  g_players = players;
  g_seat[local] = player;
  if (!local) PadPlay();
  if (OwInputWaiting(local)) {
    *pad = (OwPad){0};
    return 0;
  }
  Device all = {0};
  const Device *used = NULL;  // The controller that aims for them.
  for (int i = -1; i < kMaxLocalPlayers; i++) {
    const Device *d = i < 0 ? &g_keys : &g_pads[i];
    if ((i < 0 ? 0 : PadPlayer(i)) != local)
      continue;
    if (i >= 0 && (!used || i == g_last_pad)) used = d;
    // Send auto-run on the spare SNES X bit. Only a physical Y press can use something.
    all.held |= d->held | d->tap | d->dirs | (d->run ? 0x200 : 0);
    all.steps += d->steps;
    all.tabs += d->tabs;
    if (d->slot) all.slot = d->slot;
    if (d->cell) all.cell = d->cell;
  }
  *pad = OwPadFromScript(all.held & 0xfffff);
  OwInputExtent(pad);
  g_pack[local] = g_map[local] = g_screen[local] = false;
  if (player >= 0 && player < kOwPlayers && g_ow.map.cursor[player].open) {
    g_pack[local] = g_map[local] = g_screen[local] = true;
    pad->cell = all.tabs ? kPackTab + (2 + all.tabs % 3 + 3) % 3 : all.cell;
    int zoom = (all.cell == kPackNext) - (all.cell == kPackPrev) - all.steps;
    pad->slot = zoom > 0 ? 1 : zoom < 0 ? 2 : 0;
    if (!local && (g_drag_x || g_drag_y)) {
      pad->act |= kOwActAim;
      pad->ax = IntMax(-127, IntMin(127, g_drag_x));
      pad->ay = IntMax(-127, IntMin(127, g_drag_y));
    }
    return all.held & 0xfff;
  }
  int s = LocalSlot(player);
  if (s < 0 && (!local || players == 1)) return all.held & 0xfff;
  InputView view = s < 0 ? views[local] : ReadView(s, player);
  if (!view.level) return all.held & 0xfff;
  g_screen[local] = view.screen;
  if (g_screen[local]) {
    pad->cell = all.cell;
    if (view.pack) {
      g_pack[local] = true;
      if (!local) crafting = view.page;
      if (all.tabs) pad->cell = kPackTab + (view.page + all.tabs % 3 + 3) % 3;
      else if (all.cell && (all.slot == kPackClick || all.slot == kPackRight)) pad->slot = all.slot;
      else if (!local && release_pending) {
        pad->slot = kPackRelease;
        pad->cell = drop_cell;
      }
      else if (!all.cell && all.slot == kPackRelease) pad->slot = kPackRelease;
    }
    if (all.steps && !(all.held & kDirs) && !g_row_gap)
      all.held |= all.steps > 0 ? kDown : kUp;
    return all.held & 0xfff;
  }
  if (all.cell == kPackInteract) pad->cell = kPackInteract;
  pad->slot = all.slot;
  if (all.steps && !pad->slot)
    pad->slot = OwBeltStep(view.selected, all.steps);
  if (used && (local || g_on_pad)) {
    ((Device *)used)->right = view.right;
    OwPadSelector(pad, &used->at);
  }
  // Hovering a field control must not retarget the selector onto the
  // control itself, which would hide it before the click arrives.
  if (local == 0 && g_mouse && !(pad->act & kOwActAim) && !OwHudClick(g_mouse_x, g_mouse_y)) {
    int sx, sy, cx, cy;
    OwHudToScreen(g_mouse_x, g_mouse_y, &sx, &sy);
    OwAimAnchor((int16)*(uint16 *)SmwPlayerCtxByte(s, &player_xpos), (int16)*(uint16 *)SmwPlayerCtxByte(s, &player_ypos), &cx, &cy);
    OwPadAim(pad, OwTileOf(sx + (int16)mirror_current_layer1_xpos),
             OwTileOf(sy + (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y)), cx, cy);
  }
  return all.held & 0xfff;
}

void OwInputDone(void) {
  // Carry excess motion across frames for long drags. Only consume a delta once the frame runs.
  if (g_map[0]) {
    g_drag_x -= IntMax(-127, IntMin(127, g_drag_x));
    g_drag_y -= IntMax(-127, IntMin(127, g_drag_y));
  } else {
    g_drag_x = g_drag_y = 0;
  }
  if (!g_pack[0] || g_map[0] || crafting) dragging = release_pending = false;
  if (!g_screen[0]) hover = 0;
  if (!g_keys.cell) release_pending = false;
  bool rows = false;
  for (int i = -1; i < kMaxLocalPlayers; i++) {
    Device *d = i < 0 ? &g_keys : &g_pads[i];
    int p = i < 0 ? 0 : PadPlayer(i);
    d->tap = 0;
    if (i >= 0 && p < kMaxLocalPlayers && !g_screen[p] && !d->wheel) OwSelectorStep(&d->at, d->rx, d->ry, d->right);
    d->slot = d->cell = d->emote = 0;
    int toward = OwEmoteToward(d->rx, d->ry);  // Here, as the two axes come one after the other.
    if (d->wheel == kWheelOpen && toward) d->toward = toward;  // It stays when the stick goes back.
    if (d->wheel == kWheelLeft && abs(d->rx) < 12000 && abs(d->ry) < 12000) d->wheel = kWheelShut;
    d->tabs = 0;
    if (p >= kMaxLocalPlayers || !g_screen[p] || g_map[p]) {
      d->steps = 0;
    } else if (d->steps) {
      if (!g_row_gap)
        d->steps -= d->steps > 0 ? 1 : -1;
      rows = true;
    }
  }
  g_row_gap = rows && !g_row_gap;
}

void OwInputEmote(int emote) { g_keys.emote = emote; }

void OwInputEmotes(OwPad *pad, int local) {
  for (int i = -1; i < kMaxLocalPlayers; i++) {
    const Device *d = i < 0 ? &g_keys : &g_pads[i];
    if ((i < 0 ? 0 : PadPlayer(i)) == local && d->emote) pad->slot = kOwPadLook | (kOwPadEmote + d->emote);
  }
}

int OwInputWheel(int player) {
  for (int i = -1; i < kMaxLocalPlayers; i++) {
    const Device *d = i < 0 ? &g_keys : &g_pads[i];
    int local = i < 0 ? 0 : PadPlayer(i);
    if (local < g_players && local < kMaxLocalPlayers && g_seat[local] == player && !g_screen[local] && d->wheel == kWheelOpen) return d->toward;
  }
  return -1;
}
