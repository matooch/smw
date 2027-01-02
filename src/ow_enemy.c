// Registered enemies share the rollback-tracked g_ow.spr_hp across tools,
// stomps and fireballs. Stock collision code decides which hits are legal.
#include <stdio.h>
#include <stdlib.h>
#include "ow_enemy.h"
#include "ow_yoshi_game.h"
#include "ow_zones.h"
#include "ow_arena.h"
#include "ow_mode.h"
#include "ow_items.h"
#include "ow_loot.h"
#include "ow_edit.h"
#include "ow_spawn.h"
#include "ow_raid.h"
#include "ow_rng.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"
#include "snes/snes.h"

// SMW_OW_LOG=1: log every HP hit (the same switch as the spawn and hurt logs).
static int EnemyHpLog(void) {
  static int enabled = -1;
  if (enabled < 0)
    enabled = getenv("SMW_OW_LOG") != NULL;
  return enabled;
}

// SMW_OW_ENEMY_HP=n: debug override for every enemy's HP (the ticket's acceptance test uses 3).
static int EnemyHpOverride(void) {
  static int hp = -1;
  if (hp < 0) {
    const char *s = getenv("SMW_OW_ENEMY_HP");
    hp = s ? atoi(s) : 0;
  }
  return hp;
}

// The 12 normal sprite slots, the range ProcessNormalSprites walks.
enum { kNormalSlots = 12 };

// The HP a slot gets when it becomes alive with `id`: the ticket-040 table value, or the
// SMW_OW_ENEMY_HP override. 0 means no HP state is tracked for the slot.
static uint8_t OwEnemyHpFor(uint8_t id) {
  int ov = EnemyHpOverride();
  if (ov > 0)
    return (uint8_t)ov;
  const OwEnemyDef *def = OwEnemyBySprite(id);
  return def ? def->hp : 0;
}

int OwEnemyMaxHp(uint8_t k) {
  if (g_ow.raider[k].member == 1)  // shortcut: a stronghold won during a raid moves this by a few HP; keep the raid's own keys if that ever shows.
    return OwRaidCaptainHp(__builtin_popcount(g_ow.story.beaten));
  return OwEnemyHpFor(spr_spriteid[k]);
}

void OwEnemyHpStep(void) {
  if (!g_ow.active)
    return;
  for (int k = 0; k < kNormalSlots; k++) {
    uint8_t id = spr_spriteid[k];
    OwRewardStep(&g_ow.spr_paid, k, spr_current_status[k]);
    if (!spr_current_status[k]) g_ow.spr_wild &= ~(1u << k);
    if (spr_current_status[k] != 8 || !OwEnemyBySprite(id)) g_ow.frozen[k] = 0;
    else if (g_ow.frozen[k]) g_ow.frozen[k]--;
    if (spr_current_status[k] <= 2 || !OwEnemyBySprite(id)) {
      for (int p = 0; p < kOwPlayers; p++)
        g_ow.throws[p].boomerang.hits &= ~(1u << k);
      // A raid captain already has his bonus HP before stock initialization.
      if (spr_current_status[k] != 1 || g_ow.raider[k].member != 1)
        g_ow.spr_hp[k] = 0;
    } else if (g_ow.spr_hp[k] == 0 && spr_current_status[k] == 8) {
      // The slot became alive with a registered enemy: give it HP from the table.
      g_ow.spr_hp[k] = OwEnemyHpFor(id);
    }
  }
}

