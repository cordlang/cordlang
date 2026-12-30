#include "application/lsp/lsp_internal.h"

 void handle_document_symbol(const char *id, const char *msg) {
  char uri[1024] = {0};
  const char *td = json_params_member(msg, "textDocument");
  if (td) json_get_str(td, "uri", uri, sizeof(uri));
  LspDoc *d = doc_find(uri);
  if (d) doc_ensure_text(d);
  if (!d || !d->text) {
    respond_ok(id, "[]");
    return;
  }

  /* DocumentSymbol describes this document, not the imported project graph.
   * Parse the current buffer so unsaved and untitled files are represented. */
  CompileResult r = compiler_parse_source(d->text, strlen(d->text));

  if (!r.ok || !r.ast || !r.ast->root) {
    compiler_result_free(&r);
    respond_ok(id, "[]");
    return;
  }

  size_t cap = 8192, len = 0;
  char *out = malloc(cap);
  if (!out) {
    compiler_result_free(&r);
    respond_ok(id, "[]");
    return;
  }
  strcpy(out, "[");
  len = 1;
  int first = 1;
  Node *root = r.ast->root;
  for (size_t i = 0; i < root->children_len; i++) {
    Node *c = root->children[i];
    if (!c || c->type != NODE_COMPONENT_DEF || !c->value) continue;
    int line = c->line > 0 ? c->line - 1 : 0;
    char *name_esc = json_escape_dup(c->value);
    char item[1024];
    snprintf(item, sizeof(item),
             "%s{\"name\":\"%s\",\"kind\":5,\"range\":{\"start\":{\"line\":%d,"
             "\"character\":0},\"end\":{\"line\":%d,\"character\":0}},"
             "\"selectionRange\":{\"start\":{\"line\":%d,\"character\":0},"
             "\"end\":{\"line\":%d,\"character\":0}}}",
             first ? "" : ",", name_esc ? name_esc : "", line, line, line,
             line);
    free(name_esc);
    first = 0;
    size_t il = strlen(item);
    if (len + il + 2 >= cap) {
      cap *= 2;
      char *n = realloc(out, cap);
      if (!n) break;
      out = n;
    }
    memcpy(out + len, item, il);
    len += il;
    out[len] = '\0';
  }
  out[len++] = ']';
  out[len] = '\0';
  respond_ok(id, out);
  free(out);
  compiler_result_free(&r);
}

 void ident_at(const char *text, int line, int character, char *out,
                     size_t out_sz) {
  out[0] = '\0';
  if (!text) return;
  int ln = 0;
  const char *p = text;
  while (*p && ln < line) {
    if (*p == '\n') ln++;
    p++;
  }
  if (ln != line) return;
  const char *line_start = p;
  character = lsp_utf16_to_byte(p, character);
  if (*p == '#' && p[1] != '{') return;
  {
    const char *s = p;
    while (*s == ' ' || *s == '\t') s++;
    if (s[0] == '#' && s[1] != '{') return;
    if (s[0] == '/' && s[1] == '/') return;
  }
  int col = 0;
  int in_str = 0;
  const char *cursor = p;
  while (*cursor && col < character && *cursor != '\n') {
    if (!in_str && *cursor == '"')
      in_str = 1;
    else if (in_str) {
      if (*cursor == '\\' && cursor[1] && cursor[1] != '\n') {
        cursor++;
        col++;
      } else if (*cursor == '"')
        in_str = 0;
    }
    cursor++;
    col++;
  }
  if (in_str) return;
  const char *start = cursor;
  while (start > line_start &&
         (isalnum((unsigned char)start[-1]) || start[-1] == '_'))
    start--;
  const char *end = cursor;
  while (*end && (isalnum((unsigned char)*end) || *end == '_')) end++;
  size_t n = (size_t)(end - start);
  if (n == 0 || n + 1 > out_sz) return;
  memcpy(out, start, n);
  out[n] = '\0';
}

 void handle_definition(const char *id, const char *msg) {
  char name[128];
  LspDoc *d = NULL;
  if (!cursor_component(id, msg, name, sizeof(name), &d, 0)) {
    respond_ok(id, "null");
    return;
  }
  const char *extra[MAX_DOCS];
  int n_extra = lsp_extra_paths(extra, MAX_DOCS);
  SymbolLocList locs;
  symbols_collect_refs(d->path, name, 1, lsp_overlay, NULL, extra, n_extra, &locs);
  if (locs.decl_count != 1) {
    symbol_loc_list_free(&locs);
    respond_ok(id, "null");
    return;
  }
  const char *path = locs.decl_path;
  int line = locs.decl_line > 0 ? locs.decl_line - 1 : 0;
  int start = 0, end = 0;
  for (size_t i = 0; i < locs.len; i++) {
    SymbolLoc *loc = &locs.items[i];
    if (!loc->is_decl) continue;
    path = loc->path;
    line = loc->line - 1;
    lsp_loc_cols(loc, &start, &end);
    break;
  }
  if (path) {
    char file_uri[1024];
    abs_uri(path, file_uri, sizeof(file_uri));
    char *uri_esc = json_escape_dup(file_uri);
    size_t need = (uri_esc ? strlen(uri_esc) : 0) + 192;
    char *result = malloc(need);
    if (result) {
      snprintf(result, need,
               "{\"uri\":\"%s\",\"range\":{\"start\":{\"line\":%d,\"character\":%d},"
               "\"end\":{\"line\":%d,\"character\":%d}}}",
               uri_esc ? uri_esc : "", line, start, line, end);
      respond_ok(id, result);
      free(result);
    } else respond_ok(id, "null");
    free(uri_esc);
  } else respond_ok(id, "null");
  symbol_loc_list_free(&locs);
}
