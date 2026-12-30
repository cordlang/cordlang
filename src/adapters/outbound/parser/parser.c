#include "adapters/outbound/parser/parser_internal.h"

Parser *parser_create(Lexer *lexer) {
  Parser *p = calloc(1, sizeof(Parser));
  if (!p) return NULL;
  p->lexer = lexer;
  p->ast = ast_create();
  return p;
}

void parser_destroy(Parser *parser) {
  if (parser) {
    if (parser->ast) ast_free(parser->ast);
    free(parser);
  }
}

Token parser_peek(Parser *p) {
  return lexer_peek(p->lexer);
}

Token parser_advance(Parser *p) {
  Token t = lexer_next(p->lexer);
  p->current = t;
  return t;
}

int parser_match(Parser *p, TokenType type) {
  if (parser_peek(p).type == type) {
    parser_advance(p);
    return 1;
  }
  return 0;
}

void parser_fail(Parser *p, const char *msg, int line, int col) {
  if (!p || p->had_error) return;
  p->had_error = 1;
  p->error_msg = msg;
  p->error_line = line > 0 ? line : 1;
  p->error_col = col > 0 ? col : 1;
}

int parser_consume(Parser *p, TokenType type, const char *msg) {
  if (parser_peek(p).type == type) {
    parser_advance(p);
    return 1;
  }
  Token t = parser_peek(p);
  parser_fail(p, msg, t.line, t.col);
  return 0;
}

char *parser_token_str(Token t) {
  /* Allow empty strings (len == 0) e.g. props label="" */
  if (!t.start) return NULL;
  char *s = malloc(t.len + 1);
  if (!s) return NULL;
  if (t.type == TOKEN_STRING) {
    /* Unescape \" \\ \n \t \r inside string token span.
     * Keep \#{…} escaped so interp can emit literal "#{…}". */
    size_t j = 0;
    for (size_t i = 0; i < t.len; i++) {
      if (t.start[i] == '\\' && i + 1 < t.len) {
        i++;
        char e = t.start[i];
        if (e == 'n')
          s[j++] = '\n';
        else if (e == 't')
          s[j++] = '\t';
        else if (e == 'r')
          s[j++] = '\r';
        else if (e == '#' && i + 1 < t.len && t.start[i + 1] == '{') {
          s[j++] = '\\';
          s[j++] = '#';
        } else
          s[j++] = e;
      } else {
        s[j++] = t.start[i];
      }
    }
    s[j] = '\0';
    return s;
  }
  if (t.len > 0) memcpy(s, t.start, t.len);
  s[t.len] = '\0';
  return s;
}

/* Capture a balanced call or parenthesized value without decoding and then
 * reassembling string tokens (which can lose quotes, escapes, and operators).
 * current points at the identifier or '=' directly before the opening '('.
 */
char *parser_capture_call(Parser *p, int unwrap) {
  Token first = p->current;
  if (!first.start || parser_peek(p).type != TOKEN_LPAREN) return NULL;
  int depth = 0;
  Token last = first;
  do {
    Token next = parser_peek(p);
    if (next.type == TOKEN_EOF || next.type == TOKEN_NEWLINE ||
        next.type == TOKEN_DEDENT || next.type == TOKEN_INDENT) {
      parser_fail(p, "Unbalanced expression: Expected ')' to close expression", next.line, next.col);
      return NULL;
    }
    last = parser_advance(p);
    if (last.type == TOKEN_LPAREN) depth++;
    if (last.type == TOKEN_RPAREN) depth--;
  } while (depth > 0);
  const char *begin = first.start;
  const char *end = begin + first.len + (last.col - first.col);
  if (unwrap) {
    while (begin < end && isspace((unsigned char)*begin)) begin++;
    if (begin < end && *begin == '(') begin++;
    if (end > begin && end[-1] == ')') end--;
    while (begin < end && isspace((unsigned char)*begin)) begin++;
    while (end > begin && isspace((unsigned char)end[-1])) end--;
  }
  if (end <= begin) {
    parser_fail(p, "Expected expression", last.line, last.col);
    return NULL;
  }
  size_t len = (size_t)(end - begin);
  char *value = malloc(len + 1);
  if (!value) {
    parser_fail(p, "out of memory capturing expression", first.line, first.col);
    return NULL;
  }
  memcpy(value, begin, len);
  value[len] = '\0';
  return value;
}

