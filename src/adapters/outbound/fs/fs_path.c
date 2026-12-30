#include "adapters/outbound/fs/fs_internal.h"
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define PATH_SEP '\\'
#else
#include <unistd.h>
#define PATH_SEP '/'
#endif

char *fs_join(const char *a, const char *b) {
  size_t la = strlen(a);
  size_t lb = strlen(b);
  char *out = malloc(la + lb + 2);
  if (!out) return NULL;
  memcpy(out, a, la);
  if (la > 0 && a[la - 1] != '/' && a[la - 1] != '\\') {
    out[la] = PATH_SEP;
    memcpy(out + la + 1, b, lb + 1);
  } else {
    memcpy(out + la, b, lb + 1);
  }
  return out;
}
char *fs_cwd(void) {
  if (fs_memory_is_mounted()) return fs_memory_current_cwd();
  char buf[4096];
#ifdef _WIN32
  if (!_getcwd(buf, sizeof(buf))) return NULL;
#else
  if (!getcwd(buf, sizeof(buf))) return NULL;
#endif
  return strdup(buf);
}
char *fs_dirname(const char *path) {
  if (!path || !*path) return strdup(".");
  char *copy = strdup(path);
  if (!copy) return NULL;
  size_t len = strlen(copy);
  size_t minimum = 1;
#ifdef _WIN32
  if (len >= 3 && copy[1] == ':' &&
      (copy[2] == '/' || copy[2] == '\\')) minimum = 3;
#endif
  while (len > minimum && (copy[len - 1] == '/' || copy[len - 1] == '\\')) {
    copy[--len] = '\0';
  }
  char *slash = NULL;
  for (char *p = copy; *p; p++) {
    if (*p == '/' || *p == '\\') slash = p;
  }
  if (!slash) {
    free(copy);
    return strdup(".");
  }
#ifdef _WIN32
  if (slash == copy + 2 && copy[1] == ':') {
    slash[1] = '\0';
    return copy;
  }
#endif
  *slash = '\0';
  if (copy[0] == '\0') {
    free(copy);
    return strdup("/");
  }
  return copy;
}
char *fs_basename(const char *path) {
  if (!path || !*path) return strdup("");
  const char *base = path;
  for (const char *p = path; *p; p++) {
    if (*p == '/' || *p == '\\') base = p + 1;
  }
  return strdup(base);
}
char *fs_norm_path(const char *path) {
  if (fs_memory_is_mounted()) return fs_memory_norm_path(path);
  if (!path) return NULL;
  size_t len = strlen(path);
  char *out = malloc(len + 1);
  if (!out) return NULL;
  size_t o = 0;
  for (size_t i = 0; i < len; i++) {
    /* Remove only complete "." segments, never ".." or dots in names. */
    int segment_start = i == 0 || path[i-1] == '/' || path[i-1] == '\\';
    if (segment_start && path[i] == '.') {
      if (path[i+1] == '/' || path[i+1] == '\\') {
        i++;
        continue;
      }
      if (path[i+1] == '\0') continue;
    }
    out[o++] = path[i] == '\\' ? '/' : path[i];
  }
  if (o == 0 && len > 0) out[o++] = '.';
  out[o] = '\0';
  return out;
}
