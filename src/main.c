#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <signal.h>
#include <SDL.h>
#ifdef _WIN32
#include "platform/win32/volume_control.h"
#include <direct.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#include "assets/smw_assets.h"

#include "snes/ppu.h"

#include "types.h"
#include "smw_rtl.h"
#include "third_party/stb/stb_image.h"
#include "common_cpu_infra.h"
#include "config.h"
#include "coop.h"
#include "coop_admin.h"
#include "frame_dump.h"
#include "gl_world.h"
#include "game_menu.h"
#include "start_screen.h"
#include "ow_worlds.h"
#include "ow_side.h"
#include "ow_fort.h"
#include "ow_fort_draw.h"
#include "ow_fort_game.h"
#include "ow_cam.h"
#include "ow_haunt_game.h"
#include "ow_mode.h"
#include "ow_arena.h"
#include "ow_craft.h"
#include "ow_folk_game.h"
#include "ow_trade.h"
#include "ow_items.h"
#include "ow_village.h"
#include "ow_zones.h"
#include "ow_panes.h"
#include "ow_render.h"
#include "ow_look.h"
#include "ow_hud.h"
#include "ow_aim.h"
#include "ow_input.h"
#include "ow_console.h"
#include "ow_level.h"
#include "ow_spawn.h"
#include "ow_saveio.h"
#include "ow_clock.h"
#include "ow_gen2.h"
#include "ow_tint.h"
#include "ow_jobs_game.h"
#include "ow_yoshi_game.h"
#include "variables.h"
#include "util.h"
#include "smw_spc_player.h"

#include "snes/snes.h"
#ifdef __SWITCH__
#include "switch_impl.h"
#endif
#ifdef SMW_MOBILE
#include "platform/touch/touch_controls.h"
#endif

#include "assets/smw_assets.h"

typedef struct GamepadInfo {
  uint32 modifiers;
  SDL_JoystickID joystick_id;
  uint8 index;
  uint8 axis_buttons;
  uint16 last_cmd[kGamepadBtn_Count];
  Sint16 last_axis_x, last_axis_y;
  uint8 family;  // kPad*.
} GamepadInfo;


static void SDLCALL AudioCallback(void *userdata, Uint8 *stream, int len);
static void LoadAssets();
static void SwitchDirectory();
static void RenderNumber(uint8 *dst, size_t pitch, int n, uint8 big);
static void OpenOneGamepad(int i);
static uint32 GetActiveControllers(void);
static void HandleVolumeAdjustment(int volume_adjustment);
static void HandleGamepadAxisInput(GamepadInfo *gi, int axis, Sint16 value);
static void HandleGamepadInput(GamepadInfo *gi, int button, bool pressed);
static void HandleInput(int keyCode, int keyMod, bool pressed);
static void HandleCommand(uint32 j, bool pressed);
void OpenGLRenderer_Create(struct RendererFuncs *funcs);

bool g_debug_flag;
bool g_want_dump_memmap_flags;
bool g_new_ppu = true;
bool g_other_image = true;
struct SpcPlayer *g_spc_player;

enum { kPpuFramePitch = kPpuBufferWidth * 4 };
static uint8_t g_pixels[kPpuFramePitch * 240];
static uint8_t g_my_pixels[kPpuFramePitch * 240];

int g_got_mismatch_count;

enum {
  kDefaultFullscreen = 0,
  kMaxWindowScale = 10,
  kDefaultFreq = 44100,
  kDefaultChannels = 2,
  kDefaultSamples = 2048,
};

#ifdef BIOME
#include "tools/biome.h"
#include "ow_terrain_pack.h"
static const char kWindowTitle[] = BIOME_NAME;
#else
static const char kWindowTitle[] = "SMW";
#endif
static uint32 g_win_flags = SDL_WINDOW_RESIZABLE;
static SDL_Window *g_window;

static uint8 g_paused, g_turbo, g_replay_turbo = true, g_cursor = true;
static uint8 g_current_window_scale;
static uint64 g_input_state;
static bool g_display_perf;
static int g_curr_fps;
static int g_ppu_render_flags = 0;
static int g_snes_width, g_snes_height;
static int g_sdl_audio_mixer_volume = SDL_MIX_MAXVOLUME;
static struct RendererFuncs g_renderer_funcs;
static GameMenu g_menu;
static CoopSession *g_coop;
static bool g_coop_enabled, g_allow_stretched_original;
static ByteArray g_offline_state, g_start_state;

// Dedicated server (docs/dedicated-server/02-headless-runtime.md): runs the simulation with no window, no renderer,
// no audio device and no seat. Brief 03 gives it a session; brief 06 gives it a shutdown path.
static bool g_coop_server;
static int g_coop_server_port, g_coop_server_players;
static const char *g_coop_server_admin;  // --admin, or NULL.
// Brief 06: SIGTERM and SIGINT only raise this flag. The save flush and socket close stay in the main loop, where
// they are safe, instead of inside the async signal handler.
static volatile sig_atomic_t g_server_shutdown;
static void ServerShutdownSignal(int sig) {
  (void)sig;
  g_server_shutdown = 1;
}

static GamepadInfo g_gamepad[kMaxLocalPlayers];
static int g_last_gamepad = -1;

extern Snes *g_snes;

// Count the whole party, even when only one person is in this zone.
bool OwSoloSession(void) {
  return !g_coop_enabled && (!g_simultaneous_coop || g_simultaneous_players == 1);
}

#ifdef __ANDROID__
#include <android/log.h>
#include <pthread.h>
// Android drops stdout and stderr: copy them to logcat, tag "smw".
static void *AndroidLogThread(void *arg) {
  FILE *f = fdopen((int)(intptr_t)arg, "r");
  char line[512];
  while (fgets(line, sizeof(line), f))
    __android_log_write(ANDROID_LOG_INFO, "smw", line);
  return NULL;
}
static void AndroidLogStdio(void) {
  int fds[2];
  pthread_t thread;
  setvbuf(stdout, NULL, _IOLBF, 0);
  setvbuf(stderr, NULL, _IONBF, 0);
  if (pipe(fds) == 0 && dup2(fds[1], 1) >= 0 && dup2(fds[1], 2) >= 0 &&
      pthread_create(&thread, NULL, AndroidLogThread, (void *)(intptr_t)fds[0]) == 0)
    pthread_detach(thread);
}
#endif

void NORETURN Die(const char *error) {
  // A server has no video subsystem up, and must not force one open to report a problem.
  if (!g_coop_server)
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, kWindowTitle, error, NULL);
  fprintf(stderr, "Error: %s\n", error);
  exit(1);
}

void Warning(const char *error) {
  if (!g_coop_server)
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, kWindowTitle, error, NULL);
  fprintf(stderr, "Warning: %s\n", error);
}

static GamepadInfo *GetGamepadInfo(SDL_JoystickID id) {
  for (int i = 0; i < kMaxLocalPlayers; i++)
    if (g_gamepad[i].joystick_id == id)
      return &g_gamepad[i];
  return NULL;
}

void ChangeWindowScale(int scale_step) {
  if ((SDL_GetWindowFlags(g_window) & (SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MINIMIZED | SDL_WINDOW_MAXIMIZED)) != 0)
    return;
  int screen = SDL_GetWindowDisplayIndex(g_window);
  if (screen < 0) screen = 0;
  int max_scale = kMaxWindowScale;
  SDL_Rect bounds;
  int bt = -1, bl, bb, br;
  // note this takes into effect Windows display scaling, i.e., resolution is divided by scale factor
  if (SDL_GetDisplayUsableBounds(screen, &bounds) == 0) {
    // this call may take a while before it is reported by Windows (or not at all in my testing)
    if (SDL_GetWindowBordersSize(g_window, &bt, &bl, &bb, &br) != 0) {
      // guess based on Windows 10/11 defaults
      bl = br = bb = 1;
      bt = 31;
    }
    // Allow a scale level slightly above the max that fits on screen
    int mw = (bounds.w - bl - br + g_snes_width / 4) / g_snes_width;
    int mh = (bounds.h - bt - bb + g_snes_height / 4) / g_snes_height;
    max_scale = IntMin(mw, mh);
  }
  int new_scale = IntMax(IntMin(g_current_window_scale + scale_step, max_scale), 1);
  g_current_window_scale = new_scale;
  int w = new_scale * g_snes_width;
  int h = new_scale * g_snes_height;

  //SDL_RenderSetLogicalSize(g_renderer, w, h);
  SDL_SetWindowSize(g_window, w, h);
  if (bt >= 0) {
    // Center the window on top of the mouse
    int mx, my;
    SDL_GetGlobalMouseState(&mx, &my);
    int wx = IntMax(IntMin(mx - w / 2, bounds.x + bounds.w - bl - br - w), bounds.x + bl);
    int wy = IntMax(IntMin(my - h / 2, bounds.y + bounds.h - bt - bb - h), bounds.y + bt);
    SDL_SetWindowPosition(g_window, wx, wy);
  } else {
    SDL_SetWindowPosition(g_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
  }
}

#define RESIZE_BORDER 20
static SDL_HitTestResult HitTestCallback(SDL_Window *win, const SDL_Point *pt, void *data) {
  if (g_menu.open)
    return SDL_HITTEST_NORMAL;
  uint32 flags = SDL_GetWindowFlags(win);
  if ((flags & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0 || (flags & SDL_WINDOW_FULLSCREEN) != 0)
    return SDL_HITTEST_NORMAL;

  if ((SDL_GetModState() & KMOD_CTRL) != 0)
    return SDL_HITTEST_DRAGGABLE;
  if (g_ow.active)
    return SDL_HITTEST_NORMAL;  // The mouse aims all the way to the edge.

  int w, h;
  SDL_GetWindowSize(win, &w, &h);

  if (pt->y < RESIZE_BORDER) {
    return (pt->x < RESIZE_BORDER) ? SDL_HITTEST_RESIZE_TOPLEFT :
      (pt->x >= w - RESIZE_BORDER) ? SDL_HITTEST_RESIZE_TOPRIGHT : SDL_HITTEST_RESIZE_TOP;
  } else if (pt->y >= h - RESIZE_BORDER) {
    return (pt->x < RESIZE_BORDER) ? SDL_HITTEST_RESIZE_BOTTOMLEFT :
      (pt->x >= w - RESIZE_BORDER) ? SDL_HITTEST_RESIZE_BOTTOMRIGHT : SDL_HITTEST_RESIZE_BOTTOM;
  } else {
    if (pt->x < RESIZE_BORDER) {
      return SDL_HITTEST_RESIZE_LEFT;
    } else if (pt->x >= w - RESIZE_BORDER) {
      return SDL_HITTEST_RESIZE_RIGHT;
    }
  }
  return SDL_HITTEST_NORMAL;
}

static const char *g_found_name, *g_found_address, *g_found_port;  // A co-op game found on the network, or NULL.
#if defined(__APPLE__) || defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
enum { kCanFindGames = 1 };  // Bonjour on Apple systems, the home-network broadcast on Windows and Linux: see
                             // coop_discovery.c. Android and the others still type the host's address.
#else
enum { kCanFindGames = 0 };
#endif

static int PromptKind(void) {
  return !g_coop ? kPromptAlone : CoopGetRole(g_coop) == kCoopRoleHost ? kPromptHost : kPromptGuest;
}

// Ticket 264: tells the game how a player of this machine wants to look, until it knows. It takes the hotbar's place in
// their controls, so it waits while that is used.
static void SendLook(OwPad *pad, int local, int player) {
  uint8 look = g_menu.look[local];
  if (look && player >= 0 && g_ow.look[player] != look && !pad->slot) pad->slot = kOwPadLook | look;
  else if (player >= 0 && g_ow.extra[player] != g_menu.extra[local] && !pad->slot)
    pad->slot = kOwPadExtra + g_menu.extra[local];
}

static GameMenuInfo GetGameMenuInfo(void) {
  GameMenuInfo info = {
    .online = g_coop != NULL,
    .can_connect = game_id == kGameID_SMW && !g_lunar_magic && kRom_SIZE == 524288 && !g_debug_flag,
    .protocol = CoopProtocolVersion(),
    .online_status = g_coop ? CoopStatus(g_coop) : "",
    .host_address = g_coop ? CoopHostAddress(g_coop, false) : "",
    .host_tailscale = g_coop ? CoopHostAddress(g_coop, true) : "",
    .host_port = g_coop ? CoopHostPort(g_coop) : "",
    .found_host = g_found_name,
    .local_coop = g_simultaneous_coop && !g_coop && !g_ow.active,
    .checkpoint_age = g_coop ? CoopCheckpointAge(g_coop, g_menu.slot % (kCoopOlderCheckpoints + 1)) : -1,
    .difficulty = g_ow.active && !g_coop && !g_start.visible ? g_ow.satchels.difficulty : -1,  // Online it is shared state.
    .pvp = g_ow.active && !g_start.visible && (g_coop ? CoopGetRole(g_coop) == kCoopRoleHost && g_simultaneous_coop : g_simultaneous_coop) ? g_ow.pvp : -1,
  };
  if (g_ow.active && !g_start.visible) {
    info.looks = g_coop || !g_simultaneous_coop ? 1 : IntMin(g_simultaneous_players, 4);
    for (int i = 0; i < info.looks; i++) {
      int p = g_coop ? IntMax(CoopLocalPlayer(g_coop), 0) : i, c = g_coop || g_simultaneous_coop ? SmwCharacterOfPlayer(p) : 0;
      static const uint8 kStart[kCharacters][2] = {{0, 0}, {1, 0}, {2, 0}, {3, 0}, {2, 3}, {1, 5}, {1, 7}, {1, 10}};  // The seats' own looks, as near as there are.
      info.look[i] = OwLookMake(kStart[c][0], kStart[c][1]);
    }
  }
#ifdef __SWITCH__
  info.can_connect = false;
#endif
  if (g_coop)
    CoopSavedPosition(g_coop, &info.saved_frame, &info.saved_turn);
  return info;
}

static uint32 DimPixel(uint32 pixel, uint32 strength) {
  return (pixel & 0xff000000) |
         (((pixel & 0xff00ff) * strength >> 8) & 0xff00ff) |
         (((pixel & 0x00ff00) * strength >> 8) & 0x00ff00);
}

static void UpdateNativeViewport(void) {
  int extra = (g_snes_width - kPpuXPixels) / 2;
  PpuSetViewport(g_snes->ppu, kPpuExtraLeftRight, extra, g_menu.hud_edges);
  PpuSetViewport(g_my_ppu, kPpuExtraLeftRight, extra, g_menu.hud_edges);
}

static uint32 LerpPixel(uint32 a, uint32 b, int w) {  // w in 0..256
  return (((a & 0xff00ff) * (256 - w) + (b & 0xff00ff) * w) >> 8 & 0xff00ff) |
         (((a & 0x00ff00) * (256 - w) + (b & 0x00ff00) * w) >> 8 & 0x00ff00) |
         ((a >> 24) * (256 - w) + (b >> 24) * w) >> 8 << 24;  // How much of it is night sky.
}

// Sharp bilinear: source pixels stay solid blocks and only their edges blend, so a
// fractional zoom neither drops rows and columns nor blurs the whole picture.
static void SharpBilinearTap(double pos, double out_per_src, int lo, int hi, int *index, int *weight) {
  double t = pos - 0.5;
  int i = (int)floor(t);
  double f = (t - i - 0.5) * out_per_src + 0.5;
  *weight = f <= 0 ? 0 : f >= 1 ? 256 : (int)(f * 256);
  if (i < lo || i + 1 > hi - 1)
    *weight = 0;
  *index = IntMax(lo, IntMin(i, hi - 1));
}

static const uint32 *CoopSourceRow(const uint8 *ppu_pixels, int y, int rows) {
  y = IntMax(-rows, IntMin(y, g_snes_height + rows - 1));
  return (const uint32 *)(y < 0 || y >= g_snes_height ? SmwLocalCoopExtraRow(y)
                                                      : ppu_pixels + y * kPpuFramePitch);
}

static void ScaleCoopPixels(const uint8 *ppu_pixels, uint8 *pixel_buffer, size_t pitch, int out_w, int out_h,
                            double left, double top_y, double dx, double dy, int col_lo, int col_hi, int rows, bool scanlines) {
  // Integer 2x scaling needs no filtering. Copy the second line directly.
  if (dx == 0.5 && dy == 0.5 && !scanlines && !(out_w & 1) && !(out_h & 1) &&
      left == (int)left && top_y == (int)top_y && left >= col_lo && left + out_w / 2 <= col_hi) {
    for (int y = 0; y < out_h; y += 2) {
      const uint32 *src = CoopSourceRow(ppu_pixels, (int)top_y + y / 2, rows) + (int)left;
      uint32 *out = (uint32 *)(pixel_buffer + y * pitch);
      for (int x = 0; x < out_w / 2; x++)
        out[2 * x] = out[2 * x + 1] = src[x];
      memcpy(pixel_buffer + (y + 1) * pitch, out, out_w * sizeof(*out));
    }
    return;
  }
  static int col_index[kPpuBufferWidth * 2], col_weight[kPpuBufferWidth * 2];
  for (int x = 0; x < out_w; x++)
    SharpBilinearTap(left + (x + 0.5) * dx, 1 / dx, col_lo, col_hi, &col_index[x], &col_weight[x]);
  for (int y = 0; y < out_h; y++) {
    int row, row_weight;
    SharpBilinearTap(top_y + (y + 0.5) * dy, 1 / dy, -rows, g_snes_height + rows, &row, &row_weight);
    const uint32 *a = CoopSourceRow(ppu_pixels, row, rows), *b = CoopSourceRow(ppu_pixels, row + 1, rows);
    uint32 *out = (uint32 *)(pixel_buffer + y * pitch);
    for (int x = 0; x < out_w; x++) {
      int i = col_index[x], w = col_weight[x];
      uint32 top = w ? LerpPixel(a[i], a[i + 1], w) : a[i];
      uint32 bottom = w ? LerpPixel(b[i], b[i + 1], w) : b[i];
      out[x] = row_weight ? LerpPixel(top, bottom, row_weight) : top;
    }
    if (scanlines) {
      uint32 *scanline = (uint32 *)((uint8 *)out + pitch / 2);
      for (int x = 0; x < out_w; x++)
        scanline[x] = DimPixel(out[x], g_menu.scanlines == 1 ? 222 : 174);
    }
  }
}

static void CopyCoopPixels(const uint8 *ppu_pixels, uint8 *pixel_buffer, size_t pitch) {
  OwPane view = g_ow_online_crop;
  if (view.w) {
    int ky = g_menu.scanlines ? 1 : 2;
    int rows = IntMax(-view.y, view.y + view.h - g_snes_height);
    ScaleCoopPixels(ppu_pixels, pixel_buffer, pitch * (2 / ky), g_snes_width * 2, g_snes_height * ky,
                    view.x + kPpuExtraLeftRight, view.y, (double)view.w / (2 * g_snes_width),
                    (double)view.h / (ky * g_snes_height), 0, kPpuBufferWidth, rows, ky == 1);
    return;
  }
  double zoom = SmwLocalCoopZoomQ8() / 256.0, s = (g_snes_height + 2 * zoom) / g_snes_height;
  int rows = SmwLocalCoopZoomRows(), out_w = g_snes_width * 2, ky = g_menu.scanlines ? 1 : 2;
  double left = kPpuExtraLeftRight - (g_snes_width * s - kPpuXPixels) / 2;
  int extra = IntMin(kPpuExtraLeftRight, (int)ceil((g_snes_width * s - kPpuXPixels) / 2) + 1);
  int col_lo = kPpuExtraLeftRight - extra, col_hi = kPpuExtraLeftRight + kPpuXPixels + extra;
  ScaleCoopPixels(ppu_pixels, pixel_buffer, pitch * (2 / ky), out_w, g_snes_height * ky,
                  left, -zoom, s / 2, s / ky, col_lo, col_hi, rows, ky == 1);
  // The status bar is drawn at its normal size over the zoomed world.
  const uint32 *hud = g_my_ppu->hudCapture;
  if (!hud)
    return;
  int hud_left = (g_snes_width - kPpuXPixels) / 2, edge = g_menu.hud_edges ? hud_left : 0;
  for (int y = 0; y < kPpuHudLines * 2; y++) {
    const uint32 *src = hud + y / 2 * kPpuXPixels;
    uint32 *out = (uint32 *)(pixel_buffer + y * pitch);
    for (int x = 0; x < kPpuXPixels; x++) {
      if (!src[x])
        continue;
      int to = hud_left + x + (x < kCoopHudLeftEnd ? -edge : x >= kCoopHudRightStart ? edge : 0);
      uint32 color = src[x] & 0xffffff, alpha = src[x] >> 24;
      if (g_menu.scanlines && (y & 1))
        color = DimPixel(color, g_menu.scanlines == 1 ? 222 : 174);
      if (alpha == 0xff) {
        out[to * 2] = out[to * 2 + 1] = color;
      } else {  // Translucent: the slot backgrounds.
        out[to * 2] = LerpPixel(out[to * 2], color, alpha);
        out[to * 2 + 1] = LerpPixel(out[to * 2 + 1], color, alpha);
      }
    }
  }
}

static void CopyPpuPixels(uint8 *pixel_buffer, size_t pitch) {
  const uint8 *ppu_pixels = g_other_image ? g_my_pixels : g_pixels;
  if ((g_simultaneous_coop || SmwOwZoomPct() < 100) && g_other_image) {
    CopyCoopPixels(ppu_pixels, pixel_buffer, pitch);
    return;
  }
  int crop = kPpuExtraLeftRight - (g_snes_width - kPpuXPixels) / 2;
  int scale = g_menu.scanlines ? 2 : 1;
  for (int y = 0; y < g_snes_height; y++) {
    const uint8 *source = ppu_pixels + y * kPpuFramePitch + crop * 4;
    uint32 *out = (uint32 *)(pixel_buffer + y * scale * pitch);
    if (scale == 1) {
      memcpy(out, source, g_snes_width * 4);
      continue;
    }
    uint32 *scanline = (uint32 *)((uint8 *)out + pitch);
    for (int x = 0; x < g_snes_width; x++) {
      uint32 color;
      memcpy(&color, source + x * 4, sizeof(color));
      out[x * 2] = out[x * 2 + 1] = color;
      uint32 shade = DimPixel(color, g_menu.scanlines == 1 ? 222 : 174);
      scanline[x * 2] = scanline[x * 2 + 1] = shade;
    }
  }
}

static void SetPpuViewports(void) {
  if (g_simultaneous_coop || SmwOwZoomPct() < 100) {
    // Zoomed all the way out the view is wider than the window, at 4:3 too. Both PPUs draw that wide from the start
    // (the game writes wide sprite positions while it runs), so the edges never show black; the zoom crops the rest.
    int zoom_pct = SmwOwZoomPct();
    double max_rows = zoom_pct < 100 ? g_snes_height * (100 - zoom_pct) / (2.0 * zoom_pct) : g_ow.active ? kLocalCoopZoomRows : 0;
    double width = g_snes_width * (g_snes_height + 2.0 * max_rows) / g_snes_height;
    int extra = IntMin(kPpuExtraLeftRight, (int)ceil((width - kPpuXPixels) / 2) + 1);
    PpuSetViewport(g_snes->ppu, kPpuExtraLeftRight, extra, g_menu.hud_edges);
    PpuSetViewport(g_my_ppu, kPpuExtraLeftRight, extra, g_menu.hud_edges);
  } else if (g_my_ppu->extraLeftRight != (g_snes_width - kPpuXPixels) / 2) {
    UpdateNativeViewport();  // Back from co-op.
  }
}

void RtlDrawPpuFrame(uint8 *pixel_buffer, size_t pitch, uint32 render_flags) {
  SetPpuViewports();
  g_rtl_game_info->draw_ppu_frame();
  CopyPpuPixels(pixel_buffer, pitch);
}

// Ticket 108: tint the game picture (not the HUD, drawn after this) by the day/night clock and how
// far below the surface the camera is. Render only: reads g_ow.clock and the camera, writes pixels;
// nothing enters the snapshot or the hash. The camera's world row/column come from the layer 1
// scroll, exactly as the selector does (ow_hud.c): screen centre is tile 8, 7 rows down of 14.
static void OwTintFrame(uint8 *pixel_buffer, size_t pitch, int width, int height, int scale, const OwPane *crop, GlWorld *gpu) {
  int cam_col = g_ow.window_x0 + 8 + (int16)mirror_current_layer1_xpos / 16;
  int cam_row = g_ow.window_y0 + 7 + (int16)mirror_current_layer1_ypos / 16;
  if (crop) {
    cam_col += (crop->x + crop->w / 2 - kPpuBufferWidth / 2) / 16;
    cam_row += (crop->y + crop->h / 2 - kLocalCoopBaseRows / 2) / 16;
  }
  OwTint t = OwTintFor(OwDayPhase(g_ow.clock), cam_row - OwSurface2(g_ow.seed, cam_col));
  if (t.r == 256 && t.g == 256 && t.b == 256) return;

  // Mirror CopyCoopPixels in Q8. At 50% the source spans twice the viewport.
  // Sample light at tile centres, including the ring beyond the viewport.
  // Interpolate between centres so a moving camera never snaps the glow.
  int zoom = crop ? 0 : SmwLocalCoopZoomQ8();
  int step = (height * 256 + 2 * zoom) / (height * scale);
  int left = ((int16)mirror_current_layer1_xpos + 128) * 256 - width * scale * step / 2;
  int top = (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y) * 256 - zoom;
  int step_y = step;
  if (crop) {
    left = ((int16)mirror_current_layer1_xpos + crop->x - kPpuExtraLeftRight) * 256;
    top += crop->y * 256;
    step = crop->w * 256 / (width * scale);
    step_y = crop->h * 256 / (height * scale);
  }
  left -= 8 * 256;
  top -= 8 * 256;
  int x0 = left >> 12, y0 = top >> 12;
  int cols = ((left + width * scale * step) >> 12) - x0 + 2;
  int rows = ((top + height * scale * step_y) >> 12) - y0 + 2;
  enum { W = kWorldLightWidth, H = kWorldLightHeight, R = kOwLampRadius };
  assert(cols <= W && rows <= H);
  static uint16 light[H][W], cold[H][W];
  memset(light, 0, sizeof(light));
  memset(cold, 0, sizeof(cold));  // Cold: the blue lights of haunted homes (ticket 088c).
  const OwHaunt *haunts[kHauntSeen];
  int nhaunts = OwIsNight(g_ow.clock) ? OwHauntsSeen(cam_col, haunts) : 0;
  // Both fort lamps and lit windows are inside the building's columns.
  // Reject distant buildings once per view instead of searching every tile.
  int first_col = g_ow.window_x0 + x0 - R, last_col = g_ow.window_x0 + x0 + cols + R;
  bool near_fort = false;
  for (int f = 0; f < OwFortCount(); f++) {
    int x = OwFortSiteAt(g_ow.seed, f)->x;
    if (x < last_col && x + OwFortDefAt(f)->w > first_col) {
      near_fort = true;
      break;
    }
  }
  for (int y = -R; y < rows + R; y++)
    for (int x = -R; x < cols + R; x++) {
      int source = OwLightAt(g_ow.window_x0 + x0 + x, y0 + y);
      if (!source && near_fort && (OwFortLampAt(g_ow.window_x0 + x0 + x, g_ow.window_y0 + y0 + y) || OwFortLitWindow(g_ow.window_x0 + x0 + x, g_ow.window_y0 + y0 + y))) source = kMatLamp;
      bool blue = false;
      for (int k = 0, wx = g_ow.window_x0 + x0 + x, wy = g_ow.window_y0 + y0 + y; k < nhaunts; k++) {
        const OwHaunt *h = haunts[k];
        if (wx == OwHauntLightX(h) && wy == OwHauntLightY(h)) source = kOwTorch;
        blue |= wx >= h->x + h->west && wx <= h->x + h->east && wy >= h->y + h->up && wy <= h->y + h->down;
      }
      if (!source) continue;
      if (blue) {
        for (int j = IntMax(0, y - R); j < IntMin(rows, y + R + 1); j++)
          for (int i = IntMax(0, x - R); i < IntMin(cols, x + R + 1); i++)
            cold[j][i] = IntMax(cold[j][i], OwLightFalloff(i - x, j - y, kOwLightRadius));
        continue;
      }
      int radius = source == kMatLamp ? kOwLampRadius : kOwLightRadius;
      for (int j = IntMax(0, y - R); j < IntMin(rows, y + R + 1); j++)
        for (int i = IntMax(0, x - R); i < IntMin(cols, x + R + 1); i++)
          light[j][i] = IntMax(light[j][i], OwLightFalloff(i - x, j - y, radius));
    }
  for (int y = 0; y < rows; y++)
    for (int x = 0; x < cols; x++)
      light[y][x] = IntMax(light[y][x], OwGhostLight((x0 + x) * 16 + 8, (y0 + y) * 16 + 8));
  if (gpu) {
    gpu->ambient = t;
    gpu->light_x = left & 4095;
    gpu->light_y = top & 4095;
    gpu->step_x = step;
    gpu->step_y = step_y;
    gpu->cols = cols;
    gpu->lines = rows;
    gpu->stride = W;
    gpu->warm = light[0];
    gpu->cold = cold[0];
    return;
  }
  OwTint palette[257];
  for (int i = 0; i <= 256; i++) palette[i] = OwLitTint(t, i);
  // Most pixels have only ambient light. The high byte is the sky
  // contribution, so the existing palette already holds their exact tint.
  for (int y = 0; y < height * scale; y++) {
    uint32 *out = (uint32 *)(pixel_buffer + (size_t)y * pitch);
    int row = ((top + y * step_y) >> 12) - y0;
    int frac = (top + y * step_y) & 4095;
    int line[W], chill[W];
    for (int i = 0; nhaunts && i < cols; i++)
      chill[i] = (cold[row][i] * (4096 - frac) + cold[row + 1][i] * frac) >> 12;
    for (int i = 0; i < cols; i++)
      line[i] = (light[row][i] * (4096 - frac) + light[row + 1][i] * frac) >> 12;
    for (int x = 0; x < width * scale;) {
      int pos = left + x * step;
      int col = (pos >> 12) - x0;
      int delta = line[col + 1] - line[col];
      int value = line[col] * 4096 + delta * (pos & 4095);
      int end = IntMin(width * scale, x + (4095 - (pos & 4095)) / step + 1);
      int blue = nhaunts ? chill[col] * 4096 + (chill[col + 1] - chill[col]) * (pos & 4095) : 0, colder = nhaunts ? (chill[col + 1] - chill[col]) * step : 0;
      if (!(value | delta | blue | colder)) {
        for (; x < end; x++) {
          uint32 c = out[x];
          OwTint local = palette[c >> 24];
          out[x] = ((c >> 16 & 255) * local.r >> 8) << 16 |
                   ((c >> 8 & 255) * local.g >> 8) << 8 | ((c & 255) * local.b >> 8);
        }
        continue;
      }
      for (; x < end; x++, value += delta * step, blue += colder) {
        OwTint local = palette[value >> 12];
        if (blue >> 12) local.g += (170 - local.g) * (blue >> 12) >> 9, local.b += (256 - local.b) * (blue >> 12) >> 8;  // Low, and the red stays dark.
        uint32 c = out[x];
        if (c >> 24) local = OwLitTint(local, c >> 24);  // The night sky has its own colours.
        out[x] = (uint32)((c >> 16 & 0xff) * local.r >> 8) << 16 |
                 (uint32)((c >> 8 & 0xff) * local.g >> 8) << 8 | (uint32)((c & 0xff) * local.b >> 8);
      }
    }
  }
}
// Compose each zone while its PPU, extra rows, lighting and player slots
// still belong together. Keep the finished canvas for paused redraws.
static uint32 g_panes[2 * kLocalCoopBaseRows][2 * kGameMenuMaxWidth];
static int g_pane_width;
static uint64 g_zone_start;

static void DrawPane(int slot, OwPane dst, OwPane src, int rows) {
  uint8 *pixels = (uint8 *)&g_panes[dst.y][dst.x];
  int pitch = sizeof(g_panes[0]);
  if (dst.w == src.w && dst.h == src.h) {
    for (int y = 0; y < dst.h; y++)
      memcpy(pixels + y * pitch, CoopSourceRow(g_my_pixels, src.y + y, rows) + src.x, dst.w * 4);
  } else {
    ScaleCoopPixels(g_my_pixels, pixels, pitch, dst.w, dst.h, src.x, src.y,
                    (double)src.w / dst.w, (double)src.h / dst.h, src.x, src.x + src.w, rows, false);
  }
  if (g_menu.scanlines)
    for (int y = 1; y < dst.h; y += 2) {
      uint32 *line = (uint32 *)(pixels + y * pitch);
      for (int x = 0; x < dst.w; x++)
        line[x] = DimPixel(line[x], g_menu.scanlines == 1 ? 222 : 174);
    }
  if (OwWorldOn() && g_ow.booted)
    OwTintFrame(pixels, pitch, dst.w, dst.h, 1, &src, NULL);
  if (g_ow.booted) {
    src.x -= kPpuExtraLeftRight;
    OwPaneDraw(pixels, pitch, slot, dst.w, src);
  }
}

static uint8 g_zone_pixels[2][sizeof(g_pixels)];
static void ZonesDraw(int panes) {
  if (!g_ow_hidden_draw && !g_coop && g_simultaneous_coop) {
    for (int s = 0; s < OwZoneSlots(); s++) {
      OwInputObserve(s);
      // A detached controller needs its own waiting notice even before the party separates.
      if (OwZoneSlots() == g_simultaneous_players && OwInputWaiting(OwZonePlayer(s)))
        panes = g_simultaneous_players;
    }
  }
  if (!g_ow_hidden_draw) {
    g_ow_online_crop = (OwPane){0};
    if (g_coop && g_ow.booted && OwWorldOn() && misc_game_mode == 0x14) {
      // Slots change on splits and merges. Resolve the local seat in the
      // zone being rendered, before topology changes for the next frame.
      for (int s = 0; s < OwZoneSlots(); s++) {
        if (OwZonePlayer(s) != OwZoneLocalPlayer()) continue;
        // Where he is drawn: player_xpos has already moved on to the next frame.
        int x = (int16)*(uint16 *)SmwPlayerCtxByte(s, &player_current_xpos) + 8 - (int16)mirror_current_layer1_xpos;
        int y = (int16)*(uint16 *)SmwPlayerCtxByte(s, &player_current_ypos) + 16 - (int16)mirror_current_layer1_ypos;
        OwPane view = OwFollowCrop(g_snes_width, SmwOwZoomPct(), kPpuBufferWidth, kLocalCoopExtraRowsMax,
                                   x + kPpuExtraLeftRight, y);
        int extra = kPpuExtraLeftRight - IntMin(view.x, kPpuBufferWidth - view.x - view.w);
        PpuSetViewport(g_my_ppu, kPpuExtraLeftRight, IntMax(1, extra), g_menu.hud_edges);
        view.x -= kPpuExtraLeftRight;
        g_ow_online_crop = view;
        // The sky follows this view, not the camera the players share.
        uint16 sky_x = g_ppu->hScroll[1], sky_y = g_ppu->vScroll[1];
        g_ow_view_dx = view.x + view.w / 2 - 128;
        g_ow_view_dy = view.y + view.h / 2 - g_snes_height / 2;
        g_ow_view_margin = (view.h - g_snes_height + 1) / 2;
        SmwDrawPpuFrameRows(IntMax(0, -view.y), IntMax(0, view.y + view.h - g_snes_height));
        g_ow_view_dx = g_ow_view_dy = g_ow_view_margin = 0;
        g_ppu->hScroll[1] = sky_x, g_ppu->vScroll[1] = sky_y;
        return;
      }
    }
  }
  if (!panes || g_ow_hidden_draw) {
    if (!g_ow_hidden_draw) {
      if (g_pane_width) OwInputMouseLeave();
      g_pane_width = 0;
    }
    SetPpuViewports();
    g_rtl_game_info->draw_ppu_frame();
    return;
  }
  if (g_pane_width != g_snes_width) OwInputMouseLeave();
  int slots = OwZoneSlots(), extra = 1, rows = 0;
  OwPane dst[kOwPlayers], src[kOwPlayers];  // With eight players there are no panes.
  // Keep the zone camera for a lone player, with a safety margin for the
  // shorter half view. Shared cameras pan per player within the PPU buffer.
  int margin = OwWorldOn() && misc_game_mode == 0x14 ? kLocalCoopBaseRows / 2 : 0;
  for (int s = 0; s < slots; s++) {
    dst[s] = OwPaneFor(panes, OwZonePlayer(s), g_snes_width, g_snes_height);
    int x = kPpuBufferWidth / 2, y = g_snes_height / 2;
    int py = (int16)*(uint16 *)SmwPlayerCtxByte(s, &player_current_ypos) + 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    if (slots > 1) {
      x = kPpuExtraLeftRight + (int16)*(uint16 *)SmwPlayerCtxByte(s, &player_current_xpos) + 8 - (int16)mirror_current_layer1_xpos;
      y = py;
    } else if (dst[s].w > g_snes_width) {
      y = IntMax(py - 48, IntMin(y, py + 48));
    }
    src[s] = OwPaneCrop(dst[s], kPpuBufferWidth, margin, x, y);
    int right = kPpuBufferWidth - src[s].x - src[s].w;
    extra = IntMax(extra, kPpuExtraLeftRight - IntMin(src[s].x, right));
    rows = IntMax(rows, IntMax(-src[s].y, src[s].y + src[s].h - g_snes_height));
  }
  PpuSetViewport(g_my_ppu, kPpuExtraLeftRight, extra, g_menu.hud_edges);
  SmwDrawPpuFrameRows(rows, rows);
  for (int s = 0; s < slots; s++)
    DrawPane(s, dst[s], src[s], rows);
  g_pane_width = g_snes_width;
}

static void CopyPanes(uint8 *pixels, int pitch) {
  for (int y = 0; y < 2 * g_snes_height; y++) {
    uint32 *line = (uint32 *)(pixels + y * pitch);
    if (g_pane_width == g_snes_width) {
      memcpy(line, g_panes[y], 2 * g_snes_width * 4);
    } else {  // Framing changed while paused. The next live draw will use the new width.
      for (int x = 0; x < 2 * g_snes_width; x++)
        line[x] = g_panes[y][x * g_pane_width / g_snes_width];
    }
    if (y == g_snes_height - 1 || y == g_snes_height)
      for (int x = 0; x < 2 * g_snes_width; x++) line[x] = 0x211928;
    else if (g_simultaneous_players == 4 || (g_simultaneous_players == 3 && y > g_snes_height))
      line[g_snes_width - 1] = line[g_snes_width] = 0x211928;
  }
}

static void ZonesCapture(void) {
  memcpy(g_zone_pixels[0], g_pixels, sizeof(g_pixels));
  memcpy(g_zone_pixels[1], g_my_pixels, sizeof(g_my_pixels));
}
static void ZonesRestore(void) {
  memcpy(g_pixels, g_zone_pixels[0], sizeof(g_pixels));
  memcpy(g_my_pixels, g_zone_pixels[1], sizeof(g_my_pixels));
}
static void ServerDraw(int panes) {}
static void ServerPixels(void) {}
static const OwZonesHooks kServerHooks = { ServerDraw, ServerPixels, ServerPixels };
static const OwZonesHooks kOwZonesHooks = { ZonesDraw, ZonesCapture, ZonesRestore };

static void DrawPpuFrameWithPerf(bool redraw) {
  // Co-op renders at 2x so the zoomed view can be resampled cleanly.
  int render_scale = g_menu.scanlines || ((g_simultaneous_coop || SmwOwZoomPct() < 100) && g_other_image) ? 2 : 1;
  bool panes = !redraw && g_ow_zones && !g_coop && g_pane_width != 0;
  if (panes) render_scale = 2;
  uint8 *pixel_buffer = 0;
  int pitch = 0;

  g_renderer_funcs.BeginDraw(g_snes_width * render_scale,
                             g_snes_height * render_scale,
                             &pixel_buffer, &pitch);
  if (!pixel_buffer)
    return;
  // The menu blends against existing CPU pixels. Split views arrive precomposed.
  bool gpu = !panes && !redraw && g_other_image && g_ow.booted && OwWorldOn() &&
             !g_menu.open && !g_start.visible && GlWorldReady();
  GlWorld world = {0};
  if (gpu) {
    OwPane view = g_ow_online_crop;
    bool zoomed = g_simultaneous_coop || SmwOwZoomPct() < 100;
    double zoom = zoomed && !view.w ? SmwLocalCoopZoomQ8() / 256.0 : 0;
    double factor = (g_snes_height + 2 * zoom) / g_snes_height;
    world.margin = kLocalCoopExtraRowsMax;
    if (view.w) {
      world.above = IntMax(0, -view.y);
      world.below = IntMax(0, view.y + view.h - g_snes_height);
    } else if (zoomed) {
      world.above = world.below = SmwLocalCoopZoomRows();
    }
    world.width = kPpuBufferWidth;
    world.height = g_snes_height;
    world.pixels = g_my_pixels;
    if (world.above) world.top = SmwLocalCoopExtraRow(-world.above);
    if (world.below) world.bottom = SmwLocalCoopExtraRow(g_snes_height);
    world.left = view.w ? view.x + kPpuExtraLeftRight : (kPpuBufferWidth - g_snes_width * factor) / 2;
    world.y = view.w ? view.y : -zoom;
    world.dx = (view.w ? (double)view.w / g_snes_width : factor) / render_scale;
    world.dy = (view.w ? (double)view.h / g_snes_height : factor) / (g_menu.scanlines ? 1 : render_scale);
    world.scanline = !g_menu.scanlines ? 0 : g_menu.scanlines == 1 ? 222 : 174;
    world.ambient = (OwTint){256, 256, 256};
    // Reserve 0x01010101 for untouched pixels so black HUD art remains visible.
    memset(pixel_buffer, 1, pitch * g_snes_height * render_scale);
  } else if (panes) {
    CopyPanes(pixel_buffer, pitch);
  } else if (!redraw) {
    CopyPpuPixels(pixel_buffer, pitch);
  } else if (g_display_perf || g_config.display_perf_title) {
    static float history[64], average;
    static int history_pos;
    uint64 before = SDL_GetPerformanceCounter();
    RtlDrawPpuFrame(pixel_buffer, pitch, g_ppu_render_flags);
    uint64 after = SDL_GetPerformanceCounter();
    float v = (double)SDL_GetPerformanceFrequency() / (after - before);
    average += v - history[history_pos];
    history[history_pos] = v;
    history_pos = (history_pos + 1) & 63;
    g_curr_fps = average * (1.0f / 64);
  } else if (getenv("SMW_OW_ZOOM_TIME")) {  // Spike 091: mean ms in RtlDrawPpuFrame over each 600 frames.
    static double total;
    static int count;
    uint64 before = SDL_GetPerformanceCounter();
    RtlDrawPpuFrame(pixel_buffer, pitch, g_ppu_render_flags);
    total += (double)(SDL_GetPerformanceCounter() - before) * 1000.0 / SDL_GetPerformanceFrequency();
    if (++count == 600) {
      printf("draw ms/frame (600 frames): %.3f\n", total / count);
      fflush(stdout);
      total = 0, count = 0;
    }
  } else {
    RtlDrawPpuFrame(pixel_buffer, pitch, g_ppu_render_flags);
  }
  if (g_display_perf && redraw)
    RenderNumber(pixel_buffer + pitch * render_scale, pitch, g_curr_fps, render_scale == 4);

  if (g_got_mismatch_count)
    RenderNumber(pixel_buffer + pitch * render_scale, pitch, g_got_mismatch_count, render_scale == 4);

  if (!panes && OwWorldOn() && g_ow.booted)  // Ticket 108: the day/night tint, before the HUD overlays below.
  {
    OwPane view = g_ow_online_crop;
    view.x += kPpuExtraLeftRight;
    OwTintFrame(pixel_buffer, pitch, g_snes_width, g_snes_height, render_scale, view.w ? &view : NULL, gpu ? &world : NULL);
  }
  if (!panes && g_ow.active && g_ow.booted) {  // Draw the live zone in slot order.
    int local = g_coop ? CoopLocalPlayer(g_coop) : -1;
    int first = local < 0 ? 0 : local, count = g_coop ? 1 : g_simultaneous_coop ? g_simultaneous_players : 1;
    if (g_ow_zones) {
      first = 0;
      count = OwZoneSlots();
    }
    OwHudDraw(pixel_buffer, pitch, g_snes_width, render_scale, first, count, local);
    for (int p = first; p < first + count; p++)
      OwInvUiDraw(pixel_buffer, pitch, g_snes_width, render_scale, p);
    OwMapDraw(pixel_buffer, pitch, g_snes_width, render_scale, local, g_coop ? kOwPlayers : g_simultaneous_coop ? g_simultaneous_players : 1);
  }
  CoopLobbyInfo lobby;
  if (g_start.visible)
    StartDraw(pixel_buffer, pitch, g_snes_width, render_scale, &g_menu, g_found_name);
  if (g_menu.open) {
    GameMenuInfo info = GetGameMenuInfo();
    GameMenuDraw(&g_menu, &info, pixel_buffer, pitch, g_snes_width, render_scale);
  } else if (g_coop && CoopLobby(g_coop, &lobby)) {
    GameMenuDrawLobby(&g_menu, pixel_buffer, pitch, g_snes_width, render_scale, &lobby);
  } else if (!g_start.visible && SmwLevelPauseState()) {
    GameMenuDrawPauseHint(&g_menu, pixel_buffer, pitch, g_snes_width, render_scale, SmwLevelPauseState() == 2);
  } else if (!g_start.enabled && g_found_name && !g_coop && SmwAtTitleScreens()) {
    GameMenuDrawJoinHint(&g_menu, pixel_buffer, pitch, g_snes_width, render_scale, g_found_name);
  }
  const char *news = g_coop && !g_menu.open && g_ow.booted ? CoopNotice(g_coop) : NULL;
  if (news)
    GameMenuDrawNotice(pixel_buffer, pitch, g_snes_width, render_scale, news);
  if (g_coop && !g_menu.open && g_ow.booted) OwSayDraw(pixel_buffer, pitch, g_snes_width, render_scale);
  OwConsoleDraw(pixel_buffer, pitch, g_snes_width, render_scale);
  if (gpu) GlWorldCompose(&world, FrameDumpPending());
  if (g_zone_start) {  // Simulation through composition, excluding frame dumps and vsync.
    static double total;
    static int count;
    total += (double)(SDL_GetPerformanceCounter() - g_zone_start) * 1000.0 / SDL_GetPerformanceFrequency();
    g_zone_start = 0;
    if (++count == 600) {
      printf("zones ms/frame (600 frames): %.3f\n", total / count);
      fflush(stdout);
      total = 0, count = 0;
    }
  }
  // Frame dump (ticket 013): after the port overlays, so it shows what the player sees.
  if (FrameDumpOnDraw(pixel_buffer, (size_t)pitch, g_snes_width, g_snes_height, render_scale)) {
    OwSaveWrite();  // The :quit path skips the normal exit.
    exit(0);
  }  // SMW_SHOT ...:quit: exit with code 0 right after writing.
  g_renderer_funcs.EndDraw();
}

static SDL_mutex *g_audio_mutex;
static uint8 *g_audiobuffer, *g_audiobuffer_cur, *g_audiobuffer_end;
static int g_frames_per_block;
static uint8 g_audio_channels;
static SDL_AudioDeviceID g_audio_device;
void RtlApuLock(void) {
  SDL_LockMutex(g_audio_mutex);
}

void RtlApuUnlock(void) {
  SDL_UnlockMutex(g_audio_mutex);
}

static void SDLCALL AudioCallback(void *userdata, Uint8 *stream, int len) {
  if (SDL_LockMutex(g_audio_mutex)) Die("Mutex lock failed!");
  while (len != 0) {
    if (g_audiobuffer_end - g_audiobuffer_cur == 0) {
      RtlRenderAudio((int16 *)g_audiobuffer, g_frames_per_block, g_audio_channels);
      g_audiobuffer_cur = g_audiobuffer;
      g_audiobuffer_end = g_audiobuffer + g_frames_per_block * g_audio_channels * sizeof(int16);
    }
    int n = IntMin(len, g_audiobuffer_end - g_audiobuffer_cur);
    if (g_sdl_audio_mixer_volume == SDL_MIX_MAXVOLUME) {
      memcpy(stream, g_audiobuffer_cur, n);
    } else {
      SDL_memset(stream, 0, n);
      SDL_MixAudioFormat(stream, g_audiobuffer_cur, AUDIO_S16, n, g_sdl_audio_mixer_volume);
    }
    g_audiobuffer_cur += n;
    stream += n;
    len -= n;
  }
  SDL_UnlockMutex(g_audio_mutex);
}


// State for sdl renderer
static SDL_Renderer *g_renderer;
static SDL_Texture *g_texture;
static SDL_Rect g_sdl_renderer_rect;

static bool SdlRenderer_Init(SDL_Window *window) {
  if (g_config.shader)
    fprintf(stderr, "Warning: Shaders are supported only with the OpenGL backend\n");

  SDL_Renderer *renderer = SDL_CreateRenderer(g_window, -1,
                                              g_config.output_method == kOutputMethod_SDLSoftware ? SDL_RENDERER_SOFTWARE :
                                              SDL_RENDERER_ACCELERATED | (g_coop_enabled ? 0 : SDL_RENDERER_PRESENTVSYNC));
  if (!renderer && g_config.output_method == kOutputMethod_SDL) {
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (renderer) g_config.output_method = kOutputMethod_SDLSoftware;
  }
  if (renderer == NULL) {
    printf("Failed to create renderer: %s\n", SDL_GetError());
    return false;
  }
  SDL_RendererInfo renderer_info;
  SDL_GetRendererInfo(renderer, &renderer_info);
  if (kDebugFlag) {
    printf("Supported texture formats:");
    for (Uint32 i = 0; i < renderer_info.num_texture_formats; i++)
      printf(" %s", SDL_GetPixelFormatName(renderer_info.texture_formats[i]));
    printf("\n");
  }
  g_renderer = renderer;
  if (!g_config.ignore_aspect_ratio)
    SDL_RenderSetLogicalSize(renderer, g_snes_width, g_snes_height);
  if (g_config.linear_filtering)
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "best");

  g_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                kGameMenuMaxWidth * 2, g_snes_height * 2);
  if (g_texture == NULL) {
    printf("Failed to create texture: %s\n", SDL_GetError());
    return false;
  }
  return true;
}

