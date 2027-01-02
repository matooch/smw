#include "ow_console.h"
#include "ow_landmark.h"
#include "ow_mode.h"
#include "ow_boss.h"
#include "ow_clock.h"
#include "ow_edit.h"
#include "ow_level.h"
#include "ow_fort.h"
#include "ow_fort_game.h"
#include "ow_folk_game.h"
#include "ow_hp.h"
#include "ow_items.h"
#include "ow_raid.h"
#include "ow_emote.h"
#include "ow_input.h"
#include "ow_say.h"
#include "ow_spawn.h"
#include "ow_complete.h"
#include "ow_village.h"
#include "ow_yoshi.h"
#include "ow_folk_game.h"
#include "ow_zones.h"
#include "ui_canvas.h"
#include "smw_rtl.h"
#include "variables.h"
#include "common_rtl.h"
#include <ctype.h>
#include <stdarg.h>

enum { kLines = 10, kWide = 39, kTyped = 4 + kSayText };
static bool g_open, g_done;  // g_done: the command shows in the world, so the prompt makes way for it.
static char g_line[kLines][kWide + 1], g_input[kTyped], g_queued[kTyped], g_sent[kTyped];
static char g_history[10][kTyped], g_history_line;  // The last 10 lines: Up walks back, Down forward, past the newest the line is empty.
static bool g_t;  // The T that opened the prompt is still to come as a letter.
static const OwOrder *g_order;  // Being run.
static bool g_ordered;          // It has been.
static char g_answer[700];
static uint32_t g_answer_frame;

// TEMPORARY 305 acceptance, removed before the commit.
void OwConsolePromptTest(int online);

bool OwConsoleOpen(void) { return g_open; }
bool OwConsolePending(void) { return g_queued[0] != 0; }

// One answer, in as many rows as it needs.
static void Say(const char *format, ...) {
  char text[600];
  va_list args;
  va_start(args, format);
  vsnprintf(text, sizeof(text), format, args);
  va_end(args);
  if (g_order) {
    size_t n = strlen(g_answer);
    snprintf(g_answer + n, sizeof(g_answer) - n, "%s%s", n ? ". " : "", text);
    return;
  }
  if (getenv("SMW_OW_CONSOLE") || getenv("SMW_OW_TYPE")) printf("ow console f%d: %s\n", snes_frame_counter, text), fflush(stdout);
  for (const char *s = text; *s;) {
    int n = (int)strlen(s);
    if (n > kWide)
      for (n = kWide; n > 1 && s[n] != ' '; n--) {}
    memmove(g_line, g_line[1], sizeof(g_line) - sizeof(g_line[0]));
    snprintf(g_line[kLines - 1], sizeof(g_line[0]), "%.*s", n, s);
    s += n + (s[n] == ' ');
  }
}

// ---- Names. One list: the items by id, then the enemies by sprite id, the bosses and a Yoshi.

enum { kFirstEnemy = 256, kFirstBoss = 512, kYoshi = kFirstBoss + kOwBossKinds, kNames };

static const char *const kEnemyNames[256] = {
  [0x0F] = "GOOMBA", [0x04] = "KOOPA", [0x05] = "RED KOOPA", [0x06] = "BLUE KOOPA", [0x07] = "YELLOW KOOPA",
  [0x09] = "PARAKOOPA", [0x10] = "PARAGOOMBA", [0xAB] = "REX", [0x71] = "SUPER KOOPA", [0xBD] = "SLIDING KOOPA",
  [0x0D] = "BOB-OMB", [0x91] = "CHUCK", [0x4D] = "MONTY MOLE", [0x86] = "WIGGLER", [0x13] = "SPINY", [0x4F] = "PIRANHA",
  [0x1E] = "LAKITU", [0x70] = "POKEY", [0x6F] = "DINO TORCH", [0x11] = "BUZZY BEETLE", [0xBE] = "SWOOPER", [0x2E] = "SPIKE TOP",
  [0xBF] = "MEGA MOLE", [0x99] = "LOTUS", [0x9A] = "SUMO BRO", [0x15] = "CHEEP CHEEP", [0xC2] = "BLURP", [0xC3] = "PORCU-PUFFER",
  [0x37] = "BOO", [0x38] = "EERIE", [0xAE] = "FISHIN BOO", [0x28] = "BIG BOO", [0x30] = "DRY BONES", [0x31] = "BONY BEETLE",
  [0x1F] = "MAGIKOOPA",
};

static const char *Name(int i) {
  if (i < kFirstEnemy) return OwItem(i)->kind == kKindNone ? NULL : OwItem(i)->name;
  if (i < kFirstBoss) return kEnemyNames[i - kFirstEnemy];
  return i == kYoshi ? "YOSHI" : i > kFirstBoss ? kOwBossDefs[i - kFirstBoss].name : NULL;
}

static void Append(char *list, size_t size, const char *name) {
  size_t n = strlen(list);
  snprintf(list + n, size - n, "%s%s", n ? ", " : "", name);
}

// The thing in first..end - 1 with this name, else the only one that starts with it, else the only one that has it. -1: said why.
static int Find(const char *what, int first, int end) {
  for (int pass = 0; pass < 3; pass++) {
    int found = -1, n = 0;
    char list[200] = "";
    for (int i = first; i < end; i++) {
      const char *name = Name(i), *at = name ? strstr(name, what) : NULL;
      if (!at || (pass < 2 && at != name) || (!pass && strcmp(name, what))) continue;
      if (!pass) return i;
      found = i, n++;
      Append(list, sizeof(list), name);
    }
    if (n == 1) return found;
    if (n) {
      Say("WHICH ONE? %s", list);
      return -1;
    }
  }
  Say("NOTHING IS CALLED %s", what);
  return -1;
}

// Takes the number off the end of "TORCH 20". Without one, it is `otherwise`.
static int Count(char *what, int otherwise) {
  char *space = strrchr(what, ' ');
  if (!space || !isdigit((unsigned char)space[1])) return otherwise;
  *space = 0;
  return IntMax(1, IntMin(atoi(space + 1), 99999));
}

