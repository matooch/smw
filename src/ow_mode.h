#ifndef OW_MODE_H
#define OW_MODE_H

// Open-world mode (ticket 004). --open-world SEED stores the seed and boots straight
// into one fixed level, skipping title, file select, player select and the overworld
// map. See src/ow_mode.c and docs/open-world/spikes/S1-boot-into-level.md.
#include <stdint.h>
#include <stdbool.h>

extern bool g_ow_active;      // True once --open-world was parsed.
extern uint64_t g_ow_seed;    // The seed for later tickets; not used yet.
void OwBoot(void);            // Runs the whole boot-to-level sequence once.
void OwBootStep(void);        // Per-frame hook: runs OwBoot on the first frame.

#endif