static void RewardKill(int player, uint8_t k) {
  if (!OwClaimReward(&g_ow.spr_paid, k)) return;
  const OwEnemyDef *def = OwEnemyBySprite(spr_spriteid[k]);
  g_ow.coins[player] += def->coins;
  if (OwItem(def->item)->kind != kKindNone && (g_ow.ghost[k] || OwHash3(g_ow.seed, g_ow.spawns, k) % def->odds == 0))  // Those of a haunted home always leave a wisp.
    OwGive(player, def->item, def->quantity);
  if (g_ow.spr_wild >> k & 1 && !g_ow.arena) {
    OwLoot more = OwLootRoll(OwHash3(g_ow.seed + 277, g_ow.spawns, k), def->hp, g_ow.window_y0 + (((int16)GetSprYPos(k) + 8) >> 4));
    g_ow.coins[player] += more.coins;
    if (more.item) OwGive(player, more.item, more.count);
    if (EnemyHpLog() && (more.item || more.coins))
      printf("ow loot f%u p%d id %02x: %d %s\n", g_ow.clock, OwZonePlayer(player), spr_spriteid[k], more.coins + more.count, more.coins ? "COINS" : OwItem(more.item)->name), fflush(stdout);
  }
  // Ticket 232: everyone here who was asked for this enemy is that much further.
  for (int s = 0, n = g_simultaneous_coop ? OwZoneSlots() : 1; s < n; s++) {
    int p = OwZonePlayer(s);
    if (OwQuestDefeat(&g_ow.quests, g_ow.seed, p, spr_spriteid[k])) io_sound_ch3 = 0x29;  // The "correct" jingle.
    for (int i = 0; getenv("SMW_OW_LOG") && i < kQuestSlots; i++) {
      const OwQuestEntry *e = &g_ow.quests.e[p][i];
      char text[32];
      if (!e->used || !OwQuestCounts(OwQuestOf(g_ow.seed, e), spr_spriteid[k])) continue;
      OwQuestShort(OwQuestOf(g_ow.seed, e), e->count, text, sizeof(text));
      printf("ow quest p%d %s\n", p, text), fflush(stdout);
    }
  }
}

// shortcut: nobody remembers who kicked a shell, so the nearest player gets the reward; remember the kicker if friends complain.
static int NearestSlot(uint8_t k) {
  int best = 0, least = 1 << 20;
  for (int s = 0, n = g_simultaneous_coop ? OwZoneSlots() : 1; s < n; s++) {
    int far = abs((int16)(*(uint16 *)SmwPlayerCtxByte(s, &player_xpos) - GetSprXPos(k))) + abs((int16)(*(uint16 *)SmwPlayerCtxByte(s, &player_ypos) - GetSprYPos(k)));
    if (far < least) least = far, best = s;
  }
  return best;
}

void OwEnemyOut(uint8_t k, int player) {
  if (!g_ow.active || g_ow.arena || k >= kNormalSlots || !OwEnemyBySprite(spr_spriteid[k])) return;
  RewardKill(player < 0 ? NearestSlot(k) : player, k);
  if (EnemyHpLog()) printf("ow enemy out f%u k%d id %02x\n", g_ow.clock, k, spr_spriteid[k]), fflush(stdout);
}

// Only registered enemies in live normal slots participate. Player contexts
// and town actors never enter this loop.
static void OwEnemyToolHit(uint8_t k, int damage, int player);

bool OwToolAttack(int slot, uint8_t item, uint16_t *hits, OwToolRect box) {
  const OwToolDef *tool = &OwItem(item)->tool;
  bool hit = OwBossToolHit(slot, item, box.x, box.y, box.w, box.h);
  for (int k = 0; k < kNormalSlots; k++) {
    if ((spr_current_status[k] != 8 && spr_current_status[k] != 9) || !OwEnemyBySprite(spr_spriteid[k]))
      continue;  // Ticket 210: an enemy that is down (9) counts too.
    CollInfo ci;
    StandardSpriteToSpriteCollisionChecks_GetSpriteClippingA(k, &ci);
    int x = (int16)(ci.r4 | ci.r10 << 8), y = (int16)(ci.r5 | ci.r11 << 8);
    if (x >= box.x + box.w || x + ci.r6 <= box.x || y >= box.y + box.h || y + ci.r7 <= box.y)
      continue;
    if (item == kOwItemBomb && !OwInBlast(x + ci.r6 / 2 - (box.x + 32), y + ci.r7 / 2 - (box.y + 32)))
      continue;
    int damage = OwSwingDamage(tool, hits, k);
    if (!damage)
      continue;
    if (tool->knockback) {
      spr_xspeed[k] = x + ci.r6 / 2 < player_xpos + 8 ? -tool->knockback : tool->knockback;
      spr_table157c[k] = (int8)spr_xspeed[k] < 0;
    }
    OwEnemyToolHit(k, damage, slot);
    hit = true;
    if (item == kOwItemHammer || item == kOwItemSlingshot)
      break;
  }
  return hit;
}

void OwEnemyVillagerHit(uint8_t k, int damage) { OwEnemyToolHit(k, damage, -1); }

