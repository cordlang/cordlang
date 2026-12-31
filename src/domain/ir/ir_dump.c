#include "domain/ir/ir.h"
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* ── dump ───────────────────────────────────────────────── */

typedef struct {
  char *data;
  size_t len;
  size_t cap;
  int sources;
} DumpBuf;

static void db_init(DumpBuf *b) {
  b->cap = 256;
  b->len = 0;
  b->data = malloc(b->cap);
  if (b->data) b->data[0] = '\0';
}

static int db_grow(DumpBuf *b, size_t need) {
  if (!b->data || need > SIZE_MAX - b->len - 1) return 0;
  size_t required = b->len + need + 1;
  if (required <= b->cap) return 1;
  size_t cap = b->cap;
  while (cap < required) {
    if (cap > SIZE_MAX / 2) {
      cap = required;
      break;
    }
    cap *= 2;
  }
  char *nd = realloc(b->data, cap);
  if (!nd) return 0;
  b->data = nd;
  b->cap = cap;
  return 1;
}

static void db_puts(DumpBuf *b, const char *s) {
  if (!s || !b->data) return;
  size_t n = strlen(s);
  if (!db_grow(b, n)) return;
  memcpy(b->data + b->len, s, n);
  b->len += n;
  b->data[b->len] = '\0';
}

static void db_printf(DumpBuf *b, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(NULL, 0, fmt, ap);
  va_end(ap);
  if (n < 0 || !db_grow(b, (size_t)n)) return;
  va_start(ap, fmt);
  vsnprintf(b->data + b->len, (size_t)n + 1, fmt, ap);
  va_end(ap);
  b->len += (size_t)n;
}

static void dump_node(DumpBuf *b, const IrNode *n, int depth) {
  if (!n) return;
  for (int i = 0; i < depth; i++) db_puts(b, "  ");

  db_puts(b, ir_kind_name(n->kind));

  switch (n->kind) {
    case IR_PROJECT:
      if (n->file) db_printf(b, " file=%s", n->file);
      break;
    case IR_COMPONENT:
    case IR_LAYOUT:
      if (n->name) db_printf(b, " %s", n->name);
      break;
    case IR_ROUTE:
      db_printf(b, " %s => %s", n->name ? n->name : "?",
                n->value ? n->value : "?");
      break;
    case IR_PROP:
      if (n->name && strcmp(n->name, "__props__") == 0)
        db_puts(b, "s");
      else {
        if (n->name) db_printf(b, " %s", n->name);
        if (n->value) db_printf(b, " = %s", n->value);
      }
      break;
    case IR_STATE:
      if (n->name && strcmp(n->name, "__states__") == 0)
        db_puts(b, "s");
      else {
        if (n->name) db_printf(b, " %s", n->name);
        if (n->value) db_printf(b, " = %s", n->value);
      }
      break;
    case IR_COMPUTED:
      if (n->name) db_printf(b, " %s", n->name);
      if (n->value) db_printf(b, " = %s", n->value);
      break;
    case IR_EFFECT:
      if (n->name) db_printf(b, " %s", n->name);
      if (n->value) db_printf(b, " deps=[%s]", n->value);
      if (n->value2) db_printf(b, " body=%s", n->value2);
      break;
    case IR_ELEMENT:
      if (n->name) db_printf(b, " <%s>", n->name);
      break;
    case IR_TEXT:
      db_printf(b, " \"%s\"", n->value ? n->value : "");
      break;
    case IR_INTERP:
      if (n->value)
        db_printf(b, " #{%s}", n->value);
      else
        db_puts(b, " (template)");
      break;
    case IR_IF:
      db_printf(b, " %s", n->value ? n->value : "?");
      break;
    case IR_FOR:
      db_printf(b, " %s in %s", n->name ? n->name : "?",
                n->value ? n->value : "?");
      break;
    case IR_EVENT:
      db_printf(b, " @%s = %s", n->name ? n->name : "?",
                n->value ? n->value : "?");
      if (n->action != ACTION_NONE)
        db_printf(b, " [%s read=%s write=%s]", n->action == ACTION_TOGGLE ? "toggle" : "increment",
                  n->value2, n->value2);
      break;
    case IR_ATTR:
      db_printf(b, " %s = %s", n->name ? n->name : "?",
                n->value ? n->value : "");
      break;
    case IR_SLOT:
      if (n->name) db_printf(b, " %s", n->name);
      break;
    case IR_FETCH:
      db_printf(b, " %s = %s", n->name ? n->name : "?",
                n->value ? n->value : "?");
      break;
    case IR_HOOK:
      db_printf(b, " %s", n->name ? n->name : "?");
      if (n->value) db_printf(b, " %s", n->value);
      if (n->value2) db_printf(b, " = %s", n->value2);
      break;
    case IR_MODULE_USE:
      db_printf(b, " %s", n->value ? n->value : "?");
      if (n->name) db_printf(b, " as %s", n->name);
      break;
    case IR_FOREIGN:
      db_printf(b, " %s", n->name ? n->name : "?");
      if (n->value) db_printf(b, " from %s", n->value);
      break;
    default:
      break;
  }

  if (b->sources && n->expression) {
    static const char *types[] = {"unknown", "number", "string", "boolean"};
    const IrExpr *expr = n->expression;
    if (expr->opaque) db_puts(b, " [opaque]");
    for (size_t i = 0; i < expr->count; i++) {
      const IrOperand *op = &expr->items[i];
      if (op->state) db_printf(b, " [%s=%s:%s]", op->kind == IR_WRITE ? "write" : "read",
                               op->state, types[op->type]);
    }
  }
  if (b->sources && (n->kind == IR_COMPONENT || n->kind == IR_LAYOUT) && n->file)
    db_printf(b, " source[%u]=%s end=%d:%d", n->file_id, n->file, n->end_line, n->end_col);
  if (n->line > 0) db_printf(b, "  @%d:%d", n->line, n->col);
  db_puts(b, "\n");

  for (size_t i = 0; i < n->n_kids; i++) dump_node(b, n->kids[i], depth + 1);
}

char *ir_dump_sources(const IrProgram *p, int sources) {
  DumpBuf b;
  db_init(&b);
  b.sources = sources;
  if (!b.data) return NULL;
  if (!p || !p->root) {
    db_puts(&b, "(empty IR)\n");
    return b.data;
  }
  dump_node(&b, p->root, 0);
  return b.data;
}

char *ir_dump(const IrProgram *p) { return ir_dump_sources(p, 0); }
