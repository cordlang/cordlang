Regression: Solid picked the first helper as the root even when App was
declared; an App component also conflicted with the wrapper's imported name.
Boolean conditions, inputs and some expressions emitted signal functions
rather than their values, and identifiers inside a string or member access
were rewritten as calls. The loop referenced an undeclared React Fragment.
