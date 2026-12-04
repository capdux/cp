// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Benchmark configuration, BenchmarkId, IntoBenchmarkId, SamplingMode, BatchSize,
// PlotConfiguration, AxisScale, Routine trait, and BenchmarkGroup.
// Mirrors `criterion/src/benchmark.rs`, `criterion/src/benchmark_group.rs`, and `criterion/src/routine.rs`.

import { TextBuf, makeFilenameSafe } from "./error.cp";
import { Throughput, WallTime } from "./measurement.cp";
import { Sample, MAX_SAMPLE_CAP } from "./stats_core.cp";

const FEATURE_STD: bool = true;

/// Axis scale for summary line plots.
/// Mirrors `criterion::AxisScale`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AxisScale {
    /// Linearly spaced axes.
    Linear,
    /// Logarithmically spaced axes.
    Logarithmic,
}

/// Configuration for summary plots generated for a benchmark group.
/// Mirrors `criterion::PlotConfiguration`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PlotConfiguration {
    pub summary_scale: AxisScale;

    /// Creates a default `PlotConfiguration` with `AxisScale::Linear`.
    pub static fn defaultConfig(): PlotConfiguration {
        return PlotConfiguration { summary_scale: AxisScale.Linear };
    }

    /// Sets the summary axis scale (`Linear` or `Logarithmic`).
    pub fn summaryScale(scale: AxisScale): PlotConfiguration {
        return PlotConfiguration { summary_scale: scale };
    }
}

/// Sampling strategy controlling how Criterion chooses iteration counts per sample.
/// Mirrors `criterion::SamplingMode`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SamplingMode {
    /// Automatically choose between `Linear` (fast benchmarks) and `Flat` (slow benchmarks).
    Auto,
    /// Linearly increasing iteration counts (`1*d, 2*d, ..., N*d`) enabling OLS slope regression.
    Linear,
    /// Fixed iteration count per sample for long-running benchmarks.
    Flat,

    /// Selects the concrete sampling mode given an estimated single-iteration time in ns
    /// and target measurement time in ns.
    pub fn chooseSamplingMode(iters_time_ns: f64, sample_size: usize, measurement_time_ns: u64): SamplingMode {
        match (_) {
            SamplingMode.Linear => return SamplingMode.Linear,
            SamplingMode.Flat => return SamplingMode.Flat,
            SamplingMode.Auto => {
                const n = sample_size as f64;
                const total_linear_iters = n * (n + 1.0) * 0.5;
                const min_linear_ns = total_linear_iters * iters_time_ns;
                if (min_linear_ns > (measurement_time_ns as f64)) {
                    return SamplingMode.Flat;
                }
                return SamplingMode.Linear;
            }
        }
    }

    /// Returns true if this mode is `Linear`.
    pub fn isLinear(): bool {
        match (_) {
            SamplingMode.Linear => return true,
            _ => return false,
        }
    }
}

/// Batch size strategy for `Bencher::iter_batched` and `Bencher::iter_batched_ref`.
/// Mirrors `criterion::BatchSize`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BatchSizeKind {
    /// Small input: batch size scales to amortize setup overhead.
    SmallInput,
    /// Large input: smaller batches to avoid memory pressure.
    LargeInput,
    /// One setup per single measured iteration.
    PerIteration,
    /// Divide total iterations into a fixed number of batches.
    NumBatches,
    /// Fixed number of iterations per batch.
    NumIterations,
}

