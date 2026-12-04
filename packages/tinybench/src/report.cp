// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Report trait, CLI & Bencher reports, Reports multiplexer (`reports_impl!`),
// CSV output (`csv_report.rs`), and cargo-criterion IPC connection (`connection.rs`).
// Mirrors `criterion/src/report.rs`, `criterion/src/csv_report.rs`, and `criterion/src/connection.rs`.

import { TextBuf, LargeBuf, CriterionFs, BoolResult } from "./error.cp";
import { change, time, iterCount, integer, formatFixed, formatPValue } from "./format.cp";
import { Sample, Distribution } from "./stats_core.cp";
import { LabeledSample, OutlierCounts } from "./stats_advanced.cp";
import { Estimate, Estimates, ChangeEstimates, ChangeDistributions, Distributions } from "./estimate.cp";
import { Throughput, DurationFormatter, ValueFormatter } from "./measurement.cp";
import { BenchmarkId, PlotConfiguration, RoutineSamples } from "./benchmark.cp";

const FEATURE_STD: bool = true;
const FEATURE_CSV_OUTPUT: bool = true;
const FEATURE_CARGO_BENCH_SUPPORT: bool = true;

/// Outcome of comparing a new benchmark run against a saved baseline.
/// Mirrors `criterion::report::ComparisonResult`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ComparisonResult {
    /// Statistically significant performance improvement (lower time).
    Improved,
    /// Statistically significant performance regression (higher time).
    Regressed,
    /// Difference is within noise threshold or not statistically significant.
    NotSignificant,

    /// Returns a human-readable summary label for this comparison result.
    pub fn summaryLabel(): []const u8 {
        match (_) {
            ComparisonResult.Improved => return "Performance has improved.",
            ComparisonResult.Regressed => return "Performance has regressed.",
            ComparisonResult.NotSignificant => return "No change in performance detected.",
        }
    }
}

/// Classification of the value type formatted in reports.
/// Mirrors `criterion::report::ValueType`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ValueType {
    Bytes,
    Elements,
    Bits,
    Value,
}

/// Output directory and plotting context passed to every `Report` hook.
/// Mirrors `criterion::report::ReportContext`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ReportContext {
    pub output_directory: TextBuf;
    pub plot_config: PlotConfiguration;

    /// Constructs a `ReportContext` with the given output directory and plot config.
    pub static fn create(output_dir: []const u8, plot_config: PlotConfiguration): ReportContext {
        return ReportContext {
            output_directory: TextBuf.fromSlice(output_dir),
            plot_config: plot_config,
        };
    }

    /// Returns the report subdirectory path for a benchmark ID.
    pub fn reportPath(group_name: []const u8, id: BenchmarkId, file_name: []const u8): TextBuf {
        let out = _.output_directory;
        out.pushPath(id.directoryName(group_name).asSlice());
        out.pushPath("report");
        out.pushPath(file_name);
        return out;
    }
}

/// Baseline comparison data produced by `analysis::compare`.
/// Mirrors `criterion::report::ComparisonData`.
@[Copy, Clone, PartialEq, Debug]
pub struct ComparisonData {
    pub p_value: f64;
    pub t_value: f64;
    pub t_distribution: Distribution;
    pub relative_estimates: ChangeEstimates;
    pub relative_distributions: ChangeDistributions;
    pub significance_threshold: f64;
    pub noise_threshold: f64;
    pub base_iter_counts: Sample;
    pub base_sample_times: Sample;
    pub base_avg_times: Sample;
    pub base_estimates: Estimates;
    pub mean_result: ComparisonResult;
    pub median_result: ComparisonResult;

    /// Classifies an estimate's confidence interval against `noise_threshold` and `p_value`.
    pub static fn classifyChange(
        est: Estimate,
        p_value: f64,
        significance_threshold: f64,
        noise_threshold: f64
    ): ComparisonResult {
        if (p_value >= significance_threshold) {
            return ComparisonResult.NotSignificant;
        }
        const lo = est.confidence_interval.lower_bound;
        const hi = est.confidence_interval.upper_bound;
        if (hi < 0.0 - noise_threshold) {
            return ComparisonResult.Improved;
        }
        if (lo > noise_threshold) {
            return ComparisonResult.Regressed;
        }
        return ComparisonResult.NotSignificant;
    }
}