// ---- Commands. `slot` is the loaded player in this zone, `player` the same one in the world.

static int Column(void) { return g_ow.window_x0 + (((int16)player_xpos + 8) >> 4); }
static int Floor(void) { return g_ow.window_y0 + (((int16)player_ypos + (player_riding_yoshi_flag ? 48 : 32) + 8) >> 4); }

static bool Open(int x, int y) {
  int col = x - g_ow.window_x0, row = y - g_ow.window_y0;
  return (unsigned)col < kOwWindowW && (unsigned)row < kOwWindowH && OwTileAt(x, row) == kMatAir;
}

static void GiveKey(int player, int n) {
  if (OwStoryGiveKey(player, n)) Say("KEY %d. ITS BOSS COUNTS AS BEATEN", n);
  else Say("YOU HAVE KEY %d ALREADY", n);
}

static void GiveItem(int slot, int player, int item, int count) {
  if (OwItem(item)->kind == kKindKey) {
    GiveKey(player, item - kOwItemKey1 + 1);
    return;
  }
  int n = 0;
  while (n < count && OwInvAdd(&g_ow.inv[slot], item)) n++;
  if (n) Say("%d %s", n, OwItem(item)->name);
  if (n < count) Say("YOUR PACK IS FULL");
}

static void GiveKit(int slot, const char *metal) {
  static const char *const kMetals[] = {"COPPER", "IRON", "SILVER", "GOLD", "NOVA"};
  for (int t = 0; t < 5; t++)
    if (!strcmp(metal, kMetals[t])) {
      OwInv *v = &g_ow.inv[slot];
      bool all = true;
      for (int tool = 0; tool < 4; tool++)  // Sword, shovel, axe, pick.
        all &= OwInvAdd(v, t == 4 ? 72 + tool : kOwItemCopperSword + 4 * tool + t);
      v->helm = 76 + t, v->vest = 81 + t;
      Say("%s ARMOR AND TOOLS%s", metal, all ? "" : ". NOT ALL FIT IN YOUR PACK");
      return;
    }
  Say("KIT COPPER, IRON, SILVER, GOLD OR NOVA");
}

static void SpawnEnemy(int id, int count) {
  int way = player_facing_direction & 1 ? 1 : -1, feet = Floor() - 1, n = 0;
  count = IntMin(count, 12);
  for (int d = 4; d < 12 && n < count; d++)
    for (int side = 0; side < 2 && n < count; side++) {
      int x = Column() + (side ? -way : way) * d;
      for (int y = feet; y > feet - 6; y--)
        if (Open(x, y) && Open(x, y - 1)) {
          if (!OwSpawnEnemy(id, (x - g_ow.window_x0) * 16, (y - g_ow.window_y0) * 16)) {
            Say("%d %s. NO MORE FIT HERE", n, kEnemyNames[id]);
            g_done = n > 0;
            return;
          }
          n++;
          break;
        }
    }
  g_done = n > 0;
  Say(n ? "%d %s" : "NO ROOM HERE", n, kEnemyNames[id]);
}

static void SpawnYoshi(int player) {
  OwYoshi *a = OwYoshiLay(&g_ow.yoshis, g_ow.seed, player, Column() + 2, Floor() - 1, g_ow.clock);
  if (!a) {
    Say("THE WORLD HAS ALL THE YOSHIS IT CAN HOLD");
    return;
  }
  a->stage = kYoshiGrown, a->place = kYoshiOut, a->meals = kYoshiMeals, a->born = OwYoshiDay(g_ow.clock);
  a->fed = OwYoshiDay(g_ow.clock) + kYoshiFullDays;
  g_done = true;
  Say("A YOSHI OF YOUR OWN");
}

static const char *const kSides[kOwSides] = {"LOOKOUT", "NEST", "WRECK"};  // In the order of their numbers, from kOwLookout.

// A Koopaling fights in a room of his own, so his gate can be anywhere: here. Bramblebrow needs his den. No fight that starts
// like this gives a key.
static void Boss(int player, int kind) {
  if (kind == kOwBossBramblebrow) {
    g_done = OwFortBoss(player, 0);
    Say(g_done ? "BRAMBLEBROW IS IN HIS DEN" : "NOT NOW");
    return;
  }
  if (kind == kOwBossReznor) {
    g_done = OwFortReznor(player);
    Say(g_done ? "REZNOR IS IN THE CASTLE" : "REZNOR IS BEATEN IN THIS WORLD");
    return;
  }
  if (kind >= kOwBossCaptain) { Say("TP %s", kSides[kind - kOwBossCaptain]); return; }
  if (kind == kOwBossBigBoo) {
    g_done = OwFortBigBoo(player);
    Say(g_done ? "BIG BOO IS IN THE NEXT ROOM" : "BIG BOO IS BEATEN IN THIS WORLD");
    return;
  }
  int x = Column(), floor = Floor(), gate = 0;
  for (int d = 2; d < 8 && !gate; d++)
    for (int side = -1; side <= 1; side += 2)
      if (Open(x + side * d, floor - 1) && Open(x + side * d, floor - 2)) gate = x + side * d;
  if (!gate) {
    Say("NO ROOM FOR HIS GATE HERE");
    return;
  }
  g_done = OwBossStart(kind, 0, &(OwArena){gate, gate, gate, gate, x - 8, x + 8, x, floor, 8});
  Say(g_done ? "HERE COMES %s" : "NOT NOW", kOwBossDefs[kind].name);
}

static void Go(int player) {
  player_xspeed = player_yspeed = 0;
  g_done = true;
  if (g_ow_zones) OwZoneReturnHome(player);
  else OwReturnHome(player);
}

static void GoTo(int player, int x, int floor) {
  if (!OwInWorld(x)) { Say("OUTSIDE THE WORLD"); return; }
  g_ow.well_menu[player] = (OwWellMenu){.pending = 1, .pipe = 2, .target = x, .target_y = floor};
  Say("COLUMN %d ROW %d", x, floor);
  Go(player);
}