/// Concrete `BatchSize` specification pairing kind and explicit numeric parameter.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BatchSize {
    pub kind: BatchSizeKind;
    pub count: u64;

    /// `BatchSize::SmallInput`.
    pub static fn smallInput(): BatchSize {
        return BatchSize { kind: BatchSizeKind.SmallInput, count: 0 };
    }

    /// `BatchSize::LargeInput`.
    pub static fn largeInput(): BatchSize {
        return BatchSize { kind: BatchSizeKind.LargeInput, count: 0 };
    }

    /// `BatchSize::PerIteration`.
    pub static fn perIteration(): BatchSize {
        return BatchSize { kind: BatchSizeKind.PerIteration, count: 1 };
    }

    /// `BatchSize::NumBatches(n)`.
    pub static fn numBatches(n: u64): BatchSize {
        return BatchSize { kind: BatchSizeKind.NumBatches, count: if (n == 0) { 1 } else { n } };
    }

    /// `BatchSize::NumIterations(n)`.
    pub static fn numIterations(n: u64): BatchSize {
        return BatchSize { kind: BatchSizeKind.NumIterations, count: if (n == 0) { 1 } else { n } };
    }

    /// Computes how many iterations should run in a single batch for `total_iters`.
    pub fn itersPerBatch(total_iters: u64): u64 {
        if (total_iters == 0) { return 1; }
        match (_.kind) {
            BatchSizeKind.SmallInput => {
                const b = (total_iters + 9) / 10;
                return if (b < 1) { 1 } else { b };
            }
            BatchSizeKind.LargeInput => {
                const b = (total_iters + 99) / 100;
                return if (b < 1) { 1 } else { b };
            }
            BatchSizeKind.PerIteration => return 1,
            BatchSizeKind.NumBatches => {
                const b = (total_iters + _.count - 1) / _.count;
                return if (b < 1) { 1 } else { b };
            }
            BatchSizeKind.NumIterations => return _.count,
        }
    }
}

/// Complete per-benchmark configuration parameters.
/// Mirrors `criterion::benchmark::BenchmarkConfig`.
@[Copy, Clone, PartialEq, Debug]
pub struct BenchmarkConfig {
    /// Confidence level for bootstrap intervals (default `0.95`).
    pub confidence_level: f64;
    /// Target measurement time in nanoseconds (default 5 seconds = `5_000_000_000`).
    pub measurement_time_ns: u64;
    /// Relative noise threshold below which changes are ignored (default `0.01`).
    pub noise_threshold: f64;
    /// Number of bootstrap resamples (default `100_000`, capped for zero-heap mode).
    pub nresamples: usize;
    /// Number of samples collected per benchmark (default `100`).
    pub sample_size: usize;
    /// Statistical significance threshold `alpha` (default `0.05`).
    pub significance_level: f64;
    /// Warm-up duration in nanoseconds (default 3 seconds = `3_000_000_000`).
    pub warm_up_time_ns: u64;
    /// Sampling mode (`Auto`, `Linear`, or `Flat`).
    pub sampling_mode: SamplingMode;
    /// Quick mode flag for fast exploratory runs.
    pub quick_mode: bool;

    /// Returns the official Criterion default `BenchmarkConfig`.
    pub static fn defaultConfig(): BenchmarkConfig {
        return BenchmarkConfig {
            confidence_level: 0.95,
            measurement_time_ns: 5000000000,
            noise_threshold: 0.01,
            nresamples: 100000,
            sample_size: 100,
            significance_level: 0.05,
            warm_up_time_ns: 3000000000,
            sampling_mode: SamplingMode.Auto,
            quick_mode: false,
        };
    }

    /// Validates configuration invariants (sample_size >= 10, 0 < confidence < 1, etc.).
    pub fn isValid(): bool {
        return _.sample_size >= 10 &&
            _.confidence_level > 0.0 && _.confidence_level < 1.0 &&
            _.significance_level > 0.0 && _.significance_level < 1.0 &&
            _.noise_threshold >= 0.0 &&
            _.nresamples > 0;
    }
}

// ============================================================================
// `benchmark_group.rs` — `BenchmarkId`, `Sealed`, `IntoBenchmarkId`
// ============================================================================

