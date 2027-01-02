#ifndef OW_SAVEIO_H
#define OW_SAVEIO_H

// Open-world save file glue (ticket 022): saves/ow_<seed>/ in the data dir. Only an offline player or the online host
// reads or writes it; a joiner gets the host's save in the co-op start packet.
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

void OwSaveSetJoiner(bool joiner);                 // main.c: this machine joined a host's game.
void OwSaveChooseWorld(int rules, bool slopes);
void OwSaveChooseDifficulty(int difficulty);        // Over the save's own (ticket 223); -1 keeps the saved one.
int OwSaveChosenDifficulty(void);
const uint8_t *OwSaveStartBlob(size_t *size);      // Host: the valid save file's bytes (read once), or NULL.
bool OwSaveSetStartBlob(const uint8_t *p, size_t n);  // Joiner: the host's bytes from the start packet; false if invalid.
struct OwSaveData;
const struct OwSaveData *OwSavedPlayers(void);
uint8_t OwSaveRules2(void);
int OwSaveRules(void);  // Ticket 229: the loaded world's rules number, else a new world's (a joiner: the welcome packet's).
void OwSaveBoot(void);                             // In OwBoot, before the level loads: applies the save, if any.
void OwSaveBootDone(void);                         // In OwBoot, after the level loaded.
bool OwSaveSpawn(uint16_t *x, uint16_t *y);        // In OwSpawnPlayer: the saved position, during OwBoot only.
void OwSaveReset(void);                            // Forgets the loaded world, before another one starts.
bool OwSaveReady(void);                            // OwSaveWrite would write now.
bool OwSaveWrite(void);                            // Writes the file now (no-op unless in a level and not a joiner). False: not saved.
bool OwCheckChestSave(void);  // Script 27: reload world.dat and check the emptied chest.
void OwSaveTick(void);                             // Once per main loop pass: OwSaveWrite every 5 minutes.

#endif
