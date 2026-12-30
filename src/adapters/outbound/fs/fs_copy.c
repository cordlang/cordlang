#include "adapters/outbound/fs/fs_internal.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <windows.h>
#define mkdir_one(path) _mkdir(path)
#else
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#define mkdir_one(path) mkdir(path, 0755)
#endif

static int destination_link(const char *dst) {
#ifdef _WIN32
  DWORD attr = GetFileAttributesA(dst);
  return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_REPARSE_POINT);
#else
  struct stat st;
  return lstat(dst, &st) == 0 && S_ISLNK(st.st_mode);
#endif
}

static FILE *open_new_file(const char *path) {
#ifdef _WIN32
  int fd = _open(path, _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY,
                 _S_IREAD | _S_IWRITE);
  if (fd < 0) return NULL;
  FILE *f = _fdopen(fd, "wb");
  if (!f) _close(fd);
#else
  int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0666);
  if (fd < 0) return NULL;
  FILE *f = fdopen(fd, "wb");
  if (!f) close(fd);
#endif
  return f;
}

static int copy_file(const char *src, const char *dst, int exclusive) {
  if (fs_memory_is_mounted()) return -1;
  if (!src || !dst || destination_link(dst)) return -1;
  size_t len = 0;
  char *data = fs_read_file(src, &len);
  if (!data) return -1;

  /* Ensure parent directories exist (fs_write_file does this for text;
   * we need binary-safe write with exact length). */
  char *copy = strdup(dst);
  if (!copy) {
    free(data);
    return -1;
  }
  for (char *p = copy + 1; *p; p++) {
    if (*p == '/' || *p == '\\') {
      char saved = *p;
      *p = '\0';
      mkdir_one(copy);
      *p = saved;
    }
  }
  free(copy);

  FILE *f = exclusive ? open_new_file(dst) : fopen(dst, "wb");
  if (!f) {
    free(data);
    return -1;
  }
  size_t written = fwrite(data, 1, len, f);
  int closed = fclose(f);
  free(data);
  return written == len && closed == 0 ? 0 : -1;
}

int fs_copy_file(const char *src, const char *dst) { return copy_file(src, dst, 0); }

enum { COPY_REPLACE, COPY_PREFLIGHT, COPY_NEW };

#ifdef _WIN32
static int copy_tree(const char *src, const char *dst, int mode) {
  if (fs_memory_is_mounted()) return -1;
  if (!src || !dst || destination_link(dst)) return -1;
  if (!fs_is_dir(src)) return -1;
  if (fs_exists(dst) && !fs_is_dir(dst)) return -1;
  if (mode != COPY_PREFLIGHT && fs_mkdir_p(dst) != 0) return -1;

  char *pattern = fs_join(src, "*");
  if (!pattern) return -1;

  WIN32_FIND_DATAA fd;
  HANDLE h = FindFirstFileA(pattern, &fd);
  DWORD error = h == INVALID_HANDLE_VALUE ? GetLastError() : 0;
  free(pattern);
  if (h == INVALID_HANDLE_VALUE) return error == ERROR_FILE_NOT_FOUND ? 0 : -1;

  int rc = 0;
  do {
    if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
      continue;
    char *src_child = fs_join(src, fd.cFileName);
    char *dst_child = fs_join(dst, fd.cFileName);
    if (!src_child || !dst_child) {
      free(src_child);
      free(dst_child);
      rc = -1;
      break;
    }
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
      rc = -1; /* never recursively follow symlinks or junctions */
    } else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
      if (copy_tree(src_child, dst_child, mode) != 0) rc = -1;
    } else {
      if (mode == COPY_PREFLIGHT) {
        if (fs_exists(dst_child) || destination_link(dst_child)) rc = -1;
      } else if (copy_file(src_child, dst_child, mode == COPY_NEW) != 0) rc = -1;
    }
    free(src_child);
    free(dst_child);
    if (rc != 0) break;
  } while (FindNextFileA(h, &fd));

  if (rc == 0 && GetLastError() != ERROR_NO_MORE_FILES) rc = -1;
  FindClose(h);
  return rc;
}
#else
static int copy_tree(const char *src, const char *dst, int mode) {
  if (fs_memory_is_mounted()) return -1;
  if (!src || !dst || destination_link(dst)) return -1;
  if (!fs_is_dir(src)) return -1;
  if (fs_exists(dst) && !fs_is_dir(dst)) return -1;
  if (mode != COPY_PREFLIGHT && fs_mkdir_p(dst) != 0) return -1;

  DIR *d = opendir(src);
  if (!d) return -1;

  int rc = 0;
  struct dirent *ent;
  errno = 0;
  while ((ent = readdir(d)) != NULL) {
    if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
      continue;
    char *src_child = fs_join(src, ent->d_name);
    char *dst_child = fs_join(dst, ent->d_name);
    if (!src_child || !dst_child) {
      free(src_child);
      free(dst_child);
      rc = -1;
      break;
    }
    struct stat st;
    if (lstat(src_child, &st) != 0 || S_ISLNK(st.st_mode)) {
      rc = -1;
    } else if (S_ISDIR(st.st_mode)) {
      if (copy_tree(src_child, dst_child, mode) != 0) rc = -1;
    } else if (!S_ISREG(st.st_mode)) {
      rc = -1;
    } else if (mode == COPY_PREFLIGHT) {
      if (fs_exists(dst_child) || destination_link(dst_child)) rc = -1;
    } else if (copy_file(src_child, dst_child, mode == COPY_NEW) != 0) {
      rc = -1;
    }
    free(src_child);
    free(dst_child);
    if (rc != 0) break;
    errno = 0;
  }
  if (rc == 0 && errno != 0) rc = -1;
  closedir(d);
  return rc;
}
#endif

