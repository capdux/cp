// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Unified public exports for pure-CP Criterion 0.8.2 statistical benchmarking suite
// plus backward-compatible thin legacy `@cap/tinybench` wrapper API.

// Core Criterion 0.8.2 modular re-exports (18 submodules)
export * from "./error.cp";
export * from "./format.cp";
export * from "./stats_core.cp";
export * from "./stats_advanced.cp";
export * from "./stats_diagnostics.cp";
export * from "./estimate.cp";
export * from "./measurement.cp";
export * from "./benchmark.cp";
export * from "./bencher.cp";
export * from "./report.cp";
export * from "./analysis.cp";
export * from "./plot_core.cp";
export * from "./plot_gnuplot.cp";
export * from "./plot_plotters.cp";
export * from "./html.cp";
export * from "./criterion.cp";
export * from "./cli_args.cp";
export * from "./baseline_store.cp";

import { Sample, Percentiles, mathSqrt, MAX_SAMPLE_CAP } from "./stats_core.cp";

const FEATURE_STD: bool = true;

// ============================================================================
// Legacy `@cap/tinybench` thin wrappers (100% backward-compatible)
// ============================================================================

/// Maximum number of samples accepted by legacy `computeStats` (512).
pub const BENCH_MAX_SAMPLES: usize = MAX_SAMPLE_CAP;

/// Legacy tinybench summary statistics struct backed by `criterion::stats::Sample`.
@[Copy, Clone, PartialEq, Debug, Hash]
pub struct BenchStats {
    pub count: usize,
    pub total_ns: f64,
    pub mean_ns: f64,
    pub min_ns: f64,
    pub max_ns: f64,
    pub variance: f64,
    pub stddev_ns: f64,
    pub p50_ns: f64,
    pub p75_ns: f64,
    pub p95_ns: f64,
    pub p99_ns: f64,
    pub ops_per_sec: f64,
    pub rme_percent: f64,
}

/// Computes complete legacy `BenchStats` from a slice of nanosecond sample timings,
/// delegating directly to `criterion::stats::Sample` and `Percentiles`.
pub fn computeStats(samples_ns: []const f64): BenchStats {
    if (samples_ns.len == 0) {
        return BenchStats {
            count: 0, total_ns: 0.0, mean_ns: 0.0, min_ns: 0.0, max_ns: 0.0,
            variance: 0.0, stddev_ns: 0.0, p50_ns: 0.0, p75_ns: 0.0, p95_ns: 0.0, p99_ns: 0.0,
            ops_per_sec: 0.0, rme_percent: 0.0,
        };
    }
    const sample = Sample.fromSlice(samples_ns);
    const pct: Percentiles = sample.percentiles();
    const total = sample.sum();
    const mean = sample.mean();
    const variance = sample.variance(mean);
    const sd = mathSqrt(variance);
    const sem = sd / mathSqrt(sample.len as f64);
    const moe = sem * 1.96;
    const rme = if (mean > 0.0) { (moe / mean) * 100.0 } else { 0.0 };
    const ops = if (mean > 0.0) { 1000000000.0 / mean } else { 0.0 };

    return BenchStats {
        count: sample.len,
        total_ns: total,
        mean_ns: mean,
        min_ns: sample.min(),
        max_ns: sample.max(),
        variance: variance,
        stddev_ns: sd,
        p50_ns: pct.at(50.0),
        p75_ns: pct.at(75.0),
        p95_ns: pct.at(95.0),
        p99_ns: pct.at(99.0),
        ops_per_sec: ops,
        rme_percent: rme,
    };
}

/// Computes speedup ratio of `candidate` relative to `baseline` (>1.0 means candidate is faster).
pub fn speedupRatio(baseline: BenchStats, candidate: BenchStats): f64 {
    if (candidate.mean_ns <= 0.0 || baseline.mean_ns <= 0.0) {
        return 0.0;
    }
    return baseline.mean_ns / candidate.mean_ns;
}
