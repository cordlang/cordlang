#include "adapters/outbound/compiler/compiler_internal.h"
#include "adapters/outbound/lexer/lexer.h"
#include "adapters/outbound/parser/parser.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Per-thread, opt-in cache of unresolved ASTs. Project assembly mutates its
 * inputs, so only clones ever leave the cache. Re-resolve imports on every run. */
typedef struct {
  char *source;
  size_t length;
  Node *root;
} ParseSnapshot;

enum { SNAPSHOT_COUNT = 16, SNAPSHOT_BYTES = 16384 };
static _Thread_local ParseSnapshot snapshots[SNAPSHOT_COUNT];
static _Thread_local unsigned snapshot_cursor, snapshot_hits;
static _Thread_local int session_enabled;

void compiler_session_enable(int enable) {
  for (unsigned i = 0; i < SNAPSHOT_COUNT; i++) {
    free(snapshots[i].source);
    if (snapshots[i].root) node_free(snapshots[i].root);
    snapshots[i] = (ParseSnapshot){0};
  }
  snapshot_cursor = snapshot_hits = 0;
  session_enabled = enable;
}

unsigned compiler_session_hits(void) { return snapshot_hits; }

static AST *snapshot_get(const char *source, size_t length) {
  for (unsigned i = 0; i < SNAPSHOT_COUNT; i++) {
    ParseSnapshot *s = &snapshots[i];
    if (s->source && s->length == length && !memcmp(source, s->source, length)) {
      AST *copy = ast_create();
      node_free(copy->root);
      copy->root = node_clone(s->root);
      snapshot_hits++;
      return copy;
    }
  }
  return NULL;
}

static void snapshot_save(const char *source, size_t length, const AST *ast) {
  char *bytes = malloc(length + 1);
  if (!bytes) return;
  memcpy(bytes, source, length);
  bytes[length] = 0;
  ParseSnapshot *s = &snapshots[snapshot_cursor++ % SNAPSHOT_COUNT];
  free(s->source);
  if (s->root) node_free(s->root);
  *s = (ParseSnapshot){bytes, length, node_clone(ast->root)};
}

static void annotate_line(Node *node, const int *ends, size_t lines) {
  if (!node) return;
  if (node->line > 0 && (size_t)node->line <= lines)
    node->end_col = ends[node->line - 1];
  for (size_t i = 0; i < node->children_len; ++i)
    annotate_line(node->children[i], ends, lines);
}

static void source_lines(Node *root, const char *text, size_t length) {
  size_t count = 1;
  for (size_t i = 0; i < length; ++i) count += text[i] == '\n';
  int *ends = calloc(count, sizeof *ends);
  if (!ends) return;
  size_t start = 0, line = 0;
  for (size_t i = 0; i <= length; ++i) {
    if (i < length && text[i] != '\n') continue;
    size_t end = i;
    if (end > start && text[end - 1] == '\r') --end;
    ends[line++] = (int)(end - start + 1);
    start = i + 1;
  }
  annotate_line(root, ends, count);
  free(ends);
}

CompileResult compiler_parse_source(const char *source, size_t source_len) {
  CompileResult result = {0};
  int cache = session_enabled && source && source_len <= SNAPSHOT_BYTES;
  if (cache && (result.ast = snapshot_get(source, source_len))) {
    result.ok = 1;
    return result;
  }
  Lexer *lexer = lexer_create(source, source_len);
  if (!lexer) {
    result.error = "out of memory creating lexer";
    return result;
  }
  Parser *parser = parser_create(lexer);
  if (!parser) {
    lexer_destroy(lexer);
    result.error = "out of memory creating parser";
    return result;
  }
  AST *ast = parser_parse(parser);

  if (parser->had_error) {
    result.ok = 0;
    result.error = parser->error_msg ? parser->error_msg : "parse error";
    result.error_line = parser->error_line;
    result.error_col = parser->error_col;
    ast_free(ast);
    parser_destroy(parser);
    lexer_destroy(lexer);
    return result;
  }

  result.ok = 1;
  result.ast = ast;
  if (ast && source) source_lines(ast->root, source, source_len);
  if (cache) snapshot_save(source, source_len, ast);
  parser_destroy(parser);
  lexer_destroy(lexer);
  return result;
}

CompileResult compiler_parse_file(const char *path) {
  CompileResult result = {0};
  size_t len = 0;
  char *source = fs_read_file(path, &len);
  if (!source) {
    result.ok = 0;
    result.error = "cannot read file";
    return result;
  }
  result = compiler_parse_source(source, len);
  if (result.ok && result.ast) {
    result.ast->source = source;
  } else {
    free(source);
  }
  return result;
}

void compiler_result_free(CompileResult *result) {
  if (!result) return;
  if (result->ast) {
    ast_free(result->ast);
    result->ast = NULL;
  }
}
