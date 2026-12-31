#include "domain/ir/ir_internal.h"
#include <stdlib.h>
#include <string.h>

IrProgram *ir_from_ast(Node *ast_root, const char *entry_file) {
  if (!ast_root) return NULL;
  IrProgram *program = calloc(1, sizeof(IrProgram));
  if (!program) return NULL;
  program->entry_file = ir_xstrdup(entry_file);
  program->origin_ast = NULL;
  program->root = ir_convert_node(ast_root, program);
  if (!program->root) {
    ir_free(program);
    return NULL;
  }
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
  free(program->entry_file);
  free(program);
}

/* Requested live storage, excluding allocator bookkeeping and borrowed AST. */
static void account_node(const IrNode *node, IrMemory *m) {
  if (!node) return;
  m->child_bytes += node->cap * sizeof *node->kids;
  if (node->name) m->string_bytes += strlen(node->name) + 1;
  if (node->value) m->string_bytes += strlen(node->value) + 1;
  if (node->value2) m->string_bytes += strlen(node->value2) + 1;
  for (size_t i = 0; i < node->n_kids; i++) account_node(node->kids[i], m);
}

IrMemory ir_memory(const IrProgram *program) {
  IrMemory m = {0};
  if (!program) return m;
  m.program_bytes = sizeof *program;
  m.pool_bytes = program->reserved_bytes;
  if (program->entry_file) m.string_bytes = strlen(program->entry_file) + 1;
  account_node(program->root, &m);
  return m;
}
