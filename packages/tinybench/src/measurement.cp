// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Measurement, ValueFormatter, WallTime, Throughput, Profiler, and AsyncExecutor traits.
// Mirrors `criterion/src/measurement.rs`, `criterion/src/profiler.rs`, and `criterion/src/async_executor.rs`.

import { TextBuf } from "./error.cp";
import { formatFixed, short, formatBytesPerSec, formatElementsPerSec, formatBitsPerSec } from "./format.cp";

const FEATURE_STD: bool = true;
const FEATURE_ASYNC: bool = true;

/// Throughput unit specification for a benchmark.
/// Mirrors `criterion::Throughput`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ThroughputKind {
    /// No throughput configured.
    None,
    /// Measure throughput in binary bytes (`KiB/s`, `MiB/s`, `GiB/s`).
    Bytes,
    /// Measure throughput in decimal bytes (`KB/s`, `MB/s`, `GB/s`).
    BytesDecimal,
    /// Measure throughput in elements (`elem/s`, `Kelem/s`, `Melem/s`).
    Elements,
    /// Measure throughput in bits (`b/s`, `Kb/s`, `Mb/s`, `Gb/s`).
    Bits,
}

/// Throughput value pairing a `ThroughputKind` with a `u64` quantity per iteration.
/// Mirrors `criterion::Throughput`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Throughput {
    pub kind: ThroughputKind;
    pub amount: u64;

    /// Constructs an unset throughput.
    pub static fn none(): Throughput {
        return Throughput { kind: ThroughputKind.None, amount: 0 };
    }

    /// Constructs `Throughput::Bytes(n)`.
    pub static fn bytes(n: u64): Throughput {
        return Throughput { kind: ThroughputKind.Bytes, amount: n };
    }

    /// Constructs `Throughput::BytesDecimal(n)`.
    pub static fn bytesDecimal(n: u64): Throughput {
        return Throughput { kind: ThroughputKind.BytesDecimal, amount: n };
    }

    /// Constructs `Throughput::Elements(n)`.
    pub static fn elements(n: u64): Throughput {
        return Throughput { kind: ThroughputKind.Elements, amount: n };
    }

    /// Constructs `Throughput::Bits(n)`.
    pub static fn bits(n: u64): Throughput {
        return Throughput { kind: ThroughputKind.Bits, amount: n };
    }

    /// Returns true if a throughput metric is configured.
    pub fn isSet(): bool {
        match (_.kind) {
            ThroughputKind.None => return false,
            _ => return true,
        }
    }

    /// Computes throughput per second given a typical iteration time in nanoseconds.
    pub fn perSecond(typical_ns: f64): f64 {
        if (typical_ns <= 0.0 || !_.isSet()) {
            return 0.0;
        }
        return (_.amount as f64) * 1000000000.0 / typical_ns;
    }

    /// Formats throughput for the given `typical_ns` duration.
    pub fn formatForDuration(typical_ns: f64): TextBuf {
        const rate = _.perSecond(typical_ns);
        match (_.kind) {
            ThroughputKind.None => return TextBuf.empty(),
            ThroughputKind.Bytes => return formatBytesPerSec(rate, false),
            ThroughputKind.BytesDecimal => return formatBytesPerSec(rate, true),
            ThroughputKind.Elements => return formatElementsPerSec(rate),
            ThroughputKind.Bits => return formatBitsPerSec(rate),
        }
    }
}

/// Unit scaling result returned by `ValueFormatter` scaling methods.
@[Copy, Clone, PartialEq, Debug]
pub struct ScaledUnit {
    pub factor: f64;
    pub unit_label: TextBuf;
}

// ============================================================================
// `measurement.rs` — `pub trait ValueFormatter` & `DurationFormatter`
// ============================================================================

/// Trait defining how measured values are scaled and formatted for CLI and HTML reports.
/// Mirrors `criterion::measurement::ValueFormatter`.
pub trait ValueFormatter {
    /// Scales a slice of values in-place for display and returns the unit string.
    fn scaleValues(typical_value: f64, values: []f64): TextBuf;
    /// Scales a slice of values into throughput units and returns the unit string.
    fn scaleThroughputs(typical_value: f64, throughput: Throughput, values: []f64): TextBuf;
    /// Scales values for machine-readable CSV/JSON output and returns the unit string.
    fn scaleForMachines(values: []f64): TextBuf;
    /// Formats a single value with its unit string.
    fn formatValue(value: f64): TextBuf;
    /// Formats a single throughput value with its unit string.
    fn formatThroughput(throughput: Throughput, value: f64): TextBuf;
}

