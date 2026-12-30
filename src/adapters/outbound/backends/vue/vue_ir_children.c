#include "adapters/outbound/backends/vue/vue_ir_internal.h"

static void append_markup_text(StrBuf *sb, const char *value) {
  const char *p = value ? value : "";
  for (; *p; p++) {
    switch (*p) {
    case '&': vue_sb_append(sb, "&amp;"); break;
    case '<': vue_sb_append(sb, "&lt;"); break;
    case '>': vue_sb_append(sb, "&gt;"); break;
    case '{':
      if (p[1] == '{') { vue_sb_append(sb, "&#123;"); break; }
      /* fall through */
    default: {
      char c[2] = {*p, 0};
      vue_sb_append(sb, c);
      break;
    }
    }
  }
}

void vue_emit_interp_expr(StrBuf *sb, const char *expr) {
  if (!expr) {
    vue_sb_append(sb, "{{ }}");
    return;
  }
  /* Vue template: refs auto-unwrap; stores are refs too */
  vue_sb_appendf(sb, "{{ %s }}", expr);
}

void vue_gen_text_or_interp_ir(StrBuf *sb, IrNode *node, int depth) {
  if (node->kind == IR_INTERP && node->value && node->n_kids == 0) {
    vue_sb_indent(sb, depth);
    vue_emit_interp_expr(sb, node->value);
    vue_sb_append(sb, "\n");
    return;
  }
  if (node->kind == IR_INTERP && node->n_kids > 0) {
    vue_sb_indent(sb, depth);
    for (size_t i = 0; i < node->n_kids; i++) {
      IrNode *c = node->kids[i];
      if (c->kind == IR_TEXT && c->value) {
        char *plain = interp_plain_text(c->value);
        if (plain) append_markup_text(sb, plain);
        free(plain);
      } else if (c->kind == IR_INTERP && c->value)
        vue_emit_interp_expr(sb, c->value);
    }
    vue_sb_append(sb, "\n");
    return;
  }
  if (node->kind == IR_TEXT) {
    if (node->value && strcmp(node->value, "__else__") == 0) return;
    vue_sb_indent(sb, depth);
    if (node->value && interp_has(node->value)) {
      const char *p = node->value;
      while (*p) {
        const char *hash = strstr(p, "#{");
        if (!hash) {
          char *plain = interp_plain_text(p);
          if (plain) append_markup_text(sb, plain);
          free(plain);
          break;
        }
        if (hash > node->value && hash[-1] == '\\') {
          /* literal \#{…}: emit text before \, then #{…} without '\' */
          if (hash - 1 > p) {
            size_t n = (size_t)((hash - 1) - p);
            char *tmp = malloc(n + 1);
            if (tmp) {
              memcpy(tmp, p, n);
              tmp[n] = '\0';
              append_markup_text(sb, tmp);
              free(tmp);
            }
          }
          const char *end = strchr(hash + 2, '}');
          if (!end) {
            append_markup_text(sb, hash);
            break;
          }
          size_t n = (size_t)(end - hash + 1);
          char *tmp = malloc(n + 1);
          if (tmp) {
            memcpy(tmp, hash, n);
            tmp[n] = '\0';
            append_markup_text(sb, tmp);
            free(tmp);
          }
          p = end + 1;
          continue;
        }
        if (hash > p) {
          char tmp[512];
          size_t n = (size_t)(hash - p);
          if (n >= sizeof(tmp)) n = sizeof(tmp) - 1;
          memcpy(tmp, p, n);
          tmp[n] = '\0';
          append_markup_text(sb, tmp);
        }
        const char *end = strchr(hash + 2, '}');
        if (!end) {
          append_markup_text(sb, hash);
          break;
        }
        char expr[256];
        size_t en = (size_t)(end - (hash + 2));
        if (en >= sizeof(expr)) en = sizeof(expr) - 1;
        memcpy(expr, hash + 2, en);
        expr[en] = '\0';
        vue_emit_interp_expr(sb, expr);
        p = end + 1;
      }
      vue_sb_append(sb, "\n");
    } else {
      char *plain = interp_plain_text(node->value);
      append_markup_text(sb, plain);
      free(plain);
      vue_sb_append(sb, "\n");
    }
  }
}