static void SdlRenderer_Destroy(void) {
  SDL_DestroyTexture(g_texture);
  SDL_DestroyRenderer(g_renderer);
}

static void SdlRenderer_BeginDraw(int width, int height, uint8 **pixels, int *pitch) {
  g_sdl_renderer_rect.w = width;
  g_sdl_renderer_rect.h = height;
  if (SDL_LockTexture(g_texture, &g_sdl_renderer_rect, (void **)pixels, pitch) != 0) {
    printf("Failed to lock texture: %s\n", SDL_GetError());
    return;
  }
}

static void SdlRenderer_EndDraw(void) {
  //  uint64 before = SDL_GetPerformanceCounter();
  SDL_UnlockTexture(g_texture);
  //  uint64 after = SDL_GetPerformanceCounter();
  //  float v = (double)(after - before) / SDL_GetPerformanceFrequency();
  //  printf("%f ms\n", v * 1000);
  SDL_RenderClear(g_renderer);
  SDL_RenderCopy(g_renderer, g_texture, &g_sdl_renderer_rect, NULL);
#ifdef SMW_MOBILE
  TouchControlsDraw(g_renderer);
#endif
  SDL_RenderPresent(g_renderer); // vsyncs to 60 FPS?
}

static const struct RendererFuncs kSdlRendererFuncs = {
  &SdlRenderer_Init,
  &SdlRenderer_Destroy,
  &SdlRenderer_BeginDraw,
  &SdlRenderer_EndDraw,
};


void MkDir(const char *s) {
#if defined(_WIN32)
  _mkdir(s);
#else
  mkdir(s, 0755);
#endif
}

static void ClearInputState(void) {
  g_input_state = g_turbo = 0;
  OwInputClear();
  for (int i = 0; i < kMaxLocalPlayers; i++) {
    g_gamepad[i].axis_buttons = 0;
    g_gamepad[i].modifiers = 0;
    memset(g_gamepad[i].last_cmd, 0, sizeof(g_gamepad[i].last_cmd));
  }
}

static void MenuMousePosition(int x, int y, int *menu_x, int *menu_y) {
  if (!g_renderer || g_config.ignore_aspect_ratio) {
    int width, height;
    SDL_GetWindowSize(g_window, &width, &height);
    if (width < 1 || height < 1)
      return;
    if (!g_config.ignore_aspect_ratio) {
      int fitted_width = IntMin(width, height * g_snes_width / g_snes_height);
      int fitted_height = IntMin(height, width * g_snes_height / g_snes_width);
      x -= (width - fitted_width) / 2;
      y -= (height - fitted_height) / 2;
      width = fitted_width;
      height = fitted_height;
    }
    if (width < 1 || height < 1 || x < 0 || y < 0 || x >= width || y >= height)
      return;
    x = x * g_snes_width / width;
    y = y * g_snes_height / height;
  }
  *menu_x = x - (g_snes_width - 256) / 2;
  *menu_y = y;
}

static bool WorldMousePosition(int x, int y, int *mx, int *my) {
  *mx = *my = -4096;
  MenuMousePosition(x, y, mx, my);
  if (!g_pane_width) return true;
  if (OwInputWaiting(0)) return false;
  return OwPanePointer(OwPaneFor(g_simultaneous_players, 0, g_snes_width, g_snes_height), g_snes_width, mx, my);
}

static void SetCoopPacing(bool enabled) {
  if (g_config.output_method == kOutputMethod_OpenGL) {
    SDL_GL_SetSwapInterval(enabled ? 0 : 1);
  }
#if SDL_VERSION_ATLEAST(2, 0, 18)
  else if (g_config.output_method == kOutputMethod_SDL) {
    SDL_RenderSetVSync(g_renderer, enabled ? 0 : 1);
  }
#endif
}

static bool g_host_any_address;

static void LeaveMenuCoop(void) {
  CoopClose(g_coop);
  g_coop = NULL;
  g_coop_enabled = false;
  g_menu.checkpoint_waiting = false;
  g_simultaneous_coop = false;  // As when the offline state was saved: the checkpoint layout depends on it.
  if (g_offline_state.size) {
    if (!RtlLoadCoopCheckpoint(g_offline_state.data, g_offline_state.size))
      RtlReset(0);
    ByteArray_Destroy(&g_offline_state);
  } else {
    MkDir("saves");
    RtlReset(0);
    RtlReadSram();
  }
  SetCoopPacing(false);
  ClearInputState();
  SDL_SetWindowTitle(g_window, kWindowTitle);
}

static void ReturnToStart(const char *message) {
  if (!g_start.joining && g_ow.booted && !OwSaveWrite()) {
    if (!message) {
      strcpy(g_menu.notice, "COULD NOT SAVE - TRY AGAIN");
      return;
    }
    message = "CONNECTION LOST - SAVE FAILED";
  }
  if (g_start.fresh && !g_ow.booted)
    OwTrashWorld(g_start.seed);  // Hosting it failed. It would be listed as damaged.
  g_start.fresh = false;
  CoopClose(g_coop);
  g_coop = NULL;
  if (g_coop_enabled) SetCoopPacing(false);
  g_coop_enabled = g_simultaneous_coop = g_paused = false;
  OwZonesReset();
  g_pane_width = 0;
  OwSaveReset();
  OwStoreFree(&g_ow.edits);
  memset(&g_ow, 0, sizeof(g_ow));
  OwHudReset();
  GameMenuClose(&g_menu);
  g_menu.at_start = true;
  g_menu.tab = g_menu.row = 0;
  g_menu.notice[0] = 0;
  ClearInputState();
  SDL_SetWindowTitle(g_window, kWindowTitle);
  StartShow(message);
}

static void BeginWorld(StartAction action) {
  bool online = action == StartHost || action == StartCreateHost || action == StartJoin;
  bool joining = action == StartJoin;
  if (online && !GetGameMenuInfo().can_connect) {
    StartShow("CO-OP UNAVAILABLE");
    return;
  }
  if (joining && !*g_menu.address && !g_found_name) {
    StartShow("NO HOST FOUND - ENTER ADDRESS");
    return;
  }
  // Use the same layout as the boot checkpoint, before enabling the world or its zones.
  g_simultaneous_coop = true;
  bool restored = RtlLoadCoopCheckpoint(g_start_state.data, g_start_state.size);
  g_simultaneous_coop = false;
  if (!restored) {
    StartShow("CANNOT RESET SESSION");
    return;
  }
  g_start.visible = g_menu.at_start = false;
  g_start.joining = joining;
  g_start.fresh = action == StartCreate || action == StartCreateHost;
  g_ow.active = !joining;
  g_ow.seed = joining ? 0 : g_start.seed;
  g_ow.satchels.difficulty = joining ? 0 : g_start.difficulty;
  g_ow.pvp = 0;
  memset(g_ow.look, 0, sizeof(g_ow.look));
  memset(g_ow.extra, 0, sizeof(g_ow.extra));
  memset(g_ow.emote, 0, sizeof(g_ow.emote));
  g_ow.folks.spare = g_config.spare_villagers;
  OwSaveSetJoiner(joining);
  OwSaveChooseWorld(g_start.fresh ? g_start.world_size : kOwRulesNow, g_start.fresh && g_start.slopes);
  OwSaveChooseDifficulty(joining ? -1 : (int)g_start.difficulty);
  OwInputStart(online ? 1 : g_start.players);
  if (!online) {
    g_simultaneous_players = g_start.players;
    g_simultaneous_coop = g_start.players > 1;
    SmwPlayerSetupDefaults(g_start.players, g_simultaneous_coop);
  }
  ClearInputState();
  RtlReset(0);
  if (online) {
    SmwPlayerSetupDefaults(joining ? 2 : kOwPlayers, true);
    bool auto_join = joining && !*g_menu.address;
    g_coop = CoopOpen(!joining, auto_join ? g_found_address : joining ? g_menu.address : "",
                      auto_join ? g_found_port : g_menu.port, NULL);
    if (!g_coop) {
      ReturnToStart("CANNOT OPEN CO-OP");
      return;
    }
    if (!joining) CoopPassword(g_coop, g_menu.password);
    g_coop_enabled = true;
    g_snes->disableRender = false;
    SetCoopPacing(true);
  }
}

static void ApplyGameMenuAction(GameMenuAction action) {
  switch (action) {
  case kMenuWindowChanged:
    g_snes_width = GameMenuWidth(&g_menu);
    UpdateNativeViewport();
    g_config.ignore_aspect_ratio = g_allow_stretched_original && !g_menu.framing;
    if (g_renderer)
      SDL_RenderSetLogicalSize(g_renderer, g_config.ignore_aspect_ratio ? 0 : g_snes_width,
                                         g_config.ignore_aspect_ratio ? 0 : g_snes_height);
    g_current_window_scale = g_menu.scale;
    ChangeWindowScale(0);
    break;
  case kMenuDifficulty:
    g_ow.satchels.difficulty = g_menu.difficulty;
    break;
  case kMenuPvp:
    if (!g_coop) g_ow.pvp = !g_ow.pvp;
    else OwConsoleSend(g_ow.pvp ? "PVP OFF" : "PVP ON");
    break;
  case kMenuHudChanged:
    UpdateNativeViewport();
    break;
  case kMenuFullscreen:
    HandleCommand(kKeys_Fullscreen, true);
    break;
  case kMenuSave:
  case kMenuLoad: {
    bool save = action == kMenuSave;
    bool local_coop = GetGameMenuInfo().local_coop;
    bool ok = local_coop ? (save ? RtlSaveLocalCoopCheckpoint() : RtlLoadLocalCoopCheckpoint(g_menu.slot % (kCoopOlderCheckpoints + 1))) :
              RtlSaveLoad(save ? kSaveLoad_Save : kSaveLoad_Load, g_menu.slot);
    snprintf(g_menu.notice, sizeof(g_menu.notice), "%s",
             local_coop ? (ok ? (save ? "CHECKPOINT SAVED" : "CHECKPOINT LOADED") :
                                (save ? "CANNOT SAVE HERE" : "NO CHECKPOINT FOR THIS PARTY")) :
             ok ? (save ? "SNAPSHOT SAVED" : "SNAPSHOT LOADED") :
                  (save ? "COULD NOT SAVE SNAPSHOT" : "SNAPSHOT SLOT UNAVAILABLE"));
    break;
  }
  case kMenuHost:
  case kMenuJoin:
#ifndef __SWITCH__
  {
    SmwPlayerSetupStopJoining();
    g_simultaneous_coop = false;  // The host's party and kind of play come with the session.
    // The menu's address is usually a host to join: hosting from the player select listens on every network.
    const char *address = g_host_any_address ? "" : g_menu.address, *port = g_menu.port;
    if (action == kMenuJoin && !*address) {  // Auto: the game found on the network.
      if (!g_found_name) {
        strcpy(g_menu.notice, "NO GAME FOUND ON THE NETWORK");
        break;
      }
      address = g_found_address, port = g_found_port;
    }
    if (strncmp(g_menu.campaign, "campaigns/", 10) == 0)
      MkDir("campaigns");
    RtlSaveCoopCheckpoint(&g_offline_state);
    RtlReset(0);
    g_coop = CoopOpen(action == kMenuHost, address, port, g_menu.campaign);
    if (g_coop) {
      g_coop_enabled = true;
      g_snes->disableRender = false;
      g_paused = false;
      g_menu.row = 0;
      SetCoopPacing(true);
      ClearInputState();
    } else {
      LeaveMenuCoop();
      strcpy(g_menu.notice, "COULD NOT OPEN CO-OP");
    }
  }
#endif
    break;
  case kMenuReturn:
    ReturnToStart(NULL);
    break;
  case kMenuDisconnect:
    if (g_start.enabled) {
      ReturnToStart(NULL);
      break;
    }
    LeaveMenuCoop();
    g_menu.row = 0;
    strcpy(g_menu.notice, "DISCONNECTED");
    break;
  case kMenuGoBack:
    if (CoopGoBack(g_coop, g_menu.slot % (kCoopOlderCheckpoints + 1)))
      GameMenuClose(&g_menu);
    else
      strcpy(g_menu.notice, "ONLY THE HOST, TO A SAVED CHECKPOINT");
    break;
  case kMenuCheckpoint: {
    GameMenuInfo info = GetGameMenuInfo();
    g_menu.checkpoint_waiting = CoopRequestCheckpoint(g_coop);
    g_menu.checkpoint_after = info.saved_frame;
    strcpy(g_menu.notice, g_menu.checkpoint_waiting ?
           "CHECKPOINT REQUESTED" : "AVAILABLE DURING YOUR LEVEL TURN");
    break;
  }
  case kMenuNone:
    break;
  }
}

#ifndef SMW_MOBILE  // Android and iOS start the game through SDL_main.
#undef main
#endif
// SMW_OW_SCRIPT=1|2: scripted local pad (walk, dig forward, dig down, jump) for online open-world tests; one step per call.
// SMW_OW_SCRIPT=4|5: 1|2 plus inventory buttons.
// SMW_OW_SCRIPT=6: placing check (see below).
// SMW_OW_SCRIPT=8|9: host|joiner run right forever, jumping and digging down every 300|200 frames, to cross re-bases (ticket 021).
// SMW_OW_SCRIPT=7: inventory screen check (use SMW_OW_GIVE=1): L+R open, Y pick up slot 0, down, Y drop in the bag, Y, up, right x3, Y drop in slot 3, hold B to close; prints the slots and Mario's y.
// SMW_OW_SCRIPT=3: inventory check (dig down, dig, place, dig, place); then R, L+R (open), X while open (ignored), L then R 3 frames later (close); prints player 0's selection and first two slots at steps 500 and 700.
// SMW_OW_SCRIPT=10: equip cell check (use SMW_OW_GIVE=1): L+R open, down, Y pick the mushroom in slot 8, down x3 to the equip cell, Y drop it there, hold B to close; prints open/cursor/held/equip.
// SMW_OW_SCRIPT=11: dig check (ticket 037): walk right holding Y for 60 frames (a held Y never mines), stop, then a
//   fresh Y press with down held mines the tile under the feet; prints the mine state and the tile every 20 frames.
// SMW_OW_SCRIPT=12: crafting page check (ticket 039, use SMW_OW_GIVE=1): L+R open, lone R flips to crafting, Down/Up
//   move the recipe cursor, Y crafts the bench; prints page/rcursor and the inventory every 20 frames.
// SMW_OW_SCRIPT=13: place-adjacent check (ticket 041): an X tap next to the ground places, then a jump and an X tap
//   in mid-air is refused (no neighbour); prints Mario's position at both taps.
// SMW_OW_SCRIPT=23: fireball check (ticket 124, use SMW_OW_EQUIP=18): walk right and tap Y every 20 frames (no down:
//   holding down ducks, and SMW refuses the fireball while ducking); with SMW_OW_LOG the melts are logged.
// SMW_OW_SCRIPT=3: inventory check (dig down, dig, place, dig, place); then R, L+R (open), X while open (ignored), L then R 3 frames later (close); prints player 0's selection and first two slots at steps 500 and 700.
// SMW_OW_SCRIPT=15: track the first armed Goomba or Koopa ahead and jump onto it; with SMW_OW_ENEMY_HP
// and SMW_OW_LOG this checks enemy HP (ticket 053).
// SMW_OW_SCRIPT=24: sleep check (ticket 126; use SMW_OW_FINDVILLAGE=1 SMW_OW_CLOCK=24000): walk left from the
//   village spawn to the bed in house 0, tap Up at night; prints the clock before and after the jump to dawn.
static OwPad g_script_aim;  // The aim that goes with the script pad.

static OwPad OwScriptRecord(uint32 pad) {
  OwPad ow = OwPadFromScript(pad);
  OwInputExtent(&ow);
  if (g_script_aim.cell) ow.cell = g_script_aim.cell;
  ow.act |= g_script_aim.act, ow.ax = g_script_aim.ax, ow.ay = g_script_aim.ay;
  return ow;
}

// SMW_OW_SCRIPT=30: synthetic mouse, key and wheel events, to test the way from the window to the simulation at any
// zoom, window size and width. Use SMW_OW_GIVE=1.
static void PushMouse(uint32 type, int button, int x, int y) {  // At picture pixel (x, y), as MenuMousePosition gives.
  int w, h;
  SDL_GetWindowSize(g_window, &w, &h);
  int fw = g_config.ignore_aspect_ratio ? w : IntMin(w, h * g_snes_width / g_snes_height);
  int fh = g_config.ignore_aspect_ratio ? h : IntMin(h, w * g_snes_height / g_snes_width);
  SDL_Event e = { .type = type };
  int wx = (w - fw) / 2 + (2 * (x + (g_snes_width - 256) / 2) + 1) * fw / (2 * g_snes_width);
  int wy = (h - fh) / 2 + (2 * y + 1) * fh / (2 * g_snes_height);
  if (type == SDL_MOUSEMOTION) {
    e.motion.windowID = SDL_GetWindowID(g_window);
    e.motion.x = wx, e.motion.y = wy;
  } else {
    e.button.windowID = SDL_GetWindowID(g_window);
    e.button.button = button;
    e.button.state = type == SDL_MOUSEBUTTONDOWN;
    e.button.x = wx, e.button.y = wy;
  }
  SDL_PushEvent(&e);
}

static void PushKey(SDL_Keycode key, bool down) {
  SDL_Event e = { .type = down ? SDL_KEYDOWN : SDL_KEYUP };
  e.key.windowID = SDL_GetWindowID(g_window);
  e.key.keysym.sym = key;
  SDL_PushEvent(&e);
}

// SMW_OW_SCRIPT=31 (keys) and 32 (controller 1, through its handlers) with SMW_OW_SPAWN=id,x,y: stun the spawned
// enemy, run into it to pick it up, carry it and throw it. 32 also aims, mines and places with the stick and triggers.
static void HandleGamepadInput(GamepadInfo *gi, int button, bool pressed);
static void HandleGamepadAxisInput(GamepadInfo *gi, int axis, Sint16 value);
static void OwCarryScript(unsigned tick, bool pad) {
  static int k = -1, carried;
  GamepadInfo *gi = &g_gamepad[0];
  for (int i = 0; i < 12 && k < 0 && tick > 370; i++)
    if (spr_current_status[i] == 8)
      k = i;
  // Hold it stunned where it stands, until it is carried. After the first self-check, whose replay has no such write.
  if (k >= 0 && !carried && tick > 370) {
    if (spr_current_status[k] == 11) {
      carried = tick;
      printf("ow carry t%u: slot %d id %02x picked up\n", tick, k, spr_spriteid[k]);
    } else {
      spr_current_status[k] = 9;
      spr_decrementing_table1540[k] = 255;
    }
  }
  if (tick == 380) {
    if (pad) {
      HandleGamepadInput(gi, kGamepadBtn_X, true);
      HandleGamepadAxisInput(gi, SDL_CONTROLLER_AXIS_LEFTX, 30000);
    } else {
      PushKey(SDLK_LSHIFT, true), PushKey(SDLK_d, true);
    }
  }
  if (!carried && tick == 600)
    printf("ow carry t%u: FAIL, never picked up (slot %d status %d)\n", tick, k, k < 0 ? 0 : spr_current_status[k]);
  if (carried && tick == carried + 30u) {
    printf("ow carry t%u: status %d, letting go\n", tick, spr_current_status[k]);
    if (pad)
      HandleGamepadInput(gi, kGamepadBtn_X, false);
    else
      PushKey(SDLK_LSHIFT, false);
  }
  if (carried && tick == carried + 34u) {
    printf("ow carry t%u: status %d speed %d\n", tick, spr_current_status[k], (int8)spr_xspeed[k]);
    if (pad)
      HandleGamepadAxisInput(gi, SDL_CONTROLLER_AXIS_LEFTX, 0);
    else
      PushKey(SDLK_d, false);
  }
  if (pad) {
    static const struct { uint16 tick; uint8 axis; int16 value; } kAxes[] = {
      {200, SDL_CONTROLLER_AXIS_RIGHTX, 15000}, {200, SDL_CONTROLLER_AXIS_RIGHTY, 9000},  // Two right, one down.
      {210, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 30000}, {240, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 0},
      {250, SDL_CONTROLLER_AXIS_TRIGGERLEFT, 30000}, {254, SDL_CONTROLLER_AXIS_TRIGGERLEFT, 0},
      {260, SDL_CONTROLLER_AXIS_RIGHTX, 0}, {260, SDL_CONTROLLER_AXIS_RIGHTY, 0} };
    for (size_t i = 0; i < sizeof(kAxes) / sizeof(kAxes[0]); i++)
      if (kAxes[i].tick == tick)
        HandleGamepadAxisInput(gi, kAxes[i].axis, kAxes[i].value);
    if (tick == 230 || tick == 258 || tick == 265)
      printf("ow pad t%u: aimed %d at %d,%d tile %d, slot 1 %dx%d\n", tick, g_ow.acts[0].aimed, g_ow.acts[0].wx - g_ow.window_x0 - ((player_xpos + 8) >> 4),
             g_ow.acts[0].wy - g_ow.window_y0 - ((player_ypos + 24) >> 4), OwTileAt(g_ow.window_x0 + ((player_xpos + 8) >> 4) + 2, ((player_ypos + 24) >> 4) + 1), g_ow.inv[0].item[0], g_ow.inv[0].count[0]);
    static const struct { uint16 tick; uint8 button; } kTaps[] = {  // Next slot; inventory, right, crafting tab, down; close.
      {270, kGamepadBtn_R1}, {285, kGamepadBtn_Y}, {290, kGamepadBtn_DpadRight}, {296, kGamepadBtn_R1}, {300, kGamepadBtn_DpadDown}, {308, kGamepadBtn_A} };
    for (size_t i = 0; i < sizeof(kTaps) / sizeof(kTaps[0]); i++)
      if (kTaps[i].tick == tick || kTaps[i].tick + 2 == tick)
        HandleGamepadInput(gi, kTaps[i].button, kTaps[i].tick == tick);
    if (tick == 294 || tick == 305 || tick == 315)
      printf("ow pad t%u: sel %d open %d page %d cur %d row %d\n", tick, g_ow.inv[0].selected, g_ow.inv[0].open, g_ow.inv[0].page, g_ow.inv[0].cursor, g_ow.inv[0].rcursor);
    if (tick == 320)  // Start opens the pause menu and closes it; left open, the game would stop here.
      for (int i = 0; i < 2; i++)
        SDL_PushEvent(&(SDL_Event){ .cbutton = { .type = SDL_CONTROLLERBUTTONDOWN, .button = SDL_CONTROLLER_BUTTON_START, .state = SDL_PRESSED } });
  }
  fflush(stdout);
}

static void ClickAt(int x, int y) {
  PushMouse(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, x, y);
  PushMouse(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, x, y);
}