static bool Stands(int x, int floor) {
  int ground = OwWorldTile(&g_ow.edits, g_ow.seed, x, floor);
  if (OwPassable(ground) && !OwOneWay(ground)) return false;
  for (int y = floor - 2; y < floor; y++) {
    int t = OwWorldTile(&g_ow.edits, g_ow.seed, x, y);
    if (!OwPassable(t) || t == kOwLava || t == kMatSpikes) return false;
  }
  return true;
}

// Ticket 274: the way out for whoever is stuck, to where a death would take them.
static void SpawnPlayer(int slot, int player) {
  for (int i = 0; i < kOwBossSlots; i++) {
    const OwBoss *b = &g_ow.bosses[i];
    if (b->kind && b->state == kBossBeaten && OwBossAlive(b) >> player & 1) { Say("NOT NOW: THE FIGHT IS ENDING"); return; }
  }
  if (player_current_state == 9) { Say("NOT NOW: YOU ARE ON YOUR WAY BACK"); return; }
  int x = g_ow.spawn_x, floor = OwSurface2(g_ow.seed, x);
  const OwBeds *beds = &g_ow.beds;
  if (OwBedOpen(player) && OwWorldTile(&g_ow.edits, g_ow.seed, beds->x[player], beds->y[player] - 1) == kOwBed) {
    x = beds->x[player], floor = beds->y[player];
  } else if (OwHomeOpen(player)) {
    OwVillage v = OwVillageAt(g_ow.seed, g_ow.claims.left[player]);
    OwHouse h = v.houses[g_ow.claims.house[player] - 1];
    x = h.left + (h.right - h.left) / 2, floor = v.floor;
  }
  const int cx = x, cy = floor;
  bool found = false;
  for (int r = 0; r <= 80 && !found; r++)  // The nearest place with ground and room: someone may have dug or built there.
    for (int dx = -r; dx <= r && !found; dx++)
      for (int dy = -r; dy <= r && !found; dy++) {
        if (abs(dx) < r && abs(dy) < r) continue;
        int tx = cx + dx, ty = cy + dy;
        if (OwInWorld(tx) && ty > 3 && ty < kOwWorldRows - 4 && Stands(tx, ty)) x = tx, floor = ty, found = true;
      }
  for (int i = 0; i < kOwBossSlots; i++) g_ow.bosses[i].players &= ~(1u << player);
  OwLetGo(slot);
  g_ow.well_menu[player] = (OwWellMenu){.pending = 1, .pipe = 2, .target = x, .target_y = floor};
  Say("BACK AT COLUMN %d ROW %d", x, floor);
  g_done = true;
  if (!g_ow.arena) Go(player);  // Else ow_zones.c takes them out of the room first.
}

