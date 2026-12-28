#ifndef CORD_STRING_SET_H
#define CORD_STRING_SET_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Zero-initialize. Keys are owned so temporary module names can be released. */
typedef struct {
  char **keys;
  size_t count, capacity;
  int failed;
} CordStringSet;

static inline size_t cord_slot(const CordStringSet *set, const char *key) {
  uint32_t h = 2166136261u;
  for (const unsigned char *p = (const unsigned char *)key; *p; p++)
    h = (h ^ *p) * 16777619u;
  size_t i = h & (set->capacity - 1);
  while (set->keys[i] && strcmp(set->keys[i], key))
    i = (i + 1) & (set->capacity - 1);
  return i;
}

static inline int cord_contains(const CordStringSet *set, const char *key) {
  return set && key && set->capacity && set->keys[cord_slot(set, key)];
}

/* Returns 1 on insertion, 0 on duplicate, -1 on allocation failure. */
static inline int cord_insert(CordStringSet *set, const char *key) {
  if (cord_contains(set, key)) return 0;
  if (set->count >= set->capacity / 2) {
    if (set->capacity > SIZE_MAX / sizeof(char *) / 2) goto failed;
    size_t n = set->capacity ? set->capacity * 2 : 16;
    CordStringSet next = {calloc(n, sizeof(char *)), set->count, n, set->failed};
    if (!next.keys) goto failed;
    for (size_t i = 0; i < set->capacity; i++)
      if (set->keys[i]) next.keys[cord_slot(&next, set->keys[i])] = set->keys[i];
    free(set->keys);
    *set = next;
  }
  char *copy = strdup(key);
  if (!copy) goto failed;
  set->keys[cord_slot(set, key)] = copy;
  set->count++;
  return 1;
failed:
  set->failed = 1;
  return -1;
}

static inline void cord_set_clear(CordStringSet *set) {
  for (size_t i = 0; i < set->capacity; i++) free(set->keys[i]);
  free(set->keys);
  *set = (CordStringSet){0};
}
#endif
