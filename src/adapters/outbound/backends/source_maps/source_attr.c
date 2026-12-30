#include "adapters/outbound/backends/source_maps/source_attr.h"
#include "application/ports/fs_port.h"
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int path_exists_file(const char *path) {
  return path && fs_exists(path) && !fs_is_dir(path);
}

void cord_guess_source_path(const char *unit_name, const char *kind_dir,
                            char *out, size_t out_sz) {
  if (!out || out_sz == 0) return;
  out[0] = '\0';
  if (!unit_name || !*unit_name) {
    snprintf(out, out_sz, "src/app.cord");
    return;
  }

  const char *dir = kind_dir && *kind_dir ? kind_dir : "components";
  char candidates[8][256];
  int n = 0;

  if (strcmp(dir, "layouts") == 0 && strcmp(unit_name, "DefaultLayout") == 0) {
    snprintf(candidates[n++], sizeof(candidates[0]),
             "src/layouts/default.cord");
  }

  snprintf(candidates[n++], sizeof(candidates[0]), "src/%s/%s.cord", dir,
           unit_name);

  if (strcmp(dir, "layouts") == 0 && unit_name[0]) {
    char lower[96];
    snprintf(lower, sizeof(lower), "%s", unit_name);
    if (lower[0] >= 'A' && lower[0] <= 'Z')
      lower[0] = (char)(lower[0] - 'A' + 'a');
    if (strcmp(lower, "defaultlayout") != 0)
      snprintf(candidates[n++], sizeof(candidates[0]), "src/layouts/%s.cord",
               lower);
  }

  snprintf(candidates[n++], sizeof(candidates[0]), "%s/%s.cord", dir, unit_name);
  if (strcmp(dir, "layouts") == 0 && strcmp(unit_name, "DefaultLayout") == 0)
    snprintf(candidates[n++], sizeof(candidates[0]), "layouts/default.cord");

  for (int i = 0; i < n; i++) {
    if (path_exists_file(candidates[i])) {
      snprintf(out, out_sz, "%s", candidates[i]);
      return;
    }
  }

  snprintf(out, out_sz, "%s", candidates[0]);
}

static const char *VLQ_B64 =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

typedef struct {
  char *buf;
  size_t len, cap;
  int failed;
} MapBuf;

static void mb_init(MapBuf *m) {
  m->cap = 4096;
  m->len = 0;
  m->buf = malloc(m->cap);
  m->failed = !m->buf;
  if (m->buf) m->buf[0] = '\0';
}

static int mb_grow(MapBuf *m, size_t need) {
  if (m->failed) return -1;
  while (m->len + need + 1 >= m->cap) {
    if (m->cap > ((size_t)-1) / 2) {
      m->failed = 1;
      return -1;
    }
    size_t ncap = m->cap * 2;
    char *n = realloc(m->buf, ncap);
    if (!n) {
      m->failed = 1;
      return -1;
    }
    m->buf = n;
    m->cap = ncap;
  }
  return 0;
}

static void mb_putc(MapBuf *m, char c) {
  if (mb_grow(m, 1) != 0) return;
  m->buf[m->len++] = c;
  m->buf[m->len] = '\0';
}

static void mb_puts(MapBuf *m, const char *s) {
  if (!s) return;
  size_t n = strlen(s);
  if (mb_grow(m, n) != 0) return;
  memcpy(m->buf + m->len, s, n);
  m->len += n;
  m->buf[m->len] = '\0';
}

static void mb_path(MapBuf *m, const char *path) {
  mb_putc(m, '"');
  for (const unsigned char *p = (const unsigned char *)path; *p; p++) {
    if (*p == '\\') {
      mb_putc(m, '/');
    } else if (*p == '"') {
      mb_putc(m, '\\');
      mb_putc(m, '"');
    } else if (*p < 32) {
      char hex[7];
      snprintf(hex, sizeof(hex), "\\u%04x", (unsigned)*p);
      mb_puts(m, hex);
    } else {
      mb_putc(m, (char)*p);
    }
  }
  mb_putc(m, '"');
}

static void vlq_encode(MapBuf *m, int value) {
  unsigned int v =
      (value < 0) ? ((0u - (unsigned int)value) << 1) | 1u
                  : (unsigned int)value << 1;
  do {
    unsigned int digit = v & 31u;
    v >>= 5;
    if (v) digit |= 32u;
    mb_putc(m, VLQ_B64[digit]);
  } while (v);
}

typedef struct {
  char **paths;
  int count, cap;
} MapSources;

