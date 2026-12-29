#include "adapters/outbound/parser/parser_internal.h"

#include "domain/interpreter/interp.h"

int parser_writable_field(const Parser *p, const char *name) {
  const Node *scope = p->component ? p->component : p->ast->root;
  for (size_t i = 0; i < scope->children_len; i++) {
    const Node *group = scope->children[i];
    if (group->type != NODE_STATE_DECL) continue;
    for (size_t j = 0; j < group->children_len; j++) {
      const Node *state = group->children[j];
      if (state->value && !strcmp(state->value, name)) return 1;
    }
  }
  return 0;
}

static int word(Token t, const char *s) {
  return t.type == TOKEN_IDENTIFIER && t.len == strlen(s) && !memcmp(t.start, s, t.len);
}

static char *read_name(Parser *p) {
  Token id = parser_peek(p);
  if (!parser_consume(p, TOKEN_IDENTIFIER, "Expected a state name")) return NULL;
  char *s = parser_token_str(id);
  if (!s || !(isalpha((unsigned char)*s) || *s == '_') ||
      strspn(s, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != strlen(s)) {
    parser_fail(p, "Expected a simple state name", id.line, id.col);
    free(s);
    return NULL;
  }
  return s;
}

static void finish(Parser *p) {
  Token end = parser_peek(p);
  if (end.type != TOKEN_NEWLINE && end.type != TOKEN_EOF && end.type != TOKEN_DEDENT)
    parser_fail(p, "Unexpected UI directive option", end.line, end.col);
  while (parser_match(p, TOKEN_NEWLINE)) {}
  if (parser_peek(p).type == TOKEN_INDENT)
    parser_fail(p, "UI directives cannot contain children", end.line, end.col);
}

static void attr(Node *parent, Token t, const char *name, const char *value) {
  Node *a = node_create(NODE_ATTR, name, t.line, t.col);
  a->value2 = strdup(value);
  node_add_child(parent, a);
}

static void content(Node *n, Token text) {
  char *s = parser_token_str(text);
  interp_add_to_node(n, s, text.line, text.col);
  free(s);
}

static Node *notice(Token t, const char *kind, const char *name, Token text) {
  Node *cond = node_create(NODE_IF, name, t.line, t.col);
  Node *para = node_create(NODE_ELEMENT, "p", t.line, t.col);
  content(para, text);
  attr(para, t, "role", kind);
  node_add_child(cond, para);
  return cond;
}

static Node *field(Parser *p, Token t, Token id, const char *name, Token text,
                   int email, int required) {
  if (!parser_writable_field(p, name))
    parser_fail(p, "Declare writable state before @field", id.line, id.col);
  Node *label = node_create(NODE_ELEMENT, "label", t.line, t.col);
  content(label, text);
  Node *input = node_create(NODE_ELEMENT, "input", t.line, t.col);
  node_add_child(input, node_create(NODE_BOOL_ATTR, email ? "email" : "text", t.line, t.col));
  attr(input, id, "bind", name);
  if (required) node_add_child(input, node_create(NODE_BOOL_ATTR, "required", t.line, t.col));
  node_add_child(label, input);
  return label;
}

Node *parser_ui_single(Parser *p, Token t, const char *kind) {
  parser_advance(p);
  Token id = parser_peek(p);
  char *name = read_name(p);
  if (!name) return NULL;
  Token text = parser_peek(p);
  if (!parser_consume(p, TOKEN_STRING, "Expected quoted label or message")) {
    free(name);
    return NULL;
  }
  Node *result;
  if (!strcmp(kind, "field")) {
    int email = word(parser_peek(p), "email");
    if (email) parser_advance(p);
    int required = word(parser_peek(p), "required");
    if (required) parser_advance(p);
    finish(p);
    result = field(p, t, id, name, text, email, required);
  } else {
    result = notice(t, kind, name, text);
    finish(p);
  }
  free(name);
  return result;
}

/* One source line, ordinary sibling labels. No synthetic DOM wrapper. */
static void fields(Parser *p, Node *parent, Token t) {
  int required = word(parser_peek(p), "required");
  if (required) parser_advance(p);
  size_t start = parent->children_len;
  while (parser_peek(p).type == TOKEN_IDENTIFIER) {
    Token id = parser_peek(p);
    char *name = read_name(p);
    if (!name) return;
    int email = parser_match(p, TOKEN_COLON);
    if (email && !word(parser_peek(p), "email")) {
      parser_fail(p, "Expected :email after field name", id.line, id.col);
      free(name);
      return;
    }
    if (email) parser_advance(p);
    Token text = parser_peek(p);
    if (!parser_consume(p, TOKEN_STRING, "Expected quoted field label")) {
      free(name);
      return;
    }
    /* Look up prior bindings by kind instead of relying on child order. */
    for (size_t i = start; i < parent->children_len; ++i) {
      Node *label = parent->children[i];
      for (size_t j = 0; j < label->children_len; ++j) {
        Node *input = label->children[j];
        if (input->type != NODE_ELEMENT) continue;
        for (size_t k = 0; k < input->children_len; ++k) {
          Node *a = input->children[k];
          if (a->type == NODE_ATTR && !strcmp(a->value, "bind") && !strcmp(a->value2, name))
            parser_fail(p, "Duplicate field binding", id.line, id.col);
        }
      }
    }
    node_add_child(parent, field(p, id, id, name, text, email, required));
    free(name);
  }
  if (parent->children_len == start) parser_fail(p, "Expected at least one field", t.line, t.col);
}

static void feedback(Parser *p, Node *parent, Token t) {
  char *source = read_name(p);
  if (!source) return;
  Node *scope = p->component;
  int found = 0;
  for (size_t i = 0; scope && i < scope->children_len; ++i) {
    Node *decl = scope->children[i];
    if (decl->type == NODE_FETCH_DECL && decl->value && !strcmp(decl->value, source)) found = 1;
  }
  if (!found) parser_fail(p, "Declare fetch before @feedback", t.line, t.col);
  char *condition = malloc(strlen(source) + sizeof "Loading");
  if (!condition) abort();
  for (int i = 0; i < 2; ++i) {
    Token text = parser_peek(p);
    if (!parser_consume(p, TOKEN_STRING, "Expected loading and error messages")) break;
    strcpy(condition, source);
    strcat(condition, i ? "Error" : "Loading");
    node_add_child(parent, notice(t, i ? "alert" : "status", condition, text));
  }
  free(condition);
  free(source);
  if (parser_peek(p).type == TOKEN_IDENTIFIER) {
    char *empty = read_name(p);
    Token text = parser_peek(p);
    if (empty && parser_consume(p, TOKEN_STRING, "Expected empty message"))
      node_add_child(parent, notice(t, "status", empty, text));
    free(empty);
  }
}

static void counted(Parser *p, Node *parent, Token t) {
  char *count = read_name(p);
  if (!count) return;
  Token label = parser_peek(p);
  if (!parser_consume(p, TOKEN_STRING, "Expected quoted button label") ||
      parser_peek(p).type != TOKEN_AT) {
    parser_fail(p, "Expected @click handler", t.line, t.col);
    free(count);
    return;
  }
  Node *button = node_create(NODE_ELEMENT, "btn", t.line, t.col);
  size_t first = p->lexer->token_pos;
  parser_parse_event_attr(p, button);
  int depth = 0;
  size_t bytes = 0;
  for (size_t i = first; i < p->lexer->token_pos; ++i) {
    Token part = p->lexer->tokens[i];
    bytes += part.len + 3;
    if (part.type == TOKEN_LPAREN) ++depth;
    if (part.type == TOKEN_RPAREN) --depth;
  }
  if (depth || bytes >= 1024)
    parser_fail(p, "Unbalanced or oversized @counted handler", t.line, t.col);
  Node *event = button->children_len ? button->children[0] : NULL;
  if (!event || !event->value || strcmp(event->value, "click") || !event->value2 || !*event->value2) {
    parser_fail(p, "Expected @click handler", t.line, t.col);
    node_free(button);
    free(count);
    return;
  }
  button->children_len = 0;
  Node *cond = node_adopt(NODE_IF, count, t.line, t.col);
  char *text = parser_token_str(label);
  size_t length = strlen(text) + strlen(count) + sizeof " (#{})";
  char *with_count = malloc(length);
  if (!with_count) abort();
  snprintf(with_count, length, "%s (#{%s})", text, count);
  interp_add_to_node(button, with_count, label.line, label.col);
  free(with_count);
  free(text);
  attr(button, t, "variant", "primary");
  node_add_child(button, event);
  node_add_child(cond, button);
  node_add_child(parent, cond);
  Node *other = node_create(NODE_TEXT, "__else__", t.line, t.col);
  Node *plain = node_create(NODE_ELEMENT, "btn", t.line, t.col);
  content(plain, label);
  attr(plain, t, "variant", "outline");
  node_add_child(plain, node_clone(event));
  node_add_child(other, plain);
  node_add_child(parent, other);
}

int parser_ui_group(Parser *p, Node *parent) {
  if (parser_peek(p).type != TOKEN_AT || p->lexer->token_pos + 1 >= p->lexer->tokens_len) return 0;
  Token t = p->lexer->tokens[p->lexer->token_pos + 1];
  if (!word(t, "fields") && !word(t, "feedback") && !word(t, "counted")) return 0;
  parser_advance(p);
  parser_advance(p);
  if (word(t, "fields")) fields(p, parent, t);
  else if (word(t, "feedback")) feedback(p, parent, t);
  else counted(p, parent, t);
  finish(p);
  return 1;
}
