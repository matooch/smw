// Touch controls for Android and iOS: a virtual SDL gamepad that the fingers press, drawn over the sides of the screen.
// The game sees it as an ordinary gamepad (player 1, and the menu works with it too). It is there only while no real
// gamepad is: one connecting (a Retroid's built-in controls, Bluetooth, USB) replaces it.
#include <SDL.h>
#include <math.h>
#include <stdbool.h>
#include "touch_controls.h"

enum { kNone = -1, kDpad = 100 };
enum { kMaxFingers = 10, kCircleSegments = 28 };

static SDL_Joystick *g_pad;
static SDL_JoystickID g_pad_id = -1;
static struct { SDL_FingerID id; int control; bool used; } g_fingers[kMaxFingers];
static Uint32 g_down;  // Bit per SDL_GameControllerButton.

// Laid out like Delta's SNES skin, on the sides of a landscape screen: a D-pad cross at the left, the face buttons
// in a diamond on a disc at the right, L and R at the top corners, and small round Menu, Select and Start buttons below.
typedef struct Layout {
  float u, w, h;                // u: 1% of the screen height, in pixels.
  float dpad_x, dpad_y, dpad_a, dpad_t;   // Centre, arm length and arm thickness.
  float face_x, face_y, face_gap, face_r;
} Layout;

static Layout GetLayout(float w, float h) {
  Layout l;
  l.u = h / 100, l.w = w, l.h = h;
  l.dpad_x = 21 * l.u, l.dpad_y = 60 * l.u, l.dpad_a = 15 * l.u, l.dpad_t = 10 * l.u;
  l.face_x = w - 22 * l.u, l.face_y = 60 * l.u, l.face_gap = 12 * l.u, l.face_r = 6.5f * l.u;
  return l;
}

// SNES face buttons by position (bottom B, right A, left Y, top X) as SDL gamepad buttons: Xbox positions.
static const struct { int button; float dx, dy; Uint8 r, g, b; } kFace[4] = {
  {SDL_CONTROLLER_BUTTON_A, 0, 1, 238, 196, 40},    // B, yellow
  {SDL_CONTROLLER_BUTTON_B, 1, 0, 214, 48, 48},     // A, red
  {SDL_CONTROLLER_BUTTON_X, -1, 0, 60, 170, 70},    // Y, green
  {SDL_CONTROLLER_BUTTON_Y, 0, -1, 60, 100, 220},   // X, blue
};

// L and R (boxes), then Menu, Select and Start (circles drawn in their boxes).
enum { kExtras = 5 };
static int ExtraButton(const Layout *l, int i, SDL_FRect *r) {
  float u = l->u;
  static const int kButton[kExtras] = {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
    SDL_CONTROLLER_BUTTON_GUIDE, SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_START};
  const SDL_FRect kRect[kExtras] = {
    {5 * u, 5 * u, 26 * u, 10 * u}, {l->w - 31 * u, 5 * u, 26 * u, 10 * u},
    {6 * u, 86 * u, 9 * u, 9 * u}, {l->w - 37 * u, 86 * u, 9 * u, 9 * u}, {l->w - 20 * u, 86 * u, 9 * u, 9 * u}};
  *r = kRect[i];
  return kButton[i];
}

static int HitFace(const Layout *l, float x, float y) {
  // Each button answers only inside its own circle (a little larger than drawn), so neighbours never overlap.
  for (int i = 0; i < 4; i++)
    if (hypotf(x - (l->face_x + kFace[i].dx * l->face_gap), y - (l->face_y + kFace[i].dy * l->face_gap)) < l->face_r * 1.25f)
      return kFace[i].button;
  return kNone;
}

static int HitControl(const Layout *l, float x, float y) {
  float pad = 2 * l->u;
  for (int i = 0; i < kExtras; i++) {
    SDL_FRect r;
    int b = ExtraButton(l, i, &r);
    if (x >= r.x - pad && x < r.x + r.w + pad && y >= r.y - pad && y < r.y + r.h + pad)
      return b;
  }
  float reach = l->dpad_a + 3 * l->u;
  if (fabsf(x - l->dpad_x) < reach && fabsf(y - l->dpad_y) < reach)
    return kDpad;
  return HitFace(l, x, y);
}

