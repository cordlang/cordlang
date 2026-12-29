CC ?= gcc
# c17 + POSIX (strdup, etc. on glibc). On Windows MinGW, extra define is harmless.
CFLAGS = -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-function \
	-Wno-format-truncation -g -std=c17 \
	-D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L -Isrc
TARGET = cordlang

# Optional: make VERSION=0.0.013-alpha.1  (embeds into cordlang --version)
ifdef VERSION
  CFLAGS += -DCORDLANG_VERSION=\"$(VERSION)\"
endif

# Optional: make RELEASE=1  → -O2, drop debug -g
ifeq ($(RELEASE),1)
  CFLAGS := $(filter-out -g,$(CFLAGS)) -O2
endif

SRC = \
  src/main.c \
  src/domain/ast/ast.c \
  src/domain/diagnostics/diag.c \
  src/domain/interpreter/interp.c \
  src/domain/interpreter/interp_js.c \
  src/domain/interpreter/interp_html.c \
  src/domain/ir/ir.c \
  src/domain/ir/ir_convert.c \
  src/domain/ir/ir_convert_declarations.c \
  src/domain/ir/ir_node.c \
  src/domain/ir/ir_walk.c \
  src/domain/ir/ir_dump.c \
  src/domain/ir/ir_pass.c \
  src/domain/expressions/expr.c \
  src/domain/expressions/expr_lexer.c \
  src/domain/expressions/expr_parser.c \
  src/application/project/init_service.c \
  src/application/project/add_service.c \
  src/application/project/preset_service.c \
  src/application/compiler/compile_service.c \
  src/application/compiler/check_service.c \
  src/application/compiler/check_collect.c \
  src/application/compiler/check_diagnostics.c \
  src/application/compiler/analyze_service.c \
  src/application/symbols/symbols_service.c \
  src/application/symbols/symbols_text.c \
  src/application/symbols/symbols_locations.c \
  src/application/symbols/symbols_project.c \
  src/application/compiler/fmt_service.c \
  src/application/project/run_service.c \
  src/application/project/watch_service.c \
  src/application/preview/preview_service.c \
  src/application/preview/preview_context.c \
  src/application/preview/preview_response.c \
  src/application/preview/preview_module.c \
  src/application/preview/preview_routes.c \
  src/application/preview/preview_smoke.c \
  src/application/preview/preview_build_esm.c \
  src/application/lsp/lsp_service.c \
  src/application/lsp/lsp_docs.c \
  src/application/lsp/lsp_json.c \
  src/application/lsp/lsp_diagnostics.c \
  src/application/lsp/lsp_symbols.c \
  src/application/lsp/lsp_references.c \
  src/application/lsp/lsp_rename.c \
  src/application/lsp/lsp_completion.c \
  src/application/lsp/lsp_formatting.c \
  src/application/lsp/lsp_hover.c \
  src/application/lsp/lsp_code_action.c \
  src/adapters/inbound/cli/cli.c \
  src/adapters/inbound/cli/cli_ai.c \
  src/adapters/inbound/cli/cli_build.c \
  src/adapters/inbound/cli/cli_check.c \
  src/adapters/inbound/cli/cli_compile.c \
  src/adapters/inbound/cli/cli_fmt.c \
  src/adapters/inbound/cli/cli_usage.c \
  src/adapters/outbound/fs/fs.c \
  src/adapters/outbound/fs/fs_memory.c \
  src/adapters/outbound/fs/fs_path.c \
  src/adapters/outbound/fs/fs_copy.c \
  src/adapters/outbound/fs/fs_walk.c \
  src/adapters/outbound/process/process_spawn.c \
  src/adapters/outbound/json/json_mini.c \
  src/adapters/outbound/text/html_escape.c \
  src/adapters/outbound/lexer/lexer.c \
  src/adapters/outbound/lexer/lexer_tokens.c \
  src/adapters/outbound/parser/parser.c \
  src/adapters/outbound/parser/parser_attrs.c \
  src/adapters/outbound/parser/parser_body.c \
  src/adapters/outbound/parser/parser_content.c \
  src/adapters/outbound/parser/parser_control.c \
  src/adapters/outbound/parser/parser_data.c \
  src/adapters/outbound/parser/parser_declarations.c \
  src/adapters/outbound/parser/parser_events.c \
  src/adapters/outbound/parser/parser_modules.c \
  src/adapters/outbound/parser/parser_react.c \
  src/adapters/outbound/parser/parser_react_boundaries.c \
  src/adapters/outbound/parser/parser_react_declarations.c \
  src/adapters/outbound/parser/parser_react_effects.c \
  src/adapters/outbound/parser/parser_react_resources.c \
  src/adapters/outbound/parser/parser_collection.c \
  src/adapters/outbound/parser/parser_ui.c \
  src/adapters/outbound/parser/parser_statement.c \
  src/adapters/outbound/parser/parser_style_attrs.c \
  src/adapters/outbound/compiler/compiler.c \
  src/adapters/outbound/compiler/compiler_paths.c \
  src/adapters/outbound/compiler/compiler_modules.c \
  src/adapters/outbound/compiler/compiler_project.c \
  src/adapters/outbound/backends/registry/registry.c \
  src/adapters/outbound/backends/presets/preset_registry.c \
  src/adapters/outbound/backends/presets/preset_packages.c \
  src/adapters/outbound/backends/presets/preset_bridges.c \
  src/adapters/outbound/backends/source_maps/source_attr.c \
  src/adapters/outbound/backends/source_maps/source_attr_file.c \
  src/adapters/outbound/backends/shared/cord_class.c \
  src/adapters/outbound/backends/shared/cord_class_emit.c \
  src/adapters/outbound/backends/shared/theme_css.c \
  src/adapters/outbound/backends/shared/theme_css_core.c \
  src/adapters/outbound/backends/shared/theme_css_shared.c \
  src/adapters/outbound/backends/shared/theme_css_ir.c \
  src/adapters/outbound/fonts/font_cache.c \
  src/adapters/outbound/fonts/font_download.c \
  src/adapters/outbound/backends/react/react_backend.c \
  src/adapters/outbound/backends/react/react_ir.c \
  src/adapters/outbound/backends/react/react_ir_support.c \
  src/adapters/outbound/backends/react/react_ir_project_scan.c \
  src/adapters/outbound/backends/react/react_ir_project_units.c \
  src/adapters/outbound/backends/react/react_ir_element_attrs.c \
  src/adapters/outbound/backends/react/react_ir_element.c \
  src/adapters/outbound/backends/react/react_ir_nodes.c \
  src/adapters/outbound/backends/react/react_ir_component.c \
  src/adapters/outbound/backends/react/react_ir_component_derived.c \
  src/adapters/outbound/backends/react/react_ir_module.c \
  src/adapters/outbound/backends/react/react_ir_app.c \
  src/adapters/outbound/backends/react/react_scaffold.c \
  src/adapters/outbound/backends/react/react_scaffold_support.c \
  src/adapters/outbound/backends/react/react_scaffold_templates.c \
  src/adapters/outbound/backends/react/react_scaffold_facade.c \
  src/adapters/outbound/backends/react/react_scaffold_css.c \
  src/adapters/outbound/backends/svelte/svelte_backend.c \
  src/adapters/outbound/backends/svelte/svelte_backend_support.c \
  src/adapters/outbound/backends/svelte/svelte_backend_directives.c \
  src/adapters/outbound/backends/svelte/svelte_backend_classes.c \
  src/adapters/outbound/backends/svelte/svelte_backend_project_scan.c \
  src/adapters/outbound/backends/svelte/svelte_backend_project_units.c \
  src/adapters/outbound/backends/svelte/svelte_backend_element.c \
  src/adapters/outbound/backends/svelte/svelte_backend_children.c \
  src/adapters/outbound/backends/svelte/svelte_backend_nodes.c \
  src/adapters/outbound/backends/svelte/svelte_backend_component_helpers.c \
  src/adapters/outbound/backends/svelte/svelte_backend_module_imports.c \
  src/adapters/outbound/backends/svelte/svelte_backend_module_props.c \
  src/adapters/outbound/backends/svelte/svelte_backend_module_state.c \
  src/adapters/outbound/backends/svelte/svelte_backend_module_context.c \
  src/adapters/outbound/backends/svelte/svelte_backend_app.c \
  src/adapters/outbound/backends/svelte/svelte_scaffold.c \
  src/adapters/outbound/backends/svelte/svelte_scaffold_support.c \
  src/adapters/outbound/backends/svelte/svelte_scaffold_templates.c \
  src/adapters/outbound/backends/svelte/svelte_scaffold_facade.c \
  src/adapters/outbound/backends/vue/vue_backend.c \
  src/adapters/outbound/backends/vue/vue_ir.c \
  src/adapters/outbound/backends/vue/vue_ir_support.c \
  src/adapters/outbound/backends/vue/vue_ir_directives.c \
  src/adapters/outbound/backends/vue/vue_ir_classes.c \
  src/adapters/outbound/backends/vue/vue_ir_project_scan.c \
  src/adapters/outbound/backends/vue/vue_ir_project_units.c \
  src/adapters/outbound/backends/vue/vue_ir_element.c \
  src/adapters/outbound/backends/vue/vue_ir_children.c \
  src/adapters/outbound/backends/vue/vue_ir_nodes.c \
  src/adapters/outbound/backends/vue/vue_ir_component_helpers.c \
  src/adapters/outbound/backends/vue/vue_ir_module_imports.c \
  src/adapters/outbound/backends/vue/vue_ir_module_props.c \
  src/adapters/outbound/backends/vue/vue_ir_module_state.c \
  src/adapters/outbound/backends/vue/vue_ir_module_context.c \
  src/adapters/outbound/backends/vue/vue_ir_app.c \
  src/adapters/outbound/backends/vue/vue_scaffold.c \
  src/adapters/outbound/backends/vue/vue_scaffold_support.c \
  src/adapters/outbound/backends/vue/vue_scaffold_templates.c \
  src/adapters/outbound/backends/vue/vue_scaffold_facade.c \
  src/adapters/outbound/backends/solid/solid_backend.c \
  src/adapters/outbound/backends/solid/solid_ir.c \
  src/adapters/outbound/backends/solid/solid_ir_support.c \
  src/adapters/outbound/backends/solid/solid_ir_styles.c \
  src/adapters/outbound/backends/solid/solid_ir_project_scan.c \
  src/adapters/outbound/backends/solid/solid_ir_project_units.c \
  src/adapters/outbound/backends/solid/solid_ir_element_attrs.c \
  src/adapters/outbound/backends/solid/solid_ir_element.c \
  src/adapters/outbound/backends/solid/solid_ir_nodes.c \
  src/adapters/outbound/backends/solid/solid_ir_component.c \
  src/adapters/outbound/backends/solid/solid_ir_component_derived.c \
  src/adapters/outbound/backends/solid/solid_ir_module.c \
  src/adapters/outbound/backends/solid/solid_ir_app.c \
  src/adapters/outbound/backends/solid/solid_scaffold.c \
  src/adapters/outbound/backends/solid/solid_scaffold_support.c \
  src/adapters/outbound/backends/solid/solid_scaffold_templates.c \
  src/adapters/outbound/backends/solid/solid_scaffold_facade.c \
  src/adapters/outbound/backends/static_html/static_html.c \
  src/adapters/outbound/backends/static_html/static_html_buffer.c \
  src/adapters/outbound/backends/static_html/static_html_bindings.c \
  src/adapters/outbound/backends/static_html/static_html_warnings.c \
  src/adapters/outbound/backends/static_html/static_html_attrs.c \
  src/adapters/outbound/backends/static_html/static_html_elements.c \
  src/adapters/outbound/backends/static_html/static_html_render.c \
  src/adapters/outbound/backends/email/email_backend.c \
  src/adapters/outbound/backends/pdf/pdf_backend.c \
  src/adapters/outbound/backends/next/next_backend.c \
  src/adapters/outbound/backends/sveltekit/sveltekit_backend.c \
  src/adapters/outbound/backends/html/html_backend.c \
  src/adapters/outbound/backends/html/html_backend_buffer.c \
  src/adapters/outbound/backends/html/html_backend_styles.c \
  src/adapters/outbound/backends/html/html_backend_state.c \
  src/adapters/outbound/backends/html/html_backend_live_text.c \
  src/adapters/outbound/backends/html/html_backend_ast_classes.c \
  src/adapters/outbound/backends/html/html_backend_ast_element.c \
  src/adapters/outbound/backends/html/html_backend_ast_render.c \
  src/adapters/outbound/backends/html/html_backend_ir_classes.c \
  src/adapters/outbound/backends/html/html_backend_ir_element.c \
  src/adapters/outbound/backends/html/html_backend_ir_render.c \
  src/adapters/outbound/backends/html/html_backend_scaffold.c \
  src/adapters/outbound/backends/html/html_backend_runtime.c \
  src/adapters/outbound/backends/esm/esm_ir.c \
  src/adapters/outbound/backends/esm/esm_ir_support.c \
  src/adapters/outbound/backends/esm/esm_ir_imports.c \
  src/adapters/outbound/backends/esm/esm_ir_project.c \
  src/adapters/outbound/backends/esm/esm_ir_props.c \
  src/adapters/outbound/backends/esm/esm_ir_element.c \
  src/adapters/outbound/backends/esm/esm_ir_nodes.c \
  src/adapters/outbound/backends/esm/esm_ir_component.c \
  src/adapters/outbound/backends/esm/esm_ir_routes.c \
  src/adapters/outbound/backends/esm/esm_ir_generate.c \
  src/adapters/outbound/backends/esm/esm_runtime.c \
  src/adapters/outbound/backends/esm/esm_runtime_part1.c \
  src/adapters/outbound/backends/esm/esm_runtime_part2.c \
  src/adapters/outbound/backends/esm/esm_runtime_part3.c \
  src/adapters/outbound/backends/esm/esm_runtime_part4.c \
  src/adapters/outbound/backends/esm/esm_error.c \
  src/adapters/outbound/backends/esm/esm_css.c \
  src/adapters/outbound/backends/esm/esm_css_base.c \
  src/adapters/outbound/backends/esm/esm_css_collect.c \
  src/adapters/outbound/backends/esm/esm_css_values.c \
  src/adapters/outbound/backends/esm/esm_css_colors.c \
  src/adapters/outbound/backends/esm/esm_css_spacing.c \
  src/adapters/outbound/backends/esm/esm_css_display.c \
  src/adapters/outbound/backends/esm/esm_css_rules.c \
  src/adapters/outbound/runtime/preview_server.c \
  src/adapters/outbound/runtime/dev_server.c \
  src/adapters/outbound/runtime/dev_server_http.c \
  src/adapters/outbound/runtime/dev_server_sse.c \
  src/adapters/outbound/runtime/dev_server_assets.c \
  src/adapters/outbound/runtime/dev_watch.c \
  src/adapters/outbound/term/term_log.c

