#include "adapters/outbound/json/json_mini.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static const char *skip_ws(const char *p) {
  while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++;
  return p;
}

static int hex4(const char *p, uint32_t *value) {
  *value = 0;
  for (int i = 0; i < 4; i++) {
    unsigned char c = (unsigned char)p[i];
    if (c >= '0' && c <= '9') c = (unsigned char)(c - '0');
    else if (c >= 'a' && c <= 'f') c = (unsigned char)(c - 'a' + 10);
    else if (c >= 'A' && c <= 'F') c = (unsigned char)(c - 'A' + 10);
    else return 0;
    *value = (*value << 4) | c;
  }
  return 1;
}

static void put_byte(char *out, size_t cap, size_t *len, int *fit, unsigned c) {
  if (!out) return;
  /* C string callers cannot represent embedded NULs. */
  if (c == 0 || *len >= cap - 1) *fit = 0;
  if (*fit) out[(*len)++] = (char)c;
}

static void put_utf8(char *out, size_t cap, size_t *len, int *fit, uint32_t c) {
  if (c < 0x80) {
    put_byte(out, cap, len, fit, c);
  } else if (c < 0x800) {
    put_byte(out, cap, len, fit, 0xc0 | (c >> 6));
    put_byte(out, cap, len, fit, 0x80 | (c & 0x3f));
  } else if (c < 0x10000) {
    put_byte(out, cap, len, fit, 0xe0 | (c >> 12));
    put_byte(out, cap, len, fit, 0x80 | ((c >> 6) & 0x3f));
    put_byte(out, cap, len, fit, 0x80 | (c & 0x3f));
  } else {
    put_byte(out, cap, len, fit, 0xf0 | (c >> 18));
    put_byte(out, cap, len, fit, 0x80 | ((c >> 12) & 0x3f));
    put_byte(out, cap, len, fit, 0x80 | ((c >> 6) & 0x3f));
    put_byte(out, cap, len, fit, 0x80 | (c & 0x3f));
  }
}

/* Read/validate one JSON string. A NULL output skips it. Overlong strings
 * still advance so unrelated, long member names cannot hide later keys. */
static const char *read_string(const char *p, char *out, size_t cap, int *fit) {
  if (*p++ != '"') return NULL;
  size_t len = 0;
  int ok = 1;
  while (*p && *p != '"') {
    unsigned char c = (unsigned char)*p++;
    if (c < 0x20) return NULL;
    if (c != '\\') {
      put_byte(out, cap, &len, &ok, c);
      continue;
    }
    switch (*p++) {
      case '"': c = '"'; break;
      case '\\': c = '\\'; break;
      case '/': c = '/'; break;
      case 'b': c = '\b'; break;
      case 'f': c = '\f'; break;
      case 'n': c = '\n'; break;
      case 'r': c = '\r'; break;
      case 't': c = '\t'; break;
      case 'u': {
        uint32_t code;
        if (!hex4(p, &code)) return NULL;
        p += 4;
        if (code >= 0xd800 && code <= 0xdbff) {
          uint32_t low;
          if (p[0] != '\\' || p[1] != 'u' || !hex4(p + 2, &low) ||
              low < 0xdc00 || low > 0xdfff)
            return NULL;
          p += 6;
          code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
        } else if (code >= 0xdc00 && code <= 0xdfff) {
          return NULL;
        }
        put_utf8(out, cap, &len, &ok, code);
        continue;
      }
      default: return NULL;
    }
    put_byte(out, cap, &len, &ok, c);
  }
  if (*p != '"') return NULL;
  if (out) out[ok ? len : 0] = '\0';
  if (fit) *fit = ok;
  return p + 1;
}

static int digit(char c) { return c >= '0' && c <= '9'; }

static const char *skip_number(const char *p) {
  if (*p == '-') p++;
  if (*p == '0') {
    p++;
  } else if (*p >= '1' && *p <= '9') {
    while (digit(*p)) p++;
  } else {
    return NULL;
  }
  if (*p == '.') {
    if (!digit(*++p)) return NULL;
    while (digit(*p)) p++;
  }
  if (*p == 'e' || *p == 'E') {
    p++;
    if (*p == '+' || *p == '-') p++;
    if (!digit(*p)) return NULL;
    while (digit(*p)) p++;
  }
  return p;
}