static void Teleport(int player, char *to) {
  static const struct { const char *name; int biome; } kBiomes[] = {
    {"PLAINS", kBiomeIdPlains}, {"FOREST", kBiomeIdForest}, {"SKY", kBiomeIdSky}, {"NIGHT", kBiomeIdNight},
    {"KINGDOM", kBiomeIdKingdom}, {"DESERT", kOwBiomeDesert}, {"SNOW", kOwBiomeSnow}, {"CAVERNS", kBiomeIdUpperCaverns},
    {"DEEP", kBiomeIdDeepCaverns}, {"LAVA", kBiomeIdLavaLayer}, {"MAZE", kBiomeIdFloodedMaze}, {"LAVA CAVE", kBiomeIdLavaCave},
    {"CELLAR", kBiomeIdGhostCellar}, {"RUINS", kBiomeIdCastleRuins}, {"GROTTO", kBiomeIdMushroomGrotto}, {"ROOTS", kBiomeIdRootHollow},
  };
  int x, y, who, n = sscanf(to, "%d %d", &x, &y), here = Column();
  if (sscanf(to, "LANDMARK %d", &who) == 1) {
    if (who < 1 || who >= kLandmarkKinds) { Say("1 TOWER 2 CAMP 3 CARAVAN 4 GEODE 5 TREE 6 CRATER 7 GIANT 8 KITE 9 FORGE"); return; }
    OwLandmark best = {0};
    int pitch = OwLandmarkPitch(who);
    for (int i = OwWorldLeft() / pitch - 1; i <= OwWorldRight() / pitch; i++) {
      OwLandmark a = OwLandmarkIn(g_ow.seed, who, i);
      if (a.kind && (!best.kind || abs(a.x - here) < abs(best.x - here))) best = a;
    }
    if (!best.kind) { Say("NO SUCH LANDMARK HERE"); return; }
    // Stand on a landing, the wagon roof, or inside the geode.
    static const int floor[] = {0, -7, 0, -2, 2, -7, 2, -14, -9, 0};
    x = best.x + (who != kCaravan && who != kGeode);
    y = best.y + floor[who];
    n = 2;
  }
  if (sscanf(to, "P%d", &who) == 1) {  // To another player: beside them, on the ground under them.
    if (who < 1 || who > kOwPlayers || who - 1 == player || !OwZoneMapPosition(who - 1, &x, &y)) {
      Say("NO SUCH PLAYER HERE");
      return;
    }
    if (OwZoneInArena(who - 1)) {
      Say("THEY ARE IN A BOSS ROOM");
      return;
    }
    n = 2, y++;
  }
  if (n >= 1) {
    x = g_ow.rules >= kOwBounded ? IntMax(OwWorldLeft(), IntMin(x, OwWorldRight())) : IntMax(-990000, IntMin(x, 990000));
    if (n == 1) y = OwSurface2(g_ow.seed, x);  // Under a ghost house the ground is another.
    for (int d = 0; d < 80; d++) {  // The nearest place to stand, up or down.
      int floor = y + (d & 1 ? -(d + 1) / 2 : d / 2);
      if (floor > 3 && floor < kOwWorldRows - 4 && Stands(x, floor)) {
        GoTo(player, x, floor);
        return;
      }
    }
    Say("NOWHERE TO STAND THERE");
    return;
  }
  if (!strcmp(to, "HOME")) {
    if (g_ow.claims.house[player] || g_ow.beds.valid[player]) Go(player);
    else GoTo(player, g_ow.spawn_x, OwSurface2(g_ow.seed, g_ow.spawn_x));
    return;
  }
  if (!strcmp(to, "VILLAGE")) {  // From one village, the next to the right.
    int at = OwVillageAt(g_ow.seed, here).count ? here + 600 : here;
    OwVillage v = OwVillageAt(g_ow.seed, OwNearestVillageStart(g_ow.seed, at));
    for (x = v.left; x < v.right && !Stands(x, v.floor); x++) {}
    GoTo(player, x, v.floor);
    return;
  }
  if (!strcmp(to, "TOWN")) {
    const OwTownSite *best = NULL;
    for (uint32_t i = 0; i < g_ow.towns.count; i++) {
      const OwTownSite *s = &g_ow.towns.site[i];
      if (s->founder == (uint32_t)player && (!best || abs(s->x - here) < abs(best->x - here))) best = s;
    }
    if (best) GoTo(player, best->x, best->y + 1);
    else Say("YOU HAVE NO TOWN: PLACE A TOWN BANNER");
    return;
  }
  if (!strcmp(to, "OUTPOST")) {
    OwVillage v = OwNearestOutpost(g_ow.seed, here);
    if (v.count) GoTo(player, v.houses[0].left + 2, v.floor);
    else Say("NO OUTPOST NEAR HERE");
    return;
  }
  int fort = !strcmp(to, "CASTLE") ? kFortCastle + 1 : 0, house = 0;
  for (int i = 0; i < kOwSides; i++) {
    if (strcmp(to, kSides[i])) continue;
    if (OwFortCount() <= kFortLookout + i) Say("NO %s IN THIS WORLD", to);
    else {
      g_ow.forts.warp[player] = (OwFortWarp){kFortLookout + i + 1, -4, OwFortDefAt(kFortLookout + i)->entry};
      Say("%s", to);
      Go(player);
    }
    return;
  }
  if (sscanf(to, "GHOST %d", &house) == 1) {
    if (house < 1 || house > kOwHouses) {
      Say("GHOST 1 TO %d", kOwHouses);
      return;
    }
    g_ow.forts.warp[player] = (OwFortWarp){kFortHouse + house, -4, OwFortDefAt(kFortHouse + house - 1)->entry};
    Say("GHOST HOUSE %d", house);
    Go(player);
    return;
  }
  if (fort || sscanf(to, "FORT %d", &fort) == 1) {
    if (fort < 1 || fort > kFortStory) {
      Say("FORT 1 TO %d", kFortStory);
      return;
    }
    g_ow.forts.warp[player] = (OwFortWarp){fort, fort == kFortCastle + 1 ? kFortCastlePipe + 1 : -4, OwFortDefAt(fort - 1)->entry};
    Say(fort == kFortCastle + 1 ? "BOWSERS CASTLE" : "STRONGHOLD %d", fort);
    Go(player);
    return;
  }
  for (int i = 0; i < countof(kBiomes); i++)
    if (!strcmp(to, kBiomes[i].name)) {
      if (OwFindBiome(kBiomes[i].biome, here + (kBiomes[i].biome == kBiomeIdLavaLayer) * 200, 30, &x, &y)) GoTo(player, x, y);
      else Say("NONE NEAR HERE");
      return;
    }
  Say("YOU ARE AT COLUMN %d ROW %d. TP HOME, VILLAGE, TOWN, OUTPOST, FORT 1-7, CASTLE, GHOST 1-5, LOOKOUT, NEST, WRECK, LANDMARK 1-5, X, X Y, OR A PLACE:", here, Floor());
  char list[200] = "";
  for (int i = 0; i < countof(kBiomes); i++) Append(list, sizeof(list), kBiomes[i].name);
  Say("%s", list);
}

static void Pvp(const char *rest) {
  if (!strcmp(rest, "ON") || !strcmp(rest, "OFF")) g_ow.pvp = rest[1] == 'N';
  else if (*rest) {
    Say("PVP ON OR OFF");
    return;
  }
  Say(g_ow.pvp ? "PVP IS ON" : "PVP IS OFF");
}

static void Difficulty(const char *rest) {
  static const char *const kModes[] = {"NORMAL", "EASY", "HARD"};
  for (int i = 0; i < 3; i++)
    if (!strcmp(rest, kModes[i])) g_ow.satchels.difficulty = i, rest = "";
  Say(*rest ? "DIFFICULTY EASY, NORMAL OR HARD" : "DIFFICULTY %s", kModes[g_ow.satchels.difficulty]);
}

// Always forward: crops, chests and wounds count in clock frames.
static void SkipTo(uint32_t frame) {
  OwZonesRested();
  g_ow.clock += (frame + kOwDayFrames - g_ow.clock % kOwDayFrames) % kOwDayFrames;
}

static void Time(const char *when) {
  static const struct { const char *name; int frame; } kTimes[] = {{"DAY", 9000}, {"DUSK", 19600}, {"NIGHT", 23000}, {"DAWN", 35400}};
  for (int i = 0; i < countof(kTimes); i++)
    if (!strcmp(when, kTimes[i].name)) {
      SkipTo(kTimes[i].frame);
      g_done = true;
      Say("%s", when);
      return;
    }
  Say("TIME DAY, DUSK, NIGHT OR DAWN");
}

static void Raid(void) {
  if (!OwSettlementAt(&g_ow.towns, g_ow.seed, Column()).count) {
    Say("GO TO A VILLAGE FIRST: TP VILLAGE");
    return;
  }
  SkipTo(kRaidDusk - 150);
  g_ow.raids.forced = 2;
  g_done = true;
  Say("THEY COME AT DUSK");
}

static void Haunt(void) {
  if (!g_ow_zones) OwFlushWindow();
  Say(OwHauntNow(&g_ow.towns, &g_ow.folks, &g_ow.edits, &g_ow.claims, &g_ow.beds, g_ow.seed, Column(), g_ow.clock) ? "SOMETHING MOVED IN. IT WAKES AT NIGHT"
      : "NO FREE HOUSE HERE: GO TO A VILLAGE OR A TOWN");
}

