#include "domain/ir/ir_internal.h"
#include <stdlib.h>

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
