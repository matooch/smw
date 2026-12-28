#ifndef OW_ENEMY_H
#define OW_ENEMY_H

#include <stdint.h>
#include <stdbool.h>
#include "ow_mode.h"
#include "ow_edit.h"

// When a slot becomes alive with an OwEnemyDef sprite, set its HP from the table;
// when a slot's status goes to 0, clear its HP. Called every frame while in-level.
void OwEnemyHpStep(void);
bool OwToolAttack(int slot, uint8_t item, uint16_t *hits, OwToolRect box);
void OwSpriteContact(uint8_t k);
// After stock stomp/fire immunity checks: remaining HP, or -1 for stock rules.
int OwEnemyHit(uint8_t k, int damage, int player);
int OwEnemyMaxHp(uint8_t k);  // What slot k started with; 0: not one of the registered enemies.
int OwStompDamage(void);  // Of the loaded player.
void OwEnemyVillagerHit(uint8_t k, int damage);  // Ticket 160.

#endif