// Ticket 232 (debug): take the wish of the villager in home n here, as a talk would.
static void Quest(const char *rest) {
  int i = atoi(rest), taken = 0;
  for (int s = 0, n = g_ow_zones ? OwZoneSlots() : 1; i >= 0 && i < g_ow.town.count && s < n; s++)  // Everyone here, for two-player tests.
    taken += g_ow.town.actors[i].state != kNpcGone && OwFolkAsk(OwZonePlayer(s), &g_ow.town.actors[i]) != NULL;
  if (taken) g_done = true;
  else Say("NO WISH THERE");
}

// Ticket 234 (debug): TRUST n for everyone who lives here.
static void Trust(int player, const char *rest) {
  int n = IntMin(atoi(rest), 4);
  for (int i = 0; n >= 0 && i < g_ow.town.count; i++) {
    OwFolk *f = OwFolkGet(&g_ow.folks, g_ow.town.left, i);
    if (f) f->tier[player] = n, g_done = true;
  }
  Say("TRUST %d HERE", n);
}

static void Help(void) {
  Say("GIVE TORCH 20, KIT NOVA, COINS 500, KEYS, HEAL");
  Say("SPAWN GOOMBA 3, SPAWN YOSHI, BOSS LEMMY, RAID, HAUNT");
  Say("TP HOME, VILLAGE, TOWN, FORT 3, CASTLE, GHOST 1, LOOKOUT, NEST, WRECK");
  Say("TIME DAY, NIGHT. SPAWN LIST, TP: LISTS");
  Say("SPAWN, SPAWN P2: STUCK? BACK TO BED");
  Say("PVP ON, DIFFICULTY HARD, TP P2 (PLAYER)");
  Say("EMOTE HI. ONLINE: SAY HELLO, PLAYERS");
  Say("TAB: FINISH A NAME. UP: EARLIER LINES");
}

static void Execute(int slot, char *text) {
  int player = OwZonePlayer(slot);
  char *rest = strchr(text, ' ');
  if (rest) *rest++ = 0;
  else rest = text + strlen(text);
  if (!*rest && (!strcmp(text, "SPAWN") || !strcmp(text, "STUCK") || !strcmp(text, "UNSTUCK"))) {
    SpawnPlayer(slot, player);
    return;
  }
  if (!strcmp(text, "SPAWN") && !strcmp(rest, "LIST")) rest = "";
  bool give = !strcmp(text, "GIVE"), spawn = !strcmp(text, "SPAWN"), boss = !strcmp(text, "BOSS"), tp = !strcmp(text, "TP");
  if (g_ow.arena && (spawn || boss || tp || !strcmp(text, "RAID"))) {
    Say("NOT IN A BOSS ROOM");
    return;
  }
  if (!strcmp(text, "HEAL")) {
    OwHpFill(&g_ow.hp[slot]);
    Say("FULL HEALTH");
  } else if (!strcmp(text, "COINS")) {
    int n = isdigit((unsigned char)*rest) ? IntMin(atoi(rest), 99999) : 100;
    g_ow.coins[slot] = IntMin(g_ow.coins[slot] + n, 99999);
    Say("YOU HAVE %u COINS", g_ow.coins[slot]);
  } else if (!strcmp(text, "KEYS")) {
    for (int i = 1; i <= kOwKeyCount; i++) OwStoryGiveKey(player, i);
    Say("ALL SEVEN KEYS. THE CASTLE IS OPEN");
  } else if (!strcmp(text, "KIT")) {
    GiveKit(slot, rest);
  } else if (!strcmp(text, "TIME")) {
    Time(rest);
  } else if (!strcmp(text, "PVP")) {
    Pvp(rest);
  } else if (!strcmp(text, "DIFFICULTY")) {
    Difficulty(rest);
  } else if (!strcmp(text, "RAID")) {
    Raid();
  } else if (!strcmp(text, "SPIKES")) {  // Ticket 239: a row of spikes ahead, for tests.
    int n = IntMax(1, IntMin(atoi(rest), 8));
    for (int i = 0; i < n; i++)
      OwApplyTile((((int16)player_xpos + 8) >> 4) + (player_facing_direction & 1 ? 2 + i : -2 - i), ((int16)player_ypos + 31) >> 4,
                  OwTileToMap16(kMatSpikes));
    Say("SPIKES");
  } else if (!strcmp(text, "HAUNT")) {
    Haunt();
  } else if (!strcmp(text, "TRUST")) {
    Trust(player, rest);
  } else if (!strcmp(text, "QUEST")) {
    Quest(rest);
  } else if (tp) {
    g_ow.acts[slot].fall_from = 0;  // A teleport is not a fall.
    Teleport(player, rest);
  } else if (boss || ((give || spawn) && !*rest)) {
    char list[600] = "";
    int first = boss ? kFirstBoss : kFirstEnemy, end = boss ? kYoshi : kNames;
    int i = *rest ? Find(rest, first, end) : -1;
    if (i >= 0) Boss(player, i - kFirstBoss);
    if (*rest) return;
    if (give) {
      Say("GIVE AN ITEM: GIVE NOVA SWORD, GIVE TORCH 20. PART OF A NAME LISTS WHAT HAS IT");
      return;
    }
    for (int j = first; j < end; j++)
      if (Name(j) && (boss || j < kFirstBoss || j == kYoshi)) Append(list, sizeof(list), Name(j));
    Say("%s", list);
  } else if (give || spawn) {
    int end = give ? kFirstEnemy : kNames;
    // "KEY 3" is a name with its number, "TORCH 20" a name and a count.
    int i = !strncmp(rest, "KEY ", 4) ? kOwItemKey1 - 1 + atoi(rest + 4) : -1, count = 1;
    if (i < kOwItemKey1 || i >= kOwItemKey1 + kOwKeyCount) count = Count(rest, 1), i = Find(rest, 0, end);
    if (i < 0) return;
    if (i < kFirstEnemy) GiveItem(slot, player, i, count);
    else if (i < kFirstBoss) SpawnEnemy(i - kFirstEnemy, count);
    else if (i == kYoshi) SpawnYoshi(player);
    else Boss(player, i - kFirstBoss);
  } else {
    if (strcmp(text, "HELP")) Say("NO COMMAND %s", text);
    Help();
  }
}

