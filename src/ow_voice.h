#ifndef OW_VOICE_H
#define OW_VOICE_H

// Ticket 212: a villager makes a sound when they talk. Pure: integers only, no state of its
// own, so a rollback replay derives the same blips from g_ow.clock and the talk. The frame hook
// is OwVoiceStep in src/ow_mode.c, next to the talk handling in OwPlayerInput.
#include <stdint.h>
#include <stdbool.h>

enum { kOwVoiceBlips = 8, kOwVoiceStep = 6 };  // At most 8 blips per line; the clock is cut into 6-frame steps.

// Short stock sounds on io_sound_ch3, one per voice: the coin is too loud, these are not.
// 8 is the short confirmation blip the edit and plan menus already play (ow_edit.c, ow_plan_game.c);
// 42 is the short "blocked" click they play beside it (ow_mode.c:1209); 31 is the short hatched
// Yoshi's egg sound (smw_01.c PrepareToHatchNormalSpriteYoshiEgg, also ow_yoshi_game.c).
enum { kOwVoiceLow = 8, kOwVoiceMid = 31, kOwVoiceHigh = 42, kOwVoices = 3 };

// The sound number of a blip: 0 when this step is quiet. `line` 0 means not talking.
uint32_t OwVoice(uint32_t npc, uint8_t line, uint32_t clock);
// True when the line is a spoken page: a shop screen is not a talk.
bool OwVoiceLine(uint16_t line);

#endif