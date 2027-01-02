#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#include <io.h>
// types.h defines its own; see coop.c.
#undef FORCEINLINE
#undef LOBYTE
#undef HIBYTE
#undef LOWORD
#undef HIWORD
#undef near
#undef far
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "coop_profile.h"

static void WriteU32(uint8 *b, uint32 v) {
  for (int i = 0; i < 4; i++)
    b[i] = v >> 8 * i;
}

static uint32 ReadU32(const uint8 *b) {
  return (uint32)b[0] | (uint32)b[1] << 8 | (uint32)b[2] << 16 | (uint32)b[3] << 24;
}

static void WriteU64(uint8 *b, uint64 v) {
  for (int i = 0; i < 8; i++)
    b[i] = v >> 8 * i;
}

static uint64 ReadU64(const uint8 *b) {
  uint64 v = 0;
  for (int i = 0; i < 8; i++)
    v |= (uint64)b[i] << (8 * i);
  return v;
}

static bool ReadProfileBytes(const char *path, uint8 **out, size_t *size) {
  FILE *f = fopen(path, "rb");
  if (!f)
    return false;
  long length = fseek(f, 0, SEEK_END) ? -1 : ftell(f);
  if (length < 8 || length > 8 + COOP_PROFILE_MAX * COOP_PROFILE_RECORD_SIZE || fseek(f, 0, SEEK_SET)) {
    fclose(f);
    return false;
  }
  *size = (size_t)length;
  uint8 *data = malloc(*size);
  if (!data) {
    fclose(f);
    return false;
  }
  bool ok = fread(data, 1, *size, f) == *size;
  fclose(f);
  if (!ok) {
    free(data);
    return false;
  }
  *out = data;
  return true;
}

bool CoopReplaceBytes(const char *path, const uint8 *data, size_t size) {
  char temp[1024];
  if (snprintf(temp, sizeof temp, "%s.tmp", path) >= (int)sizeof temp)
    return false;
  FILE *f = fopen(temp, "wb");
  if (!f)
    return false;
#if !defined(_WIN32)
  if (fchmod(fileno(f), 0600)) {  // Owner only: these files hold passwords, credentials and addresses.
    fclose(f);
    remove(temp);
    return false;
  }
#endif
  bool ok = fwrite(data, 1, size, f) == size && fflush(f) == 0;
#if defined(_WIN32)
  if (ok)
    ok = _commit(fileno(f)) == 0;
#else
  if (ok)
    ok = fsync(fileno(f)) == 0;
#endif
  fclose(f);
  if (!ok) {
    remove(temp);
    return false;
  }
#if defined(_WIN32)
  if (!MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING))
    ok = false;
#else
  if (rename(temp, path))
    ok = false;
#endif
  if (!ok)
    remove(temp);
  return ok;
}

bool CoopGenerateCredential(uint8 credential[COOP_PROFILE_CREDENTIAL_SIZE]) {
#if defined(_WIN32)
  HMODULE bcrypt = LoadLibraryA("advapi32.dll");
  if (!bcrypt)
    return false;
  typedef BOOLEAN(WINAPI * RtlGenRandomFn)(PVOID, ULONG);
  RtlGenRandomFn gen = (RtlGenRandomFn)GetProcAddress(bcrypt, "SystemFunction036");
  if (!gen) {
    FreeLibrary(bcrypt);
    return false;
  }
  BOOL ok = gen(credential, COOP_PROFILE_CREDENTIAL_SIZE);
  FreeLibrary(bcrypt);
  return !!ok;
#else
  FILE *f = fopen("/dev/urandom", "rb");
  if (!f)
    return false;
  bool ok = fread(credential, 1, COOP_PROFILE_CREDENTIAL_SIZE, f) == COOP_PROFILE_CREDENTIAL_SIZE;
  fclose(f);
  return ok;
#endif
}

bool CoopValidateUsername(const char *name) {
  if (!name)
    return false;
  size_t len = strlen(name);
  if (!len || len > COOP_PROFILE_USERNAME_MAX)
    return false;
  for (size_t i = 0; i < len; i++)
    if (name[i] < 32 || name[i] > 126)
      return false;
  return true;
}

static size_t WriteStore(uint8 *b, const CoopProfileStore *store) {
  uint8 *r = b + 8;
  WriteU32(b, COOP_PROFILE_MAGIC);
  WriteU32(b + 4, COOP_PROFILE_VERSION);
  for (int i = 0; i < store->count; i++) {
    const CoopProfile *p = &store->profiles[i];
    if (p->guest) continue;
    memcpy(r, p->credential, COOP_PROFILE_CREDENTIAL_SIZE);
    memcpy(r + COOP_PROFILE_CREDENTIAL_SIZE, p->username, COOP_PROFILE_USERNAME_MAX + 1);
    WriteU64(r + COOP_PROFILE_CREDENTIAL_SIZE + COOP_PROFILE_USERNAME_MAX + 1, p->profile_id);
    r += COOP_PROFILE_RECORD_SIZE;
  }
  return r - b;
}