/// Complete measurement and analysis results passed to `Report::measurementComplete`.
/// Mirrors `criterion::report::MeasurementData`.
@[Copy, Clone, PartialEq, Debug]
pub struct MeasurementData {
    pub group_name: TextBuf;
    pub id: BenchmarkId;
    pub iter_counts: Sample;
    pub sample_times: Sample;
    pub avg_times: LabeledSample;
    pub absolute_estimates: Estimates;
    pub distributions: Distributions;
    pub has_comparison: bool;
    pub comparison: ComparisonData;
    pub throughput: Throughput;
}

// ============================================================================
// `report.rs` — `pub trait Report`
// ============================================================================

/// Core reporting trait implemented by CLI, Bencher, CSV, HTML, and Gnuplot/Plotters reporters.
/// Mirrors `criterion::report::Report`.
pub trait Report {
    /// Called when a benchmark begins execution.
    fn benchmarkStart(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext);
    /// Called when profiling starts for a benchmark.
    fn profile(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext, profile_ns: u64);
    /// Called when warm-up starts for a benchmark.
    fn warmup(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext, warmup_ns: u64);
    /// Called when statistical analysis begins.
    fn analyzing(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext);
    /// Called when sample collection starts.
    fn measurementStart(
        *_,
        group_name: []const u8,
        id: BenchmarkId,
        ctx: ReportContext,
        sample_count: u64,
        estimate_ns: f64,
        iter_count: u64
    );
    /// Called when measurement and analysis are complete.
    fn measurementComplete(*_, data: MeasurementData, ctx: ReportContext);
    /// Called when a benchmark group finishes to emit group summaries.
    fn summarize(*_, ctx: ReportContext, group_name: []const u8);
    /// Called once at the very end of the Criterion run.
    fn finalSummary(*_, ctx: ReportContext);
    /// Called between benchmark groups to separate output.
    fn groupSeparator(*_);
}

// ============================================================================
// `CliReport` — Standard human-readable Criterion CLI output
// ============================================================================

/// Configuration flags for `CliReport`.
/// Mirrors `criterion::report::CliReport`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CliReport {
    pub enable_text_overwrite: bool;
    pub enable_text_coloring: bool;
    pub verbose: bool;
    pub lines_emitted: usize;
    pub last_output: LargeBuf;

    /// Constructs a `CliReport`.
    pub static fn create(overwrite: bool, coloring: bool, verbose: bool): CliReport {
        return CliReport {
            enable_text_overwrite: overwrite,
            enable_text_coloring: coloring,
            verbose: verbose,
            lines_emitted: 0,
            last_output: LargeBuf.empty(),
        };
    }

    /// Formats the outlier summary line matching Criterion's CLI output.
    pub fn formatOutliers(counts: OutlierCounts, total_samples: usize): TextBuf {
        const n_out = counts.total();
        if (n_out == 0 || total_samples == 0) {
            return TextBuf.empty();
        }
        let out = TextBuf.fromSlice("Found ");
        out.pushU64(n_out as u64);
        out.pushSlice(" outliers among ");
        out.pushU64(total_samples as u64);
        out.pushSlice(" measurements (");
        const pct = (n_out as f64) * 100.0 / (total_samples as f64);
        out.pushBuf(formatFixed(pct, 2));
        out.pushSlice("%)");
        return out;
    }

    /// Formats a confidence interval triple `[lower point upper]` using `DurationFormatter`.
    pub fn formatEstimateTriple(est: Estimate): TextBuf {
        let out = TextBuf.fromSlice("[");
        out.pushBuf(time(est.confidence_interval.lower_bound));
        out.pushByte(32);
        out.pushBuf(time(est.point_estimate));
        out.pushByte(32);
        out.pushBuf(time(est.confidence_interval.upper_bound));
        out.pushByte(93);
        return out;
    }
}

impl Report for CliReport {
    fn benchmarkStart(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext) {
        * = ctx;
        _.last_output.clear();
        _.last_output.pushSlice("Benchmarking ");
        _.last_output.pushText(id.fullId(group_name));
        _.lines_emitted += 1;
    }

