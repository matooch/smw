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
void OwEnemyOut(uint8_t k, int player);  // Ticket 295: a shell (-1: the nearest player's), a star or Yoshi finished it. Call before its status changes.
int OwEnemyMaxHp(uint8_t k);  // What slot k started with; 0: not one of the registered enemies.
int OwStompDamage(void);  // Of the loaded player.
enum { kFrostBombFrames = 180, kIceBallFrames = 60 };
// Ticket 265: for so many frames it stands still and harms nobody; blows still count.
void OwFreeze(uint8_t k, int frames);
bool OwIceBall(uint8_t ball);  // Ticket 267: whether this fireball is one of ice.
void OwFreezeBlast(OwToolRect box);  // A frost bomb. box as the bomb's own in OwToolAttack.
void OwEnemyVillagerHit(uint8_t k, int damage);  // Ticket 160.

#endif
