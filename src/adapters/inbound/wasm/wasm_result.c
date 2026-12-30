#include "adapters/inbound/wasm/wasm_internal.h"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  char *buf;
  size_t len, cap;
  int failed;
} WasmJsonBuf;

static int sb_grow(WasmJsonBuf *s, size_t need) {
  if (s->failed) return 0;
  if (need >= SIZE_MAX - s->len) goto fail;
  size_t total = s->len + need + 1;
  if (total <= s->cap) return 1;
  size_t ncap = s->cap ? s->cap : 256;
  while (total > ncap) {
    if (ncap > SIZE_MAX / 2) { ncap = total; break; }
    ncap *= 2;
  }
  char *nbuf = realloc(s->buf, ncap);
  if (!nbuf) goto fail;
  s->buf = nbuf;
  s->cap = ncap;
  return 1;
fail:
  s->failed = 1;
  return 0;
}

static void sb_putc(WasmJsonBuf *s, char c) {
  if (!sb_grow(s, 1)) return;
  s->buf[s->len++] = c;
  s->buf[s->len] = '\0';
}

static void sb_puts(WasmJsonBuf *s, const char *text) {
  if (!text) return;
  size_t n = strlen(text);
  if (!sb_grow(s, n)) return;
  memcpy(s->buf + s->len, text, n);
  s->len += n;
  s->buf[s->len] = '\0';
}
static void sb_put_json_str(WasmJsonBuf *buf, const char *s) {
  sb_putc(buf, '"');
  if (!s) {
    sb_putc(buf, '"');
    return;
  }
  for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
    if (*p == '"' || *p == '\\') {
      sb_putc(buf, '\\');
      sb_putc(buf, (char)*p);
    } else if (*p == '\n') {
      sb_puts(buf, "\\n");
    } else if (*p == '\r') {
      sb_puts(buf, "\\r");
    } else if (*p == '\t') {
      sb_puts(buf, "\\t");
    } else if (*p < 0x20) {
      char hex[8];
      snprintf(hex, sizeof(hex), "\\u%04x", *p);
      sb_puts(buf, hex);
    } else {
      sb_putc(buf, (char)*p);
    }
  }
  sb_putc(buf, '"');
}
char *wasm_build_result_json(int ok, const char *backend, const char *code,
                               const DiagList *diags, const char *parse_error,
                               int parse_line, int parse_col) {
  WasmJsonBuf buf = {0};
  sb_puts(&buf, "{\"ok\":");
  sb_puts(&buf, ok ? "true" : "false");
  sb_puts(&buf, ",\"backend\":");
  sb_put_json_str(&buf, backend ? backend : "");
  sb_puts(&buf, ",\"code\":");
  sb_put_json_str(&buf, code ? code : "");
  sb_puts(&buf, ",\"diagnostics\":[");

  int first = 1;
  if (parse_error && *parse_error) {
    first = 0;
    sb_puts(&buf, "{\"level\":\"error\",\"message\":");
    sb_put_json_str(&buf, parse_error);
    sb_puts(&buf, ",\"line\":");
    char num[32];
    snprintf(num, sizeof(num), "%d", parse_line > 0 ? parse_line : 1);
    sb_puts(&buf, num);
    sb_puts(&buf, ",\"col\":");
    snprintf(num, sizeof(num), "%d", parse_col > 0 ? parse_col : 1);
    sb_puts(&buf, num);
    sb_puts(&buf, "}");
  }

  if (diags) {
    for (size_t i = 0; i < diags->len; i++) {
      const Diagnostic *d = &diags->items[i];
      if (!first) sb_putc(&buf, ',');
      first = 0;
      sb_puts(&buf, "{\"level\":");
      sb_put_json_str(&buf,
                      d->level == DIAG_ERROR ? "error" : d->level == DIAG_WARN ? "warning" : "info");
      sb_puts(&buf, ",\"message\":");
      sb_put_json_str(&buf, d->message ? d->message : "");
      if (d->file && *d->file) {
        sb_puts(&buf, ",\"file\":");
        sb_put_json_str(&buf, d->file);
      }
      if (d->code && *d->code) {
        sb_puts(&buf, ",\"code\":");
        sb_put_json_str(&buf, d->code);
      }
      if (d->hint && *d->hint) {
        sb_puts(&buf, ",\"hint\":");
        sb_put_json_str(&buf, d->hint);
      }
      sb_puts(&buf, ",\"line\":");
      char num[32];
      snprintf(num, sizeof(num), "%d", d->line > 0 ? d->line : 1);
      sb_puts(&buf, num);
      sb_puts(&buf, ",\"col\":");
      snprintf(num, sizeof(num), "%d", d->col > 0 ? d->col : 1);
      sb_puts(&buf, num);
      sb_puts(&buf, "}");
    }
  }

  sb_puts(&buf, "]}");
  if (!buf.failed) return buf.buf;
  free(buf.buf);
  return strdup("{\"ok\":false,\"backend\":\"\",\"code\":\"\",\"diagnostics\":[{\"level\":\"error\",\"message\":\"out of memory constructing compiler result\"}]}");
}
