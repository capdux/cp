// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Main `Criterion` benchmarking runner, CLI configuration parser, baseline management,
// filter matching, and migrated `criterion_group!` / `criterion_main!` macros.
// Mirrors `criterion/src/lib.rs` and `criterion/src/macros.rs`.

import { TextBuf, LargeBuf, CriterionFs, DiagnosticLog, BoolResult } from "./error.cp";
import { formatFixed, time } from "./format.cp";
import { Sample } from "./stats_core.cp";
import { Estimates } from "./estimate.cp";
import { WallTime, Throughput, ExternalProfiler, Profiler } from "./measurement.cp";
import {
    BenchmarkConfig, BenchmarkId, SamplingMode, PlotConfiguration, AxisScale,
    FunctionRoutine, BenchmarkGroup, RoutineSamples,
} from "./benchmark.cp";
import {
    ReportContext, MeasurementData, Reports, Report, FileCsvReport,
    Connection, OutgoingMessageKind,
} from "./report.cp";
import { SingleAnalysis, analyzeSamples, saveBaselineArtifacts, buildMeasurementData } from "./analysis.cp";
import { Html, HtmlPlotBackendKind } from "./html.cp";

const FEATURE_STD: bool = true;
const FEATURE_HTML_REPORTS: bool = true;
const FEATURE_CSV_OUTPUT: bool = true;
const FEATURE_CARGO_BENCH_SUPPORT: bool = true;

/// Official Criterion library version string mirrored by this CP implementation.
pub const CRITERION_VERSION: []const u8 = "0.8.2";

/// Default output directory for Criterion reports and baselines.
pub const DEFAULT_OUTPUT_DIR: []const u8 = "target/criterion";

/// Default baseline name used when no explicit `--baseline` is supplied.
pub const DEFAULT_BASELINE_NAME: []const u8 = "base";

// ============================================================================
// Core configuration enums mirroring `criterion/src/lib.rs`
// ============================================================================

/// Execution mode for a Criterion harness invocation.
/// Mirrors `criterion::Mode`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CriterionMode {
    /// Full statistical benchmarking mode (default).
    Benchmark,
    /// List matching benchmarks without executing them (`--list`).
    List,
    /// Run each benchmark once as a smoke test (`--test`).
    Test,
    /// Run each benchmark under the configured `Profiler` for `profile_time_ns` (`--profile-time`).
    Profile,
}

/// Output format for `--list` mode.
/// Mirrors `criterion::ListFormat`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ListFormat {
    /// Human-readable pretty listing.
    Pretty,
    /// Compact `name: benchmark` listing compatible with `cargo test --list --format terse`.
    Terse,
}

/// Plotting backend choice.
/// Mirrors `criterion::PlottingBackend`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PlottingBackend {
    /// External `gnuplot` binary backend.
    Gnuplot,
    /// Pure-CP/Rust `plotters` SVG backend.
    Plotters,
    /// Plotting disabled (`--noplot`).
    Disabled,
}

/// Benchmark name filter strategy.
/// Mirrors `criterion::BenchmarkFilter`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BenchmarkFilterKind {
    /// Match all benchmarks.
    All,
    /// Match benchmarks whose full ID equals the filter string (`--exact`).
    Exact,
    /// Match benchmarks whose full ID contains the filter pattern.
    Substring,
}

/// Benchmark filter matching rule.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BenchmarkFilter {
    pub kind: BenchmarkFilterKind;
    pub pattern: TextBuf;

    /// Matches every benchmark.
    pub static fn all(): BenchmarkFilter {
        return BenchmarkFilter { kind: BenchmarkFilterKind.All, pattern: TextBuf.empty() };
    }

    /// Matches only benchmarks whose full ID equals `exact`.
    pub static fn exact(exact_name: []const u8): BenchmarkFilter {
        return BenchmarkFilter {
            kind: BenchmarkFilterKind.Exact,
            pattern: TextBuf.fromSlice(exact_name),
        };
    }

    /// Matches benchmarks whose full ID contains `substr`.
    pub static fn substring(substr: []const u8): BenchmarkFilter {
        return BenchmarkFilter {
            kind: BenchmarkFilterKind.Substring,
            pattern: TextBuf.fromSlice(substr),
        };
    }

    /// Returns true if `full_id` matches this filter.
    pub fn matches(full_id: []const u8): bool {
        match (_.kind) {
            BenchmarkFilterKind.All => return true,
            BenchmarkFilterKind.Exact => return _.pattern.equalsSlice(full_id),
            BenchmarkFilterKind.Substring => {
                const hay = TextBuf.fromSlice(full_id);
                return hay.containsSlice(_.pattern.asSlice());
            }
        }
    }
}

