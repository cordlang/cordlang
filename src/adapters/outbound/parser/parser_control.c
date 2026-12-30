#include "adapters/outbound/parser/parser_internal.h"

static void parse_control_body(Parser *p, Node *parent) {
  if (parser_match(p, TOKEN_NEWLINE)) {
    Node *body = parser_parse_body(p);
    if (body) {
      for (size_t i = 0; i < body->children_len; i++)
        node_add_child(parent, body->children[i]);
      body->children_len = 0;
      node_free(body);
    }
  }
}

Node *parser_parse_for(Parser *p) {
  Token kw = parser_advance(p);
  Node *loop = node_create(NODE_FOR, NULL, kw.line, kw.col);
  Token var = parser_peek(p);
  if (!parser_consume(p, TOKEN_IDENTIFIER, "Expected variable name after for"))
    return loop;
  loop->value = parser_token_str(var);

  Token in = parser_peek(p);
  if (in.type != TOKEN_IDENTIFIER || in.len != 2 || memcmp(in.start, "in", 2)) {
    parser_fail(p, "Expected 'in' after for variable", in.line, in.col);
    return loop;
  }
  parser_advance(p);
  loop->value2 = parser_capture_control_expr(p, 1);

  Token maybe = parser_peek(p);
  if (maybe.type == TOKEN_IDENTIFIER && maybe.len == 3 && !memcmp(maybe.start, "key", 3)) {
    parser_advance(p);
    if (parser_consume(p, TOKEN_EQUALS, "Expected = after key")) {
      Node *attr = node_create(NODE_ATTR, "key", maybe.line, maybe.col);
      attr->value2 = parser_capture_control_expr(p, 0);
      node_add_child(loop, attr);
    }
  }
  parse_control_body(p, loop);
  return loop;
}

Node *parser_parse_if(Parser *p) {
  Token kw = parser_advance(p);
  Node *cond = node_create(NODE_IF, NULL, kw.line, kw.col);
  cond->value = parser_capture_control_expr(p, 0);
  parse_control_body(p, cond);
  return cond;
}

char *parser_capture_expr_line_stop(Parser *p, const char **stop_keywords) {
  char buf[1024];
  size_t n = 0;
  buf[0] = '\0';
  while (parser_peek(p).type != TOKEN_NEWLINE && parser_peek(p).type != TOKEN_EOF &&
         parser_peek(p).type != TOKEN_DEDENT && parser_peek(p).type != TOKEN_INDENT) {
    Token t = parser_peek(p);
    if (t.type == TOKEN_IDENTIFIER && stop_keywords) {
      char *kw = parser_token_str(t);
      int stop = 0;
      for (int i = 0; stop_keywords[i]; i++) {
        if (kw && strcmp(kw, stop_keywords[i]) == 0) {
          stop = 1;
          break;
        }
      }
      free(kw);
      if (stop) break;
    }
    parser_advance(p);
    char *s = parser_token_str(t);
    if (t.type == TOKEN_LPAREN) {
      if (n + 1 < sizeof(buf)) buf[n++] = '(';
    } else if (t.type == TOKEN_RPAREN) {
      if (n + 1 < sizeof(buf)) buf[n++] = ')';
    } else if (t.type == TOKEN_COMMA) {
      if (n + 2 < sizeof(buf)) {
        buf[n++] = ',';
        buf[n++] = ' ';
      }
    } else if (t.type == TOKEN_DOT) {
      if (n + 1 < sizeof(buf)) buf[n++] = '.';
    } else if (t.type == TOKEN_COLON) {
      if (n + 2 < sizeof(buf)) {
        buf[n++] = ':';
        buf[n++] = ' ';
      }
    } else if (t.type == TOKEN_ARROW) {
      if (n + 4 < sizeof(buf)) {
        buf[n++] = ' ';
        buf[n++] = '=';
        buf[n++] = '>';
        buf[n++] = ' ';
      }
    } else if (t.type == TOKEN_EQUALS) {
      if (n + 1 < sizeof(buf)) buf[n++] = '=';
    } else if (t.type == TOKEN_STRING) {
      /* re-quote string literals / path tokens for JS */
      size_t sl = s ? strlen(s) : 0;
      if (n + sl + 3 < sizeof(buf)) {
        buf[n++] = '"';
        if (s && sl) {
          memcpy(buf + n, s, sl);
          n += sl;
        }
        buf[n++] = '"';
      }
      free(s);
      s = NULL;
    } else if (s) {
      size_t sl = strlen(s);
      int is_bracket = (sl == 1 && (s[0] == '[' || s[0] == ']'));
      int is_op = (sl == 1 && (s[0] == '+' || s[0] == '-' || s[0] == '*' ||
                               s[0] == '!' || s[0] == '<' || s[0] == '>' ||
                               s[0] == '&' || s[0] == '|'));
      if (n + sl + 3 < sizeof(buf)) {
        if (is_op && n > 0 && buf[n - 1] != ' ') buf[n++] = ' ';
        memcpy(buf + n, s, sl);
        n += sl;
        if (is_op) buf[n++] = ' ';
        (void)is_bracket;
      }
      free(s);
    }
  }
  buf[n] = '\0';
  return strdup(buf);
}