/// Identifier for a benchmark within a group, optionally parameterized by an input value.
/// Mirrors `criterion::BenchmarkId`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BenchmarkId {
    pub has_function_name: bool;
    pub function_name: TextBuf;
    pub has_parameter: bool;
    pub parameter: TextBuf;

    /// Creates a `BenchmarkId` with both a function name and a string parameter.
    /// Mirrors `BenchmarkId::new`.
    pub static fn create(function_name: []const u8, parameter: []const u8): BenchmarkId {
        return BenchmarkId {
            has_function_name: true,
            function_name: TextBuf.fromSlice(function_name),
            has_parameter: true,
            parameter: TextBuf.fromSlice(parameter),
        };
    }

    /// Creates a `BenchmarkId` with a function name and an integer parameter.
    pub static fn withU64(function_name: []const u8, parameter: u64): BenchmarkId {
        let p = TextBuf.empty();
        p.pushU64(parameter);
        return BenchmarkId {
            has_function_name: true,
            function_name: TextBuf.fromSlice(function_name),
            has_parameter: true,
            parameter: p,
        };
    }

    /// Creates a `BenchmarkId` from a parameter only (no function name).
    /// Mirrors `BenchmarkId::from_parameter`.
    pub static fn fromParameter(parameter: []const u8): BenchmarkId {
        return BenchmarkId {
            has_function_name: false,
            function_name: TextBuf.empty(),
            has_parameter: true,
            parameter: TextBuf.fromSlice(parameter),
        };
    }

    /// Creates a `BenchmarkId` from a function name only (no parameter).
    pub static fn fromFunction(function_name: []const u8): BenchmarkId {
        return BenchmarkId {
            has_function_name: true,
            function_name: TextBuf.fromSlice(function_name),
            has_parameter: false,
            parameter: TextBuf.empty(),
        };
    }

    /// Formats the full display identifier (`group/function/parameter`).
    pub fn fullId(group_name: []const u8): TextBuf {
        let out = TextBuf.fromSlice(group_name);
        if (_.has_function_name && !_.function_name.isEmpty()) {
            out.pushByte(47);
            out.pushBuf(_.function_name);
        }
        if (_.has_parameter && !_.parameter.isEmpty()) {
            out.pushByte(47);
            out.pushBuf(_.parameter);
        }
        return out;
    }

    /// Returns the filesystem-safe directory name for this benchmark.
    pub fn directoryName(group_name: []const u8): TextBuf {
        const full = _.fullId(group_name);
        return makeFilenameSafe(full.asSlice());
    }
}

/// Sealed marker trait mirroring `criterion::benchmark_group::private::Sealed`.
pub trait Sealed {
    /// Returns true for all sealed benchmark ID types.
    fn isSealed(): bool;
}

/// Sealed trait allowing automatic conversion of strings or `BenchmarkId` into a `BenchmarkId`.
/// Mirrors `criterion::IntoBenchmarkId`.
pub trait IntoBenchmarkId {
    /// Converts `self` into a `BenchmarkId`.
    fn intoBenchmarkId(): BenchmarkId;
}

impl Sealed for BenchmarkId {
    fn isSealed(): bool { return true; }
}

impl IntoBenchmarkId for BenchmarkId {
    fn intoBenchmarkId(): BenchmarkId {
        return BenchmarkId {
            has_function_name: _.has_function_name,
            function_name: _.function_name,
            has_parameter: _.has_parameter,
            parameter: _.parameter,
        };
    }
}

impl Sealed for TextBuf {
    fn isSealed(): bool { return true; }
}

impl IntoBenchmarkId for TextBuf {
    fn intoBenchmarkId(): BenchmarkId {
        return BenchmarkId.fromFunction(_.asSlice());
    }
}

// ============================================================================
// `routine.rs` — `pub trait Routine` & `FunctionRoutine`
// ============================================================================

/// Sample collection output from executing a `Routine`: parallel arrays of
/// iteration counts (`iters`) and measured durations (`elapsed`).
@[Copy, Clone, PartialEq, Debug]
pub struct RoutineSamples {
    pub iters: [512]f64;
    pub elapsed: [512]f64;
    pub len: usize = 0;

    /// Creates an empty `RoutineSamples`.
    pub static fn empty(): RoutineSamples {
        const zero: [512]f64 = [0.0; 512];
        return RoutineSamples { iters: zero, elapsed: zero, len: 0 };
    }

    /// Appends one `(iter_count, elapsed_ns)` measurement.
    pub fn push(*_, iter_count: f64, elapsed_ns: f64) {
        if (_.len < MAX_SAMPLE_CAP) {
            _.iters[_.len] = iter_count;
            _.elapsed[_.len] = elapsed_ns;
            _.len += 1;
        }
    }