/// Baseline persistence and comparison policy.
/// Mirrors `criterion::Baseline`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BaselinePolicy {
    /// Compare against `baseline_name` if it exists, and save new results into `baseline_name`.
    Save,
    /// Compare against `baseline_name` if it exists, without overwriting it.
    Discard,
    /// Strictly compare against `baseline_name` (error if missing), without saving.
    CompareStrict,
    /// Compare against `baseline_name` (warn if missing), without saving.
    Compare,
}

/// Stored baseline record for in-memory comparison across runs.
@[Copy, Clone, PartialEq, Debug]
pub struct StoredBaseline {
    pub occupied: bool;
    pub baseline_name: TextBuf;
    pub bench_id: TextBuf;
    pub analysis: SingleAnalysis;
}

/// Parsed CLI flags mirroring `Criterion::configure_from_args`.
@[Copy, Clone, PartialEq, Debug]
pub struct CriterionCliOptions {
    pub mode: CriterionMode;
    pub list_format: ListFormat;
    pub filter: BenchmarkFilter;
    pub plotting_backend: PlottingBackend;
    pub color: bool;
    pub verbose: bool;
    pub quick_mode: bool;
    pub bencher_output: bool;
    pub save_baseline: TextBuf;
    pub compare_baseline: TextBuf;
    pub baseline_policy: BaselinePolicy;
    pub sample_size: usize;
    pub warm_up_time_ns: u64;
    pub measurement_time_ns: u64;
    pub nresamples: usize;
    pub noise_threshold: f64;
    pub confidence_level: f64;
    pub significance_level: f64;
    pub profile_time_ns: u64;
    pub output_directory: TextBuf;

    /// Returns default CLI options matching Criterion's defaults.
    pub static fn defaultOptions(): CriterionCliOptions {
        const cfg = BenchmarkConfig.defaultConfig();
        return CriterionCliOptions {
            mode: CriterionMode.Benchmark,
            list_format: ListFormat.Pretty,
            filter: BenchmarkFilter.all(),
            plotting_backend: PlottingBackend.Plotters,
            color: true,
            verbose: false,
            quick_mode: false,
            bencher_output: false,
            save_baseline: TextBuf.fromSlice(DEFAULT_BASELINE_NAME),
            compare_baseline: TextBuf.fromSlice(DEFAULT_BASELINE_NAME),
            baseline_policy: BaselinePolicy.Save,
            sample_size: cfg.sample_size,
            warm_up_time_ns: cfg.warm_up_time_ns,
            measurement_time_ns: cfg.measurement_time_ns,
            nresamples: cfg.nresamples,
            noise_threshold: cfg.noise_threshold,
            confidence_level: cfg.confidence_level,
            significance_level: cfg.significance_level,
            profile_time_ns: 0,
            output_directory: TextBuf.fromSlice(DEFAULT_OUTPUT_DIR),
        };
    }

    /// Applies a single CLI flag token (e.g. `"--noplot"`, `"--quick"`, `"--test"`, `"--list"`).
    pub fn applyFlag(*_, arg: []const u8): bool {
        const t = TextBuf.fromSlice(arg);
        if (t.equalsSlice("--noplot") || t.equalsSlice("-n")) {
            _.plotting_backend = PlottingBackend.Disabled;
            return true;
        }
        if (t.equalsSlice("--quick")) {
            _.quick_mode = true;
            return true;
        }
        if (t.equalsSlice("--verbose") || t.equalsSlice("-v")) {
            _.verbose = true;
            return true;
        }
        if (t.equalsSlice("--test")) {
            _.mode = CriterionMode.Test;
            return true;
        }
        if (t.equalsSlice("--list")) {
            _.mode = CriterionMode.List;
            return true;
        }
        if (t.equalsSlice("--terse")) {
            _.list_format = ListFormat.Terse;
            return true;
        }
        if (t.equalsSlice("--bencher")) {
            _.bencher_output = true;
            return true;
        }
        if (t.equalsSlice("--color=never")) {
            _.color = false;
            return true;
        }
        if (t.equalsSlice("--color=always") || t.equalsSlice("--color=auto")) {
            _.color = true;
            return true;
        }
        if (t.equalsSlice("--plotting-backend=gnuplot")) {
            _.plotting_backend = PlottingBackend.Gnuplot;
            return true;
        }
        if (t.equalsSlice("--plotting-backend=plotters")) {
            _.plotting_backend = PlottingBackend.Plotters;
            return true;
        }
        if (!t.startsWith("-")) {
            _.filter = BenchmarkFilter.substring(arg);
            return true;
        }
        return false;
    }