char *parser_capture_expr_line(Parser *p) {
  return parser_capture_expr_line_stop(p, NULL);
}

char *parser_capture_indent_block(Parser *p) {
  if (parser_peek(p).type != TOKEN_INDENT) return NULL;
  parser_advance(p); /* INDENT */
  char buf[4096];
  size_t n = 0;
  buf[0] = '\0';
  while (parser_peek(p).type != TOKEN_DEDENT && parser_peek(p).type != TOKEN_EOF) {
    while (parser_peek(p).type == TOKEN_NEWLINE) parser_advance(p);
    if (parser_peek(p).type == TOKEN_DEDENT || parser_peek(p).type == TOKEN_EOF) break;
    if (parser_peek(p).type == TOKEN_INDENT) {
      Token t = parser_advance(p);
      parser_fail(p, "Unexpected nested indentation in expression block", t.line, t.col);
      break;
    }
    char *line = parser_capture_expr_line(p);
    if (line && line[0]) {
      size_t ll = strlen(line);
      if (n + ll + 3 < sizeof(buf)) {
        if (n > 0) {
          buf[n++] = ';';
          buf[n++] = ' ';
        }
        memcpy(buf + n, line, ll);
        n += ll;
        buf[n] = '\0';
      }
    }
    free(line);
    while (parser_peek(p).type == TOKEN_NEWLINE) parser_advance(p);
  }
  if (parser_peek(p).type == TOKEN_DEDENT) parser_advance(p);
  return strdup(buf);
}

char *parser_capture_indent_object_body(Parser *p) {
  if (parser_peek(p).type != TOKEN_INDENT) return NULL;
  parser_advance(p); /* INDENT */
  char buf[4096];
  size_t n = 0;
  buf[0] = '\0';
  while (parser_peek(p).type != TOKEN_DEDENT && parser_peek(p).type != TOKEN_EOF) {
    while (parser_peek(p).type == TOKEN_NEWLINE) parser_advance(p);
    if (parser_peek(p).type == TOKEN_DEDENT || parser_peek(p).type == TOKEN_EOF) break;
    if (parser_peek(p).type == TOKEN_INDENT) {
      Token t = parser_advance(p);
      parser_fail(p, "Unexpected nested indentation in expression block", t.line, t.col);
      break;
    }
    char *line = parser_capture_expr_line(p);
    if (line && line[0]) {
      size_t ll = strlen(line);
      if (n + ll + 4 < sizeof(buf)) {
        if (n > 0) {
          buf[n++] = ',';
          buf[n++] = ' ';
        }
        memcpy(buf + n, line, ll);
        n += ll;
        buf[n] = '\0';
      }
    }
    free(line);
    while (parser_peek(p).type == TOKEN_NEWLINE) parser_advance(p);
  }
  if (parser_peek(p).type == TOKEN_DEDENT) parser_advance(p);
  return strdup(buf);
}

char *parser_capture_dotted_ident(Parser *p) {
  if (parser_peek(p).type != TOKEN_IDENTIFIER) return NULL;
  char buf[256];
  size_t n = 0;
  buf[0] = '\0';
  while (parser_peek(p).type == TOKEN_IDENTIFIER) {
    Token t = parser_advance(p);
    char *s = parser_token_str(t);
    if (s) {
      size_t sl = strlen(s);
      if (n + sl < sizeof(buf)) {
        memcpy(buf + n, s, sl);
        n += sl;
        buf[n] = '\0';
      }
      free(s);
    }
    if (parser_peek(p).type == TOKEN_DOT) {
      parser_advance(p);
      if (n + 1 < sizeof(buf)) {
        buf[n++] = '.';
        buf[n] = '\0';
      }
    } else {
      break;
    }
  }
  return n > 0 ? strdup(buf) : NULL;
}