// The way home: the player (from 0) that "SPAWN", "SPAWN P2" or "STUCK P2" means, or -1 for any other command.
static int HomeFor(const char *command) {
  char word[8] = "", who[4] = "", more[2];
  int n = sscanf(command, "%7s %3s %1s", word, who, more);
  if (SDL_strcasecmp(word, "SPAWN") && SDL_strcasecmp(word, "STUCK") && SDL_strcasecmp(word, "UNSTUCK")) return -1;
  if (n == 1) return 0;
  return n == 2 && (who[0] | 32) == 'p' && who[1] >= '1' && who[1] < '1' + kOwPlayers && !who[2] ? who[1] - '1' : -1;
}

static void Start(int slot, const char *command) {
  char text[kWide];
  snprintf(text, sizeof(text), "%s", command);
  g_done = false;
  Execute(slot, text);
}

void OwOrderBegin(const OwOrder *order) {
  char text[kOwOrderText], *rest;
  snprintf(text, sizeof(text), "%s", order->text);
  g_answer[0] = 0;
  g_answer_frame = order->frame;
  g_ordered = true;
  g_order = order;
  rest = strchr(text, ' ');
  if (rest) *rest++ = 0;
  else rest = text + strlen(text);
  if (!strcmp(text, "FREE")) OwZoneFreePlayer(order->player);
  else if (!strcmp(text, "PVP")) Pvp(rest);
  else if (!strcmp(text, "DIFFICULTY")) Difficulty(rest);
  else if (!strcmp(text, "TIME")) Time(rest);
  else g_ordered = false;
}

void OwOrderEnd(void) {
  if (!g_ordered) Say("NOT NOW: THAT PLAYER IS NOT THERE");
  g_order = NULL;
}

const char *OwOrderAnswer(uint32_t frame) { return frame == g_answer_frame ? g_answer : ""; }

void OwConsoleRun(int slot) {
  if (g_order && !g_ordered && OwZonePlayer(slot) == g_order->player) {
    g_ordered = true;
    Start(slot, g_order->text);
  }
  // Couch: "SPAWN P2" waits for that player's own frame.
  int home = HomeFor(g_queued);
  if (OwZonePlayer(slot) == (home > 0 ? home : 0) && home >= 0) {
    Start(slot, "SPAWN");
    g_queued[0] = 0;
    if (g_done && g_open) g_open = false, SDL_StopTextInput();
  }
  if (OwZonePlayer(slot)) return;
  for (const char *s = getenv("SMW_OW_CONSOLE"); s; s = strchr(s, ';') ? strchr(s, ';') + 1 : NULL) {
    int frame, n = 0;
    if (sscanf(s, "%d:%n", &frame, &n) != 1 || !n || frame != snes_frame_counter) continue;
    char command[kWide] = "";
    for (int i = 0; i < kWide - 1 && s[n + i] && s[n + i] != ';'; i++) command[i] = s[n + i] == '_' ? ' ' : toupper((unsigned char)s[n + i]);  // _ stands for a space.
    Start(slot, command);
  }
  if (!g_queued[0]) return;
  Start(slot, g_queued);
  g_queued[0] = 0;
  if (g_done && g_open) g_open = false, SDL_StopTextInput();
}

// ---- The prompt.

static bool Is(const char *command, const char *word) {
  size_t n = strlen(word);
  return !SDL_strncasecmp(command, word, n) && (!command[n] || command[n] == ' ');
}

static void GuestHelp(void) {
  Say("SAY HELLO, /HELLO OR T: TALK TO ALL");
  Say("SPAWN: STUCK? BACK TO YOUR BED");
  Say("EMOTE HEART, OR HOLD G: SHOW A FEELING");
  Say("PLAYERS: WHO IS HERE");
  Say("THE OTHER COMMANDS ARE THE HOST'S");
  Say("TAB: FINISH A NAME. UP: EARLIER LINES");
}

// The commands Help() and Execute() know, in the order they are listed there. Tab finishes the first word from it.
static const char *const kCommands[] = {
  "GIVE", "SPAWN", "BOSS", "TP", "TIME", "RAID", "HAUNT", "HEAL", "COINS", "KEYS", "KIT", "PVP", "DIFFICULTY", "SPIKES", "TRUST",
  "QUEST", "EMOTE", "PLAYERS", "SAY", "MESSAGES", "HELP",
};

// The lines walked with Up and Down, the newest last. The same line twice in a row is kept once.
static void Remember(const char *line) {
  if (!*line) return;
  if (g_history[g_history_line] && !strcmp(g_history[g_history_line], line)) return;
  memmove(g_history, g_history + 1, sizeof(g_history) - sizeof(g_history[0]));
  snprintf(g_history[9], sizeof(g_history[0]), "%s", line);
  g_history_line = 9;
}

// One step of the history: g_history_line counts back from the newest, 9 being it. -1 goes back, 1 forward; past the
// newest the line is empty, and a new prompt starts at the newest again.
static void Walk(int step) {
  int next = g_history_line + step;
  if (next < -1 || next > 9) return;
  if (next >= 0) snprintf(g_input, sizeof(g_input), "%s", g_history[next]);
  else g_input[0] = 0;
  g_history_line = next;
}

