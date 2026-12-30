#include "adapters/outbound/parser/parser_internal.h"

Node *parser_parse_body(Parser *p) {
  /* Blank/comment lines never alter the indentation of a pending body. */
  while (parser_match(p, TOKEN_NEWLINE)) {}
  if (parser_peek(p).type == TOKEN_INDENT) {
    parser_advance(p);
    Node *container = node_create(NODE_ROOT, NULL, 0, 0);
    while (parser_peek(p).type != TOKEN_DEDENT && parser_peek(p).type != TOKEN_EOF) {
      if (parser_match(p, TOKEN_NEWLINE)) continue;
      if (parser_ui_group(p, container)) continue;
      Node *child = parser_parse_stmt(p);
      if (child) {
        node_add_child(container, child);
      } else {
        if (parser_peek(p).type != TOKEN_DEDENT && parser_peek(p).type != TOKEN_EOF) parser_advance(p);
        else break;
      }
    }
    if (parser_peek(p).type == TOKEN_DEDENT) parser_advance(p);
    return container;
  }
  return NULL;
}

/* tag=path is the short spelling of tag "#{path}". Use the same AST. */
static int is_text_path(const char *s) {
  int first = 1;
  if (!s) return 0;
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '.' && !first) {
      first = 1;
    } else if (isalpha(c) || c == '_' || (!first && isdigit(c))) {
      first = 0;
    } else {
      return 0;
    }
  }
  return !first;
}

Node *parser_parse_element(Parser *p) {
  if (parser_peek(p).type != TOKEN_IDENTIFIER) return NULL;

  Token tag_tok = parser_advance(p);
  char *tag_name = parser_token_str(tag_tok);
  /* A static class on a native container. Leave dotted component names alone. */
  char *dot = strchr(tag_name, '.');
  if (dot && dot[1] && !strchr(dot + 1, '.')) {
    *dot = 0;
    if (strcmp(tag_name, "div") && strcmp(tag_name, "section") &&
        strcmp(tag_name, "main") && strcmp(tag_name, "article") &&
        strcmp(tag_name, "grid") && strcmp(tag_name, "row") && strcmp(tag_name, "col")) {
      *dot = '.';
      dot = NULL;
    }
  } else dot = NULL;
  Node *element = node_adopt(NODE_ELEMENT, tag_name, tag_tok.line, tag_tok.col);
  if (dot) {
    Node *attr = node_create(NODE_ATTR, "class", tag_tok.line, tag_tok.col);
    attr->value2 = strdup(dot + 1);
    node_add_child(element, attr);
  }

  if (parser_match(p, TOKEN_EQUALS)) {
    Token t = parser_peek(p);
    char *path = t.type == TOKEN_IDENTIFIER ? parser_token_str(parser_advance(p)) : NULL;
    Token next = parser_peek(p);
    int attr = next.type == TOKEN_IDENTIFIER && next.len &&
               (isalpha((unsigned char)next.start[0]) || next.start[0] == '_');
    if (!is_text_path(path) || (!attr && next.type != TOKEN_AT &&
        next.type != TOKEN_NEWLINE && next.type != TOKEN_EOF &&
        next.type != TOKEN_DEDENT)) {
      parser_fail(p, "Expected a name or dotted path after tag=", t.line, t.col);
      free(path);
    } else {
      node_add_child(element, node_adopt(NODE_INTERPOLATION, path, t.line, t.col));
    }
  }
  parser_parse_attrs(p, element);

  if (parser_peek(p).type == TOKEN_NEWLINE) {
    parser_advance(p);
    Node *body = parser_parse_body(p);
    if (body) {
      for (size_t i = 0; i < body->children_len; i++) {
        Node *child = body->children[i];
        body->children[i] = NULL;
        node_add_child(element, child);
      }
      node_free(body);
    }
  }

  return element;
}

Node *parser_surface(Parser *p, const char *name) {
  static const struct { const char *name, *tag; } surfaces[] = {
    {"panel","section"}, {"stack","div"}, {"tiles","div"},
    {"toolbar","div"}, {"banner","section"}, {"badge","span"}
  };
  for (size_t i = 0; i < sizeof surfaces / sizeof surfaces[0]; ++i) {
    if (strcmp(name, surfaces[i].name)) continue;
    Node *el = parser_parse_element(p);
    free(el->value);
    el->value = strdup(surfaces[i].tag);
    char cls[48];
    snprintf(cls, sizeof cls, "cord-ui-%s", name);
    for (size_t j = 0; j < el->children_len; ++j) {
      Node *a = el->children[j];
      if (a->type == NODE_ATTR && a->value && !strcmp(a->value, "class")) {
        parser_fail(p, "Wrap a semantic container to add a custom class", a->line, a->col);
        return el;
      }
    }
    Node *attr = node_create(NODE_ATTR, "class", el->line, el->col);
    attr->value2 = strdup(cls);
    node_add_child(el, attr);
    return el;
  }
  return NULL;
}
