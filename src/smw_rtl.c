#include "smw_rtl.h"
#include "variables.h"
#include <time.h>
#include "common_cpu_infra.h"
#include "consts.h"
#include "snes/snes.h"
#include "src/funcs.h"

const uint8 *ptr_layer1_data;
const uint8 *ptr_layer2_data;
uint8 ptr_layer2_is_bg;

uint8 *ptr_lo_map16_data;
uint8 *ptr_lo_map16_data_bak;

bool g_lunar_magic;


void AddSprXPos(uint8 k, uint16 x) {
  AddHiLo(&spr_xpos_hi[k], &spr_xpos_lo[k], x);
}

void AddSprYPos(uint8 k, uint16 y) {
  AddHiLo(&spr_ypos_hi[k], &spr_ypos_lo[k], y);
}

void AddSprXYPos(uint8 k, uint16 x, uint16 y) {
  AddHiLo(&spr_xpos_hi[k], &spr_xpos_lo[k], x);
  AddHiLo(&spr_ypos_hi[k], &spr_ypos_lo[k], y);
}

uint16 GetSprXPos(uint8 k) {
  return PAIR16(spr_xpos_hi[k], spr_xpos_lo[k]);
}

uint16 GetSprYPos(uint8 k) {
  return PAIR16(spr_ypos_hi[k], spr_ypos_lo[k]);
}

void SetSprXPos(uint8 k, uint16 x) {
  spr_xpos_hi[k] = x >> 8;
  spr_xpos_lo[k] = x;
}

void SetSprYPos(uint8 k, uint16 y) {
  spr_ypos_hi[k] = y >> 8;
  spr_ypos_lo[k] = y;
}

void SetSprXYPos(uint8 k, uint16 x, uint16 y) {
  SetHiLo(&spr_xpos_hi[k], &spr_xpos_lo[k], x);
  SetHiLo(&spr_ypos_hi[k], &spr_ypos_lo[k], y);
}

void SmwSavePlaythroughSnapshot() {
  char buf[128];
  snprintf(buf, sizeof(buf), "playthrough/%d_%d_%d.sav", ow_level_number_lo, misc_exit_level_action, (int)time(NULL));
  RtlSaveSnapshot(buf, false);
}

void UploadOAMBuffer() {  // 008449
  memcpy(g_ppu->oam, g_ram + 0x200, 0x220);
  RtlPpuWrite(OAMADDH, 0x80);
  RtlPpuWrite(OAMADDL, mirror_oamaddress_lo);
}


bool SmwUsesWideSpriteRange(void) {
  return RtlUsesOnlyNativeFrames() && !g_debug_flag && !g_lunar_magic &&
         misc_game_mode == 0x14 && !(misc_level_layout_flags & 1) &&
         (mirror_bgmode_and_tile_size_setting & 7) == 1;
}

bool SmwLevelSpriteInWideRange(uint8 sprite_id, int spawn_x) {
  if (sprite_id == kSmwChainedPlatform) {
    return spawn_x + kSmwChainedPlatformRightReach > -kSmwWideSpriteMargin &&
           spawn_x - kSmwChainedPlatformLeftReach < kPpuXPixels + kSmwWideSpriteMargin;
  }
  return spawn_x >= -kSmwWideSpriteMargin && spawn_x < kPpuXPixels + kSmwWideSpriteMargin;
}

bool SmwSpriteInWideRange(uint8 sprite_slot) {
  uint8 sprite_id = spr_spriteid[sprite_slot];
  int x = (int16)(GetSprXPos(sprite_slot) - mirror_current_layer1_xpos);
  if (sprite_id == kSmwChainedPlatform)
    x -= kSmwChainedPlatformInitXOffset;
  return SmwLevelSpriteInWideRange(sprite_id, x) && SmwUsesWideSpriteRange();
}

static uint16 SmwReadForegroundBlock(const uint16 *layout, int x, int y) {
  int offset = layout[x >> 8] + (y & ~15) + ((x >> 4) & 15);
  return g_ram[offset] | g_ram[offset + 0x10000] << 8;
}

static bool SmwContinuesAtLevelEdge(const uint16 *layout, int x, int y, int inward, uint16 block) {
  if (block == 0x13d || block == 0x13e) {
    // A horizontal pipe shaft reaches the edge only when both rows continue there.
    int other_y = y + (block == 0x13d ? 16 : -16);
    uint16 other_block = block == 0x13d ? 0x13e : 0x13d;
    if (other_y < 0 || other_y >= 0x1b0 ||
        SmwReadForegroundBlock(layout, x, other_y) != other_block ||
        SmwReadForegroundBlock(layout, inward, other_y) != other_block)
      return false;
  } else if (block != 0x100 && block != 0x03f) {
    return false;
  }
  return SmwReadForegroundBlock(layout, inward, y) == block;
}

