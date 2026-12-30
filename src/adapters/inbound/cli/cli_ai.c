#include "application/ports/compiler_port.h"
#include "adapters/inbound/cli/cli_internal.h"
#include "adapters/outbound/backends/presets/preset_registry.h"
#include "application/compiler/analyze_service.h"
#include "application/compiler/check_service.h"
#include "application/ports/fs_port.h"
#include "application/project/preset_service.h"
#include "domain/diagnostics/diag.h"
#include "domain/meta/version.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Minimal working example for small edits. Keep the full contract as default. */
static int ai_print_mini(void) {
  puts("Edit src/*.cord, never dist/. Indent two spaces. Example:\n"
       "```cord\n"
       "def Counter\n"
       "  props label=\"Count\"\n"
       "  state n=0\n"
       "  col gap=8\n"
       "    h2=label bold\n"
       "    p \"Total: #{n}\"\n"
       "    btn \"+\" @click=setN(n+1)\n"
       "```\n"
       "tag=path displays a value. Use bind=name for inputs, if/else, "
       "for x in items key=x.id. Declare props. No JSX. "
       "Run cordlang check --json, fix errors, test with cordlang run. "
       "For routing, presets or advanced UI use cordlang ai context.");
  char names[16][PRESET_NAME_LEN];
  int count = preset_load_from_project(".", names, 16);
  if (count > 0) {
    printf("Presets:");
    for (int i = 0; i < count; i++) printf(" %s", names[i]);
    putchar('\n');
  }
  return 0;
}

static int ai_print_context(void) {
  static const char *paths[] = {
      "docs/AI_CONTEXT.md",
      "cordlang/docs/AI_CONTEXT.md",
      "../docs/AI_CONTEXT.md",
      NULL,
  };
  int printed = 0;
  for (int i = 0; paths[i]; i++) {
    if (!fs_exists(paths[i])) continue;
    size_t len = 0;
    char *body = fs_read_file(paths[i], &len);
    if (!body) continue;
    fwrite(body, 1, len, stdout);
    if (len == 0 || body[len - 1] != '\n') fputc('\n', stdout);
    free(body);
    printed = 1;
    break;
  }
  if (!printed) {
    printf("# Cordlang AI context (embedded fallback)\n\n");
    printf("Prefer .cord over JSX. Use #{expr}, @click=, state/setX.\n");
    printf("Validate: cordlang check [--json]\n");
    printf("Schema: docs/schema/attrs.json · Skill: skills/write-cord/\n");
    printf("Capabilities: presets icons/motion/charts — see docs/LIBRARIES.md\n");
    printf("Full file missing — open docs/AI_CONTEXT.md from the repo.\n");
  }
  /* Append active project presets when cordlang.json is nearby */
  {
    char names[16][PRESET_NAME_LEN];
    const char *dirs[] = {".", "my-app", NULL};
    for (int d = 0; dirs[d]; d++) {
      int n = preset_load_from_project(dirs[d], names, 16);
      if (n < 0) continue;
      printf("\n## Project presets (%s)\n\n", dirs[d]);
      if (n == 0)
        printf("(none — `cordlang preset add icons motion`)\n");
      else {
        for (int i = 0; i < n; i++) printf("- %s\n", names[i]);
      }
      printf("\nBackends: react, svelte, vue, solid (adapters merge npm per target).\n");
      break;
    }
  }
  return 0;
}
static int ai_doctor(int argc, char **argv) {
  const char *path = NULL;
  for (int i = 0; i < argc; i++) {
    if (argv[i][0] != '-' && !path) path = argv[i];
    else {
      fprintf(stderr, "Error: unexpected doctor argument: %s\n", argv[i]);
      return 1;
    }
  }
  char *entry = cli_resolve_check_entry(path);
  if (!entry) return 1;

  printf("cordlang ai doctor\n");
  printf("  version: %s\n", CORDLANG_VERSION);
  printf("  entry: %s\n", entry);

  DiagList check_diags;
  diag_list_init(&check_diags);
  int check_rc = check_service_run(entry, &check_diags);
  printf("  check: %s (%d error(s), %d warning(s), %d info)\n",
         check_rc == 0 ? "ok" : "FAILED", diag_error_count(&check_diags),
         diag_count_level(&check_diags, DIAG_WARN),
         diag_count_level(&check_diags, DIAG_INFO));
  diag_print_all(&check_diags);
  diag_list_free(&check_diags);

  DiagList analyze_diags;
  diag_list_init(&analyze_diags);
  int score = 0;
  int arc = analyze_service_run_opts(entry, &analyze_diags, 1, &score);
  if (arc != 0) {
    printf("  analyze: FAILED (parse)\n");
    diag_print_all(&analyze_diags);
  } else {
    printf("  analyze score: %d/100 (%d warning(s), %d info)\n", score,
           diag_count_level(&analyze_diags, DIAG_WARN),
           diag_count_level(&analyze_diags, DIAG_INFO));
    diag_print_all(&analyze_diags);
  }
  diag_list_free(&analyze_diags);
  free(entry);
  return check_rc != 0 ? 1 : 0;
}
static void ai_summary(const Node *def, const char *entry) {
  const char *path = entry;
  for (size_t i = 0; i < def->children_len; i++) {
    Node *n = def->children[i];
    if (n && n->type == NODE_ATTR && n->value && !strcmp(n->value, "__file__") && n->value2)
      path = n->value2;
  }
  printf("%s %s:%d\n", def->value, path, def->line);
  for (size_t i = 0; i < def->children_len; i++) {
    Node *n = def->children[i];
    if (!n) continue;
    const char *kind = n->type == NODE_STATE_DECL ? "state" :
                       n->type == NODE_PROPS_DECL ? "props" :
                       n->type == NODE_COMPUTED_DECL ? "computed" :
                       n->type == NODE_FETCH_DECL ? "fetch" : NULL;
    if (!kind) continue;
    printf("%d %s", n->line, kind);
    if (n->value) printf(" %s", n->value);
    if (n->type == NODE_PROPS_DECL || n->type == NODE_STATE_DECL) {
      for (size_t j = 0; j < n->children_len; j++) {
        Node *child = n->children[j];
        if (child && child->value) printf(" %s", child->value);
      }
    }
    putchar('\n');
  }
}

