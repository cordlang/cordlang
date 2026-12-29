#ifndef CORD_SEMANTIC_CSS_H
#define CORD_SEMANTIC_CSS_H
/* Opt in through semantic containers. Token overrides cascade locally. */
#define CORD_SEMANTIC_CSS \
  ".cord-ui-panel,.cord-ui-banner{padding:var(--cord-pad,clamp(1rem,3vw,2rem));border-radius:var(--radius,1rem);background:var(--color-surface,#fff);color:var(--color-text,#202622);box-shadow:0 1px 3px #1018280a,0 8px 28px #10182809,inset 0 0 0 1px var(--color-border,#192d4014)}\n" \
  ".cord-ui-banner{background:var(--color-primary,#204939);color:var(--color-on-primary,#fff)}\n" \
  ".cord-ui-stack,.cord-ui-tiles{display:grid;gap:var(--cord-gap,1rem);align-content:start}\n" \
  ".cord-ui-tiles{grid-template-columns:repeat(auto-fit,minmax(min(100%,var(--cord-tile,16rem)),1fr))}\n" \
  ".cord-ui-toolbar{display:flex;flex-wrap:wrap;align-items:center;justify-content:space-between;gap:var(--cord-gap,1rem)}\n" \
  ".cord-ui-badge{display:inline-flex;align-items:center;width:fit-content;font-size:.82em;font-weight:600;padding:.35em .75em;border-radius:999px;background:var(--color-surface-2,#eef1ed);color:var(--color-text,#202622)}\n" \
  "[class*=\"cord-ui-\"] :is(button,.btn){min-height:44px;display:inline-flex;justify-content:center;align-items:center;gap:.5em;padding:.65em 1.15em;border-radius:var(--radius,.8rem);font:inherit;font-weight:600;cursor:pointer;transition:transform .14s,box-shadow .14s,filter .14s}\n" \
  "[class*=\"cord-ui-\"] button:not([class]){background:var(--color-primary,#204939);color:var(--color-on-primary,#fff);border:none}\n" \
  "[class*=\"cord-ui-\"] button:enabled:hover{box-shadow:0 4px 12px #10182820;filter:brightness(1.07)}\n" \
  "[class*=\"cord-ui-\"] button:enabled:active{transform:scale(.97)}\n" \
  "[class*=\"cord-ui-\"] button:disabled{cursor:not-allowed;opacity:.55}\n" \
  "[class*=\"cord-ui-\"] label{display:grid;gap:.4rem;font-size:.925rem;font-weight:550}\n" \
  "[class*=\"cord-ui-\"] :is(input:not([type]),input:is([type=text],[type=search],[type=email],[type=password],[type=number]),textarea,select){font:inherit;font-weight:400;min-width:0;width:100%;min-height:44px;padding:.7em .95em;border-radius:var(--radius,.8rem);border:1px solid var(--color-border,#ccd3d0);background:var(--color-surface,#fff);color:var(--color-text,#202622)}\n" \
  "[class*=\"cord-ui-\"] :focus-visible{outline:2px solid var(--color-primary,#287655);outline-offset:3px}\n" \
  "[class*=\"cord-ui-\"] :is(input,select,textarea):focus{box-shadow:0 0 0 4px color-mix(in srgb,var(--color-primary,#287655) 14%,transparent)}\n" \
  "[class*=\"cord-ui-\"] :is(input,progress){accent-color:var(--color-primary,#287655)}\n" \
  "[class*=\"cord-ui-\"] table{border-collapse:collapse;width:100%;text-align:left;font-variant-numeric:tabular-nums}\n" \
  "[class*=\"cord-ui-\"] :is(th,td){padding:.85em 1em;border-bottom:1px solid var(--color-border,#192d4018)}\n" \
  "@media(prefers-reduced-motion:reduce){[class*=\"cord-ui-\"] button:enabled:active{transform:none}[class*=\"cord-ui-\"] :is(button,.btn){transition:none}}\n"
#endif
