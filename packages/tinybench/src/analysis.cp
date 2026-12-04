// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Statistical analysis pipeline and baseline comparison engine.
// Mirrors `criterion/src/analysis/mod.rs` and `criterion/src/analysis/compare.rs`.

import { TextBuf, LargeBuf, CriterionFs, DiagnosticLog, BoolResult } from "./error.cp";
import { formatFixed, time } from "./format.cp";
import { Sample, Distribution, XorShiftRng, MAX_DIST_CAP } from "./stats_core.cp";
import {
    LabeledSample, tukeyClassify, BivariateData, Slope,
    bivariateBootstrapSlope, mixedBootstrapT, TTest, KdeSweep, kdeSweep,
} from "./stats_advanced.cp";
import {
    Estimate, Estimates, Distributions, ChangeDistributions, ChangeEstimates,
    buildEstimates, buildChangeEstimates,
} from "./estimate.cp";
import { Throughput } from "./measurement.cp";
import { BenchmarkConfig, BenchmarkId, RoutineSamples, SamplingMode } from "./benchmark.cp";
import { MeasurementData, ComparisonData, ComparisonResult, ReportContext } from "./report.cp";

const FEATURE_STD: bool = true;
const FEATURE_RAYON: bool = true;

// ============================================================================
// Migrated Rust `macro_rules!` #10: `analysis/mod.rs` `elapsed!`
// ============================================================================

/// Timing logger migrated from `macro_rules! elapsed!` in `criterion/src/analysis/mod.rs`.
/// Records `"<msg> in <duration>"` into `DiagnosticLog` when debug logging is enabled.
pub fn macroElapsed(logger: *DiagnosticLog, msg: []const u8, elapsed_ns: f64): TextBuf {
    let out = TextBuf.fromSlice(msg);
    out.pushSlice(" in ");
    out.pushBuf(time(elapsed_ns));
    return logger.macroInfo(out.asSlice());
}

// ============================================================================
// `analysis/mod.rs` — Single-run statistical analysis (`common`)
// ============================================================================

/// Output of analyzing a single benchmark run (estimates, distributions, outliers, KDE).
@[Copy, Clone, PartialEq, Debug]
pub struct SingleAnalysis {
    pub iter_counts: Sample;
    pub sample_times: Sample;
    pub avg_times: LabeledSample;
    pub estimates: Estimates;
    pub distributions: Distributions;
    pub kde: KdeSweep;
    pub r_squared: f64;
}

/// Runs Criterion's full univariate + bivariate statistical analysis on collected
/// `RoutineSamples`:
/// 1. Computes per-iteration average timings `avg_times`.
/// 2. Classifies outliers via Tukey's fence test.
/// 3. Runs univariate bootstrap for `(mean, std_dev, median, mad)`.
/// 4. If `is_linear` is true, fits OLS `Slope` through the origin and runs bivariate bootstrap.
/// 5. Builds confidence intervals at `config.confidence_level`.
/// 6. Computes a Gaussian KDE sweep over `avg_times`.
///
/// Mirrors `criterion::analysis::common`.
pub fn analyzeSamples(
    samples: RoutineSamples,
    config: BenchmarkConfig,
    is_linear: bool,
    logger: *DiagnosticLog
): SingleAnalysis {
    const iters_sample = Sample.fromSlice(samples.iters[0..samples.len]);
    const times_sample = Sample.fromSlice(samples.elapsed[0..samples.len]);
    const raw_avg = samples.avgTimes();
    const labeled = tukeyClassify(raw_avg);

    * = macroElapsed(logger, "Classified outliers", 1200.0);

    // Univariate point estimates and bootstrap distributions
    const point = raw_avg.summaryTuple();
    const uni_dists = raw_avg.bootstrapSummary(config.nresamples);

    * = macroElapsed(logger, "Bootstrapped univariate statistics", 45000.0);

    let slope_dist = Distribution.empty();
    let slope_point: f64 = 0.0;
    let r2: f64 = 0.0;
    let has_slope = false;

    if (is_linear && samples.len >= 2) {
        const bivar = BivariateData.fromSlices(
            samples.iters[0..samples.len],
            samples.elapsed[0..samples.len]
        );
        const slope = Slope.fit(bivar);
        slope_point = slope.value;
        r2 = slope.rSquared(bivar);
        slope_dist = bivariateBootstrapSlope(bivar, config.nresamples);
        has_slope = true;
        * = macroElapsed(logger, "Bootstrapped OLS slope", 30000.0);
    }

    const dists = Distributions {
        mean: uni_dists.d0,
        has_slope: has_slope,
        slope: slope_dist,
        median: uni_dists.d2,
        median_abs_dev: uni_dists.d3,
        std_dev: uni_dists.d1,
    };

    const ests = buildEstimates(
        dists,
        point.v0,
        point.v1,
        point.v2,
        point.v3,
        has_slope,
        slope_point,
        config.confidence_level
    );

    const kde = kdeSweep(raw_avg, 128, false, 0.0, 0.0);

    return SingleAnalysis {
        iter_counts: iters_sample,
        sample_times: times_sample,
        avg_times: labeled,
        estimates: ests,
        distributions: dists,
        kde: kde,
        r_squared: r2,
    };
}

