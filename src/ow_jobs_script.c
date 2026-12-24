// SMW_OW_SCRIPT=223 to 239: a town at work (ticket 191). Three houses stand east of a banner, each with someone in it who is a close
// friend, or as good as SMW_OW_BOND=points; west of it are a chest and a field. Each play is a list of steps, one per player with /
// between them, and SMW_OW_PLAY gives another. A step is a letter and up to two numbers, columns counted from the start:
//   g walk to that column   s hotbar slot   p use what is at that column and row (0: the ground's top row, up is less)
//   h the same, held until released by the next step, for n in the third number * 10 frames   b break there, held likewise   a aim there
//   v walk to that resident and talk   t talk on   c click that cell   u d l r one press that way   j jump, which confirms   x spin, which closes
//   w wait n*10 frames   W wait until that hundredth of the day   i inventory   L log the town
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common_rtl.h"
#include "ow_aim.h"
#include "ow_folk_game.h"
#include "ow_house.h"
#include "ow_items.h"
#include "ow_jobs_game.h"
#include "ow_zones.h"
#include "smw_rtl.h"
#include "variables.h"

enum { kJump = 1, kUp = 0x10, kDown = 0x20, kLeft = 0x40, kRight = 0x80, kSpin = 0x100 };

static const char *const kPlays[17] = {
  // 223: the gatherer and the farmer get their jobs, the banner is read, the chest looked at. SMW_OW_CLOCK_JUMP passes the days.
  [0] = "w15 v0 t t t c1 w5 x v1 t t t c2 w5 x g2 p3,-1 w20 x L w60 L g-9 p-10,-1 w20 x v1 w20 t w10 x L",
  // 224: a crafter who makes planks, and a guard: later the night, for SMW_OW_CONSOLE="1700:spawn goomba".
  [1] = "w15 v0 t t t c3 w5 c4 w5 x v1 t t t c4 w5 x L g8 w60 L w60 L w60 L",
  // 225: marks the first house, calls it HOME, places it in the west and builds part of it by hand.
  [2] = "w10 s2 g4 p5,-2 c1 p6,-4 p12,0 c1 w5 L g-27 p-28,-2 c1 c1 w10 p-32,0 w10 s3 g-28 h-29,-1,2 h-29,-2,2 h-30,-1,2 h-29,-3,2 b-29,0,8 h-29,0,2 w20 L s2 p-31,-1 w40 L",
  // 226: a cottage of the ready-made ones in the west, and the third resident to build it. SMW_OW_CLOCK_JUMP passes the days.
  [3] = "w10 s2 g-27 p-28,-2 c5 p-32,0 w10 L s1 g8 v2 t t t c5 w5 x w30 g-24 w60 L w60 L w60 L w60 L w60 L",
};