    fn profile(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext, profile_ns: u64) {
        * = ctx;
        _.last_output.clear();
        _.last_output.pushSlice("Benchmarking ");
        _.last_output.pushText(id.fullId(group_name));
        _.last_output.pushSlice(": Profiling for ");
        _.last_output.pushText(time(profile_ns as f64));
        _.lines_emitted += 1;
    }

    fn warmup(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext, warmup_ns: u64) {
        * = ctx;
        _.last_output.clear();
        _.last_output.pushSlice("Benchmarking ");
        _.last_output.pushText(id.fullId(group_name));
        _.last_output.pushSlice(": Warming up for ");
        _.last_output.pushText(time(warmup_ns as f64));
        _.lines_emitted += 1;
    }

    fn analyzing(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext) {
        * = ctx;
        _.last_output.clear();
        _.last_output.pushSlice("Benchmarking ");
        _.last_output.pushText(id.fullId(group_name));
        _.last_output.pushSlice(": Analyzing");
        _.lines_emitted += 1;
    }

    fn measurementStart(
        *_,
        group_name: []const u8,
        id: BenchmarkId,
        ctx: ReportContext,
        sample_count: u64,
        estimate_ns: f64,
        iter_count: u64
    ) {
        * = ctx;
        _.last_output.clear();
        _.last_output.pushSlice("Benchmarking ");
        _.last_output.pushText(id.fullId(group_name));
        _.last_output.pushSlice(": Collecting ");
        _.last_output.pushU64(sample_count);
        _.last_output.pushSlice(" samples in estimated ");
        _.last_output.pushText(time(estimate_ns));
        _.last_output.pushSlice(" (");
        _.last_output.pushText(iterCount(iter_count));
        _.last_output.pushByte(41);
        _.lines_emitted += 1;
    }

    fn measurementComplete(*_, data: MeasurementData, ctx: ReportContext) {
        * = ctx;
        _.last_output.clear();
        _.last_output.pushText(data.id.fullId(data.group_name.asSlice()));
        _.last_output.pushSlice("  time:   ");
        _.last_output.pushText(_.formatEstimateTriple(data.absolute_estimates.typical()));
        if (data.throughput.isSet()) {
            _.last_output.pushSlice("  thrpt:  ");
            _.last_output.pushText(
                data.throughput.formatForDuration(data.absolute_estimates.typical().point_estimate)
            );
        }
        if (data.has_comparison) {
            _.last_output.pushSlice("  change: [");
            _.last_output.pushText(change(data.comparison.relative_estimates.mean.confidence_interval.lower_bound, true));
            _.last_output.pushByte(32);
            _.last_output.pushText(change(data.comparison.relative_estimates.mean.point_estimate, true));
            _.last_output.pushByte(32);
            _.last_output.pushText(change(data.comparison.relative_estimates.mean.confidence_interval.upper_bound, true));
            _.last_output.pushSlice("] (");
            _.last_output.pushText(formatPValue(data.comparison.p_value, data.comparison.significance_threshold));
            _.last_output.pushSlice(") ");
            _.last_output.pushSlice(data.comparison.mean_result.summaryLabel());
        }
        const out_line = _.formatOutliers(data.avg_times.counts, data.avg_times.len());
        if (!out_line.isEmpty()) {
            _.last_output.pushByte(10);
            _.last_output.pushText(out_line);
        }
        _.lines_emitted += 1;
    }

    fn summarize(*_, ctx: ReportContext, group_name: []const u8) {
        * = ctx;
        * = group_name;
    }

    fn finalSummary(*_, ctx: ReportContext) {
        * = ctx;
    }

    fn groupSeparator(*_) {
        _.lines_emitted += 1;
    }
}

// ============================================================================
// `BencherReport` — libtest `test <name> ... bench: <ns> ns/iter (+/- <dev>)` format
// ============================================================================

/// Libtest-compatible benchmark reporter mirroring `criterion::report::BencherReport`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BencherReport {
    pub last_line: LargeBuf;
    pub emitted_count: usize;

    /// Constructs a `BencherReport`.
    pub static fn create(): BencherReport {
        return BencherReport {
            last_line: LargeBuf.empty(),
            emitted_count: 0,
        };
    }
}

