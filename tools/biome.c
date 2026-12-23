// Desktop launcher only. All filesystem and entropy access happens before simulation.
#include <SDL.h>
#include <dirent.h>
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>
#include "src/types.h"
#include "biome.h"

static char data[PATH_MAX], source[PATH_MAX];

static void Path(char *out, const char *dir, const char *name) {
  if (snprintf(out, PATH_MAX, "%s/%s", dir, name) >= PATH_MAX)
    Die("Data folder path too long.");
}

void BiomeResources(void) {
  // Resolve overrides before changing directory. SDL returns Contents/Resources in a Mac bundle.
  const char *override = getenv("BIOME_DATA_DIR");
  char *pref = override ? NULL : SDL_GetPrefPath("", BIOME_NAME);
  const char *dest = override ? override : pref;
  if (!dest || (mkdir(dest, 0700) && errno != EEXIST) || !realpath(dest, data))
    Die("Cannot open the Biome data folder.");
  SDL_free(pref);
  const char *old = getenv("SMW_DATA_DIR");
  if (old) {
    if (!realpath(old, source))
      source[0] = 0;
  } else if (getenv("HOME")) {
    Path(source, getenv("HOME"), "Library/Application Support/SMW");
  }
  struct stat a, b;
  if (!stat(source, &a) && !stat(data, &b) && a.st_dev == b.st_dev && a.st_ino == b.st_ino)
    Die("Choose a separate Biome data folder from SMW.");
  char *base = SDL_GetBasePath();
  if (!base || chdir(base))
    Die("Cannot open the program's resources folder.");
  SDL_free(base);
}

static struct timespec Modified(const struct stat *st) {
#ifdef __APPLE__
  return st->st_mtimespec;
#else
  return st->st_mtim;
#endif
}

static bool CopyFile(const char *from, const char *to) {
  FILE *in = fopen(from, "rb");
  if (!in)
    return false;
  FILE *out = fopen(to, "wbx");
  bool ok = out != NULL;
  char buf[16384];
  size_t n;
  while (ok && (n = fread(buf, 1, sizeof(buf), in)))
    ok = fwrite(buf, 1, n, out) == n;
  if (out) {
    // Keep imported worlds in their original last-played order.
    struct stat st;
    if (ok && !fflush(out) && !fstat(fileno(in), &st)) {
      struct timespec times[] = {{0, UTIME_OMIT}, Modified(&st)};
      futimens(fileno(out), times);
    } else {
      ok = false;
    }
    if (fclose(out) || ferror(in))
      ok = false;
    if (!ok)
      unlink(to);
  }
  fclose(in);
  return ok;
}

static void ImportWorlds(void);

void BiomeStorage(void) {
  char ini[PATH_MAX];
  Path(ini, data, "biome.ini");
  if (access(ini, F_OK) && !CopyFile("smw.ini", ini))
    Die("Cannot create biome.ini. Check the data folder permissions and the bundled smw.ini.");
  struct stat st;
  if (chdir(data) || (mkdir("saves", 0700) && errno != EEXIST) ||
      lstat("saves", &st) || !S_ISDIR(st.st_mode))
    Die("Cannot open the Biome saves folder.");
  ImportWorlds();
}

static bool World(const char *dir, const char *name, uint64_t *seed, struct stat *st) {
  char canonical[40], path[PATH_MAX], file[PATH_MAX];
  if (strncmp(name, "ow_", 3))
    return false;
  *seed = strtoull(name + 3, NULL, 10);
  snprintf(canonical, sizeof(canonical), "ow_%" PRIu64, *seed);
  if (strcmp(name, canonical)) {
    // The engine upgrades a local v4 file on first load. Prefer a newer folder if present.
    Path(path, dir, canonical);
    if (!lstat(path, st) || errno != ENOENT)
      return false;
    snprintf(canonical, sizeof(canonical), "ow_%" PRIu64 ".sav", *seed);
    Path(file, dir, name);
    return !strcmp(name, canonical) && !lstat(file, st) && S_ISREG(st->st_mode);
  }
  Path(path, dir, name);
  if (lstat(path, st) || !S_ISDIR(st->st_mode))
    return false;
  Path(file, path, "world.dat");
  if (lstat(file, st)) {
    Path(file, path, "world.bak");
    if (lstat(file, st))
      return false;
  }
  return S_ISREG(st->st_mode);
}

