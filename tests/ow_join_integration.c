// Built twice in place of smw_rtl.o and ow_zones.o by tests/ow_join.mk.
// Test private slot and zone transfers on a real boot without adding hooks to the game.
#include <assert.h>

#ifdef TEST_SLOTS
#include "src/smw_rtl.c"

void CheckSlotTransfers(void (*seats)(unsigned)) {
  g_coop[7].carrying = 3;
  g_coop[2].carried_by = 8;
  g_fire_owner[1] = 8;
  g_fire_owner[2] = 4;
  g_fire_owner[3] = 2;
  g_ow.tilt[7][0] = 321;
  seats(0xff ^ 8);  // Carrier moves to slot 3. Only slot 3's old fireball loses its owner.
  assert(g_ow.tilt[3][0] == 321);
  assert(g_coop[2].carried_by == 4 && g_coop[3].carrying == 3);
  assert(g_fire_owner[1] == 4 && !g_fire_owner[2] && g_fire_owner[3] == 2);
  seats(0xff ^ 12);  // The carried player leaves.
  assert(!g_coop[3].carrying);
}

#else
#define OwZonesFrame NormalFrame
#include "src/ow_zones.c"
#undef OwZonesFrame
void CheckSlotTransfers(void (*seats)(unsigned));

static void CheckZones(void) {
  ByteArray boot = {0}, copy = {0};
  OwZonesSave(&boot);
  CheckSlotTransfers(Seats);

  OwZonesLoad(&boot);
  Seats(3);
  Split(0, 1, 1);
  OwRefillAdd(&g_ow.refill, 33, 99, 1);
  SaveLive(1);
  Seats(1);
  Enter(0);
  assert(g_ow.refill.count == 1);
  OwZonesSave(&copy);
  g_ow.refill.count = 0;
  OwZonesLoad(&copy);
  assert(g_ow.refill.count == 1 && g_ow.refill.e[0].x == 33);

  // The host rests in zone 1, then zone 0 empties. Compare the hash with
  // the promoted zone on display and with the other survivor on display.
  OwZonesLoad(&boot);
  Seats(7);
  Split(0, 0, 1);
  g_ow.clock = OwRest(g_ow.clock, g_ow.hp, 1);
  SaveLive(1);
  Enter(0);
  Split(0, 1, 2);
  Seats(3);
  Enter(0);
  g_ow.clock = M.clock;
  uint32_t hash = OwZonesHash();
  Enter(2);
  assert(hash == OwZonesHash());

  OwZonesLoad(&boot);
  Seats(3);
  M.seen = 3;
  Split(0, 1, 1);
  M.zone[1].arena = 1;  // Defer one departure while a newcomer arrives and leaves.
  Seats(5);
  Seats(1);
  assert((M.seen & 4) && !(M.here & 4));

  OwZonesLoad(&boot);
  OwBoss *b = g_ow.bosses;
  OwBossBegin(b, kOwBossBramblebrow, 1, OwBossTestArena());
  b->players = 3;
  b->state = kBossWalk;
  Seats(1);
  assert(g_parked[1].wx == b->arena.lantern * 16 && g_parked[1].wy == b->arena.floor * 16 - 32);

  // Leave one friend in a different window while seven go into a boss room.
  OwZonesLoad(&boot);
  Seats(127);
  g_parked[7].x0 += 256;
  g_parked[7].wx += 256 * 16;
  int wx = g_parked[7].wx, wy = g_parked[7].wy;
  OwBossBegin(b, kOwBossLemmy, 1, OwBossTestArena());
  b->state = kBossIntro;
  b->players = 127;
  memset(b->away, 0, sizeof(b->away));
  b->hp = b->hp_max = 10;
  Arenas();
  for (int i = 0; i < 80; i++)
    RunRound(&(Round){.inputs = 0x40000000, .here = 127}, true, false);
  assert(M.zone[0].arena && M.zone[0].nslots == 7 && CoopRunning(0));
  player_on_tilting_platform_xpos = 42;
  g_ow.tilt[6][0] = 87;
  SwapSlots(0, 0, 6);
  assert(player_on_tilting_platform_xpos == 87 && g_ow.tilt[6][0] == 42);
  SwapSlots(0, 0, 6);
  Seats(255);
  int z = ZoneOf(7);
  assert(z > 0 && !M.zone[z].arena && M.zone[z].wx[0] == wx && M.zone[z].wy[0] == wy);
  OwZonesSave(&copy);
  hash = OwZonesHash();
  OwZonesLoad(&copy);
  assert(hash == OwZonesHash());
  for (int i = 0; i < 50; i++)
    RunRound(&(Round){.inputs = 0x40000000, .here = 255}, true, false);
  assert(ZoneOf(7) == z && !M.zone[z].arena && M.zone[z].wx[0] == wx);
  ByteArray_Destroy(&copy);
  ByteArray_Destroy(&boot);
}

void OwZonesFrame(uint32_t inputs, const OwZonesHooks *hooks) {
  NormalFrame(inputs, hooks);
  if (M.frame == 50) {
    CheckZones();
    puts("join transfers ok (7 players in arena)");
    exit(0);
  }
}
#endif
