#ifndef CORD_COMPILE_PROFILE_H
#define CORD_COMPILE_PROFILE_H
#include "domain/ir/ir.h"
#include <stdio.h>
#include <time.h>
#if defined(__linux__) && !defined(__EMSCRIPTEN__)
#include <unistd.h>
#elif defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>
#elif defined(__APPLE__)
#include <mach/mach.h>
#endif

/* Sample the process at phase boundaries. Zero is serialized as unavailable. */
static size_t resident_bytes(void) {
#if defined(__linux__) && !defined(__EMSCRIPTEN__)
  FILE *f = fopen("/proc/self/statm", "r");
  if (!f) return 0;
  size_t pages = 0;
  int ok = fscanf(f, "%*s %zu", &pages);
  fclose(f);
  long unit = sysconf(_SC_PAGESIZE);
  if (ok == 1 && unit > 0) return pages * (size_t)unit;
#elif defined(_WIN32)
  PROCESS_MEMORY_COUNTERS info;
  if (K32GetProcessMemoryInfo(GetCurrentProcess(), &info, sizeof info))
    return (size_t)info.WorkingSetSize;
#elif defined(__APPLE__)
  mach_task_basic_info_data_t info;
  mach_msg_type_number_t n = MACH_TASK_BASIC_INFO_COUNT;
  if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &n) == KERN_SUCCESS)
    return info.resident_size;
#endif
  return 0;
}

typedef struct {
  clock_t start, ticks[5];
  size_t rss[5];
} CompileProfile;

static void phase_end(CompileProfile *p, int phase) {
  p->ticks[phase] = clock() - p->start;
  p->rss[phase] = resident_bytes();
  p->start = clock();
}

static void write_profile(CompileProfile *p, IrProgram *ir, size_t bytes) {
  static const char *names[] = {"project","config","lower","passes","emit"};
  fprintf(stderr, "{\"profile_version\":1,\"ticks_per_second\":%ld,", (long)CLOCKS_PER_SEC);
  for (int i = 0; i < 5; ++i) fprintf(stderr, "\"%s\":%ld,", names[i], (long)p->ticks[i]);
  fprintf(stderr, "\"bytes\":%zu,\"ir_nodes\":%zu,\"ir_pool_bytes\":%zu,",
          bytes, ir ? ir->node_count : 0, ir ? ir->reserved_bytes : 0);
  IrMemory m = ir_memory(ir);
  fprintf(stderr, "\"ir_expression_bytes\":%zu,", m.expression_bytes);
  fprintf(stderr, "\"ir_program_bytes\":%zu,\"ir_child_bytes\":%zu,"
          "\"ir_string_bytes\":%zu,\"ir_total_bytes\":%zu,",
          m.program_bytes, m.child_bytes, m.string_bytes,
          m.program_bytes + m.pool_bytes + m.child_bytes + m.string_bytes + m.expression_bytes);
  fputs("\"rss_bytes\":{", stderr);
  for (int i = 0; i < 5; ++i) {
    fprintf(stderr, "%s\"%s\":", i ? "," : "", names[i]);
    if (p->rss[i]) fprintf(stderr, "%zu", p->rss[i]);
    else fputs("null", stderr);
  }
  fputs("}}\n", stderr);
}
#endif
