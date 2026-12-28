#include "adapters/outbound/parser/parser_internal.h"

/* Data paths are identifiers, never raw JavaScript fragments. */
static char *identifier(Parser *p) {
  Token t = parser_peek(p);
  if (!parser_consume(p, TOKEN_IDENTIFIER, "Expected a collection identifier"))
    return NULL;
  char *s = parser_token_str(t);
  if (!s || !*s || strlen(s) > 63 ||
      !(isalpha((unsigned char)*s) || *s == '_') ||
      strspn(s, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != strlen(s)) {
    parser_fail(p, "Expected a simple identifier up to 63 characters", t.line, t.col);
    free(s);
    return NULL;
  }
  return s;
}

static Node *element(Node *parent, const char *tag, Token t) {
  Node *n = node_create(NODE_ELEMENT, tag, t.line, t.col);
  if (parent) node_add_child(parent, n);
  return n;
}

static void attr(Node *parent, const char *name, const char *value, Token t) {
  Node *a = node_create(NODE_ATTR, name, t.line, t.col);
  a->value2 = strdup(value);
  node_add_child(parent, a);
}

static int finish(Parser *p) {
  Token end = parser_peek(p);
  if (end.type == TOKEN_EOF || end.type == TOKEN_DEDENT) return 1;
  if (end.type == TOKEN_NEWLINE) {
    while (parser_match(p, TOKEN_NEWLINE)) {}
    if (parser_peek(p).type != TOKEN_INDENT) return 1;
  }
  parser_fail(p, "Unexpected collection options or nested block", end.line, end.col);
  return 0;
}

/* @table item items id name "Name" price "Price" */
Node *parser_table(Parser *p) {
  Token t = parser_advance(p);
  char *item = identifier(p);
  char *source = identifier(p);
  char *key = identifier(p);
  Node *table = NULL;
  if (!item || !source || !key) goto done;
  if (!strcmp(item, source)) {
    parser_fail(p, "Row variable must differ from collection", t.line, t.col);
    goto done;
  }
  table = element(NULL, "table", t);
  Node *head = element(element(table, "thead", t), "tr", t);
  Node *body = element(table, "tbody", t);
  Node *loop = node_create(NODE_FOR, item, t.line, t.col);
  loop->value2 = strdup(source);
  node_add_child(body, loop);
  char path[130];
  snprintf(path, sizeof(path), "%s.%s", item, key);
  attr(loop, "key", path, t);
  Node *row = element(loop, "tr", t);
  while (parser_peek(p).type == TOKEN_IDENTIFIER) {
    Token col = parser_peek(p);
    char *field = identifier(p);
    Token label = parser_peek(p);
    if (!field || !parser_consume(p, TOKEN_STRING, "Expected quoted column label")) {
      free(field);
      break;
    }
    Node *th = element(head, "th", col);
    attr(th, "scope", "col", col);
    node_add_child(th, node_adopt(NODE_TEXT, parser_token_str(label), label.line, label.col));
    snprintf(path, sizeof(path), "%s.%s", item, field);
    free(field);
    Node *td = element(row, "td", col);
    node_add_child(td, node_create(NODE_INTERPOLATION, path, col.line, col.col));
  }
  if (!row->children_len)
    parser_fail(p, "Expected table columns", t.line, t.col);
  finish(p);
done:
  free(item);
  free(source);
  free(key);
  return table;
}

/* @search visible beans q name region notes */
Node *parser_search(Parser *p) {
  Token t = parser_advance(p);
  char *result = identifier(p);
  char *source = identifier(p);
  char *query = identifier(p);
  Node *computed = NULL;
  if (!result || !source || !query) goto done;
  if (!strcmp(source, result) || !strcmp(query, result) || !strcmp(source, query)) {
    parser_fail(p, "Search requires distinct result, source and query", t.line, t.col);
    goto done;
  }
  const char *local = strcmp(query, "b") ? "b" : "row";
  char expr[2048];
  size_t len = snprintf(expr, sizeof(expr), "(%s||[]).filter(%s=>(", source, local);
  int count = 0;
  while (parser_peek(p).type == TOKEN_IDENTIFIER) {
    char *field = identifier(p);
    if (!field) goto done;
    int n = snprintf(expr + len, sizeof(expr) - len, "%s%s.%s",
                     count ? "+\" \"+" : "\"\"+", local, field);
    free(field);
    if (n < 0 || (size_t)n >= sizeof(expr) - len) goto overflow;
    len += n;
    count++;
  }
  if (!count) {
    parser_fail(p, "Expected searchable fields", t.line, t.col);
    goto done;
  }
  if (!finish(p)) goto done;
  int n = snprintf(expr + len, sizeof(expr) - len,
                   ").toLowerCase().includes(%s.trim().toLowerCase()))", query);
  if (n < 0 || (size_t)n >= sizeof(expr) - len) goto overflow;
  computed = node_create(NODE_COMPUTED_DECL, result, t.line, t.col);
  computed->value2 = strdup(expr);
  goto done;
overflow:
  parser_fail(p, "Search expression too long", t.line, t.col);
done:
  free(result);
  free(source);
  free(query);
  return computed;
}