static void OwEnemyToolHit(uint8_t k, int damage, int player) {
  if (!g_ow.active || k >= kNormalSlots || !OwEnemyBySprite(spr_spriteid[k]))
    return;
  int down = spr_current_status[k] == 9 && player >= 0;  // Ticket 210: a tool also hits an enemy that is down; a villager's blow (player -1) keeps to 8.
  if (spr_current_status[k] != 8 && !down)
    return;
  uint8_t id = spr_spriteid[k];
  if (player >= 0 && OwGhost(id) && OwWears(&g_ow.inv[player], kOwItemGhostLamp)) damage *= 2;
  int hp = g_ow.spr_hp[k] ? g_ow.spr_hp[k] : OwEnemyHpFor(id);
  int left = down || hp <= damage ? 0 : hp - damage;  // One that is down dies from one hit.
  g_ow.spr_hp[k] = left || player < 0 ? left : 1;  // OwFolkStep sees the last one as a player's kill; OwEnemyHpStep then clears it.
  io_sound_ch1 = 2;
  if (left) {
    spr_yspeed[k] = -16;
  } else {
    // Stock knock-away death and points (as in the fireball spin kill).
    spr_current_status[k] = 2;
    spr_yspeed[k] = -48;
    if (player >= 0) {
      RewardKill(player, k);
      GivePoints(k, 4);
    }
  }
  if (EnemyHpLog())
    printf("ow tool f%u k%d id %02x hp %d -> %d%s\n", g_ow.clock, k, id, hp, left, left ? "" : " killed"), fflush(stdout);
}

void OwFreeze(uint8_t k, int frames) {
  if (g_ow.arena || spr_current_status[k] != 8 || !OwEnemyBySprite(spr_spriteid[k])) return;  // A boss room's helpers belong to its fight.
  if (g_ow.frozen[k] < frames) g_ow.frozen[k] = frames;
  if (EnemyHpLog())
    printf("ow freeze f%u k%d id %02x for %d\n", g_ow.clock, k, spr_spriteid[k], g_ow.frozen[k]), fflush(stdout);
}

bool OwIceBall(uint8_t ball) { return g_ow.active && g_ow.inv[SmwCoopFireballOwner(ball)].equip == kOwItemIceFlower; }

void OwFreezeBlast(OwToolRect box) {
  for (int k = 0; k < kNormalSlots; k++) {
    CollInfo ci;
    if (spr_current_status[k] != 8) continue;
    StandardSpriteToSpriteCollisionChecks_GetSpriteClippingA(k, &ci);
    int x = (int16)(ci.r4 | ci.r10 << 8), y = (int16)(ci.r5 | ci.r11 << 8);
    if (x < box.x + box.w && x + ci.r6 > box.x && y < box.y + box.h && y + ci.r7 > box.y &&
        OwInBlast(x + ci.r6 / 2 - (box.x + 32), y + ci.r7 / 2 - (box.y + 32)))
      OwFreeze(k, kFrostBombFrames);
  }
}

void OwSpriteContact(uint8_t k) {
  if (g_ow.active && g_ow.frozen[k]) return;
  if (g_ow.active)
    OwPlayerHurt(OwArenaLava() || OwArenaRoof() ? OwArenaTouch() : spr_spriteid[k] == 0x6F && OwWears(&g_ow.inv[SmwPlayerCtxLoaded()], kOwItemFrostCharm) ?
                 OwContactDamage(0x6F) / 2 : OwContactDamage(spr_spriteid[k]));  // Some of what flies there is heavy.
  else
    DamagePlayer_Hurt();
}

int OwStompDamage(void) {
  if (!g_ow.active) return 1;
  return 1 + OwWears(&g_ow.inv[SmwPlayerCtxLoaded()], kOwItemHeavyBoots) + OwRidingTrait(kYoshiStrong);
}

int OwEnemyHit(uint8_t k, int damage, int player) {
  if (!g_ow.active || spr_current_status[k] != 8 || !OwEnemyBySprite(spr_spriteid[k]))
    return -1;
  uint8_t id = spr_spriteid[k];
  if (OwGhost(id)) return 1;  // Tools only.
  // A collision can occur before the first HP step for a newly spawned slot.
  int hp = g_ow.spr_hp[k] ? g_ow.spr_hp[k] : OwEnemyHpFor(id);
  hp = hp > damage ? hp - damage : 0;
  g_ow.spr_hp[k] = hp;
  if (!hp) RewardKill(player, k);
  if (EnemyHpLog())
    printf("ow enemy hit k%d id %02x hp %d\n", k, id, hp), fflush(stdout);
  return hp;
}
