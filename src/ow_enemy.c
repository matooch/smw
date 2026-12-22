// Open-world enemy HP (ticket 053): Goombas and green Koopas need several hits.
//
// Hooks found (see the ticket):
// - Stomp decision for normal sprites: CheckPlayerToNormalSpriteColl_01A80F, src/smw_01.c:3369
//   (entry via CheckPlayerToNormalSpriteCollision, src/smw_01.c:3348). It checks Mario-vs-sprite
//   contact, then decides a stomp at src/smw_01.c:3398-3401; the stomp effects are
//   CheckPlayerToNormalSpriteColl_01A8D8 (sound 2 + BoostMarioSpeed + smoke, src/smw_01.c:3523),
//   CheckPlayerToNormalSpriteColl_01AB46 (stomp sound + points, src/smw_01.c:3626) and
//   SetStunnedTimer / status-2 kill. The no-contact counter used to separate two landings is
//   spr_decrementing_table154c[k]: set to 8 on any contact (src/smw_01.c:3393), checked at
//   src/smw_01.c:3391; the carry path already uses 16 for the same purpose.
// - Fireball versus normal sprite: CheckPlayerFireballToNormalSpriteCollision, src/smw_02.c:2547.
//   On contact it removes the fireball with ExtSpr05_MarioFireball_02A045 (src/smw_02.c:2519)
//   and then runs the kill logic (shell-spin kill at src/smw_02.c:2560-2577, or the fire-flower
//   conversion); when HP is left, the kill logic is skipped and the fireball removal stays.
//
// State: per-slot HP in g_ow.spr_hp[12] (OwSaveLoad + OwHash, so a rollback restores it).
// The 12 normal sprite slots are the ones ProcessNormalSprites walks; a slot becomes alive with
// status 8. Status 8 is also the status a fireball-flower conversion sets, so HP is only taken
// from slots that became alive with an OwEnemyDef sprite: tracked here by remembering the id a
// slot was given HP for, and re-arming HP when the id changes or the slot is reused.
//
// Deterministic (WORKFLOW rule 7): integers only; the HP comes from the ticket-040 table, no
// clock or random. Hooks are guarded by g_ow.active, so the normal game is unchanged.
#include <stdio.h>
#include <stdlib.h>
#include "ow_enemy.h"
#include "ow_mode.h"
#include "ow_items.h"
#include "ow_edit.h"
#include "ow_spawn.h"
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

bool OwEnemyHpHooked(uint8_t id) {
  return id == kOwSprGoomba || id == kOwSprKoopaGreen;
}

// The HP a slot gets when it becomes alive with `id`: the ticket-040 table value, or the
// SMW_OW_ENEMY_HP override. 0 means no HP state is tracked for the slot.
static uint8_t OwEnemyHpFor(uint8_t id) {
  int ov = EnemyHpOverride();
  if (ov > 0)
    return (uint8_t)ov;
  const OwEnemyDef *def = OwEnemyBySprite(id);
  return def ? def->hp : 0;
}

void OwEnemyHpStep(void) {
  if (!g_ow.active)
    return;
  for (int k = 0; k < kNormalSlots; k++) {
    uint8_t id = spr_spriteid[k];
    if (spr_current_status[k] <= 2 || !OwEnemyBySprite(id)) {
      for (int p = 0; p < 4; p++)
        g_ow.throws[p].boomerang.hits &= ~(1u << k);
      g_ow.spr_hp[k] = 0;  // Empty, initializing, dying or converted to a non-enemy.
    } else if (g_ow.spr_hp[k] == 0 && spr_current_status[k] == 8) {
      // The slot became alive with a registered enemy: give it HP from the table.
      g_ow.spr_hp[k] = OwEnemyHpFor(id);
    }
  }
}

// Only registered enemies in live normal slots participate. Player contexts
// and town actors never enter this loop.
static void OwEnemyToolHit(uint8_t k, int damage, bool player);

bool OwToolAttack(uint8_t item, uint16_t *hits, OwToolRect box) {
  const OwToolDef *tool = &OwItem(item)->tool;
  bool hit = false;
  for (int k = 0; k < kNormalSlots; k++) {
    if (spr_current_status[k] != 8 || !OwEnemyBySprite(spr_spriteid[k]))
      continue;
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
    OwEnemyToolHit(k, damage, true);
    hit = true;
    if (item == kOwItemHammer)
      break;
  }
  return hit;
}

void OwEnemyVillagerHit(uint8_t k, int damage) { OwEnemyToolHit(k, damage, false); }

static void OwEnemyToolHit(uint8_t k, int damage, bool player) {
  if (!g_ow.active || k >= kNormalSlots || spr_current_status[k] != 8 || !OwEnemyBySprite(spr_spriteid[k]))
    return;
  uint8_t id = spr_spriteid[k];
  int hp = g_ow.spr_hp[k] ? g_ow.spr_hp[k] : OwEnemyHpFor(id);
  int left = hp > damage ? hp - damage : 0;
  g_ow.spr_hp[k] = left || !player ? left : 1;  // OwFolkStep sees the last one as a player's kill; OwEnemyHpStep then clears it.
  io_sound_ch1 = 2;
  if (left) {
    spr_yspeed[k] = -16;
  } else {
    // Stock knock-away death and points (as in the fireball spin kill).
    spr_current_status[k] = 2;
    spr_yspeed[k] = -48;
    if (player) GivePoints(k, 4);
  }
  if (EnemyHpLog())
    printf("ow tool f%u k%d id %02x hp %d -> %d%s\n", g_ow.clock, k, id, hp, left, left ? "" : " killed"), fflush(stdout);
}

bool OwEnemyStompHit(uint8_t k) {
  if (!g_ow.active)
    return false;
  uint8_t id = spr_spriteid[k];
  if (!OwEnemyHpHooked(id) || spr_current_status[k] != 8)
    return false;
  uint8_t left = g_ow.spr_hp[k];
  if (left <= 1)
    return false;  // Last hit (or no HP tracked): let SMW's own kill run, unchanged.
  left -= 1;
  g_ow.spr_hp[k] = left;
  // Bounce Mario as a stomp does, play the stomp sound, and give the slot 16 frames of
  // no-contact so one landing is one hit. The enemy stays alive and walking.
  CheckPlayerToNormalSpriteColl_01A8D8(k);
  CheckPlayerToNormalSpriteColl_01AB46(k);
  spr_decrementing_table154c[k] = 16;
  if (EnemyHpLog())
    printf("ow enemy hit k%d id %02x hp %u\n", k, (unsigned)id, (unsigned)left), fflush(stdout);
  return true;
}

bool OwEnemyFireballHit(uint8_t k) {
  if (!g_ow.active)
    return false;
  uint8_t id = spr_spriteid[k];
  if (!OwEnemyHpHooked(id) || spr_current_status[k] != 8)
    return false;
  uint8_t left = g_ow.spr_hp[k];
  if (left <= 1)
    return false;  // Last hit: let SMW's own kill run, unchanged.
  left -= 1;
  g_ow.spr_hp[k] = left;
  if (EnemyHpLog())
    printf("ow enemy hit k%d id %02x hp %u\n", k, (unsigned)id, (unsigned)left), fflush(stdout);
  return true;
}