static const char *skip_value(const char *p, unsigned depth) {
  if (depth > 128) return NULL;
  p = skip_ws(p);
  if (*p == '"') return read_string(p, NULL, 0, NULL);
  if (*p == '{' || *p == '[') {
    int object = *p == '{';
    char close = object ? '}' : ']';
    p = skip_ws(p + 1);
    if (*p == close) return p + 1;
    for (;;) {
      if (object) {
        p = read_string(p, NULL, 0, NULL);
        if (!p || *(p = skip_ws(p)) != ':') return NULL;
        p++;
      }
      p = skip_value(p, depth + 1);
      if (!p) return NULL;
      p = skip_ws(p);
      if (*p == close) return p + 1;
      if (*p != ',') return NULL;
      p = skip_ws(p + 1);
    }
  }
  if (strncmp(p, "true", 4) == 0 || strncmp(p, "null", 4) == 0) return p + 4;
  if (strncmp(p, "false", 5) == 0) return p + 5;
  return skip_number(p);
}

/* Only direct members of the requested object are candidates. Skip nested
 * values and quoted strings structurally instead of substring-searching. */
static const char *find_member(const char *json, const char *key, int *invalid) {
  *invalid = 0;
  if (strncmp(json, "\xef\xbb\xbf", 3) == 0) json += 3;
  const char *p = skip_ws(json);
  if (*p != '{') { *invalid = 1; return NULL; }
  size_t cap = strlen(key) + 1;
  char *name = malloc(cap);
  if (!name) { *invalid = 1; return NULL; }
  const char *found = NULL;
  p = skip_ws(p + 1);
  if (*p != '}') {
    for (;;) {
      int fit = 0;
      p = read_string(p, name, cap, &fit);
      if (!p || *(p = skip_ws(p)) != ':') { p = NULL; break; }
      p = skip_ws(p + 1);
      if (!found && fit && strcmp(name, key) == 0) found = p;
      p = skip_value(p, 0);
      if (!p) break;
      p = skip_ws(p);
      if (*p == '}') break;
      if (*p != ',') { p = NULL; break; }
      p = skip_ws(p + 1);
    }
  }
  free(name);
  if (!p || *p != '}') { *invalid = 1; return NULL; }
  return found;
}

const char *json_object_find_value(const char *json, const char *key) {
  if (!json || !key) return NULL;
  int invalid;
  return find_member(json, key, &invalid);
}

int json_object_copy_string(const char *json, const char *key, char *out,
                            size_t out_sz) {
  if (!json || !key || !out || out_sz == 0) return 0;
  out[0] = '\0';
  int invalid, fit = 0;
  const char *p = find_member(json, key, &invalid);
  if (p && read_string(p, out, out_sz, &fit) && fit) return 1;
  out[0] = '\0';
  return 0;
}

char *json_object_get_string(const char *json, const char *key) {
  if (!json || !key) return NULL;
  int invalid, fit = 0;
  const char *p = find_member(json, key, &invalid);
  if (!p || *p != '"') return NULL;
  const char *end = read_string(p, NULL, 0, NULL);
  if (!end) return NULL;
  size_t cap = (size_t)(end - p);
  char *out = malloc(cap);
  if (!out) return NULL;
  if (read_string(p, out, cap, &fit) && fit) return out;
  free(out);
  return NULL;
}

static int parse_string_array_at(const char *arr, char *names, size_t elem_sz,
                                 int max_names) {
  if (*arr != '[' || !names || elem_sz == 0 || max_names <= 0) return -1;
  const char *p = skip_ws(arr + 1);
  int n = 0;
  if (*p == ']') return 0;
  for (;;) {
    int fit = 0;
    if (n >= max_names) return -1;
    p = read_string(p, names + (size_t)n * elem_sz, elem_sz, &fit);
    if (!p || !fit) return -1;
    n++;
    p = skip_ws(p);
    if (*p == ']') return n;
    if (*p != ',') return -1;
    p = skip_ws(p + 1);
  }
}

int json_object_copy_string_array(const char *json, const char *key, char *names,
                                  size_t elem_sz, int max_names) {
  if (!json || !key || !names) return -1;
  int invalid;
  const char *p = find_member(json, key, &invalid);
  return invalid ? -1 : p ? parse_string_array_at(p, names, elem_sz, max_names) : 0;
}

int json_object_nested_string_array(const char *json, const char *parent,
                                    const char *key, char *names, size_t elem_sz,
                                    int max_names) {
  if (!json || !parent || !key || !names) return -1;
  int invalid;
  const char *object = find_member(json, parent, &invalid);
  if (invalid) return -1;
  if (!object) return 0;
  return json_object_copy_string_array(object, key, names, elem_sz, max_names);
}