/* Resolve an existing directory, including junctions / symlinks, before any
 * writes. For a new destination inspect its nearest existing ancestor. */
static char *canonical_existing(const char *path) {
#ifdef _WIN32
  HANDLE h = CreateFileA(path, FILE_READ_ATTRIBUTES,
                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
  if (h == INVALID_HANDLE_VALUE) return NULL;
  /* ANSI NULL/0 sizing may exclude the NUL. Use a real wide buffer and
   * a physical volume identity; these are comparison keys, not reopen paths. */
  WCHAR initial[512], *wide = initial;
  DWORD cap = 512, flags = FILE_NAME_NORMALIZED | VOLUME_NAME_NT;
  DWORD n = GetFinalPathNameByHandleW(h, wide, cap, flags);
  if (n >= cap) {
    cap = n < 65536 ? n + 1 : 0;
    wide = cap ? malloc(cap * sizeof(*wide)) : NULL;
    n = wide ? GetFinalPathNameByHandleW(h, wide, cap, flags) : 0;
  }
  CloseHandle(h);
  int bytes = n && n < cap ?
      WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1, NULL, 0, NULL, NULL) : 0;
  char *out = bytes > 0 ? malloc((size_t)bytes) : NULL;
  if (out && !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1, out, bytes, NULL, NULL)) {
    free(out); out = NULL;
  }
  if (wide != initial) free(wide);
  return out;
#else
  return realpath(path, NULL);
#endif
}

static int is_separator(char c) {
#ifdef _WIN32
  return c == '/' || c == '\\';
#else
  return c == '/';
#endif
}

static int path_inside(const char *parent, const char *path) {
  size_t n = strlen(parent);
#ifdef _WIN32
  if (_strnicmp(parent, path, n) != 0) return 0;
#else
  if (strncmp(parent, path, n) != 0) return 0;
#endif
  return !path[n] || is_separator(path[n]) || is_separator(parent[n-1]);
}

char *fs_realpath(const char *path) {
  if (!path || !*path) return NULL;
  if (fs_memory_is_mounted())
    return fs_memory_path_exists(path) ? fs_memory_norm_path(path) : NULL;
  return canonical_existing(path);
}

int fs_path_within(const char *root, const char *path) {
  char *parent = fs_realpath(root);
  char *child = fs_realpath(path);
  int contained = 0;
  if (parent && child) {
    if (fs_memory_is_mounted()) {
      size_t n = strlen(parent);
      contained = strncmp(parent, child, n) == 0 &&
                  (!child[n] || child[n] == '/' || parent[n-1] == '/');
    } else {
      contained = path_inside(parent, child);
    }
  }
  free(parent);
  free(child);
  return contained;
}

static int copy_tree_checked(const char *src, const char *dst, int exclusive) {
  if (fs_memory_is_mounted() || !src || !dst || !*src || !*dst ||
      !fs_is_dir(src)) return -1;
  char *origin = canonical_existing(src);
  if (!origin) return -1;
  char *ancestor = strdup(dst);
  char *resolved = NULL;
  while (ancestor) {
    resolved = canonical_existing(ancestor);
    if (resolved) break;
    char *parent = fs_dirname(ancestor);
    if (parent && strcmp(parent, ancestor) == 0) {
      free(parent);
      break;
    }
    free(ancestor);
    ancestor = parent;
  }
  int allowed = resolved && ancestor && fs_is_dir(ancestor) &&
                !path_inside(origin, resolved);
  free(resolved);
  free(ancestor);
  if (allowed && exclusive && copy_tree(src, dst, COPY_PREFLIGHT) != 0) allowed = 0;
  if (allowed && fs_mkdir_p(dst) == 0) {
    /* Recheck newly created paths, especially inputs with ".." and aliases. */
    resolved = canonical_existing(dst);
    allowed = resolved && !path_inside(origin, resolved);
    free(resolved);
  } else {
    allowed = 0;
  }
  free(origin);
  return allowed ? copy_tree(src, dst, exclusive ? COPY_NEW : COPY_REPLACE) : -1;
}

int fs_copy_tree(const char *src, const char *dst) {
  return copy_tree_checked(src, dst, 0);
}

int fs_copy_tree_new(const char *src, const char *dst) {
  return copy_tree_checked(src, dst, 1);
}