// SMW_OW_GIVE=1, seed 1. Move dirt, split it, quick-move the half,
// equip the mushroom, make a bench and pin the map through real devices.
static void PackScript(unsigned tick, bool mouse) {
  if (tick < 260 || tick > 640) return;
  if (mouse) {
    switch (tick) {
    case 260: ClickAt(10, 188); break;
    case 280: PushMouse(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 20, 45); break;
    case 300: PushMouse(SDL_MOUSEMOTION, 0, 64, 45); break;
    case 310: PushMouse(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 64, 45); break;
    case 320:
      PushMouse(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 64, 45);
      PushMouse(SDL_MOUSEBUTTONUP, SDL_BUTTON_RIGHT, 64, 45);
      break;
    case 330: ClickAt(216, 199); break;
    case 340: ClickAt(86, 45); break;
    case 350: ClickAt(195, 199); break;
    case 400: ClickAt(20, 67); break;
    case 440: ClickAt(200, 43); break;
    case 450: ClickAt(107, 21); break;
    case 470: ClickAt(162, 59); break;
    case 480: ClickAt(153, 21); break;
    case 490: ClickAt(156, 199); break;
    case 500: ClickAt(211, 21); break;
    // Reopen and close with the half-stack still picked up.
    case 520: ClickAt(10, 188); break;
    case 540: ClickAt(64, 45); break;
    case 560: ClickAt(211, 21); break;
    // Esc closes the map, not the game under it.
    case 590: case 592: PushKey(SDLK_m, tick == 590); break;
    case 620: case 622: PushKey(SDLK_ESCAPE, tick == 620); break;
    }
  } else {
    static const int buttons[] = {
      kGamepadBtn_Y, kGamepadBtn_B, kGamepadBtn_DpadRight, kGamepadBtn_DpadRight, kGamepadBtn_B,
      kGamepadBtn_Y, kGamepadBtn_B, kGamepadBtn_DpadRight, kGamepadBtn_B, kGamepadBtn_X,
      kGamepadBtn_DpadLeft, kGamepadBtn_DpadLeft, kGamepadBtn_DpadLeft, kGamepadBtn_DpadDown,
      kGamepadBtn_B, kGamepadBtn_DpadDown, kGamepadBtn_DpadDown, kGamepadBtn_DpadDown, kGamepadBtn_B,
      kGamepadBtn_R1, kGamepadBtn_B, kGamepadBtn_R1, kGamepadBtn_B, kGamepadBtn_A
    };
    unsigned i = (tick - 260) / 10;
    if (i < sizeof(buttons) / sizeof(*buttons) && tick % 10 <= 1)
      HandleGamepadInput(&g_gamepad[0], buttons[i], tick % 10 == 0);
  }
  if (tick % 10 == 6) {
    const OwInv *v = &g_ow.inv[0];
    printf("ow pack %u open %d page %d cursor %d carry %d dirt %d/%d/%d total %d equip %d bench %d map %d pin %d menu %d\n",
           tick, v->open, v->page, v->cursor, g_ow.acts[0].pack.amount, v->count[2], v->count[3], v->count[11],
           OwInvCount(v, kOwDirt), v->equip, OwInvCount(v, kOwBench), g_ow.map.cursor[0].open, g_ow.map.explored.pin_y[0], g_menu.open);
    fflush(stdout);
  }
}

static void OwDeviceScript(unsigned tick) {
  enum { kPoint, kDown, kUp, kClickAt, kKeyDown, kKeyUp, kWheel, kShow };
  // kPoint: a tile from the player's. kClickAt: a picture pixel, left button.
  static const struct { uint16 tick; uint8 what; int a, b; } kSteps[] = {
    {200, kPoint, 2, 1}, {205, kDown, SDL_BUTTON_LEFT}, {245, kUp, SDL_BUTTON_LEFT}, {246, kShow},      // Mines the ground.
    {250, kDown, SDL_BUTTON_RIGHT}, {252, kUp, SDL_BUTTON_RIGHT}, {256, kShow},                         // Puts dirt there.
    {260, kPoint, 7, 2}, {262, kDown, SDL_BUTTON_LEFT}, {295, kUp, SDL_BUTTON_LEFT}, {296, kShow},      // Out of reach.
    {300, kPoint, 0, 4}, {302, kDown, SDL_BUTTON_LEFT}, {335, kUp, SDL_BUTTON_LEFT}, {336, kShow},      // Buried.
    {340, kWheel, -1}, {345, kShow}, {350, kKeyDown, SDLK_5}, {351, kKeyUp, SDLK_5}, {355, kShow},      // Slots 2 and 5.
    {360, kKeyDown, SDLK_e}, {362, kKeyUp, SDLK_e}, {370, kClickAt, 20, 45}, {375, kShow},      // Takes slot 1.
    {380, kClickAt, 64, 67}, {385, kShow}, {390, kKeyDown, SDLK_c}, {392, kKeyUp, SDLK_c},
    {400, kClickAt, 160, 61}, {405, kShow}, {410, kWheel, -1}, {414, kWheel, -1}, {420, kShow},                        // Bench; two rows down.
    {430, kKeyDown, SDLK_c}, {432, kKeyUp, SDLK_c}, {440, kShow},
    {450, kKeyDown, SDLK_LSHIFT}, {450, kKeyDown, SDLK_d}, {490, kShow}, {500, kKeyUp, SDLK_d}, {500, kKeyUp, SDLK_LSHIFT},
    {520, kKeyDown, SDLK_SPACE}, {530, kShow}, {532, kKeyUp, SDLK_SPACE},
  };
  static int tx, ty;
  int left = (int16)mirror_current_layer1_xpos, top = (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
  for (size_t i = 0; i < sizeof(kSteps) / sizeof(kSteps[0]); i++) {
    int a = kSteps[i].a, b = kSteps[i].b;
    if (kSteps[i].tick != tick)
      continue;
    static int mx, my;
    switch (kSteps[i].what) {
    case kPoint:
      OwAimAnchor((int16)player_xpos, (int16)player_ypos, &tx, &ty);
      tx += a, ty += b;
      OwScreenToCanvas(g_snes_width, SmwLocalCoopZoomQ8(), tx * 16 + 8 - left, ty * 16 + 8 - top, &mx, &my);
      PushMouse(SDL_MOUSEMOTION, 0, mx, my);
      break;
    case kDown: PushMouse(SDL_MOUSEBUTTONDOWN, a, mx, my); break;
    case kUp: PushMouse(SDL_MOUSEBUTTONUP, a, mx, my); break;
    case kClickAt: ClickAt(a, b); break;
    case kKeyDown: PushKey(a, true); break;
    case kKeyUp: PushKey(a, false); break;
    case kWheel: {
      SDL_Event e = { .type = SDL_MOUSEWHEEL };
      e.wheel.windowID = SDL_GetWindowID(g_window);
      e.wheel.y = a;
      e.wheel.preciseY = a;  // The one that sdl2-compat reads.
      SDL_PushEvent(&e);
      break;
    }
    case kShow: {
      const OwInv *v = &g_ow.inv[0];
      const OwActs *act = &g_ow.acts[0];
      printf("ow devices t%u: aim %d,%d want %d,%d tile %d | sel %d open %d page %d cur %d row %d held %dx%d s0 %dx%d s10 %dx%d | speed %d air %d\n",
             tick, act->wx - g_ow.window_x0, act->wy - g_ow.window_y0, tx, ty, OwTileAt(g_ow.window_x0 + tx, ty), v->selected, v->open,
             v->page, v->cursor, v->rcursor, v->hitem, v->hcount, v->item[0], v->count[0], v->item[10], v->count[10],
             (int8)player_xspeed, player_in_air_flag);
      fflush(stdout);
    }
    }
  }
}

// Ticket 160. All start in a village with the trader's favourite in slot 1, a copper sword, a boomerang and bombs after it and 500 coins; use SMW_OW_LOG=1.
// Ticket 190. SMW_OW_SCRIPT=196: plant the banner, trade with whoever comes, take a wall out of their house, hear the complaint, see them go
//   (SMW_OW_CLOCK_JUMP=500:36000,620:36000,1420:36000,1600:36000,1640:36000). A partner stands by.
// SMW_OW_SCRIPT=197: ask the guide of the first village to the town, then visit them there (SMW_OW_CONSOLE="200:tp village;800:tp town").
// SMW_OW_SCRIPT=198: stay in the town and hit whatever comes near.
static bool OwTownScript(int script, unsigned tick, uint32 *pad) {
  enum { kNext = 1, kRight = 0x80, kLeft = 0x40, kClose = 0x100 };
  *pad = 0;
  int slot = 0, player = g_ow_zones ? OwZoneLocalPlayer() : 0;
  while (slot < 3 && OwZonePlayer(slot) != player) slot++;
  if (player && script != 198) return true;
  const OwTown *town = &g_ow.town;
  const OwTalk *talk = &g_ow.dialogue.player[player];
  int x = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos), home = g_ow.window_x0;
  int who = script == 197 && tick < 700 ? kNpcGuide : 0;
  int dx = who < town->count ? (town->left - home) * 16 + town->actors[who].x - x : 0;
  static int near;
  if (tick % 100 == 0) {
    printf("ow people t%u day %u at %d: town %d count %d line %u \"%.20s\" coins %u level %d raid %d hp %d edits %u", tick, g_ow.clock / kOwDayFrames, home + x / 16 - g_ow.spawn_x, town->left, town->count,
           talk->line, OwTalkText(talk->line), g_ow.coins[slot], g_ow.towns.site[0].level, __builtin_popcount(g_ow.raids.sites[0].survivors), g_ow.hp[slot].hp, (unsigned)g_ow.edits.count);
    for (int i = 0; i < town->count; i++) printf(" | %d role %d state %d x %d hp %d", town->actors[i].who % 32, town->actors[i].role, town->actors[i].state, town->actors[i].x / 16, town->actors[i].hp);
    printf("\n"), fflush(stdout);
  }
  if (script == 198) {
    int best = 1 << 20;
    for (int k = 0; k < 12; k++) {
      int d = (int16)GetSprXPos(k) - x;
      if (spr_current_status[k] == 8 && abs(d) < abs(best)) best = d;
    }
    if (tick < 200 || best == 1 << 20) return true;
    *pad = abs(best) > 20 ? best > 0 ? kRight : kLeft : 0;
    if (tick % 50 < 12) *pad |= 1;
    if (tick % 20 < 3) *pad |= kPadBreak, OwPadAim(&g_script_aim, best > 0 ? 1 : -1, 0, 0, 0);
    return true;
  }
  if (script == 196 && tick < 500) {
    int d = (g_ow.spawn_x + 1 - home) * 16 - x;
    if (tick >= 150 && abs(d) > 4) *pad = d > 0 ? kRight : kLeft;
    else if (tick >= 300 && !g_ow.towns.count) *pad = kPadPlace, OwPadAim(&g_script_aim, 2, 0, 0, 0);
    return true;
  }
  if (script == 196 && tick >= 1200 && tick < 1420) {
    int d = (g_ow.spawn_x + 9 - home) * 16 - x;
    if (tick < 1330 && abs(d) > 4) *pad = d > 0 ? kRight : kLeft;
    else if (tick == 1340) *pad = kPadSlot * 2;
    else if (tick == 1360) *pad = kPadBreak, OwPadAim(&g_script_aim, 1, -1, 0, 0);
    return true;
  }
  unsigned start = script == 197 ? tick < 700 ? 280 : 960 : tick < 1200 ? 700 : 1440, t = tick - start;
  if (tick < start || t > 400) return true;
  if (t < 100 || (t < 250 && !talk->line && !near)) *pad = abs(dx) > 8 ? dx > 0 ? kRight : kLeft : t >= 100 && t % 4 == 0 ? kPadPlace : 0, near = 0;
  if (talk->line) {
    near++;
    if (near % 40 == 20) printf("ow people t%u: \"%s\"\n", tick, OwTalkText(talk->line)), fflush(stdout);
    if (near % 40 == 39) *pad = near < 200 ? kNext : kClose;
  } else if (t > 380) {
    near = 0;
  }
  return true;
}

// Ticket 088c. SMW_OW_SCRIPT=240 (with SMW_OW_FINDVILLAGE=1): the villager of the first house died on the first day. Goes there at night,
//   fights what is in it, and talks to whoever lives there by day. 241: the same in a player's town. 242: as 240, and the partner stays far away.
//   Give both sides SMW_OW_HAUNT=100 SMW_OW_SPAWN=0 SMW_OW_CLOCK_JUMP=300:36000,340:36000,380:36000,420:23000,... SMW_OW_IDLE=1: nobody fights.
//   SMW_OW_WHO=1: visits that neighbour by day. 243: as 241, and reads the banner.
static bool OwHauntScript(int script, unsigned tick, uint32 *pad) {
  *pad = 0;
  int slot = 0, player = g_ow_zones ? OwZoneLocalPlayer() : 0;
  while (slot < 3 && OwZonePlayer(slot) != player) slot++;
  if (misc_game_mode != 20) return true;
  const OwTown *town = &g_ow.town;
  const OwHaunt *h = &g_ow.towns.haunts.rec[0];
  for (int i = 0; i < kHauntMax && h->state != kHauntHaunted; i++) h++;
  bool haunted = h < g_ow.towns.haunts.rec + kHauntMax;
  int x = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos), y = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos), ghosts = 0, best = 1 << 20, up = 0;
  for (int k = 0; k < 12; k++) {
    int dx = (int16)GetSprXPos(k) - x;
    if (!g_ow.ghost[k] || spr_current_status[k] != 8) continue;
    ghosts++;
    if (abs(dx) < abs(best)) best = dx, up = y + 16 - (int16)GetSprYPos(k);
  }
  if (tick % 100 == 0) {
    const OwNpc *a = &town->actors[0];
    printf("ow ghosts t%u day %u %s p%d at %d hp %d: haunted %d of %d beaten %d here %d | %d live here, first state %d graves %d feels %d wisps %d edits %u talk \"%.24s\"\n", tick, g_ow.clock / kOwDayFrames,
           OwIsNight(g_ow.clock) ? "night" : "day", player, g_ow.window_x0 + x / 16 - town->left, g_ow.hp[slot].hp, haunted, haunted ? h->ghosts : 0, haunted ? __builtin_popcount(OwHauntBeaten(h, g_ow.clock / kOwDayFrames)) : 0,
           ghosts, town->count, a->state, a->graves, OwFolkPoints(&g_ow.folks, town->left, 1, player), OwInvCount(&g_ow.inv[slot], 94), (unsigned)g_ow.edits.count, OwTalkText(g_ow.dialogue.player[player].line));
    fflush(stdout);
  }
  if (script == 242 && player) {
    *pad = tick < 1500 ? 0x80 | (tick % 40 < 20) : 0;
    return true;
  }
  if (tick < 200 || getenv("SMW_OW_IDLE")) return true;
  bool night = OwIsNight(g_ow.clock);
  int who = getenv("SMW_OW_WHO") ? atoi(getenv("SMW_OW_WHO")) : 0;
  if (script == 243) {
    int to = (g_ow.towns.site[0].x - g_ow.window_x0) * 16 - 32 - x;
    if (tick >= 460 && !g_ow.well_menu[player].pipe) *pad = abs(to) > 6 ? to > 0 ? 0x80 : 0x40 : tick % 40 < 4 ? kPadPlace : 0, OwPadAim(&g_script_aim, 2, 0, 0, 0);
    return true;
  }
  if (night && ghosts) {
    // In reach of the blade, facing it; it stands still when looked at.
    *pad = abs(best) > 22 ? best > 0 ? 0x80 : 0x40 : 0;
    if (up > 12 && tick % 40 < 16) *pad |= 1;
    if (tick % 16 < 3) *pad |= kPadBreak, OwPadAim(&g_script_aim, best > 0 ? 1 : -1, up > 12 ? -1 : 0, 0, 0);
  } else if ((haunted && !who) || (town->count && night)) {
    int to = ((haunted ? h->x + 2 : town->left + town->actors[0].door / 16 + 3) - g_ow.window_x0) * 16 - x;
    *pad = abs(to) > 8 ? to > 0 ? 0x80 : 0x40 : 0;
    if (tick % 120 < 20) *pad |= 1;
  } else if (who < town->count && !night) {
    int to = (town->left - g_ow.window_x0) * 16 + town->actors[who].x - x;
    unsigned t = tick % 200;
    if (g_ow.dialogue.player[player].line) *pad = t % 50 == 49 ? 1 : 0;
    else *pad = abs(to) > 8 ? to > 0 ? 0x80 : 0x40 : t % 50 == 0 ? kPadPlace : 0;
  }
  return true;
}

// SMW_OW_SCRIPT=50: every 400 frames talk to the trader, look at the shop, buy once and give a gift
//   (SMW_OW_CLOCK_JUMP=520:36000,920:36000,... for a new day each time); prints the points and a price.
//   SMW_OW_WHO=2 visits villager 2, the guide, instead.
// SMW_OW_SCRIPT=51: click the trader with the sword (nothing may happen), hit once and again with Down held, get chased, pay,
//   throw a boomerang at him, set a bomb beside him.
// SMW_OW_SCRIPT=52: stand by while a raid comes (SMW_OW_RAID=1 SMW_OW_CLOCK=21000 SMW_OW_FRAIL=9), then visit whoever moved in.
// SMW_OW_SCRIPT=53: online: the host turns the village against itself and stays, the joiner keeps trading.
static void OwFolkScript(int script, unsigned tick, uint32 *pad) {
  enum { kNext = 1, kDown = 0x20, kRight = 0x80, kLeft = 0x40, kClose = 0x100 };
  *pad = 0;
  int slot = 0, player = g_ow_zones ? OwZoneLocalPlayer() : 0;
  while (slot < 3 && OwZonePlayer(slot) != player) slot++;
  const OwTown *town = &g_ow.town;
  if (tick < 120 || !town->count || misc_game_mode != 20) return;
  int target = script == 50 && getenv("SMW_OW_WHO") ? atoi(getenv("SMW_OW_WHO")) % town->count : 0;
  int x = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos);
  for (int i = 0; script == 52 && i < town->count; i++)
    if (town->actors[i].graves) target = i;
  if (script == 52 && town->actors[target].state == kNpcGone && !OwIsNight(g_ow.clock))  // The house stands empty: visit who misses them.
    for (int i = 0; i < town->count; i++)
      if (OwFolkFriend(g_ow.seed, town->left, i, town->count) == target) target = i, i = town->count;
  const OwNpc *a = &town->actors[target];
  const OwTalk *talk = &g_ow.dialogue.player[player];
  const OwFolk *f = OwFolkFind(&g_ow.folks, town->left, target);
  int dx = (town->left - g_ow.window_x0) * 16 + a->x - x, dir = abs(dx) <= 6 ? 0 : dx > 0 ? kRight : kLeft;
  unsigned t = (tick - 120) % 400;
  if (tick % 100 == 0)
    printf("ow folk t%u p%d: villager %d hp %d/%d state %d line %u points %d hostile %d coins %u hp %d\n", tick, player, target, a->hp, a->hp_max, a->state,
           talk->line, f ? f->points[player] : 0, OwHostile(&g_ow.folks, player, town->left), g_ow.coins[slot], g_ow.hp[slot].hp), fflush(stdout);
  if (script == 50 || (script == 53 && player)) {
    if (tick == 121) *pad = 1 * kPadSlot;
    else if (t < 200 || (t >= 280 && t < 300)) *pad = dir;
    else if (t == 200) *pad = kPadPlace;
    else if (t == 215 || t == 230 || t == 245) *pad = talk->line && !OwShopOpen(talk->line) ? kNext : 0;
    else if (t == 250 && talk->line == kOwBuy) {
      int item = OwTradeOffers(g_ow.seed, talk->npc, &g_ow.inv[slot], g_ow.story.beaten, 0).stock[0];
      printf("ow folk t%u p%d day %u level %d: %s costs %d\n", tick, player, g_ow.clock / kOwDayFrames, OwFolkLevel(player, a),
             OwItem(item)->name, OwPrice(item, false, OwLevelDiscount(OwFolkLevel(player, a)))), fflush(stdout);
    } else if (t == 255) *pad = talk->line == kOwBuy ? kNext : 0;
    else if (t == 270 || t == 350 || t == 365) *pad = talk->line ? kClose : 0;
    else if (t >= 300 && t < 312) *pad = kDown | (t == 305 ? kPadPlace : 0);
  } else if (script == 52) {
    static bool dead;
    bool visit = target && !a->graves;
    if (a->state == kNpcGone && !dead) printf("ow folk t%u: villager %d died\n", tick, target), fflush(stdout);
    dead = a->state == kNpcGone;
    if ((a->graves && !dead) || (visit && !OwIsNight(g_ow.clock))) {
      if (t < 200) *pad = dir;
      else if (t == 200) *pad = kPadPlace;
      else if (t == 320 || t == 340 || t == 360) *pad = talk->line ? kNext : 0;
    }
  } else {
    static unsigned since;
    static int stage;
    unsigned wait = tick - since;
    bool go = false;
    if (tick == 121) *pad = 2 * kPadSlot;
    else if (stage == 0) {  // Click on him with the sword, without Down.
      if (dir) *pad = dir, since = tick;
      else if (wait == 10) {
        OwPadAim(&g_script_aim, dx > 0 ? 1 : dx < 0 ? -1 : 0, 0, 0, 0), *pad = kPadBreak;
      } else if (wait == 50) printf("ow folk t%u: after a plain click hp %d/%d\n", tick, a->hp, a->hp_max), go = true;
    } else if (stage == 1 || stage == 2) {
      if (abs(dx) > 14) *pad = dx > 0 ? kRight : kLeft, since = tick;
      else if (wait < 12) *pad = wait > 8 ? kDown : 0;
      else if (wait == 12) *pad = kDown | kPadBreak;
      else if (wait < 20) *pad = kDown;
      else if (wait >= 150) printf("ow folk t%u: after blow %d hp %d/%d warned %d hostile %d\n", tick, stage, a->hp, a->hp_max,
                                  OwWarned(&g_ow.folks, player, town->left, g_ow.clock), OwHostile(&g_ow.folks, player, town->left)), go = true;
    } else if (stage == 3) {  // Stay a while, then pay.
      if (wait > 300 && script == 51) go = true;
    } else if (stage == 4) {
      if (talk->line) go = true;
      else if (tick % 4 == 0 && abs(dx) <= 12) *pad = kPadPlace;
      else *pad = dir;
    } else if (stage == 5) {
      if (wait % 60 == 59) {
        printf("ow folk t%u: line %u \"%s\" coins %u\n", tick, talk->line, OwTalkText(talk->line), g_ow.coins[slot]);
        *pad = kNext;
        if (!talk->line) go = true;
      }
    } else if (stage == 6 || stage == 7) {  // At peace again: a boomerang passes through him, a bomb is a first blow.
      if (wait < 10) *pad = wait == 5 ? (stage - 3) * kPadSlot : 0;
      else if (wait < 20 && abs(dx) > 14) *pad = dx > 0 ? kRight : kLeft, since = tick - 10;
      else if (wait == 20 && stage == 6) *pad = kPadBreak;
      else if (wait == 20) OwPadAim(&g_script_aim, dx > 0 ? -2 : 2, 0, 0, 0), *pad = kPadPlace;  // On him it would be a talk.
      else if (wait == 260 && stage == 7 && a->hp == a->hp_max) since = tick;  // He walked away from the bomb.
      else if (wait == 260) printf("ow folk t%u: after a plain %s hp %d/%d warned %d hostile %d\n", tick, stage == 6 ? "boomerang" : "bomb", a->hp, a->hp_max,
                                   OwWarned(&g_ow.folks, player, town->left, g_ow.clock), OwHostile(&g_ow.folks, player, town->left)), go = true;
    }
    if (go) stage++, since = tick;
    fflush(stdout);
  }
}

// Scripts 40 and 41 (ticket 082), with SMW_OW_FINDFORT=1: play stronghold 1 from its apron, reading where the player
// is. 40 does rooms 1-7 alone. 41 is a partner who follows player 1 through rooms 1-3 and touches no switch. 43 (ticket
// 085) goes on from 40: the boss, the vault and out by the pipe. 44 is its partner, all the way.
// 45 is 43 from the lantern room on, for a world loaded there.
// Letters: w walk to the column, j jump there, b break, p place, t wait 10n frames, r wait until player 1 is in room n,
// R until everyone is, f fight until the boss is beaten.
// 60 (ticket 086a), with SMW_OW_FINDFORT=2: rooms 1-7 of stronghold 2 alone, up to the shut gate. 61 is a partner who follows
// player 1 through all of them and touches no switch. 62 pushes the cork of room 5 off its cap, leaves, comes back and does it again.
// c: jump until a cap throws the player up, d: walk onto one; C: come down at the column. c and C hold the jump.
// 63 (ticket 086b), with SMW_OW_FINDFORT=3: rooms 1-7 of stronghold 3 alone, up to the shut gate. 64 is a partner who is in the
// water or on the raft while player 1 turns the valves, and then follows. 65 turns the first valve, leaves and comes back, twice.
// y: the row of the next swim, s: swim to the column in that row, u: climb out of the water there.
// 84 and 85 (ticket 084e) go on from 63 and 64: Morton, the vault and out by the pipe. 95 and 96 (086d) from 90 and 91: Lemmy.
// 110 (ticket 087a), with SMW_OW_FINDFORT=5: rooms 1-7 of stronghold 5 alone, up to the shut gate, 111 a partner who follows. 114 and 115 (087b) go on
// from there: Ludwig, the vault and out by the pipe.
// 116 fights the Boo of room 3; with SMW_OW_EQUIP=136 every hit counts twice.
// 112, with SMW_OW_EQUIP=20 (a torch): what light may not do, and a room that starts over.
// 130 (ticket 087c), with SMW_OW_FINDFORT=6: rooms 1-6 of stronghold 6 alone, up to the shut gate. 131 is a partner who follows.
// 132 stands under a crusher and rides one up, 134 comes back to a room 2 that starts over. 135 is late with the key and gets it again.
// 136 and 137 (087d) go on from 130 and 131: Roy, the vault and out by the pipe. 138 stands and ducks under crushers (SMW_OW_EQUIP=16: big);
// 139 does it on a Yoshi put there with SMW_OW_SPAWN. O: duck for 10n frames.
// 133 goes off its apron, up to the hall above, and back in. X: wait until the crusher over the column has just gone up.
// 150 (ticket 087e), with SMW_OW_FINDFORT=7: rooms 1-6 of stronghold 7 alone, up to the shut gate. 151 is a partner who follows.
// 152 is first caught by the lava in rooms 1-3, 153 in rooms 4-6. L: wait for it in this column.
// 154 goes off its apron, along the roof, and back in.
// 155 and 156 (ticket 087f) go on from 150 and 151: Wendy, the vault and out by the pipe. 157, with SMW_OW_CLOAK=1: 155, but in every
// room an ember cloak first carries the player up the lava, and from there on towards the exit, as far as it lets them.
// 184 does that in room 1 on a Yoshi (SMW_OW_SPAWN=53,3288,240).
// 180, at the pool of ow_mode.c: over the lava and back, with a rest, a jump and a duck on it. 181 takes the cloak off in the middle and
// walks on, 182 stays there. 183 rides over it on a Yoshi (SMW_OW_SPAWN=53,2342,240).
// 200 (ticket 089b), with SMW_OW_FINDFORT=8 SMW_OW_KEYS=0xff SMW_OW_GIVE=6: section I of the castle alone, from its apron to the lantern, out by its
// door and back in by the one on the apron. 201 is a partner who follows. 202 first loses in the guard post. 203 goes on in the room
// where a loaded world has the player. 204 (ticket 089c), with SMW_OW_FINDFORT=8.7: section II alone, from room 7 to its lantern.
// 205 is a partner who follows, 206 goes on where a loaded world has the player. 207 is 204 with the sword
// against Reznor, 210 is 206 with it. 208 and 209 are 204 and 205, but first lose to him.
// 211 (ticket 089d), with SMW_OW_FINDFORT=8.12: section III alone, up to the last lantern. 212 is a partner who follows, 213 goes on where a loaded world has the player.
// SMW_OW_LAG=n: they see him n frames late. v: wait until the lift's top is at the row. H: wait until the hatch over the column opens. U: up through it, then to the column. K: there, sword in hand.
// 218 (ticket 088a), with SMW_OW_FINDFORT=9, 10 or 11: that ghost house alone, from its porch to the vault and out. 219 is a partner who follows. 220 and 221 lose to Big Boo first. 222, without FINDFORT, goes on in a loaded world.
// 42 climbs the shaft from the apron, steps out of the stump, and goes down again.
static uint32 OwShaftScript(void) {
  static int stage, t, dir = 1;
  if (misc_game_mode != 20) return 0;
  const OwFortSite *s = OwFortSiteAt(g_ow.seed, 0);
  int x = (g_ow.window_x0 - s->stump) * 16 + (int16)*(uint16 *)SmwPlayerCtxByte(0, &player_xpos);
  int feet = g_ow.window_y0 + (((int16)*(uint16 *)SmwPlayerCtxByte(0, &player_ypos) + 31) >> 4);
  bool air = *SmwPlayerCtxByte(0, &player_in_air_flag) != 0;
  int want = stage == 0 ? 0 : stage == 1 ? 9 * 16 : 0, dx = want - x;
  uint32 pad = dx > 2 ? 0x80 : dx < -2 ? 0x40 : 0;
  t++;
  if (stage == 0) {
    if (!pad || air || t % 40 < 30) pad |= t % 40 < 28;
    if (!air && feet == s->ground - 1) stage = 1;
  } else if (stage == 1) {
    pad |= t % 40 < 20;
    if (!(pad & 0xc0)) stage = 2;
  } else if (stage == 2 && x < 32) {
    stage = 3;
  } else if (stage == 3) {
    static bool was;
    if (was && !air) dir = -dir;
    was = air;
    pad = air ? 0 : dir > 0 ? 0x80 : 0x40;
    if (!air && feet == s->y + OwFortDefAt(0)->entry) stage = 4;
  } else if (stage == 4) {
    pad = 0;
  }
  static int last = -1;
  if (stage != last)
    printf("ow shaft script f%u stage %d at %d, row %d\n", g_ow.clock, last = stage, x >> 4, feet), fflush(stdout);
  return pad;
}

// SMW_OW_SCRIPT=93 (with SMW_OW_FINDFORT=4): off the apron, down to the ground, and up the beanstalk again. 94: to and fro under the tower.
static uint32 OwBeanScript(bool below) {
  static int phase;
  const OwFortSite *site = OwFortSiteAt(g_ow.seed, 3);
  int x = (g_ow.window_x0 - site->x) * 16 + (int16)player_xpos, goal = phase == 0 ? -15 * 16 : below ? (g_ow.clock / 600 & 1 ? 22 : 6) * 16 : phase == 1 ? -12 * 16 : -5 * 16;
  int row = g_ow.window_y0 + ((int16)player_ypos + 32) / 16 - site->y;
  uint32 pad = x > goal + 2 ? 0x40 : x < goal - 2 ? 0x80 : 0;
  if (phase == 0 && !pad && !player_in_air_flag)
    phase = 1, printf("ow bean script f%u on the ground, row %d\n", g_ow.clock, row), fflush(stdout);
  else if (phase == 1 && !below && !player_in_air_flag && row <= OwFortDefAt(3)->entry + 1)
    phase = 2, printf("ow bean script f%u at the top\n", g_ow.clock), fflush(stdout);
  return pad | (phase == 1 && g_ow.clock % 60 < 30 ? 1 : 0);
}

// SMW_OW_SCRIPT=97 (with SMW_OW_FINDFORT=4 SMW_OW_EQUIP=135): the jar is refused on the apron, makes a bridge off the beanstalk's
// top, is refused again too early, and works again after 10 seconds. 98: a second player who follows onto the bridge.
// 99 plays the tower as 95 does and tries the jar in every jump, also at Lemmy's.
static uint32 OwJarScript(bool second) {
  static unsigned t;
  int slot = 0, player = g_coop ? CoopLocalPlayer(g_coop) : 0;
  for (int s = 3; s >= 0; s--)
    if (OwZonePlayer(s) == player) slot = s;
  const OwJar *jar = &g_ow.jars[0];
  int x = (g_ow.window_x0 - OwFortSiteAt(g_ow.seed, 3)->x) * 16 + (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos), y = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos);
  if (!g_ow.booted || misc_game_mode != 20 || g_ow.clock < 300) return 0;
  if (++t % 60 == 0)
    printf("ow jar script t%u p%d at %d.%d, row %d, air %d\n", t, player, x >> 4, x & 15, g_ow.window_y0 + (y + 31) / 16, *SmwPlayerCtxByte(slot, &player_in_air_flag)), fflush(stdout);
  if (!second && t == 10) return kPadPlace;
  int goal = (jar->until > g_ow.clock ? second ? -15 : -17 : second ? -11 : -13) * 16;
  if (!second && (t == 200 || t == 500 || t == 865)) return kPadPlace;
  if (!second && t >= 850 && t < 880) return 1;  // On the ground now: over the head of the grass.
  if (t > 650) goal = x;  // Where they fell.
  return x > goal + 2 ? 0x40 : x < goal - 2 ? 0x80 : 0;
}

// SMW_OW_SCRIPT=113 (with SMW_OW_FINDFORT=5): off the manor's apron, up to the cellar, along the roof, and back in.
static uint32 OwManorScript(int script) {
  static const signed char manor[][2] = {{-4, 5}, {-4, 2}, {-5, 0}, {-2, 0}, {2, -1}, {12, -1}, {-1, 8}, {3, 8}};
  static const signed char hall[][2] = {{-4, 5}, {-4, 2}, {-2, 2}, {1, -1}, {4, -4}, {7, -7}, {3, -4}, {1, -1}, {-2, 5}, {-1, 8}, {2, 8}};
  static const signed char roof[][2] = {{-4, 5}, {-4, 2}, {-4, -1}, {2, -1}, {30, -1}, {56, -1}, {2, -1}, {-1, 5}, {2, 5}};
  bool ruin = script == 133;
  const signed char (*way)[2] = script == 154 ? roof : ruin ? hall : manor;
  static unsigned t, at;
  if (!g_ow.booted || misc_game_mode != 20 || g_ow.clock < 100 || at == (script == 154 ? countof(roof) : ruin ? countof(hall) : countof(manor))) return 0;
  const OwFortSite *f = OwFortSiteAt(g_ow.seed, script == 154 ? 6 : ruin ? 5 : 4);
  int x = (g_ow.window_x0 - f->x) * 16 + (int16)player_xpos, row = g_ow.window_y0 - f->y + ((int16)player_ypos + 31) / 16;
  int to = way[at][0] * 16, dx = to - x;
  t++;
  if (abs(dx) < 12 && !player_in_air_flag && (row == way[at][1] || (way[at][1] == -1 && row == -2))) {
    printf("ow manor script t%u step %u done at %d, row %d\n", t, at, x >> 4, row), fflush(stdout);
    at++, t = 0;
    return 0;
  }
  return (dx > 4 ? 0x80 : dx < -4 ? 0x40 : 0) | ((row > way[at][1] || (script == 154 && at == 3)) && (script == 154 ? row > way[at][1] ? t % 60 < 40 : x > -50 && x < 0 : t % 60 < 40) ? 1 : 0);  // 154 jumps over the hole it came up by.
}

