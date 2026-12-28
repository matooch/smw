#ifndef OW_BLOB_H
#define OW_BLOB_H

// 47-configuration blob autotile, pure integers. Pipeline mask order: bit0 N, 1 E, 2 S, 3 W, 4 NE, 5 SE, 6 SW, 7 NW.
// The game's ow_autotile.h order (N=1,NE=2,E=4,SE=8,S=16,SW=32,W=64,NW=128) is converted explicitly.
#include <stdbool.h>
#include <stdint.h>

uint8_t  OwBlobMask(bool n, bool e, bool s, bool w, bool ne, bool se, bool sw, bool nw);
uint8_t  OwBlobMaskFromGame(uint8_t game_bits);
uint8_t  OwBlobMaskToGame(uint8_t mask);
uint16_t OwBlobFrame(uint8_t mask, int32_t world_x, int32_t world_y); // config + 47 * variant(0..2)

#endif