void OwWorkBoot(int script) {
  int x0 = g_ow.spawn_x, floor = g_ow.window_y0 + 16;
  OwStoreSet(&g_ow.edits, x0 + 3, floor - 1, kMatBanner);
  OwTownAdd(&g_ow.towns, x0 + 3, floor - 1, 0);
  OwTownSite *s = &g_ow.towns.site[0];
  int32_t left = s->x - kTownReach;
  for (int h = 0; h < 3; h++) {
    OwResident *r = &s->home[h];
    OwRoom room;
    for (int j = 1; j <= 2; j++) OwStoreSet(&g_ow.edits, x0 + 12 + 9 * h, floor - j, kOwDoor);  // The street goes through.
    OwHouseCheck(&g_ow.edits, g_ow.seed, x0 + 7 + 9 * h, floor - 1, &room);
    *r = (OwResident){.from = left, .bed_x = room.bed_x, .bed_y = room.bed_y, .door_x = room.door_x, .floor = room.floor, .gen = ++s->arrivals, .state = kHomeLived, .home = h, .count = kTownHomes};
    OwTownWalk(&g_ow.edits, g_ow.seed, r);
    for (int p = 0; p < 4; p++) OwFolkWarm(OwFolkGet(&g_ow.folks, left, h), p, getenv("SMW_OW_BOND") ? atoi(getenv("SMW_OW_BOND")) : 75);
  }
  OwStoreSet(&g_ow.edits, x0 - 10, floor - 1, kOwChest);
  OwChestPlace(&g_ow.chests.table, x0 - 10, floor - 1);
  OwChest *c = &g_ow.chests.table.entries[g_ow.chests.table.used - 1];
  c->item[0] = 110, c->count[0] = 5;
  if (script > 223) c->item[1] = 23, c->count[1] = 9;
  static const uint8_t goods[][2] = {{kMatPlank, 40}, {54, 40}, {kMatDoor, 2}, {kOwTorch, 1}, {kMatBed, 1}};
  for (int i = 0; script > 225 && i < 5; i++) c->item[2 + i] = goods[i][0], c->count[2 + i] = goods[i][1];
  for (int i = 0; i < 12; i++) {  // Four ripe, four dry, four bare.
    int x = x0 - 24 + i;
    OwStoreSet(&g_ow.edits, x, floor, kMatDirt);
    g_ow.farm.plots[i] = (OwPlot){.x = x, .y = floor, .seed = i < 8 ? 110 : 0, .flags = i < 4 ? kTilled | kWet | kCompost : kTilled};
  }
  for (int p = 0; p < 4; p++) g_ow.inv[p] = (OwInv){.item = {kOwItemHammer}, .count = {1}};
  for (int p = 0; script > 224 && p < 4; p++) {
    static const uint8_t pack[][2] = {{kOwItemHammer, 1}, {kOwItemBlueprint, 1}, {kOwItemCopperPick, 1}, {kMatPlank, 60}, {54, 60}, {kMatDoor, 4}, {kOwTorch, 4}, {kMatBed, 1}, {kMatBench, 1}};
    for (int i = 0; i < 9; i++) g_ow.inv[p].item[i] = pack[i][0], g_ow.inv[p].count[i] = pack[i][1];
  }
  for (int x = x0 - 36; script > 224 && x <= x0 - 28; x++)  // The ground as it grew.
    for (int y = floor; y < floor + 6; y++) OwStoreSet(&g_ow.edits, x, y, kOwNoEdit);
  g_ow.clock = IntMax(g_ow.clock, kOwDayFrames / 100 * 3);
  if (getenv("SMW_OW_CLOCK")) g_ow.clock = atoi(getenv("SMW_OW_CLOCK"));
  g_ow.jobs.tick = g_ow.clock / kJobTick;
}

static void LogTown(int me) {
  printf("ow work f%u p%d day %u phase %d raid %d edits %u:", g_ow.clock, me, g_ow.clock / kOwDayFrames, OwDayPhase(g_ow.clock), g_ow.towns.count ? g_ow.towns.site[0].news : -1, (unsigned)g_ow.edits.count);
  for (int i = 0; i < kJobMax; i++) {
    const OwJob *j = &g_ow.jobs.job[i];
    char stop[32];
    OwJobStopText(stop, sizeof(stop), j);
    if (j->job) printf(" [%d %s %s]", j->home, OwJobName(j->job), stop);
  }
  for (uint32_t k = 0; k < g_ow.chests.table.used; k++) {
    const OwChest *c = &g_ow.chests.table.entries[k];
    printf(" chest %d:", c->x - g_ow.spawn_x);
    for (int i = 0; i < kChestSlots; i++) if (c->count[i]) printf(" %dx%s", c->count[i], OwItem(c->item[i])->name);
  }
  for (int i = 0; i < g_ow.town.count; i++) printf(" | npc %d state %d at %d hp %d", i, g_ow.town.actors[i].state, g_ow.town.left + g_ow.town.actors[i].x / 16 - g_ow.spawn_x, g_ow.town.actors[i].hp);
  int plots[4] = {0};
  for (int i = 0; i < kSiteMax; i++)
    if (g_ow.plans.site[i].plan.w) printf(" | site %d at %d %d to go", i, g_ow.plans.site[i].x - g_ow.spawn_x, OwSiteLeft(&g_ow.plans.site[i], &g_ow.edits, g_ow.seed, NULL));
  for (int i = 0; i < kFarmMax; i++) if (g_ow.farm.plots[i].flags) plots[OwCropStage(&g_ow.farm.plots[i], g_ow.clock)]++;
  printf(" | plots bare %d dry %d growing %d ripe %d\n", plots[0], plots[1], plots[2], plots[3]), fflush(stdout);
}