    /// Computes per-iteration average timings (`elapsed[i] / iters[i]`) as a `Sample`.
    pub fn avgTimes(): Sample {
        let s = Sample.empty();
        let i: usize = 0;
        while (i < _.len) {
            if (_.iters[i] > 0.0) {
                s.push(_.elapsed[i] / _.iters[i]);
            } else {
                s.push(_.elapsed[i]);
            }
            i += 1;
        }
        return s;
    }
}

/// Internal benchmark routine trait abstracting warmup and sample collection.
/// Mirrors `criterion::routine::Routine`.
pub trait Routine {
    /// Runs `iters` iterations of the benchmarked function and returns elapsed time in ns.
    fn benchIters(*_, iters: u64): f64;
    /// Warms up the routine for `how_long_ns` nanoseconds and returns `(total_iters, total_ns)`.
    fn warmUp(*_, how_long_ns: u64): WarmUpResult;
    /// Collects `sample_size` samples according to `sampling_mode`.
    fn sample(*_, config: BenchmarkConfig): RoutineSamples;
}

/// Result returned by `Routine::warmUp`.
@[Copy, Clone, PartialEq, Debug]
pub struct WarmUpResult {
    pub iters: u64;
    pub elapsed_ns: f64;
}

/// Concrete `Routine` wrapping a deterministic benchmark workload model or callback cost.
/// Mirrors `criterion::routine::Function`.
@[Copy, Clone, PartialEq, Debug]
pub struct FunctionRoutine {
    pub base_ns_per_iter: f64;
    pub jitter_ns: f64;
    pub call_count: u64 = 0;

    /// Creates a `FunctionRoutine` with a given base cost per iteration and optional jitter.
    pub static fn create(base_ns_per_iter: f64, jitter_ns: f64): FunctionRoutine {
        return FunctionRoutine {
            base_ns_per_iter: base_ns_per_iter,
            jitter_ns: jitter_ns,
            call_count: 0,
        };
    }
}

impl Routine for FunctionRoutine {
    fn benchIters(*_, iters: u64): f64 {
        _.call_count += 1;
        // Deterministic pseudo-jitter modulation around base_ns_per_iter
        const phase = ((_.call_count % 7) as f64 - 3.0) / 3.0;
        const per_iter = _.base_ns_per_iter + phase * _.jitter_ns;
        const safe_per_iter = if (per_iter > 0.1) { per_iter } else { 0.1 };
        return (iters as f64) * safe_per_iter;
    }

    fn warmUp(*_, how_long_ns: u64): WarmUpResult {
        let iters: u64 = 1;
        let total_iters: u64 = 0;
        let total_ns: f64 = 0.0;
        const target = how_long_ns as f64;
        let rounds: usize = 0;
        while (total_ns < target && rounds < 64) {
            const elapsed = _.benchIters(iters);
            total_iters += iters;
            total_ns += elapsed;
            iters = iters * 2;
            rounds += 1;
        }
        return WarmUpResult { iters: total_iters, elapsed_ns: total_ns };
    }

    fn sample(*_, config: BenchmarkConfig): RoutineSamples {
        const wu = _.warmUp(config.warm_up_time_ns);
        const est_ns = if (wu.iters > 0) { wu.elapsed_ns / (wu.iters as f64) } else { 1.0 };
        const mode = config.sampling_mode.chooseSamplingMode(
            est_ns,
            config.sample_size,
            config.measurement_time_ns
        );
        let n = config.sample_size;
        if (n > MAX_SAMPLE_CAP) { n = MAX_SAMPLE_CAP; }
        let out = RoutineSamples.empty();
        if (mode.isLinear()) {
            const sum_k = (n * (n + 1)) / 2;
            const target_iters = (config.measurement_time_ns as f64) / (if (est_ns > 0.1) { est_ns } else { 0.1 });
            let d = (target_iters / (sum_k as f64)) as u64;
            if (d < 1) { d = 1; }
            let i: usize = 1;
            while (i <= n) {
                const it = (i as u64) * d;
                const elapsed = _.benchIters(it);
                out.push(it as f64, elapsed);
                i += 1;
            }
        } else {
            const per_sample_ns = (config.measurement_time_ns as f64) / (n as f64);
            let it = (per_sample_ns / (if (est_ns > 0.1) { est_ns } else { 0.1 })) as u64;
            if (it < 1) { it = 1; }
            let i: usize = 0;
            while (i < n) {
                const elapsed = _.benchIters(it);
                out.push(it as f64, elapsed);
                i += 1;
            }
        }
        return out;
    }
}