static uint32 OwFortScript(int script) {
  typedef struct Step { char op; short n; } Step;
  static const Step solo[] = {
    {'t', 3}, {'w', 3}, {'j', 5}, {'w', 6}, {'b', 0}, {'w', 11}, {'w', 23}, {'b', 0}, {'w', 27}, {'j', 29}, {'w', 30},
    {'j', 33}, {'w', 34}, {'j', 36}, {'w', 45}, {'w', 47}, {'t', 3}, {'w', 57}, {'w', 56}, {'b', 0}, {'j', 54}, {'w', 53}, {'w', 50}, {'w', 49}, {'b', 0},
    {'j', 47}, {'w', 38}, {'b', 0}, {'j', 35}, {'w', 32}, {'j', 30}, {'w', 29}, {'j', 26}, {'w', 25}, {'j', 23}, {'w', 14}, {'w', 12},
    {'w', 7}, {'j', 9}, {'b', 0}, {'w', 8}, {'w', 15}, {'p', 0}, {'w', 6}, {'p', 0}, {'w', 2}, {'w', 6}, {'w', 10}, {'p', 0}, {'t', 3}, {'w', 17}, {'p', 0}, {'t', 6},
    {'w', -3}, {'p', 0}, {'t', 6}, {'w', 18}, {'p', 0}, {'w', 22}, {'t', 60},
  };
  static const Step ending[] = {
    {'w', 10}, {'R', 7}, {'w', 18}, {'p', 0}, {'f', 0}, {'w', 52}, {'t', 60}, {'p', 0}, {'t', 32}, {'w', 57}, {'p', 0}, {'t', 60},
  };
  static const Step follower[] = {
    {'w', -7}, {'r', 2}, {'w', 11}, {'w', 24}, {'r', 3}, {'w', 27}, {'j', 29}, {'w', 30}, {'j', 33}, {'w', 34}, {'j', 36}, {'w', 41},
    {'r', 4}, {'w', 45}, {'w', 57}, {'w', 56}, {'r', 5}, {'j', 54}, {'w', 53}, {'w', 49}, {'r', 6}, {'j', 47}, {'w', 38}, {'j', 35},
    {'w', 32}, {'j', 30}, {'w', 29}, {'j', 26}, {'w', 25}, {'j', 23}, {'w', 14}, {'r', 7}, {'w', 6}, {'w', 2}, {'w', 6},
  };
  static const Step spore[] = {
    {'t', 3}, {'w', 3}, {'c', 5}, {'C', 3}, {'c', 10}, {'C', 15}, {'w', 20}, {'w', 23}, {'c', 24}, {'c', 28}, {'c', 32}, {'C', 36}, {'w', 40},
    {'w', 43}, {'w', 47}, {'w', 57}, {'b', 0}, {'t', 6}, {'w', 48}, {'j', 51}, {'w', 52}, {'j', 54}, {'c', 55}, {'C', 58}, {'w', 58},
    {'c', 52}, {'w', 50}, {'j', 46}, {'w', 45}, {'c', 43}, {'C', 46}, {'b', 0}, {'w', 42}, {'w', 38},
    {'j', 35}, {'w', 30}, {'d', 28}, {'c', 26}, {'C', 24}, {'w', 21}, {'w', 19},
    {'w', 16}, {'b', 0}, {'c', 17}, {'C', 14}, {'c', 13}, {'C', 15}, {'w', 16}, {'p', 0}, {'w', 14}, {'w', 11}, {'p', 0}, {'w', 9},
    {'w', 5}, {'p', 0}, {'t', 6}, {'w', 3}, {'R', 7}, {'w', 7}, {'p', 0}, {'t', 6},
  };
  static const Step iggy[] = {  // The gate, the fight, up to the vault, the chest, the pipe.
    {'w', 2}, {'f', 0}, {'w', 2}, {'p', 0}, {'t', 12}, {'w', 3}, {'p', 0}, {'t', 32}, {'w', 7}, {'p', 0}, {'t', 60},
  };
  static const Step morton[] = {  // The same, with the vault below.
    {'w', 2}, {'f', 0}, {'w', 2}, {'p', 0}, {'t', 12}, {'w', 1}, {'p', 0}, {'t', 32}, {'w', 5}, {'p', 0}, {'t', 60},
  };
  static const Step sunken[] = {
    {'w', 1}, {'R', 1}, {'t', 40}, {'w', 2}, {'b', 0}, {'t', 14}, {'j', 5}, {'u', 18}, {'w', 20}, {'R', 2},
    {'w', 23}, {'t', 40}, {'u', 29}, {'j', 32}, {'b', 0}, {'w', 30}, {'t', 14}, {'w', 34}, {'w', 36}, {'j', 38}, {'j', 36}, {'j', 38}, {'w', 40}, {'R', 3},
    {'t', 20}, {'w', 44}, {'b', 0}, {'t', 14}, {'y', 9}, {'s', 45}, {'u', 51}, {'b', 0}, {'y', 12}, {'s', 44}, {'b', 0}, {'t', 16}, {'w', 58},
    {'w', 56}, {'j', 52}, {'y', 27}, {'s', 50}, {'b', 0}, {'y', 24}, {'s', 46}, {'u', 43}, {'w', 39},
    {'w', 36}, {'w', 38}, {'t', 5}, {'w', 36}, {'w', 35}, {'t', 6}, {'w', 34}, {'b', 0}, {'t', 12}, {'j', 36}, {'w', 31}, {'t', 4}, {'w', 19},
    {'y', 22}, {'s', 17}, {'s', 16}, {'b', 0}, {'y', 23}, {'s', 17}, {'y', 25}, {'s', 16}, {'y', 28}, {'s', 14}, {'p', 0}, {'y', 27}, {'s', 14}, {'b', 0}, {'t', 13},
    {'w', 11}, {'j', 9}, {'j', 11}, {'j', 9}, {'p', 0}, {'w', 6}, {'w', 2}, {'R', 7}, {'t', 6},
  };
  static const Step sunken_partner[] = {
    {'w', 2}, {'j', 5}, {'y', 13}, {'s', 8}, {'r', 2}, {'u', 18}, {'w', 23}, {'u', 29}, {'r', 3},
    {'w', 34}, {'w', 36}, {'j', 38}, {'j', 36}, {'j', 38}, {'w', 40}, {'w', 43}, {'w', 48}, {'r', 4}, {'w', 58}, {'r', 5},
    {'w', 56}, {'j', 52}, {'u', 43}, {'w', 38}, {'r', 6}, {'w', 19}, {'r', 7}, {'w', 17}, {'w', 16}, {'w', 11}, {'j', 9}, {'j', 11}, {'j', 9}, {'w', 6}, {'t', 60},
  };
  static const Step sunken_again[] = {
    {'w', 2}, {'b', 0}, {'t', 14}, {'w', -3}, {'t', 12}, {'w', 2}, {'b', 0}, {'t', 5}, {'w', -3}, {'t', 12}, {'w', 2}, {'t', 5},
  };
  static const Step again[] = {
    {'w', 33}, {'w', 38}, {'w', 42}, {'t', 12}, {'w', 38}, {'j', 35}, {'w', 30}, {'d', 28}, {'w', 33}, {'t', 60},
  };
  static const Step spore_partner[] = {
    {'w', -3}, {'r', 2}, {'w', 3}, {'c', 5}, {'C', 3}, {'c', 10}, {'C', 15}, {'w', 20}, {'w', 23}, {'c', 24}, {'c', 28}, {'c', 32}, {'C', 36}, {'w', 40},
    {'w', 43}, {'w', 48}, {'r', 4}, {'j', 51}, {'w', 52}, {'j', 54}, {'c', 55}, {'C', 58}, {'w', 58},
    {'r', 5}, {'c', 52}, {'w', 50}, {'j', 46}, {'w', 45}, {'c', 43}, {'C', 41}, {'w', 42}, {'w', 38},
    {'r', 6}, {'j', 35}, {'w', 30}, {'d', 28}, {'c', 26}, {'C', 24}, {'w', 21}, {'w', 19}, {'r', 7}, {'w', 16}, {'j', 13}, {'w', 11}, {'w', 9}, {'w', 5}, {'t', 60},
  };
  static const Step partner[] = {
    {'w', -7}, {'r', 2}, {'w', 11}, {'w', 24}, {'r', 3}, {'w', 27}, {'j', 29}, {'w', 30}, {'j', 33}, {'w', 34}, {'j', 36}, {'w', 41},
    {'r', 4}, {'w', 45}, {'w', 57}, {'w', 56}, {'t', 60},
  };
  static const Step tower[] = {
    {'w', 3}, {'R', 1}, {'q', 0}, {'j', 6}, {'w', 9}, {'B', 12}, {'j', 12}, {'w', 15}, {'B', 18}, {'j', 18}, {'w', 21}, {'B', 24}, {'j', 24}, {'w', 27}, {'j', 28}, {'h', 26},
    {'R', 2}, {'w', 23}, {'j', 22}, {'w', 21}, {'j', 18}, {'l', 14}, {'w', 15}, {'l', 2}, {'j', 1}, {'h', 3},
    {'q', 18}, {'j', 7}, {'w', 8}, {'B', 10}, {'j', 11}, {'w', 12}, {'j', 14}, {'w', 15}, {'q', 9}, {'j', 19}, {'w', 21}, {'B', 24}, {'j', 24}, {'w', 27}, {'j', 28}, {'h', 26},
    {'w', 25}, {'p', 0}, {'w', 22}, {'b', 0}, {'j', 21}, {'j', 18}, {'w', 17}, {'l', 12}, {'j', 13}, {'l', 4}, {'w', 2}, {'j', 1}, {'h', 3},
    {'R', 5}, {'l', 2}, {'j', 3}, {'l', 7}, {'j', 11}, {'l', 15}, {'B', 19}, {'j', 20}, {'w', 22}, {'w', 27}, {'j', 28}, {'h', 26},
    {'w', 24}, {'w', 21}, {'q', 13}, {'b', 0}, {'B', 22}, {'j', 23}, {'B', 26}, {'j', 27}, {'l', 23}, {'j', 24}, {'l', 13}, {'w', 12}, {'p', 0}, {'w', 15},
    {'w', 11}, {'p', 0}, {'w', 7}, {'w', 3}, {'p', 0}, {'w', 5}, {'p', 0}, {'R', 7}, {'t', 12},
  };
  static const Step tower_partner[] = {
    {'w', 1}, {'r', 2}, {'w', 3}, {'j', 6}, {'w', 9}, {'j', 12}, {'w', 15}, {'j', 18}, {'w', 21}, {'j', 24}, {'w', 27}, {'j', 28}, {'h', 26}, {'w', 23}, {'j', 22}, {'w', 21}, {'j', 18}, {'l', 14}, {'w', 15}, {'l', 2}, {'j', 1}, {'h', 3},
    {'r', 4}, {'j', 7}, {'w', 8}, {'j', 11}, {'w', 12}, {'j', 14}, {'w', 15}, {'j', 19}, {'w', 21}, {'j', 24}, {'w', 27}, {'j', 28}, {'h', 26},
    {'r', 5}, {'w', 22}, {'j', 21}, {'j', 18}, {'w', 17}, {'l', 12}, {'j', 13}, {'l', 4}, {'w', 2}, {'j', 1}, {'h', 3},
    {'l', 2}, {'j', 3}, {'l', 7}, {'j', 11}, {'l', 15}, {'B', 19}, {'j', 20}, {'w', 22}, {'w', 27}, {'j', 28}, {'h', 26},
    {'r', 7}, {'w', 21}, {'j', 18}, {'w', 11}, {'w', 6}, {'t', 60},
  };
  static const Step tower_again[] = {  // Down a floor and up again: the lift is home and the door is shut.
    {'w', 26}, {'w', 27}, {'t', 12}, {'w', 17}, {'j', 19}, {'w', 21}, {'j', 24}, {'w', 27}, {'j', 28}, {'h', 26}, {'l', 4}, {'t', 60},
  };
  static const Step manor[] = {
    {'w', 3}, {'R', 1}, {'w', 5}, {'b', 0}, {'w', 9}, {'p', 0}, {'t', 4}, {'w', 14}, {'j', 16}, {'j', 14}, {'j', 17}, {'w', 21},
    {'R', 2}, {'w', 23}, {'b', 0}, {'w', 27}, {'D', 0}, {'w', 37}, {'w', 47}, {'w', 48}, {'b', 0}, {'w', 46}, {'j', 48}, {'j', 51}, {'j', 53}, {'w', 57},
    {'w', 50}, {'b', 0}, {'w', 47}, {'b', 0}, {'w', 41}, {'w', 37}, {'G', 34}, {'w', 32}, {'b', 0}, {'j', 30}, {'j', 28}, {'b', 0}, {'G', 26}, {'w', 19},
    {'w', 18}, {'j', 16}, {'j', 14}, {'w', 13}, {'p', 0}, {'t', 4}, {'w', 15}, {'j', 16}, {'j', 14}, {'w', 8}, {'p', 0}, {'t', 4}, {'w', 13}, {'p', 0}, {'t', 4},
    {'w', 8}, {'p', 0}, {'t', 4}, {'w', 2}, {'w', 11}, {'b', 0}, {'w', 9}, {'b', 0}, {'w', 16}, {'p', 0}, {'w', 12}, {'p', 0}, {'t', 4}, {'w', 28}, {'p', 0},
    {'w', 38}, {'w', 42}, {'p', 0}, {'w', 47}, {'p', 0}, {'R', 8}, {'t', 12},
  };
  static const Step manor_partner[] = {
    {'w', 2}, {'r', 2}, {'w', 9}, {'p', 0}, {'t', 4}, {'w', 14}, {'j', 16}, {'j', 14}, {'j', 17}, {'w', 21}, {'r', 3}, {'w', 37}, {'r', 4}, {'w', 46}, {'j', 48}, {'j', 51}, {'j', 53}, {'w', 57},
    {'r', 5}, {'w', 41}, {'r', 6}, {'w', 32}, {'j', 30}, {'j', 28}, {'w', 19}, {'r', 7}, {'w', 18}, {'j', 16}, {'w', 13}, {'p', 0}, {'t', 4}, {'w', 2}, {'r', 8},
    {'w', 9}, {'w', 12}, {'p', 0}, {'t', 4}, {'w', 38}, {'t', 60},
  };
  static const Step ludwig[] = {  // The gate, the fight, on to the vault, the chest, the pipe.
    {'w', 47}, {'f', 47}, {'w', 47}, {'p', 0}, {'t', 12}, {'w', 51}, {'p', 0}, {'t', 32}, {'w', 55}, {'p', 0}, {'t', 60},
  };
  static const Step manor_ghost[] = {
    {'w', 9}, {'p', 0}, {'t', 4}, {'w', 14}, {'j', 16}, {'j', 14}, {'j', 17}, {'w', 23}, {'b', 0}, {'w', 27}, {'D', 0}, {'w', 37}, {'w', 46}, {'S', 0}, {'t', 60},
  };
  static const Step manor_dark[] = {  // A torch opens nothing; the light goes out around a player in the wall; a wrong door; a new start.
    {'w', 3}, {'p', 0}, {'t', 4}, {'w', 9}, {'p', 0}, {'t', 4}, {'w', 14}, {'j', 16}, {'j', 14}, {'j', 17}, {'w', 20}, {'T', 0}, {'w', 23}, {'t', 3}, {'k', 26}, {'b', 0}, {'w', 26}, {'t', 60}, {'k', -26},
    {'w', 27}, {'t', 1}, {'k', 26}, {'w', 32}, {'b', 0}, {'t', 6}, {'w', 31}, {'p', 0}, {'t', 4}, {'w', 23}, {'b', 0}, {'k', -26}, {'w', 18}, {'t', 12}, {'w', 21}, {'k', 26}, {'t', 60},
  };
  static const Step ruin[] = {
    {'w', 2}, {'R', 1}, {'X', 4}, {'w', 7}, {'X', 9}, {'w', 12}, {'X', 14}, {'w', 13}, {'j', 16}, {'w', 21},
    {'R', 2}, {'w', 27}, {'w', 32}, {'j', 34}, {'w', 38}, {'w', 41},
    {'R', 3}, {'w', 44}, {'w', 46}, {'j', 48}, {'w', 53}, {'w', 48}, {'j', 50}, {'w', 57},
    {'R', 4}, {'w', 54}, {'p', 0}, {'w', 46}, {'X', 43}, {'w', 36}, {'X', 34}, {'w', 35}, {'X', 34}, {'j', 33}, {'w', 29},
    {'w', 21}, {'j', 18}, {'w', 13}, {'j', 10}, {'w', 8}, {'j', 5}, {'D', 0}, {'j', 4}, {'w', 1},
    {'w', 4}, {'w', 10}, {'j', 13}, {'w', 18}, {'j', 21}, {'w', 27}, {'p', 0}, {'w', 22}, {'j', 19}, {'w', 14}, {'j', 11}, {'w', 3}, {'j', 2}, {'j', 4},
    {'w', 8}, {'X', 10}, {'w', 18}, {'X', 20}, {'w', 28}, {'p', 0}, {'w', 32}, {'w', 36}, {'w', 38}, {'p', 0}, {'w', 42}, {'p', 0}, {'w', 47}, {'R', 7}, {'t', 12},
  };
  static const Step ruin_partner[] = {
    {'w', 2}, {'r', 2}, {'X', 4}, {'w', 7}, {'X', 9}, {'w', 12}, {'X', 14}, {'w', 13}, {'j', 16}, {'w', 21},
    {'r', 3}, {'w', 27}, {'w', 32}, {'j', 34}, {'w', 41}, {'r', 4}, {'w', 46}, {'j', 48}, {'w', 48}, {'j', 50}, {'w', 57},
    {'r', 5}, {'w', 46}, {'X', 43}, {'w', 36}, {'X', 34}, {'w', 35}, {'j', 33}, {'r', 6}, {'w', 29}, {'w', 21}, {'j', 18}, {'w', 13}, {'j', 10}, {'w', 8}, {'j', 5}, {'j', 4}, {'w', 1},
    {'r', 7}, {'w', 3}, {'j', 2}, {'j', 4}, {'w', 8}, {'X', 10}, {'w', 18}, {'X', 20}, {'w', 32}, {'w', 40}, {'t', 60},
  };
  static const Step ruin_crush[] = {{'w', 4}, {'t', 60}, {'w', 7}, {'w', 9}, {'t', 60}, {'w', 14}, {'t', 60}, {'w', 12}, {'q', 2}, {'j', 14}, {'t', 20}};
  static const Step ruin_big[] = {{'w', 4}, {'t', 60}, {'w', 7}, {'w', 9}, {'O', 60}, {'w', 12}, {'w', 14}, {'O', 60}, {'w', 12}, {'t', 20}};
  static const Step ruin_yoshi[] = {{'w', 0}, {'t', 20}, {'j', 2}, {'w', 4}, {'t', 60}, {'w', 7}, {'w', 9}, {'O', 60}, {'w', 12}, {'w', 14}, {'t', 60}, {'w', 12}, {'t', 20}};
  static const Step ruin_again[] = {
    {'X', 4}, {'w', 7}, {'X', 9}, {'w', 12}, {'X', 14}, {'w', 13}, {'j', 16}, {'w', 21}, {'w', 27}, {'w', 30}, {'j', 26}, {'j', 24}, {'w', 18}, {'t', 12},
    {'w', 21}, {'w', 27}, {'w', 32}, {'j', 34}, {'w', 41}, {'t', 60},
  };
  static const Step magma[] = {
    {'w', 2}, {'R', 1}, {'L', 7}, {'w', 5}, {'j', 8}, {'j', 10}, {'j', 12}, {'j', 14}, {'j', 15}, {'j', 16}, {'j', 18}, {'j', 18}, {'w', 21},
    {'R', 2}, {'L', 30}, {'w', 23}, {'w', 25}, {'w', 28}, {'j', 31}, {'w', 33}, {'j', 35}, {'w', 35}, {'j', 37}, {'j', 38}, {'w', 41},
    {'R', 3}, {'L', 46}, {'B', 43}, {'w', 43}, {'B', 45}, {'w', 45}, {'w', 48}, {'B', 52}, {'w', 49}, {'j', 53}, {'B', 51}, {'j', 51}, {'w', 51}, {'j', 54}, {'w', 57},
    {'R', 4}, {'L', 49}, {'w', 54}, {'w', 51}, {'j', 49}, {'w', 46}, {'b', 0}, {'j', 48}, {'j', 51}, {'w', 51}, {'j', 48}, {'w', 48}, {'b', 0}, {'j', 46}, {'j', 43}, {'w', 38},
    {'R', 5}, {'L', 29}, {'w', 34}, {'w', 31}, {'w', 30}, {'w', 31}, {'w', 28}, {'w', 29}, {'j', 27}, {'j', 26}, {'j', 26}, {'j', 25}, {'w', 25}, {'j', 23}, {'w', 21},
    {'R', 6}, {'w', 17}, {'p', 0}, {'L', 13}, {'w', 17}, {'p', 0}, {'w', 14}, {'j', 12}, {'j', 15}, {'w', 14}, {'C', 11}, {'w', 9}, {'p', 0}, {'w', 6}, {'R', 7}, {'w', 2}, {'p', 0}, {'t', 6},
  };
  static const Step wendy[] = {
    {'w', 2}, {'f', 2}, {'w', 2}, {'p', 0}, {'t', 12}, {'w', 2}, {'p', 0}, {'t', 32}, {'w', 5}, {'p', 0}, {'t', 60},
  };
  static const Step halls[] = {
    {'w', 3}, {'R', 1}, {'w', 7}, {'w', 13}, {'p', 0}, {'t', 12}, {'R', 2}, {'w', 34}, {'p', 0}, {'t', 12},
    {'R', 3}, {'w', 4}, {'X', 7}, {'w', 9}, {'w', 15}, {'j', 13}, {'b', 0}, {'w', 15}, {'w', 20},
    {'R', 4}, {'w', 21}, {'H', 23}, {'c', 23}, {'U', 19}, {'H', 21}, {'c', 21}, {'U', 23}, {'w', 27}, {'w', 30},
    {'R', 5}, {'w', 40}, {'j', 42}, {'w', 42}, {'b', 0}, {'j', 39}, {'w', 38}, {'t', 14}, {'j', 42}, {'j', 42}, {'w', 47},
    {'R', 6}, {'K', 56}, {'j', 58}, {'j', 56}, {'K', 52}, {'j', 50}, {'j', 48}, {'b', 0}, {'w', 49}, {'j', 53}, {'K', 57}, {'j', 58}, {'h', 55},
    {'R', 7}, {'w', 54}, {'w', 44}, {'p', 0}, {'w', 42}, {'p', 0}, {'t', 12}, {'w', -2}, {'p', 0}, {'t', 12}, {'R', 7}, {'w', 49}, {'t', 60},
  };
  static const Step halls_partner[] = {
    {'w', 3}, {'r', 2}, {'w', 13}, {'p', 0}, {'t', 12}, {'r', 3}, {'w', 34}, {'p', 0}, {'t', 12}, {'r', 4}, {'j', 5}, {'w', 9}, {'w', 15}, {'w', 20},
    {'r', 5}, {'w', 21}, {'H', 23}, {'c', 23}, {'U', 19}, {'H', 21}, {'c', 21}, {'U', 23}, {'w', 27}, {'w', 30}, {'r', 6}, {'w', 38}, {'t', 14}, {'j', 42}, {'j', 42}, {'w', 47},
    {'r', 7}, {'w', 56}, {'j', 58}, {'j', 56}, {'w', 52}, {'j', 50}, {'j', 48}, {'w', 49}, {'j', 53}, {'w', 57}, {'j', 58}, {'h', 55}, {'w', 47}, {'t', 60},
  };
  static const Step machines[] = {
    {'R', 7}, {'w', 49}, {'p', 0}, {'t', 12},
    {'R', 8}, {'X', 65}, {'w', 68}, {'l', 69}, {'j', 70}, {'l', 81}, {'w', 84}, {'X', 85}, {'w', 88}, {'v', 10}, {'j', 90}, {'v', 4}, {'w', 95},
    {'R', 9}, {'w', 97}, {'j', 101}, {'w', 105}, {'w', 99}, {'w', 107}, {'j', 110}, {'w', 113}, {'w', 102}, {'p', 0}, {'t', 4}, {'w', 117},
    {'R', 10}, {'j', 115}, {'j', 114}, {'w', 109}, {'w', 112}, {'j', 114}, {'w', 115}, {'w', 117}, {'w', 115}, {'w', 105}, {'w', 108}, {'j', 110}, {'w', 115}, {'j', 117}, {'j', 115}, {'j', 114},
    {'w', 109}, {'j', 107}, {'w', 98}, {'j', 96}, {'w', 95}, {'p', 0}, {'t', 4}, {'w', 105}, {'j', 103}, {'w', 92},
    {'R', 11}, {'Z', 0}, {'j', 91}, {'w', 88}, {'w', 79}, {'j', 78}, {'j', 77}, {'w', 74},
    {'R', 12}, {'w', 67}, {'w', 62}, {'p', 0}, {'w', 61}, {'p', 0}, {'t', 12}, {'w', -2}, {'p', 0}, {'t', 12}, {'R', 12}, {'w', 67}, {'t', 60},
  };
  static const Step machines_partner[] = {
    {'r', 8}, {'w', 49}, {'p', 0}, {'t', 12},
    {'r', 9}, {'X', 65}, {'w', 68}, {'l', 69}, {'j', 70}, {'l', 81}, {'w', 84}, {'X', 85}, {'w', 88}, {'v', 10}, {'j', 90}, {'v', 4}, {'w', 95},
    {'r', 10}, {'w', 97}, {'w', 107}, {'j', 110}, {'w', 113}, {'w', 102}, {'p', 0}, {'t', 4}, {'w', 117},
    {'r', 11}, {'w', 115}, {'w', 105}, {'j', 103}, {'w', 92}, {'Z', 0}, {'j', 91}, {'w', 88}, {'r', 12}, {'w', 79}, {'j', 78}, {'j', 77}, {'w', 69}, {'t', 60},
  };
  static const Step climb[] = {
    {'t', 12}, {'w', 67}, {'p', 0}, {'t', 12},
    {'R', 13}, {'w', 122}, {'w', 127}, {'B', 124}, {'j', 125}, {'j', 126}, {'X', 127}, {'w', 129}, {'v', 10}, {'v', 16}, {'j', 132}, {'v', 10}, {'w', 134}, {'w', 136},
    {'R', 14}, {'w', 137}, {'p', 0}, {'t', 4}, {'w', 153}, {'B', 150}, {'j', 151}, {'B', 148}, {'j', 149}, {'j', 151}, {'w', 152}, {'b', 0}, {'w', 152}, {'p', 0}, {'t', 4},
    {'w', 139}, {'p', 0}, {'t', 4}, {'w', 140}, {'b', 0}, {'w', 146}, {'p', 0}, {'t', 4}, {'w', 139}, {'b', 0}, {'w', 137}, {'p', 0}, {'t', 4},
    {'w', 141}, {'p', 0}, {'t', 4}, {'w', 157}, {'w', 159}, {'j', 161}, {'j', 159}, {'j', 161}, {'w', 162}, {'b', 0}, {'w', 161}, {'p', 0}, {'t', 4}, {'w', 143},
    {'R', 15}, {'w', 146}, {'p', 0}, {'t', 4}, {'b', 0}, {'w', 162}, {'b', 0}, {'w', 157}, {'b', 0}, {'w', 157}, {'p', 0}, {'t', 4},
    {'w', 148}, {'p', 0}, {'t', 4}, {'c', 171}, {'C', 174}, {'w', 177}, {'b', 0}, {'w', 177}, {'p', 0}, {'t', 4},
    {'w', 150}, {'p', 0}, {'t', 4}, {'w', 141}, {'b', 0}, {'t', 12}, {'u', 137}, {'b', 0}, {'w', 138}, {'p', 0}, {'t', 4},
    {'w', 152}, {'p', 0}, {'t', 4}, {'w', 147}, {'X', 148}, {'w', 150}, {'X', 151}, {'w', 153}, {'b', 0}, {'w', 154}, {'p', 0}, {'t', 4},
    {'w', 166}, {'j', 167}, {'j', 165}, {'j', 167}, {'j', 168}, {'w', 170}, {'R', 16}, {'p', 0}, {'t', 60},
  };
  static const Step climb_partner[] = {
    {'r', 13}, {'w', 67}, {'p', 0}, {'t', 12},
    {'r', 14}, {'w', 122}, {'w', 126}, {'h', 125}, {'j', 126}, {'X', 127}, {'w', 129}, {'v', 10}, {'v', 16}, {'j', 132}, {'v', 10}, {'w', 134}, {'w', 138},
    {'r', 15}, {'w', 143}, {'r', 16}, {'w', 166}, {'j', 167}, {'j', 165}, {'j', 167}, {'j', 168}, {'w', 169}, {'t', 60},
  };
  static const Step magma_yoshi[] = {
    {'w', 0}, {'t', 24}, {'j', 2}, {'L', 7}, {'w', 2}, {'O', 10}, {'L', 7}, {'t', 60},
  };
  static const Step magma_partner[] = {
    {'w', 2}, {'r', 2}, {'w', 5}, {'j', 8}, {'j', 10}, {'j', 12}, {'j', 14}, {'j', 15}, {'j', 16}, {'j', 18}, {'j', 18}, {'w', 21},
    {'r', 3}, {'w', 23}, {'w', 25}, {'w', 28}, {'j', 31}, {'w', 33}, {'j', 35}, {'w', 35}, {'j', 37}, {'j', 38}, {'w', 41},
    {'r', 4}, {'w', 43}, {'w', 45}, {'w', 49}, {'j', 53}, {'j', 51}, {'w', 51}, {'j', 54}, {'w', 57},
    {'r', 5}, {'w', 54}, {'w', 52}, {'j', 49}, {'j', 51}, {'w', 51}, {'j', 48}, {'w', 48}, {'j', 46}, {'j', 43}, {'w', 38},
    {'r', 6}, {'w', 34}, {'w', 31}, {'w', 29}, {'j', 27}, {'j', 26}, {'j', 26}, {'j', 25}, {'w', 25}, {'j', 23}, {'w', 21},
    {'r', 7}, {'w', 14}, {'j', 12}, {'j', 15}, {'w', 14}, {'C', 11}, {'w', 6}, {'t', 60},
  };
  // Ticket 272: SMW_OW_FINDFORT=14 SMW_OW_RULES=50 SMW_OW_GIVE=7, scripts 218/219. 220 loses first, 222 resumes.
  // Ticket 279, FINDFORT=15, RULES=242: the cloud nest. The partner waits for the switch.
  static const Step nest[] = {
    {'w', 2}, {'R', 1}, {'w', 5}, {'v', 21}, {'v', 22}, {'j', 8}, {'v', 17}, {'w', 11}, {'w', 13},
    {'R', 2}, {'B', 15}, {'j', 16}, {'w', 17}, {'B', 20}, {'j', 21}, {'w', 22}, {'j', 25}, {'w', 27},
    {'R', 3}, {'w', 28}, {'b', 0}, {'j', 31}, {'w', 34}, {'v', 21}, {'v', 22}, {'j', 37}, {'w', 37}, {'v', 14}, {'j', 34},
    {'R', 4}, {'w', 30}, {'R', 5}, {'F', 0}, {'w', 9}, {'w', 5}, {'R', 6}, {'w', 3}, {'p', 0}, {'t', 4}, {'w', 1}, {'p', 0}, {'t', 8}, {'w', 5}, {'p', 0}, {'t', 8},
  };
  // Ticket 279, FINDFORT=16. Turn each valve once, even with a partner.
  static const Step wreck[] = {
    {'w', 2}, {'R', 1}, {'b', 0}, {'t', 10}, {'u', 8}, {'j', 11}, {'w', 14},
    {'R', 2}, {'u', 17}, {'j', 20}, {'w', 20}, {'b', 0}, {'t', 10}, {'w', 18}, {'w', 28},
    {'R', 3}, {'w', 29}, {'b', 0}, {'t', 12}, {'y', 15}, {'s', 38}, {'u', 36},
    {'J', 36}, {'w', 36}, {'R', 4}, {'j', 35}, {'j', 33}, {'w', 31}, {'R', 5}, {'F', 0},
    {'u', 8}, {'w', 5}, {'R', 6}, {'w', 2}, {'w', 1}, {'p', 0}, {'t', 8}, {'w', 5}, {'p', 0}, {'t', 8},
  };
  static const Step lookout[] = {
    {'w', 2}, {'R', 1}, {'w', 4}, {'b', 0}, {'w', 13},
    {'R', 2}, {'j', 16}, {'w', 21}, {'w', 25},
    {'R', 3}, {'w', 26}, {'b', 0}, {'t', 2}, {'j', 28}, {'w', 29}, {'t', 2}, {'j', 32}, {'w', 33}, {'j', 36}, {'w', 36}, {'j', 33},
    {'R', 4}, {'w', 33}, {'w', 30}, {'R', 5}, {'F', 0}, {'w', 10}, {'w', 3},
    {'R', 6}, {'p', 0}, {'t', 4}, {'w', 1}, {'p', 0}, {'t', 32}, {'w', 5}, {'p', 0}, {'t', 60},
  };
  static const Step house1[] = {
    {'w', 2}, {'R', 1}, {'w', 5}, {'b', 0}, {'w', 7}, {'p', 0}, {'t', 4}, {'w', 12}, {'j', 14}, {'w', 19},
    {'R', 2}, {'w', 21}, {'b', 0}, {'w', 24}, {'D', 0}, {'w', 34}, {'j', 37}, {'w', 36}, {'e', 34},
    {'R', 3}, {'b', 0}, {'w', 34}, {'e', 36}, {'w', 35}, {'j', 33}, {'j', 31}, {'j', 30}, {'w', 28}, {'w', 22}, {'R', 4}, {'F', 0}, {'w', 10}, {'w', 3}, {'R', 5}, {'p', 0}, {'t', 4}, {'w', 1}, {'p', 0}, {'t', 32}, {'w', 5}, {'p', 0}, {'t', 60},
  };
  static const Step house1_partner[] = {
    {'w', 2}, {'r', 2}, {'w', 7}, {'p', 0}, {'t', 4}, {'w', 12}, {'j', 14}, {'w', 19}, {'r', 3}, {'w', 34}, {'j', 37}, {'w', 36}, {'e', 34},
    {'r', 4}, {'b', 0}, {'w', 34}, {'e', 36}, {'w', 35}, {'j', 33}, {'j', 31}, {'j', 30}, {'w', 28}, {'w', 22}, {'F', 0}, {'r', 5}, {'w', 10}, {'w', 1}, {'p', 0}, {'t', 32}, {'w', 5}, {'p', 0}, {'t', 60},
  };
  static const Step house2[] = {
    {'w', 2}, {'R', 1}, {'w', 8}, {'b', 0}, {'w', 11}, {'j', 14}, {'w', 19},
    {'R', 2}, {'w', 21}, {'b', 0}, {'G', 24}, {'w', 29}, {'b', 0}, {'j', 31}, {'w', 34}, {'j', 37}, {'w', 36}, {'e', 34},
    {'R', 3}, {'b', 0}, {'w', 34}, {'e', 36}, {'w', 35}, {'j', 32}, {'w', 31}, {'b', 0}, {'w', 28}, {'w', 22}, {'R', 4}, {'F', 0}, {'w', 10}, {'w', 3}, {'R', 5}, {'p', 0}, {'t', 4}, {'w', 1}, {'p', 0}, {'t', 32}, {'w', 5}, {'p', 0}, {'t', 60},
  };
  static const Step house2_partner[] = {
    {'w', 2}, {'r', 2}, {'w', 11}, {'j', 14}, {'w', 19}, {'r', 3}, {'w', 29}, {'j', 31}, {'w', 34}, {'j', 37}, {'w', 36}, {'e', 34},
    {'r', 4}, {'b', 0}, {'w', 34}, {'e', 36}, {'w', 35}, {'j', 32}, {'w', 31}, {'b', 0}, {'w', 28}, {'w', 22}, {'F', 0}, {'r', 5}, {'w', 10}, {'w', 1}, {'p', 0}, {'t', 32}, {'w', 5}, {'p', 0}, {'t', 60},
  };
  static const Step house3[] = {
    {'w', 1}, {'R', 1}, {'w', 11}, {'j', 10}, {'j', 8}, {'w', 8}, {'p', 0}, {'t', 4}, {'w', 3}, {'p', 0}, {'t', 4}, {'w', 1}, {'w', 6}, {'p', 0}, {'t', 4}, {'w', 3}, {'p', 0}, {'t', 4}, {'j', 15}, {'w', 19},
    {'R', 2}, {'w', 21}, {'b', 0}, {'w', 24}, {'D', 0}, {'G', 29}, {'w', 34}, {'j', 37}, {'w', 36}, {'e', 34},
    {'R', 3}, {'G', 33}, {'j', 31}, {'b', 0}, {'w', 33}, {'t', 6}, {'p', 0}, {'G', 28}, {'w', 29}, {'p', 0}, {'w', 27}, {'w', 22}, {'R', 4}, {'F', 0}, {'w', 10}, {'w', 3}, {'R', 5}, {'p', 0}, {'t', 4}, {'w', 1}, {'p', 0}, {'t', 32}, {'w', 5}, {'p', 0}, {'t', 60},
  };
  static const Step house3_partner[] = {
    {'w', 1}, {'r', 2}, {'w', 3}, {'p', 0}, {'t', 4}, {'j', 15}, {'w', 19},
    {'r', 3}, {'w', 34}, {'j', 37}, {'w', 36}, {'e', 34}, {'r', 4}, {'w', 27}, {'w', 22}, {'F', 0}, {'r', 5}, {'w', 10}, {'w', 1}, {'p', 0}, {'t', 32}, {'w', 5}, {'p', 0}, {'t', 60},
  };
  static const Step house4[] = {  // Ticket 244, with FINDFORT=12. The partner table has it too: no script for two yet.
    {'w', 2}, {'R', 1}, {'w', 7}, {'t', 20}, {'j', 9}, {'w', 12}, {'j', 14}, {'w', 19},
    {'R', 2}, {'w', 22}, {'t', 8}, {'w', 34}, {'j', 37}, {'w', 36}, {'e', 34},
    {'R', 3}, {'w', 34}, {'j', 38}, {'b', 0}, {'w', 37}, {'j', 33}, {'w', 31}, {'b', 0}, {'w', 27}, {'w', 22}, {'R', 4}, {'F', 0}, {'w', 10}, {'w', 3}, {'R', 5}, {'p', 0}, {'t', 4}, {'w', 1}, {'p', 0}, {'t', 32}, {'w', 5}, {'p', 0}, {'t', 60},
  };
  static const Step house5[] = {  // Ticket 245, with FINDFORT=13; no script for two yet.
    {'w', 1}, {'R', 1}, {'w', 11}, {'j', 10}, {'j', 8}, {'w', 8}, {'p', 0}, {'t', 4}, {'w', 3}, {'p', 0}, {'t', 4}, {'w', 1}, {'w', 6}, {'p', 0}, {'t', 4}, {'w', 3}, {'p', 0}, {'t', 4}, {'j', 15}, {'w', 19},
    {'R', 2}, {'w', 25}, {'t', 20}, {'j', 27}, {'w', 30}, {'j', 32}, {'w', 37},
    {'R', 3}, {'w', 40}, {'G', 46}, {'w', 52}, {'j', 55}, {'w', 54}, {'e', 52},
    {'R', 4}, {'w', 52}, {'j', 56}, {'b', 0}, {'w', 55}, {'j', 51}, {'w', 49}, {'b', 0}, {'w', 45}, {'w', 40},
    {'R', 5}, {'j', 37}, {'b', 0}, {'w', 39}, {'p', 0}, {'t', 4}, {'w', 40}, {'j', 37}, {'j', 35}, {'w', 33}, {'p', 0}, {'t', 4}, {'w', 29}, {'b', 0}, {'w', 40}, {'w', 30}, {'w', 26},
    {'R', 6}, {'F', 0}, {'w', 10}, {'w', 3}, {'R', 7}, {'p', 0}, {'t', 4}, {'w', 1}, {'p', 0}, {'t', 32}, {'w', 5}, {'p', 0}, {'t', 60},
  };
  static const struct { const Step *steps; unsigned count; } house[2][kOwHouses] = {
    {{house1, countof(house1)}, {house2, countof(house2)}, {house3, countof(house3)}, {house4, countof(house4)}, {house5, countof(house5)}},
    {{house1_partner, countof(house1_partner)}, {house2_partner, countof(house2_partner)}, {house3_partner, countof(house3_partner)}, {house4, countof(house4)}, {house5, countof(house5)}},
  };
  static unsigned at, t;
  static int stuck;
  static bool was_fast;
  bool fast;
  static int row, wet, longest, from_y, rests;
  static int hall, which_side = -1;  // The side stronghold: 0 is the lookout.
  static bool seen, lost;
  const Step *steps = script == 212 ? climb_partner : script >= 211 ? climb : script == 205 || script == 209 ? machines_partner : script >= 204 ? machines : script == 201 ? halls_partner : script >= 200 ? halls : script == 184 ? magma_yoshi : script == 151 || script == 156 ? magma_partner : script >= 150 ? magma : script == 130 || script == 135 || script == 136 ? ruin : script == 131 || script == 137 ? ruin_partner : script == 138 ? ruin_big : script == 139 ? ruin_yoshi : script == 132 ? ruin_crush : script == 134 ? ruin_again : script == 110 || script == 114 ? manor : script == 111 || script == 115 ? manor_partner : script == 116 ? manor_ghost : script == 112 ? manor_dark : script == 90 || script == 92 || script == 95 || script == 99 ? tower : script == 91 || script == 96 ? tower_partner : script == 63 || script == 84 ? sunken : script == 64 || script == 85 ? sunken_partner : script == 65 ? sunken_again : script == 60 || script == 62 || script == 74 ? spore : script == 61 || script == 75 ? spore_partner : script == 41 ? partner : script == 44 ? follower : solo;
  unsigned count = script == 212 ? countof(climb_partner) : script >= 211 ? countof(climb) : script == 205 || script == 209 ? countof(machines_partner) : script >= 204 ? countof(machines) : script == 201 ? countof(halls_partner) : script >= 200 ? countof(halls) : script == 184 ? countof(magma_yoshi) : script == 151 || script == 156 ? countof(magma_partner) : script >= 150 ? countof(magma) : script == 130 || script == 135 || script == 136 ? countof(ruin) : script == 131 || script == 137 ? countof(ruin_partner) : script == 138 ? countof(ruin_big) : script == 139 ? countof(ruin_yoshi) : script == 132 ? countof(ruin_crush) : script == 134 ? countof(ruin_again) : script == 110 || script == 114 ? countof(manor) : script == 111 || script == 115 ? countof(manor_partner) : script == 116 ? countof(manor_ghost) : script == 112 ? countof(manor_dark) : script == 90 || script == 92 || script == 95 || script == 99 ? countof(tower) : script == 91 || script == 96 ? countof(tower_partner) : script == 63 || script == 84 ? countof(sunken) : script == 64 || script == 85 ? countof(sunken_partner) : script == 65 ? countof(sunken_again) : script == 60 || script == 62 || script == 74 ? countof(spore) : script == 61 || script == 75 ? countof(spore_partner) : script == 41 ? countof(partner) : script == 44 ? countof(follower) : countof(solo);
  unsigned first = script == 45 ? 0 : script == 43 ? count - 4 : count;  // 40 ends by looking into the boss's room.
  if (script >= 43 && script <= 45)
    count = first + countof(ending);
  if (script == 92) {
    for (first = 0; steps[first].op != 'b'; first++) {}
    count = ++first + countof(tower_again);
  }
  if (script == 74 || script == 75)  // Without the short way out, and the partner's wait.
    first -= script == 74 ? 3 : 1, count = first + countof(iggy);
  if (script == 84 || script == 85 || (script >= 95 && script < 110))
    first -= script == 85 || script == 96, count = first + countof(morton);
  if (script == 136 || script == 137)
    first -= script == 136 ? 3 : 1, count = first + countof(ludwig);
  if (script >= 155 && script <= 157)
    first -= script == 156 ? 1 : 3, count = first + countof(wendy);
  if (script == 114 || script == 115)  // Without the look at the gate, and the partner's wait.
    first -= script == 114 ? 4 : 1, count = first + countof(ludwig);
  if (script == 62) {
    for (first = 0; spore[first++].op != 'd'; ) {}
    count = first + countof(again);
  }
  int player = g_coop ? CoopLocalPlayer(g_coop) : 0, slot = 0;
  for (int s = OwZoneSlots() - 1; s >= 0; s--)
    if (OwZonePlayer(s) == player)
      slot = s;
  const OwFortMan *m = &g_ow.forts.man[player < 0 ? 0 : player];
  if (script >= 218) {
    static int which;
    if (m->fort > kFortHouse) which = m->fort - 1 - kFortHouse;
    which_side = which - (kFortLookout - kFortHouse);
    if (which_side == 0) steps = lookout, first = count = countof(lookout);
    else if (which_side == 1) steps = nest, first = count = countof(nest);
    else if (which_side == 2) steps = wreck, first = count = countof(wreck);
    else steps = house[script & 1][which].steps, first = count = house[script & 1][which].count;
  }
  if (at == count || (!m->fort && !g_ow.arena))
    return 0;
  if ((script == 203 || script == 206 || script == 210 || script == 213 || script == 222) && !at && !t) {
    while (at < count && (steps[at].op != 'R' || steps[at].n != m->room)) at++;
    at %= count;  // Not begun yet.
  }
  Step s = at < first ? steps[at] : script == 62 ? again[at - first] : script == 92 ? tower_again[at - first] : script >= 155 ? wendy[at - first] : script >= 114 ? ludwig[at - first] : script >= 84 ? morton[at - first] : script >= 74 ? iggy[at - first] : ending[at - first];
  bool air = *SmwPlayerCtxByte(slot, &player_in_air_flag) != 0, done = false;
  int dx = s.n * 16 - m->x;
  uint32 pad = dx > 2 ? 0x80 : dx < -2 ? 0x40 : 0;
  bool water = *SmwPlayerCtxByte(slot, &player_swimming_flag) != 0;
  const OwFortUse *use = OwFortUseOf(&g_ow.forts, m->fort - 1, m->room);
  bool over = OwFortDone(&g_ow.forts, m->fort - 1, m->room), lift = false, beat = over;
  if (m->room && strchr("lB", s.op)) {
    int from = s.op == 'B' && at && steps[at - 1].op == 'l' ? steps[at - 1].n : s.n, left, top;  // Off a lift onto a beat: both at once.
    const OwFortRoom *r = &OwFortDefAt(m->fort - 1)->room[m->room - 1];
    for (int i = r->first; i < r->first + r->count; i++) {
      const OwFortPart *p = &OwFortDefAt(m->fort - 1)->parts[i];
      if (p->kind == kFortBeat && p->x == s.n)
        beat |= OwFortBeatLeft(&g_ow.forts, m->fort - 1, m->room, p) > 60;
      if (p->kind == kFortLift && (OwFortLiftAt(&g_ow.forts, m->fort - 1, m->room, p, &left, &top), left == from * 16))
        lift = true;
    }
    beat &= from == s.n || lift;
  }
  // Two on the narrow step at the wreck's second valve would bounce off each other (ticket 282): the partner comes after.
  if (which_side == 2 && (script & 1) && m->room == 2 && s.op == 'j' && !over && !(use && use->channels & 1)) return 0;
  wet = water ? wet + 1 : 0, longest = IntMax(longest, wet);
  t++;
  switch (s.op) {
  case 'y': pad = 0, row = s.n, done = true; break;
  case 's':
    done = !pad && abs(m->y + 31 - (row * 16 + 8)) < 14;
    pad |= m->y + 31 > row * 16 + 15 && t % 12 < 4;
    break;
  case 'u':
    done = !pad && !air && !water;
    pad |= 0x10 | (pad && t % 24 < 20);
    break;
  case 'w':
    done = g_ow.arena || (!pad && !air);  // Taken along to the fight on the way.
    if (which_side == 2 && m->room == 4 && abs((int8)*SmwPlayerCtxByte(slot, &player_xspeed)) > 4) done = false;  // Brake: the ledge over the hatch is short.
    // In a crowd someone can stand under the second block. Hop out of the half-filled shaft.
    if (steps == lookout && s.n == 21 && t > 120 && pad && t % 18 < 8) pad |= 1;
    break;
  case 'J': {  // The hatch drains when anyone crosses it. Climb the dry steps if the water has gone.
    static int from;  // The step last stood on.
    int feet = (m->y + 31) >> 4;
    if (!air || (int8)*SmwPlayerCtxByte(slot, &player_yspeed) < -80) from = feet;  // Or a partner's head.
    int col = from >= 16 ? air ? 37 : 35 : from >= 13 ? air && feet <= 12 ? 38 : 37 : from >= 11 ? 36 : feet >= 8 ? 37 : 36;
    int delta = col * 16 - m->x;
    pad = delta < -3 ? 0x40 : delta > 3 ? 0x80 : 0;
    if (air || (from >= 13 ? !pad : t % 12 >= 4)) pad |= 1;
    if (from == 10 && !air) pad = m->x < 36 * 16 + 8 ? t % 3 ? 0 : 0x80 : 1;  // To the edge in small steps, and straight up past the ledge.
    done = feet <= 7 && !air;
    break;
  }
  case 'B': pad = 0, done = beat; break;
  case 'l':  // It has just come, or it does not leave.
    pad = 0, rests = lift ? rests + 1 : 0, seen |= !lift;
    done = lift && (seen || rests > kFortLiftWait);
    break;
  case 'v': {  // The lift that goes up and down has its top at this row.
    const OwFortRoom *r = &OwFortDefAt(m->fort - 1)->room[m->room ? m->room - 1 : 0];
    pad = 0;
    for (int i = r->first, left, top; i < r->first + r->count; i++)
      if (OwFortDefAt(m->fort - 1)->parts[i].kind == kFortLift && OwFortDefAt(m->fort - 1)->parts[i].a == OwFortDefAt(m->fort - 1)->parts[i].x)
        OwFortLiftAt(&g_ow.forts, m->fort - 1, m->room, &OwFortDefAt(m->fort - 1)->parts[i], &left, &top), done |= top == s.n * 16;
    break;
  }
  case 'X': {
    pad = 0, done = true;
    const OwFortRoom *r = &OwFortDefAt(m->fort - 1)->room[m->room ? m->room - 1 : 0];
    OwForts later = g_ow.forts;
    for (int i = 0; use && i < 70; i += 10) {
      for (int k = r->first, act; k < r->first + r->count; k++) {
        const OwFortPart *p = &OwFortDefAt(m->fort - 1)->parts[k];
        if (p->kind == kFortCrusher && p->x == s.n)
          done &= OwFortCrusherAt(&later, m->fort - 1, m->room, p, &act) == (p->y + 1) * 16 && act == kFortCrushUp;
      }
      for (int j = 0; j < kFortUses; j++) later.use[j].clock += 10;
    }
    break;
  }
  case 'H': {  // The hatch over the column is open, and has only just opened.
    pad = 0, done = true;
    const OwFortRoom *r = &OwFortDefAt(m->fort - 1)->room[m->room ? m->room - 1 : 0];
    for (int i = r->first; use && i < r->first + r->count; i++) {
      const OwFortPart *p = &OwFortDefAt(m->fort - 1)->parts[i];
      if (p->kind == kFortBeat && p->x == s.n)
        done &= (use->clock + p->c) % p->a >= p->b && (use->clock + p->c) % p->a < p->a - 105;
    }
    break;
  }
  case 'U': {  // Up from a cap: to the edge of the hole, and over it at the top.
    if (t == 1) from_y = m->y;
    int edge = (s.n + (pad & 2 ? 3 : -2)) * 16 + (pad & 2 ? 6 : -6);
    if (from_y - m->y < 62 && t < 40 && (pad & 2 ? m->x <= edge : m->x >= edge)) pad = 0;
    pad |= 1;
    done = !air && t > 2;
    if ((done || m->y > from_y + 24) && from_y - m->y < 48) {  // The hatch was shut: once more, from the lower cap after a fall all the way.
      for (int legs = m->y - from_y > 8 ? 2 : 1; legs; legs--)
        while (at && steps[--at].op != 'H') {}
      t = 0, rests = 0;
      return 0;
    }
    break;
  }
  case 'K': {  // To the column, with a blow for every enemy on the way.
    int near = 999;
    for (int k = 0; k < 12; k++) {
      int ex = GetSprXPos(k) - (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos), ey = GetSprYPos(k) - (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos);
      if (spr_current_status[k] == 8 && OwEnemyBySprite(spr_spriteid[k]) && !(spr_spriteid[k] == 0x30 && spr_table1534[k]) && abs(ex) < abs(near) && abs(ey - 16) < 24)
        near = ex;
    }
    done = !pad && !air;
    if (t == 1) from_y = m->y;
    if (s.n == 52 && !air && m->y > from_y + 24) {  // Knocked down a storey: up again.
      at -= 3, t = 0, rests = 0;
      return 0;
    }
    if (script == 202 && !lost) done = false;  // Meets them with empty hands.
    else if (abs(near) < 40) pad = (t % 24 < 2 ? near > 0 ? 0x80 : 0x40 : 0) | (t % 24 == 4 ? kPadBreak : 0), done = false;
    break;
  }
  case 'D': pad = 0, done = !use || !(use->channels >> s.n & 1); break;
  case 'T': pad = t == 5 ? kPadPlace : 0, done = t > 30; break;  // Whatever is in the hand.
  case 'k': {  // The wall in this column is there, or with a minus gone.
    int row = (m->y + 31) >> 4;
    pad = 0, done = (OwTileAt(OwFortSiteAt(g_ow.seed, m->fort - 1)->x + abs(s.n), OwFortSiteAt(g_ow.seed, m->fort - 1)->y + row - g_ow.window_y0) == kMatCastleStone) == (s.n > 0);
    break;
  }
  case 'G': {  // No Boo will come by this column for the next second.
    OwForts later = g_ow.forts;
    pad = 0, done = true;
    const OwFortRoom *r = &OwFortDefAt(m->fort - 1)->room[m->room - 1];
    for (int i = 0; i < 70; i++) {
      for (int j = 0; j < kFortUses; j++) later.use[j].clock++;
      for (int k = 0, bx, by; k < kFortRingSize * r->count; k++) {
        const OwFortPart *ring = &OwFortDefAt(m->fort - 1)->parts[r->first + k / kFortRingSize];
        if (ring->kind == kFortRing && OwFortRingBoo(&later, m->fort - 1, m->room, ring, k % kFortRingSize, &bx, &by))
          done &= abs(bx - s.n * 16 - 8) > 26 || by < m->y - 8;
      }
    }
    break;
  }
  case 'S': {  // The room's Boo: he comes from behind, and gets the sword when he is there.
    int near = 999, below = 0;
    for (int k = 0; k < 12; k++)
      if (spr_current_status[k] == 8 && spr_spriteid[k] == 0x37)
        near = GetSprXPos(k) - (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos), below = GetSprYPos(k) - (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos);
    pad = near == 999 || t % 8 ? 0 : (near > 0) == (abs(near) < 26) ? 0x80 : 0x40;
    if (abs(near) < 30 && below > -16) pad |= t % 60 < 20;  // Small, he only reaches him from a jump.
    if (abs(near) < 30 && below > 4 && t % 8 == 2) pad |= kPadBreak;
    done = near == 999 && t > 30;
    break;
  }
  case 'L': {  // To the column, and there until the lava has sent the player back. 152 and 153 do it in half of the rooms each.
    static int from;
    static bool back;
    const OwFortRoom *r = &OwFortDefAt(m->fort - 1)->room[m->room ? m->room - 1 : 0];
    int level = use ? OwFortLava(&g_ow.forts, m->fort - 1, m->room, r->left) : 0;
    back = t > 1 && (back || abs(m->x - from) > 24);
    done = script < 152 || script == 155 || (script < 154 && (m->room > 3) != (script == 153)) || (t > 1 && abs(m->x - from) > 24);
    if (script == 157 || script == 184) {
      done = back && level == 16 * r->off;
      if (level == 16 * r->on || t > 1200) pad = ((m->room < 4) == (t % 400 < 240) ? 0x80 : 0x40) | (t % 40 < 25);
      if (back) pad = 0;
    }
    if (done) pad = 0;
    from = m->x;
    break;
  }
  case 'Z':  // Reznor. 208 and 209 first stand still until he has won.
    pad = 0, done = g_ow.story.minis & kOwMiniReznor;
    if (!done && (script < 208 || script > 209 || lost)) OwReznorScript(slot, script == 207 || script == 210, &pad);
    break;
  case 'F':  // Big Boo. Back from the lantern the hall is to the left. 220 and 221 first stand still until he has won.
    hall = OwFortDefAt(m->fort - 1)->rooms - 1;
    pad = m->room == hall ? 0 : 0x40, done = OwStoryBossBeaten(OwFortDefAt(m->fort - 1)->number);
    if (m->room == hall - 1 && t > 60 && !lost) lost = true, printf("ow fort script f%u lost to %s, back at %d,%d\n", g_ow.clock, which_side >= 0 ? "the mini-boss" : "Big Boo", m->x >> 4, (m->y + 31) >> 4), fflush(stdout);
    if (!done && steps == wreck && m->room == hall && script / 2 == 110 && !lost)
      pad = m->x > 26 * 16 ? 0x40 : 0;  // Swim into the school.
    if (!done && steps == nest && m->room == hall && script / 2 == 110 && !lost)
      pad = (m->x > 20 * 16 ? 0x40 : 0x80) | (t % 40 < 28);  // Jump into the rain until the wipe.
    if (!done && m->room == hall && (script / 2 != 110 || lost)) {
      if (which_side >= 0) {
        for (int i = 0; i < kOwBossSlots; i++) {
          const OwBoss *b = &g_ow.bosses[i];
          if (b->kind > kOwBossCaptain && b->players >> player & 1) pad = 0, OwSideScript(slot, b, t, &pad);
          if (b->kind != kOwBossCaptain) continue;
          int delta = (b->body[0].x >> 4) + 8 * 16 - m->x - 8;
          pad = (delta > 4 ? 0x80 : delta < -4 ? 0x40 : 0) | (air || t % 6 < 3);
          if (b->state == kBossDizzy || b->state == kBossCall) pad &= ~1u;
          if (abs(delta) < 52 && t % 24 == 1) pad |= kPadBreak;
        }
      } else OwBigBooScript(slot, &pad);
    }
    break;
  case 'q': pad = 0, done = over || (use && use->clock % 720 / 10 == s.n); break;
  case 'h':  // Up through a hole, and then to the side.
    if (t < 3) from_y = m->y;
    if (from_y - m->y < 47 && abs(dx) < 16)
      pad = 0;
    pad = t < 3 ? 0 : pad | (t < 40 ? 1 : 0);
    done = t > 10 && !air;
    break;
  case 'e':  // The same, straight up whatever the column.
    if (t < 3) from_y = m->y;
    pad = t < 3 ? 0 : (from_y - m->y < 50 ? 0 : pad) | (t < 40 ? 1 : 0);
    done = t > 10 && !air;
    break;
  case 'j':
    pad = t < 3 ? 0 : pad | (t < 30 ? 1 : 0);
    done = t > 10 && !air;
    break;
  case 'c': case 'd':
    if (s.op == 'c')
      pad = !air && t % 8 < 3 ? 0 : pad | 1;
    fast = (int8)*SmwPlayerCtxByte(slot, &player_yspeed) < -90;  // No jump of the player's own is that fast.
    done = fast && !was_fast, was_fast = fast;
    break;
  case 'C': pad |= 1, done = !air && t > 2; break;
  case 'b': case 'p':
    if (which_side >= 0 && s.op == 'b' && (over || (use && use->channels & 1) || (script & 1))) {
      pad = 0, done = over || (use && use->channels & 1);
      break;
    }
    pad = t == 5 ? s.op == 'b' ? kPadBreak : kPadPlace : 0;
    done = t > 12;
    if (script == 135) {  // Wait until the key is gone, then take it again.
      static bool had, late;
      bool key = g_ow.forts.key[player < 0 ? 0 : player] != 0;
      had |= key;
      if (had && !late && (done = !key))
        late = true, at--;
    }
    break;
  case 'O': pad = 0x20, done = t >= s.n * 10u; break;
  case 't':
    // Step clear of the switch overhead before the first jump, even after waiting for late arrivals.
    pad = steps == lookout && m->room == 3 && m->x < 26 * 16 + 7 ? 0x80 : 0;
    done = t >= s.n * 10u;
    break;
  case 'r': pad = 0, done = g_ow.forts.man[0].room >= s.n; break;
  case 'R':
    pad = 0, done = true;
    for (int p = 0; p < (g_coop ? g_simultaneous_players : 1); p++) done &= g_ow.forts.man[p].room == s.n || (which_side == 2 && g_ow.forts.man[p].room > s.n);
    break;
  case 'f':
    if (script < 74)
      OwBossScript(script, &pad);
    else if (g_ow.arena)
      OwArenaScript(script, t, &pad);
    else if (!g_ow.bosses[0].kind && (script == 74 || script == 84 || script == 95 || script == 99 || script == 114 || script == 136 || (script >= 155 && script != 156)) && t % 30 == 0)  // Also after a lost fight.
      pad = kPadPlace;
    done = OwStoryBossBeaten(script < 74 ? 1 : script < 84 ? 2 : script < 95 ? 3 : script < 110 ? 4 : script < 130 ? 5 : script < 150 ? 6 : 7) && !g_ow.bosses[0].kind && !g_ow.arena;
    break;
  }
  if (script == 99 && air && t % 16 == 0 && s.op != 'p' && m->room != 4) pad |= kPadPlace;
  if (script == 202 && !lost && at > 1 && m->alive && m->room == 1 && steps[at].op == 'K') {  // Back at the gate's lantern.
    printf("ow fort script f%u lost in the guard post, back at %d,%d\n", g_ow.clock, m->x >> 4, (m->y + 31) >> 4), fflush(stdout);
    lost = true, at = 1, t = 0;
    return 0;
  }
  if ((steps == machines || steps == machines_partner) && m->alive && m->room == 7 && s.op == 'Z') {
    printf("ow fort script f%u lost to Reznor, back at %d,%d\n", g_ow.clock, m->x >> 4, (m->y + 31) >> 4), fflush(stdout);
    lost = true, at = steps == machines ? 0 : 1, t = 0;
    return 0;
  }
  if (steps == halls && done && s.op == 'R' && s.n == 5 && (!use || use->channels & 1))
    at += 5;  // The valve is turned already, or the room finished.
  if (done || (s.op != 'r' && s.op != 'R' && s.op != 'f' && s.op != 'Z' && s.op != 'F' && t == (script == 135 || script == 157 || script == 184 || script == 202 ? 3000 : 900) && ++stuck)) {
    printf("ow fort script f%u step %u (%c %d) %s: room %d, %d.%d,%d\n", g_ow.clock, at, s.op, s.n, done ? "done" : "STUCK", m->room, m->x >> 4, m->x & 15, (m->y + 31) >> 4);
    fflush(stdout);
    at++, t = 0, rests = 0, seen = false;
    if (at == count)
      printf("ow fort script finished, %d stuck, finished rooms %03x, longest swim %d frames\n", stuck, g_ow.forts.save[m->fort - 1].finished, longest), fflush(stdout);
  }
  return pad;
}

