#ifndef OW_ENEMY_H
#define OW_ENEMY_H

// Open-world enemy HP (ticket 053): Goombas and green Koopas survive several hits.
// Per-slot HP lives in g_ow.spr_hp[12] (set, hit, clear) - see src/ow_enemy.c. The hooks
// that take HP are in src/smw_01.c (stomp) and src/smw_02.c (fireball); the HP table
// itself is ticket 040's OwEnemyBySprite (src/ow_spawn.h).
#include <stdint.h>
#include <stdbool.h>
#include "ow_mode.h"
#include "ow_edit.h"

// True for the two enemies this ticket hooks: Goomba (0x0F) and green Koopa (0x04).
bool OwEnemyHpHooked(uint8_t id);
// When a slot becomes alive with an OwEnemyDef sprite, set its HP from the table;
// when a slot's status goes to 0, clear its HP. Called every frame while in-level.
void OwEnemyHpStep(void);
bool OwToolAttack(uint8_t item, uint16_t *hits, OwToolRect box);
// A stomp landed on slot k (already decided a stomp by SMW's code): subtract 1 HP,
// bounce Mario, play the stomp sound and give the slot 16 frames of no-contact.
// Returns true when the hit was absorbed (HP left), false when SMW's own code should run.
void OwEnemyVillagerHit(uint8_t k, int damage);  // Ticket 160.
bool OwEnemyStompHit(uint8_t k);
// A fireball hit slot k: subtract 1 HP. Returns true when the hit was absorbed
// (HP left) and the fireball is removed, false when SMW's own code should run.
bool OwEnemyFireballHit(uint8_t k);

#endif