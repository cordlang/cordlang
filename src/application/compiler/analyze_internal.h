#ifndef CORD_ANALYZE_INTERNAL_H
#define CORD_ANALYZE_INTERNAL_H

typedef struct {
  const char *name;
  int line, col, used, is_layout;
} Component;

typedef struct {
  Component *items;
  int count, capacity, failed;
} CompSet;

typedef struct {
  int n_link_bad;
  int n_layout_bad;
  int n_h1;
  int n_fetch_ui;
  int n_form_pending;
  int n_no_purpose;
} AnalyzeCounts;

#endif
