#include "smw_rtl.h"
#include "variables.h"
#include "ow_mode.h"
#include "snes/saveload.h"
#include <stdlib.h>
#include <string.h>

// Each player owns a copy of the RAM bytes below. The first player's copy is
// the live RAM; another player is run by swapping its copy in and back out.
// Shared state (lives, coins, score, item box, overworld, level and camera
// variables, sprites) is deliberately left out. Each player's own Yoshi state is owned. Bytes:
//   0x15-0x19      controller bytes, power-up
//   0x71-0x81      state, flags, speeds, on-screen position
//   0x88-0x97      pipe state, collision temporaries, position
//   0xD1-0xD4      previous-frame position
//   0x13DA-0x13F0  sub-pixels, pose, animation, wall run, P-meter, slide, cape hitbox
//   0x13F3,0x13F9-0x13FA,0x13FF  P-balloon, layer priority, water jump, facing
//   0x1407-0x140D  cape flight, spin jump
//   0x1419         in-pipe flag
//   0x1470-0x1471  carrying, standing on a sprite
//   0x148F-0x1490  carrying, star timer
//   0x1492         victory pose timer
//   0x1496-0x14A6  the player timers ticked by the level loop (hurt, pose displays, ...)
//   0xDC1,0x13C7   Yoshi carried to the next level, its color
//   0x1410,0x141E  Yoshi's wings
//   0x185C,0x1878,0x187A,0x188B,0x1891  object interaction, net door, riding, P-balloon
//   0x18AC-0x18B3,0x18D6,0x18DA,0x18DC,0x18DE-0x18DF,0x18E2,0x18E7,0x191C  swallow, tongue, egg, Yoshi's slot
//   0x18BD-0x18BE,0x18C2,0x18D2-0x18D3   stun, climb on air, Lakitu cloud, star kills
typedef struct CtxRange {
  uint16 addr, size;
} CtxRange;

static const CtxRange kCtxRanges[] = {
  {0x15, 5}, {0x71, 17}, {0x88, 16}, {0xD1, 4}, {0xDC1, 1},
  {0x13C7, 1}, {0x13DA, 23}, {0x13F3, 1}, {0x13F9, 2}, {0x13FF, 1},
  {0x1407, 7}, {0x1410, 1}, {0x1419, 1}, {0x141E, 1}, {0x1470, 2}, {0x148F, 2}, {0x1492, 1}, {0x1496, 17},
  {0x185C, 1}, {0x1878, 1}, {0x187A, 1}, {0x188B, 1}, {0x1891, 1},
  {0x18AC, 8}, {0x18D6, 1}, {0x18DA, 1}, {0x18DC, 1}, {0x18DE, 2}, {0x18E2, 1}, {0x18E7, 1}, {0x191C, 1},
  {0x18BD, 2}, {0x18C2, 1}, {0x18D2, 2},
};

enum { kCtxRamSize = 0x2000 };

// Images keep the RAM layout, so a variable is found at the same offset.
static uint8 g_ctx_ram[kSmwMaxPlayers][kCtxRamSize];
static int g_loaded_player;

void SmwPlayerCtxStore(int p) {
  for (size_t i = 0; i < countof(kCtxRanges); i++)
    memcpy(g_ctx_ram[p] + kCtxRanges[i].addr, g_ram + kCtxRanges[i].addr, kCtxRanges[i].size);
}

void SmwPlayerCtxLoad(int p) {
  for (size_t i = 0; i < countof(kCtxRanges); i++)
    memcpy(g_ram + kCtxRanges[i].addr, g_ctx_ram[p] + kCtxRanges[i].addr, kCtxRanges[i].size);
  g_loaded_player = p;
}

void SmwPlayerCtxClear(int p) {
  for (size_t i = 0; i < countof(kCtxRanges); i++)
    memset(g_ctx_ram[p] + kCtxRanges[i].addr, 0, kCtxRanges[i].size);
}

uint8 *SmwPlayerCtxByte(int p, const void *ram_var) {
  size_t offset = (const uint8 *)ram_var - g_ram;
  assert(offset < kCtxRamSize);
  return (p == g_loaded_player ? g_ram : g_ctx_ram[p]) + offset;
}

int SmwPlayerCtxLoaded(void) {
  return g_loaded_player;
}

void SmwPlayerCtxSaveLoad(SaveLoadInfo *sli) {
  // The campaign has four players at most: its saved games keep their layout.
  if (!g_ow.active) memset(g_ctx_ram[4], 0, sizeof(g_ctx_ram) - 4 * kCtxRamSize);
  sli->func(sli, g_ctx_ram, g_ow.active ? sizeof(g_ctx_ram) : 4 * kCtxRamSize);
  sli->func(sli, &g_loaded_player, sizeof(g_loaded_player));
}

// Debug aid for comparing against the original game: scramble the first
// player's bytes and load them back, which must change nothing.
void SmwPlayerCtxSelfTest(void) {
  static int enabled = -1;
  if (enabled < 0) {
    const char *env = getenv("SMW_PLAYER_CTX_SELFTEST");
    enabled = env && env[0] == '1';
  }
  if (!enabled)
    return;
  SmwPlayerCtxStore(0);
  for (size_t i = 0; i < countof(kCtxRanges); i++)
    memset(g_ram + kCtxRanges[i].addr, 0xA5, kCtxRanges[i].size);
  SmwPlayerCtxLoad(0);
}

// Zones: exchange two players' images, and copy one in or out. Callers store the loaded
// player first and load it again after.
void SmwPlayerCtxSwap(int a, int b) {
  uint8 t[kCtxRamSize];
  memcpy(t, g_ctx_ram[a], kCtxRamSize);
  memcpy(g_ctx_ram[a], g_ctx_ram[b], kCtxRamSize);
  memcpy(g_ctx_ram[b], t, kCtxRamSize);
}

void SmwPlayerCtxGet(int p, uint8 *dst) { memcpy(dst, g_ctx_ram[p], kCtxRamSize); }
void SmwPlayerCtxPut(int p, const uint8 *src) { memcpy(g_ctx_ram[p], src, kCtxRamSize); }
