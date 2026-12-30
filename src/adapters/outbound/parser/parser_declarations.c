#include "adapters/outbound/parser/parser_internal.h"

char *parser_parse_default_value(Parser *p) {
  if (parser_peek(p).type == TOKEN_STRING || parser_peek(p).type == TOKEN_NUMBER ||
      parser_peek(p).type == TOKEN_IDENTIFIER) {
    Token def_val = parser_advance(p);
    return parser_token_str(def_val);
  }
  return NULL;
}

/* Punctuation tokens have no text. Preserve the original expression and
 * only drop comments outside quoted strings. */
static char *computed_line(Parser *p) {
  const char *begin = p->current.start;
  const char *limit = p->lexer->source + p->lexer->source_len;
  const char *end = begin;
  int quoted = 0;
  while (end < limit && *end != '\n') {
    if (!quoted && (*end == '#' ||
        (*end == '/' && end + 1 < limit && end[1] == '/'))) break;
    if (*end == '"') quoted = !quoted;
    else if (quoted && *end == '\\' && end + 1 < limit) end++;
    end++;
  }
  while (begin < end && isspace((unsigned char)*begin)) begin++;
  while (end > begin && isspace((unsigned char)end[-1])) end--;
  int depth = 0;
  while (parser_peek(p).type != TOKEN_NEWLINE && parser_peek(p).type != TOKEN_EOF &&
         parser_peek(p).type != TOKEN_DEDENT && parser_peek(p).type != TOKEN_INDENT) {
    Token t = parser_advance(p);
    if (t.type == TOKEN_LPAREN) depth++;
    if (t.type == TOKEN_RPAREN) depth--;
    if (depth < 0) parser_fail(p, "Unexpected ) in computed", t.line, t.col);
  }
  if (depth || begin == end) {
    parser_fail(p, "Expected balanced computed expression", p->current.line, p->current.col);
    return NULL;
  }
  size_t n = (size_t)(end - begin);
  char *result = malloc(n + 1);
  if (result) {
    memcpy(result, begin, n);
    result[n] = 0;
  }
  return result;
}

Node *parser_parse_computed(Parser *p) {
  parser_advance(p); /* computed */
  Token name = parser_peek(p);
  if (!parser_consume(p, TOKEN_IDENTIFIER, "Expected computed name"))
    return NULL;
  Node *computed = node_adopt(NODE_COMPUTED_DECL, parser_token_str(name),
                             name.line, name.col);
  if (parser_consume(p, TOKEN_EQUALS, "Expected = after computed name"))
    computed->value2 = computed_line(p);
  return computed;
}

Node *parser_parse_prop_node(Parser *p) {
  Token prop = parser_advance(p);
  Node *prop_node =
      node_adopt(NODE_TEXT, parser_token_str(prop), prop.line, prop.col);
  if (parser_match(p, TOKEN_COLON)) {
    if (parser_peek(p).type == TOKEN_IDENTIFIER) {
      Token ty = parser_advance(p);
      Node *ta = node_create(NODE_ATTR, "type", ty.line, ty.col);
      ta->value2 = parser_token_str(ty);
      node_add_child(prop_node, ta);
    }
  }
  if (parser_match(p, TOKEN_EQUALS)) prop_node->value2 = parser_parse_default_value(p);
  return prop_node;
}