static uint16 SmwCastleEntranceEdgeBlock(int x, int y, uint16 block) {
  // The scene ends through the wall just past the door. Extend its masonry,
  // using the phase of the last stone when the row ends partway through it.
  if (x >= kPpuXPixels && block >= 0x73 && block <= 0x81) {
    int delta = (x - kPpuXPixels) / 16;
    if (block <= 0x7b) {
      int stone = block - 0x73;
      return 0x73 + (stone / 3) * 3 + (stone + 1 + delta) % 3;
    }
    return 0x73 + ((y / 16) % 3) * 3 + delta % 3;
  }
  // The grass along the base of this entrance is one continuous Map16 strip.
  return block == 0x109 ? block : 0;
}

static bool SmwWideForegroundTile(int screen_x, int scroll, int y, uint16 *tile) {
  // Resolve the PPU's wrapped horizontal scroll against the level camera.
  int camera_x = (int16)mirror_current_layer1_xpos;
  int world_x = camera_x + ((scroll - camera_x + 256) & 511) - 256 + screen_x;
  y &= 511;
  int world_width = misc_screens_in_lvl * 256;
  if (!world_width || y >= 0x1b0)
    return false;

  const uint16 *layout = GetLayerLayoutPtr(0, misc_level_mode_setting);
  int sample_x = IntMax(0, IntMin(world_x, world_width - 1));
  uint16 block = SmwReadForegroundBlock(layout, sample_x, y);
  if (sample_x != world_x) {
    int inward = sample_x == 0 ? 16 : sample_x - 16;
    bool castle_entrance = world_width == kPpuXPixels && misc_level_mode_setting == 14 &&
                           misc_level_tileset_setting == 1 && !counter_sublevels_entered &&
                           !flag_disable_no_yoshi_intro;
    uint16 entrance_block = castle_entrance ? SmwCastleEntranceEdgeBlock(world_x, y, block) : 0;
    if (entrance_block)
      block = entrance_block;
    else if (!SmwContinuesAtLevelEdge(layout, sample_x, y, inward, block))
      return false;
  }
  const uint16 *tiles;
  if (block >= 307 && block < 315) {
    // Pipe graphics are selected per world column when the game uploads tiles.
    int column = (world_x >> 8) & 3;
    uint16 address = kCalculateRowOrColumnOfTilemapToUpdate_PipeMap16Ptrs[column] + (block - 307) * 8;
    tiles = GetMap16RomAddr(misc_level_tileset_setting < 16 ? 13 : 5, address);
  } else {
    tiles = Lm_GetMap16RomAddr(block);
  }
  *tile = tiles[((world_x & 8) >> 2) | ((y & 8) >> 3)];
  return true;
}

static void SmwConfigureWideLayers(Ppu *ppu) {
  // Presentation only. Camera tracking and sprite activation use the same rules on both peers.
  memset(ppu->wideLeft, 0, sizeof(ppu->wideLeft));
  memset(ppu->wideRight, 0, sizeof(ppu->wideRight));
  bool in_level = misc_game_mode >= 0x13 && misc_game_mode <= 0x15;
  ppu->drawStatusBar = in_level;
  ppu->overworldBackdrop = !g_lunar_magic && misc_game_mode >= 0x0d && misc_game_mode <= 0x0f;
  ppu->wideForegroundTile = NULL;
  ppu->wideCandleFlames = false;
  if (!ppu->extraLeftRight || !in_level)
    return;

  // Cluster flames are four periodic sprites anchored to the background artwork.
  ppu->wideCandleFlames = !g_lunar_magic && flag_run_cluster_sprites &&
                          cluster_spr_spriteid[0] == 5 && cluster_spr_spriteid[1] == 5 &&
                          cluster_spr_spriteid[2] == 5 && cluster_spr_spriteid[3] == 5;

  int world_width = misc_screens_in_lvl * 256;
  if (!g_lunar_magic && !(misc_level_layout_flags & 1) &&
      (mirror_bgmode_and_tile_size_setting & 0x17) == 1 &&
      GetLayerLayoutPtr(0, misc_level_mode_setting)) {
    int camera_x = (int16)mirror_current_layer1_xpos;
    int left = IntMin(ppu->extraLeftRight, IntMax(camera_x, 0));
    int right = IntMin(ppu->extraLeftRight, IntMax(world_width - camera_x - kPpuXPixels, 0));
    // The rolling VRAM tilemap can wrap into unrelated columns at ultrawide edges.
    ppu->wideForegroundTile = SmwWideForegroundTile;
    ppu->wideLeft[0] = ppu->wideRight[0] = ppu->extraLeftRight;
    ppu->wideLeft[4] = left;
    ppu->wideRight[4] = right;
  }
  switch (misc_level_mode_setting) {
  case 0: case 10: case 12: case 13: case 14: case 17: case 30:
    // These modes load a background picture for layer 2, rather than level objects.
    ppu->wideLeft[1] = ppu->wideRight[1] = ppu->extraLeftRight;
    break;
  default:
    if (!g_lunar_magic && !(misc_level_layout_flags & 3) &&
        (mirror_bgmode_and_tile_size_setting & 7) == 1) {
      // Keep layer 2 objects inside the native tile upload range.
      int streamed = IntMin(ppu->extraLeftRight, 112);
      int camera_x = (int16)mirror_current_layer2_xpos;
      ppu->wideLeft[1] = IntMin(streamed, IntMax(camera_x, 0));
      ppu->wideRight[1] = IntMin(streamed, IntMax(world_width - camera_x - kPpuXPixels, 0));
    }
    break;
  }
}

