#include "application/project/watch_service.h"
#include "application/ports/fs_port.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dirent.h>
#include <signal.h>
#include <unistd.h>
#endif

/* ---- interrupt flag ---- */

static volatile int g_watch_running = 1;

#ifdef _WIN32
static BOOL WINAPI watch_console_ctrl(DWORD type) {
  if (type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT ||
      type == CTRL_CLOSE_EVENT) {
    g_watch_running = 0;
    return TRUE;
  }
  return FALSE;
}
#else
static void watch_on_sigint(int sig) {
  (void)sig;
  g_watch_running = 0;
}
#endif

static void watch_sleep_ms(int ms) {
#ifdef _WIN32
  Sleep((DWORD)ms);
#else
  usleep((useconds_t)ms * 1000);
#endif
}

/* ---- watched file set ---- */

typedef struct {
  char *path;
  unsigned long long signature;
} WatchedFile;

typedef struct {
  WatchedFile *files;
  size_t count;
  size_t cap;
} WatchSet;

static void watchset_init(WatchSet *s) {
  s->files = NULL;
  s->count = 0;
  s->cap = 0;
}

static void watchset_free(WatchSet *s) {
  if (!s) return;
  for (size_t i = 0; i < s->count; i++) free(s->files[i].path);
  free(s->files);
  s->files = NULL;
  s->count = 0;
  s->cap = 0;
}

static int watchset_add(WatchSet *s, const char *path, unsigned long long signature) {
  if (s->count >= s->cap) {
    size_t ncap = s->cap ? s->cap * 2 : 32;
    WatchedFile *nf = realloc(s->files, ncap * sizeof(WatchedFile));
    if (!nf) return -1;
    s->files = nf;
    s->cap = ncap;
  }
  s->files[s->count].path = strdup(path);
  if (!s->files[s->count].path) return -1;
  s->files[s->count].signature = signature;
  s->count++;
  return 0;
}

static int path_cmp_files(const void *a, const void *b) {
  const WatchedFile *fa = (const WatchedFile *)a;
  const WatchedFile *fb = (const WatchedFile *)b;
  return strcmp(fa->path, fb->path);
}

static int watchset_equal(const WatchSet *a, const WatchSet *b) {
  if (a->count != b->count) return 0;
  for (size_t i = 0; i < a->count; i++) {
    if (a->files[i].signature != b->files[i].signature) return 0;
    if (strcmp(a->files[i].path, b->files[i].path) != 0) return 0;
  }
  return 1;
}

/* The native watch loop must notice same-size edits inside a coarse
 * timestamp tick. Hash the source bytes rather than relying on st_mtime. */
static void scan_file(const char *path, const char *rel, void *userdata) {
  (void)rel;
  WatchSet *set = userdata;
  size_t len = 0;
  char *data = fs_read_file(path, &len);
  if (!data) return;
  unsigned long long signature = 14695981039346656037ULL;
  for (size_t i = 0; i < len; i++) {
    signature ^= (unsigned char)data[i];
    signature *= 1099511628211ULL;
  }
  free(data);
  watchset_add(set, path, signature);
}

static void scan_project(const char *project_dir, WatchSet *set) {
  watchset_free(set);
  watchset_init(set);
  fs_walk_cord(project_dir, scan_file, set);

  char *cfg = fs_join(project_dir, "cordlang.json");
  if (cfg) {
    scan_file(cfg, NULL, set);
    free(cfg);
  }
  if (set->count > 1)
    qsort(set->files, set->count, sizeof(WatchedFile), path_cmp_files);
}

/* ---- public API ---- */

int watch_service_run(const char *project_dir, WatchRebuildFn rebuild,
                      void *userdata) {
  const char *dir = project_dir && *project_dir ? project_dir : ".";
  if (!rebuild) {
    fprintf(stderr, "Error: watch: missing rebuild callback\n");
    return 1;
  }

  g_watch_running = 1;

#ifdef _WIN32
  SetConsoleCtrlHandler(watch_console_ctrl, TRUE);
#else
  signal(SIGINT, watch_on_sigint);
  signal(SIGTERM, watch_on_sigint);
#endif

  WatchSet prev, cur;
  watchset_init(&prev);
  watchset_init(&cur);

  scan_project(dir, &prev);

  printf("watching **/*.cord (Ctrl+C to stop)...\n"); /* glob-style message */
  fflush(stdout);

  while (g_watch_running) {
    watch_sleep_ms(500);
    if (!g_watch_running) break;

    scan_project(dir, &cur);
    if (!watchset_equal(&prev, &cur)) {
      /* Debounce: wait briefly and rescan so partial saves settle. */
      watch_sleep_ms(150);
      if (!g_watch_running) break;
      scan_project(dir, &cur);

      printf("\nchange detected, rebuilding...\n");
      fflush(stdout);
      (void)rebuild(userdata);

      watchset_free(&prev);
      prev = cur;
      watchset_init(&cur);
    }
  }

  watchset_free(&prev);
  watchset_free(&cur);

  printf("\nwatch stopped.\n");
  fflush(stdout);

#ifdef _WIN32
  SetConsoleCtrlHandler(watch_console_ctrl, FALSE);
#endif

  return 0;
}
