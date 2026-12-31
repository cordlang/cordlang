#include "domain/ir/ir_internal.h"
#include <stdlib.h>
#include <string.h>

static IrFileId source_id(IrProgram *p, const char *file) {
  if (!file) return 0;
  for (size_t i = 0; i < p->file_count; ++i)
    if (p->files[i] == file) return (IrFileId)(i + 1);
  if (p->file_count == p->file_cap) {
    p->file_cap = p->file_cap ? 2 * p->file_cap : 4;
    const char **files = realloc(p->files, p->file_cap * sizeof *files);
    if (!files) abort();
    p->files = files;
  }
  p->files[p->file_count++] = file;
  return (IrFileId)p->file_count;
}

/* A structural span extends through the final source line in this subtree.
 * Synthetic nodes have a point location unless they own mapped descendants. */
static void map_source(IrProgram *p, IrNode *n, IrFileId id) {
  if (n->kind == IR_COMPONENT || n->kind == IR_LAYOUT) {
    const char *path = ir_attr(n, "__file__");
    if (path) id = source_id(p, ir_intern(p, path));
  }
  n->file_id = id;
  n->file = id ? p->files[id - 1] : NULL;
  n->end_line = n->line;
  n->end_col = n->origin && n->origin->end_col > n->col ? n->origin->end_col : n->col;
  for (size_t i = 0; i < n->n_kids; ++i) {
    IrNode *ch = n->kids[i];
    map_source(p, ch, id);
    if (ch->file_id != id) continue;
    if (ch->end_line > n->end_line ||
        (ch->end_line == n->end_line && ch->end_col > n->end_col)) {
      n->end_line = ch->end_line;
      n->end_col = ch->end_col;
    }
  }
}

IrProgram *ir_from_ast(Node *ast_root, const char *entry_file) {
  if (!ast_root) return NULL;
  IrProgram *program = calloc(1, sizeof(IrProgram));
  if (!program) return NULL;
  program->entry_file = ir_intern(program, entry_file);
  program->origin_ast = NULL;
  program->root = ir_convert_node(ast_root, program);
  if (!program->root) {
    ir_free(program);
    return NULL;
  }
  map_source(program, program->root, source_id(program, program->entry_file));
  ir_analyze_expressions(program->root);
  return program;
}

void ir_free(IrProgram *program) {
  if (!program) return;
  ir_free_node(program->root);
  while (program->blocks) {
    struct IrBlock *next = program->blocks->next;
    free(program->blocks);
    program->blocks = next;
  }
  free(program->files);
  cord_set_clear(&program->strings);
  free(program);
}

/* Requested live storage, excluding allocator bookkeeping and borrowed AST. */
static void account_node(const IrNode *node, IrMemory *m) {
  if (!node) return;
  if (node->expression)
    m->expression_bytes += sizeof(IrExpr) + node->expression->capacity * sizeof(IrOperand);
  m->child_bytes += node->cap * sizeof *node->kids;
  for (size_t i = 0; i < node->n_kids; i++) account_node(node->kids[i], m);
}

IrMemory ir_memory(const IrProgram *program) {
  IrMemory m = {0};
  if (!program) return m;
  m.program_bytes = sizeof *program;
  m.pool_bytes = program->reserved_bytes;
  m.program_bytes += program->file_cap * sizeof *program->files;
  m.string_bytes = program->strings.capacity * sizeof *program->strings.keys;
  for (size_t i = 0; i < program->strings.capacity; i++)
    if (program->strings.keys[i]) m.string_bytes += strlen(program->strings.keys[i]) + 1;
  account_node(program->root, &m);
  return m;
}