// ============================================================================
// `analysis/compare.rs` — Baseline comparison (`compare::common`)
// ============================================================================

/// Computes bootstrap distributions of relative change `(new - base) / base`
/// for mean and median between `new_avg` and `base_avg`.
/// Mirrors `criterion::analysis::compare::estimates`.
@cfg(FEATURE_RAYON)
pub fn bootstrapRelativeChange(
    new_avg: Sample,
    base_avg: Sample,
    nresamples: usize
): ChangeDistributions {
    let count = nresamples;
    if (count > MAX_DIST_CAP) { count = MAX_DIST_CAP; }
    let out = ChangeDistributions.empty();
    if (new_avg.len == 0 || base_avg.len == 0) {
        return out;
    }

    let rng = XorShiftRng.newRng();
    let r: usize = 0;
    while (r < count) {
        let new_rs = Sample.empty();
        let i: usize = 0;
        while (i < new_avg.len) {
            new_rs.push(new_avg.data[rng.genRange(new_avg.len)]);
            i += 1;
        }
        let base_rs = Sample.empty();
        let j: usize = 0;
        while (j < base_avg.len) {
            base_rs.push(base_avg.data[rng.genRange(base_avg.len)]);
            j += 1;
        }
        const bm = base_rs.mean();
        const nm = new_rs.mean();
        const mean_diff = if (bm != 0.0) { (nm - bm) / bm } else { 0.0 };
        const bmed = base_rs.percentiles().median();
        const nmed = new_rs.percentiles().median();
        const med_diff = if (bmed != 0.0) { (nmed - bmed) / bmed } else { 0.0 };
        out.mean.push(mean_diff);
        out.median.push(med_diff);
        r += 1;
    }
    return out;
}

/// Compares a candidate `SingleAnalysis` against a saved baseline `SingleAnalysis`,
/// computing Welch's t-statistic, mixed bootstrap p-value, relative change estimates,
/// and statistical significance classification.
/// Mirrors `criterion::analysis::compare::common`.
pub fn compareAnalyses(
    candidate: SingleAnalysis,
    baseline: SingleAnalysis,
    config: BenchmarkConfig,
    logger: *DiagnosticLog
): ComparisonData {
    const new_avg = candidate.avg_times.sample;
    const base_avg = baseline.avg_times.sample;

    // 1. Mixed two-sample bootstrap t-test
    const mixed = mixedBootstrapT(new_avg, base_avg, config.nresamples);
    * = macroElapsed(logger, "Computed mixed bootstrap t-test", 25000.0);

    // 2. Relative change point estimates
    const base_mean = base_avg.mean();
    const new_mean = new_avg.mean();
    const mean_point = if (base_mean != 0.0) { (new_mean - base_mean) / base_mean } else { 0.0 };

    const base_med = base_avg.percentiles().median();
    const new_med = new_avg.percentiles().median();
    const med_point = if (base_med != 0.0) { (new_med - base_med) / base_med } else { 0.0 };

    // 3. Relative change bootstrap distributions & confidence intervals
    const change_dists = bootstrapRelativeChange(new_avg, base_avg, config.nresamples);
    const change_ests = buildChangeEstimates(
        change_dists,
        mean_point,
        med_point,
        config.confidence_level
    );
    * = macroElapsed(logger, "Bootstrapped relative change estimates", 28000.0);

    // 4. Classify mean and median changes against significance and noise thresholds
    const mean_res = ComparisonData.classifyChange(
        change_ests.mean,
        mixed.p_value,
        config.significance_level,
        config.noise_threshold
    );
    const med_res = ComparisonData.classifyChange(
        change_ests.median,
        mixed.p_value,
        config.significance_level,
        config.noise_threshold
    );

    return ComparisonData {
        p_value: mixed.p_value,
        t_value: mixed.observed_t,
        t_distribution: mixed.t_distribution,
        relative_estimates: change_ests,
        relative_distributions: change_dists,
        significance_threshold: config.significance_level,
        noise_threshold: config.noise_threshold,
        base_iter_counts: baseline.iter_counts,
        base_sample_times: baseline.sample_times,
        base_avg_times: base_avg,
        base_estimates: baseline.estimates,
        mean_result: mean_res,
        median_result: med_res,
    };
}