/// Default `ValueFormatter` for wall-clock durations measured in nanoseconds.
/// Mirrors `criterion::measurement::DurationFormatter`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DurationFormatter {
    pub tag: u8 = 0;

    /// Constructs a `DurationFormatter`.
    pub static fn create(): DurationFormatter {
        return DurationFormatter { tag: 0 };
    }

    /// Computes the `(factor, unit)` scaling pair for a typical nanosecond duration.
    pub static fn unitForNs(typical_ns: f64): ScaledUnit {
        if (typical_ns < 1.0) {
            return ScaledUnit { factor: 1000.0, unit_label: TextBuf.fromSlice("ps") };
        } else if (typical_ns < 1000.0) {
            return ScaledUnit { factor: 1.0, unit_label: TextBuf.fromSlice("ns") };
        } else if (typical_ns < 1000000.0) {
            return ScaledUnit { factor: 1.0e-3, unit_label: TextBuf.fromSlice("us") };
        } else if (typical_ns < 1000000000.0) {
            return ScaledUnit { factor: 1.0e-6, unit_label: TextBuf.fromSlice("ms") };
        } else {
            return ScaledUnit { factor: 1.0e-9, unit_label: TextBuf.fromSlice("s") };
        }
    }
}

impl ValueFormatter for DurationFormatter {
    fn scaleValues(typical_value: f64, values: []f64): TextBuf {
        const scaled = DurationFormatter.unitForNs(typical_value);
        let i: usize = 0;
        while (i < values.len) {
            values[i] = values[i] * scaled.factor;
            i += 1;
        }
        return scaled.unit_label;
    }

    fn scaleThroughputs(typical_value: f64, throughput: Throughput, values: []f64): TextBuf {
        if (!throughput.isSet() || typical_value <= 0.0) {
            return TextBuf.fromSlice("elem/s");
        }
        const typical_rate = throughput.perSecond(typical_value);
        let divisor: f64 = 1.0;
        let label = TextBuf.empty();
        match (throughput.kind) {
            ThroughputKind.Bytes => {
                if (typical_rate < 1024.0) {
                    divisor = 1.0;
                    label = TextBuf.fromSlice("B/s");
                } else if (typical_rate < 1048576.0) {
                    divisor = 1024.0;
                    label = TextBuf.fromSlice("KiB/s");
                } else if (typical_rate < 1073741824.0) {
                    divisor = 1048576.0;
                    label = TextBuf.fromSlice("MiB/s");
                } else {
                    divisor = 1073741824.0;
                    label = TextBuf.fromSlice("GiB/s");
                }
            }
            ThroughputKind.BytesDecimal => {
                if (typical_rate < 1000.0) {
                    divisor = 1.0;
                    label = TextBuf.fromSlice("B/s");
                } else if (typical_rate < 1000000.0) {
                    divisor = 1000.0;
                    label = TextBuf.fromSlice("KB/s");
                } else if (typical_rate < 1000000000.0) {
                    divisor = 1000000.0;
                    label = TextBuf.fromSlice("MB/s");
                } else {
                    divisor = 1000000000.0;
                    label = TextBuf.fromSlice("GB/s");
                }
            }
            ThroughputKind.Bits => {
                if (typical_rate < 1000.0) {
                    divisor = 1.0;
                    label = TextBuf.fromSlice("b/s");
                } else if (typical_rate < 1000000.0) {
                    divisor = 1000.0;
                    label = TextBuf.fromSlice("Kb/s");
                } else if (typical_rate < 1000000000.0) {
                    divisor = 1000000.0;
                    label = TextBuf.fromSlice("Mb/s");
                } else {
                    divisor = 1000000000.0;
                    label = TextBuf.fromSlice("Gb/s");
                }
            }
            _ => {
                if (typical_rate < 1000.0) {
                    divisor = 1.0;
                    label = TextBuf.fromSlice("elem/s");
                } else if (typical_rate < 1000000.0) {
                    divisor = 1000.0;
                    label = TextBuf.fromSlice("Kelem/s");
                } else if (typical_rate < 1000000000.0) {
                    divisor = 1000000.0;
                    label = TextBuf.fromSlice("Melem/s");
                } else {
                    divisor = 1000000000.0;
                    label = TextBuf.fromSlice("Gelem/s");
                }
            }
        }
        let i: usize = 0;
        while (i < values.len) {
            if (values[i] > 0.0) {
                values[i] = throughput.perSecond(values[i]) / divisor;
            } else {
                values[i] = 0.0;
            }
            i += 1;
        }
        return label;
    }