// Ticket 089a. 190: from the first village (SMW_OW_FINDVILLAGE=1) or anywhere in the castle: the travel pipe, the great gate, Larry, the
// room behind it, its chest, and back up to the village. 191 loses the first fight. 192 only stands before the gate and tries it, and with the gate open (SMW_OW_KEYS=0xff) goes through the door behind.
// 193 follows, and leaves the gate to the others. 194, with SMW_OW_EQUIP=139 and SMW_OW_HURT_EVERY: once the last light has saved
// its wearer, takes it off and puts it on again.
static uint32 OwGateScript(int script) {
  static unsigned t, came;
  static int last = -1, home, tries;
  if (!g_ow.booted || misc_game_mode != 20 || g_ow.clock < 200) return 0;
  t++;
  int player = g_coop ? CoopLocalPlayer(g_coop) : 0, slot = 0;
  for (int s = 3; s >= 0; s--)
    if (OwZonePlayer(s) == player) slot = s;
  if (script == 194) {
    static unsigned since;
    static uint32_t day;
    if (g_ow.story.light_day[player] != day) {
      day = g_ow.story.light_day[player], since = t;
      printf("ow light script f%u p%d used on day %u, hp %d\n", g_ow.clock, player, day, g_ow.hp[slot].hp), fflush(stdout);
    }
    if (!since || t - since > 100) return 0;
    if (t - since == 95)
      printf("ow light script f%u p%d wears it again: %d\n", g_ow.clock, player, OwWears(&g_ow.inv[slot], kOwItemLastLight)), fflush(stdout);
    bool click = t - since >= 40 && t - since <= 70 && (t - since) % 10 == 0;  // Off into the last slot, and back.
    if (click) g_script_aim.cell = t - since == 40 || t - since == 70 ? kOwSlots + 4 : kOwSlots;
    return t - since == 20 || t - since == 80 ? kPadInv : click ? kPadBreak : 0;
  }
  uint32 pad = 0;
  const OwFortMan *m = &g_ow.forts.man[player];
  bool won = OwStoryBossBeaten(kOwCastle), paid = g_ow.story.rewards[player] & OwStoryReward(kOwCastle), press = t % 30 == 0;
  int now = g_ow.arena ? 9 : m->fort == kFortCastle + 1 ? 1 + m->room : 0;
  if (now != last) {
    printf("ow gate script f%u p%d %s, won %d, reward %d, hp %d\n", g_ow.clock, player, now == 9 ? "with Larry" : now == 3 ? "behind the gate" : now == 2 ? "at the gate" : now ? "on the apron" : "in the world", won, paid, g_ow.hp[slot].hp);
    if (!now && paid && !home++)
      printf("ow gate script finished\n");
    fflush(stdout);
    last = now, came = t, tries += now == 9;
  }
  if (now == 9) {
    OwArenaScript(script == 191 ? 77 : 76, t - came + 400 + (tries - 1) * 11, &pad);  // In step as with SMW_OW_ARENA, and another way after a loss.
    return pad;
  }
  if (now > 3) return 0;  // 192 has gone through the door.
  int x = now ? m->x : (g_ow.window_x0 - g_ow.story.pipe_x) * 16 + (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos), goal = 8;
  if (!now && (paid || !g_ow.story.pipe_x)) return 0;
  if (now == 1) goal = paid ? kFortCastlePipe * 16 + 8 : 48, press &= paid;
  if (now == 2) goal = (won ? 13 : 11) * 16, press &= won || (script != 193 && !g_ow.bosses[0].kind);
  if (now == 3) goal = (!paid ? 26 : script == 192 ? 33 : 23) * 16;
  if (abs(x - goal) > 5) return (x < goal ? 0x80 : 0x40) | (!now && t % 60 < 25);
  return press ? kPadPlace : 0;
}

// 249 (ticket 269), with SMW_OW_FINDFORT=n.r, r its vault, and SMW_OW_KEYS=0x7f: rings the bell, wins, comes back to it and rings again.
static uint32 OwBellScript(void) {
  static unsigned t;
  static int rung;
  uint32 pad = 0;
  if (!g_ow.booted || misc_game_mode != 20 || g_ow.clock < 200) return 0;
  t++;
  static int cold = -1;
  if (cold < 0) cold = getenv("SMW_OW_COLD") ? atoi(getenv("SMW_OW_COLD")) : 0;  // 1: ice balls (EQUIP=126), 2: frost bombs.
  uint32 frost = !cold || !g_ow.bosses[0].kind || t % 64 ? 0 : cold == 1 ? kPadPower : kPadPlace;
  if (cold == 2 && g_ow.bosses[0].kind && t / 64 % 4 < 2) return OwPadAim(&g_script_aim, player_facing_direction & 1 ? 1 : -1, 0, 0, 0), frost;
  if (g_ow.arena) return OwArenaScript(70, t, &pad), pad | frost;
  const OwFortMan *m = &g_ow.forts.man[g_coop ? CoopLocalPlayer(g_coop) : 0];
  if (g_ow.bosses[0].kind) return m->fort == 1 ? OwBossScript(34, &pad), pad | frost : 0;
  if (!m->fort || !m->room || rung > 11) return 0;
  const OwFortDef *d = OwFortDefAt(m->fort - 1);
  if (m->fort == 1 && m->room < d->rooms) return 0x80;
  int kind = m->room == d->rooms ? kFortBell : kFortGate, goal = 0;
  for (int i = d->room[m->room - 1].first; i < d->room[m->room - 1].first + d->room[m->room - 1].count; i++)
    if (d->parts[i].kind == kind) goal = d->parts[i].x * 16;
  if (abs(m->x - goal) > 5) return m->x < goal ? 0x80 : 0x40;
  if (t % 60) return 0;
  rung += kind == kFortBell;
  return kPadPlace;
}

// 214 to 217 (ticket 089d), with SMW_OW_FINDFORT=8.16 SMW_OW_KEYS=0xff SMW_OW_GIVE=6: from the last lantern to Bowser and home. 215 skips the
// ending, 216 first loses, 217 leaves the castle and stays outside. 250 (ticket 273), with SMW_OW_KEYS=0x1ff: knocks until he is back, beats him again, and knocks on.
static uint32 OwRoofScript(int script) {
  static unsigned t, came;
  static int last = -1, tries;
  if (!g_ow.booted || misc_game_mode != 20 || g_ow.clock < 200) return 0;
  t++;
  int player = g_coop ? CoopLocalPlayer(g_coop) : 0;
  const OwFortMan *m = &g_ow.forts.man[player];
  const OwBoss *b = g_ow.arena ? &g_ow.bosses[g_ow.arena - 1] : NULL;
  int now = b ? 100 + (OwBossEnding(b) > 0) : m->fort == kFortCastle + 1 ? 1 + m->room : 0;
  if (now != last) {
    printf("ow roof script f%u p%d %s, won %d, reward %d, hp %d, at %d,%d\n", g_ow.clock, player, now == 101 ? "sees the ending" : now == 100 ? "on the roof" : now ? "in the castle" : "in the world",
           g_ow.story.bowser_beaten, g_ow.story.rewards[player] >> 8, g_ow.hp[0].hp, m->x >> 4, (m->y + 31) >> 4), fflush(stdout);
    last = now, came = t, tries += now == 100;
  }
  uint32 pad = 0;
  if (b) {
    if (now == 100) OwArenaScript(script == 216 && tries == 1 ? 164 : 160, t - came + 400 + (tries - 1) * 11, &pad);
    return now == 100 ? pad : script == 215;
  }
  if (now != 17 || (g_ow.story.bowser_beaten && script != 250)) return 0;
  int goal = OwFortGateOf(kFortCastle, 16)->x * 16;
  if (script == 217)
    for (const OwFortPart *p = OwFortDefAt(kFortCastle)->parts; ; p++)
      if (p->kind == kFortExit && OwFortRoomAt(kFortCastle, p->x, p->y) == 16) { goal = p->x * 16; break; }
  if (abs(m->x - goal) > 5) return m->x < goal ? 0x80 : 0x40;
  return t % 30 == 0 && (script == 217 || !g_ow.bosses[0].kind) ? kPadPlace : 0;
}

