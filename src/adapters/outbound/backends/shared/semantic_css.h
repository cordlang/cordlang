#ifndef CORD_SEMANTIC_CSS_H
#define CORD_SEMANTIC_CSS_H
/* Opt in through semantic containers. Token overrides cascade locally. */
#define CORD_SEMANTIC_CSS \
  ".cord-ui-panel,.cord-ui-banner{padding:var(--cord-pad,1.25rem);border-radius:var(--radius,1rem);background:var(--color-surface,#fff);color:var(--color-text,#202622);border:1px solid var(--color-border,#ddd)}\n" \
  ".cord-ui-banner{background:var(--color-primary,#204939);color:var(--color-on-primary,#fff)}\n" \
  ".cord-ui-stack,.cord-ui-tiles{display:grid;gap:var(--cord-gap,1rem);align-content:start}\n" \
  ".cord-ui-tiles{grid-template-columns:repeat(auto-fit,minmax(min(100%,var(--cord-tile,16rem)),1fr))}\n" \
  ".cord-ui-toolbar{display:flex;flex-wrap:wrap;align-items:center;justify-content:space-between;gap:var(--cord-gap,1rem)}\n" \
  ".cord-ui-badge{display:inline-flex;padding:.25em .75em;border-radius:999px;background:var(--color-surface-2,#eef1ed);color:var(--color-text,#202622)}\n"
#endif
