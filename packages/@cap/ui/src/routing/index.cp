// Origin: Ported from _ref/blood/pkg/ui/routing/ (MIT, anomalyco/blood, commit 302a713fa5f2)
// Unified public facade for `@cap/ui/routing`: resident authority & membership reconciliation,
// triple-buffered `DisplayedLatch` route table, `Ephemera` (hover/press/focus/IME/scroll/popups),
// two-axis rubber-band & Android-style stretch overscroll physics (reusing `@cap/motion` springs),
// Phase 3 `commit` + `projectFrame` hit/occlusion projection, and unified pointer/wheel/key/IME routing.

export * from "./overscroll.cp";
export * from "./projectionHit.cp";
export * from "./authority.cp";
export * from "./ephemera.cp";
export * from "./projection.cp";
export * from "./routes.cp";