    /// Parses a slice of CLI arguments into `CriterionCliOptions`.
    pub static fn parseArgs(args: []const []const u8): CriterionCliOptions {
        let opts = CriterionCliOptions.defaultOptions();
        let i: usize = 0;
        while (i < args.len) {
            * = opts.applyFlag(args[i]);
            i += 1;
        }
        return opts;
    }
}

// ============================================================================
// Main `Criterion` Benchmark Manager (`criterion/src/lib.rs`)
// ============================================================================

/// The benchmark manager. `Criterion` holds configuration, baseline storage,
/// reporters, HTML/SVG plot generators, and profiling hooks.
/// Mirrors `criterion::Criterion`.
pub struct Criterion {
    pub config: BenchmarkConfig;
    pub filter: BenchmarkFilter;
    pub mode: CriterionMode;
    pub list_format: ListFormat;
    pub plotting_backend: PlottingBackend;
    pub baseline_policy: BaselinePolicy;
    pub baseline_name: TextBuf;
    pub output_directory: TextBuf;
    pub profile_time_ns: u64;
    pub color: bool;
    pub verbose: bool;
    pub measurement: WallTime;
    pub profiler: ExternalProfiler;
    pub reports: Reports;
    pub csv_report: FileCsvReport;
    pub html_report: Html;
    pub connection: Connection;
    pub fs: CriterionFs;
    pub logger: DiagnosticLog;
    pub benchmarks_run: usize;
    pub benchmarks_skipped: usize;
    pub baselines: [8]StoredBaseline;
    pub baseline_count: usize;

    /// Creates a `Criterion` instance with all official default settings.
    /// Mirrors `Criterion::default`.
    pub static fn defaultCriterion(): Criterion {
        const empty_analysis = SingleAnalysis {
            iter_counts: Sample.empty(),
            sample_times: Sample.empty(),
            avg_times: LabeledSample {
                sample: Sample.empty(),
                labels: [OutlierLabel.NotAnOutlier; 512],
                fences: TukeyFences { low_severe: 0.0, low_mild: 0.0, high_mild: 0.0, high_severe: 0.0 },
                counts: OutlierCounts { low_severe: 0, low_mild: 0, high_mild: 0, high_severe: 0 },
            },
            estimates: Estimates.zero(),
            distributions: Distributions.empty(),
            kde: KdeSweep.empty(),
            r_squared: 0.0,
        };
        const empty_bl = StoredBaseline {
            occupied: false,
            baseline_name: TextBuf.empty(),
            bench_id: TextBuf.empty(),
            analysis: empty_analysis,
        };
        const bls: [8]StoredBaseline = [empty_bl; 8];
        return Criterion {
            config: BenchmarkConfig.defaultConfig(),
            filter: BenchmarkFilter.all(),
            mode: CriterionMode.Benchmark,
            list_format: ListFormat.Pretty,
            plotting_backend: PlottingBackend.Plotters,
            baseline_policy: BaselinePolicy.Save,
            baseline_name: TextBuf.fromSlice(DEFAULT_BASELINE_NAME),
            output_directory: TextBuf.fromSlice(DEFAULT_OUTPUT_DIR),
            profile_time_ns: 0,
            color: true,
            verbose: false,
            measurement: WallTime.create(),
            profiler: ExternalProfiler.create(),
            reports: Reports.create(true, false, true, false),
            csv_report: FileCsvReport.create(),
            html_report: Html.create(HtmlPlotBackendKind.Plotters),
            connection: Connection.disconnected(),
            fs: CriterionFs.create(),
            logger: DiagnosticLog.create(false),
            benchmarks_run: 0,
            benchmarks_skipped: 0,
            baselines: bls,
            baseline_count: 0,
        };
    }

    // ---- Builder configuration methods (1:1 with `criterion/src/lib.rs`) ----

    /// Changes the default number of samples collected for each benchmark (min 10).
    /// Mirrors `Criterion::sample_size`.
    pub fn sampleSize(*_, n: usize) {
        _.config.sample_size = if (n < 10) { 10 } else { n };
    }

    /// Changes the default warm-up duration in nanoseconds.
    /// Mirrors `Criterion::warm_up_time`.
    pub fn warmUpTimeNs(*_, ns: u64) {
        _.config.warm_up_time_ns = ns;
    }

