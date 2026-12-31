#include "domain/ir/ir_internal.h"
#include <stdio.h>
#include <string.h>
/* ── walk helpers ───────────────────────────────────────── */

IrNode *ir_find_child(const IrNode *n, IrKind kind) {
  if (!n) return NULL;
  for (size_t i = 0; i < n->n_kids; i++)
    if (n->kids[i] && n->kids[i]->kind == kind) return n->kids[i];
  return NULL;
}

IrNode *ir_find_hook(const IrNode *n, const char *hook_kind) {
  if (!n || !hook_kind) return NULL;
  for (size_t i = 0; i < n->n_kids; i++) {
    IrNode *k = n->kids[i];
    if (k && k->kind == IR_HOOK && k->name && strcmp(k->name, hook_kind) == 0)
      return k;
  }
  return NULL;
}

const char *ir_attr(const IrNode *n, const char *attr_name) {
  if (!n || !attr_name) return NULL;
  for (size_t i = 0; i < n->n_kids; i++) {
    IrNode *k = n->kids[i];
    if (k && k->kind == IR_ATTR && k->name && strcmp(k->name, attr_name) == 0)
      return k->value;
  }
  return NULL;
}

size_t ir_count_kind(const IrNode *n, IrKind kind) {
  size_t c = 0;
  if (!n) return 0;
  for (size_t i = 0; i < n->n_kids; i++)
    if (n->kids[i] && n->kids[i]->kind == kind) c++;
  return c;
}

Node *ir_origin(const IrNode *n) { return n ? n->origin : NULL; }

Node *ir_project_origin(const IrProgram *p) {
  if (!p || !p->root) return NULL;
  if (p->root->origin) return p->root->origin;
  /* Fallback: first kid origin */
  for (size_t i = 0; i < p->root->n_kids; i++) {
    if (p->root->kids[i] && p->root->kids[i]->origin)
      return p->root->kids[i]->origin;
  }
  return NULL;
}


IrNode *ir_else_for(const IrNode *parent, size_t index) {
  if (!parent || index >= parent->n_kids || index + 1 >= parent->n_kids)
    return NULL;
  const IrNode *branch = parent->kids[index];
  if (!branch || branch->kind != IR_IF) return NULL;
  IrNode *next = parent->kids[index + 1];
  if (next && next->kind == IR_TEXT && next->value &&
      strcmp(next->value, "__else__") == 0)
    return next;
  return NULL;
}

/* Typed, ordered operands for the expression subset. Offsets refer to the
 * normalized source on the node. Never infer effects from opaque JS. */
#include "domain/expressions/expr_internal.h"
#include <ctype.h>

typedef struct Scope {
  const IrNode *node;
  const struct Scope *outer;
} Scope;

static int token_is(const ELex *t, const char *name) {
  return name && strlen(name) == t->tlen && !memcmp(name, t->start, t->tlen);
}

static const IrNode *state_ref(const Scope *scope, const ELex *t, int setter) {
  for (; scope; scope = scope->outer) {
    const IrNode *owner = scope->node;
    if (owner->kind == IR_FOR && token_is(t, owner->name)) return NULL;
    if (owner->kind != IR_COMPONENT && owner->kind != IR_LAYOUT) continue;
    for (size_t i = 0; i < owner->n_kids; i++) {
      const IrNode *s = owner->kids[i];
      if (s->kind != IR_STATE) continue;
      for (size_t j = 0; j < (s->n_kids ? s->n_kids : 1); j++) {
        const IrNode *decl = s->n_kids ? s->kids[j] : s;
        const char *name = decl->name;
        if (!name || !*name) continue;
        if (!setter && token_is(t, name)) return decl;
        if (setter && t->tlen == strlen(name) + 3 && !memcmp(t->start, "set", 3) &&
            t->start[3] == toupper((unsigned char)*name) &&
            !memcmp(t->start + 4, name + 1, t->tlen - 4)) return decl;
      }
    }
    return NULL;
  }
  return NULL;
}

