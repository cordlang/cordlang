#include "domain/ir/ir_internal.h"
#include "domain/expressions/expr.h"
#include <stdlib.h>
#include <string.h>
char *ir_intern(IrProgram *program, const char *s) {
  if (!s) return NULL;
  CordStringSet *strings = &program->strings;
  if (cord_insert(strings, s) < 0) abort();
  return strings->keys[cord_slot(strings, s)];
}

IrNode *ir_node_create(IrKind kind, const char *name, const char *value,
                              const char *value2, int line, int col,
                              IrProgram *program) {
  struct IrBlock *pool = program->blocks;
  if (!pool || pool->used == sizeof pool->nodes / sizeof pool->nodes[0]) {
    struct IrBlock *next = calloc(1, sizeof *next);
    if (!next) abort();
    next->next = pool;
    program->blocks = pool = next;
    program->reserved_bytes += sizeof *next;
  }
  IrNode *n = &pool->nodes[pool->used++];
  program->node_count++;
  if (!n) return NULL;
  n->kind = kind;
  n->name = ir_intern(program, name);
  n->value = ir_intern(program, value);
  n->value2 = ir_intern(program, value2);
  n->line = line;
  n->col = col;
  n->file = program->entry_file;
  n->origin = NULL;
  /* Leaf nodes need no child vector. */
  return n;
}

/* Attach weak AST origin (not owned). */
IrNode *ir_tag(IrNode *n, Node *ast) {
  if (n) n->origin = ast;
  return n;
}

void ir_add_kid(IrNode *parent, IrNode *child) {
  if (!parent || !child) {
    if (child) {
      /* free orphan if parent missing — handled by ir_node_free later paths */
    }
    return;
  }
  if (parent->n_kids >= parent->cap) {
    size_t cap = parent->cap ? parent->cap * 2 : 4;
    IrNode **kids = realloc(parent->kids, cap * sizeof *kids);
    if (!kids) abort();
    parent->kids = kids;
    parent->cap = cap;
  }
  parent->kids[parent->n_kids++] = child;
}

static void ir_node_free(IrNode *n) {
  if (!n) return;
  for (size_t i = 0; i < n->n_kids; i++) ir_node_free(n->kids[i]);
  free(n->expression);
  free(n->kids);
  /* Interned strings remain valid until the program is destroyed. */
}

void ir_free_node(IrNode *n) { ir_node_free(n); }

const char *ir_kind_name(IrKind k) {
  switch (k) {
    case IR_PROJECT:
      return "PROJECT";
    case IR_COMPONENT:
      return "COMPONENT";
    case IR_LAYOUT:
      return "LAYOUT";
    case IR_ROUTE:
      return "ROUTE";
    case IR_PROP:
      return "PROP";
    case IR_STATE:
      return "STATE";
    case IR_COMPUTED:
      return "COMPUTED";
    case IR_EFFECT:
      return "EFFECT";
    case IR_ELEMENT:
      return "ELEMENT";
    case IR_TEXT:
      return "TEXT";
    case IR_INTERP:
      return "INTERP";
    case IR_IF:
      return "IF";
    case IR_FOR:
      return "FOR";
    case IR_EVENT:
      return "EVENT";
    case IR_ATTR:
      return "ATTR";
    case IR_SLOT:
      return "SLOT";
    case IR_FETCH:
      return "FETCH";
    case IR_HOOK:
      return "HOOK";
    case IR_MODULE_USE:
      return "MODULE_USE";
    case IR_AWAIT:
      return "AWAIT";
    case IR_SNIPPET:
      return "SNIPPET";
    case IR_STORE:
      return "STORE";
    case IR_RENDER:
      return "RENDER";
    case IR_FOREIGN:
      return "FOREIGN";
    default:
      return "UNKNOWN";
  }
}