static Uint32 DpadBits(const Layout *l, float x, float y) {
  float dx = x - l->dpad_x, dy = y - l->dpad_y;
  if (hypotf(dx, dy) < 3 * l->u)
    return 0;
  const float t = 0.4142f;  // tan(22.5 degrees): eight directions.
  Uint32 bits = 0;
  if (dx > t * fabsf(dy)) bits |= 1 << SDL_CONTROLLER_BUTTON_DPAD_RIGHT;
  if (-dx > t * fabsf(dy)) bits |= 1 << SDL_CONTROLLER_BUTTON_DPAD_LEFT;
  if (dy > t * fabsf(dx)) bits |= 1 << SDL_CONTROLLER_BUTTON_DPAD_DOWN;
  if (-dy > t * fabsf(dx)) bits |= 1 << SDL_CONTROLLER_BUTTON_DPAD_UP;
  return bits;
}

static void Attach(void) {
  SDL_VirtualJoystickDesc desc;
  SDL_zero(desc);
  desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
  desc.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
  desc.naxes = SDL_CONTROLLER_AXIS_MAX;
  desc.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
  desc.name = "Touch controls";
  int index = SDL_JoystickAttachVirtualEx(&desc);
  if (index < 0 || !(g_pad = SDL_JoystickOpen(index))) {
    SDL_Log("Touch controls unavailable: %s", SDL_GetError());
    return;
  }
  g_pad_id = SDL_JoystickInstanceID(g_pad);
  SDL_JoystickSetPlayerIndex(g_pad, 0);  // Player 1, even when a skipped device took that index first.
}

bool TouchPadIsUsable(int device_index) {
  if (SDL_JoystickIsVirtual(device_index))
    return true;
  // Phones list button-only devices as gamepads (the Redmi 13's fingerprint keys, "uinput-silead"): a pad needs a
  // stick or a D-pad.
  SDL_Joystick *j = SDL_JoystickOpen(device_index);
  if (!j)
    return false;
  bool usable = SDL_JoystickNumAxes(j) > 0 || SDL_JoystickNumHats(j) > 0;
  SDL_JoystickClose(j);
  return usable;
}

// The controls stay hidden until the screen is touched, and then only while no real gamepad is connected.
static void AttachIfNoPad(void) {
  for (int i = 0; i < SDL_NumJoysticks(); i++)
    if (SDL_IsGameController(i) && !SDL_JoystickIsVirtual(i) && TouchPadIsUsable(i))
      return;
  Attach();  // The game opens it on SDL_CONTROLLERDEVICEADDED.
}

int TouchPadAdded(int device_index, SDL_JoystickID *dropped) {
  *dropped = -1;
  if (!g_pad || SDL_JoystickIsVirtual(device_index) || !TouchPadIsUsable(device_index))
    return device_index;
  // Detaching shifts device indexes, so find the new pad again by its instance id.
  SDL_JoystickID added = SDL_JoystickGetDeviceInstanceID(device_index);
  *dropped = g_pad_id;
  for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++)
    SDL_JoystickSetVirtualButton(g_pad, b, 0);
  SDL_JoystickClose(g_pad);
  for (int i = 0; i < SDL_NumJoysticks(); i++)
    if (SDL_JoystickGetDeviceInstanceID(i) == g_pad_id) {
      SDL_JoystickDetachVirtual(i);
      break;
    }
  g_pad = NULL, g_pad_id = -1, g_down = 0;
  for (int i = 0; i < SDL_NumJoysticks(); i++)
    if (SDL_JoystickGetDeviceInstanceID(i) == added)
      return i;
  return device_index;
}

