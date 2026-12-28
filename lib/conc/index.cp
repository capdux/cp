// Origin: Absorbed from _ref/blood/docs/guide/concurrency.md & std/tasks (MIT, anomalyco/blood)
// ============================================================================
// lib/conc/index.cp — Unified Public Exports for `cap:conc`
// Structured Concurrency (TaskScope, CancelSource/CancelToken, racePair, withTimeoutMs),
// Work-Stealing Parallel CPU Workers (parForIndex, parForChunksI64, parMapI64, parReduceSumI64),
// and Deterministic Virtual-Clock Simulation (DeterministicClock, DeterministicScheduler).
// ============================================================================

export * from "./scope.cp";
export * from "./parallel.cp";
export * from "./simClock.cp";