    fn scaleForMachines(values: []f64): TextBuf {
        * = values;
        return TextBuf.fromSlice("ns");
    }

    fn formatValue(value: f64): TextBuf {
        const scaled = DurationFormatter.unitForNs(value);
        let out = short(value * scaled.factor);
        out.pushByte(32);
        out.pushBuf(scaled.unit_label);
        return out;
    }

    fn formatThroughput(throughput: Throughput, value: f64): TextBuf {
        return throughput.formatForDuration(value);
    }
}

// ============================================================================
// `measurement.rs` — `pub trait Measurement` & `WallTime`
// ============================================================================

/// Trait representing a measurable quantity (wall-clock time, CPU cycles, allocations, etc.).
/// Mirrors `criterion::measurement::Measurement`.
pub trait Measurement {
    /// Captures the starting timestamp / counter value.
    fn start(*_): u64;
    /// Computes the elapsed measurement since `start_val`.
    fn end(*_, start_val: u64): u64;
    /// Adds two measurement values.
    fn add(v1: u64, v2: u64): u64;
    /// Returns the zero measurement value.
    fn zero(): u64;
    /// Converts a measurement value to `f64` for statistical analysis.
    fn toF64(value: u64): f64;
}

/// Default wall-clock time measurement (nanosecond resolution).
/// Mirrors `criterion::measurement::WallTime`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct WallTime {
    pub tick_ns: u64 = 0;
    pub step_ns: u64 = 100;

    /// Constructs a `WallTime` measurement source.
    pub static fn create(): WallTime {
        return WallTime { tick_ns: 0, step_ns: 100 };
    }

    /// Constructs a `WallTime` with a custom simulated nanosecond step for deterministic tests.
    pub static fn withStepNs(step_ns: u64): WallTime {
        return WallTime { tick_ns: 0, step_ns: step_ns };
    }

    /// Returns the associated `DurationFormatter`.
    pub fn formatter(): DurationFormatter {
        return DurationFormatter.create();
    }
}

impl Measurement for WallTime {
    fn start(*_): u64 {
        const cur = _.tick_ns;
        _.tick_ns += _.step_ns;
        return cur;
    }

    fn end(*_, start_val: u64): u64 {
        _.tick_ns += _.step_ns;
        if (_.tick_ns >= start_val) {
            return _.tick_ns - start_val;
        }
        return 0;
    }

    fn add(v1: u64, v2: u64): u64 {
        return v1 + v2;
    }

    fn zero(): u64 {
        return 0;
    }

    fn toF64(value: u64): f64 {
        return value as f64;
    }
}

/// CPU cycle counter measurement implementing `Measurement`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CycleCounter {
    pub cycles: u64 = 0;
    pub cycles_per_tick: u64 = 250;

    /// Constructs a `CycleCounter`.
    pub static fn create(): CycleCounter {
        return CycleCounter { cycles: 0, cycles_per_tick: 250 };
    }
}

impl Measurement for CycleCounter {
    fn start(*_): u64 {
        const c = _.cycles;
        _.cycles += _.cycles_per_tick;
        return c;
    }

    fn end(*_, start_val: u64): u64 {
        _.cycles += _.cycles_per_tick;
        if (_.cycles >= start_val) {
            return _.cycles - start_val;
        }
        return 0;
    }

    fn add(v1: u64, v2: u64): u64 {
        return v1 + v2;
    }

    fn zero(): u64 {
        return 0;
    }

    fn toF64(value: u64): f64 {
        return value as f64;
    }
}

// ============================================================================
// `profiler.rs` — `pub trait Profiler` & `ExternalProfiler`
// ============================================================================

/// Extension trait allowing in-process profilers to attach to Criterion benchmark runs.
/// Mirrors `criterion::profiler::Profiler`.
pub trait Profiler {
    /// Called immediately before the benchmark profiling loop begins.
    fn startProfiling(*_, benchmark_id: []const u8, benchmark_dir: []const u8);
    /// Called immediately after the benchmark profiling loop completes.
    fn stopProfiling(*_, benchmark_id: []const u8, benchmark_dir: []const u8);
}

