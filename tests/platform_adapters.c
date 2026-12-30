#include "adapters/outbound/fonts/font_cache_internal.h"
#include "adapters/outbound/json/json_mini.h"
#include "adapters/outbound/process/process_spawn.h"
#include "adapters/outbound/text/html_escape.h"
#include "application/ports/fs_port.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h>
#endif

static void json_regression(void) {
  const char *doc = "{\"nested\":{\"entry\":\"wrong\"},"
                    "\"text\":\"brace } and \\\"entry\\\"\","
                    "\"entry\":\"src/\\u0061pp.cord\","
                    "\"deps\":{\"text\":\"} [\",\"css\":[\"one\\nline\",\"\\uD83D\\uDE00\"]}}";
  char buf[128], arr[3][32];
  assert(json_object_copy_string(doc, "entry", buf, sizeof(buf)));
  assert(strcmp(buf, "src/app.cord") == 0);
  assert(!json_object_copy_string(doc, "css", buf, sizeof(buf)));
  assert(json_object_nested_string_array(doc, "deps", "css", (char *)arr, 32, 3) == 2);
  assert(strcmp(arr[0], "one\nline") == 0);
  assert(strcmp(arr[1], "\xF0\x9F\x98\x80") == 0);
  const char *nested = json_object_find_value(doc, "nested");
  assert(nested && json_object_copy_string(nested, "entry", buf, sizeof(buf)));
  assert(strcmp(buf, "wrong") == 0);
  assert(!json_object_copy_string("{\"x\":\"\\u0\"}", "x", buf, sizeof(buf)));
  assert(!json_object_copy_string("{\"x\":\"\\uD800\"}", "x", buf, sizeof(buf)));
  assert(!json_object_copy_string("{\"x\":\"invalid\\q\"}", "x", buf, sizeof(buf)));
  assert(!json_object_copy_string("{\"x\":\"abc\"}", "x", buf, 2));
  assert(buf[0] == '\0');
  assert(json_object_copy_string_array("{\"x\":[\"a\",]}", "x", (char *)arr, 32, 3) == -1);
  assert(json_object_copy_string_array("{\"x\":[\"a\",\"b\"]}", "x", (char *)arr, 32, 1) == -1);
  assert(json_object_copy_string_array("{\"x\":[\"a\"", "x", (char *)arr, 32, 3) == -1);
  assert(!json_object_copy_string("{\"x\":\"a\",\"bad\"}", "x", buf, sizeof(buf)));
  char *big = malloc(2100);
  assert(big);
  strcpy(big, "{\"x\":\"");
  memset(big + 6, 'a', 2048);
  strcpy(big + 6 + 2048, "\"}");
  char *large = json_object_get_string(big, "x");
  assert(large && strlen(large) == 2048);
  free(big);
  free(large);
}

static void norm(const char *path, const char *expected) {
  char *out = fs_norm_path(path);
  assert(out && strcmp(out, expected) == 0);
  free(out);
}

#ifndef _WIN32
static void walked(const char *abs, const char *rel, void *ud) {
  assert(abs && rel && strstr(rel, "deep.cord"));
  (*(int *)ud)++;
}
#endif