# Optional sanitizers: make ASAN=1
ifeq ($(ASAN),1)
  CFLAGS += -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS += -fsanitize=address,undefined
endif

# Windows (MinGW) needs Winsock and ShellExecuteA
ifeq ($(OS),Windows_NT)
  LDFLAGS = -lws2_32 -lshell32
else
  LDFLAGS =
endif

.PHONY: all clean test goldens bench wasm

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $(SRC) $(LDFLAGS)

clean:
	rm -f $(TARGET) $(TARGET).exe

# ── WASM playground (Docker + emscripten/emsdk) ───────────
# Requires Docker. Outputs playground/cordlang.js + playground/cordlang.wasm
WASM_SRC = \
  src/adapters/inbound/wasm/wasm_api.c \
  src/adapters/inbound/wasm/wasm_project.c \
  src/adapters/inbound/wasm/wasm_result.c \
  src/domain/ast/ast.c \
  src/domain/diagnostics/diag.c \
  src/domain/interpreter/interp.c \
  src/domain/interpreter/interp_js.c \
  src/domain/interpreter/interp_html.c \
  src/domain/ir/ir.c \
  src/domain/ir/ir_convert.c \
  src/domain/ir/ir_convert_declarations.c \
  src/domain/ir/ir_node.c \
  src/domain/ir/ir_walk.c \
  src/domain/ir/ir_dump.c \
  src/domain/ir/ir_pass.c \
  src/domain/expressions/expr.c \
  src/domain/expressions/expr_lexer.c \
  src/domain/expressions/expr_parser.c \
  src/application/compiler/compile_service.c \
  src/application/compiler/check_service.c \
  src/application/compiler/check_collect.c \
  src/application/compiler/check_diagnostics.c \
  src/adapters/outbound/fs/fs.c \
  src/adapters/outbound/fs/fs_memory.c \
  src/adapters/outbound/fs/fs_path.c \
  src/adapters/outbound/fs/fs_copy.c \
  src/adapters/outbound/fs/fs_walk.c \
  src/adapters/outbound/process/process_spawn.c \
  src/adapters/outbound/json/json_mini.c \
  src/adapters/outbound/text/html_escape.c \
  src/adapters/outbound/lexer/lexer.c \
  src/adapters/outbound/lexer/lexer_tokens.c \
  src/adapters/outbound/parser/parser.c \
  src/adapters/outbound/parser/parser_attrs.c \
  src/adapters/outbound/parser/parser_body.c \
  src/adapters/outbound/parser/parser_content.c \
  src/adapters/outbound/parser/parser_control.c \
  src/adapters/outbound/parser/parser_data.c \
  src/adapters/outbound/parser/parser_declarations.c \
  src/adapters/outbound/parser/parser_events.c \
  src/adapters/outbound/parser/parser_modules.c \
  src/adapters/outbound/parser/parser_react.c \
  src/adapters/outbound/parser/parser_react_boundaries.c \
  src/adapters/outbound/parser/parser_react_declarations.c \
  src/adapters/outbound/parser/parser_react_effects.c \
  src/adapters/outbound/parser/parser_react_resources.c \
  src/adapters/outbound/parser/parser_collection.c \
  src/adapters/outbound/parser/parser_ui.c \
  src/adapters/outbound/parser/parser_statement.c \
  src/adapters/outbound/parser/parser_style_attrs.c \
  src/adapters/outbound/compiler/compiler.c \
  src/adapters/outbound/compiler/compiler_paths.c \
  src/adapters/outbound/compiler/compiler_modules.c \
  src/adapters/outbound/compiler/compiler_project.c \
  src/adapters/outbound/backends/registry/registry.c \
  src/adapters/outbound/backends/presets/preset_registry.c \
  src/adapters/outbound/backends/presets/preset_packages.c \
  src/adapters/outbound/backends/presets/preset_bridges.c \
  src/adapters/outbound/backends/source_maps/source_attr.c \
  src/adapters/outbound/backends/source_maps/source_attr_file.c \
  src/adapters/outbound/backends/shared/cord_class.c \
  src/adapters/outbound/backends/shared/cord_class_emit.c \
  src/adapters/outbound/backends/shared/theme_css.c \
  src/adapters/outbound/backends/shared/theme_css_core.c \
  src/adapters/outbound/backends/shared/theme_css_shared.c \
  src/adapters/outbound/backends/shared/theme_css_ir.c \
  src/adapters/outbound/fonts/font_cache.c \
  src/adapters/outbound/fonts/font_download.c \
  src/adapters/outbound/backends/react/react_backend.c \
  src/adapters/outbound/backends/react/react_ir.c \
  src/adapters/outbound/backends/react/react_ir_support.c \
  src/adapters/outbound/backends/react/react_ir_project_scan.c \
  src/adapters/outbound/backends/react/react_ir_project_units.c \
  src/adapters/outbound/backends/react/react_ir_element_attrs.c \
  src/adapters/outbound/backends/react/react_ir_element.c \
  src/adapters/outbound/backends/react/react_ir_nodes.c \
  src/adapters/outbound/backends/react/react_ir_component.c \
  src/adapters/outbound/backends/react/react_ir_component_derived.c \
  src/adapters/outbound/backends/react/react_ir_module.c \
  src/adapters/outbound/backends/react/react_ir_app.c \
  src/adapters/outbound/backends/svelte/svelte_backend.c \
  src/adapters/outbound/backends/svelte/svelte_backend_support.c \
  src/adapters/outbound/backends/svelte/svelte_backend_directives.c \
  src/adapters/outbound/backends/svelte/svelte_backend_classes.c \
  src/adapters/outbound/backends/svelte/svelte_backend_project_scan.c \
  src/adapters/outbound/backends/svelte/svelte_backend_project_units.c \
  src/adapters/outbound/backends/svelte/svelte_backend_element.c \
  src/adapters/outbound/backends/svelte/svelte_backend_children.c \
  src/adapters/outbound/backends/svelte/svelte_backend_nodes.c \
  src/adapters/outbound/backends/svelte/svelte_backend_component_helpers.c \
  src/adapters/outbound/backends/svelte/svelte_backend_module_imports.c \
  src/adapters/outbound/backends/svelte/svelte_backend_module_props.c \
  src/adapters/outbound/backends/svelte/svelte_backend_module_state.c \
  src/adapters/outbound/backends/svelte/svelte_backend_module_context.c \
  src/adapters/outbound/backends/svelte/svelte_backend_app.c \
  src/adapters/outbound/backends/vue/vue_backend.c \
  src/adapters/outbound/backends/vue/vue_ir.c \
  src/adapters/outbound/backends/vue/vue_ir_support.c \
  src/adapters/outbound/backends/vue/vue_ir_directives.c \
  src/adapters/outbound/backends/vue/vue_ir_classes.c \
  src/adapters/outbound/backends/vue/vue_ir_project_scan.c \
  src/adapters/outbound/backends/vue/vue_ir_project_units.c \
  src/adapters/outbound/backends/vue/vue_ir_element.c \
  src/adapters/outbound/backends/vue/vue_ir_children.c \
  src/adapters/outbound/backends/vue/vue_ir_nodes.c \
  src/adapters/outbound/backends/vue/vue_ir_component_helpers.c \
  src/adapters/outbound/backends/vue/vue_ir_module_imports.c \
  src/adapters/outbound/backends/vue/vue_ir_module_props.c \
  src/adapters/outbound/backends/vue/vue_ir_module_state.c \
  src/adapters/outbound/backends/vue/vue_ir_module_context.c \
  src/adapters/outbound/backends/vue/vue_ir_app.c \
  src/adapters/outbound/backends/static_html/static_html.c \
  src/adapters/outbound/backends/static_html/static_html_buffer.c \
  src/adapters/outbound/backends/static_html/static_html_bindings.c \
  src/adapters/outbound/backends/static_html/static_html_warnings.c \
  src/adapters/outbound/backends/static_html/static_html_attrs.c \
  src/adapters/outbound/backends/static_html/static_html_elements.c \
  src/adapters/outbound/backends/static_html/static_html_render.c \
  src/adapters/outbound/backends/email/email_backend.c \
  src/adapters/outbound/backends/html/html_backend.c \
  src/adapters/outbound/backends/html/html_backend_buffer.c \
  src/adapters/outbound/backends/html/html_backend_styles.c \
  src/adapters/outbound/backends/html/html_backend_state.c \
  src/adapters/outbound/backends/html/html_backend_live_text.c \
  src/adapters/outbound/backends/html/html_backend_ast_classes.c \
  src/adapters/outbound/backends/html/html_backend_ast_element.c \
  src/adapters/outbound/backends/html/html_backend_ast_render.c \
  src/adapters/outbound/backends/html/html_backend_ir_classes.c \
  src/adapters/outbound/backends/html/html_backend_ir_element.c \
  src/adapters/outbound/backends/html/html_backend_ir_render.c \
  src/adapters/outbound/backends/html/html_backend_scaffold.c \
  src/adapters/outbound/backends/html/html_backend_runtime.c \
  src/adapters/outbound/backends/esm/esm_ir.c \
  src/adapters/outbound/backends/esm/esm_ir_support.c \
  src/adapters/outbound/backends/esm/esm_ir_imports.c \
  src/adapters/outbound/backends/esm/esm_ir_project.c \
  src/adapters/outbound/backends/esm/esm_ir_props.c \
  src/adapters/outbound/backends/esm/esm_ir_element.c \
  src/adapters/outbound/backends/esm/esm_ir_nodes.c \
  src/adapters/outbound/backends/esm/esm_ir_component.c \
  src/adapters/outbound/backends/esm/esm_ir_routes.c \
  src/adapters/outbound/backends/esm/esm_ir_generate.c