void TouchControlsEvent(SDL_Window *window, const SDL_Event *event) {
  if (event->type != SDL_FINGERDOWN && event->type != SDL_FINGERMOTION && event->type != SDL_FINGERUP)
    return;
  if (!g_pad) {
    // shortcut: off until touches are fixed on iOS (SDL reports every x at the screen edge there); set to true then.
    const bool kEnabled = false;
    if (kEnabled && event->type == SDL_FINGERDOWN)
      AttachIfNoPad();
    return;  // This touch only shows the controls.
  }
  // Measured like TouchControlsDraw: on iOS the window can report its portrait size while the game draws landscape.
  int w, h;
  SDL_Renderer *renderer = SDL_GetRenderer(window);
  if (!renderer || SDL_GetRendererOutputSize(renderer, &w, &h) != 0)
    SDL_GetWindowSizeInPixels(window, &w, &h);
  Layout l = GetLayout((float)w, (float)h);
  float x = event->tfinger.x * w, y = event->tfinger.y * h;
  int slot = -1, free_slot = -1;
  for (int i = 0; i < kMaxFingers; i++) {
    if (g_fingers[i].used && g_fingers[i].id == event->tfinger.fingerId)
      slot = i;
    else if (!g_fingers[i].used && free_slot < 0)
      free_slot = i;
  }
  if (event->type == SDL_FINGERDOWN && slot < 0 && free_slot >= 0) {
    slot = free_slot;
    g_fingers[slot].used = true;
    g_fingers[slot].id = event->tfinger.fingerId;
    g_fingers[slot].control = HitControl(&l, x, y);
  } else if (event->type == SDL_FINGERMOTION && slot >= 0) {
    // A finger on a face button can slide onto another one; between buttons it keeps the last.
    int now = HitFace(&l, x, y);
    for (int i = 0; i < 4 && now != kNone; i++)
      if (kFace[i].button == g_fingers[slot].control)
        g_fingers[slot].control = now;
  } else if (event->type == SDL_FINGERUP && slot >= 0) {
    g_fingers[slot].used = false;
  }
  static float dpad_x[kMaxFingers], dpad_y[kMaxFingers];
  if (slot >= 0)
    dpad_x[slot] = x, dpad_y[slot] = y;

  Uint32 down = 0;
  for (int i = 0; i < kMaxFingers; i++) {
    if (!g_fingers[i].used || g_fingers[i].control == kNone)
      continue;
    down |= g_fingers[i].control == kDpad ? DpadBits(&l, dpad_x[i], dpad_y[i]) : 1u << g_fingers[i].control;
  }
  for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++)
    if (((down ^ g_down) >> b) & 1)
      SDL_JoystickSetVirtualButton(g_pad, b, (down >> b) & 1);
  g_down = down;
}

static void FillCircle(SDL_Renderer *r, float cx, float cy, float rad, SDL_Color c) {
  SDL_Vertex v[kCircleSegments + 2];
  int idx[kCircleSegments * 3];
  v[0] = (SDL_Vertex){{cx, cy}, c, {0, 0}};
  for (int i = 0; i <= kCircleSegments; i++) {
    float a = (float)i * 6.2831853f / kCircleSegments;
    v[i + 1] = (SDL_Vertex){{cx + cosf(a) * rad, cy + sinf(a) * rad}, c, {0, 0}};
  }
  for (int i = 0; i < kCircleSegments; i++)
    idx[i * 3] = 0, idx[i * 3 + 1] = i + 1, idx[i * 3 + 2] = i + 2;
  SDL_RenderGeometry(r, NULL, v, kCircleSegments + 2, idx, kCircleSegments * 3);
}

static void FillRect(SDL_Renderer *r, float x, float y, float w, float h, SDL_Color c) {
  SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
  SDL_RenderFillRectF(r, &(SDL_FRect){x, y, w, h});
}

static void FillTriangle(SDL_Renderer *r, float x0, float y0, float x1, float y1, float x2, float y2, SDL_Color c) {
  SDL_Vertex v[3] = {{{x0, y0}, c, {0, 0}}, {{x1, y1}, c, {0, 0}}, {{x2, y2}, c, {0, 0}}};
  SDL_RenderGeometry(r, NULL, v, 3, NULL, 0);
}