impl Report for BencherReport {
    fn benchmarkStart(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext) {
        * = group_name; * = id; * = ctx;
    }
    fn profile(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext, profile_ns: u64) {
        * = group_name; * = id; * = ctx; * = profile_ns;
    }
    fn warmup(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext, warmup_ns: u64) {
        * = group_name; * = id; * = ctx; * = warmup_ns;
    }
    fn analyzing(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext) {
        * = group_name; * = id; * = ctx;
    }
    fn measurementStart(
        *_,
        group_name: []const u8,
        id: BenchmarkId,
        ctx: ReportContext,
        sample_count: u64,
        estimate_ns: f64,
        iter_count: u64
    ) {
        * = group_name; * = id; * = ctx; * = sample_count; * = estimate_ns; * = iter_count;
    }
    fn measurementComplete(*_, data: MeasurementData, ctx: ReportContext) {
        * = ctx;
        _.last_line.clear();
        _.last_line.pushSlice("test ");
        _.last_line.pushText(data.id.fullId(data.group_name.asSlice()));
        _.last_line.pushSlice(" ... bench: ");
        const typical = data.absolute_estimates.typical();
        _.last_line.pushText(integer(typical.point_estimate));
        _.last_line.pushSlice(" ns/iter (+/- ");
        const spread = typical.confidence_interval.upper_bound - typical.confidence_interval.lower_bound;
        _.last_line.pushText(integer(spread));
        _.last_line.pushByte(41);
        _.emitted_count += 1;
    }
    fn summarize(*_, ctx: ReportContext, group_name: []const u8) {
        * = ctx; * = group_name;
    }
    fn finalSummary(*_, ctx: ReportContext) {
        * = ctx;
    }
    fn groupSeparator(*_) {}
}

// ============================================================================
// `csv_report.rs` — `FileCsvReport` & `CsvRow` (`@cfg(FEATURE_CSV_OUTPUT)`)
// ============================================================================

/// Single CSV record representing one measured sample in `raw.csv`.
/// Mirrors `criterion::csv_report::CsvRow`.
@cfg(FEATURE_CSV_OUTPUT)
@[Copy, Clone, PartialEq, Debug]
pub struct CsvRow {
    pub group: TextBuf;
    pub function: TextBuf;
    pub value: TextBuf;
    pub throughput_num: u64;
    pub throughput_type: TextBuf;
    pub sample_measured_value: f64;
    pub unit: TextBuf;
    pub iteration_count: u64;

    /// Formats this row as a comma-separated line.
    pub fn toCsvLine(): LargeBuf {
        let out = LargeBuf.empty();
        out.pushText(_.group);
        out.pushByte(44);
        out.pushText(_.function);
        out.pushByte(44);
        out.pushText(_.value);
        out.pushByte(44);
        out.pushU64(_.throughput_num);
        out.pushByte(44);
        out.pushText(_.throughput_type);
        out.pushByte(44);
        out.pushText(formatFixed(_.sample_measured_value, 4));
        out.pushByte(44);
        out.pushText(_.unit);
        out.pushByte(44);
        out.pushU64(_.iteration_count);
        out.pushByte(10);
        return out;
    }
}

/// CSV report writer generating `raw.csv` files per benchmark.
/// Mirrors `criterion::csv_report::FileCsvReport`.
@cfg(FEATURE_CSV_OUTPUT)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FileCsvReport {
    pub rows_written: usize;
    pub last_csv: LargeBuf;

    /// Creates a new `FileCsvReport`.
    pub static fn create(): FileCsvReport {
        return FileCsvReport {
            rows_written: 0,
            last_csv: LargeBuf.empty(),
        };
    }

    /// Generates the CSV header line matching Criterion's `raw.csv`.
    pub static fn headerLine(): []const u8 {
        return "group,function,value,throughput_num,throughput_type,sample_measured_value,unit,iteration_count\n";
    }

    /// Serializes `MeasurementData` samples into CSV format and writes to `fs`.
    pub fn writeRawCsv(*_, data: MeasurementData, ctx: ReportContext, fs: *CriterionFs): BoolResult {
        _.last_csv.clear();
        _.last_csv.pushSlice(FileCsvReport.headerLine());
        let tp_type = TextBuf.empty();
        if (data.throughput.isSet()) {
            tp_type = TextBuf.fromSlice("elements");
        }
        let i: usize = 0;
        const limit = if (data.iter_counts.len < 8) { data.iter_counts.len } else { 8 };
        while (i < limit) {
            const row = CsvRow {
                group: data.group_name,
                function: data.id.function_name,
                value: data.id.parameter,
                throughput_num: data.throughput.amount,
                throughput_type: tp_type,
                sample_measured_value: data.sample_times.data[i],
                unit: TextBuf.fromSlice("ns"),
                iteration_count: data.iter_counts.data[i] as u64,
            };
            const line = row.toCsvLine();
            _.last_csv.pushSlice(line.asSlice());
            _.rows_written += 1;
            i += 1;
        }
        let path = ctx.output_directory;
        path.pushPath(data.id.directoryName(data.group_name.asSlice()).asSlice());
        path.pushPath("new");
        path.pushPath("raw.csv");
        return fs.save(_.last_csv, path.asSlice());
    }
}