// SMW_OW_SCRIPT=29: hold aims from SMW_OW_AIM; 30: synthetic mouse, wheel and keys; 31, 32: carry and throw with keys or
//   with controller 1; 33: bridge a gap. SMW_OW_MOUSE=1: scripts 18 (shop), 27 (chest) and 187 (pipes) click their lists.
static bool OwScriptPad(uint32 *pad) {
  static int script = -1;
  if (script < 0)
    script = getenv("SMW_OW_SCRIPT") ? atoi(getenv("SMW_OW_SCRIPT")) : 0;
  static unsigned tick;
  unsigned s = tick++ / 60 % 10;
  g_script_aim = (OwPad){0};
  bool mouse = getenv("SMW_OW_MOUSE") != NULL;  // Scripts 18 and 27: the lists by mouse.
  // 294: seed 1234, SMW_OW_SLOPES=1 SMW_OW_GIVE=1. Cross the step during
  // rollback checks, then mine and replace the grass corner.
  if (script == 294 && OwSlopesEnabled()) {
    *pad = 0;
    if (!g_ow.booted || misc_game_mode != 20) return tick = 0, true;
    unsigned t = tick % 360;
    int x = g_ow.window_x0 * 16 + (int16)player_xpos + 8;
    // With SMW_OW_X0=-896 the window moves halfway up a second hill.
    if (g_ow.spawn_x == -515) {
      *pad = tick > 30 && tick <= 160 ? 0x80 : 0;
    } else if (tick < 1500) {
      if (t >= 270) *pad = x < 1920 ? 0x80 : 0;
      else if (t >= 60 && x > 1848) *pad = 0x40;
    } else if (t < 180) {
      if (x > 1856) *pad = 0x40;
    } else if (t >= 270 && t < 335) {
      *pad = t < 290 ? kPadBreak : t == 310 ? kPadPlace : 0;
      OwPadAim(&g_script_aim, 118 - OwTileOf(x), 119 - g_ow.window_y0 - (((int16)player_ypos + 24) >> 4), 0, 0);
    }
    if (getenv("SMW_OW_LOG") && (t % 30 == 0 || player_slope_player_is_on2))
      printf("ow slope t%u x %d feet %d contact %d shape %d window %d\n", tick, x, g_ow.window_y0 * 16 + (int16)player_ypos + 32,
             (int8)player_slope_player_is_on2, OwSlopeAt(g_ow.spawn_x == -515 ? -511 : 118, g_ow.spawn_x == -515 ? 127 : 119), g_ow.window_x0);
    return true;
  }
  // 244 pack, 245 talk, 246 shop. FINDVILLAGE=1 CLOCK=21300 RAID=1 SPAWN=0.
  if (script >= 244 && script <= 246) {
    static unsigned start;
    *pad = 0;
    if (script == 244 && g_ow.clock == kRaidDusk - 8) *pad = 1;  // Open the pack in midair.
    if (!start && g_ow.clock == kRaidDusk + 19) {
      start = tick + 1;
      if (script == 244) *pad = kPadInv;
    }
    unsigned age = tick - start;
    if (start && age == 299 && OwReading(true)) *pad = kPadInv;
    if (start && (age == 0 || age == 299 || age == 300 || age == 301)) {
      printf("ow read %u pack %d line %d clock %u player %d,%d hp %d hurt %d raid %x", age, g_ow.inv[0].open,
             g_ow.dialogue.player[0].line, g_ow.clock, player_xpos, player_ypos, g_ow.hp[0].hp, timer_player_hurt, g_ow.raids.sites[0].survivors);
      for (int k = 0; k < 12; k++)
        if (spr_current_status[k]) printf(" | %d:%02x %d,%d hp %d", k, spr_spriteid[k], GetSprXPos(k), GetSprYPos(k), g_ow.spr_hp[k]);
      printf("\n"), fflush(stdout);
    }
    return true;
  }
  if (script == 34 || script == 35)  // SMW_OW_BOSS=1: win with stomps only; 35 loses the first fight on purpose.
    return OwBossScript(script, pad);
  if ((script >= 70 && script <= 73) || (script >= 76 && script <= 83) || (script >= 100 && script <= 106) || script == 140 || (script >= 160 && script <= 166))  // SMW_OW_ARENA; see OwArenaScript.
    return OwArenaScript(script, tick, pad);
  if (script == 158 || script == 159) {
    PackScript(tick, script == 159);
    return false;
  }
  if (script == 185) {  // Map, pan east, pin, zoom twice, close and continue walking.
    unsigned t = tick % 900;
    *pad = t == 320 || t == 510 ? kPadMap : t >= 335 && t < 353 ? 0x80 :
           t == 355 ? 1 : t == 380 || t == 440 ? kPadSlot :
           t >= 520 || (tick > 900 && t < 310) ? 0x82 | (t % 55 < 16) : 0;
    return true;
  }
  if (script >= 170 && script <= 179) {
    OwYoshiScript(script, pad);
    return true;
  }
  if (script == 167) {  // Drop one and later a stack. Local co-op sends the walk to controller two below.
    bool join = g_coop && CoopLocalPlayer(g_coop);
    unsigned walk = g_simultaneous_coop ? 324 : 380;
    *pad = !join && (tick == 312 || (tick >= 660 && tick < 710)) ? kOwActDrop << 12 :
           (!g_coop || join) && tick >= walk && tick < walk + 32 ? 0x80 : 0;
    return true;
  }
  if (script == 186) {  // To the rope, lengthen it where he stands, up it, down, up again and off with a jump.
    *pad = 0;
    if (!g_ow.booted || misc_game_mode != 20) return tick = 0, true;
    int slot = g_coop && CoopLocalPlayer(g_coop) > 0 ? 1 : 0;
    int x = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos), dx = (g_ow.spawn_x + 4 - g_ow.window_x0) * 16 - x;
    if (tick >= 150 && tick < 330) *pad = dx > 2 ? 0x80 : dx < -2 ? 0x40 : 0;
    else if (tick >= 340 && tick < 344) *pad = kPadPlace, OwPadAim(&g_script_aim, 0, 1, 0, 0);
    else if (tick >= 380 && tick < 640) *pad = 0x10;
    else if (tick >= 700 && tick < 1000) *pad = 0x20;
    else if (tick >= 1050 && tick < 1150) *pad = 0x10;
    else if (tick >= 1200 && tick < 1220) *pad = 0x81;
    if (tick % 20 == 0) printf("ow rope t%u: p%d %d,%d climbs %d air %d ropes %d\n", tick, slot, x, (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos), *SmwPlayerCtxByte(slot, &player_climbing_flag), *SmwPlayerCtxByte(slot, &player_in_air_flag), g_ow.inv[slot].count[0]);
    return true;
  }
  if (script == 188 || script == 189) {  // Walls behind a bed, a lamp, a stone and air; then what takes them away.
    static const struct { uint8_t slot; int8_t x, y; bool take; } steps[] = {
      {1, -3, 0}, {1, -2, -2}, {1, 2, 0}, {4, 1, 0}, {4, 1, 0}, {4, 3, -1}, {4, 0, -4}, {4, 1, 0, true}, {4, 2, 0, true}, {2, -2, -2, true}, {3, 3, -1}, {1, -3, -1},
    };
    *pad = 0;
    if (!g_ow.booted || misc_game_mode != 20) return tick = 0, true;
    unsigned step = tick / 40 - 4, at = tick % 40;
    if (tick >= 160 && step < countof(steps)) {
      OwPadAim(&g_script_aim, steps[step].x, steps[step].y, 0, 0);
      *pad = at == 5 ? kPadSlot * steps[step].slot : at >= 10 && at < 13 ? steps[step].take ? kPadBreak : kPadPlace : 0;
      if (at == 30) {
        int slot = g_coop && CoopLocalPlayer(g_coop) > 0;
        const OwInv *v = &g_ow.inv[slot];
        printf("ow walls t%u step %u: stored %u, held %d hammer %d bombs %d stone %d\n", tick, step, (unsigned)g_ow.edits.count, v->count[0], v->count[1], v->count[2], v->count[3]), fflush(stdout);
      }
    } else if (tick > 900) {
      *pad = tick < 2000 ? 0x80 | (tick % 50 < 16) : 0;
    }
    return true;
  }
  if (script >= 196 && script <= 198) return OwTownScript(script, tick, pad);
  if (script >= 223 && script <= 239) return OwWorkScript(script, pad, &g_script_aim), true;
  if (script >= 240 && script <= 243) return OwHauntScript(script, tick, pad);
  if (script == 195) {  // Plants the banner, reads it, takes a wall out of the good house, reads it again. The partner tries to break the banner; at the end its founder does.
    *pad = 0;
    if (!g_ow.booted || misc_game_mode != 20) return tick = 0, true;
    int slot = g_coop && CoopLocalPlayer(g_coop) > 0;
    int x = g_ow.window_x0 * 16 + (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos) + 8, col = x >> 4;
    int to = tick < 900 ? g_ow.spawn_x + 1 : tick < 1150 ? g_ow.spawn_x + 9 : g_ow.spawn_x + 1;
    bool there = abs(x - to * 16 - 8) <= 4, banner = g_ow.towns.count > 0;
    if (!slot && tick >= 150 && tick < 400) {
      if (!there) *pad = x < to * 16 + 8 ? 0x80 : 0x40;
      else if (!banner && tick >= 300) *pad = kPadPlace, OwPadAim(&g_script_aim, 2, 0, 0, 0);
    } else if (slot && tick >= 420 && tick < 700) {
      if (abs(x - to * 16 - 8) > 24) *pad = x < to * 16 + 8 ? 0x80 : 0x40;
      else *pad = kPadBreak, OwPadAim(&g_script_aim, g_ow.spawn_x + 3 - col, 0, 0, 0);
    } else if (!slot && (tick == 760 || tick == 1500)) {
      *pad = kPadPlace, OwPadAim(&g_script_aim, g_ow.spawn_x + 3 - col, 0, 0, 0);
    } else if (!slot && (tick == 880 || tick == 1620)) {
      *pad = kPadInv;
    } else if (!slot && tick > 890 && tick < 1450) {
      if (!there) *pad = x < to * 16 + 8 ? 0x80 : 0x40;
      else if (tick == 1100) *pad = kPadSlot * 2;
      else if (tick == 1120) *pad = kPadBreak, OwPadAim(&g_script_aim, 1, -1, 0, 0);
    } else if (!slot && tick >= 1650 && tick < 1900) {
      *pad = kPadBreak, OwPadAim(&g_script_aim, g_ow.spawn_x + 3 - col, 0, 0, 0);
      if (tick < 1655) *pad = kPadSlot;
    }
    if (tick % 100 == 0 || tick == 800 || tick == 1550)
      printf("ow town t%u p%d at %d: towns %u menu %d founder %u stored %u\n", tick, slot, col - g_ow.spawn_x, g_ow.towns.count, g_ow.well_menu[slot].pipe,
             g_ow.towns.site[0].founder, (unsigned)g_ow.edits.count), fflush(stdout);
    return true;
  }
  if (script == 187) {  // Builds a pipe, jumps on it, travels three times by the list and digs up the last one. A partner only watches.
    *pad = 0;
    if (!g_ow.booted || misc_game_mode != 20) return tick = 0, true;
    if (g_coop && CoopLocalPlayer(g_coop) > 0) return true;
    static int goal;
    int x = g_ow.window_x0 * 16 + (int16)player_xpos;
    if (g_coop && tick >= 60 && tick < 90) *pad = 0x80;  // Off the partner, who would be in the way.
    if (tick >= 150 && tick < 154) *pad = kPadPlace, OwPadAim(&g_script_aim, 2, 0, 0, 0);
    if (tick == 170 && g_ow.wells.pipes) goal = g_ow.wells.pipe[g_ow.wells.pipes - 1].x * 16 + 8;
    if (tick >= 200 && tick < 390) *pad = (goal > x + 2 ? 0x80 : goal < x - 2 ? 0x40 : 0) | (tick < 240);
    if (tick == 400 || tick == 700 || tick == 740 || tick == 1000 || tick == 1030) *pad = 0x20;  // In, in, one down the list, in.
    if (tick == 460 || tick == 780 || tick == 1060) *pad = 1;
    if (mouse && tick >= 420 && tick < 1200) {  // The same trips by a click on the row.
      if (tick == 740 || tick == 1030 || *pad == 1) *pad = 0;
      if (tick == 460 || tick == 780 || tick == 1060) ClickAt(60, tick == 780 ? 55 : 37);
      if (!*pad && tick % 50) return false;
    }
    if (tick >= 1250 && tick < 1800) *pad = kPadBreak, OwPadAim(&g_script_aim, 0, 1, 0, 0);
    if (tick % 50 == 0)
      printf("ow pipes t%u: at %d,%d air %d menu %d pipes %u held %d\n", tick, (x + 8) >> 4, g_ow.window_y0 + (((int16)player_ypos + 32) >> 4), player_in_air_flag,
             g_ow.well_menu[0].open, g_ow.wells.pipes, g_ow.inv[0].count[0]), fflush(stdout);
    return true;
  }
  if (script >= 180 && script <= 183) {
    *pad = 0;
    if (!g_ow.booted || misc_game_mode != 20) return tick = 0, true;
    if (script == 183) *pad = tick >= 340 && tick < 370 ? 0x81 : tick >= 420 && tick < 520 ? 0x80 : tick >= 560 && tick < 600 ? 0x20 : tick >= 620 && tick < 640 ? 1 : tick >= 700 && tick < 850 ? 0x80 : tick >= 900 && tick < 1200 ? 0x40 : 0;
    else if (tick >= 150 && tick < 270) *pad = 0x80;
    else if (script == 180) *pad = tick >= 300 && tick < 320 ? 1 : tick >= 380 && tick < 420 ? 0x20 : tick >= 430 && tick < 640 ? 0x80 : tick >= 700 && tick < 1000 ? 0x40 : 0;
    else if (tick == 330 || tick == 370) *pad = kPadInv;
    else if (tick == 350 || tick == 360) *pad = kPadBreak, g_script_aim.cell = tick == 350 ? kOwSlots + 4 : kOwSlots;  // Into the last slot.
    else if (tick > 390 && script == 181) *pad = 0x80;
    const int16 *px = (int16 *)&player_xpos, *py = (int16 *)&player_ypos;
    if (tick % 20 == 0) printf("ow pool t%u: %d,%d hp %d air %d rides %d held %d acc %d state %d\n", tick, *px, *py, g_ow.hp[0].hp, player_in_air_flag, player_riding_yoshi_flag, g_ow.inv[0].hitem, g_ow.inv[0].acc[0], player_current_state), fflush(stdout);
    return true;
  }
  if (script >= 190 && script <= 194) {
    *pad = OwGateScript(script);
    return true;
  }
  if (script == 249) {
    *pad = OwBellScript();
    return true;
  }
  if ((script >= 214 && script <= 217) || script == 250) {
    *pad = OwRoofScript(script);
    return true;
  }
  if (script >= 200 && script <= 222) {
    *pad = OwFortScript(script);
    return true;
  }
  if (script == 113 || script == 133 || script == 154) {
    *pad = OwManorScript(script);
    return true;
  }
  if (script == 97 || script == 98) {
    *pad = OwJarScript(script == 98);
    return true;
  }
  if (script == 93 || script == 94) {
    *pad = OwBeanScript(script == 94);
    return true;
  }
  if (script == 168) {  // Wake two wells, return, then go back. Player two stays behind.
    *pad = 0;
    bool place = tick == 120 || tick == 270 || tick == 310 || tick == 470;
    bool confirm = tick == 390 || tick == 510;
    if (g_coop) {
      if (!CoopLocalPlayer(g_coop)) *pad = place ? kPadPlace : confirm;
      return true;
    }
    // Exercise real input handlers offline. With Wind, click the first village.
    if (mouse && tick == 390) {
      ClickAt(50, g_ow.story.beaten & OwStoryBit(4) ? 54 : 36);
    } else if (place || confirm) {
      for (int down = 1; down >= 0; down--) {
        if (tick < 450) PushKey(place ? SDLK_v : SDLK_SPACE, down);
        else HandleGamepadInput(&g_gamepad[0], place ? kGamepadBtn_L2 : kGamepadBtn_B, down);
      }
    }
    return false;
  }
  if (script == 54) {  // Seed 1. Till, sow grain, water, compost, sleep, harvest, bake and eat.
    *pad = 0;
    int side = g_coop && CoopLocalPlayer(g_coop) ? -2 : 2;
    if (tick >= 200 && tick <= 500 && tick % 100 == 0) {
      OwPadAim(&g_script_aim, side, 1, 0, 0);
      *pad = (tick / 100 - 1) * kPadSlot | kPadPlace;
    }
    if (tick == 600) *pad = kPadPlace;
    if (tick == 620) *pad = 1;  // Confirm sleep.
    if (tick == 700) {
      OwPadAim(&g_script_aim, side, 1, 0, 0);
      *pad = kPadSlot | kPadPlace;
    }
    if (side < 0 && tick > 700) return true;  // Only one crafting menu at a time.
    if (tick == 750 || tick == 810) *pad = kPadCraft;
    if (tick == 780) {
      for (int i = 0; i < kOwRecipeCount; i++)
        if (kOwRecipes[i].out == 114) g_script_aim.cell = i + 1;
      *pad = kPadBreak;
    }
    if (tick == 850) *pad = 4 * kPadSlot | kPadPlace;
    if (tick % 50 == 25 && tick < 1000) {
      const OwInv *v = &g_ow.inv[0];
      printf("farm t%u clock %u hp %d stage %d slots %d/%d/%d/%d bread %d eat %d wait %d\n",
             tick, g_ow.clock, g_ow.hp[0].hp, OwCropStage(g_ow.farm.plots, g_ow.clock),
             v->item[0], v->item[1], v->item[2], v->item[3], OwInvCount(v, 114),
             g_ow.farm.meals[0].eating, g_ow.farm.meals[0].wait), fflush(stdout);
    }
    return true;
  }
  if (script == 33) {  // Walk left to an edge, then bridge from it with place held (SMW_OW_GIVE=1).
    int x = ((player_xpos + 2) >> 4) - 1, y = (player_ypos + 24) >> 4;
    bool edge = OwPassable(OwTileAt(g_ow.window_x0 + x, y + 1)) && !player_in_air_flag;
    *pad = tick < 200 ? 0 : !edge ? 0x40 : kPadPlace;
    return true;
  }
  if (script == 30)
    OwDeviceScript(tick);  // Real events: they take the players' own way in.
  if (script == 31 || script == 32)
    OwCarryScript(tick, script == 32);
  if (script >= 30 && script <= 32)
    return false;
  if (script >= 50 && script <= 53) {
    OwFolkScript(script, tick, pad);
    return true;
  }
  if (script == 46) {  // SMW_OW_EQUIP=132: jump and pound the ground every 2 seconds.
    *pad = tick < 200 ? 0 : tick % 120 < 20 ? 1 : tick % 120 == 26 ? 0x20 : 0;
    return true;
  }
  if ((script >= 40 && script <= 45) || (script >= 60 && script <= 65) || script == 74 || script == 75 || script == 84 || script == 85 || (script >= 90 && script <= 92) || script == 95 || script == 96 || script == 99 || (script >= 110 && script <= 112) || (script >= 114 && script <= 116) || (script >= 130 && script <= 139 && script != 133) || (script >= 150 && script <= 157 && script != 154) || script == 184) {
    *pad = script == 42 ? OwShaftScript() : OwFortScript(script);
    return true;
  }
  if (script == 29 || (script >= 145 && script <= 148)) {  // SMW_OW_AIM="x,y,act,frames ...": from step 200, aim at each tile offset in turn; act b(reak), p(lace) or n; 1 to 9 take that hotbar slot. 145-148: at the places of ow_mode.c.
    static const char *at;
    static int left, x, y;
    static char act;
    *pad = 0;
    if (tick == 200)
      at = getenv("SMW_OW_AIM");
    int n;
    if (!left && at && sscanf(at, " %d,%d,%c,%d%n", &x, &y, &act, &left, &n) == 4)
      at += n;
    if (tick >= 200 && act)
      OwPadAim(&g_script_aim, x, y, 0, 0);
    if (left > 0 && --left)  // The last frame of each step lets go.
      *pad = act >= '1' && act <= '9' ? (act - '0') * kPadSlot : act == 'b' ? kPadBreak : act == 'p' ? kPadPlace : 0;
    return true;
  }
  if (script == 27) {  // Fresh world: open during the rollback check, empty the five slots loot may fill, close and reload.
    *pad = 0;
    if (tick == 310) *pad = kPadPlace;
    if (tick >= 390 && tick <= 470 && tick % 10 == 0) *pad = tick % 20 ? 1 : 0x80;  // B takes, then Right: the chest is a grid.
    if (tick == 480) *pad = 0x100;
    if (tick == 350 || tick == 490) {
      int units = 0;  // In the chest and all packs: none may appear or go.
      for (int i = 0; i < kChestSlots; i++) units += g_ow.chests.table.entries[0].count[i];
      for (int p = 0; p < kOwPlayers; p++)
        for (int i = 0; i < kOwSlots; i++) units += g_ow.inv[p].count[i];
      printf("ow chest t%u units %d open %u records %u first stack %u\n", tick, units, g_ow.chests.menu[0].index,
             g_ow.chests.table.used, g_ow.chests.table.entries[0].count[0]);
      fflush(stdout);
    }
    if (tick == 490 && !mouse && (!g_coop || !CoopLocalPlayer(g_coop))) {
      OwSaveWrite();
      printf("ow chest reload empty: %s\n", !g_ow.chests.menu[0].index && OwCheckChestSave() ? "ok" : "FAILED");
      fflush(stdout);
    }
    if (mouse && tick >= 390) {  // Take the second row, put it back from the first inventory row, click Close.
      if (tick == 400) ClickAt(60, 54);
      if (tick == 420) ClickAt(180, 36);
      if (tick == 440) ClickAt(200, 202);
      if (tick % 20 == 10 && tick < 460)
        printf("ow chest t%u open %u side %u row %u, chest row 2 %dx%d, slot 1 %dx%d\n", tick, g_ow.chests.menu[0].index, g_ow.chests.menu[0].side,
               g_ow.chests.menu[0].row, g_ow.chests.table.entries[0].item[1], g_ow.chests.table.entries[0].count[1], g_ow.inv[0].item[0], g_ow.inv[0].count[0]), fflush(stdout);
      return false;
    }
    return true;
  }
  if (script == 19) {  // Fresh village, SMW_OW_KILL=700. Talk, claim, mine, walk left and try the neighbour.
    *pad = 0;
    if (tick < 100 || g_ow.town.count < 4) return true;
    int x = (int16)*(uint16 *)(g_ram + 0x94) - (g_ow.town.left - g_ow.window_x0) * 16;
    OwVillage v = OwVillageAt(g_ow.seed, g_ow.town.left);
    if (tick < 240 && !g_ow.dialogue.player[0].line) {
      int dx = g_ow.town.actors[3].x - x;
      *pad = dx > 10 ? 0x80 : dx < -10 ? 0x40 : tick % 4 == 0 ? kPadPlace : 0;
    } else if (tick == 250 || tick == 330) {
      *pad = 1;
    } else if (tick >= 350 && tick < 400) {
      int dx = (v.houses[3].left + 3 - v.left) * 16 - x;
      *pad = dx > 8 ? 0x80 : dx < -8 ? 0x40 : 0;
    } else if (tick >= 420 && tick < 440) {
      *pad = kPadBreak;
    } else if (tick >= 450 && tick < 600 && x > (v.houses[2].left + 4 - v.left) * 16) {
      *pad = 0x40;
    } else if (tick >= 620 && tick < 640) {
      *pad = 0x20 | kPadBreak;
    }
    return true;
  }
  if (script == 21) {  // Tap place, then retreat. The blast falls inside the rollback check.
    unsigned f = g_ow.clock;
    *pad = f == 150 ? kPadPlace : f >= 165 && f < 190 ? 0x40 : 0;
    return true;
  }
  if (script == 20) {  // Hammer at enemy, hammer at dirt, slot 2 then boomerang.
    unsigned f = g_ow.clock;
    *pad = f == 295 || f == 425 || f == 665 ? kPadBreak : f == 465 ? 2 * kPadSlot : 0;
    return true;
  }
  if (script == 22) {  // Copper sword: close to striking distance, tap break each swing.
    *pad = 0;
    for (int k = 0; k < 12; k++) {
      if (!g_ow.spr_hp[k] || g_ram[0x14C8 + k] != 8)
        continue;
      int dx = (int)GetSprXPos(k) - *(uint16 *)(g_ram + 0x94);
      if (abs(dx) > 26)
        *pad = dx < 0 ? 0x40 : 0x80;
      else if (!g_ow.swing[0].left)
        *pad = kPadBreak;
      break;
    }
    return true;
  }
  if (script == 24) {  // Sleep check (ticket 126; use SMW_OW_FINDVILLAGE=1 SMW_OW_CLOCK=24000): walk left from
    //   the village spawn (2 columns right of house 0's bed) to the bed, use it at night, and print the clock
    //   before and after the jump to dawn.
    *pad = 0;
    if (!g_ow.booted || misc_game_mode != 20)  // The boot takes ~100 frames; no bed check before it ends.
      return true;
    static int up = -1, printed;
    static unsigned utick;
    int x = (int16)*(uint16 *)(g_ram + 0x94);
    int row = ((int16)*(uint16 *)(g_ram + 0x96) + 32) >> 4;
    int col = g_ow.window_x0 + ((x + 8) >> 4);
    int bed = 0;
    for (int d = -1; d <= 1 && !bed; d++)
      for (int dy = -1; dy <= 0 && !bed; dy++)
        bed = OwTileAt(col + d, row + dy) == kOwBed;
    if (up < 0) {
      if (bed) {
        up = g_ow.clock;
        utick = tick;
        *pad = kPadPlace;  // Sleep, and with everyone in bed the night is skipped.
      } else {
        *pad = 0x40;  // Walk left toward the bed.
        if (tick > 600) {
          printf("ow sleep t%u: FAIL never reached a bed (col %d, feet row %d)\n", tick, col, row);
          fflush(stdout);
          exit(1);
        }
      }
    } else if (!OwIsNight(g_ow.clock)) {
      if (!printed) {
        printf("ow sleep t%u: clock %u (night %d) -> %u (dawn, phase %d, night %d)\n", tick, up,
               OwIsNight(up), g_ow.clock, OwDayPhase(g_ow.clock), OwIsNight(g_ow.clock));
        fflush(stdout);
        printed = 1;
      } else if (tick - utick > 700) {
        exit(0);  // Stayed on for the self-check (frame 300 plus its 60 replay frames); done.
      }
    } else if (tick - utick == 20) {
      *pad = 1;  // Confirm sleep.
    } else if (tick - utick > 600) {
      printf("ow sleep t%u: FAIL using the bed did not skip the night (clock %u, sleeping %d)\n", tick,
             g_ow.clock, g_ow.sleeping[0]);
      fflush(stdout);
      exit(1);
    }
    return true;
  }
  if (script == 17 || script == 18 || script == 26) {  // FINDVILLAGE: approach the trader, talk, hold right, then confirm and close.
    const OwTalk *talk = &g_ow.dialogue.player[0];
    int x = (int16)*(uint16 *)(g_ram + 0x94), y = (int16)*(uint16 *)(g_ram + 0x96);
    *pad = 0;
    // The walk no longer finds them: open the talk (17), the shop (18) or the upgrade (26) itself.
    if (tick == 405 && !talk->line && g_ow.town.count > (script == 26 ? 1 : 0))
      g_ow.dialogue.player[0] = (OwTalk){g_ow.town.actors[script == 26 ? 1 : 0].who, script == 17 ? kOwTradeLine : script == 18 ? kOwBuy : kOwUpgrade};
    // Script 26 starts by the smith with a copper pick, three iron bars and 40 coins.
    int target = script == 26 ? 1 : 0;
    if (tick >= 100 && tick < 400 && g_ow.town.count > target) {
      int dx = (g_ow.town.left - g_ow.window_x0) * 16 + g_ow.town.actors[target].x - x;
      *pad = talk->line ? 0x80 : dx > 12 ? 0x80 : dx < -12 ? 0x40 : tick % 4 == 0 ? kPadPlace : 0;
      if (script == 18 && *pad == kPadPlace) {
        // Aim at the trader above the chest in the first house.
        int cx, cy;
        OwAimAnchor(x, y, &cx, &cy);
        OwPadAim(&g_script_aim, OwTileOf(x + dx + 8), g_ow.town.floor - g_ow.window_y0 - 2, cx, cy);
      }
    }
    if (script == 26) {
      if (tick == 410 || tick == 450 || tick == 680 || tick == 780) *pad = 1;
      if (tick == 860) *pad = 0x100;
      if (tick % 60 == 0)
        printf("ow smith t%u: line %u coins %u tool %u bars %u\n", tick, talk->line, g_ow.coins[0],
               g_ow.inv[0].item[0], g_ow.inv[0].count[1]), fflush(stdout);
      return true;
    }
    if (script == 18 && mouse && tick >= 500) {  // Buy the second row, sell it again, click Close.
      if (tick == 550) ClickAt(60, 54);
      if (tick == 560 || tick == 680) ClickAt(60, 202);
      if (tick == 600) ClickAt(90, 18);
      if (tick == 740) ClickAt(200, 202);
      if (tick % 60 == 0)
        printf("ow trade t%u: line %u cursor %u coins %u slot0 %u x%u\n", tick, talk->line, talk->cursor, g_ow.coins[0],
               g_ow.inv[0].item[0], g_ow.inv[0].count[0]), fflush(stdout);
      return false;
    }
    if (script == 18) {  // Fresh world: confirm, buy, move to Sell, sell one, close.
      if (tick == 410 || tick == 450 || tick == 550 || tick == 680)
        *pad = 1;
      if (tick == 580) *pad = 0x80;
      if (tick == 740) *pad = 0x100;
      if (tick % 60 == 0)
        printf("ow trade t%u: line %u coins %u slot0 %u x%u\n", tick, talk->line, g_ow.coins[0],
               g_ow.inv[0].item[0], g_ow.inv[0].count[0]), fflush(stdout);
      return true;
    }
    if (tick == 410 || tick == 450)
      *pad = tick == 410 ? 1 : 0x100;
    if (tick % 60 == 0)
      printf("ow talk t%u: pos %d,%d line %u\n", tick, x, y, talk->line), fflush(stdout);
    return true;
  }
  if (script == 6) {  // Placing check: every 60 frames nudge left 2-6 frames, tap right once, release, then tap place. Use SMW_OW_GIVE=1 SMW_OW_TRACE=1.
    unsigned t = tick > 120 ? (tick - 120) % 60 : 99, n = tick > 120 ? (tick - 120) / 60 % 3 + 1 : 0;
    *pad = t < n * 2 ? 0x40 : t >= 10 && t < 12 ? 0x80 : t >= 30 && t < 33 ? kPadPlace : 0;
    return true;
  }
  if (script == 16) {  // Dig straight down (ticket 102, use SMW_OW_GIVE=2: a gold pick in slot 0): Down + break for 20 frames, then 4 released (a fresh press per tile); prints Mario's window row and the tile under his feet.
    unsigned t = tick % 24;
    *pad = t < 20 ? 0x20 | kPadBreak : 0;
    if (t == 0) {
      int row = ((int16)*(uint16 *)(g_ram + 0x96) + 32) >> 4, col = g_ow.window_x0 + (((int16)*(uint16 *)(g_ram + 0x94) + 8) >> 4);
      printf("ow dig down t%u: column %d feet row %d (world row %d) tile under %d\n", tick, col, row, row + g_ow.window_y0, OwTileAt(col, row));
      fflush(stdout);
    }
    return true;
  }
  if (script == 7) {
    static const unsigned t[][2] = { {200, kPadInv}, {210, 0}, {260, 1}, {265, 0}, {300, 0x20}, {305, 0}, {340, 1}, {345, 0}, {380, 1}, {385, 0}, {420, 0x10}, {425, 0}, {460, 0x80}, {465, 0}, {500, 0x80}, {505, 0}, {540, 0x80}, {545, 0}, {580, 1}, {585, 0}, {700, 0x100}, {740, 0} };
    *pad = 0;
    for (unsigned i = 0; i < sizeof(t) / sizeof(*t); i++)
      if (tick > t[i][0])
        *pad = t[i][1];
    if (tick % 20 == 0 && tick >= 220 && tick <= 760) {
      const OwInv *v = &g_ow.inv[0];
      printf("ow inv t%u: open %d cur %d held %dx%d | s0 %dx%d s3 %dx%d s8 %dx%d | mario y %d\n", tick, v->open, v->cursor, v->hitem, v->hcount, v->item[0], v->count[0], v->item[3], OwInvCount(v, 114), v->item[8], v->count[8], (int)*(uint16 *)(g_ram + 0x96));
      fflush(stdout);
    }
    return true;
  }
  if (script == 10) {  // Equip cell check: inventory, down, pick the slot 8 mushroom, down x3 to the equip cell, drop it, close; prints open/cursor/held/equip.
    static const unsigned t[][2] = { {200, kPadInv}, {210, 0}, {260, 0x20}, {265, 0}, {300, 0x1}, {305, 0}, {340, 0x20}, {345, 0}, {380, 0x20}, {385, 0}, {420, 0x20}, {425, 0}, {460, 0x1}, {465, 0}, {500, 0x100}, {505, 0} };
    *pad = 0;
    for (unsigned i = 0; i < sizeof(t) / sizeof(*t); i++)
      if (tick > t[i][0])
        *pad = t[i][1];
    if (tick % 20 == 0 && tick >= 220 && tick <= 560) {
      const OwInv *v = &g_ow.inv[0];
      printf("ow inv t%u: open %d cur %d held %dx%d equip %d\n", tick, v->open, v->cursor, v->hitem, v->hcount, v->equip);
      fflush(stdout);
    }
    return true;
  }
  if (script == 11) {  // Dig check (ticket 037): walk right, stop, then break
    // with Down held mines the tile under the feet.
    unsigned t = tick;
    *pad = t < 60 ? 0x80 : t < 100 ? 0 : t < 160 ? 0x20 | kPadBreak : 0;  // 40 still frames: Mario must stop sliding or the aim moves.
    if (t % 20 == 0 && t >= 40) {
      printf("ow dig t%u: mine_left %d mine %d,%d tile %d\n", tick, g_ow.mine_left[0], g_ow.mine_x[0], g_ow.mine_y[0],
             OwTileAt(g_ow.mine_x[0], g_ow.mine_y[0]));
      fflush(stdout);
    }
    return true;
  }
  if (script == 12) {  // Crafting page check (ticket 039, use SMW_OW_GIVE=1): inventory, the crafting button flips to
    //   crafting, Down then Up move the recipe cursor (Down leaves BENCH), jump crafts; prints page/rcursor and the inventory.
    static const unsigned t[][2] = { {200, kPadInv}, {210, 0}, {260, kPadCraft}, {270, 0}, {320, 0x20}, {330, 0}, {380, 0x10}, {390, 0}, {440, 0x1}, {450, 0} };
    *pad = 0;
    for (unsigned i = 0; i < sizeof(t) / sizeof(*t); i++)
      if (tick > t[i][0])
        *pad = t[i][1];
    if (tick % 20 == 0 && tick >= 220 && tick <= 560) {
      const OwInv *v = &g_ow.inv[0];
      int bench = 0, stone = 0, dirt = 0;
      for (int i = 0; i < kOwSlots; i++) {
        if (v->item[i] == 24)
          bench += v->count[i];
        else if (v->item[i] == 3)
          stone += v->count[i];
        else if (v->item[i] == 2)
          dirt += v->count[i];
      }
      printf("ow craft t%u: open %d page %d rcursor %d | bench %d stone %d dirt %d\n", tick, v->open, v->page, v->rcursor, bench, stone, dirt);
      fflush(stdout);
    }
    return true;
  }
  if (script == 13) {  // Place-adjacent check (ticket 041, use SMW_OW_GIVE=1 SMW_OW_TRACE=1): a place tap at the spawn
    //   ground places next to it; then a jump (B held) and one near the apex is refused (no neighbour).
    unsigned t = tick;
    *pad = t >= 100 && t < 103 ? kPadPlace : t >= 120 && t < 150 ? 1 : t >= 150 && t < 153 ? kPadPlace : 0;
    if (t == 101 || t == 151)
      printf("ow adj t%u: mario x %d y %d\n", t, *(uint16 *)(g_ram + 0x94), *(uint16 *)(g_ram + 0x96));
    return true;
  }
  if (script == 25) {  // Walk through a surface plant after a swing (equip 17: the cape spins too).
    *pad = tick < 140 ? 0 : tick % 20 < 2 ? 0x80 | kPadBreak | kPadPower : 0x80;
    return true;
  }
  if (script == 23) {  // Fireball check (ticket 124, use SMW_OW_EQUIP=18): walk right, tap power-up every 20 frames.
    unsigned t = tick;
    *pad = t % 20 < 2 ? 0x80 | kPadPower : 0x80;
    if (t % 100 == 0 && t >= 100)
      printf("ow fire t%u: mario x %d\n", t, *(uint16 *)(g_ram + 0x94)), fflush(stdout);
    return true;
  }
  if (script == 8 || script == 9) {  // SMW_OW_APART reverses the joiner for split tests.
    // Dig down, run with jumps, then stand still and work with the pointer: mine two blocks beside the feet, put one
    // back further on, and try a block out of reach and a buried one.
    unsigned t = tick, u = t % 300, side = script == 8 ? 1 : -1;
    int run = script == 9 && getenv("SMW_OW_APART") ? 0x40 : 0x80;
    *pad = t % (script == 8 ? 300 : 200) < 24 ? 0x20 | kPadBreak : run | (t % 40 < 16 ? 1 : 0);
    if (t > 300 && u >= 120 && u < 260) {
      static const struct { uint8 end; int8 x, y; uint32 act; } kAims[] = {
        {150, 2, 1, kPadBreak}, {180, 3, 1, kPadBreak}, {200, 3, 1, kPadPlace}, {220, 2, 0, kPadPlace},
        {230, 7, 1, kPadBreak}, {240, 1, 4, kPadBreak}, {0, -2, 1, kPadBreak} };
      int i = 0;
      while (kAims[i].end && u >= kAims[i].end) i++;
      *pad = u % 10 == 9 ? 0 : kAims[i].act;
      OwPadAim(&g_script_aim, kAims[i].x * (int)side, kAims[i].y, 0, 0);
    }
    return true;
  }
  if (script == 3) {
    static const unsigned t[][2] = { {200, 0x20 | kPadBreak}, {212, 0}, {260, kPadBreak}, {270, 0}, {300, kPadBreak}, {310, 0}, {340, kPadBreak}, {350, 0}, {380, kPadBreak}, {390, 0}, {440, 2 * kPadSlot}, {450, 0}, {480, kPadInv}, {490, 0}, {520, kPadBreak}, {530, 0}, {560, kPadInv}, {570, 0} };
    *pad = 0;
    for (unsigned i = 0; i < sizeof(t) / sizeof(*t); i++)
      if (tick > t[i][0])
        *pad = t[i][1];
    if (tick == 500 || tick == 700)
      printf("ow slots p0: sel %d open %d | %d x%d, %d x%d\n", g_ow.inv[0].selected, g_ow.inv[0].open, g_ow.inv[0].item[0], g_ow.inv[0].count[0], g_ow.inv[0].item[1], g_ow.inv[0].count[1]), fflush(stdout);
    return true;
  }
  if (script == 15) {  // Stomp the first armed Goomba (or Koopa) repeatedly (ticket 053 enemy HP check).
    // With SMW_OW_ENEMY_HP and SMW_OW_LOG: each absorbed stomp logs "ow enemy hit", and the last hit
    // runs SMW's own kill, which clears the slot's HP; the clear is logged below as "cleared". Mario
    // chases one target slot at a time (kept until that enemy dies) and steers toward it on the ground
    // and in the air, so the follow-up stomps land even after the enemy walks past him. A Goomba (0x0F)
    // is preferred because it dies on the last stomp; a green Koopa would instead turn into a shell.
    static int last_hp[12];   // Last known HP per slot, to log when a slot's HP state is cleared.
    static int target = -1;   // The slot Mario chases; kept until that enemy dies or leaves.
    static int jump_hold;     // Frames left to hold the jump button through the arc.
    static int prev_mx = -1;  // Mario's x last frame, for stuck detection.
    static int stuck;         // Frames grounded+steering without moving (a ledge or wall in front).
    int mx = (int)*(uint16 *)(g_ram + 0x94);
    for (int k = 0; k < 12; k++) {  // Log slots whose HP state was cleared: the enemy died or left.
      if (last_hp[k] && !g_ow.spr_hp[k])
        printf("ow s15 slot %d cleared (had hp %d)\n", k, last_hp[k]), fflush(stdout);
      last_hp[k] = g_ow.spr_hp[k];
    }
    // Keep the target while it is still an alive armed enemy (status 8 normal, or 9 stunned, which
    // recovers); drop it only when its HP state is cleared (it died or left) or it is gone. Keeping a
    // stunned target stops Mario from bouncing between enemies, so one Goomba takes all three stomps.
    if (target >= 0 && (!g_ow.spr_hp[target] || (g_ram[0x14C8 + target] != 8 && g_ram[0x14C8 + target] != 9)))
      target = -1;
    if (target < 0) {
      int best = 0x7fffffff;
      for (int k = 0; k < 12; k++)  // Closest live Goomba with HP first (the ticket's test enemy).
        if ((g_ram[0x14C8 + k] == 8 || g_ram[0x14C8 + k] == 9) && g_ow.spr_hp[k] && g_ram[0x9E + k] == 0x0F) {
          int d = (int)GetSprXPos(k) - mx;
          if (d < 0)
            d = -d;
          if (d < best) {
            best = d;
            target = k;
          }
        }
      if (target < 0) {
        best = 0x7fffffff;
        for (int k = 0; k < 12; k++)  // Else the closest live hooked enemy with HP.
          if ((g_ram[0x14C8 + k] == 8 || g_ram[0x14C8 + k] == 9) && g_ow.spr_hp[k]) {
            int d = (int)GetSprXPos(k) - mx;
            if (d < 0)
              d = -d;
            if (d < best) {
              best = d;
              target = k;
            }
          }
      }
    }
    *pad = 0;
    // Debug aid (ticket 053 acceptance): keep the test player at full HP so an early side-contact
    // hit cannot end the run before the three stomps are logged. The stomp path itself is unchanged.
    // Not under the self-check: its replay doesn't run the script, so this write would be lost there and look like a desync.
    if (g_ow.hp[0].hp < OwHpMax(&g_ow.hp[0]) && !getenv("SMW_OW_SELFCHECK"))
      OwHpFill(&g_ow.hp[0]);
    int grounded = !g_ram[0x72];
    int dx = 0, adx = 0;
    int want_move = 1;  // With no target Mario always wants to move right to find one.
    if (target >= 0) {
      dx = (int)GetSprXPos(target) - mx;
      adx = dx < 0 ? -dx : dx;
      want_move = dx > 3 || dx < -3;
    }
    // Stuck detection (with or without a target): grounded, wanting to move, but x barely changed.
    // A ledge or wall in front would otherwise pin Mario and let the Goomba walk into his side;
    // jump to clear it. This is what lets the run progress past the first obstacle.
    if (grounded && want_move && prev_mx >= 0 && mx - prev_mx <= 1 && prev_mx - mx <= 1)
      stuck++;
    else
      stuck = 0;
    prev_mx = mx;
    if (jump_hold > 0) {  // Keep the jump held through the arc, steering toward the enemy.
      *pad = 0x01;
      jump_hold--;
      if (target >= 0) {
        if (dx > 3)
          *pad |= 0x80;
        else if (dx < -3)
          *pad |= 0x40;
      } else {
        *pad |= 0x80;  // No target: keep pushing right over the obstacle.
      }
    } else if (grounded && (stuck > 6 || (target >= 0 && adx <= 44))) {
      *pad = 0x01;  // Grounded and (blocked or the enemy is within reach): jump.
      jump_hold = 16;
    } else if (grounded) {
      if (target >= 0) {
        if (dx > 3)
          *pad |= 0x80;  // Walk toward the enemy.
        else if (dx < -3)
          *pad |= 0x40;
      } else {
        *pad |= 0x80;  // No armed enemy: walk right to find one.
      }
    }
    if (tick % 120 == 0) {  // Status line: Mario plus every live sprite slot and its enemy HP.
      printf("ow s15 t%u mx %d my %d air %d st %d tgt %d | ", tick, mx, (int)*(uint16 *)(g_ram + 0x96), g_ram[0x72], g_ram[0x71], target);
      for (int k = 0; k < 12; k++)
        if (g_ram[0x14C8 + k])
          printf("s%d id%02x st%d x%d hp%d ", k, g_ram[0x9E + k], g_ram[0x14C8 + k], (int)GetSprXPos(k), g_ow.spr_hp[k]);
      printf("\n"), fflush(stdout);
    }
    return true;
  }
  if (script) {
    int who = script > 3 ? script - 3 : script;  // 4|5 = 1|2 plus inventory buttons: slot 2 (host) or 8 (joiner), then the inventory opened and closed.
    *pad = s < 2 ? (who == 1 ? 0x80 : 0x40) : s < 4 ? kPadBreak : s < 5 ? 0x20 | kPadBreak : s < 6 ? 0x1 : s < 7 ? 0x20 | kPadBreak : 0;
    if (script > 3 && tick % 60 < 10)
      *pad |= s == 8 ? (who == 1 ? 2 : 8) * kPadSlot : s == 9 ? kPadInv : 0;
  }
  return script != 0;
}