// Walks to world pixel x and stops there. True when he stands.
static bool Walk(int p, int x, uint32_t *pad) {
  int dx = x - (g_ow.window_x0 * 16 + (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) + 8), speed = (int8)*SmwPlayerCtxByte(p, &player_xspeed);
  int stop = speed * abs(speed) / 512;  // Where he slides to.
  if (abs(dx) <= 3 && !speed) return true;
  if (abs(dx - stop) > 2) *pad |= dx - stop > 0 ? kRight : kLeft;
  if (abs(dx) > 24 && abs(speed) < 6 && snes_frame_counter % 48 < 24) *pad |= kJump;  // Up a step.
  return false;
}

void OwWorkScript(int script, uint32_t *pad, OwPad *aim) {
  static const char *at;
  static unsigned t, tick;
  static char op;
  static int n[3];
  int p = 0, me = OwZoneLocalPlayer();
  while (p < 3 && OwZonePlayer(p) != me) p++;
  *pad = 0;
  if (misc_game_mode != 20) return;
  if (!tick++) {
    at = getenv("SMW_OW_PLAY") ? getenv("SMW_OW_PLAY") : kPlays[script - 223];
    if (me && at) at = strchr(at, '/') ? strchr(at, '/') + 1 : "";
  }
  if (!op) {
    while (at && (*at == ' ' || *at == '_')) at++;  // _ for lists of runs that split at spaces.
    if (!at || !*at || *at == '/') return;
    op = *at++, t = 0;
    n[0] = n[1] = n[2] = 0;
    for (int i = 0; i < 3 && (*at == '-' || (*at >= '0' && *at <= '9')); i++) {
      n[i] = strtol(at, (char **)&at, 10);
      if (*at != ',') break;
      at++;
    }
  }
  t++;
  bool done = false;
  int x = g_ow.window_x0 * 16 + (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) + 8, cx, cy;
  OwAimAnchor((int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos), (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_ypos), &cx, &cy);
  int ground = g_ow.towns.count ? g_ow.towns.site[0].y + 1 : OwSurface2(g_ow.seed, g_ow.spawn_x);
  switch (op) {
  case 'g': done = Walk(p, (g_ow.spawn_x + n[0]) * 16 + 8, pad); break;
  case 's': *pad = n[0] * kPadSlot, done = t > 1; break;
  case 'p': case 'h': case 'b': case 'a':
    OwPadAim(aim, g_ow.spawn_x + n[0] - g_ow.window_x0, ground + n[1] - g_ow.window_y0, cx, cy);
    if (t > 2 && t < (op == 'p' ? 5 : 3 + (unsigned)n[2] * 10)) *pad = op == 'a' ? 0 : op == 'b' ? kPadBreak : kPadPlace;
    done = t > (op == 'p' ? 16 : 10 + (unsigned)n[2] * 10);
    break;
  case 'v':
    done = g_ow.dialogue.player[me].line != 0 || n[0] >= g_ow.town.count;
    if (!done && Walk(p, g_ow.town.left * 16 + g_ow.town.actors[n[0]].x + 8, pad)) *pad = t % 40 < 3 ? kPadPlace : 0;
    break;
  case 't': *pad = t < 3 ? kPadPlace : 0, done = t > 12; break;
  case 'c': aim->cell = n[0], *pad = t < 3 ? kPadBreak : 0, done = t > 12; break;
  case 'u': case 'd': case 'l': case 'r': *pad = t < 3 ? op == 'u' ? kUp : op == 'd' ? kDown : op == 'l' ? kLeft : kRight : 0, done = t > 8; break;
  case 'j': *pad = t < 3 ? kJump : 0, done = t > 12; break;
  case 'x': *pad = t < 3 ? kSpin : 0, done = t > 12; break;
  case 'i': *pad = t < 3 ? kPadInv : 0, done = t > 12; break;
  case 'w': done = t >= n[0] * 10u; break;
  case 'W': done = OwDayPhase(g_ow.clock) == n[0]; break;
  case 'L': LogTown(me), done = true; break;
  default: done = true;
  }
  if (done || (t == 1500 && !strchr("wWhba", op))) {
    if (getenv("SMW_OW_LOG"))
      printf("ow work step f%u p%d %c%d %s at %d line %d \"%.24s\" menu %d\n", g_ow.clock, me, op, n[0], done ? "done" : "STUCK", (x >> 4) - g_ow.spawn_x, g_ow.dialogue.player[me].line,
             OwTalkText(g_ow.dialogue.player[me].line), g_ow.well_menu[me].open ? g_ow.well_menu[me].pipe : -1), fflush(stdout);
    op = 0;
  }
}