// ============================================================================
// Migrated Rust `macro_rules!` #9: `report.rs` `reports_impl!`
// ============================================================================

/// Multiplexing report dispatcher migrated from `macro_rules! reports_impl!` in
/// `criterion/src/report.rs`. Forwards every `Report` hook to enabled CLI, Bencher,
/// and CSV reporters.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Reports {
    pub use_cli: bool;
    pub use_bencher: bool;
    pub cli: CliReport;
    pub bencher: BencherReport;
    pub dispatch_count: usize;

    /// Constructs a `Reports` dispatcher with CLI enabled by default.
    pub static fn create(use_cli: bool, use_bencher: bool, color: bool, verbose: bool): Reports {
        return Reports {
            use_cli: use_cli,
            use_bencher: use_bencher,
            cli: CliReport.create(true, color, verbose),
            bencher: BencherReport.create(),
            dispatch_count: 0,
        };
    }
}

impl Report for Reports {
    fn benchmarkStart(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext) {
        if (_.use_cli) { _.cli.benchmarkStart(group_name, id, ctx); }
        if (_.use_bencher) { _.bencher.benchmarkStart(group_name, id, ctx); }
        _.dispatch_count += 1;
    }
    fn profile(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext, profile_ns: u64) {
        if (_.use_cli) { _.cli.profile(group_name, id, ctx, profile_ns); }
        if (_.use_bencher) { _.bencher.profile(group_name, id, ctx, profile_ns); }
        _.dispatch_count += 1;
    }
    fn warmup(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext, warmup_ns: u64) {
        if (_.use_cli) { _.cli.warmup(group_name, id, ctx, warmup_ns); }
        if (_.use_bencher) { _.bencher.warmup(group_name, id, ctx, warmup_ns); }
        _.dispatch_count += 1;
    }
    fn analyzing(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext) {
        if (_.use_cli) { _.cli.analyzing(group_name, id, ctx); }
        if (_.use_bencher) { _.bencher.analyzing(group_name, id, ctx); }
        _.dispatch_count += 1;
    }
    fn measurementStart(
        *_,
        group_name: []const u8,
        id: BenchmarkId,
        ctx: ReportContext,
        sample_count: u64,
        estimate_ns: f64,
        iter_count: u64
    ) {
        if (_.use_cli) { _.cli.measurementStart(group_name, id, ctx, sample_count, estimate_ns, iter_count); }
        if (_.use_bencher) { _.bencher.measurementStart(group_name, id, ctx, sample_count, estimate_ns, iter_count); }
        _.dispatch_count += 1;
    }
    fn measurementComplete(*_, data: MeasurementData, ctx: ReportContext) {
        if (_.use_cli) { _.cli.measurementComplete(data, ctx); }
        if (_.use_bencher) { _.bencher.measurementComplete(data, ctx); }
        _.dispatch_count += 1;
    }
    fn summarize(*_, ctx: ReportContext, group_name: []const u8) {
        if (_.use_cli) { _.cli.summarize(ctx, group_name); }
        if (_.use_bencher) { _.bencher.summarize(ctx, group_name); }
        _.dispatch_count += 1;
    }
    fn finalSummary(*_, ctx: ReportContext) {
        if (_.use_cli) { _.cli.finalSummary(ctx); }
        if (_.use_bencher) { _.bencher.finalSummary(ctx); }
        _.dispatch_count += 1;
    }
    fn groupSeparator(*_) {
        if (_.use_cli) { _.cli.groupSeparator(); }
        if (_.use_bencher) { _.bencher.groupSeparator(); }
        _.dispatch_count += 1;
    }
}

