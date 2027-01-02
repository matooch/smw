// Persistent player profile identity for dedicated servers.
// Each player gets a 256-bit credential that identifies them across sessions,
// independent of their display username which can change.

#pragma once

#include "types.h"

#define COOP_PROFILE_CREDENTIAL_SIZE 32
#define COOP_PROFILE_USERNAME_MAX 63
#define COOP_PROFILE_MAGIC 0x534D5750  // "SMWP"
#define COOP_PROFILE_VERSION 1

#define COOP_PROFILE_MAX 1024  // Freed profiles can still own seats in other worlds or have bans.
#define COOP_PROFILE_RECORD_SIZE (COOP_PROFILE_CREDENTIAL_SIZE + COOP_PROFILE_USERNAME_MAX + 1 + 8)

typedef struct {
  uint8 credential[COOP_PROFILE_CREDENTIAL_SIZE];
  char username[COOP_PROFILE_USERNAME_MAX + 1];
  uint64 profile_id;
  bool guest;  // Not in a world yet: never written, and forgotten when the connection goes.
} CoopProfile;

typedef struct {
  CoopProfile profiles[COOP_PROFILE_MAX];
  int count;
  bool dirty;
} CoopProfileStore;

bool CoopReplaceBytes(const char *path, const uint8 *data, size_t size);

// Generate a random 256-bit credential. Returns false if no entropy source is available.
bool CoopGenerateCredential(uint8 credential[COOP_PROFILE_CREDENTIAL_SIZE]);

// Validate a username: non-empty, printable ASCII, at most COOP_PROFILE_USERNAME_MAX characters.
bool CoopValidateUsername(const char *username);

// Load the profile store from path into store. A missing or corrupt file leaves store empty; it is
// never treated as fatal, but the caller may log why loading produced nothing.
void CoopLoadProfileStore(CoopProfileStore *store, const char *path);

// Save the profile store to path atomically (write temp, fsync, rename). Returns false on failure.
bool CoopSaveProfileStore(const CoopProfileStore *store, const char *path);

// Find a profile by credential, or NULL.
const CoopProfile *CoopFindProfileByCredential(const CoopProfileStore *store, const uint8 credential[COOP_PROFILE_CREDENTIAL_SIZE]);

// Find a profile by its server-assigned ID, or NULL.
const CoopProfile *CoopFindProfileById(const CoopProfileStore *store, uint64 profile_id);

// Find the profile for credential, creating a guest with a fresh ID when absent. The display username
// is updated when a valid, different one is given. Returns NULL when the store is full or the
// inputs are invalid.
const CoopProfile *CoopUpsertProfile(CoopProfileStore *store, const uint8 credential[COOP_PROFILE_CREDENTIAL_SIZE], const char *username);

// Forget the guest at index. Pointers into the store are stale afterwards.
void CoopForgetProfile(CoopProfileStore *store, int index);

// Change the display username of the profile for credential. Returns false if the credential is
// unknown or the username is invalid. The profile ID never changes.
bool CoopUpdateProfileUsername(CoopProfileStore *store, const uint8 credential[COOP_PROFILE_CREDENTIAL_SIZE], const char *username);