int main(int argc, char** argv) {
#ifdef __SWITCH__
  SwitchImpl_Init();
#endif
  argc--, argv++;
  const char *config_file = NULL;
#ifdef __ANDROID__
  AndroidLogStdio();
  // Saves and settings go in the app's own folder. Files missing there are read from the APK (see ReadWholeFile).
  if (chdir(SDL_AndroidGetInternalStoragePath()) != 0)
    Die("Could not open the app's storage folder");
#elif defined(SMW_MOBILE)
  // Saves and settings go in the app's Application Support folder; game data is read from the app (see ReadWholeFile).
  char *pref_path = SDL_GetPrefPath("matooch", "SMW");
  if (!pref_path || chdir(pref_path) != 0)
    Die("Could not open the app's storage folder");
  SDL_free(pref_path);
#else
  if (argc >= 2 && strcmp(argv[0], "--config") == 0) {
    config_file = argv[1];
    argc -= 2, argv += 2;
  }
#ifndef BIOME
  else if (!getenv("SMW_DATA_DIR") || chdir(getenv("SMW_DATA_DIR")) != 0) {
    // SMW_DATA_DIR: a Mac app bundle runs the game itself (Local Network privacy needs that) and sets its folder.
    SwitchDirectory();
  }
#endif
#endif
  if (argc >= 1 && strcmp(argv[0], "--debug") == 0) {
    g_debug_flag = true;
    argc -= 1, argv += 1;
  }
  // Open-world mode (ticket 004): boot straight into a level. The seed is stored for
  // later tickets; the level is fixed. OwBoot runs from the first game frame via the
  // hook in InitAndMainLoop_ProcessGameMode (src/smw_00.c), once the game is initialized.
  if (argc == 1 && !strcmp(argv[0], "--open-world")) {
    g_start.enabled = true;
    argc--, argv++;
  } else if (argc >= 2 && strcmp(argv[0], "--open-world") == 0) {
    g_ow.active = true;
    g_ow.seed = strtoull(argv[1], NULL, 10);
    argc -= 2, argv += 2;
  }
  if (argc && strcmp(argv[0], "--simultaneous-coop") == 0) {
    int players = 2;
    bool has_count = argc == 2 && argv[1][0] >= '0' && argv[1][0] <= '9';
    if (has_count)
      players = atoi(argv[1]);
    // Four at one machine. The walking test of the zones (ticket 247) runs eight without pads.
    bool walk = getenv("SMW_OW_ZONES_WALK") && atoi(getenv("SMW_OW_ZONES_WALK")) >= 5;
    if (g_debug_flag || argc != 1 + has_count || players < 2 || players > (walk ? kOwPlayers : kMaxLocalPlayers)) {
      fprintf(stderr, "Usage: smw [--config FILE] --simultaneous-coop [2-4]\n");
      return 1;
    }
    g_simultaneous_coop = true;
    g_simultaneous_players = players;
    SmwPlayerSetupDefaults(players, true);
    argc -= 1 + has_count, argv += 1 + has_count;
  }
  // Dedicated server (docs/dedicated-server/02-headless-runtime.md). Parsed ahead of the co-op flags so a bad server
  // command line shows usage and exits before SDL is initialized. A server coordinates a session and takes no seat,
  // so the flags that belong to a machine that plays are refused here.
  const char *server_rom = NULL;
  if (argc && strcmp(argv[0], "--coop-server") == 0) {
    bool usage = g_simultaneous_coop || argc < 2;
    unsigned long port = 0;
    if (!usage) {
      char *end;
      port = strtoul(argv[1], &end, 10);
      if (end == argv[1] || *end || port < 1 || port > 65535)
        usage = true;
    }
    int players = kOwPlayers;
    const char *admin = NULL;
    for (int i = 2; !usage && i < argc; i++) {
      if (i + 1 < argc && !strcmp(argv[i], "--open-world")) {
        g_ow.active = true;
        char *end;
        errno = 0;
        g_ow.seed = strtoull(argv[i + 1], &end, 10);
        if (errno || *end || argv[i + 1][0] < '0' || argv[i + 1][0] > '9')
          usage = true;
        i++;
      } else if (i + 1 < argc && !strcmp(argv[i], "--players")) {
        char *end;
        long count = strtol(argv[i + 1], &end, 10);
        if (end == argv[i + 1] || *end || count < 1 || count > kOwPlayers)
          usage = true;
        else
          players = (int)count;
        i++;
      } else if (i + 1 < argc && !strcmp(argv[i], "--admin")) {
        admin = argv[++i];
      } else if (argv[i][0] == '-' && argv[i][1] == '-') {
        usage = true;  // Unknown, or one that only means something for a machine that plays.
      } else if (!server_rom) {
        server_rom = argv[i];
      } else {
        usage = true;  // One ROM.
      }
    }
    if (usage || !g_ow.active) {
      fprintf(stderr,
              "Usage: smw [--config FILE] --coop-server PORT --open-world SEED [--players 1-%d] [--admin [ADDRESS:]PORT] [ROM]\n"
              "A dedicated server has no window, no audio and no player seat; --coop-host, --coop-join and"
              " --simultaneous-coop do not apply to it.\n",
              kOwPlayers);
      return 1;
    }
    g_coop_server = true;
    g_coop_server_port = (int)port;
    g_coop_server_players = players;
    g_coop_server_admin = admin;
  }
  bool coop_host = argc && strcmp(argv[0], "--coop-host") == 0;
  bool coop_join = argc && strcmp(argv[0], "--coop-join") == 0;
  g_coop_enabled = coop_host || coop_join;
  OwSaveSetJoiner(coop_join);
  const char *coop_address = NULL, *coop_port = NULL, *campaign = NULL;
  if (g_coop_enabled) {
#ifdef __SWITCH__
    fprintf(stderr, "Co-op is available on desktop builds.\n");
    return 1;
#endif
    int players = 0;
    bool usage = argc < 3 || g_debug_flag, simultaneous = false;
    for (int i = 3; !usage && i < argc; i += 2) {
      if (i + 1 < argc && strcmp(argv[i], "--campaign") == 0)
        campaign = argv[i + 1];
      else if (i + 1 < argc && coop_host && strcmp(argv[i], "--players") == 0)
        players = atoi(argv[i + 1]);
      else if (coop_host && strcmp(argv[i], "--simultaneous") == 0)
        simultaneous = true, i--;
      else if (i + 1 < argc && coop_host && strcmp(argv[i], "--open-world") == 0)
        g_ow.active = true, g_ow.seed = strtoull(argv[i + 1], NULL, 10);  // Joiners learn it from the host.
      else
        usage = true;
    }
    if (!players)
      players = g_ow.active && simultaneous && !campaign ? kOwPlayers : 2;  // An open world has room for everybody.
    if (usage || players < 2 || players > (g_ow.active && simultaneous ? kOwPlayers : 4)) {
      fprintf(stderr, "Usage: smw --coop-host BIND_IP PORT [--campaign FILE] [--players 2-4, or 2-8 in an open world] [--simultaneous] [--open-world SEED] |"
                      " smw --coop-join HOST PORT [--campaign FILE]\n");
      return 1;
    }
    SmwPlayerSetupDefaults(players, simultaneous);
    coop_address = argv[1];
    coop_port = argv[2];
    argv += argc;
  }
#ifdef BIOME
  BiomeResources();
  LoadAssets();
  SmwLoadCoopCharacters();
  if (!OwTerrainPackCount())
    Die("Missing or invalid ow_terrain.dat. Restore the terrain pack beside the program or reinstall the app.");
  BiomeStorage();
  if (!coop_join && !g_ow.active) {
    if (coop_host) {  // Preserve the explicit command-line host shortcut.
      g_ow.active = true;
      g_ow.seed = BiomeDefaultSeed();
    } else {
      g_start.enabled = true;
    }
  }
  if (!config_file)
    config_file = "biome.ini";
#endif
  ParseConfigFile(config_file);
  g_ow.folks.spare = g_config.spare_villagers;
  // New worlds only. A save or the host replaces this choice.
  const char *difficulty = getenv("SMW_OW_DIFFICULTY");
  if (difficulty)
    g_ow.satchels.difficulty = !strcmp(difficulty, "hard") ? kDeathHard :
                               !strcmp(difficulty, "easy") ? kDeathEasy : kDeathNormal;
#ifdef SMW_MOBILE
  g_config.output_method = kOutputMethod_SDL;  // OpenGL here is desktop GL; SDL's renderer uses GLES or Metal.
  g_config.fullscreen = 1;  // Hides the status and navigation bars.
  g_win_flags |= SDL_WINDOW_ALLOW_HIGHDPI;  // iOS otherwise draws at 1/3 of the screen's pixels and blurs it up.
  SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
  SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#endif

#ifndef BIOME
  LoadAssets();
  SmwLoadCoopCharacters();
#endif

  // Dedicated-server startup: only the timer subsystem comes up, so there is no window, renderer, audio device or
  // controller to set up and no draw or present call on this path. The session coordinates players without a seat;
  // the loop advances the shared simulation, and a termination signal flushes the saves before exit (brief 06).
  if (g_coop_server) {
    if (SDL_Init(SDL_INIT_TIMER) != 0) {
      char buf[256];
      snprintf(buf, sizeof(buf), "Failed to init SDL: %s", SDL_GetError());
      Die(buf);
    }
    if (server_rom) {
      size_t size = 0;
      kRom = ReadWholeFile(server_rom, &size);
      kRom_SIZE = (uint32)size;
    }
    if (!kRom || kRom_SIZE != 524288 || !SnesInit(kRom, kRom_SIZE) ||
        game_id != kGameID_SMW || g_lunar_magic || !RtlUsesOnlyNativeFrames())
      Die("Dedicated server requires original US SMW ROM data in the assets or a supplied ROM.");
    g_audio_mutex = SDL_CreateMutex();
    if (!g_audio_mutex) Die("No mutex");
    g_spc_player = SmwSpcPlayer_Create();
    g_spc_player->initialize(g_spc_player);
    MkDir("saves");
    g_coop_enabled = g_player_setup_online_session = true;
    SmwPlayerSetupDefaults(g_coop_server_players, true);
    if (!OwZonesOn()) Die("Dedicated server requires open-world zones.");
    fprintf(stderr, "[dedicated-server] mode=dedicated port=%d seed=%llu players=%d window=no audio=no seat=no\n",
            g_coop_server_port, (unsigned long long)g_ow.seed, g_coop_server_players);
    signal(SIGTERM, ServerShutdownSignal);
    signal(SIGINT, ServerShutdownSignal);
    char port_str[16];
    snprintf(port_str, sizeof(port_str), "%d", g_coop_server_port);
    g_coop = CoopOpenServer(port_str, g_coop_server_players);
    if (!g_coop || CoopFailed(g_coop)) {
      char buf[256];
      snprintf(buf, sizeof(buf), "unable to start dedicated server: %s", g_coop ? CoopStatus(g_coop) : "out of memory");
      Die(buf);
    }
    if (g_coop_server_admin && !CoopAdminOpen(g_coop_server_admin)) Die("Cannot take commands (--admin).");
    uint64 due = 0, step = SDL_GetPerformanceFrequency() / 60;
    while (!g_server_shutdown && !CoopFailed(g_coop)) {
      CoopPoll(g_coop);
      CoopAdminPoll(g_coop);
      uint64 now = SDL_GetPerformanceCounter();
      RtlCoopInput input = {0};
      CoopFrameMode mode = CoopNextFrame(g_coop, &input, now >= due);
      if (mode != kCoopFrameWait && mode != kCoopFrameRollback) {
        if (now > due + 8 * step) due = now;
        due += step;
      }
      if (mode == kCoopFrameStep || mode == kCoopFrameRollback) {
        // Zone zero is the view reference only. Membership comes from input.here.
        OwZonesOnline(input.controllers, input.extra, input.apu_port2, input.ow,
                      input.here, input.order, input.rollback, 0, &kServerHooks);
        CoopFinishFrame(g_coop, mode, &input, false);
      }
      OwSaveTick();
      SDL_Delay(1);
    }
    bool failed = CoopFailed(g_coop);
    if (failed) fprintf(stderr, "Server failed: %s\n", CoopStatus(g_coop));
    if (OwSaveReady() && !OwSaveWrite()) failed = true;
    CoopAdminClose();
    CoopClose(g_coop);
    g_coop = NULL;
    SDL_Quit();
    return failed ? 1 : 0;
  }

  for (int i = 0; i < kMaxLocalPlayers; i++)
    g_gamepad[i].joystick_id = -1;
  GameMenuInit(&g_menu, g_config.window_scale ? IntMin(g_config.window_scale, kMaxWindowScale) : 2);
  g_allow_stretched_original = g_config.ignore_aspect_ratio;
  g_config.ignore_aspect_ratio = g_allow_stretched_original && !g_menu.framing;
  g_snes_width = GameMenuWidth(&g_menu);
  g_snes_height = 224;// (g_config.extend_y ? 240 : 224);
  g_ppu_render_flags = g_config.new_renderer * kPpuRenderFlags_NewRenderer |
    //    g_config.enhanced_mode7 * kPpuRenderFlags_4x4Mode7 |
    g_config.extend_y * kPpuRenderFlags_Height240 |
    g_config.no_sprite_limits * kPpuRenderFlags_NoSpriteLimits;

  if (g_config.fullscreen == 1)
    g_win_flags ^= SDL_WINDOW_FULLSCREEN_DESKTOP;
  else if (g_config.fullscreen == 2)
    g_win_flags ^= SDL_WINDOW_FULLSCREEN;

  // Window scale (1=100%, 2=200%, 3=300%, etc.)
  g_current_window_scale = g_menu.scale;

  // audio_freq: Use common sampling rates (see user config file. values higher than 48000 are not supported.)
  if (g_config.audio_freq < 11025 || g_config.audio_freq > 48000)
    g_config.audio_freq = kDefaultFreq;

  // Currently, the SPC/DSP implementation only supports up to stereo.
  if (g_config.audio_channels < 1 || g_config.audio_channels > 2)
    g_config.audio_channels = kDefaultChannels;

  // audio_samples: power of 2
  if (g_config.audio_samples <= 0 || ((g_config.audio_samples & (g_config.audio_samples - 1)) != 0))
    g_config.audio_samples = kDefaultSamples;

  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  // Buttons go by position, not label: the bottom one is SNES B on every pad, Nintendo-style ones included.
  SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");

  // set up SDL
  if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
    printf("Failed to init SDL: %s\n", SDL_GetError());
    return 1;
  }

  bool custom_size = g_config.window_width != 0 && g_config.window_height != 0;
  int window_width = custom_size ? g_config.window_width : g_current_window_scale * g_snes_width;
  int window_height = custom_size ? g_config.window_height : g_current_window_scale * g_snes_height;

  bool auto_gl = g_config.output_method == kOutputMethod_Auto;
  if (auto_gl) g_config.output_method = kOutputMethod_OpenGL;
  if (g_config.output_method == kOutputMethod_OpenGL) {
    g_win_flags |= SDL_WINDOW_OPENGL;
    OpenGLRenderer_Create(&g_renderer_funcs);
  } else {
    g_renderer_funcs = kSdlRendererFuncs;
  }

  if (argv[0]) {
    size_t size;
    kRom = ReadWholeFile(argv[0], &size);
    kRom_SIZE = (uint32)size;
    if (!kRom)
      goto error_reading;
  }

  Snes *snes = SnesInit(kRom, kRom_SIZE);
  if (snes == NULL) {
error_reading:;
#ifdef __SWITCH__
    ThrowMissingROM();
#else
    char buf[256];
    snprintf(buf, sizeof(buf), "unable to load rom");
    Die(buf);
#endif
    return 1;
  }

  if (g_simultaneous_coop && (game_id != kGameID_SMW || g_lunar_magic || !RtlUsesOnlyNativeFrames())) {
    fprintf(stderr, "Simultaneous co-op requires the stock SMW native engine.\n");
    return 1;
  }
  char coop_title[64];
  snprintf(coop_title, sizeof(coop_title), "%s | Simultaneous Co-op Prototype (%dP)", kWindowTitle, g_simultaneous_players);
  const char *window_title = g_simultaneous_coop ? coop_title : kWindowTitle;
  SDL_Window *window = SDL_CreateWindow(window_title, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, window_width, window_height, g_win_flags);
  if (auto_gl && (!window || !g_renderer_funcs.Initialize(window))) {
    fprintf(stderr, "OpenGL unavailable, using SDL: %s\n", SDL_GetError());
    if (window) SDL_DestroyWindow(window);
    g_win_flags &= ~SDL_WINDOW_OPENGL;
    g_renderer_funcs = kSdlRendererFuncs;
    g_config.output_method = kOutputMethod_SDL;
    auto_gl = false;
    window = SDL_CreateWindow(window_title, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, window_width, window_height, g_win_flags);
  }
  if(window == NULL) {
    printf("Failed to create window: %s\n", SDL_GetError());
    return 1;
  }
  g_window = window;
  // smw-icon.png next to the game if there is one, else Mario from the game graphics.
  static uint32 icon_pixels[64 * 64];
  int icon_w, icon_h, icon_n;
  uint8 *icon_png = stbi_load("smw-icon.png", &icon_w, &icon_h, &icon_n, 4);
  SDL_Surface *icon = icon_png ?
      SDL_CreateRGBSurfaceWithFormatFrom(icon_png, icon_w, icon_h, 32, icon_w * 4, SDL_PIXELFORMAT_RGBA32) :
      (SmwWindowIcon(icon_pixels), SDL_CreateRGBSurfaceFrom(icon_pixels, 64, 64, 32, 64 * 4, 0xff0000, 0xff00, 0xff, 0xff000000));
  if (icon) {
    SDL_SetWindowIcon(window, icon);
    SDL_FreeSurface(icon);
  }
  stbi_image_free(icon_png);
  SDL_SetWindowHitTest(window, HitTestCallback, NULL);
  SDL_StopTextInput();

  if (!auto_gl && !g_renderer_funcs.Initialize(window))
    return 1;

  if (g_coop_enabled && g_config.output_method == kOutputMethod_OpenGL)
    SDL_GL_SetSwapInterval(0);

  g_audio_mutex = SDL_CreateMutex();
  if (!g_audio_mutex) Die("No mutex");

  if (g_rtl_game_info->game_id == kGameID_SMB1 ||
      g_rtl_game_info->game_id == kGameID_SMBLL)
    g_spc_player = SmasSpcPlayer_Create();
  else if (g_rtl_game_info->game_id == kGameID_SMW)
    g_spc_player = SmwSpcPlayer_Create();

  g_spc_player->initialize(g_spc_player);

  bool enable_audio = true;
  if (enable_audio) {
    SDL_AudioSpec want = { 0 }, have;
    want.freq = g_config.audio_freq;
    want.format = AUDIO_S16;
    want.channels = 2;
    want.samples = g_config.audio_samples;
    want.callback = &AudioCallback;
    g_audio_device = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (g_audio_device == 0) {
      printf("Failed to open audio device: %s\n", SDL_GetError());
      return 1;
    }
    g_audio_channels = 2;
    g_frames_per_block = (534 * have.freq) / 32000;
    g_audiobuffer = (uint8 *)calloc(g_frames_per_block * have.channels * sizeof(int16), 1);
  }

  PpuBeginDrawing(g_snes->ppu, g_pixels, kPpuFramePitch, 0);
  PpuBeginDrawing(g_my_ppu, g_my_pixels, kPpuFramePitch, 0);
  UpdateNativeViewport();

  if (g_coop_enabled) {
    g_snes->disableRender = false;
    if (game_id != kGameID_SMW || g_lunar_magic || kRom_SIZE != 524288)
      Die("Co-op requires the original US SMW assets with the ROM included.");
    g_coop = CoopOpen(coop_host, coop_address, coop_port, campaign);
    if (!g_coop)
      Die("Could not initialize co-op.");
  } else {
    if (g_config.save_playthrough)
      MkDir("playthrough");
    MkDir("saves");
    RtlReadSram();
  }

  for (int i = 0; i < SDL_NumJoysticks(); i++)
    OpenOneGamepad(i);
  if (g_ow.active && !g_coop) OwInputStart(g_simultaneous_coop ? IntMin(g_simultaneous_players, kMaxLocalPlayers) : 1);

  // Capture before autosave loads. Hosting or joining from the title reuses g_offline_state.
  bool biome_title = false;
#ifndef BIOME
  biome_title = game_id == kGameID_SMW && !g_lunar_magic && RtlUsesOnlyNativeFrames() &&
                !g_ow.active && !g_start.enabled && !g_simultaneous_coop && !g_coop;