// ============================================================================
// `connection.rs` — cargo-criterion IPC protocol (`@cfg(FEATURE_CARGO_BENCH_SUPPORT)`)
// ============================================================================

/// Outgoing IPC message kinds sent from benchmark binary to `cargo-criterion`.
/// Mirrors `criterion::connection::OutgoingMessage`.
@cfg(FEATURE_CARGO_BENCH_SUPPORT)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum OutgoingMessageKind {
    BeginningBenchmarkGroup,
    FinishedBenchmarkGroup,
    BeginningBenchmark,
    SkippingBenchmark,
    Warmup,
    MeasurementStart,
    MeasurementComplete,
    FormattedValue,
    ScaledValues,
}

/// Incoming IPC message kinds sent from `cargo-criterion` to the benchmark binary.
/// Mirrors `criterion::connection::IncomingMessage`.
@cfg(FEATURE_CARGO_BENCH_SUPPORT)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IncomingMessageKind {
    FormatValue,
    FormatThroughput,
    ScaleValues,
    ScaleThroughputs,
    ScaleForMachines,
    Continue,
}

/// Framed IPC connection state mirroring `criterion::connection::Connection`.
@cfg(FEATURE_CARGO_BENCH_SUPPORT)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Connection {
    pub connected: bool;
    pub runner_version: TextBuf;
    pub messages_sent: usize;
    pub messages_received: usize;
    pub last_payload: LargeBuf;

    /// Creates a new disconnected `Connection`.
    pub static fn disconnected(): Connection {
        return Connection {
            connected: false,
            runner_version: TextBuf.empty(),
            messages_sent: 0,
            messages_received: 0,
            last_payload: LargeBuf.empty(),
        };
    }

    /// Creates an active `Connection` with the given `cargo-criterion` version string.
    pub static fn connect(version: []const u8): Connection {
        return Connection {
            connected: true,
            runner_version: TextBuf.fromSlice(version),
            messages_sent: 0,
            messages_received: 0,
            last_payload: LargeBuf.empty(),
        };
    }

    /// Serializes and sends an outgoing message frame.
    pub fn send(*_, kind: OutgoingMessageKind, id_label: []const u8): BoolResult {
        if (!_.connected) {
            return BoolResult.okVal(false);
        }
        _.last_payload.clear();
        _.last_payload.pushSlice("{\"msg\":\"");
        match (kind) {
            OutgoingMessageKind.BeginningBenchmarkGroup => _.last_payload.pushSlice("BeginningBenchmarkGroup"),
            OutgoingMessageKind.FinishedBenchmarkGroup => _.last_payload.pushSlice("FinishedBenchmarkGroup"),
            OutgoingMessageKind.BeginningBenchmark => _.last_payload.pushSlice("BeginningBenchmark"),
            OutgoingMessageKind.SkippingBenchmark => _.last_payload.pushSlice("SkippingBenchmark"),
            OutgoingMessageKind.Warmup => _.last_payload.pushSlice("Warmup"),
            OutgoingMessageKind.MeasurementStart => _.last_payload.pushSlice("MeasurementStart"),
            OutgoingMessageKind.MeasurementComplete => _.last_payload.pushSlice("MeasurementComplete"),
            OutgoingMessageKind.FormattedValue => _.last_payload.pushSlice("FormattedValue"),
            OutgoingMessageKind.ScaledValues => _.last_payload.pushSlice("ScaledValues"),
        }
        _.last_payload.pushSlice("\",\"id\":\"");
        _.last_payload.pushSlice(id_label);
        _.last_payload.pushSlice("\"}");
        _.messages_sent += 1;
        return BoolResult.okVal(true);
    }

    /// Handles an incoming formatting request using `DurationFormatter` and responds.
    pub fn serveValueFormatter(*_, req: IncomingMessageKind, value: f64, tp: Throughput): TextBuf {
        _.messages_received += 1;
        const fmt = DurationFormatter.create();
        match (req) {
            IncomingMessageKind.FormatValue => return fmt.formatValue(value),
            IncomingMessageKind.FormatThroughput => return fmt.formatThroughput(tp, value),
            IncomingMessageKind.ScaleForMachines => return TextBuf.fromSlice("ns"),
            _ => return fmt.formatValue(value),
        }
    }
}
