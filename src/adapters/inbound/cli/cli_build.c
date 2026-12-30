#include "adapters/inbound/cli/cli_internal.h"
#include "application/compiler/compile_service.h"
#include "application/ports/fs_port.h"
#include "application/preview/preview_service.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cli_cmd_build(int argc, char **argv) {
  const char *backend = argc > 0 ? argv[0] : "react";
  const char *dir = ".";
  if (argc > 1 || backend[0] == '-') {
    fprintf(stderr, "Usage: cordlang build [backend]\n");
    return 1;
  }

  if (strcmp(backend, "esm") == 0)
    return preview_service_build_esm(dir);

  char *entry_cfg = fs_join(dir, "cordlang.json");
  if (!fs_exists(entry_cfg)) {
    fprintf(stderr, "Error: not a Cordlang project. Run: cordlang init\n");
    free(entry_cfg);
    return 1;
  }
  free(entry_cfg);

  char *out_dir = fs_join(dir, "dist");
  char *out_file = fs_join(out_dir, strcmp(backend, "react") == 0 ? "App.jsx" : "out.txt");
  free(out_dir);

  char *entry = cli_resolve_check_entry(dir);
  int rc = entry && out_file ? compile_service_to_file(entry, backend, out_file) : 1;
  free(entry);
  free(out_file);
  return rc;
}