int vue_is_markup_child_kind(IrKind k) {
  return k == IR_ELEMENT || k == IR_TEXT || k == IR_FOR || k == IR_IF ||
         k == IR_INTERP || k == IR_SLOT || k == IR_AWAIT || k == IR_SNIPPET ||
         k == IR_RENDER;
}

void vue_gen_children_ir(StrBuf *sb, IrNode *node, int depth, int use_router) {
  for (size_t i = 0; i < node->n_kids; i++) {
    IrNode *child = node->kids[i];
    if (!child || child->kind == IR_ATTR || child->kind == IR_EVENT) continue;
    if (child->kind == IR_FOR) {
      const char *var = child->name ? child->name : "item";
      const char *list = child->value ? child->value : "items";
      const char *key = ir_attr(child, "key");
      vue_sb_indent(sb, depth);
      char *escaped_list = cord_markup_escape_dup(list);
      char *escaped_key = cord_markup_escape_dup(key ? key : var);
      vue_sb_appendf(sb, "<template v-for=\"%s in (%s || [])\" :key=\"%s\">\n",
                     var, escaped_list ? escaped_list : "", escaped_key ? escaped_key : "");
      free(escaped_list);
      free(escaped_key);
      vue_gen_children_ir(sb, child, depth + 1, use_router);
      vue_sb_indent(sb, depth);
      vue_sb_append(sb, "</template>\n");
    } else if (child->kind == IR_IF) {
      const char *cond = child->value ? child->value : "true";
      IrNode *otherwise = ir_else_for(node, i);
      vue_sb_indent(sb, depth);
      char *escaped = cord_markup_escape_dup(cond);
      vue_sb_appendf(sb, "<template v-if=\"%s\">\n", escaped ? escaped : "");
      free(escaped);
      vue_gen_children_ir(sb, child, depth + 1, use_router);
      if (otherwise) {
        vue_sb_indent(sb, depth);
        vue_sb_append(sb, "</template>\n<template v-else>\n");
        vue_gen_children_ir(sb, otherwise, depth + 1, use_router);
        i++;
      }
      vue_sb_indent(sb, depth);
      vue_sb_append(sb, "</template>\n");
    } else if (child->kind == IR_TEXT || child->kind == IR_INTERP) {
      vue_gen_text_or_interp_ir(sb, child, depth);
    } else if (child->kind == IR_SLOT) {
      vue_sb_indent(sb, depth);
      vue_sb_append(sb, "<slot />\n");
    } else if (irw_hook_is(child, "empty")) {
      const char *cond = child->value ? child->value : "true";
      vue_sb_indent(sb, depth);
      char *escaped = cord_markup_escape_dup(cond);
      vue_sb_appendf(sb, "<template v-if=\"%s\">\n", escaped ? escaped : "");
      free(escaped);
      vue_gen_children_ir(sb, child, depth + 1, use_router);
      vue_sb_indent(sb, depth);
      vue_sb_append(sb, "</template>\n");
    } else if (irw_hook_is(child, "loading") || irw_hook_is(child, "suspense")) {
      for (size_t j = 0; j < child->n_kids; j++) {
        IrNode *ch = child->kids[j];
        if (ch->kind == IR_ATTR) continue;
        if (ch->kind == IR_ELEMENT && ch->name &&
            strcmp(ch->name, "__fallback__") == 0)
          continue;
        vue_gen_node_ir(sb, ch, depth, use_router);
      }
    } else if (irw_hook_is(child, "head")) {
      if (child->value) {
        char title_e[512];
        html_escape_to(title_e, sizeof(title_e), child->value);
        vue_sb_indent(sb, depth);
        vue_sb_append(sb, "<template>\n");
        vue_sb_indent(sb, depth + 1);
        vue_sb_appendf(sb, "<title>%s</title>\n", title_e);
        vue_sb_indent(sb, depth);
        vue_sb_append(sb, "</template>\n");
      }
    } else if (child->kind == IR_AWAIT || child->kind == IR_SNIPPET ||
               child->kind == IR_RENDER || irw_hook_is(child, "portal")) {
      vue_gen_node_ir(sb, child, depth, use_router);
    } else if (!vue_is_ir_script_decl(child) && child->kind != IR_COMPONENT &&
               child->kind != IR_LAYOUT && child->kind != IR_ROUTE) {
      vue_gen_node_ir(sb, child, depth, use_router);
    }
  }
}