    /// Changes the default target measurement duration in nanoseconds.
    /// Mirrors `Criterion::measurement_time`.
    pub fn measurementTimeNs(*_, ns: u64) {
        _.config.measurement_time_ns = ns;
    }

    /// Changes the number of bootstrap resamples.
    /// Mirrors `Criterion::nresamples`.
    pub fn nresamples(*_, n: usize) {
        _.config.nresamples = if (n == 0) { 1 } else { n };
    }

    /// Changes the relative noise threshold (default `0.01` = 1%).
    /// Mirrors `Criterion::noise_threshold`.
    pub fn noiseThreshold(*_, p: f64) {
        _.config.noise_threshold = p;
    }

    /// Changes the confidence level for bootstrap intervals (default `0.95`).
    /// Mirrors `Criterion::confidence_level`.
    pub fn confidenceLevel(*_, cl: f64) {
        _.config.confidence_level = cl;
    }

    /// Changes the statistical significance threshold (default `0.05`).
    /// Mirrors `Criterion::significance_level`.
    pub fn significanceLevel(*_, sl: f64) {
        _.config.significance_level = sl;
    }

    /// Enables HTML & SVG plot generation. Mirrors `Criterion::with_plots`.
    pub fn withPlots(*_) {
        _.plotting_backend = PlottingBackend.Plotters;
        _.html_report.backend_kind = HtmlPlotBackendKind.Plotters;
    }

    /// Disables HTML & SVG plot generation. Mirrors `Criterion::without_plots`.
    pub fn withoutPlots(*_) {
        _.plotting_backend = PlottingBackend.Disabled;
        _.html_report.backend_kind = HtmlPlotBackendKind.Disabled;
    }

    /// Sets the plotting backend (`Plotters`, `Gnuplot`, or `Disabled`).
    /// Mirrors `Criterion::plotting_backend`.
    pub fn setPlottingBackend(*_, backend: PlottingBackend) {
        _.plotting_backend = backend;
        match (backend) {
            PlottingBackend.Plotters => _.html_report.backend_kind = HtmlPlotBackendKind.Plotters,
            PlottingBackend.Gnuplot => _.html_report.backend_kind = HtmlPlotBackendKind.Gnuplot,
            PlottingBackend.Disabled => _.html_report.backend_kind = HtmlPlotBackendKind.Disabled,
        }
    }

    /// Enables or disables colored CLI output. Mirrors `Criterion::with_output_color`.
    pub fn withOutputColor(*_, enabled: bool) {
        _.color = enabled;
        _.reports.cli.enable_text_coloring = enabled;
    }

    /// Sets the output directory for reports and baselines.
    /// Mirrors `Criterion::output_directory`.
    pub fn setOutputDirectory(*_, dir: []const u8) {
        _.output_directory = TextBuf.fromSlice(dir);
    }

    /// Configures saving results to the named baseline.
    /// Mirrors `Criterion::save_baseline`.
    pub fn saveBaseline(*_, name: []const u8) {
        _.baseline_name = TextBuf.fromSlice(name);
        _.baseline_policy = BaselinePolicy.Save;
    }

    /// Configures comparing against the named baseline without overwriting it.
    /// Mirrors `Criterion::retain_baseline`.
    pub fn retainBaseline(*_, name: []const u8, strict: bool) {
        _.baseline_name = TextBuf.fromSlice(name);
        _.baseline_policy = if (strict) { BaselinePolicy.CompareStrict } else { BaselinePolicy.Compare };
    }

    /// Configures profiling duration in nanoseconds (`--profile-time`).
    /// Mirrors `Criterion::profile_time`.
    pub fn profileTimeNs(*_, ns: u64) {
        _.profile_time_ns = ns;
        if (ns > 0) {
            _.mode = CriterionMode.Profile;
        }
    }

    /// Sets the `BenchmarkFilter` for selecting benchmarks.
    /// Mirrors `Criterion::with_filter`.
    pub fn withFilter(*_, filter: BenchmarkFilter) {
        _.filter = filter;
    }

    /// Applies parsed CLI arguments mirroring `Criterion::configure_from_args`.
    pub fn configureFromOptions(*_, opts: CriterionCliOptions) {
        _.mode = opts.mode;
        _.list_format = opts.list_format;
        _.filter = opts.filter;
        _.setPlottingBackend(opts.plotting_backend);
        _.withOutputColor(opts.color);
        _.verbose = opts.verbose;
        _.reports.cli.verbose = opts.verbose;
        _.reports.use_bencher = opts.bencher_output;
        _.config.quick_mode = opts.quick_mode;
        _.config.sample_size = opts.sample_size;
        _.config.warm_up_time_ns = opts.warm_up_time_ns;
        _.config.measurement_time_ns = opts.measurement_time_ns;
        _.config.nresamples = opts.nresamples;
        _.config.noise_threshold = opts.noise_threshold;
        _.config.confidence_level = opts.confidence_level;
        _.config.significance_level = opts.significance_level;
        _.output_directory = opts.output_directory;
        _.baseline_name = opts.save_baseline;
        _.baseline_policy = opts.baseline_policy;
    }

