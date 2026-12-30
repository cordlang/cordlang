#include "application/lsp/lsp_internal.h"

LspDoc g_docs[MAX_DOCS];
int g_ndocs = 0;

static int uri_hex(unsigned char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

char *uri_to_path(const char *uri) {
  if (!uri || strncmp(uri, "file://", 7) != 0) return NULL;
  const char *p = uri + 7;
  if (strncmp(p, "localhost/", 10) == 0) p += 9;
  int remote = *p != '/';
#ifndef _WIN32
  if (remote) return NULL;
#else
  if (!remote && p[1] && p[2] == ':') p++; /* /C:/... */
#endif
  char *path = malloc(strlen(p) + 3);
  if (!path) return NULL;
  size_t i = 0;
  if (remote) { path[i++] = '/'; path[i++] = '/'; }
  while (*p) {
    if (*p == '%') {
      int hi = p[1] ? uri_hex((unsigned char)p[1]) : -1;
      int lo = hi >= 0 && p[2] ? uri_hex((unsigned char)p[2]) : -1;
      if (hi < 0 || lo < 0 || (hi == 0 && lo == 0)) {
        free(path);
        return NULL;
      }
      path[i++] = (char)(hi * 16 + lo);
      p += 3;
    } else {
      path[i++] = *p++;
    }
  }
  path[i] = '\0';
#ifdef _WIN32
  if (i >= 3 && path[0] == '/' && isalpha((unsigned char)path[1]) && path[2] == ':')
    memmove(path, path + 1, i);
#endif
  return path;
}

void path_to_uri(const char *path, char *out, size_t out_sz) {
  if (!out || !out_sz) return;
  out[0] = '\0';
  if (!path || out_sz < 9) return;
  const char *prefix = "file://";
#ifdef _WIN32
  if (path[0] && path[1] == ':') prefix = "file:///";
  if ((path[0] == '/' || path[0] == '\\') &&
      (path[1] == '/' || path[1] == '\\')) path += 2;
#endif
  size_t n = strlen(prefix);
  memcpy(out, prefix, n);
  static const char hex[] = "0123456789ABCDEF";
  for (const unsigned char *p = (const unsigned char *)path; *p; p++) {
    unsigned char c = *p;
#ifdef _WIN32
    if (c == '\\') c = '/';
#endif
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || strchr("-._~/:", c)) {
      if (n + 1 >= out_sz) goto too_long;
      out[n++] = (char)c;
    } else {
      if (n + 3 >= out_sz) goto too_long;
      out[n++] = '%';
      out[n++] = hex[c >> 4];
      out[n++] = hex[c & 15];
    }
  }
  out[n] = '\0';
  return;
too_long:
  out[0] = '\0';
}

 LspDoc *doc_find(const char *uri) {
  for (int i = 0; i < g_ndocs; i++) {
    if (g_docs[i].uri && uri && strcmp(g_docs[i].uri, uri) == 0)
      return &g_docs[i];
  }
  return NULL;
}

 LspDoc *doc_upsert(const char *uri, const char *text) {
  if (!uri || !*uri) return NULL;
  char *copy = text ? strdup(text) : NULL;
  if (text && !copy) return NULL;
  LspDoc *d = doc_find(uri);
  if (!d) {
    if (g_ndocs >= MAX_DOCS) { free(copy); return NULL; }
    d = &g_docs[g_ndocs++];
    memset(d, 0, sizeof(*d));
    d->uri = strdup(uri);
    d->path = uri_to_path(uri);
    if (!d->uri) { free(d->path); free(copy); g_ndocs--; return NULL; }
  }
  free(d->text);
  d->text = copy;
  return d;
}

void doc_close(const char *uri) {
  LspDoc *d = doc_find(uri);
  if (!d) return;
  int index = (int)(d - g_docs);
  free(d->uri);
  free(d->path);
  free(d->text);
  memmove(d, d + 1, (size_t)(g_ndocs - index - 1) * sizeof(*d));
  memset(&g_docs[--g_ndocs], 0, sizeof(*d));

  char *esc = json_escape_dup(uri);
  if (!esc) return;
  size_t n = strlen(esc) + 64;
  char *params = malloc(n);
  if (params) {
    snprintf(params, n, "{\"uri\":\"%s\",\"diagnostics\":[]}", esc);
    notify("textDocument/publishDiagnostics", params);
    free(params);
  }
  free(esc);
}

 void docs_free(void) {
  for (int i = 0; i < g_ndocs; i++) {
    free(g_docs[i].uri);
    free(g_docs[i].path);
    free(g_docs[i].text);
    memset(&g_docs[i], 0, sizeof(g_docs[i]));
  }
  g_ndocs = 0;
}

 void doc_ensure_text(LspDoc *d) {
  if (!d || d->text) return;
  if (d->path && fs_exists(d->path)) {
    size_t len = 0;
    d->text = fs_read_file(d->path, &len);
  }
}


/* LSP positions use UTF-16 code units; compiler offsets count UTF-8 bytes. */
const char *lsp_line_start(const char *text, int line) {
  if (!text || line < 0) return NULL;
  while (line--) {
    const char *next = strchr(text, '\n');
    if (!next) return NULL;
    text = next + 1;
  }
  return text;
}

static int utf8_width(const unsigned char *p) {
  int n = *p >= 0xf0 && *p < 0xf5 ? 4 :
          *p >= 0xe0 && *p < 0xf0 ? 3 :
          *p >= 0xc2 && *p < 0xe0 ? 2 : 1;
  for (int i = 1; i < n; i++) if ((p[i] & 0xc0) != 0x80) return 1;
  return n;
}

int lsp_utf16_to_byte(const char *line, int character) {
  if (!line || character <= 0) return 0;
  int bytes = 0, units = 0;
  while (line[bytes] && line[bytes] != '\r' && line[bytes] != '\n') {
    int n = utf8_width((const unsigned char *)line + bytes);
    int width = n == 4 ? 2 : 1;
    if (units + width > character) break;
    bytes += n;
    units += width;
  }
  return bytes;
}

int lsp_byte_to_utf16(const char *line, int byte) {
  if (!line || byte < 0) return 0;
  int bytes = 0, units = 0;
  while (bytes < byte && line[bytes] &&
         line[bytes] != '\r' && line[bytes] != '\n') {
    int n = utf8_width((const unsigned char *)line + bytes);
    if (bytes + n > byte) break;
    bytes += n;
    units += n == 4 ? 2 : 1;
  }
  return units;
}

void lsp_loc_cols(const SymbolLoc *loc, int *start, int *end) {
  int byte = loc->col > 0 ? loc->col - 1 : 0;
  const char *text = lsp_overlay(loc->path, NULL);
  char *owned = text ? NULL : fs_read_file(loc->path, NULL);
  if (!text) text = owned;
  const char *line = lsp_line_start(text, loc->line - 1);
  *start = line ? lsp_byte_to_utf16(line, byte) : byte;
  *end = line ? lsp_byte_to_utf16(line, byte + loc->length) : byte + loc->length;
  free(owned);
}
