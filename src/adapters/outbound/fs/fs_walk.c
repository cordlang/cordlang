#include "adapters/outbound/fs/fs_internal.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#endif

static int skip_entry(const char *name) {
  return strcmp(name, ".") == 0 || strcmp(name, "..") == 0 ||
         strcmp(name, "node_modules") == 0 || strcmp(name, ".git") == 0 ||
         strcmp(name, "dist") == 0;
}

static void emit_file(const char *root, const char *path,
                      void (*cb)(const char *, const char *, void *), void *ud) {
  size_t rl = strlen(root);
  const char *p = path;
  if (strncmp(path, root, rl) == 0) {
    p = path + rl;
    while (*p == '/' || *p == '\\') p++;
  }
  char *rel = strdup(p);
  if (!rel) return;
  for (char *q = rel; *q; q++) if (*q == '\\') *q = '/';
  cb(path, rel, ud);
  free(rel);
}

static int has_cord_extension(const char *name) {
  size_t n = strlen(name);
  if (n <= 5) return 0;
#ifdef _WIN32
  return _stricmp(name + n - 5, ".cord") == 0;
#else
  return strcmp(name + n - 5, ".cord") == 0;
#endif
}

#ifdef _WIN32
static void walk_cord_rec(const char *root, const char *dir,
                          void (*cb)(const char *, const char *, void *),
                          void *ud) {
  char *pattern = fs_join(dir, "*");
  if (!pattern) return;
  WIN32_FIND_DATAA fd;
  HANDLE h = FindFirstFileA(pattern, &fd);
  free(pattern);
  if (h == INVALID_HANDLE_VALUE) return;
  do {
    if (skip_entry(fd.cFileName) ||
        (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
    char *path = fs_join(dir, fd.cFileName);
    if (!path) continue;
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
      walk_cord_rec(root, path, cb, ud);
    else if (has_cord_extension(fd.cFileName))
      emit_file(root, path, cb, ud);
    free(path);
  } while (FindNextFileA(h, &fd));
  FindClose(h);
}
#else
static void walk_cord_rec(const char *root, const char *dir,
                          void (*cb)(const char *, const char *, void *),
                          void *ud) {
  DIR *d = opendir(dir);
  if (!d) return;
  struct dirent *ent;
  while ((ent = readdir(d)) != NULL) {
    if (skip_entry(ent->d_name)) continue;
    char *path = fs_join(dir, ent->d_name);
    if (!path) continue;
    struct stat sb;
    if (lstat(path, &sb) == 0) {
      if (S_ISDIR(sb.st_mode))
        walk_cord_rec(root, path, cb, ud);
      else if (S_ISREG(sb.st_mode) && has_cord_extension(ent->d_name))
        emit_file(root, path, cb, ud);
    }
    free(path);
  }
  closedir(d);
}
#endif
void fs_walk_cord(const char *root,
                  void (*cb)(const char *abs, const char *rel, void *ud),
                  void *ud) {
  if (fs_memory_is_mounted() || !root || !*root || !cb) return;
  walk_cord_rec(root, root, cb, ud);
}