/* Capture a single-line control expression from the original source.
 * The lexer also recognizes markup tokens (e.g. path strings and '|>'),
 * so reconstructing a JavaScript-like expression from those tokens loses
 * information. Stop at an unquoted top-level " key=" in a for header. */
char *parser_capture_control_expr(Parser *p, int stop_at_key) {
  const char *begin = p->current.start + p->current.len;
  const char *limit = p->lexer->source + p->lexer->source_len;
  const char *end = begin;
  const char *key = NULL;
  int depth = 0;
  char quote = 0;
  while (end < limit && *end != '\n') {
    char c = *end;
    if (quote) {
      if (c == '\\' && end + 1 < limit && end[1] != '\n') end++;
      else if (c == quote) quote = 0;
    } else if (c == '"' || c == '\'') {
      quote = c;
    } else if (c == '#' || (c == '/' && end + 1 < limit && end[1] == '/')) {
      break;
    } else if (c == '(' || c == '[' || c == '{') {
      depth++;
    } else if (c == ')' || c == ']' || c == '}') {
      if (--depth < 0) {
        parser_fail(p, "Unexpected closing delimiter in control expression",
                    p->current.line, p->current.col);
        break;
      }
    } else if (stop_at_key && !depth && end > begin && isspace((unsigned char)end[-1]) &&
               limit - end >= 3 && !memcmp(end, "key", 3)) {
      const char *eq = end + 3;
      while (eq < limit && (*eq == ' ' || *eq == '\t')) eq++;
      if (eq < limit && *eq == '=') {
        key = end;
        break;
      }
    }
    end++;
  }
  while (parser_peek(p).type != TOKEN_NEWLINE && parser_peek(p).type != TOKEN_EOF &&
         parser_peek(p).type != TOKEN_INDENT && parser_peek(p).type != TOKEN_DEDENT) {
    if (key && parser_peek(p).start == key) break;
    parser_advance(p);
  }
  while (begin < end && isspace((unsigned char)*begin)) begin++;
  while (end > begin && isspace((unsigned char)end[-1])) end--;
  if (depth || quote || end == begin) {
    parser_fail(p, "Expected balanced control expression", p->current.line, p->current.col);
    return NULL;
  }
  size_t len = (size_t)(end - begin);
  char *expr = malloc(len + 1);
  if (!expr) {
    parser_fail(p, "out of memory capturing control expression", p->current.line, p->current.col);
    return NULL;
  }
  memcpy(expr, begin, len);
  expr[len] = 0;
  return expr;
}

AST *parser_parse(Parser *p) {
  lexer_tokenize(p->lexer);

  if (p->lexer && p->lexer->had_error) {
    parser_fail(p,
                p->lexer->error_msg ? p->lexer->error_msg : "lex error",
                p->lexer->error_line, p->lexer->error_col);
    AST *result = p->ast;
    p->ast = NULL;
    return result;
  }

  while (!p->had_error && parser_peek(p).type != TOKEN_EOF) {
    if (parser_peek(p).type == TOKEN_ERROR) {
      Token t = parser_peek(p);
      parser_fail(p, "invalid token", t.line, t.col);
      break;
    }
    Node *stmt = parser_parse_stmt(p);
    if (stmt) {
      node_add_child(p->ast->root, stmt);
    } else {
      if (parser_peek(p).type != TOKEN_EOF) parser_advance(p);
    }
  }

  AST *result = p->ast;
  p->ast = NULL;
  return result;
}