// Tab: finish the name at the end of g_input. The first word from kCommands; after GIVE, SPAWN or BOSS (possibly with
// a player name or P1-P8 between) the rest from Name(i). One candidate becomes the whole name and a space; several
// grow to their longest common start, or are listed, at most 12, then "...". Nothing happens on a line that starts
// with "/" or with "SAY ".
static void Complete(void) {
  if (g_input[0] == '/' || Is(g_input, "SAY ")) return;
  char *space = strrchr(g_input, ' ');  // The last word is the one being finished.
  size_t word = space ? (size_t)(space - g_input) + 1 : 0;
  size_t n = strlen(g_input) - word;
  char typed[12];
  if (n >= sizeof(typed)) n = sizeof(typed) - 1;
  memcpy(typed, g_input + word, n), typed[n] = 0;
  static const char *list[kOwCompleteList + 1];
  int found = 0;
  if (!space) {
    for (size_t i = 0; i < countof(kCommands); i++)
      if (!strncmp(kCommands[i], typed, n)) list[found < (int)countof(list) ? found++ : (int)countof(list) - 1] = kCommands[i];
  } else {
    int command = -1;
    for (size_t i = 0; i < countof(kCommands); i++)
      if (strlen(kCommands[i]) == word - 1 && !strncmp(g_input, kCommands[i], word - 1)) command = (int)i;
    const char *rest = g_input + word;
    int first_id = command == 2 ? kFirstBoss : kFirstEnemy;  // BOSS: the bosses; GIVE and SPAWN: the items, then the enemies.
    if (command >= 0 && !strcmp(kCommands[command], "SPAWN")) first_id = kFirstEnemy;  // SPAWN lists the enemies and the Yoshi too.
    // "SPAWN P2" and the like: a player name or P1-P8 between the command and the thing.
    char *gap = strchr(rest, ' ');
    if (gap && (HomeFor(gap) >= 0 || (gap[0] | 32) == 'p' && gap[1] >= '1' && gap[1] <= '8' && !gap[2])) rest = gap + 1;
    while (*rest == ' ') rest++;
    size_t left = strlen(rest);
    if (left >= sizeof(typed)) left = sizeof(typed) - 1;
    memcpy(typed, rest, left), typed[left] = 0;
    n = left;
    word = (size_t)(rest - g_input);
    int end = command == 2 ? kYoshi : kNames;
    for (int i = first_id; i < end; i++) {
      const char *name = Name(i);
      if (name && !strncmp(name, typed, n)) list[found < (int)countof(list) ? found++ : (int)countof(list) - 1] = name;
    }
  }
  if (!found) return;
  OwCompletion c = OwComplete(typed, (const char *const *)list, (size_t)found);
  printf("ow complete: input=[%s] word=%zu n=%zu typed=[%s] found=%d first=[%s] -> cand=%d word2=[%s] exact=%d\n", g_input, word, n, typed, found, list[0], c.candidates, c.word, c.exact);
  const char *add;  // What the word does not hold yet.
  if (c.candidates == 1) add = c.exact ? "" : c.word + n;  // One candidate: the whole name and a space.
  else if (c.word[0] && strcmp(c.word, typed)) add = c.word + n;  // Several: the rest of their common start.
  else {
    char all[600] = "";
    for (int i = 0; i < found && i < kOwCompleteList; i++) Append(all, sizeof(all), list[i]);
    if (found > kOwCompleteList) Append(all, sizeof(all), "...");
    Say("%s", all);
    return;
  }
  size_t at = word + n;
  for (const char *s = add; *s && at + 1 < sizeof(g_input); s++) g_input[at++] = *s;
  if (at + 1 < sizeof(g_input)) g_input[at++] = ' ';  // A space after the name, so the next word can be typed or finished.
  g_input[at] = 0;
  printf("ow complete: wrote [%s]\n", g_input);
}


// A line someone typed.
static void Enter(const char *command, int online) {
  static uint32_t home[kOwPlayers], said;
  char say[kTyped];
  while (*command == ' ') command++;
  if (online && *command == '/') {
    snprintf(say, sizeof(say), "SAY %s", command + strspn(command, "/ "));
    command = say;
  }
  while (*command == ' ' || *command == '/') command++;
  if (!*command) return;
  if (online && Is(command, "SAY")) {
    if (!command[3 + strspn(command + 3, " ")]) return;
    if (said && SDL_GetTicks() - said < 1200) {  // A little over what the host allows: the way there is not always as long.
      Say("ONE MESSAGE A SECOND");
      return;
    }
    said = SDL_GetTicks();
    snprintf(g_sent, sizeof(g_sent), "%s", command);
    return;
  }
  Say("> %s", command);
  if (Is(command, "EMOTE")) {
    const char *name = command + 5 + strspn(command + 5, " ");
    int emote = OwEmoteNamed(name);
    if (emote) OwInputEmote(emote);
    else Say("EMOTE HI, YES, NO, LAUGH, ANGRY, HEART, HELP OR LOOK");
    if (emote && g_open) g_open = false, SDL_StopTextInput();  // To see it.
    return;
  }
  int who = HomeFor(command);  // The host's "SPAWN P2" is CoopCommand's to check.
  if (online == kPromptAlone && who >= (g_simultaneous_coop ? g_simultaneous_players : 1)) {
    Say("P%d IS NOT PLAYING", who + 1);
    return;
  }
  if (who == 0 || (who > 0 && online == kPromptAlone)) {
    if (home[who] && SDL_GetTicks() - home[who] < kHomeWaitMs) {
      Say("ONLY ONCE IN 10 SECONDS");
      return;
    }
    home[who] = SDL_GetTicks();
  }
  if (online == kPromptGuest && Is(command, "HELP")) GuestHelp();
  else snprintf(online ? g_sent : g_queued, sizeof(g_sent), "%s", command);
}

void OwConsoleTyped(int online) {
  static FILE *f;
  char line[kTyped + 1];
  if (!getenv("SMW_OW_TYPE") || (!f && !(f = fopen(getenv("SMW_OW_TYPE"), "r")))) return;
  clearerr(f);
  if (!fgets(line, sizeof(line), f)) return;
  line[strcspn(line, "\n")] = 0;
  Enter(line, online);
}

const char *OwConsoleTake(void) {
  static char line[kTyped];
  if (!g_sent[0]) return NULL;
  strcpy(line, g_sent);
  g_sent[0] = 0;
  return line;
}

void OwConsoleSend(const char *command) { snprintf(g_sent, sizeof(g_sent), "%s", command); }

void OwConsoleTell(const char *answer) { Say("%s", answer); }