    /// Parses CLI arguments directly into this `Criterion` instance.
    pub fn configureFromArgs(*_, args: []const []const u8) {
        const opts = CriterionCliOptions.parseArgs(args);
        _.configureFromOptions(opts);
    }

    /// Returns true if the current baseline policy persists new baseline data.
    pub fn shouldSaveBaseline(): bool {
        match (_.baseline_policy) {
            BaselinePolicy.Save => return true,
            _ => return false,
        }
    }

    /// Looks up a previously stored baseline for `(baseline_name, full_id)`.
    fn findBaseline(full_id: []const u8): usize {
        let i: usize = 0;
        while (i < _.baseline_count) {
            if (_.baselines[i].occupied &&
                _.baselines[i].baseline_name.equalsSlice(_.baseline_name.asSlice()) &&
                _.baselines[i].bench_id.equalsSlice(full_id)) {
                return i;
            }
            i += 1;
        }
        return 9999;
    }

    /// Stores or updates a baseline analysis record in memory.
    fn storeBaseline(*_, full_id: []const u8, analysis: SingleAnalysis) {
        const existing = _.findBaseline(full_id);
        if (existing < _.baseline_count) {
            _.baselines[existing].analysis = analysis;
            return;
        }
        if (_.baseline_count < 8) {
            _.baselines[_.baseline_count] = StoredBaseline {
                occupied: true,
                baseline_name: _.baseline_name,
                bench_id: TextBuf.fromSlice(full_id),
                analysis: analysis,
            };
            _.baseline_count += 1;
        }
    }

    /// Creates a `BenchmarkGroup` inheriting this `Criterion`'s configuration.
    /// Mirrors `Criterion::benchmark_group`.
    pub fn benchmarkGroup(group_name: []const u8): BenchmarkGroup {
        return BenchmarkGroup.create(group_name, _.config);
    }

    /// Executes a single benchmark function (`FunctionRoutine`) through the full
    /// Criterion lifecycle: filter -> warmup -> sample -> analyze -> compare ->
    /// save baseline -> CLI/CSV/HTML/SVG reports.
    /// Mirrors `Criterion::bench_function`.
    pub fn benchFunction(
        *_,
        group_name: []const u8,
        id: BenchmarkId,
        routine: *FunctionRoutine,
        throughput: Throughput
    ): MeasurementData {
        const full_id = id.fullId(group_name);
        const rctx = ReportContext.create(_.output_directory.asSlice(), PlotConfiguration.defaultConfig());

        if (!_.filter.matches(full_id.asSlice())) {
            _.benchmarks_skipped += 1;
            * = _.connection.send(OutgoingMessageKind.SkippingBenchmark, full_id.asSlice());
            return buildMeasurementData(
                group_name,
                id,
                throughput,
                _.baselines[0].analysis,
                false,
                _.baselines[0].analysis,
                _.config,
                &_.logger
            );
        }

        * = _.connection.send(OutgoingMessageKind.BeginningBenchmark, full_id.asSlice());
        _.reports.benchmarkStart(group_name, id, rctx);

        match (_.mode) {
            CriterionMode.List => {
                _.benchmarks_run += 1;
                return buildMeasurementData(
                    group_name,
                    id,
                    throughput,
                    _.baselines[0].analysis,
                    false,
                    _.baselines[0].analysis,
                    _.config,
                    &_.logger
                );
            }
            CriterionMode.Profile => {
                _.reports.profile(group_name, id, rctx, _.profile_time_ns);
                _.profiler.startProfiling(full_id.asSlice(), _.output_directory.asSlice());
                * = routine.benchIters(100);
                _.profiler.stopProfiling(full_id.asSlice(), _.output_directory.asSlice());
                _.benchmarks_run += 1;
                return buildMeasurementData(
                    group_name,
                    id,
                    throughput,
                    _.baselines[0].analysis,
                    false,
                    _.baselines[0].analysis,
                    _.config,
                    &_.logger
                );
            }
            CriterionMode.Test => {
                * = routine.benchIters(1);
                _.benchmarks_run += 1;
                return buildMeasurementData(
                    group_name,
                    id,
                    throughput,
                    _.baselines[0].analysis,
                    false,
                    _.baselines[0].analysis,
                    _.config,
                    &_.logger
                );
            }
            CriterionMode.Benchmark => {}
        }

        _.reports.warmup(group_name, id, rctx, _.config.warm_up_time_ns);
        const samples = routine.sample(_.config);
        _.reports.analyzing(group_name, id, rctx);

        const is_linear = _.config.sampling_mode.isLinear() || match (_.config.sampling_mode) {
            SamplingMode.Auto => true,
            _ => false,
        };
        const analysis = analyzeSamples(samples, _.config, is_linear, &_.logger);

        const bl_idx = _.findBaseline(full_id.asSlice());
        const has_bl = bl_idx < _.baseline_count;
        const bl_analysis = if (has_bl) { _.baselines[bl_idx].analysis } else { analysis };

        const mdata = buildMeasurementData(
            group_name,
            id,
            throughput,
            analysis,
            has_bl,
            bl_analysis,
            _.config,
            &_.logger
        );

        if (_.shouldSaveBaseline()) {
            * = saveBaselineArtifacts(&_.fs, rctx, group_name, id, _.baseline_name.asSlice(), analysis);
            _.storeBaseline(full_id.asSlice(), analysis);
        }

        _.reports.measurementComplete(mdata, rctx);
        * = _.csv_report.writeRawCsv(mdata, rctx, &_.fs);
        _.html_report.measurementComplete(mdata, rctx);
        * = _.connection.send(OutgoingMessageKind.MeasurementComplete, full_id.asSlice());
        _.benchmarks_run += 1;
        return mdata;
    }

