#include "application/project/preset_service.h"
#include "adapters/outbound/backends/presets/preset_registry.h"
#include "application/ports/fs_port.h"
#include "adapters/outbound/json/json_mini.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *find_project_dir(void) {
  char *cfg = fs_join(".", "cordlang.json");
  if (cfg && fs_exists(cfg)) {
    free(cfg);
    return strdup(".");
  }
  free(cfg);
  return NULL;
}

/* The existing array has already been validated as a JSON string array.
 * Skip quoted strings (including escaped brackets), not the first raw ']'. */
static const char *array_end(const char *p) {
  int quoted = 0;
  for (; *p; p++) {
    if (quoted && *p == '\\' && p[1]) { p++; continue; }
    if (*p == '"') quoted = !quoted;
    else if (*p == ']' && !quoted) return p;
  }
  return NULL;
}

static int rewrite_presets_array(const char *cfg_path, const char *json,
                                 const char names[][PRESET_NAME_LEN],
                                 int old_count, int n) {
  /* Retain all old array items verbatim, including unknown future presets.
   * New names are from preset_is_known, so no string escaping is necessary. */
  const char *arr = json_object_find_value(json, "presets");
  const char *end;
  size_t head;
  int insert = arr == NULL;
  if (!insert) {
    end = array_end(arr);
    if (!end) return 1;
    head = (size_t)(end - json);
  } else {
    end = json + strlen(json);
    while (end > json && isspace((unsigned char)end[-1])) end--;
    if (end == json || end[-1] != '}') return 1;
    end--;
    head = (size_t)(end - json);
  }
  while (head > 0 && isspace((unsigned char)json[head - 1])) head--;
  size_t cap = strlen(json) + (size_t)(n - old_count) * (PRESET_NAME_LEN + 4) + 128;
  char *out = malloc(cap);
  if (!out) return 1;
  memcpy(out, json, head);
  size_t o = head;
  if (insert) {
    if (o > 0 && out[o - 1] != '{') out[o++] = ',';
    const char *key = "\n  \"presets\": [";
    memcpy(out + o, key, strlen(key));
    o += strlen(key);
  }
  for (int i = old_count; i < n; i++) {
    int w = snprintf(out + o, cap - o, "%s\"%s\"",
                     i ? ", " : "", names[i]);
    if (w < 0 || (size_t)w >= cap - o) { free(out); return 1; }
    o += (size_t)w;
  }
  if (insert) { out[o++] = ']'; out[o++] = '\n'; }
  strcpy(out + o, end);
  int rc = fs_write_file(cfg_path, out);
  free(out);
  return rc;
}

int preset_service_run(int argc, char **argv) {
  if (argc < 1 || strcmp(argv[0], "list") == 0 ||
      (argc >= 1 && (strcmp(argv[0], "--help") == 0 || strcmp(argv[0], "-h") == 0))) {
    if (argc >= 1 && (strcmp(argv[0], "--help") == 0 || strcmp(argv[0], "-h") == 0)) {
      printf("Usage:\n");
      printf("  cordlang preset list\n");
      printf("  cordlang preset add <id> [id…]\n\n");
      printf("Capabilities are backend-agnostic; each scaffold resolves npm.\n");
      printf("See docs/LIBRARIES.md\n\n");
    }
    preset_list_known();
    char *dir = find_project_dir();
    if (dir) {
      char names[16][PRESET_NAME_LEN];
      int n = preset_load_from_project(dir, names, 16);
      printf("\nProject presets (%s):\n", dir);
      if (n <= 0)
        printf("  (none — add with: cordlang preset add icons motion)\n");
      else
        for (int i = 0; i < n; i++) printf("  - %s\n", names[i]);
      free(dir);
    }
    return 0;
  }

  if (strcmp(argv[0], "add") == 0) {
    if (argc < 2) {
      fprintf(stderr, "Error: preset add requires at least one id\n");
      return 1;
    }
    char *dir = find_project_dir();
    if (!dir) {
      fprintf(stderr, "Error: not a Cordlang project (missing cordlang.json)\n");
      return 1;
    }
    char *cfg = fs_join(dir, "cordlang.json");
    size_t len = 0;
    char *json = cfg ? fs_read_file(cfg, &len) : NULL;
    if (!json) {
      fprintf(stderr, "Error: cannot read %s\n", cfg ? cfg : "cordlang.json");
      free(cfg);
      free(dir);
      return 1;
    }
    char names[16][PRESET_NAME_LEN];
    int n = json_object_copy_string_array(json, "presets", (char *)names,
                                          PRESET_NAME_LEN, 16);
    const char *tail = json + strlen(json);
    while (tail > json && isspace((unsigned char)tail[-1])) tail--;
    if (n < 0 || tail == json || tail[-1] != '}') {
      fprintf(stderr, "Error: invalid cordlang.json or presets array\n");
      free(json);
      free(cfg);
      free(dir);
      return 1;
    }
    int old_count = n;
    for (int i = 1; i < argc; i++) {
      if (!preset_is_known(argv[i])) {
        fprintf(stderr, "Error: unknown preset '%s'\n", argv[i]);
        preset_list_known();
        free(json);
        free(cfg);
        free(dir);
        return 1;
      }
      if (!preset_list_has(names, n, argv[i])) {
        if (n >= 16) {
          fprintf(stderr, "Error: too many presets\n");
          free(json);
          free(cfg);
          free(dir);
          return 1;
        }
        strncpy(names[n], argv[i], PRESET_NAME_LEN - 1);
        names[n][PRESET_NAME_LEN - 1] = '\0';
        n++;
      }
    }
    int rc = n == old_count ? 0 :
        rewrite_presets_array(cfg, json, names, old_count, n);
    free(json);
    if (rc == 0) {
      printf("Updated presets in %s:\n", cfg);
      for (int i = 0; i < n; i++) printf("  - %s\n", names[i]);
    } else {
      fprintf(stderr, "Error: failed to update cordlang.json\n");
    }
    free(cfg);
    free(dir);
    return rc;
  }

  fprintf(stderr, "Unknown preset subcommand: %s\n", argv[0]);
  fprintf(stderr, "Usage: cordlang preset list | add <id>…\n");
  return 1;
}