void TouchControlsDraw(SDL_Renderer *r) {
  if (!g_pad)
    return;
  // Drawn in screen pixels: the game's logical size would clip the controls to the picture.
  int lw, lh, w, h;
  SDL_RenderGetLogicalSize(r, &lw, &lh);
  SDL_RenderSetLogicalSize(r, 0, 0);
  SDL_RenderSetScale(r, 1, 1);  // Before the viewport, which SDL measures in scaled units.
  SDL_RenderSetViewport(r, NULL);
  SDL_GetRendererOutputSize(r, &w, &h);
  Layout l = GetLayout((float)w, (float)h);
  SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
  float u = l.u;

  SDL_Color dark = {35, 35, 35, 170}, light = {225, 225, 225, 110}, lit = {255, 255, 255, 200};
  SDL_Color arrow = {150, 150, 150, 200};
  // D-pad: a dark cross with an arrow on each arm; a pressed arm lights up.
  float a = l.dpad_a, t = l.dpad_t, cx = l.dpad_x, cy = l.dpad_y;
  FillRect(r, cx - a, cy - t / 2, 2 * a, t, dark);
  FillRect(r, cx - t / 2, cy - a, t, 2 * a, dark);
  struct { int b; float dx, dy; } arms[4] = {
    {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 1, 0}, {SDL_CONTROLLER_BUTTON_DPAD_LEFT, -1, 0},
    {SDL_CONTROLLER_BUTTON_DPAD_DOWN, 0, 1}, {SDL_CONTROLLER_BUTTON_DPAD_UP, 0, -1}};
  for (int i = 0; i < 4; i++) {
    float dx = arms[i].dx, dy = arms[i].dy, tip = a - 2 * u, back = a - 6 * u, half = 2.5f * u;
    bool on = (g_down >> arms[i].b) & 1;
    if (on)
      FillRect(r, cx + (dx > 0 ? t / 2 : dx < 0 ? -a : -t / 2), cy + (dy > 0 ? t / 2 : dy < 0 ? -a : -t / 2),
               dx ? a - t / 2 : t, dy ? a - t / 2 : t, light);
    FillTriangle(r, cx + dx * tip, cy + dy * tip, cx + dx * back - dy * half, cy + dy * back + dx * half,
                 cx + dx * back + dy * half, cy + dy * back - dx * half, on ? lit : arrow);
  }
  FillCircle(r, cx, cy, 2.5f * u, (SDL_Color){20, 20, 20, 200});

  // Face buttons: a diamond on a grey disc.
  FillCircle(r, l.face_x, l.face_y, l.face_gap + l.face_r + 2 * u, (SDL_Color){150, 150, 150, 70});
  for (int i = 0; i < 4; i++) {
    bool on = (g_down >> kFace[i].button) & 1;
    SDL_Color c = {kFace[i].r, kFace[i].g, kFace[i].b, on ? 240 : 160};
    FillCircle(r, l.face_x + kFace[i].dx * l.face_gap, l.face_y + kFace[i].dy * l.face_gap, l.face_r * (on ? 0.9f : 1), c);
  }

  // L and R as boxes; Menu, Select and Start as small circles, the menu one with three bars.
  for (int i = 0; i < kExtras; i++) {
    SDL_FRect b;
    bool on = (g_down >> ExtraButton(&l, i, &b)) & 1;
    if (i < 2) {
      FillRect(r, b.x, b.y, b.w, b.h, on ? lit : light);
      continue;
    }
    FillCircle(r, b.x + b.w / 2, b.y + b.h / 2, b.w / 2, on ? lit : light);
    if (i == 2)
      for (int k = 0; k < 3; k++)
        FillRect(r, b.x + b.w * 0.28f, b.y + b.h * (0.3f + 0.17f * k), b.w * 0.44f, b.h * 0.08f, dark);
  }
  SDL_RenderSetLogicalSize(r, lw, lh);
  SDL_SetRenderDrawColor(r, 0, 0, 0, 255);  // The next frame clears with it.
}