    /// Emits the final top-level HTML index and summary reports.
    /// Mirrors `Criterion::final_summary`.
    pub fn finalSummary(*_) {
        const rctx = ReportContext.create(_.output_directory.asSlice(), PlotConfiguration.defaultConfig());
        _.reports.finalSummary(rctx);
        _.html_report.finalSummary(rctx);
    }

    /// Benchmarks a parameterized `FunctionRoutine` with an explicit integer input parameter,
    /// mirroring `Criterion::bench_with_input`.
    pub fn benchWithInput(
        *_,
        group_name: []const u8,
        function_name: []const u8,
        input_param: u64,
        routine: *FunctionRoutine,
        throughput: Throughput
    ): MeasurementData {
        const id = BenchmarkId.withU64(function_name, input_param);
        return _.benchFunction(group_name, id, routine, throughput);
    }

    /// Formats a `--list` mode entry in either `Pretty` or `Terse` format matching
    /// `criterion/src/lib.rs::ListFormat`.
    pub fn formatListEntry(group_name: []const u8, id: BenchmarkId): TextBuf {
        let out = id.fullId(group_name);
        match (_.list_format) {
            ListFormat.Terse => {
                out.pushSlice(": benchmark");
            }
            ListFormat.Pretty => {
                out.pushSlice(": benchmark");
            }
        }
        return out;
    }

