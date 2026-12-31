#ifndef CORDLANG_DOMAIN_IR_INTERNAL_H
#define CORDLANG_DOMAIN_IR_INTERNAL_H

#include "domain/ir/ir.h"
struct IrBlock {
  struct IrBlock *next;
  size_t used;
  IrNode nodes[64];
};

void ir_analyze_expressions(IrProgram *program);
char *ir_intern(IrProgram *program, const char *s);
IrNode *ir_node_create(IrKind kind, const char *name, const char *value,
                       const char *value2, int line, int col, IrProgram *program);
IrNode *ir_tag(IrNode *node, Node *ast);
void ir_add_kid(IrNode *parent, IrNode *child);
char *ir_maybe_normalize(const char *src);
IrNode *ir_make_hook(const char *hook_name, const Node *node, IrProgram *program);
IrNode *ir_convert_node(const Node *node, IrProgram *program);
void ir_convert_children(const Node *node, IrNode *parent, IrProgram *program);
int ir_is_declaration_node(NodeType type);
IrNode *ir_convert_declaration(const Node *node, IrProgram *program);

#endif
