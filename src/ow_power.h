#ifndef OW_POWER_H
#define OW_POWER_H

// Ticket 124: powerups act on the world. The fireball hook, called every frame
// from ExtSpr05_MarioFireball (src/smw_02.c) with that extended sprite slot.
// Melts the SNOW/ICE tiles under, ahead of and below the fireball's collision
// point and removes the fireball the way a wall hit does. Returns true when the
// fireball was removed (the caller must return at once); a no-op outside the
// open world (g_ow.active false).
#include <stdbool.h>
#include <stdint.h>

bool OwFireballWorld(uint8_t k);

#endif