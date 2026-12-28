#ifndef CORDLANG_REACT_SCAFFOLD_INTERNAL_H
#define CORDLANG_REACT_SCAFFOLD_INTERNAL_H
#include "adapters/outbound/backends/react/react_backend.h"
#include "adapters/outbound/backends/presets/preset_registry.h"
#include "adapters/outbound/backends/shared/theme_css.h"
#include "adapters/outbound/fonts/font_cache.h"
#include "adapters/outbound/text/html_escape.h"
#include "adapters/outbound/json/json_mini.h"
#include "application/ports/fs_port.h"
#include "domain/ir/ir.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  char *out_root;
  int rc;
  int n_files;
  char files[128][256];
} ScaffoldCtx;
int react_scaffold_write_path(const char *dir, const char *rel, const char *content);
int react_scaffold_scaffold_write_src(const char *rel_from_src, const char *content,
                              void *userdata);
int react_scaffold_cfg_string(const char *json, const char *key, char *out, size_t outsz);
void react_scaffold_load_html_meta(const char *project_dir, char *lang, size_t lang_sz,
                           char *title, size_t title_sz);
int react_scaffold_write_vite_skeleton(const char *project_dir, const char *out);
void react_scaffold_print_tree(ScaffoldCtx *ctx);
void react_scaffold_scaffold_public_assets(const char *project_dir, const char *out);
const char *react_scaffold_index_css(void);

#endif