void SmwDrawPpuFrame(void) {
  SmwConfigureWideLayers(g_ppu);
  SimpleHdma hdma_chans[3];

  Dma *dma = g_dma;

  dma_startDma(dma, mirror_hdmaenable, true);

  SimpleHdma_Init(&hdma_chans[0], &dma->channel[5]);
  SimpleHdma_Init(&hdma_chans[1], &dma->channel[6]);
  SimpleHdma_Init(&hdma_chans[2], &dma->channel[7]);

  int trigger = g_snes->vIrqEnabled ? g_snes->vTimer + 1 : -1;
  bool wide_level = g_ppu->extraLeftRight && g_ppu->drawStatusBar && !g_lunar_magic;
  bool wide_tide = wide_level && flag_layer3_tide_level;
  bool wide_smasher = wide_level && misc_level_tileset_setting == 1 && misc_level_layer3_settings == 2;
  for (int i = 0; i <= 224; i++) {
    if (wide_tide) {
      // The HUD uses Layer 3 with scroll zero. The level IRQ switches to the tide,
      // which has bit 8 set in its horizontal scroll and repeats across both tilemap pages.
      int extra = g_ppu->hScroll[2] & 0x100 ? g_ppu->extraLeftRight : 0;
      g_ppu->wideLeft[2] = g_ppu->wideRight[2] = extra;
    } else if (wide_smasher) {
      int scroll = (int16)mirror_layer3_xpos;
      int tile_y = (i + g_ppu->vScroll[2]) & 511;
      // The slab occupies one tilemap page. Sample through its edge without
      // wrapping the slab back into view or sampling the HUD rows.
      int extra = i > 36 && scroll != 256 && tile_y >= 40 && tile_y < 192 ? g_ppu->extraLeftRight : 0;
      g_ppu->wideLeft[2] = IntMin(extra, IntMax(scroll, 0));
      g_ppu->wideRight[2] = IntMin(extra, IntMax(-scroll, 0));
    }
    ppu_runLine(g_ppu, i);
    SimpleHdma_DoLine(&hdma_chans[0]);
    SimpleHdma_DoLine(&hdma_chans[1]);
    SimpleHdma_DoLine(&hdma_chans[2]);
    //    dma_doHdma(snes->dma);
    if (i == trigger) {
      SmwVectorIRQ();
      trigger = g_snes->vIrqEnabled ? g_snes->vTimer + 1 : -1;
    }
  }
}

void SmwRunOneFrameOfGame(void) {
  if (g_ppu->extraLeftRight)
    PpuResetWideSpritePositions(g_ppu);
  if (*(uint16 *)reset_sprites_y_function_in_ram == 0)
    SmwVectorReset();
  SmwRunOneFrameOfGame_Internal();
  SmwVectorNMI();
}


void LoadStripeImage_UploadToVRAM(const uint8 *pp) {  // 00871e
  while (1) {
    if ((*pp & 0x80) != 0)
      break;
    uint16 vram_addr = pp[0] << 8 | pp[1];
    if (g_lunar_magic)
      vram_addr = LmHook_LoadStripeImage(vram_addr);

    uint8 vmain = __CFSHL__(pp[2], 1);
    uint8 fixed_addr = (uint8)(pp[2] & 0x40) >> 3;
    uint16 num = (swap16(WORD(pp[2])) & 0x3FFF) + 1;
    pp += 4;

    if (fixed_addr) {
      if (vram_addr != 0xffff) {
        uint16 *dst = g_ppu->vram + vram_addr;
        uint16 src_data = WORD(*pp);
        int ctr = (num + 1) >> 1;
        if (vmain) {
          for (int i = 0; i < ctr; i++)
            dst[i * 32] = src_data;
        } else {
          // uhm...?
          uint8 *dst_b = (uint8 *)dst;
          for (int i = 0; i < num; i++)
            dst_b[i + ((i & 1) << 1)] = src_data;
          for (int i = 0; i < num; i += 2)
            dst_b[i + 1] = src_data >> 8;
        }
      }
      pp += 2;
    } else {
      if (vram_addr != 0xffff) {
        uint16 *dst = g_ppu->vram + vram_addr;
        uint16 *src = (uint16 *)pp;
        if (vmain) {
          for (int i = 0; i < (num >> 1); i++)
            dst[i * 32] = src[i];
        } else {
          for (int i = 0; i < (num >> 1); i++)
            dst[i] = src[i];
        }
      }
      pp += num;
    }
  }
}