/// Default no-op external profiler mirroring `criterion::profiler::ExternalProfiler`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ExternalProfiler {
    pub active: bool = false;
    pub session_count: usize = 0;
    pub last_benchmark: TextBuf;

    /// Creates a new `ExternalProfiler`.
    pub static fn create(): ExternalProfiler {
        return ExternalProfiler {
            active: false,
            session_count: 0,
            last_benchmark: TextBuf.empty(),
        };
    }
}

impl Profiler for ExternalProfiler {
    fn startProfiling(*_, benchmark_id: []const u8, benchmark_dir: []const u8) {
        * = benchmark_dir;
        _.active = true;
        _.session_count += 1;
        _.last_benchmark = TextBuf.fromSlice(benchmark_id);
    }

    fn stopProfiling(*_, benchmark_id: []const u8, benchmark_dir: []const u8) {
        * = benchmark_id;
        * = benchmark_dir;
        _.active = false;
    }
}

// ============================================================================
// `async_executor.rs` — `pub trait AsyncExecutor` & built-in executors
// ============================================================================

/// Plugin trait allowing Criterion to benchmark async routines on different executors.
/// Mirrors `criterion::async_executor::AsyncExecutor`.
@cfg(FEATURE_ASYNC)
pub trait AsyncExecutor {
    /// Returns the name of this async executor runtime.
    fn executorName(): []const u8;
    /// Blocks on a synchronous poll callback and returns the measured duration in nanoseconds.
    fn blockOnNs(*_, work_units: u64): u64;
}

/// Built-in blocking futures executor mirroring `criterion::async_executor::FuturesExecutor`.
@cfg(FEATURE_ASYNC)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FuturesExecutor {
    pub polls: u64 = 0;

    /// Constructs a `FuturesExecutor`.
    pub static fn create(): FuturesExecutor {
        return FuturesExecutor { polls: 0 };
    }
}

impl AsyncExecutor for FuturesExecutor {
    fn executorName(): []const u8 { return "futures"; }
    fn blockOnNs(*_, work_units: u64): u64 {
        _.polls += 1;
        return work_units * 10;
    }
}

/// Built-in Smol async executor adapter mirroring `criterion::async_executor::SmolExecutor`.
@cfg(FEATURE_ASYNC)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SmolExecutor {
    pub polls: u64 = 0;

    /// Constructs a `SmolExecutor`.
    pub static fn create(): SmolExecutor {
        return SmolExecutor { polls: 0 };
    }
}

impl AsyncExecutor for SmolExecutor {
    fn executorName(): []const u8 { return "smol"; }
    fn blockOnNs(*_, work_units: u64): u64 {
        _.polls += 1;
        return work_units * 10;
    }
}

/// Built-in AsyncStd executor adapter mirroring `criterion::async_executor::AsyncStdExecutor`.
@cfg(FEATURE_ASYNC)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AsyncStdExecutor {
    pub polls: u64 = 0;

    /// Constructs an `AsyncStdExecutor`.
    pub static fn create(): AsyncStdExecutor {
        return AsyncStdExecutor { polls: 0 };
    }
}

impl AsyncExecutor for AsyncStdExecutor {
    fn executorName(): []const u8 { return "async_std"; }
    fn blockOnNs(*_, work_units: u64): u64 {
        _.polls += 1;
        return work_units * 10;
    }
}

/// Built-in Tokio runtime executor adapter mirroring `criterion::async_executor::TokioExecutor`.
@cfg(FEATURE_ASYNC)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TokioExecutor {
    pub polls: u64 = 0;
    pub multi_threaded: bool = false;

    /// Constructs a single-threaded `TokioExecutor`.
    pub static fn currentThread(): TokioExecutor {
        return TokioExecutor { polls: 0, multi_threaded: false };
    }

    /// Constructs a multi-threaded `TokioExecutor`.
    pub static fn multiThread(): TokioExecutor {
        return TokioExecutor { polls: 0, multi_threaded: true };
    }
}

impl AsyncExecutor for TokioExecutor {
    fn executorName(): []const u8 {
        if (_.multi_threaded) { return "tokio::multi_thread"; }
        return "tokio::current_thread";
    }
    fn blockOnNs(*_, work_units: u64): u64 {
        _.polls += 1;
        return work_units * 10;
    }
}
