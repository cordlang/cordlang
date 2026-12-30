#include "adapters/outbound/compiler/compiler_internal.h"
#include "adapters/outbound/lexer/lexer.h"
#include "adapters/outbound/parser/parser.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Entry bodies have no explicit file-as-component declaration. Give them a
 * normal component so every backend emits their reactive state and markup. */
Node *compiler_wrap_entry_body(Node *root, const char *file_path) {
  if (!root) return NULL;
  for (size_t i = 0; i < root->children_len; i++) {
    Node *node = root->children[i];
    if (node && (node->type == NODE_COMPONENT_DEF || node->type == NODE_ROUTE))
      return NULL;
  }
  /* Unlike imported layouts, this is an entry component regardless of path. */
  ensure_component_wrapper(root, "CordAppPage", NULL);
  for (size_t i = 0; i < root->children_len; i++) {
    Node *node = root->children[i];
    if (node && node->type == NODE_COMPONENT_DEF) {
      tag_components_in_root(root, file_path);
      return node;
    }
  }
  return NULL;
}

static void avoid_entry_collision(Node *root, Node *entry) {
  if (!entry) return;
  unsigned suffix = 0;
  for (;;) {
    int collision = 0;
    for (size_t i = 0; i < root->children_len; i++) {
      Node *other = root->children[i];
      if (other && other != entry && other->value &&
          (other->type == NODE_COMPONENT_DEF || other->type == NODE_FOREIGN ||
           other->type == NODE_LAZY_DECL) && !strcmp(other->value, entry->value)) {
        collision = 1;
        break;
      }
    }
    if (!collision) return;
    char name[64];
    snprintf(name, sizeof(name), "CordApp%uPage", ++suffix);
    char *copy = strdup(name);
    if (!copy) return; /* normal duplicate-name check will diagnose collision */
    free(entry->value);
    entry->value = copy;
  }
}

CompileResult compiler_parse_project(const char *entry_path) {
  CompileResult result = {0};
  static char errbuf[512];
  errbuf[0] = '\0';

  if (!entry_path) {
    result.ok = 0;
    result.error = "no entry path";
    return result;
  }

  result = compiler_parse_file(entry_path);
  if (!result.ok || !result.ast) return result;
  Node *entry = compiler_wrap_entry_body(result.ast->root, entry_path);

  char *project_root = find_project_root(entry_path);
  VisitedSet visited = {0};
  char *canonical = fs_realpath(entry_path);
  if (!canonical)
    snprintf(errbuf, sizeof(errbuf), "cannot resolve entry path '%s'", entry_path);
  else if (cord_insert(&visited, canonical) < 0 || cord_insert(&visited, entry_path) < 0)
    snprintf(errbuf, sizeof(errbuf), "out of memory indexing entry");
  free(canonical);

  if (errbuf[0] || resolve_uses_in_ast(result.ast->root, entry_path, &visited, errbuf,
                          sizeof(errbuf), project_root) != 0) {
    compiler_result_free(&result);
    result.ok = 0;
    result.ast = NULL;
    result.error = errbuf[0] ? errbuf : "module resolution failed";
    cord_set_clear(&visited);
    free(project_root);
    return result;
  }

  avoid_entry_collision(result.ast->root, entry);
  /* Tag any component defs that live in the entry file itself */
  tag_components_in_root(result.ast->root, entry_path);

  cord_set_clear(&visited);
  free(project_root);
  return result;
}

char *compiler_project_root(const char *entry_path) {
  if (!entry_path) return NULL;
  return find_project_root(entry_path);
}

char *compiler_resolve_module(const char *from_file, const char *mod_path,
                              const char *project_root) {
  if (!from_file || !mod_path) return NULL;
  return resolve_module_file(from_file, mod_path, project_root);
}

char *compiler_module_export_name(const char *mod_path, const char *alias) {
  if (!mod_path && !(alias && *alias)) return NULL;
  return module_export_name(mod_path ? mod_path : "", alias);
}

int compiler_is_module_ref(const char *s) { return path_is_module_ref(s); }

void compiler_wrap_module_body(Node *root, const char *export_name,
                               const char *file_path) {
  ensure_component_wrapper(root, export_name, file_path);
  tag_components_in_root(root, file_path);
}