static int find_source_idx(MapSources *s, const char *path, size_t len) {
  for (int i = 0; i < s->count; i++) {
    const char *old = s->paths[i];
    size_t j = 0;
    while (j < len && old[j] &&
           old[j] == (path[j] == '\\' ? '/' : path[j])) j++;
    if (j == len && !old[j]) return i;
  }
  if (s->count == s->cap) {
    if (s->cap > INT_MAX / 2) return -1;
    int cap = s->cap ? s->cap * 2 : 16;
    char **paths = realloc(s->paths, (size_t)cap * sizeof(*paths));
    if (!paths) return -1;
    s->paths = paths;
    s->cap = cap;
  }
  char *copy = malloc(len + 1);
  if (!copy) return -1;
  for (size_t j = 0; j < len; j++)
    copy[j] = path[j] == '\\' ? '/' : path[j];
  copy[len] = '\0';
  s->paths[s->count] = copy;
  return s->count++;
}

/* A source marker is a comment on its own line, not an occurrence of
 * "source=" in user text. The comment delimiter, rather than the first space
 * or hyphen, terminates the path. The path itself may contain either. */
static const char *extract_source_marker(const char *line, size_t *len) {
  const char *end = line + *len;
  while (line < end && isspace((unsigned char)*line)) line++;
  while (line < end && isspace((unsigned char)end[-1])) end--;
  static const char *const starts[] = {
      "/* cordlang: source=", "<!-- cordlang: source="};
  static const char *const ends[] = {"*/", "-->"};
  for (int i = 0; i < 2; i++) {
    size_t start_len = strlen(starts[i]), end_len = strlen(ends[i]);
    if ((size_t)(end - line) < start_len + end_len ||
        memcmp(line, starts[i], start_len) ||
        memcmp(end - end_len, ends[i], end_len)) continue;
    const char *start = line + start_len;
    const char *stop = end - end_len;
    while (stop > start && isspace((unsigned char)stop[-1])) stop--;
    if (stop == start) return NULL;
    *len = (size_t)(stop - start);
    return start;
  }
  return NULL;
}

static char *map_json(const char *generated_file,
                      const char *const *sources, int n_sources,
                      const char *mappings) {
  MapBuf json;
  mb_init(&json);
  mb_puts(&json, "{\n  \"version\": 3,\n  \"file\": ");
  mb_path(&json, generated_file ? generated_file : "out");
  mb_puts(&json, ",\n  \"sources\": [");
  int first = 1;
  for (int i = 0; sources && i < n_sources; i++) {
    if (!sources[i] || !*sources[i]) continue;
    if (!first) mb_puts(&json, ", ");
    mb_path(&json, sources[i]);
    first = 0;
  }
  mb_puts(&json, "],\n  \"mappings\": \"");
  mb_puts(&json, mappings);
  mb_puts(&json, "\"\n}\n");
  if (!json.failed) return json.buf;
  free(json.buf);
  return NULL;
}

char *cord_sourcemap_stub(const char *generated_file,
                          const char *const *sources, int n_sources) {
  return map_json(generated_file, sources, n_sources, "");
}

char *cord_sourcemap_build(const char *generated_file, const char *content) {
  if (!content) return cord_sourcemap_stub(generated_file, NULL, 0);

  MapSources sources = {0};
  int cur_src = -1, approx_line = 0;
  int prev_src = 0, prev_oline = 0;

  MapBuf map;
  mb_init(&map);
  if (!map.buf) return NULL;

  const char *p = content;
  for (;;) {
    const char *eol = strchr(p, '\n');
    size_t len = eol ? (size_t)(eol - p) : strlen(p);
    if (p != content) mb_putc(&map, ';');

    size_t marker_len = len;
    const char *marker = extract_source_marker(p, &marker_len);
    if (marker) {
      cur_src = find_source_idx(&sources, marker, marker_len);
      if (cur_src < 0) {
        map.failed = 1;
        break;
      }
      approx_line = 0;
      /* ECMA-426: original source/line deltas carry across generated lines.
       * Only the generated column resets, and our columns are always zero. */
    } else if (cur_src >= 0 && len) {
      vlq_encode(&map, 0);
      vlq_encode(&map, cur_src - prev_src);
      vlq_encode(&map, approx_line - prev_oline);
      vlq_encode(&map, 0);
      prev_src = cur_src;
      prev_oline = approx_line++;
    }

    if (!eol || map.failed) break;
    p = eol + 1;
  }

  char *json = map.failed ? NULL :
      map_json(generated_file, (const char *const *)sources.paths,
               sources.count, map.buf);
  free(map.buf);
  for (int i = 0; i < sources.count; i++) free(sources.paths[i]);
  free(sources.paths);
  return json;
}
