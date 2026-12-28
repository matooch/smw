#ifndef OW_DISK_H
#define OW_DISK_H
#include "ow_save.h"

// Disk state belongs to the host only. A backup is a complete, independent SMWBN bundle.
typedef struct OwDisk {
  char dir[96];
  enum { kDiskEmpty, kDiskCurrent, kDiskBackup, kDiskBlocked } source;
  bool (*stop)(void);  // Tests simulate process exit after a filesystem step.
} OwDisk;

// NULL with size zero for missing, nonzero for unreadable.
uint8_t *OwDiskReadBytes(const char *path, size_t *size);
// Caller owns the bundle, parsed data and store. Start with an empty store.
uint8_t *OwDiskLoad(OwDisk *disk, uint64_t seed, size_t *size, OwSaveData *data, OwWorldEdits *store);
// Supplies the region list from the previous manifest and the changed regions. Never clears dirty flags.
bool OwDiskSave(OwDisk *disk, OwSaveData *data, const OwWorldEdits *store, const OwPend *pend,
                uint32_t np, int32_t (*changed)[2], uint32_t count);
#endif
