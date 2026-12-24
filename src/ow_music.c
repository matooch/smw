#include "ow_music.h"
#include "ow_aim.h"
#include "ow_biome.h"
#include "ow_clock.h"
#include "ow_fort.h"
#include "ow_mode.h"
#include "ow_scene.h"
#include "ow_zones.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common_rtl.h"
#include "smw_rtl.h"
#include "smw_spc_player.h"
#include "variables.h"
#include "assets/smw_assets.h"

extern bool g_custom_music;

enum {
  // The levels' bank.
  kAthletic = 1, kOverworld, kUnderwater, kUnderground = 6, kGhostHouse, kCastle,
  kFirstJingle,  // Death; the ones after it are one-shots, or go with a timer.
  kStar = 13, kPSwitch,
  // The map's.
  kDonutPlains = kOwSongMap + 2, kYoshisIsland, kVanillaDome, kStarWorld, kForestOfIllusion, kValleyOfBowser, kSpecialWorld = kOwSongMap + 9,
};

int OwMusicSong(int style, int biome, int fort, int night) {
  static const uint16_t surface[kStyleCount][2] = {
    [kStyleMeadow] = {kOverworld, kStarWorld}, [kStyleDesert] = {kSpecialWorld, kStarWorld}, [kStyleSnow] = {kSpecialWorld, kStarWorld},
    [kStyleForest] = {kYoshisIsland, kForestOfIllusion}, [kStyleSky] = {kAthletic, kStarWorld},
    [kStyleNight] = {kForestOfIllusion, kStarWorld}, [kStyleKingdom] = {kDonutPlains, kStarWorld},
  };
  static const uint16_t under[kBiomeIdCount] = {
    [kBiomeIdUpperCaverns] = kUnderground, [kBiomeIdDeepCaverns] = kVanillaDome, [kBiomeIdLavaLayer] = kValleyOfBowser,
    [kBiomeIdFloodedMaze] = kUnderwater, [kBiomeIdLavaCave] = kValleyOfBowser, [kBiomeIdGhostCellar] = kGhostHouse,
    [kBiomeIdCastleRuins] = kCastle, [kBiomeIdMushroomGrotto] = kVanillaDome, [kBiomeIdRootHollow] = kForestOfIllusion,
  };
  if (fort) return fort == kFortCastle + 1 ? kValleyOfBowser : fort > kFortCastle + 1 ? kGhostHouse : kCastle;
  if (biome >= 0) return under[biome] ? under[biome] : kUnderground;
  return surface[style][night != 0];
}

enum { kSettle = 90, kFade = 130, kPulse = 4, kPatience = 90 };
static struct {
  bool map;            // Which bank is loaded.
  bool jingle, heard;  // What plays was asked for by the game; it has begun.
  int song, next, settle, fade, pulse, wait;
} M;

void OwMusicReset(void) { memset(&M, 0, sizeof(M)); }

static void Start(int song) {
  bool map = song & kOwSongMap;
  if (map != M.map) RtlApuUpload(map ? kSpcOverworldMusicBank : kSpcLevelMusicBank);
  M.map = map;
  M.song = song;
  M.fade = M.wait = 0;
  M.heard = false;
  M.pulse = kPulse;
  if (getenv("SMW_OW_LOG")) printf("ow music f%u song %d of the %s\n", g_ow.clock, song & 255, map ? "map" : "levels"), fflush(stdout);
}

static int Here(void) {
  int s = 0;
  for (int i = 0; i < OwZoneSlots(); i++)
    if (OwZonePlayer(i) == OwZoneLocalPlayer()) s = i;
  int player = OwZonePlayer(s), cx, cy;
  OwAimAnchor((int16)*(uint16 *)SmwPlayerCtxByte(s, &player_xpos), (int16)*(uint16 *)SmwPlayerCtxByte(s, &player_ypos), &cx, &cy);
  int x = g_ow.window_x0 + cx, y = g_ow.window_y0 + cy, ground = OwSurface2(g_ow.seed, x);
  int biome = y > ground + 6 ? OwBiomeAt(g_ow.seed, x, y, ground) : -1;
  return OwMusicSong(OwStyleOf(g_ow.seed, x), biome, g_ow.forts.man[player].fort, OwIsNight(g_ow.clock));
}

void OwMusicStep(uint8_t *port) {
  if (!g_use_my_apu_code || g_custom_music) return;
  int asked = *port, now = g_spc_player->port_to_snes[2];
  *port = 0;
  if (asked && asked < 0x80 && (g_ow.arena || asked >= kFirstJingle)) {
    Start(asked);
    M.jingle = true;
  } else if (M.jingle) {
    M.heard |= now == M.song;
    bool over = M.song < kFirstJingle || M.song == kStar ? !timer_star_power : M.song == kPSwitch ? !(timer_blue_pswitch | timer_silver_pswitch) : M.heard && !now;
    if (g_ow.arena) *port = asked;  // A boss room fades its own.
    else if (over || M.wait++ > 60 * 20) M.jingle = false, M.song = 0;
  } else if (misc_game_mode == 20 && !g_ow.arena) {
    int here = Here();
    M.settle = here == M.next ? M.settle + 1 : 0;
    M.next = here;
    if (M.fade) {
      if (!--M.fade) Start(here);
      else return;
    } else if (!M.song) {
      Start(here);
    } else if (here != M.song && M.settle > kSettle) {
      M.fade = kFade;
      *port = 0x80;
      return;
    } else if (now != M.song % kOwSongMap && ++M.wait > kPatience) {
      Start(M.song);  // It got lost on the way.
    }
  }
  if (M.pulse) M.pulse--, *port = M.song & 255;
}