#endif
  if (g_start.enabled || biome_title) {
    g_simultaneous_coop = true;  // Include pristine player contexts for BeginWorld.
    RtlSaveCoopCheckpoint(&g_start_state);
    g_simultaneous_coop = false;
  }
  if (!g_start.enabled && !g_ow.active && !g_coop && g_config.autosave)
    HandleCommand(kKeys_Load + 0, true);

  if (g_start.enabled) {
    g_menu.from_start = g_menu.at_start = true;
    StartShow(NULL);
  }
  bool running = true;
  uint32 lastTick = SDL_GetTicks();
  uint32 curTick = 0;
  // Long offline fort scripts still draw and self-check every frame. Skip only the wait for display.
  if (!g_coop_enabled && getenv("SMW_OW_SCRIPT") && getenv("SMW_OW_FAST")) {
    SetCoopPacing(true);
    g_config.disable_frame_delay = true;
  }
  bool time_zones = getenv("SMW_OW_ZOOM_TIME") != NULL;
  uint32 frameCtr = 0;
  uint8 audiopaused = true;
  bool has_bug_in_title = false;
  char last_coop_status[64] = "";
  bool script_stepped = false;
  uint64 coop_due = 0;
  uint64 coop_frequency = SDL_GetPerformanceFrequency();
  uint64 coop_step = coop_frequency / 60;
  uint64 coop_stats_start = SDL_GetPerformanceCounter();
  unsigned coop_steps = 0, coop_presented = 0;
  unsigned generated = 0, slow_frames = 0, misses = 0, prepared = 0;
  double peak_rebase = 0;
  double last_present = 0, worst_gap = 0;
  const char *coop_stats = SDL_getenv("SMW_COOP_STATS");
  bool report_coop_stats = coop_stats && strcmp(coop_stats, "1") == 0;
  GamepadInfo *gi;
  uint32 last_menu_frame = 0;
  FrameDumpInit();  // SMW_SHOT / SMW_SHOT_EVERY, read once (ticket 013).

  while (running) {
    if (g_biome_requested) {
      g_biome_requested = false;
      g_start.enabled = g_menu.from_start = true;
      ReturnToStart(NULL);
    }
    bool menu_dirty = false;
    SDL_Event event;
    // Render only, and only while the open world is active: outside it the setting stays 100 (off).
    // SMW_OW_ZOOM still overrides the setting, for tests. The width caps the zoom to the framing (ticket 096).
    SmwOwSetZoomPct(g_ow.active ? g_menu.ow_zoom : 100);
    SmwOwSetZoomWidth(g_snes_width);

    // The player setup runs the stock two-player select during an online session, and its Online choice opens the
    // co-op menu to host or join.
    g_player_setup_online_session = g_coop_enabled;
    // Look for co-op games on the network while not in one: the menu's Auto address and the title's join bar.
    if (g_coop)
      CoopStopFinding();
    if (g_coop || !GetGameMenuInfo().can_connect || !CoopFindHost(&g_found_name, &g_found_address, &g_found_port))
      g_found_name = NULL;
    // JOIN GAME on the player select: the typed address, or the first game found.
    if (!g_coop && !g_menu.open && SmwPlayerSetupJoining()) {
      if (g_menu.address[0] || g_found_name) {
        ApplyGameMenuAction(kMenuJoin);
      } else if (!kCanFindGames) {
        SmwPlayerSetupStopJoining();
        GameMenuOpenOnline(&g_menu);  // Nothing finds games here: type the host's address.
        ClearInputState();
      }
    }
    // CONTINUE with ONLINE on the player select hosts at once; the lobby shows who joined.
    if (g_player_setup_host) {
      g_player_setup_host = false;
      g_host_any_address = true;
      ApplyGameMenuAction(kMenuHost);
      g_host_any_address = false;
      menu_dirty = true;
    }

    while (SDL_PollEvent(&event)) {
#ifdef SMW_MOBILE
      TouchControlsEvent(g_window, &event);
      // The Back button opens and closes the menu, like Esc.
      if ((event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) && event.key.keysym.sym == SDLK_AC_BACK)
        event.key.keysym.sym = SDLK_ESCAPE, event.key.keysym.scancode = SDL_SCANCODE_ESCAPE;
#endif
      if (event.type == SDL_KEYDOWN)
        g_last_gamepad = -1;
      else if (event.type == SDL_CONTROLLERBUTTONDOWN && GetGamepadInfo(event.cbutton.which))
        g_last_gamepad = GetGamepadInfo(event.cbutton.which)->index;
      GameMenuInfo info = GetGameMenuInfo();
      GameMenuAction action;
      bool was_open = g_menu.open;
      if (g_ow.active && !was_open && event.type == SDL_CONTROLLERBUTTONDOWN && event.cbutton.button == SDL_CONTROLLER_BUTTON_START)
        event.cbutton.button = SDL_CONTROLLER_BUTTON_GUIDE;  // The Menu button opens the menu, like Esc.
      int mouse_x = -1, mouse_y = -1;
      if (g_start.visible && !was_open && event.type != SDL_QUIT &&
          event.type != SDL_CONTROLLERDEVICEADDED && event.type != SDL_CONTROLLERDEVICEREMOVED) {
        if (event.type == SDL_MOUSEMOTION)
          MenuMousePosition(event.motion.x, event.motion.y, &mouse_x, &mouse_y);
        if (event.type == SDL_MOUSEBUTTONDOWN)
          MenuMousePosition(event.button.x, event.button.y, &mouse_x, &mouse_y);
        StartAction choice = StartEvent(&event, mouse_x, mouse_y, &g_menu);
        if (choice == StartRetry) {
          CoopPassword(g_coop, g_start.answer);
          memset(g_start.answer, 0, sizeof(g_start.answer));
          coop_due = 0;
          lastTick = SDL_GetTicks();
        } else if (choice == StartCancel) {
          if (g_start.enabled) ReturnToStart(NULL);
          else running = false;
        } else if (choice == StartQuit) running = false;
        else if (choice == StartSettings) g_menu.open = true;
        else if (choice != StartNone) {
          BeginWorld(choice);
          last_coop_status[0] = 0;
          coop_due = 0;
          script_stepped = false;
          lastTick = SDL_GetTicks();
        }
        continue;
      }
      CoopLobbyInfo lobby;
      if (g_start.enabled && g_coop && !was_open && CoopLobby(g_coop, &lobby) &&
          event.type != SDL_QUIT && event.type != SDL_CONTROLLERDEVICEADDED && event.type != SDL_CONTROLLERDEVICEREMOVED) {
        if (event.type == SDL_MOUSEBUTTONDOWN)
          MenuMousePosition(event.button.x, event.button.y, &mouse_x, &mouse_y);
        int bottom = 112 + 26 + 6 * lobby.players;
        if ((mouse_x >= 24 && mouse_x < 232 && mouse_y >= bottom - 16 && mouse_y < bottom) ||
            (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE) ||
            (event.type == SDL_CONTROLLERBUTTONDOWN && event.cbutton.button == SDL_CONTROLLER_BUTTON_A))
          ReturnToStart(NULL);
        continue;
      }
      if ((was_open || g_ow.active) && event.type == SDL_MOUSEBUTTONDOWN) {
        if (was_open) MenuMousePosition(event.button.x, event.button.y, &mouse_x, &mouse_y);
        else if (!WorldMousePosition(event.button.x, event.button.y, &mouse_x, &mouse_y)) {
          OwInputMouseLeave();
          continue;
        }
        if (!was_open && event.button.button == SDL_BUTTON_LEFT && OwHudMenuHit(mouse_x, mouse_y)) {
          g_menu.open = menu_dirty = true;
          ClearInputState();
          continue;
        }
      }
      if (!was_open) {
        bool prompt = OwConsoleOpen();
        if (OwConsoleEvent(&event, PromptKind())) {
          if (prompt != OwConsoleOpen()) {
            menu_dirty = true;
            ClearInputState();
          }
          continue;
        }
      }
      if (!was_open && g_ow.active && event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE && OwInputBack())
        continue;
      if (GameMenuEvent(&g_menu, &info, &event, mouse_x, mouse_y, &action)) {
        menu_dirty |= g_menu.open || was_open;
        if (was_open != g_menu.open)
          ClearInputState();
        if (action != kMenuNone) {
          ApplyGameMenuAction(action);
          lastTick = SDL_GetTicks();
        }
        continue;
      }
      switch (event.type) {
      case SDL_CONTROLLERDEVICEADDED: {
        int device = event.cdevice.which;
#ifdef SMW_MOBILE
        // A real gamepad replaces the touch controls and takes their player slot.
        SDL_JoystickID dropped;
        device = TouchPadAdded(device, &dropped);
        if ((gi = GetGamepadInfo(dropped)) != NULL) {
          memset(gi, 0, sizeof(GamepadInfo));
          gi->joystick_id = -1;
        }
#endif
        OpenOneGamepad(device);
        break;
      }
      case SDL_CONTROLLERDEVICEREMOVED:
        gi = GetGamepadInfo(event.cdevice.which);
        if (gi) {
          if (g_ow.active) OwInputDisconnect(gi->index);
          memset(gi, 0, sizeof(GamepadInfo));
          gi->joystick_id = -1;
        }
        break;
      case SDL_CONTROLLERAXISMOTION:
        gi = GetGamepadInfo(event.caxis.which);
        if (gi)
          HandleGamepadAxisInput(gi, event.caxis.axis, event.caxis.value);
        break;
      case SDL_CONTROLLERBUTTONDOWN:
      case SDL_CONTROLLERBUTTONUP: {
        gi = GetGamepadInfo(event.cbutton.which);
        if (gi) {
          int b = RemapSdlButton(event.cbutton.button);
          if (b >= 0)
            HandleGamepadInput(gi, b, event.type == SDL_CONTROLLERBUTTONDOWN);
        }
        break;
      }
      case SDL_MOUSEWHEEL:
        if (SDL_GetModState() & KMOD_CTRL && event.wheel.y != 0)
          ChangeWindowScale(event.wheel.y > 0 ? 1 : -1);
        else if (g_ow.active) {
          int x, y;
          SDL_GetMouseState(&x, &y);
          if (WorldMousePosition(x, y, &mouse_x, &mouse_y)) OwInputMouse(&event, mouse_x, mouse_y);
        }
        break;
      case SDL_MOUSEMOTION:
      case SDL_MOUSEBUTTONUP:
      case SDL_MOUSEBUTTONDOWN:
        if (g_ow.active) {
          int x = event.type == SDL_MOUSEMOTION ? event.motion.x : event.button.x;
          int y = event.type == SDL_MOUSEMOTION ? event.motion.y : event.button.y;
          if (WorldMousePosition(x, y, &mouse_x, &mouse_y))
            OwInputMouse(&event, mouse_x, mouse_y);
          else
            OwInputMouseLeave();
          break;
        }
        if (event.type != SDL_MOUSEBUTTONDOWN)
          break;
        if (event.button.button == SDL_BUTTON_LEFT && event.button.state == SDL_PRESSED && event.button.clicks == 2) {
          if ((g_win_flags & SDL_WINDOW_FULLSCREEN_DESKTOP) == 0 && (g_win_flags & SDL_WINDOW_FULLSCREEN) == 0 && SDL_GetModState() & KMOD_SHIFT) {
            g_win_flags ^= SDL_WINDOW_BORDERLESS;
            SDL_SetWindowBordered(g_window, (g_win_flags & SDL_WINDOW_BORDERLESS) == 0 ? SDL_TRUE : SDL_FALSE);
          }
        }
        break;
      case SDL_KEYDOWN:
        HandleInput(event.key.keysym.sym, event.key.keysym.mod, true);
        break;
      case SDL_KEYUP:
        HandleInput(event.key.keysym.sym, event.key.keysym.mod, false);
        break;
      case SDL_QUIT:
        running = false;
        break;
      }
    }

    if (!running)
      break;
    g_biome_available = biome_title && !g_coop && !g_start.enabled;
    if (g_start.visible) {
      if (!audiopaused) SDL_PauseAudioDevice(g_audio_device, 1);
      audiopaused = true;
      DrawPpuFrameWithPerf(false);
      SDL_Delay(16);
      continue;
    }
    if (OwInputZoom())
      GameMenuCycleZoom(&g_menu);
    bool profile = report_coop_stats && g_coop && g_ow.active;
    if (profile && !g_ow_stats.enabled) {
      g_ow_stats = (OwFrameStats){.enabled = true};
      generated = OwGeneratedChunks();
      last_present = 0;
    }
    g_ow_stats.enabled = profile;
    double save_begin = OwProfileTime();
    if (g_ow.active) {
      OwConsoleTyped(PromptKind());
      if (g_start.fresh && OwSaveReady()) {  // At once, or a crash leaves an empty folder, listed as damaged.
        g_start.fresh = false;
        OwSaveWrite();
      }
      OwSaveTick();  // Every 5 minutes; the quit save is after the loop.
    }
    if (profile) g_ow_stats.save += OwProfileTime() - save_begin;

    if (g_coop) {
      double net_begin = OwProfileTime();
      CoopPoll(g_coop);
      CoopSetMenuOpen(g_coop, g_menu.open);
      static bool asked;  // Ticket 260: the host's prompt.
      const char *command = OwConsoleTake(), *answer = NULL;
      if (command) answer = CoopCommand(g_coop, command), asked = !answer;
      else if (asked && (answer = CoopAnswer(g_coop))) asked = false;
      if (answer) OwConsoleTell(answer);
      int stepped = 0;
      // Replaying buffered inputs faster than real time keeps the watcher close.
      // The active player uses the local clock, regardless of spectator progress.
      // Frames run again after a rollback do not count: they all run before the next image.
      while (stepped < 8) {
        uint64 now = SDL_GetPerformanceCounter();
        if (g_input_state & 0xf0)
          g_gamepad[0].axis_buttons = 0;
        // The local pad. Simultaneous play sends it and puts every player's input in its place.
        RtlCoopInput input = { 0x40000000u | (((uint32)g_input_state | g_gamepad[0].axis_buttons) & 0xfffu) };
        if (g_ow.active)
          input.controllers = 0x40000000u | OwInputGet(0, 1, CoopLocalPlayer(g_coop), &input.ow[0]);
        {
          // One script step per frame played: this loop also comes round while it waits.
          static uint32 pad;
          static bool scripted;
          if (!script_stepped)
            scripted = OwScriptPad(&pad);
          script_stepped = true;
          if (scripted) {
            input.controllers = 0x40000000u | (pad & 0xfff);
            input.ow[0] = OwScriptRecord(pad);
          }
        }
        if (g_ow.active) OwInputEmotes(&input.ow[0], 0), SendLook(&input.ow[0], 0, CoopLocalPlayer(g_coop));
        bool zones = OwZonesOn();
        CoopFrameMode mode = CoopNextFrame(g_coop, &input, now >= coop_due);
        if (mode == kCoopFrameWait)
          break;
        if (mode == kCoopFrameLocal || mode == kCoopFrameStep) {
          OwInputDone();
          script_stepped = false;
        }

        if (mode == kCoopFrameRemote) {
          coop_due = 0;
        } else if (mode != kCoopFrameRollback) {
          if (mode == kCoopFrameTakeover) {
            coop_due = now;
            g_input_state = 0;
            g_gamepad[0].axis_buttons = g_gamepad[1].axis_buttons = 0;
            input.controllers = 0x40000000u;
            input.ow[0] = (OwPad){0};
            OwInputClear();
          }
          if (coop_due == 0 || now - coop_due > 8 * coop_step)
            coop_due = now;
          coop_due += coop_step;
          if (mode == kCoopFrameIdle) {
            if (profile) g_ow_stats.holds++;
            break;
          }
        }

        if (profile) g_ow_stats.net += OwProfileTime() - net_begin;
        bool changed = false;
        if (zones) {
          OwZonesOnline(input.controllers, input.extra, input.apu_port2, input.ow, input.here, input.order, input.rollback, CoopLocalPlayer(g_coop), &kOwZonesHooks);
        } else {
          changed = RtlRunCoopFrame(&input, mode != kCoopFrameLocal && mode != kCoopFrameTakeover);
          g_rtl_game_info->draw_ppu_frame();
        }
        net_begin = OwProfileTime();
        CoopFinishFrame(g_coop, mode, &input, changed);
        stepped += mode != kCoopFrameRollback;
      }
      if (stepped)
        CoopPoll(g_coop);
      if (profile) g_ow_stats.net += OwProfileTime() - net_begin;
      if (CoopFailed(g_coop) && CoopNeedsPassword(g_coop)) {
        GameMenuClose(&g_menu);
        StartAskPassword(CoopStatus(g_coop));
        continue;
      }
      if (g_start.enabled && CoopFailed(g_coop)) {
        // StartShow keeps this pointer after ReturnToStart closes the session.
        static char failure[64];
        snprintf(failure, sizeof(failure), "%s", CoopStatus(g_coop));
        ReturnToStart(failure);
        continue;
      }
      const char *status = CoopStatus(g_coop);
      if (strcmp(status, last_coop_status)) {
        char title[96];
        snprintf(title, sizeof(title), "%s | Co-op | %s", kWindowTitle, status);
        SDL_SetWindowTitle(g_window, title);
        snprintf(last_coop_status, sizeof(last_coop_status), "%s", status);
      }
      bool reconnecting = CoopIsReconnecting(g_coop);
      if ((reconnecting || CoopPaused(g_coop)) && !audiopaused) {
        SDL_PauseAudioDevice(g_audio_device, 1);
        audiopaused = true;
      }
      if (stepped) {
        if (audiopaused && !reconnecting) {
          SDL_PauseAudioDevice(g_audio_device, 0);
          audiopaused = false;
        }
        double display_begin = OwProfileTime();
        DrawPpuFrameWithPerf(false);
        if (profile) {
          double end = OwProfileTime();
          g_ow_stats.present = end - display_begin;
          double gap = last_present ? end - last_present : 0;
          misses += OwGeneratedChunks() - generated;
          prepared += g_ow_stats.prefetched;
          if (g_ow_stats.rebase > peak_rebase) peak_rebase = g_ow_stats.rebase;
          if (gap > worst_gap) worst_gap = gap;
          if (gap >= 25) {
            slow_frames++;
            if (slow_frames <= 8)
              fprintf(stderr, "Co-op spike f%d: %.1f ms gap, %u zones, %d steps, %u holds, %u replayed (%.1f ms), %u chunks, %u windows | ms: input/net/snapshot %.1f sim %.1f (rebase %.1f actors %.1f) draw %.1f transfers %.1f present %.1f save %.1f\n",
                      snes_frame_counter, gap, g_ow_stats.zones, stepped, g_ow_stats.holds, g_ow_stats.rollbacks, g_ow_stats.replay,
                      OwGeneratedChunks() - generated, g_ow_stats.windows, g_ow_stats.net, g_ow_stats.run,
                      g_ow_stats.rebase, g_ow_stats.spawn, g_ow_stats.draw, g_ow_stats.topology, g_ow_stats.present, g_ow_stats.save);
          }
          generated = OwGeneratedChunks();
          last_present = end;
          g_ow_stats = (OwFrameStats){.enabled = true};
        }
        coop_steps += stepped;
        coop_presented++;
      } else {
        CoopLobbyInfo lobby;  // The lobby changes as players join, with no game frames.
        bool live = g_menu.open || CoopLobby(g_coop, &lobby);
        if (menu_dirty || (live && SDL_GetTicks() - last_menu_frame >= 32)) {
          DrawPpuFrameWithPerf(false);
          last_menu_frame = SDL_GetTicks();
        }
        SDL_Delay(1);
      }
      if (report_coop_stats) {
        uint64 now = SDL_GetPerformanceCounter();
        if (now - coop_stats_start >= 5 * coop_frequency) {
          double elapsed = (double)(now - coop_stats_start) / coop_frequency;
          fprintf(stderr, "Co-op: %s | %.1f simulation fps | %.1f display fps\n",
                  status, coop_steps / elapsed, coop_presented / elapsed);
          if (profile)
            fprintf(stderr, "Co-op pacing: %u gaps >=25ms, worst %.1f ms, peak rebase %.2f ms, %u synchronous chunks, %u prefetched\n", slow_frames, worst_gap, peak_rebase, misses, prepared);
          peak_rebase = 0;
          misses = prepared = 0;
          slow_frames = 0;
          worst_gap = 0;
          coop_stats_start = now;
          coop_steps = coop_presented = 0;
        }
      }
      continue;
    }

    if ((g_paused || g_menu.open) != audiopaused) {
      audiopaused = g_paused || g_menu.open;
      if (g_audio_device)
        SDL_PauseAudioDevice(g_audio_device, audiopaused);
    }

    if (g_paused || g_menu.open || (OwConsoleOpen() && !OwConsolePending())) {
      if (g_menu.open || OwConsoleOpen() || menu_dirty)
        DrawPpuFrameWithPerf(false);
      lastTick = SDL_GetTicks();
      SDL_Delay(16);
      continue;
    }

    // Clear gamepad inputs when joypad directional inputs to avoid wonkiness
    uint64 packed = g_input_state;
    for (int i = 0; i < kMaxLocalPlayers; i++) {
      if ((g_input_state >> (12 * i)) & 0xf0)
        g_gamepad[i].axis_buttons = 0;
      packed |= (uint64)g_gamepad[i].axis_buttons << (12 * i);
    }
    OwPad ow[kMaxLocalPlayers] = {0};
    if (g_ow.active) {
      packed = 0;
      int players = g_simultaneous_coop ? IntMin(g_simultaneous_players, kMaxLocalPlayers) : 1;
      for (int i = 0; i < players; i++)
        packed |= (uint64)OwInputGet(i, players, i, &ow[i]) << (12 * i);
    }
    uint32 inputs = (uint32)(packed & 0xffffff);
    uint32 script_pad;
    if (OwScriptPad(&script_pad) | OwWalkPad(&script_pad)) {
      inputs = script_pad & 0xfff;
      if (g_simultaneous_coop && getenv("SMW_OW_SCRIPT") && atoi(getenv("SMW_OW_SCRIPT")) == 167)
        inputs <<= 12;
      ow[0] = OwScriptRecord(script_pad);
      if (g_simultaneous_coop && getenv("SMW_OW_SCRIPT") && atoi(getenv("SMW_OW_SCRIPT")) == 185) {
        // Walk apart after closing, so the second opening exercises separate zones.
        uint32 other = (inputs & 2) ? (inputs & ~0x80u) | 0x40 : inputs;
        inputs |= other << 12;
        ow[1] = ow[0];
      }
    }
    inputs |= GetActiveControllers();
    for (int i = 0; g_ow.active && i < (g_simultaneous_coop ? IntMin(g_simultaneous_players, kMaxLocalPlayers) : 1); i++)
      OwInputEmotes(&ow[i], i), SendLook(&ow[i], i, i);
    if (g_ow.active) OwInputDone();
    OwPad all[kOwPlayers] = {0};
    memcpy(all, ow, sizeof(ow));
    uint16 extra[kOwPlayers - 2] = { (packed >> 24) & 0xfff, (packed >> 36) & 0xfff };
    RtlSetExtraInputs(extra);
    RtlSetOwPads(all);
    OwZonesPad(&inputs);  // After the extra inputs: with four players it sets players 3 and 4 itself.
    bool zones = OwZonesOn();  // Zones: one game per zone; OwZonesFrame runs them all, and the draw below only shows the picture.
    bool is_replay = false;
    if (zones && time_zones) g_zone_start = SDL_GetPerformanceCounter();
    if (zones)
      OwZonesFrame(inputs, &kOwZonesHooks);
    else
      is_replay = RtlRunFrame(inputs);
    if (g_menu.speed == 2 && !zones) {
      g_rtl_game_info->draw_ppu_frame();
      is_replay = RtlRunFrame(inputs);
    }
    RtlLocalCoopCheckpointStep();

    frameCtr++;
    g_snes->disableRender = (g_turbo ^ (is_replay & g_replay_turbo)) && (frameCtr & (g_turbo ? 0xf : 0x7f)) != 0;

    if (!g_snes->disableRender)
      DrawPpuFrameWithPerf(!zones);
    OwSelfCheckFrame(inputs);

    bool want_bug_in_title = (g_got_mismatch_count != 0);
    if (want_bug_in_title != has_bug_in_title) {
      has_bug_in_title = want_bug_in_title;
      char title[60];
      if (want_bug_in_title) {
        snprintf(title, sizeof(title), "%s | BUG FOUND!", kWindowTitle);
        SDL_SetWindowTitle(g_window, title);
      } else {
        SDL_SetWindowTitle(g_window, kWindowTitle);
      }
    }

    // if vsync isn't working, delay manually
    curTick = SDL_GetTicks();

    if (!g_snes->disableRender && !g_config.disable_frame_delay) {
      static const uint8 delays[3] = { 17, 17, 16 }; // 60 fps
      lastTick += delays[frameCtr % 3] * (g_menu.speed == 0 ? 2 : 1);

      if (lastTick > curTick) {
        uint32 delta = lastTick - curTick;
        if (delta > 500) {
          lastTick = curTick - 500;
          delta = 500;
        }
        //        printf("Sleeping %d\n", delta);
        SDL_Delay(delta);
      } else if (curTick - lastTick > 500) {
        lastTick = curTick;
      }
    }
  }

  if (!g_start.enabled && !g_ow.active && !g_coop && g_config.autosave)
    HandleCommand(kKeys_Save + 0, true);
  OwSaveWrite();
  CoopClose(g_coop);
  ByteArray_Destroy(&g_offline_state);
  ByteArray_Destroy(&g_start_state);

  // clean sdl
  SDL_PauseAudioDevice(g_audio_device, 1);
  SDL_CloseAudioDevice(g_audio_device);
  SDL_DestroyMutex(g_audio_mutex);
  free(g_audiobuffer);

  OwZonesStopTerrain();
  g_renderer_funcs.Destroy();

#ifdef __SWITCH__
  SwitchImpl_Exit();
#endif

  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}

static void RenderDigit(uint8 *dst, size_t pitch, int digit, uint32 color, bool big) {
  static const uint8 kFont[] = {
    0x1c, 0x36, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x36, 0x1c,
    0x18, 0x1c, 0x1e, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7e,
    0x3e, 0x63, 0x60, 0x30, 0x18, 0x0c, 0x06, 0x03, 0x63, 0x7f,
    0x3e, 0x63, 0x60, 0x60, 0x3c, 0x60, 0x60, 0x60, 0x63, 0x3e,
    0x30, 0x38, 0x3c, 0x36, 0x33, 0x7f, 0x30, 0x30, 0x30, 0x78,
    0x7f, 0x03, 0x03, 0x03, 0x3f, 0x60, 0x60, 0x60, 0x63, 0x3e,
    0x1c, 0x06, 0x03, 0x03, 0x3f, 0x63, 0x63, 0x63, 0x63, 0x3e,
    0x7f, 0x63, 0x60, 0x60, 0x30, 0x18, 0x0c, 0x0c, 0x0c, 0x0c,
    0x3e, 0x63, 0x63, 0x63, 0x3e, 0x63, 0x63, 0x63, 0x63, 0x3e,
    0x3e, 0x63, 0x63, 0x63, 0x7e, 0x60, 0x60, 0x60, 0x30, 0x1e,
  };
  const uint8 *p = kFont + digit * 10;
  if (!big) {
    for (int y = 0; y < 10; y++, dst += pitch) {
      int v = *p++;
      for (int x = 0; v; x++, v >>= 1) {
        if (v & 1)
          ((uint32 *)dst)[x] = color;
      }
    }
  } else {
    for (int y = 0; y < 10; y++, dst += pitch * 2) {
      int v = *p++;
      for (int x = 0; v; x++, v >>= 1) {
        if (v & 1) {
          ((uint32 *)dst)[x * 2 + 1] = ((uint32 *)dst)[x * 2] = color;
          ((uint32 *)(dst + pitch))[x * 2 + 1] = ((uint32 *)(dst + pitch))[x * 2] = color;
        }
      }
    }
  }
}


static void RenderNumber(uint8 *dst, size_t pitch, int n, uint8 big) {
  char buf[32], *s;
  int i;
  sprintf(buf, "%d", n);
  for (s = buf, i = 2 * 4; *s; s++, i += 8 * 4)
    RenderDigit(dst + ((pitch + i + 4) << big), pitch, *s - '0', 0x404040, big);
  for (s = buf, i = 2 * 4; *s; s++, i += 8 * 4)
    RenderDigit(dst + (i << big), pitch, *s - '0', 0xffffff, big);
}

static void HandleCommand(uint32 j, bool pressed) {
  static const uint8 kKbdRemap[] = { 4, 5, 6, 7, 2, 3, 8, 0, 9, 1, 10, 11 };
  // Any player's X opens the game menu while a level is paused: SMW does nothing with X there. (X is 9th in a
  // Controls line.)
  bool x_button = j == kKeys_Controls + 8 || j == kKeys_ControlsP2 + 8 || j == kKeys_ControlsP3 + 8 || j == kKeys_ControlsP4 + 8;
  if (pressed && !g_menu.open && SmwLevelPauseState() && x_button) {
    g_menu.open = true;
    ClearInputState();
    return;
  }
  // In the online lobby B leaves, back to where the game was (the player select), and X opens the menu.
  bool b_button = j == kKeys_Controls + 7 || j == kKeys_ControlsP2 + 7 || j == kKeys_ControlsP3 + 7 || j == kKeys_ControlsP4 + 7;
  CoopLobbyInfo lobby;
  if (!g_start.enabled && pressed && !g_menu.open && b_button && g_coop && CoopLobby(g_coop, &lobby)) {
    LeaveMenuCoop();
    return;
  }
  if (pressed && !g_menu.open && x_button && g_coop && CoopLobby(g_coop, &lobby)) {
    GameMenuOpenOnline(&g_menu);
    ClearInputState();
    return;
  }
  // The title's join bar: X joins the game found on the network, with no player select first.
  if (!g_start.enabled && pressed && !g_menu.open && x_button && g_found_name && !g_coop && SmwAtTitleScreens()) {
    ApplyGameMenuAction(kMenuJoin);
    return;
  }
  if (j < kKeys_Controls)
    return;

  if (j <= kKeys_Controls_Last) {
    uint64 m = (uint64)1 << kKbdRemap[j - kKeys_Controls];
    g_input_state = pressed ? (g_input_state | m) : (g_input_state & ~m);
    return;
  }

  if (j <= kKeys_ControlsP2_Last) {
    uint64 m = (uint64)0x1000 << kKbdRemap[j - kKeys_ControlsP2];
    g_input_state = pressed ? (g_input_state | m) : (g_input_state & ~m);
    return;
  }

  if (j >= kKeys_ControlsP3 && j <= kKeys_ControlsP4_Last) {
    int p = j <= kKeys_ControlsP3_Last ? 2 : 3;
    uint64 m = (uint64)1 << (12 * p + kKbdRemap[j - (p == 2 ? kKeys_ControlsP3 : kKeys_ControlsP4)]);
    g_input_state = pressed ? (g_input_state | m) : (g_input_state & ~m);
    return;
  }

  if (g_coop && j != kKeys_Fullscreen && j != kKeys_WindowBigger &&
      j != kKeys_WindowSmaller && j != kKeys_DisplayPerf &&
      j != kKeys_VolumeUp && j != kKeys_VolumeDown)
    return;

  if (j == kKeys_Turbo) {
    g_turbo = pressed;
    return;
  }

  if (!pressed)
    return;
  if (j <= kKeys_Load_Last) {
    RtlSaveLoad(kSaveLoad_Load, j - kKeys_Load);
  } else if (j <= kKeys_Save_Last) {
    RtlSaveLoad(kSaveLoad_Save, j - kKeys_Save);
  } else if (j <= kKeys_Replay_Last) {
    RtlSaveLoad(kSaveLoad_Replay, j - kKeys_Replay);
  } else if (j <= kKeys_LoadRef_Last) {
    RtlSaveLoad(kSaveLoad_Load, 256 + j - kKeys_LoadRef);
  } else if (j <= kKeys_ReplayRef_Last) {
    RtlSaveLoad(kSaveLoad_Replay, 256 + j - kKeys_ReplayRef);
  } else {
    switch (j) {
    case kKeys_CheatLife: RtlCheat('w'); break;
    case kKeys_CheatJump: RtlCheat('q'); break;
    case kKeys_ToggleWhichFrame:
      if (RtlUsesOnlyNativeFrames())
        break;
      g_other_image = !g_other_image;
      printf("Image=%d\n", g_other_image);
      break;
    case kKeys_ClearKeyLog: RtlClearKeyLog(); break;
    case kKeys_StopReplay: RtlStopReplay(); break;
    case kKeys_Fullscreen:
      g_win_flags ^= SDL_WINDOW_FULLSCREEN_DESKTOP;
      SDL_SetWindowFullscreen(g_window, g_win_flags & SDL_WINDOW_FULLSCREEN_DESKTOP);
      g_cursor = !g_cursor;
      SDL_ShowCursor(g_cursor);
      break;
    case kKeys_Reset:
      RtlReset(1);
      break;
    case kKeys_Pause: g_paused = !g_paused; break;
    case kKeys_PauseDimmed:
      g_paused = !g_paused;
      // SDL_RenderPresent may not be called more than once per frame.
      // Seems to work on Windows still. Temporary measure until it's fixed.
#ifdef _WIN32
      if (g_paused && g_renderer) {
        SDL_SetRenderDrawBlendMode(g_renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 159);
        SDL_RenderFillRect(g_renderer, NULL);
        SDL_RenderPresent(g_renderer);
      }
#endif
      break;
    case kKeys_ReplayTurbo: g_replay_turbo = !g_replay_turbo; break;
    case kKeys_WindowBigger: ChangeWindowScale(1); break;
    case kKeys_WindowSmaller: ChangeWindowScale(-1); break;
    case kKeys_DisplayPerf: g_display_perf ^= 1; break;
    case kKeys_ToggleRenderer:
      g_ppu_render_flags ^= kPpuRenderFlags_NewRenderer; 
      printf("New renderer = %x\n", g_ppu_render_flags & kPpuRenderFlags_NewRenderer);
      g_new_ppu = (g_ppu_render_flags & kPpuRenderFlags_NewRenderer) != 0;
      break;
    case kKeys_VolumeUp:
    case kKeys_VolumeDown: HandleVolumeAdjustment(j == kKeys_VolumeUp ? 1 : -1); break;
    default: assert(0);
    }
  }
}

static void HandleInput(int keyCode, int keyMod, bool pressed) {
  if (g_ow.active && OwCamKey(keyCode, pressed))  // SMW_OW_CAMTUNE=1: live vertical camera keys (debug).
    return;
  if (g_ow.active && OwInputKey(keyCode, keyMod, pressed))
    return;
  if (g_simultaneous_coop && !g_ow.active) {
    // Control is Luigi's jump while Mario uses the keyboard, so it does not modify other keys. The arrows, slash and
    // Control drive Luigi unless the key map gives them to someone.
    int ctrl = keyMod & KMOD_CTRL;
    keyMod &= ~KMOD_CTRL;
    if (!GameMenuKeyCommand(&g_menu, keyCode, (SDL_Keymod)keyMod)) {
      switch (keyCode) {
      case SDLK_LEFT:
        HandleCommand(kKeys_ControlsP2 + 2, pressed);
        return;
      case SDLK_RIGHT:
        HandleCommand(kKeys_ControlsP2 + 3, pressed);
        return;
      case SDLK_UP:
        HandleCommand(kKeys_ControlsP2, pressed);
        return;
      case SDLK_SLASH:
        HandleCommand(kKeys_ControlsP2 + 9, pressed);
        return;
      case SDLK_LCTRL:
      case SDLK_RCTRL: {
        int other = keyCode == SDLK_LCTRL ? KMOD_RCTRL : KMOD_LCTRL;
        HandleCommand(kKeys_ControlsP2 + 7, pressed || (ctrl & other));
        return;
      }
      }
    }
  }
  int j = GameMenuKeyCommand(&g_menu, keyCode, (SDL_Keymod)keyMod);
  if (g_ow.active && j >= kKeys_Controls && j <= kKeys_ControlsP4_Last)
    return;  // The open world has its own keys.
  if (j != 0)
    HandleCommand(j, pressed);
  else if (pressed && keyCode == SDLK_g && !(keyMod & (KMOD_SHIFT | KMOD_CTRL | KMOD_ALT | KMOD_GUI)))
    GameMenuCycleZoom(&g_menu);  // Ticket 092: cycle the open-world zoom (Z is already the B control).
}

static uint32 GetActiveControllers() {
  uint32 ctrl = g_config.has_keyboard_controls;
  for (int i = 0; i < kGameMenuButtons; i++)
    if (g_menu.bindings[i]) {
      ctrl |= 1;
      break;
    }
  ctrl |= g_gamepad[0].joystick_id != -1 ? 1 : 0;
  ctrl |= g_gamepad[1].joystick_id != -1 ? 2 : 0;
  return ctrl << 30;
}

static uint8 PadFamily(SDL_GameControllerType type) {
  switch (type) {
  case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
#if SDL_VERSION_ATLEAST(2, 24, 0)
  case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
  case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
  case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
#endif
    return kPadSwitch;
  case SDL_CONTROLLER_TYPE_PS3:
  case SDL_CONTROLLER_TYPE_PS4: return kPadPs4;
#if SDL_VERSION_ATLEAST(2, 0, 14)
  case SDL_CONTROLLER_TYPE_PS5: return kPadPs5;
#endif
  default: return kPadXbox;
  }
}

static void OpenOneGamepad(int i) {
#ifdef SMW_MOBILE
  if (!TouchPadIsUsable(i))
    return;
#endif
  if (SDL_IsGameController(i)) {
    SDL_GameController *controller = SDL_GameControllerOpen(i);
    if (!controller) {
      fprintf(stderr, "Could not open gamepad %d: %s\n", i, SDL_GetError());
      return;
    }

    uint32 joystick_id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller));
    if (GetGamepadInfo(joystick_id))
      return;

    uint8 scan_order[kMaxLocalPlayers + 1] = { SDL_GameControllerGetPlayerIndex(controller), 0, 1, 2, 3 };

    int found_idx = -1;
    for (int i = 0; i < kMaxLocalPlayers + 1; i++) {
      uint8 j = scan_order[i];
      if (j < kMaxLocalPlayers && g_config.enable_gamepad[j] && g_gamepad[j].joystick_id == -1) {
        found_idx = j;
        break;
      }
    }

    printf("Found controller '%s' assigning to player %d\n", SDL_GameControllerName(controller), found_idx + 1);
    if (found_idx >= 0) {
      GamepadInfo *gi = &g_gamepad[found_idx];
      memset(gi, 0, sizeof(GamepadInfo));
      gi->index = found_idx;
      gi->joystick_id = joystick_id;
      gi->family = PadFamily(SDL_GameControllerGetType(controller));
      if (g_ow.active) OwInputConnect(found_idx);
    }
  }
}

bool GamepadConnected(int player) {
  return g_gamepad[player].joystick_id != -1;
}

int GamepadFamily(int player) {
  static int debug = -2;  // SMW_PAD_FAMILY=0..3: shows another controller's buttons.
  if (debug == -2) {
    const char *env = getenv("SMW_PAD_FAMILY");
    debug = env ? atoi(env) & 3 : -1;
  }
  return debug >= 0 ? debug : g_gamepad[player].family;
}

int GamepadLast(void) { return g_last_gamepad; }

int RemapSdlButton(int button) {
  switch (button) {
  case SDL_CONTROLLER_BUTTON_A: return kGamepadBtn_A;
  case SDL_CONTROLLER_BUTTON_B: return kGamepadBtn_B;
  case SDL_CONTROLLER_BUTTON_X: return kGamepadBtn_X;
  case SDL_CONTROLLER_BUTTON_Y: return kGamepadBtn_Y;
  case SDL_CONTROLLER_BUTTON_BACK: return kGamepadBtn_Back;
  case SDL_CONTROLLER_BUTTON_GUIDE: return kGamepadBtn_Guide;
  case SDL_CONTROLLER_BUTTON_START: return kGamepadBtn_Start;
  case SDL_CONTROLLER_BUTTON_LEFTSTICK: return kGamepadBtn_L3;
  case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return kGamepadBtn_R3;
  case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return kGamepadBtn_L1;
  case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return kGamepadBtn_R1;
  case SDL_CONTROLLER_BUTTON_DPAD_UP: return kGamepadBtn_DpadUp;
  case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return kGamepadBtn_DpadDown;
  case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return kGamepadBtn_DpadLeft;
  case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return kGamepadBtn_DpadRight;
  default: return -1;
  }
}

static void HandleGamepadInput(GamepadInfo *gi, int button, bool pressed) {
  if (!!(gi->modifiers & (1 << button)) == pressed)
    return;
  gi->modifiers ^= 1 << button;
  if (g_ow.active) {
    OwInputPadButton(gi->index, button, pressed);
    return;
  }
  if (pressed)
    gi->last_cmd[button] = GameMenuPadCommand(&g_menu, gi->index, button,
        FindCmdForGamepadButton(button + gi->index * kGamepadBtn_Count, gi->modifiers));
  if (gi->last_cmd[button] != 0)
    HandleCommand(gi->last_cmd[button], pressed);
}

static void HandleVolumeAdjustment(int volume_adjustment) {
#if SYSTEM_VOLUME_MIXER_AVAILABLE
  int current_volume = GetApplicationVolume();
  int new_volume = IntMin(IntMax(0, current_volume + volume_adjustment * 5), 100);
  SetApplicationVolume(new_volume);
  printf("[System Volume]=%i\n", new_volume);
#else
  g_sdl_audio_mixer_volume = IntMin(IntMax(0, g_sdl_audio_mixer_volume + volume_adjustment * (SDL_MIX_MAXVOLUME >> 4)), SDL_MIX_MAXVOLUME);
  printf("[SDL mixer volume]=%i\n", g_sdl_audio_mixer_volume);
#endif
}

// Approximates atan2(y, x) normalized to the [0,4) range
// with a maximum error of 0.1620 degrees
// normalized_atan(x) ~ (b x + x^2) / (1 + 2 b x + x^2)
static float ApproximateAtan2(float y, float x) {
  uint32 sign_mask = 0x80000000;
  float b = 0.596227f;
  // Extract the sign bits
  uint32 ux_s = sign_mask & *(uint32 *)&x;
  uint32 uy_s = sign_mask & *(uint32 *)&y;
  // Determine the quadrant offset
  float q = (float)((~ux_s & uy_s) >> 29 | ux_s >> 30);
  // Calculate the arctangent in the first quadrant
  float bxy_a = b * x * y;
  if (bxy_a < 0.0f) bxy_a = -bxy_a;  // avoid fabs
  float num = bxy_a + y * y;
  float atan_1q = num / (x * x + bxy_a + num + 0.000001f);
  // Translate it to the proper quadrant
  uint32_t uatan_2q = (ux_s ^ uy_s) | *(uint32 *)&atan_1q;
  return q + *(float *)&uatan_2q;
}

static void HandleGamepadAxisInput(GamepadInfo *gi, int axis, Sint16 value) {
  if (axis == SDL_CONTROLLER_AXIS_LEFTX || axis == SDL_CONTROLLER_AXIS_LEFTY) {
    *(axis == SDL_CONTROLLER_AXIS_LEFTX ? &gi->last_axis_x : &gi->last_axis_y) = value;
    int buttons = 0;
    if (gi->last_axis_x * gi->last_axis_x + gi->last_axis_y * gi->last_axis_y >= 10000 * 10000) {
      // in the non deadzone part, divide the circle into eight 45 degree
      // segments rotated by 22.5 degrees that control which direction to move.
      // todo: do this without floats?
      static const uint8 kSegmentToButtons[8] = {
        1 << 4,           // 0 = up
        1 << 4 | 1 << 7,  // 1 = up, right
        1 << 7,           // 2 = right
        1 << 7 | 1 << 5,  // 3 = right, down
        1 << 5,           // 4 = down
        1 << 5 | 1 << 6,  // 5 = down, left
        1 << 6,           // 6 = left
        1 << 6 | 1 << 4,  // 7 = left, up
      };
      uint8 angle = (uint8)(int)(ApproximateAtan2(gi->last_axis_y, gi->last_axis_x) * 64.0f + 0.5f);
      buttons = kSegmentToButtons[(uint8)(angle + 16 + 64) >> 5];
    }
    gi->axis_buttons = buttons;
  } else if ((axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT || axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT)) {
    if (value < 12000 || value >= 16000)  // hysteresis
      HandleGamepadInput(gi, axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? kGamepadBtn_L2 : kGamepadBtn_R2, value >= 12000);
  }
  if (g_ow.active)
    OwInputPadAxis(gi->index, axis, value, gi->axis_buttons);
}

const uint8 *g_asset_ptrs[kNumberOfAssets];
uint32 g_asset_sizes[kNumberOfAssets];

static bool VerifyAssetsFile(const uint8 *data, size_t length) {
  static const char kAssetsSig[] = { kAssets_Sig };
  if (length < 16 + 32 + 32 + 8 + kNumberOfAssets * 4 ||
    memcmp(data, kAssetsSig, 48) != 0 ||
    *(uint32 *)(data + 80) != kNumberOfAssets)
    return false;
  return true;
}

static const char *kAssetFileCandidates[] = {
  "smw_assets.dat",
  "assets/smw_assets.dat"
};

static void LoadAssets() {
  size_t length = 0;
  uint8 *data = NULL;
  for (int i = 0; i < 2 && data == NULL; i++)
    data = ReadWholeFile(kAssetFileCandidates[i], &length);

  if (!data) {
#ifdef BIOME
    Die("Missing smw_assets.dat. Restore the file extracted from your own ROM beside the program or reinstall the app.");
#else
    size_t bps_length, bps_src_length;
    uint8 *bps, *bps_src;

    bps = ReadWholeFile("smw_assets.bps", &bps_length);
    if (!bps)
      Die("Failed to read smw_assets.dat. Please see the README for information about how you get this file.");
    
    bps_src = ReadWholeFile("smw.sfc", &bps_src_length);
    if (!bps_src)
      Die("Missing file: smw.sfc");
    if (bps_src_length != 524288)
      Die("smw.sfc needs to be the unheadered ROM");

    data = ApplyBps(bps_src, bps_src_length, bps, bps_length, &length);
    if (!data)
      Die("Unable to apply smw_assets.bps");
#endif
  }

  if (!VerifyAssetsFile(data, length))
    Die("Mismatching assets file - Please re run 'python assets/restool.py'");
    
  uint32 offset = 88 + kNumberOfAssets * 4 + *(uint32 *)(data + 84);

  for (size_t i = 0; i < kNumberOfAssets; i++) {
    uint32 size = *(uint32 *)(data + 88 + i * 4);
    offset = (offset + 3) & ~3;
    if ((uint64)offset + size > length)
      Die("Assets file corruption");
    g_asset_sizes[i] = size;
    g_asset_ptrs[i] = data + offset;
    offset += size;
  }
}

MemBlk FindInAssetArray(int asset, int idx) {
  return FindIndexInMemblk((MemBlk) { g_asset_ptrs[asset], g_asset_sizes[asset] }, idx);
}

const uint8 *FindPtrInAsset(int asset, uint32 addr) {
  return FindAddrInMemblk((MemBlk){g_asset_ptrs[asset], g_asset_sizes[asset]}, addr);
}

// Go some steps up and find smw.ini
static void SwitchDirectory(void) {
  char buf[4096];
  if (!getcwd(buf, sizeof(buf) - 32))
    return;
  size_t pos = strlen(buf);

  for (int step = 0; pos != 0 && step < 3; step++) {
    memcpy(buf + pos, "/smw.ini", 9);
    FILE *f = fopen(buf, "rb");
    if (f) {
      fclose(f);
      buf[pos] = 0;
      if (step != 0) {
        printf("Found smw.ini in %s\n", buf);
        int err = chdir(buf);
        (void)err;
      }
      return;
    }
    pos--;
    while (pos != 0 && buf[pos] != '/' && buf[pos] != '\\')
      pos--;
  }
}