// ============================================================================
// `benchmark_group.rs` — `BenchmarkGroup`
// ============================================================================

/// Entry recording a completed benchmark inside a `BenchmarkGroup`.
@[Copy, Clone, PartialEq, Debug]
pub struct GroupBenchRecord {
    pub id: BenchmarkId;
    pub throughput: Throughput;
    pub samples: RoutineSamples;
}

/// Group of related benchmarks sharing configuration, throughput, and summary plots.
/// Mirrors `criterion::BenchmarkGroup`.
pub struct BenchmarkGroup {
    pub group_name: TextBuf;
    pub config: BenchmarkConfig;
    pub throughput: Throughput;
    pub plot_config: PlotConfiguration;
    pub finished: bool = false;
    pub bench_count: usize = 0;
    pub records: [16]GroupBenchRecord;

    /// Creates a new `BenchmarkGroup` with the given name and base configuration.
    pub static fn create(group_name: []const u8, config: BenchmarkConfig): BenchmarkGroup {
        const empty_rec = GroupBenchRecord {
            id: BenchmarkId.fromFunction(""),
            throughput: Throughput.none(),
            samples: RoutineSamples.empty(),
        };
        const recs: [16]GroupBenchRecord = [empty_rec; 16];
        return BenchmarkGroup {
            group_name: TextBuf.fromSlice(group_name),
            config: config,
            throughput: Throughput.none(),
            plot_config: PlotConfiguration.defaultConfig(),
            finished: false,
            bench_count: 0,
            records: recs,
        };
    }

    /// Sets the `Throughput` for subsequent benchmarks in this group.
    pub fn setThroughput(*_, throughput: Throughput) {
        _.throughput = throughput;
    }

    /// Sets the `PlotConfiguration` for this group's summary plots.
    pub fn setPlotConfig(*_, plot_config: PlotConfiguration) {
        _.plot_config = plot_config;
    }

    /// Sets the sample size for this group (minimum 10).
    pub fn sampleSize(*_, n: usize) {
        _.config.sample_size = if (n < 10) { 10 } else { n };
    }

    /// Sets the warm-up time in nanoseconds for this group.
    pub fn warmUpTimeNs(*_, ns: u64) {
        _.config.warm_up_time_ns = ns;
    }

    /// Sets the measurement time in nanoseconds for this group.
    pub fn measurementTimeNs(*_, ns: u64) {
        _.config.measurement_time_ns = ns;
    }

    /// Sets the sampling mode for this group.
    pub fn samplingMode(*_, mode: SamplingMode) {
        _.config.sampling_mode = mode;
    }

    /// Sets the noise threshold for this group.
    pub fn noiseThreshold(*_, threshold: f64) {
        _.config.noise_threshold = threshold;
    }

    /// Sets the confidence level for this group.
    pub fn confidenceLevel(*_, cl: f64) {
        _.config.confidence_level = cl;
    }

    /// Sets the significance level for this group.
    pub fn significanceLevel(*_, sl: f64) {
        _.config.significance_level = sl;
    }

    /// Benchmarks a `FunctionRoutine` under `id` and records its collected samples.
    pub fn benchFunction(*_, id: BenchmarkId, routine: *FunctionRoutine): RoutineSamples {
        const samples = routine.sample(_.config);
        if (_.bench_count < 16) {
            _.records[_.bench_count] = GroupBenchRecord {
                id: id,
                throughput: _.throughput,
                samples: samples,
            };
            _.bench_count += 1;
        }
        return samples;
    }

    /// Marks the benchmark group as finished and ready for summary report generation.
    /// Mirrors `BenchmarkGroup::finish`.
    pub fn finish(*_) {
        _.finished = true;
    }
}
