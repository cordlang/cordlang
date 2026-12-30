#include "application/lsp/lsp_internal.h"
#include <errno.h>
#include <limits.h>

/* Growable JSON string escape. *buf must be heap-allocated (or NULL). */
static void json_escape_append(char **buf, size_t *len, size_t *cap,
                               const char *s) {
  if (!s) return;
  if (!*buf) {
    *cap = 64;
    *len = 0;
    *buf = malloc(*cap);
    if (!*buf) return;
    (*buf)[0] = '\0';
  }
  for (const char *p = s; *p; p++) {
    const char *rep = NULL;
    char tmp[8];
    if (*p == '"' || *p == '\\') {
      tmp[0] = '\\';
      tmp[1] = *p;
      tmp[2] = 0;
      rep = tmp;
    } else if (*p == '\n')
      rep = "\\n";
    else if (*p == '\r')
      rep = "\\r";
    else if (*p == '\t')
      rep = "\\t";
    else if ((unsigned char)*p < 0x20) {
      snprintf(tmp, sizeof(tmp), "\\u%04x", (unsigned char)*p);
      rep = tmp;
    } else {
      tmp[0] = *p;
      tmp[1] = 0;
      rep = tmp;
    }
    size_t rl = strlen(rep);
    if (*len + rl + 1 >= *cap) {
      size_t ncap = *cap ? *cap * 2 : 64;
      while (*len + rl + 1 >= ncap) ncap *= 2;
      char *n = realloc(*buf, ncap);
      if (!n) return;
      *buf = n;
      *cap = ncap;
    }
    memcpy(*buf + *len, rep, rl);
    *len += rl;
    (*buf)[*len] = '\0';
  }
}

 char *json_escape_dup(const char *s) {
  size_t len = 0, cap = 0;
  char *buf = NULL;
  json_escape_append(&buf, &len, &cap, s ? s : "");
  if (!buf) {
    buf = strdup("");
  }
  return buf;
}

 void lsp_send(const char *body) {
  if (!body) return;
  /* Byte-oriented write: Windows text-mode stdout would turn \n into \r\n
   * and break LSP framing (Content-Length: …\r\n\r\n → \r\r\n\r\r\n). */
  char header[64];
  int hlen =
      snprintf(header, sizeof(header), "Content-Length: %zu\r\n\r\n", strlen(body));
  if (hlen > 0) fwrite(header, 1, (size_t)hlen, stdout);
  fwrite(body, 1, strlen(body), stdout);
  fflush(stdout);
}

/* The protocol is structured JSON; nested objects must be selected explicitly
 * so member names inside text or other objects cannot shadow real fields. */
int json_get_str(const char *json, const char *key, char *out, size_t out_sz) {
  return json_object_copy_string(json, key, out, out_sz);
}

char *json_get_str_dup(const char *json, const char *key) {
  return json_object_get_string(json, key);
}

int json_get_int(const char *json, const char *key, int *out) {
  const char *p = json_object_find_value(json, key);
  if (!p) return 0;
  char *end;
  errno = 0;
  long v = strtol(p, &end, 10);
  if (end == p || errno || v < INT_MIN || v > INT_MAX ||
      (*end && *end != ',' && *end != '}' && !isspace((unsigned char)*end)))
    return 0;
  *out = (int)v;
  return 1;
}

int json_get_bool(const char *json, const char *key, int *out) {
  const char *p = json_object_find_value(json, key);
  if (!p) return 0;
  if (strncmp(p, "true", 4) == 0) {
    *out = 1;
    return 1;
  }
  if (strncmp(p, "false", 5) == 0) {
    *out = 0;
    return 1;
  }
  return 0;
}

const char *json_method(const char *msg) {
  static char method[128];
  return json_get_str(msg, "method", method, sizeof(method)) ? method : NULL;
}

const char *json_params_member(const char *msg, const char *key) {
  return json_object_find_value(json_object_find_value(msg, "params"), key);
}

/* Return an exact JSON string or number, rather than reconstructing the ID
 * from decoded text: the request's type (e.g. "001" vs 1) must be preserved. */
char *json_id(const char *msg) {
  const char *p = json_object_find_value(msg, "id");
  if (!p) return NULL;
  const char *end = p;
  if (*end == '"') {
    end++;
    while (*end && *end != '"') {
      if (*end == '\\' && end[1]) end++;
      end++;
    }
    if (*end != '"') return NULL;
    end++;
  } else if (*end == '-' || isdigit((unsigned char)*end)) {
    while (*end && *end != ',' && *end != '}' && !isspace((unsigned char)*end))
      end++;
  } else if (strncmp(end, "null", 4) == 0) {
    end += 4;
  } else {
    return NULL;
  }
  size_t n = (size_t)(end - p);
  char *id = malloc(n + 1);
  if (!id) return NULL;
  memcpy(id, p, n);
  id[n] = '\0';
  return id;
}

void respond_err(const char *id, int code, const char *message) {
  char *msg_esc = json_escape_dup(message ? message : "error");
  const char *rid = id ? id : "null";
  size_t need = strlen(rid) + (msg_esc ? strlen(msg_esc) : 5) + 96;
  char *body = malloc(need);
  if (body) {
    snprintf(body, need,
             "{\"jsonrpc\":\"2.0\",\"id\":%s,\"error\":{\"code\":%d,"
             "\"message\":\"%s\"}}", rid, code, msg_esc ? msg_esc : "error");
    lsp_send(body);
    free(body);
  }
  free(msg_esc);
}

void respond_ok(const char *id, const char *result_json) {
  const char *rid = id ? id : "null";
  const char *res = result_json ? result_json : "null";
  size_t need = strlen(rid) + strlen(res) + 64;
  char *body = malloc(need);
  if (!body) return;
  snprintf(body, need, "{\"jsonrpc\":\"2.0\",\"id\":%s,\"result\":%s}",
           rid, res);
  lsp_send(body);
  free(body);
}

 void notify(const char *method, const char *params_json) {
  char *meth_esc = json_escape_dup(method ? method : "");
  size_t plen = params_json ? strlen(params_json) : 4;
  size_t mlen = meth_esc ? strlen(meth_esc) : 0;
  size_t need = mlen + plen + 64;
  char *body = malloc(need);
  if (!body) {
    free(meth_esc);
    return;
  }
  snprintf(body, need, "{\"jsonrpc\":\"2.0\",\"method\":\"%s\",\"params\":%s}",
           meth_esc ? meth_esc : "", params_json ? params_json : "null");
  lsp_send(body);
  free(body);
  free(meth_esc);
}