Node *parser_parse_def(Parser *p) {
  (void)parser_advance(p); /* def */

  if (parser_peek(p).type != TOKEN_IDENTIFIER) {
    Token t = parser_peek(p);
    parser_fail(p, "Expected component name after 'def'", t.line, t.col);
    return NULL;
  }

  Token name_tok = parser_advance(p);
  char *name = parser_token_str(name_tok);
  Node *def = node_adopt(NODE_COMPONENT_DEF, name, name_tok.line, name_tok.col);

  /* Optional flags after name: def FancyInput forwardRef */
  while (parser_peek(p).type == TOKEN_IDENTIFIER) {
    Token fl = parser_peek(p);
    char *flag = parser_token_str(fl);
    if (flag && strcmp(flag, "forwardRef") == 0) {
      parser_advance(p);
      Node *ba = node_create(NODE_BOOL_ATTR, "forwardRef", fl.line, fl.col);
      node_add_child(def, ba);
      free(flag);
    } else {
      free(flag);
      break;
    }
  }

  while (parser_peek(p).type == TOKEN_NEWLINE) parser_advance(p);

  if (parser_peek(p).type != TOKEN_INDENT) return def;
  Node *outer_component = p->component;
  p->component = def;
  parser_advance(p); /* INDENT */

  while (parser_peek(p).type != TOKEN_DEDENT && parser_peek(p).type != TOKEN_EOF) {
    while (parser_peek(p).type == TOKEN_NEWLINE) parser_advance(p);
    if (parser_peek(p).type == TOKEN_DEDENT || parser_peek(p).type == TOKEN_EOF) break;
    if (parser_peek(p).type == TOKEN_INDENT) {
      parser_advance(p);
      continue;
    }

    if (parser_peek(p).type == TOKEN_AT) {
      if (parser_ui_group(p, def)) continue;
      Token next = {0};
      if (p->lexer->token_pos + 1 < p->lexer->tokens_len)
        next = p->lexer->tokens[p->lexer->token_pos + 1];
      Node *directive;
      if (next.type == TOKEN_IDENTIFIER && next.len == 6 && !memcmp(next.start, "search", 6)) {
        parser_advance(p);
        directive = parser_search(p);
      } else if (next.type == TOKEN_IDENTIFIER &&
                 ((next.len == 6 && !memcmp(next.start, "basket", 6)) ||
                  (next.len == 5 && !memcmp(next.start, "short", 5)))) {
        parser_advance(p);
        directive = parser_derived(p, def);
      } else {
        directive = parser_parse_stmt(p);
      }
      if (directive) node_add_child(def, directive);
      continue;
    }
    if (parser_peek(p).type != TOKEN_IDENTIFIER) {
      parser_advance(p);
      continue;
    }

    Token check = parser_peek(p);
    char *kw = parser_token_str(check);

    if (strcmp(kw, "effect") == 0 || strcmp(kw, "layoutEffect") == 0 ||
        strcmp(kw, "insertionEffect") == 0 || strcmp(kw, "effectEvent") == 0 ||
        strcmp(kw, "externalStore") == 0 || strcmp(kw, "syncStore") == 0 ||
        strcmp(kw, "imperativeHandle") == 0 ||
        strcmp(kw, "ref") == 0 || strcmp(kw, "context") == 0 ||
        strcmp(kw, "ctx") == 0 || strcmp(kw, "reducer") == 0 ||
        strcmp(kw, "params") == 0 || strcmp(kw, "navigate") == 0 ||
        strcmp(kw, "callback") == 0 || strcmp(kw, "memo") == 0 ||
        strcmp(kw, "id") == 0 || strcmp(kw, "transition") == 0 ||
        strcmp(kw, "deferred") == 0 || strcmp(kw, "action") == 0 ||
        strcmp(kw, "fetch") == 0 || strcmp(kw, "load") == 0 ||
        strcmp(kw, "lazy") == 0 || strcmp(kw, "suspense") == 0 ||
        strcmp(kw, "portal") == 0 || strcmp(kw, "errorBoundary") == 0 ||
        strcmp(kw, "provide") == 0 || strcmp(kw, "loading") == 0) {
      free(kw);
      Node *hook = parser_parse_react_decl(p);
      if (hook) node_add_child(def, hook);
      continue;
    }
    /* Phase E — Svelte surface (await / snippet / store / render) */
    if (strcmp(kw, "await") == 0) {
      free(kw);
      Node *n = parser_parse_await(p);
      if (n) node_add_child(def, n);
      continue;
    }
    if (strcmp(kw, "snippet") == 0) {
      free(kw);
      Node *n = parser_parse_snippet(p);
      if (n) node_add_child(def, n);
      continue;
    }
    if (strcmp(kw, "store") == 0 || strcmp(kw, "writable") == 0) {
      free(kw);
      Node *n = parser_parse_store(p);
      if (n) node_add_child(def, n);
      continue;
    }
    if (strcmp(kw, "render") == 0) {
      free(kw);
      Node *n = parser_parse_render(p);
      if (n) node_add_child(def, n);
      continue;
    }
    if (strcmp(kw, "title") == 0 || strcmp(kw, "head") == 0) {
      free(kw);
      Node *h = parser_parse_title_or_head(p);
      if (h) node_add_child(def, h);
      continue;
    }
    if (strcmp(kw, "empty") == 0) {
      free(kw);
      Node *em = parser_parse_empty(p);
      if (em) node_add_child(def, em);
      continue;
    }

    if (strcmp(kw, "props") == 0) {
      Token tok = parser_advance(p);
      Node *props = node_create(NODE_PROPS_DECL, NULL, tok.line, tok.col);
      while (parser_peek(p).type == TOKEN_IDENTIFIER || parser_peek(p).type == TOKEN_COMMA) {
        if (parser_peek(p).type == TOKEN_COMMA) {
          parser_advance(p);
          continue;
        }
        node_add_child(props, parser_parse_prop_node(p));
      }
      node_add_child(def, props);
      free(kw);
      continue;
    }

    if (strcmp(kw, "state") == 0) {
      Token tok = parser_advance(p);
      Node *state = node_create(NODE_STATE_DECL, NULL, tok.line, tok.col);
      while (parser_peek(p).type == TOKEN_IDENTIFIER || parser_peek(p).type == TOKEN_COMMA) {
        if (parser_peek(p).type == TOKEN_COMMA) {
          parser_advance(p);
          continue;
        }
        Token st = parser_advance(p);
        Node *st_node = node_adopt(NODE_STATE_DECL, parser_token_str(st), st.line, st.col);
        if (parser_match(p, TOKEN_EQUALS)) st_node->value2 = parser_parse_default_value(p);
        node_add_child(state, st_node);
      }
      node_add_child(def, state);
      free(kw);
      continue;
    }

    if (strcmp(kw, "computed") == 0) {
      free(kw);
      Node *computed = parser_parse_computed(p);
      if (computed) node_add_child(def, computed);
      continue;
    }

    free(kw);
    /* UI body: element / for / if / else / nested def not expected */
    Node *stmt = parser_parse_stmt(p);
    if (stmt) node_add_child(def, stmt);
  }

  if (parser_peek(p).type == TOKEN_DEDENT) parser_advance(p);
  p->component = outer_component;
  return def;
}