wasm:
	@bash playground/build_wasm.sh

# Golden snapshot tests (react + svelte codegen)
# On Windows: powershell -File tests/run_tests.ps1
# Update goldens: make goldens  OR  tests/run_tests.bat -UpdateGoldens
test: $(TARGET)
ifeq ($(OS),Windows_NT)
	powershell -NoProfile -ExecutionPolicy Bypass -File tests/run_tests.ps1
else
	@bash tests/run_tests.sh
endif

# G4: my-app react+svelte vite build (requires Node.js/npm)
.PHONY: test-myapp
test-myapp: $(TARGET)
ifeq ($(OS),Windows_NT)
	powershell -NoProfile -ExecutionPolicy Bypass -File tests/run_myapp_check.ps1
else
	@bash tests/run_myapp_check.sh
endif

goldens: $(TARGET)
ifeq ($(OS),Windows_NT)
	powershell -NoProfile -ExecutionPolicy Bypass -File tests/run_tests.ps1 -UpdateGoldens
else
	@bash tests/run_tests.sh --update
endif

# Compile-time benches + Cord vs JSX/Svelte size compare (not on default CI)
.PHONY: bench
bench: $(TARGET)
	@chmod +x bench/run_bench.sh bench/compare/run_compare.sh
	@bash bench/run_bench.sh
	@bash bench/compare/run_compare.sh