    /// Executes all recorded benchmarks in a `BenchmarkGroup`, emits individual reports,
    /// constructs `SummaryPlotData`, generates group violin & line comparison plots,
    /// and emits a group separator.
    pub fn finishBenchmarkGroup(*_, group: *BenchmarkGroup): CriterionGroupSummary {
        const rctx = ReportContext.create(_.output_directory.asSlice(), group.plot_config);
        let summary_plot = SummaryPlotData.empty(
            group.group_name.asSlice(),
            group.plot_config.summary_scale
        );
        let improved_cnt: usize = 0;
        let regressed_cnt: usize = 0;
        let unchanged_cnt: usize = 0;
        let total_samples: usize = 0;
        let fastest_ns: f64 = 0.0;
        let slowest_ns: f64 = 0.0;

        * = _.connection.send(OutgoingMessageKind.BeginningBenchmarkGroup, group.group_name.asSlice());

        let i: usize = 0;
        while (i < group.bench_count) {
            const rec = group.records[i];
            const is_linear = group.config.sampling_mode.isLinear() || match (group.config.sampling_mode) {
                SamplingMode.Auto => true,
                _ => false,
            };
            const analysis = analyzeSamples(rec.samples, group.config, is_linear, &_.logger);
            const full_id = rec.id.fullId(group.group_name.asSlice());
            const bl_idx = _.findBaseline(full_id.asSlice());
            const has_bl = bl_idx < _.baseline_count;
            const bl_analysis = if (has_bl) { _.baselines[bl_idx].analysis } else { analysis };

            const mdata = buildMeasurementData(
                group.group_name.asSlice(),
                rec.id,
                rec.throughput,
                analysis,
                has_bl,
                bl_analysis,
                group.config,
                &_.logger
            );

            if (_.shouldSaveBaseline()) {
                * = saveBaselineArtifacts(&_.fs, rctx, group.group_name.asSlice(), rec.id, _.baseline_name.asSlice(), analysis);
                _.storeBaseline(full_id.asSlice(), analysis);
            }

            _.reports.measurementComplete(mdata, rctx);
            * = _.csv_report.writeRawCsv(mdata, rctx, &_.fs);
            _.html_report.measurementComplete(mdata, rctx);

            const typical = mdata.absolute_estimates.typical();
            if (i == 0 || typical.point_estimate < fastest_ns) {
                fastest_ns = typical.point_estimate;
            }
            if (typical.point_estimate > slowest_ns) {
                slowest_ns = typical.point_estimate;
            }
            total_samples += mdata.avg_times.len();

            if (mdata.has_comparison) {
                match (mdata.comparison.mean_result) {
                    ComparisonResult.Improved => improved_cnt += 1,
                    ComparisonResult.Regressed => regressed_cnt += 1,
                    ComparisonResult.NotSignificant => unchanged_cnt += 1,
                }
            } else {
                unchanged_cnt += 1;
            }

            summary_plot.push(SummarySeriesEntry.create(
                full_id.asSlice(),
                (i + 1) as f64,
                typical
            ));
            _.benchmarks_run += 1;
            i += 1;
        }

        * = _.html_report.generateGroupSummary(rctx, summary_plot);
        _.reports.summarize(rctx, group.group_name.asSlice());
        _.reports.groupSeparator();
        * = _.connection.send(OutgoingMessageKind.FinishedBenchmarkGroup, group.group_name.asSlice());
        group.finish();

        return CriterionGroupSummary {
            group_name: group.group_name,
            benchmarks_executed: group.bench_count,
            total_samples: total_samples,
            improved_count: improved_cnt,
            regressed_count: regressed_cnt,
            unchanged_count: unchanged_cnt,
            fastest_ns: fastest_ns,
            slowest_ns: slowest_ns,
        };
    }

    /// Returns a snapshot of overall execution telemetry for this `Criterion` session.
    pub fn runTelemetry(): CriterionRunTelemetry {
        return CriterionRunTelemetry {
            benchmarks_run: _.benchmarks_run,
            benchmarks_skipped: _.benchmarks_skipped,
            baselines_stored: _.baseline_count,
            html_pages_written: _.html_report.pages_written,
            plotters_charts_rendered: _.html_report.plotters.charts_rendered,
            gnuplot_scripts_generated: _.html_report.gnuplot.plots_generated,
            csv_rows_written: _.csv_report.rows_written,
            ipc_messages_sent: _.connection.messages_sent,
            diagnostic_errors: _.logger.error_count,
        };
    }

    /// Resets per-session execution counters while retaining configuration and baselines.
    pub fn resetCounters(*_) {
        _.benchmarks_run = 0;
        _.benchmarks_skipped = 0;
        _.reports.dispatch_count = 0;
        _.csv_report.rows_written = 0;
        _.html_report.pages_written = 0;
    }
}

/// Summary statistics returned by `Criterion::finishBenchmarkGroup`.
@[Copy, Clone, PartialEq, Debug]
pub struct CriterionGroupSummary {
    pub group_name: TextBuf;
    pub benchmarks_executed: usize;
    pub total_samples: usize;
    pub improved_count: usize;
    pub regressed_count: usize;
    pub unchanged_count: usize;
    pub fastest_ns: f64;
    pub slowest_ns: f64;

    /// Returns the speedup ratio `slowest_ns / fastest_ns` across the group.
    pub fn spreadRatio(): f64 {
        if (_.fastest_ns <= 0.0 || _.slowest_ns <= 0.0) {
            return 1.0;
        }
        return _.slowest_ns / _.fastest_ns;
    }

    /// Formats a one-line human-readable summary of the group run.
    pub fn formatSummaryLine(): TextBuf {
        let out = TextBuf.fromSlice("Group ");
        out.pushBuf(_.group_name);
        out.pushSlice(": ");
        out.pushU64(_.benchmarks_executed as u64);
        out.pushSlice(" benchmarks (");
        out.pushU64(_.improved_count as u64);
        out.pushSlice(" improved, ");
        out.pushU64(_.regressed_count as u64);
        out.pushSlice(" regressed, ");
        out.pushU64(_.unchanged_count as u64);
        out.pushSlice(" unchanged)");
        return out;
    }
}