static void fs_regression(const char *temp) {
  norm("./src/./app.cord", "src/app.cord");
  norm("../a./b.cord", "../a./b.cord");
  norm("src\\..\\x\\.\\a.", "src/../x/a.");
  norm(".", ".");
  char *root_parent = fs_dirname("/");
  assert(root_parent && strcmp(root_parent, "/") == 0);
  free(root_parent);

  char *source = fs_join(temp, "source");
  char *dest = fs_join(temp, "destination");
  char *inside = fs_join(source, "new/nested");
  char *file = fs_join(source, "file.txt");
  assert(source && dest && inside && file);
  assert(fs_write_file(file, "hello") == 0);
  /* The compiler requires physical identities for both its entry file and
   * imported modules. Absolute and dot-segment aliases must resolve alike. */
  char *file_alias = fs_join(source, "./file.txt");
  char *identity = fs_realpath(file);
  char *alias_identity = fs_realpath(file_alias);
  assert(identity && alias_identity && strcmp(identity, alias_identity) == 0);
  assert(fs_realpath(inside) == NULL);
  free(alias_identity); free(identity); free(file_alias);
  assert(fs_mkdir_p(file) == -1);
  assert(fs_path_within(source, file));
  assert(fs_copy_tree(source, source) == -1);
  assert(fs_copy_tree(source, inside) == -1 && !fs_exists(inside));
  assert(fs_copy_tree(source, dest) == 0);
  char *copied = fs_join(dest, "file.txt");
  char *buf = fs_read_file(copied, NULL);
  assert(buf && strcmp(buf, "hello") == 0);
  assert(!fs_path_within(source, copied));
  free(buf);
  char *additional = fs_join(source, "a-new.txt");
  char *dest_additional = fs_join(dest, "a-new.txt");
  assert(additional && dest_additional);
  assert(fs_write_file(additional, "new") == 0);
  assert(fs_write_file(copied, "keep") == 0);
  assert(fs_copy_tree_new(source, dest) == -1);
  assert(!fs_exists(dest_additional));
  buf = fs_read_file(copied, NULL);
  assert(buf && strcmp(buf, "keep") == 0);
  free(buf);
  assert(remove(copied) == 0);
  assert(fs_copy_tree_new(source, dest) == 0 && fs_exists(dest_additional));
  free(additional);
  free(dest_additional);

#ifndef _WIN32
  char *alias = fs_join(source, "alias");
  assert(symlink(dest, alias) == 0);
  assert(!fs_path_within(source, alias));
  assert(fs_copy_tree(source, dest) == -1);
  assert(unlink(alias) == 0);
  free(alias);
  char *deep = strdup(source);
  for (int i = 0; i < 24; i++) {
    char *sub = fs_join(deep, "a-very-long-component-directory");
    free(deep);
    deep = sub;
  }
  char *deep_file = fs_join(deep, "deep.cord");
  assert(fs_write_file(deep_file, "p \"Hello\"\n") == 0);
  int count = 0;
  fs_walk_cord(source, walked, &count);
  assert(count == 1);
  free(deep);
  free(deep_file);
#endif
  free(copied); free(file); free(inside); free(dest); free(source);

  const FsMemoryFile bad[] = {{"/a", "x", 1}, {"/a/b", "y", 1}};
  assert(fs_memory_mount(bad, 2, "/") == -1);
  const FsMemoryFile good[] = {{"/src/app.cord", "ok", 2}};
  assert(fs_memory_mount(good, 1, "/") == 0);
  assert(fs_path_within("/", "/src/app.cord"));
  assert(fs_path_within("/src", "/src/./app.cord"));
  assert(!fs_path_within("/src", "/not-present"));
  fs_memory_unmount();
}

static void text_regression(void) {
  assert(!url_href_is_safe(" \tJaVa\nScript:foo"));
  assert(!url_href_is_safe("data:text/html"));
  assert(url_href_is_safe("https://example.com"));
  assert(url_href_is_safe("/javascript:relative"));
  char *value = js_escape_dq_dup("\b\f\x01");
  assert(value && strcmp(value, "\\u0008\\u000c\\u0001") == 0);
  free(value);
}

static void font_regression(const char *temp) {
  char *path = fs_join(temp, "font.woff2");
  unsigned char data[48] = { 'w', 'O', 'F', '2' };
  data[11] = 48;
  FILE *f = fopen(path, "wb");
  assert(f && fwrite(data, 1, sizeof(data), f) == sizeof(data) && fclose(f) == 0);
  assert(font_cache_valid_woff2(path));
  assert(fs_write_file(path, "not a font, even if it was downloaded") == 0);
  assert(!font_cache_valid_woff2(path));
  free(path);
}

int main(int argc, char **argv) {
  if (argc > 1 && strcmp(argv[1], "--child") == 0) {
    assert(argc == 5 && strcmp(argv[2], "") == 0 &&
           strcmp(argv[3], "space and slash\\") == 0 &&
           strcmp(argv[4], "before\\\"after") == 0);
    return 127;
  }
  assert(argc == 2);
  json_regression();
  fs_regression(argv[1]);
  text_regression();
  font_regression(argv[1]);
  char *child[] = {argv[0], "--child", "", "space and slash\\", "before\\\"after", NULL};
  assert(process_run(NULL, child, 1) == 127);
  char *missing[] = {"cordlang-audit-nonexistent-binary-1", NULL};
  assert(process_run(NULL, missing, 1) == -1);
  assert(process_run(NULL, missing, 0) == -1);
  puts("PASS platform adapters");
  return 0;
}