uint64_t BiomeDefaultSeed(void) {
  DIR *dir = opendir("saves");
  if (!dir)
    Die("Cannot read the Biome saves folder.");
  struct dirent *entry;
  uint64_t seed = 0, candidate;
  struct stat st;
  struct timespec latest = {0};
  bool found = false;
  while ((entry = readdir(dir))) {
    if (!World("saves", entry->d_name, &candidate, &st))
      continue;
    struct timespec modified = Modified(&st);
    if (!found || modified.tv_sec > latest.tv_sec ||
        (modified.tv_sec == latest.tv_sec && modified.tv_nsec > latest.tv_nsec)) {
      found = true;
      latest = modified;
      seed = candidate;
    }
  }
  closedir(dir);
  if (!found) {
    FILE *random = fopen("/dev/urandom", "rb");
    if (!random || fread(&seed, sizeof(seed), 1, random) != 1)
      Die("Cannot generate a world seed. Start with --open-world SEED.");
    fclose(random);
  }
  fprintf(stderr, "Biome: %s world %" PRIu64 "\n", found ? "continuing" : "new", seed);
  return seed;
}

// Reserve the destination exclusively and copy the commit marker last.
static bool CopyWorld(const char *old, const char *name) {
  char from[PATH_MAX], to[PATH_MAX], src[PATH_MAX], dst[PATH_MAX];
  Path(from, old, name);
  Path(to, "saves", name);
  // Skip collisions across both save formats.
  struct stat existing;
  size_t base = strcspn(name, ".");
  snprintf(dst, sizeof(dst), "saves/%.*s.sav", (int)base, name);
  if (!lstat(dst, &existing))
    return true;
  if (name[base]) {
    snprintf(dst, sizeof(dst), "saves/%.*s", (int)base, name);
    return !lstat(dst, &existing) || (errno == ENOENT && CopyFile(from, to));
  }
  if (mkdir(to, 0700))
    return errno == EEXIST;
  DIR *dir = opendir(from);
  if (!dir)
    return false;
  struct dirent *entry;
  bool ok = true;
  while (ok && (entry = readdir(dir))) {
    const char *file = entry->d_name;
    if (strcmp(file, "name.txt") && strcmp(file, "world.bak") && (strncmp(file, "r_", 2) ||
        strlen(file) < 6 || strcmp(file + strlen(file) - 4, ".dat")))
      continue;
    Path(src, from, file);
    Path(dst, to, file);
    struct stat st;
    ok = !lstat(src, &st) && S_ISREG(st.st_mode) && CopyFile(src, dst);
  }
  closedir(dir);
  Path(src, from, "world.dat");
  Path(dst, to, "world.dat");
  struct stat st;
  if (lstat(src, &st))
    return ok && errno == ENOENT;  // A recoverable backup-only world.
  return ok && S_ISREG(st.st_mode) && CopyFile(src, dst);
}

static void ImportWorlds(void) {
  if (!access(".import-checked", F_OK))
    return;
  char old[PATH_MAX];
  Path(old, source, "saves");
  DIR *dir = *source ? opendir(old) : NULL;
  if (dir) {
    struct dirent *entry;
    bool asked = false;
    while ((entry = readdir(dir))) {
      struct stat st;
      uint64_t seed;
      if (!World(old, entry->d_name, &seed, &st))
        continue;
      if (!asked) {
        const SDL_MessageBoxButtonData buttons[] = {
          {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Skip"},
          {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Copy worlds"},
        };
        SDL_MessageBoxData dialog = {SDL_MESSAGEBOX_INFORMATION, NULL, BIOME_NAME,
          "Copy your SMW worlds into Biome? Originals and existing Biome worlds will be left alone.",
          2, buttons, NULL};
        int choice = -1;
        if (SDL_ShowMessageBox(&dialog, &choice) || choice < 0) {
          closedir(dir);
          return;
        }
        if (!choice)
          break;
        asked = true;
      }
      if (!CopyWorld(old, entry->d_name))
        Warning("Could not copy an SMW world. The original is unchanged.");
    }
    closedir(dir);
  }
  FILE *marker = fopen(".import-checked", "wx");
  if (marker)
    fclose(marker);
}