// TEMPORARY 305 acceptance, removed before the commit: SMW_OW_PROMPT=<file> runs each line at the prompt, then Tab.
void OwConsolePromptTest(int online) {
  static FILE *f;
  char line[kTyped + 1];
  if (!getenv("SMW_OW_PROMPT") || (!f && !(f = fopen(getenv("SMW_OW_PROMPT"), "r")))) return;
  clearerr(f);
  if (!fgets(line, sizeof(line), f)) return;
  line[strcspn(line, "\n")] = 0;
  g_open = true;
  g_history_line = 9;
  strcpy(g_input, line);
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN, e.key.keysym.sym = SDLK_TAB;
  OwConsoleEvent(&e, online);
  printf("ow prompt: [%s] -> [%s]\n", line, g_input);
  fflush(stdout);
  g_open = false;
  g_input[0] = 0;
}

bool OwConsoleEvent(const SDL_Event *event, int online) {
  SDL_Keycode key = event->type == SDL_KEYDOWN ? event->key.keysym.sym : SDLK_UNKNOWN;
  bool tilde = event->type == SDL_KEYDOWN && (key == SDLK_BACKQUOTE || event->key.keysym.scancode == SDL_SCANCODE_GRAVE);
  if (!g_open) {
    g_t = online && key == SDLK_t && !(event->key.keysym.mod & (KMOD_CTRL | KMOD_ALT | KMOD_GUI));
    if ((!tilde && !g_t) || event->key.repeat || !g_ow.active || !g_ow.booted) return false;
    g_open = true;
    strcpy(g_input, g_t ? "SAY " : "");
    g_history_line = 9;  // A new prompt starts at the newest.
    if (!g_line[kLines - 1][0]) online == kPromptGuest ? GuestHelp() : Help();
    SDL_StartTextInput();
    return true;
  }
  size_t length = strlen(g_input);
  if (event->type == SDL_KEYDOWN && !event->key.repeat) g_t = false;  // Its letter did not come.
  if (event->type == SDL_TEXTINPUT) {
    if (g_t && (event->text.text[0] | 32) == 't') return g_t = false, true;
    g_t = false;
    bool raw = online && (g_input[0] == '/' || !strncmp(g_input, "SAY ", 4));  // What people say stays as they type it.
    for (const char *s = event->text.text; *s && length + 1 < sizeof(g_input); s++)
      if (*s >= 32 && *s <= 126 && *s != '`' && *s != '~') g_input[length++] = raw ? *s : toupper((unsigned char)*s);
    g_input[length] = 0;
  } else if (tilde || key == SDLK_ESCAPE || (event->type == SDL_CONTROLLERBUTTONDOWN)) {
    if (event->type != SDL_KEYDOWN || !event->key.repeat) g_open = false, SDL_StopTextInput();
  } else if (key == SDLK_BACKSPACE) {
    g_input[length && !(event->key.keysym.mod & (KMOD_CTRL | KMOD_GUI)) ? length - 1 : 0] = 0;
  } else if (key == SDLK_TAB) {
    if (!event->key.repeat) Complete();
  } else if (key == SDLK_UP) {
    Walk(-1);
  } else if (key == SDLK_DOWN) {
    Walk(1);
  } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
    while (length && g_input[length - 1] == ' ') g_input[--length] = 0;
    bool say = online && (g_input[0] == '/' || Is(g_input, "SAY"));
    if (length) Remember(g_input);
    g_history_line = 9;  // A new prompt starts at the newest.
    Enter(g_input, online);
    g_input[0] = 0;
    if (say) g_open = false, SDL_StopTextInput();
  }
  return event->type == SDL_KEYDOWN || event->type == SDL_TEXTINPUT || event->type == SDL_TEXTEDITING ||
         event->type == SDL_CONTROLLERBUTTONDOWN || event->type == SDL_MOUSEBUTTONDOWN || event->type == SDL_MOUSEWHEEL;
}

void OwConsoleDraw(uint8_t *pixels, int pitch, int width, int pixel_scale) {
  if (!g_open) return;
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  Plate(&c, 4, 0, 248, 26 + kLines * 10, false);  // Over the hearts and the clock.
  for (int i = 0; i < kLines; i++)
    UiText(&c, 10, 9 + i * 10, g_line[i], kWide, 1, g_line[i][0] == '>' ? Gold : Fog);
  Fill(&c, 8, 10 + kLines * 10, 240, 12, Ink);
  UiText(&c, 11, 13 + kLines * 10, ">", 1, 1, Mint);
  int length = (int)strlen(g_input), from = IntMax(0, length - (kWide - 4));  // The end of a long line.
  UiText(&c, 20, 13 + kLines * 10, g_input + from, kWide, 1, Milk);
  if (SDL_GetTicks() / 400 & 1) UiText(&c, 20 + 6 * (length - from), 13 + kLines * 10, "_", 1, 1, Milk);
}

enum { kRow = 40, kSayBottom = 180 };

int OwSayTop(void) {
  int y = kSayBottom;
  for (int back = 0; OwSayShown(back, SDL_GetTicks()); back++)
    y -= OwSayShown(back, SDL_GetTicks())[OwSayBreak(OwSayShown(back, SDL_GetTicks()), kRow)] ? 20 : 11;
  return y;
}

void OwSayDraw(uint8_t *pixels, int pitch, int width, int pixel_scale) {
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  int y = kSayBottom;
  for (int back = 0; back < kSayShown; back++) {
    const char *line = OwSayShown(back, SDL_GetTicks());
    if (!line) break;
    bool server = line[0] == '*';
    int first = OwSayBreak(line, kRow), rows = line[first] ? 2 : 1, name = server ? 0 : (int)strcspn(line, ":") + 1;
    const char *rest = line + first + (line[first] == ' ');
    int w = 6 * IntMax(first, IntMin((int)strlen(rest), kRow)) + 5, x = 3 - c.offset;
    y -= 9 * rows + 2;
    Fill(&c, x, y, w, 9 * rows + 1, Ink);
    UiText(&c, x + 3, y + 1, line, first, 1, server ? Gold : Milk);
    UiText(&c, x + 3, y + 1, line, IntMin(name, first), 1, Mint);
    UiText(&c, x + 3, y + 10, rest, kRow, 1, server ? Gold : Milk);
  }
}