static bool ReadStore(uint8 *b, size_t size, CoopProfileStore *store) {
  if (size < 8 || ReadU32(b) != COOP_PROFILE_MAGIC || ReadU32(b + 4) != COOP_PROFILE_VERSION)
    return false;
  size_t count = (size - 8) / COOP_PROFILE_RECORD_SIZE;
  if (!count || count > COOP_PROFILE_MAX || (size - 8) % COOP_PROFILE_RECORD_SIZE)
    return false;
  store->count = 0;
  store->dirty = false;
  for (size_t i = 0; i < count; i++) {
    const uint8 *r = b + 8 + i * COOP_PROFILE_RECORD_SIZE;
    CoopProfile *p = &store->profiles[store->count];
    memcpy(p->credential, r, COOP_PROFILE_CREDENTIAL_SIZE);
    memcpy(p->username, r + COOP_PROFILE_CREDENTIAL_SIZE, COOP_PROFILE_USERNAME_MAX + 1);
    static const uint8 zero[COOP_PROFILE_CREDENTIAL_SIZE] = {0};
    p->guest = false;
    p->profile_id = ReadU64(r + COOP_PROFILE_CREDENTIAL_SIZE + COOP_PROFILE_USERNAME_MAX + 1);
    if (!p->profile_id || p->username[COOP_PROFILE_USERNAME_MAX] || !CoopValidateUsername(p->username) ||
        !memcmp(p->credential, zero, sizeof(zero)) || CoopFindProfileById(store, p->profile_id) ||
        CoopFindProfileByCredential(store, p->credential)) {
      store->count = 0;
      return false;
    }
    store->count++;
  }
  return true;
}

void CoopLoadProfileStore(CoopProfileStore *store, const char *path) {
  store->count = 0;
  store->dirty = false;
  uint8 *data = NULL;
  size_t size = 0;
  if (ReadProfileBytes(path, &data, &size) && ReadStore(data, size, store))
    store->dirty = false;
  else {
    store->count = 0;
    store->dirty = false;
  }
  free(data);
}

bool CoopSaveProfileStore(const CoopProfileStore *store, const char *path) {
  uint8 *data = malloc(8 + COOP_PROFILE_MAX * COOP_PROFILE_RECORD_SIZE);
  if (!data)
    return false;
  size_t size = WriteStore(data, store);
  bool ok = size == 8 || CoopReplaceBytes(path, data, size);  // Only guests: nothing to keep.
  free(data);
  return ok;
}

const CoopProfile *CoopFindProfileByCredential(const CoopProfileStore *store, const uint8 credential[COOP_PROFILE_CREDENTIAL_SIZE]) {
  for (int i = 0; i < store->count; i++)
    if (!memcmp(store->profiles[i].credential, credential, COOP_PROFILE_CREDENTIAL_SIZE))
      return &store->profiles[i];
  return NULL;
}

const CoopProfile *CoopFindProfileById(const CoopProfileStore *store, uint64 profile_id) {
  for (int i = 0; i < store->count; i++)
    if (store->profiles[i].profile_id == profile_id)
      return &store->profiles[i];
  return NULL;
}

static uint64 NewProfileId(const CoopProfileStore *store) {
  uint64 id;
  do {
    uint8 bytes[COOP_PROFILE_CREDENTIAL_SIZE];
    if (!CoopGenerateCredential(bytes))
      return 0;
    id = 0;
    for (int i = 0; i < 8; i++)
      id |= (uint64)bytes[i] << (8 * i);
  } while (id == 0 || CoopFindProfileById(store, id));
  return id;
}

const CoopProfile *CoopUpsertProfile(CoopProfileStore *store, const uint8 credential[COOP_PROFILE_CREDENTIAL_SIZE], const char *username) {
  CoopProfile *existing = (CoopProfile *)CoopFindProfileByCredential(store, credential);
  if (existing) {
    if (CoopValidateUsername(username) && strcmp(existing->username, username)) {
      memcpy(existing->username, username, strlen(username) + 1);
      store->dirty = true;
    }
    return existing;
  }
  if (store->count >= COOP_PROFILE_MAX || !CoopValidateUsername(username))
    return NULL;
  uint64 id = NewProfileId(store);
  if (!id)
    return NULL;
  CoopProfile *p = &store->profiles[store->count++];
  memcpy(p->credential, credential, COOP_PROFILE_CREDENTIAL_SIZE);
  memset(p->username, 0, sizeof p->username);
  memcpy(p->username, username, strlen(username));
  p->profile_id = id;
  p->guest = true;
  store->dirty = true;
  return p;
}

void CoopForgetProfile(CoopProfileStore *store, int index) {
  store->profiles[index] = store->profiles[--store->count];
}

bool CoopUpdateProfileUsername(CoopProfileStore *store, const uint8 credential[COOP_PROFILE_CREDENTIAL_SIZE], const char *username) {
  if (!CoopValidateUsername(username))
    return false;
  CoopProfile *p = (CoopProfile *)CoopFindProfileByCredential(store, credential);
  if (!p)
    return false;
  if (!strcmp(p->username, username))
    return true;
  memcpy(p->username, username, strlen(username) + 1);
  store->dirty = true;
  return true;
}