static int ai_inspect(int argc, char **argv) {
  if (argc < 2 || argc > 3) {
    fprintf(stderr, "Usage: cordlang ai inspect NAME [project]\n");
    return 1;
  }
  char *entry = cli_resolve_check_entry(argc == 3 ? argv[2] : ".");
  if (!entry) return 1;
  CompileResult result = compiler_parse_project(entry);
  int found = 0;
  if (result.ok && result.ast && result.ast->root) {
    Node *root = result.ast->root;
    for (size_t i = 0; i < root->children_len; i++) {
      Node *n = root->children[i];
      if (n && n->type == NODE_COMPONENT_DEF && n->value && !strcmp(n->value, argv[1])) {
        ai_summary(n, entry);
        found++;
      }
    }
    if (found != 1) fprintf(stderr, "Expected one definition of %s, found %d\n", argv[1], found);
  } else {
    fprintf(stderr, "%s\n", result.error ? result.error : "Cannot parse project");
  }
  compiler_result_free(&result);
  free(entry);
  return found != 1;
}

int cli_cmd_ai(int argc, char **argv) {
  if (argc > 0 && !strcmp(argv[0], "inspect")) return ai_inspect(argc, argv);
  if (argc > 1 && !strcmp(argv[0], "context") && !strcmp(argv[1], "--forms")) {
    puts("In a form use @field email \"Email\" email required. Declare state email=\"\" first. "
         "Omit email for text. Omit required for optional. "
         "@alert invalid \"Check email\" and @status done \"Saved\" use a named condition.");
    return 0;
  }
  if (argc > 0 && strcmp(argv[0], "check") == 0)
    return cli_cmd_check(argc - 1, argv + 1);
  if (argc > 0 && strcmp(argv[0], "context") == 0)
    return argc > 1 && strcmp(argv[1], "--mini") == 0
               ? ai_print_mini() : ai_print_context();
  if (argc > 0 && strcmp(argv[0], "doctor") == 0)
    return ai_doctor(argc - 1, argv + 1);

  printf("Cordlang AI workflow (LLM outside the compiler)\n\n");
  printf("1. Edit .cord with skills/write-cord (or any model + docs/AI_CONTEXT.md)\n");
  printf("2. Validate:  cordlang check [path] [--json]\n");
  printf("3. Optional:  cordlang analyze [path] [--json]\n");
  printf("4. Preview:   cordlang run react --watch\n");
  printf("              cordlang run svelte --check\n\n");
  printf("Docs: docs/AI_CONTEXT.md · docs/AI.md · docs/AI_WORKFLOW.md · docs/schema/attrs.json\n");
  printf("Skills: skills/write-cord/ · skills/fix-cord-check/\n\n");
  printf("Shortcuts:\n");
  printf("  cordlang ai check [path] [--json]\n");
  printf("  cordlang ai inspect NAME [project]\n  cordlang ai context [--mini|--forms]\n");
  printf("  cordlang ai doctor [path]\n");
  return 0;
}