static IrType literal(const ELex *t) {
  if (t->type == ET_NUMBER) return IR_NUMBER;
  if (t->type == ET_STRING) return IR_STRING;
  if (t->type == ET_IDENT && (token_is(t, "true") || token_is(t, "false"))) return IR_BOOLEAN;
  return IR_UNKNOWN;
}

static IrType initial_type(const char *value) {
  ELex init;
  expr_lexer_init(&init, value);
  expr_lexer_next(&init);
  IrType type = literal(&init);
  expr_lexer_next(&init);
  return init.type == ET_EOF ? type : IR_UNKNOWN;
}

static IrExpr *lower_expr(const char *src, const Scope *scope) {
  if (!src || !*src) return NULL;
  ELex t;
  expr_lexer_init(&t, src);
  size_t count = 0;
  for (;;) {
    expr_lexer_next(&t);
    if (t.type == ET_EOF || t.type == ET_ERROR) break;
    count++;
  }
  int opaque = t.type == ET_ERROR || !expr_validate(src, NULL, 0);
  if (opaque) count = 0;
  IrExpr *expr = calloc(1, sizeof *expr + count * sizeof(IrOperand));
  if (!expr) abort();
  expr->source = src;
  expr->capacity = count;
  if (opaque) {
    expr->opaque = 1;
    return expr;
  }
  expr_lexer_init(&t, src);
  ETok prev = ET_EOF;
  expr_lexer_next(&t);
  while (t.type != ET_EOF) {
    ELex current = t;
    expr_lexer_next(&t);
    IrOperand *op = &expr->items[expr->count++];
    op->offset = (size_t)(current.start - src);
    op->length = current.tlen;
    op->type = literal(&current);
    op->kind = op->type == IR_UNKNOWN ? IR_OPERATOR : IR_LITERAL;
    if (current.type == ET_IDENT && op->type == IR_UNKNOWN) {
      op->kind = prev == ET_DOT ? IR_MEMBER : IR_IDENTIFIER;
      if (prev != ET_DOT) {
        int call = t.type == ET_LPAREN;
        const IrNode *state = state_ref(scope, &current, call);
        if (state) {
          op->state = state->name;
          op->type = initial_type(state->value);
          op->kind = call ? IR_WRITE : IR_READ;
        } else if (call) op->kind = IR_CALL;
      }
    }
    prev = current.type;
  }
  return expr;
}

/* Only compiler-created actions opt into cumulative updates. Retain the
 * normalized source for effect analysis and use the same updater on all targets. */
static void lower_action(IrProgram *program, IrNode *node) {
  const IrExpr *expr = node->expression;
  if (!expr || expr->opaque || expr->count < 5 || !node->value2) return;
  const IrOperand *setter = &expr->items[0];
  const IrOperand *operand = &expr->items[expr->count - 2];
  char code[160];
  int len;
  if (node->action == ACTION_TOGGLE)
    len = snprintf(code, sizeof code, "%.*s(prev => !prev)", (int)setter->length, expr->source);
  else if (node->action == ACTION_INCREMENT && operand->type == IR_NUMBER)
    len = snprintf(code, sizeof code, "%.*s(prev => prev + %.*s)",
                   (int)setter->length, expr->source, (int)operand->length,
                   expr->source + operand->offset);
  else return;
  if (len < 0 || (size_t)len >= sizeof code) abort();
  node->value = ir_intern(program, code);
}

static void analyze_tree(IrProgram *program, IrNode *n, const Scope *outer) {
  switch (n->kind) {
    case IR_EVENT: case IR_COMPUTED: case IR_IF: case IR_FOR: case IR_INTERP:
    case IR_STATE:
      n->expression = lower_expr(n->value, outer);
      break;
    case IR_EFFECT:
      n->expression = lower_expr(n->value2, outer);
      break;
    default: break;
  }
  if (n->action != ACTION_NONE) lower_action(program, n);
  Scope local = {n, outer};
  const Scope *next = n->kind == IR_FOR || n->kind == IR_COMPONENT ||
                      n->kind == IR_LAYOUT ? &local : outer;
  for (size_t i = 0; i < n->n_kids; ++i) analyze_tree(program, n->kids[i], next);
}

void ir_analyze_expressions(IrProgram *p) { analyze_tree(p, p->root, NULL); }
