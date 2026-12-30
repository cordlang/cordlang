React must import createPortal from react-dom and map lowercase DOM event
names to canonical synthetic event prop names; Vue must emit its Teleport
component rather than a Svelte-only action. All four targets were browser
tested for a keydown updating state and portal content outside the app host.
