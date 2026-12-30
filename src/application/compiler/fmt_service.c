#include "application/compiler/fmt_service.h"
#include "application/ports/fs_port.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

/* ── text normalize (safe, file-level) ─────────────────── */

/* Normalize EOLs and exterior whitespace without truncating long lines or
 * changing the indentation or contents of string values. The lexer measures
 * each indentation tab as four spaces. Caller frees. */
char *fmt_service_normalize(const char *src, size_t src_len) {
  if (!src) {
    src = "";
    src_len = 0;
  }
  if (src_len > (SIZE_MAX - 4) / 4 || memchr(src, 0, src_len)) return NULL;
  char *out = malloc(src_len * 4 + 4);
  if (!out) return NULL;

  size_t i = 0, o = 0;
  int blank_run = 0;
  while (i < src_len) {
    size_t line_start = o;
    int leading = 1, escaped = 0;
    char quote = 0;
    while (i < src_len && src[i] != '\n' && src[i] != '\r') {
      char c = src[i++];
      if (c == '\t' && !quote) {
        int spaces = leading ? 4 : 2;
        while (spaces--) out[o++] = ' ';
      } else {
        out[o++] = c;
      }
      if (quote) {
        if (escaped) escaped = 0;
        else if (c == '\\') escaped = 1;
        else if (c == quote) quote = 0;
      } else if (c == '"') {
        quote = c;
      }
      if (c != ' ' && c != '\t') leading = 0;
    }
    if (i < src_len && src[i] == '\r') i++;
    if (i < src_len && src[i] == '\n') i++;

    /* Do not alter any contents in an unterminated quoted value. */
    if (!quote)
      while (o > line_start && (out[o - 1] == ' ' || out[o - 1] == '\t')) o--;
    if (o == line_start) {
      if (blank_run++) continue;
    } else {
      blank_run = 0;
    }
    out[o++] = '\n';
  }
  if (!o) out[o++] = '\n';
  while (o > 1 && out[o - 1] == '\n' && out[o - 2] == '\n') o--;
  out[o] = '\0';
  return out;
}

static int ends_with_cord(const char *name) {
  if (!name) return 0;
  size_t n = strlen(name);
  return n >= 5 && strcmp(name + n - 5, ".cord") == 0;
}

static int fmt_one_file(const char *path, int write_in_place, int check_only,
                        int *changed_out) {
  size_t len = 0;
  char *src = fs_read_file(path, &len);
  if (!src) {
    fprintf(stderr, "Error: cannot read '%s'\n", path);
    return 1;
  }

  if (memchr(src, 0, len)) {
    fprintf(stderr, "Error: NUL byte in source '%s'\n", path);
    free(src);
    return 1;
  }
  char *formatted = fmt_service_normalize(src, len);
  if (!formatted) {
    free(src);
    fprintf(stderr, "Error: out of memory formatting '%s'\n", path);
    return 1;
  }

  int changed = (strcmp(src, formatted) != 0);
  if (changed_out) *changed_out = changed;

  if (check_only) {
    if (changed) {
      fprintf(stderr, "would reformat: %s\n", path);
      free(src);
      free(formatted);
      return 1;
    }
    free(src);
    free(formatted);
    return 0;
  }

  if (write_in_place) {
    if (changed) {
      if (fs_write_file(path, formatted) != 0) {
        fprintf(stderr, "Error: cannot write '%s'\n", path);
        free(src);
        free(formatted);
        return 1;
      }
      printf("formatted %s\n", path);
    }
  } else {
    fputs(formatted, stdout);
  }

  free(src);
  free(formatted);
  return 0;
}

/* Recursively format .cord under dir. */
static int fmt_walk_dir(const char *dir, int write_in_place, int check_only,
                        int *any_would_change) {
  int rc = 0;

#ifdef _WIN32
  char pattern[MAX_PATH];
  snprintf(pattern, sizeof(pattern), "%s\\*", dir);
  WIN32_FIND_DATAA fd;
  HANDLE h = FindFirstFileA(pattern, &fd);
  if (h == INVALID_HANDLE_VALUE) return 0;

  do {
    if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0 ||
        (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
      continue;
    char *child = fs_join(dir, fd.cFileName);
    if (!child) continue;

    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
      /* skip node_modules / dist / .git */
      if (strcmp(fd.cFileName, "node_modules") != 0 &&
          strcmp(fd.cFileName, "dist") != 0 &&
          strcmp(fd.cFileName, ".git") != 0) {
        int sub = fmt_walk_dir(child, write_in_place, check_only,
                               any_would_change);
        if (sub != 0) rc = sub;
      }
    } else if (ends_with_cord(fd.cFileName)) {
      int changed = 0;
      int fr = fmt_one_file(child, write_in_place, check_only, &changed);
      if (changed && any_would_change) *any_would_change = 1;
      if (fr != 0) rc = fr;
    }
    free(child);
  } while (FindNextFileA(h, &fd));
  FindClose(h);
#else
  DIR *d = opendir(dir);
  if (!d) return 0;
  struct dirent *ent;
  while ((ent = readdir(d)) != NULL) {
    if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
      continue;
    char *child = fs_join(dir, ent->d_name);
    if (!child) continue;

    struct stat st;
    if (lstat(child, &st) != 0 || S_ISLNK(st.st_mode)) {
      free(child);
      continue;
    }
    if (S_ISDIR(st.st_mode)) {
      if (strcmp(ent->d_name, "node_modules") != 0 &&
          strcmp(ent->d_name, "dist") != 0 &&
          strcmp(ent->d_name, ".git") != 0) {
        int sub =
            fmt_walk_dir(child, write_in_place, check_only, any_would_change);
        if (sub != 0) rc = sub;
      }
    } else if (S_ISREG(st.st_mode) && ends_with_cord(ent->d_name)) {
      int changed = 0;
      int fr = fmt_one_file(child, write_in_place, check_only, &changed);
      if (changed && any_would_change) *any_would_change = 1;
      if (fr != 0) rc = fr;
    }
    free(child);
  }
  closedir(d);
#endif

  return rc;
}

int fmt_service_run(const char *path, int write_in_place, int check_only) {
  const char *p = path && *path ? path : ".";

  if (!fs_exists(p)) {
    fprintf(stderr, "Error: path not found: %s\n", p);
    return 1;
  }

  if (fs_is_dir(p)) {
    int any = 0;
    int rc = fmt_walk_dir(p, write_in_place, check_only, &any);
    if (check_only && any) return 1;
    return rc;
  }

  if (!ends_with_cord(p)) {
    fprintf(stderr, "Error: expected a .cord file or directory, got '%s'\n", p);
    return 1;
  }

  int changed = 0;
  int rc = fmt_one_file(p, write_in_place, check_only, &changed);
  if (check_only && changed) return 1;
  return rc;
}