/// Session-level execution telemetry snapshot returned by `Criterion::runTelemetry`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CriterionRunTelemetry {
    pub benchmarks_run: usize;
    pub benchmarks_skipped: usize;
    pub baselines_stored: usize;
    pub html_pages_written: usize;
    pub plotters_charts_rendered: usize;
    pub gnuplot_scripts_generated: usize;
    pub csv_rows_written: usize;
    pub ipc_messages_sent: usize;
    pub diagnostic_errors: usize;

    /// Returns true if no diagnostic errors were recorded during the session.
    pub fn isClean(): bool {
        return _.diagnostic_errors == 0;
    }
}

// Re-import helper types needed by `Criterion::defaultCriterion` and `finishBenchmarkGroup`
import { LabeledSample, OutlierLabel, TukeyFences, OutlierCounts, KdeSweep } from "./stats_advanced.cp";
import { Distributions } from "./estimate.cp";
import { ComparisonResult } from "./report.cp";
import { SummaryPlotData, SummarySeriesEntry } from "./plot_core.cp";

// ============================================================================
// Migrated Rust `macro_rules!` #11 & #12 from `criterion/src/macros.rs`:
//   11. `criterion_group!`
//   12. `criterion_main!`
// ============================================================================

/// Callback type for a benchmark target registered inside `criterion_group!`.
pub type CriterionTargetFn = fn(*Criterion);

/// Descriptor representing a benchmark group created by `criterion_group!`.
/// Mirrors the generated module/function pair from `macro_rules! criterion_group!`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CriterionGroupDef {
    pub name: TextBuf;
    pub target_count: usize;
    pub has_custom_config: bool;
    pub custom_config: BenchmarkConfig;

    /// Creates a `CriterionGroupDef` with default configuration.
    pub static fn create(name: []const u8, target_count: usize): CriterionGroupDef {
        return CriterionGroupDef {
            name: TextBuf.fromSlice(name),
            target_count: target_count,
            has_custom_config: false,
            custom_config: BenchmarkConfig.defaultConfig(),
        };
    }

    /// Creates a `CriterionGroupDef` with an explicit `BenchmarkConfig`.
    pub static fn withConfig(name: []const u8, target_count: usize, config: BenchmarkConfig): CriterionGroupDef {
        return CriterionGroupDef {
            name: TextBuf.fromSlice(name),
            target_count: target_count,
            has_custom_config: true,
            custom_config: config,
        };
    }
}

/// Migrated `criterion_group!` macro (`criterion/src/macros.rs`):
/// Creates a `Criterion` instance, configures it from `args`, and invokes every
/// target function in `targets`.
pub fn macroCriterionGroup(
    group_name: []const u8,
    targets: []const CriterionTargetFn,
    args: []const []const u8
): Criterion {
    let crit = Criterion.defaultCriterion();
    crit.configureFromArgs(args);
    * = group_name;
    let i: usize = 0;
    while (i < targets.len) {
        const target = targets[i];
        target(&crit);
        i += 1;
    }
    return crit;
}

/// Migrated `criterion_group!(name = ...; config = ...; targets = ...)` macro variant.
pub fn macroCriterionGroupWithConfig(
    group_name: []const u8,
    config: BenchmarkConfig,
    targets: []const CriterionTargetFn,
    args: []const []const u8
): Criterion {
    let crit = Criterion.defaultCriterion();
    crit.config = config;
    crit.configureFromArgs(args);
    * = group_name;
    let i: usize = 0;
    while (i < targets.len) {
        const target = targets[i];
        target(&crit);
        i += 1;
    }
    return crit;
}

/// Group runner callback type passed into `macroCriterionMain`.
pub type CriterionGroupRunnerFn = fn(*Criterion);

/// Migrated `criterion_main!` macro (`criterion/src/macros.rs`):
/// Executes all registered benchmark groups in sequence and emits `finalSummary()`.
pub fn macroCriterionMain(
    groups: []const CriterionGroupRunnerFn,
    args: []const []const u8
): Criterion {
    let crit = Criterion.defaultCriterion();
    crit.configureFromArgs(args);
    let i: usize = 0;
    while (i < groups.len) {
        const runner = groups[i];
        runner(&crit);
        crit.reports.groupSeparator();
        i += 1;
    }
    crit.finalSummary();
    return crit;
}
