#ifndef CORDLANG_FS_PORT_H
#define CORDLANG_FS_PORT_H

#include <stddef.h>

/* Scoped in-memory filesystem for the WASM project bridge. File paths must be
 * absolute virtual paths. While mounted, reads never fall back to host disk. */
typedef struct {
  const char *path;
  const char *data;
  size_t len;
} FsMemoryFile;

int fs_memory_mount(const FsMemoryFile *files, size_t count,
                    const char *virtual_cwd);
void fs_memory_unmount(void);

/* Outbound port: filesystem operations */
char *fs_read_file(const char *path, size_t *out_len);
int fs_write_file(const char *path, const char *content);
int fs_mkdir_p(const char *path);
int fs_exists(const char *path);
int fs_is_dir(const char *path);
char *fs_join(const char *a, const char *b);
char *fs_cwd(void);
/* Directory part of path (malloc). "." if no separator. */
char *fs_dirname(const char *path);
/* Final path segment without directory (malloc). */
char *fs_basename(const char *path);
/* Normalize separators to / and collapse ./ (malloc). */
char *fs_norm_path(const char *path);
/* Resolved existing identity (malloc), including native symlinks / junctions.
 * Windows returns a UTF-8 NT device path for comparison, not for reopening. */
char *fs_realpath(const char *path);
/* Both paths must exist. True for root itself or a descendant. */
int fs_path_within(const char *root, const char *path);
/* Copy a single file (creates parent dirs). 0 = ok. */
int fs_copy_file(const char *src, const char *dst);
/* Recursively copy directory tree (creates dst). 0 = ok. */
int fs_copy_tree(const char *src, const char *dst);
/* Preflight recursively and copy without replacing any existing file.
 * Existing directories are allowed; an occupied target file is an error. */
int fs_copy_tree_new(const char *src, const char *dst);

/*
 * Walk `root` for *.cord files (skips node_modules, .git, dist).
 * Invokes cb(abs_path, project_rel_with_slash, userdata) for each.
 */
void fs_walk_cord(const char *root,
                  void (*cb)(const char *abs, const char *rel, void *ud),
                  void *ud);

#endif