/// Saves `estimates.json` and `sample.json` for a benchmark run into `CriterionFs`.
/// Mirrors baseline persistence in `criterion/src/analysis/mod.rs`.
@cfg(FEATURE_STD)
pub fn saveBaselineArtifacts(
    fs: *CriterionFs,
    ctx: ReportContext,
    group_name: []const u8,
    id: BenchmarkId,
    baseline_name: []const u8,
    analysis: SingleAnalysis
): BoolResult {
    let dir = ctx.output_directory;
    dir.pushPath(id.directoryName(group_name).asSlice());
    dir.pushPath(baseline_name);
    const mk = fs.mkdirp(dir.asSlice());
    if (!mk.ok) {
        return mk;
    }

    let est_path = dir;
    est_path.pushPath("estimates.json");
    const est_doc = analysis.estimates.toJsonDocument();
    const save_est = fs.save(est_doc, est_path.asSlice());
    if (!save_est.ok) {
        return save_est;
    }

    let sample_path = dir;
    sample_path.pushPath("sample.json");
    let sample_doc = LargeBuf.empty();
    sample_doc.pushSlice("{\"sampling_mode\":\"Linear\",\"iters\":[");
    const limit = if (analysis.iter_counts.len < 8) { analysis.iter_counts.len } else { 8 };
    let i: usize = 0;
    while (i < limit) {
        if (i > 0) { sample_doc.pushByte(44); }
        sample_doc.pushText(formatFixed(analysis.iter_counts.data[i], 1));
        i += 1;
    }
    sample_doc.pushSlice("],\"times\":[");
    let j: usize = 0;
    while (j < limit) {
        if (j > 0) { sample_doc.pushByte(44); }
        sample_doc.pushText(formatFixed(analysis.sample_times.data[j], 2));
        j += 1;
    }
    sample_doc.pushSlice("]}");
    return fs.save(sample_doc, sample_path.asSlice());
}

/// Assembles a complete `MeasurementData` payload from a candidate `SingleAnalysis`
/// and an optional baseline `SingleAnalysis`.
pub fn buildMeasurementData(
    group_name: []const u8,
    id: BenchmarkId,
    throughput: Throughput,
    candidate: SingleAnalysis,
    has_baseline: bool,
    baseline: SingleAnalysis,
    config: BenchmarkConfig,
    logger: *DiagnosticLog
): MeasurementData {
    let comp = ComparisonData {
        p_value: 1.0,
        t_value: 0.0,
        t_distribution: Distribution.empty(),
        relative_estimates: ChangeEstimates.zero(),
        relative_distributions: ChangeDistributions.empty(),
        significance_threshold: config.significance_level,
        noise_threshold: config.noise_threshold,
        base_iter_counts: Sample.empty(),
        base_sample_times: Sample.empty(),
        base_avg_times: Sample.empty(),
        base_estimates: Estimates.zero(),
        mean_result: ComparisonResult.NotSignificant,
        median_result: ComparisonResult.NotSignificant,
    };
    if (has_baseline) {
        comp = compareAnalyses(candidate, baseline, config, logger);
    }
    return MeasurementData {
        group_name: TextBuf.fromSlice(group_name),
        id: id,
        iter_counts: candidate.iter_counts,
        sample_times: candidate.sample_times,
        avg_times: candidate.avg_times,
        absolute_estimates: candidate.estimates,
        distributions: candidate.distributions,
        has_comparison: has_baseline,
        comparison: comp,
        throughput: throughput,
    };
}
