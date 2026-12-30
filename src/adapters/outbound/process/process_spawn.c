#include "adapters/outbound/process/process_spawn.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__EMSCRIPTEN__) || defined(CORDLANG_WASM)

/* Browser / WASI playground: no subprocesses (font curl, npm, …). Soft-fail. */
int process_run(const char *cwd, char *const argv[], int wait_child) {
  (void)cwd;
  (void)argv;
  (void)wait_child;
  return -1;
}

#else

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#ifdef _WIN32
static int append_win_char(char *dst, size_t dst_sz, size_t *len, char c) {
  if (*len + 1 >= dst_sz) return -1;
  dst[(*len)++] = c;
  return 0;
}

/* Quote one argument for the Windows C runtime: backslashes are doubled only
 * before a literal quote or the closing quote of a quoted argument. */
static int append_win_arg(char *dst, size_t dst_sz, size_t *len, const char *arg) {
  if (!arg) arg = "";
  int quoted = !*arg || strpbrk(arg, " \t\"") != NULL;
  if (quoted && append_win_char(dst, dst_sz, len, '"')) return -1;
  const char *p = arg;
  for (;;) {
    size_t slashes = 0;
    while (*p == '\\') { slashes++; p++; }
    if (*p == '"' || (!*p && quoted)) slashes *= 2;
    if (*p == '"') slashes++;
    while (slashes-- > 0) if (append_win_char(dst, dst_sz, len, '\\')) return -1;
    if (!*p) break;
    if (append_win_char(dst, dst_sz, len, *p++)) return -1;
  }
  if (quoted && append_win_char(dst, dst_sz, len, '"')) return -1;
  return 0;
}

static int build_win_cmdline(char *const argv[], char *out, size_t out_sz) {
  size_t n = 0;
  if (!argv || !argv[0]) return -1;
  for (int i = 0; argv[i]; i++) {
    if (i > 0) {
      if (n + 1 >= out_sz) return -1;
      out[n++] = ' ';
    }
    if (append_win_arg(out, out_sz, &n, argv[i]) != 0) return -1;
  }
  if (n >= out_sz) return -1;
  out[n] = '\0';
  return 0;
}

int process_run(const char *cwd, char *const argv[], int wait_child) {
  if (!argv || !argv[0]) return -1;

  char cmdline[4096];
  if (build_win_cmdline(argv, cmdline, sizeof(cmdline)) != 0) {
    fprintf(stderr, "Error: process_run: command line too long\n");
    return -1;
  }

  char app[MAX_PATH];
  char *app_ptr = NULL;
  DWORD found = SearchPathA(NULL, argv[0], ".exe", MAX_PATH, app, NULL);
  if (!found) found = SearchPathA(NULL, argv[0], ".cmd", MAX_PATH, app, NULL);
  if (!found) found = SearchPathA(NULL, argv[0], ".bat", MAX_PATH, app, NULL);
  if (found >= sizeof(app)) return -1;
  if (found) app_ptr = app;

  STARTUPINFOA si;
  PROCESS_INFORMATION pi;
  memset(&si, 0, sizeof(si));
  memset(&pi, 0, sizeof(pi));
  si.cb = sizeof(si);

  DWORD flags = 0;
  if (!wait_child) flags |= DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP;

  /* .cmd/.bat need cmd.exe; keep argv quoted so paths cannot inject. */
  int is_script = 0;
  if (app_ptr) {
    size_t alen = strlen(app_ptr);
    if (alen >= 4) {
      const char *ext = app_ptr + alen - 4;
      if (_stricmp(ext, ".cmd") == 0 || _stricmp(ext, ".bat") == 0) is_script = 1;
    }
  }

  BOOL ok;
  if (is_script) {
    char via_cmd[4200];
    /* /s /c + quoted full command preserves per-arg quoting. */
    snprintf(via_cmd, sizeof(via_cmd), "cmd.exe /s /c \"%s\"", cmdline);
    ok = CreateProcessA(NULL, via_cmd, NULL, NULL, FALSE, flags, NULL,
                        cwd && cwd[0] ? cwd : NULL, &si, &pi);
  } else {
    ok = CreateProcessA(app_ptr, cmdline, NULL, NULL, FALSE, flags, NULL,
                        cwd && cwd[0] ? cwd : NULL, &si, &pi);
  }

  if (!ok) {
    fprintf(stderr, "Error: process_run: CreateProcess(%s) failed (%lu)\n",
            argv[0], (unsigned long)GetLastError());
    return -1;
  }

  CloseHandle(pi.hThread);
  if (!wait_child) {
    CloseHandle(pi.hProcess);
    return 0;
  }

  DWORD wait = WaitForSingleObject(pi.hProcess, INFINITE);
  DWORD code = 1;
  if (wait == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &code);
  CloseHandle(pi.hProcess);
  return (int)code;
}

#else /* POSIX */

static void child_failed(int error_fd, const char *what) {
  int error = errno;
  fprintf(stderr, "Error: process_run: %s: %s\n", what, strerror(error));
  ssize_t n;
  do { n = write(error_fd, &error, sizeof(error)); } while (n < 0 && errno == EINTR);
  _exit(127);
}

static int wait_for_child(pid_t pid, int *status) {
  pid_t result;
  do { result = waitpid(pid, status, 0); } while (result < 0 && errno == EINTR);
  return result == pid ? 0 : -1;
}

int process_run(const char *cwd, char *const argv[], int wait_child) {
  if (!argv || !argv[0]) return -1;

  /* CLOEXEC closes the write end only when exec succeeds. This lets the
   * caller distinguish launch failure from a legitimate exit status 127. */
  int errors[2];
  if (pipe(errors) != 0) return -1;
  if (fcntl(errors[1], F_SETFD, FD_CLOEXEC) == -1) {
    close(errors[0]);
    close(errors[1]);
    return -1;
  }
  pid_t pid = fork();
  if (pid < 0) {
    close(errors[0]);
    close(errors[1]);
    fprintf(stderr, "Error: process_run: fork failed: %s\n", strerror(errno));
    return -1;
  }

  if (pid == 0) {
    close(errors[0]);
    if (cwd && cwd[0] && chdir(cwd) != 0) child_failed(errors[1], "chdir");
    if (!wait_child) {
      if (setsid() < 0) child_failed(errors[1], "setsid");
      pid_t grandchild = fork();
      if (grandchild < 0) child_failed(errors[1], "fork");
      if (grandchild > 0) _exit(0);
    }
    execvp(argv[0], argv);
    child_failed(errors[1], "execvp");
  }

  close(errors[1]);
  int launch_error;
  ssize_t result;
  do { result = read(errors[0], &launch_error, sizeof(launch_error)); }
  while (result < 0 && errno == EINTR);
  close(errors[0]);

  /* For detached launches, only reap the short-lived intermediate process. */
  int status = 0;
  if (wait_for_child(pid, &status) != 0) return -1;
  if (result != 0) return -1;
  if (WIFEXITED(status)) return WEXITSTATUS(status);
  if (WIFSIGNALED(status)) return 128 + WTERMSIG(status);
  return 1;
}

#endif /* POSIX */

#endif /* !CORDLANG_WASM */
