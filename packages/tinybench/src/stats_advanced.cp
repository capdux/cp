// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Advanced statistical analysis: Tukey outlier classification, Kernel Density Estimation (KDE),
// Mixed two-sample bootstrap, Bivariate OLS regression & bootstrap, and hypothesis tests
// (TTest, Wilcoxon, MannWhitney).
// Mirrors `criterion/src/stats/univariate/{outliers/tukey.rs, kde/kernel.rs, kde/mod.rs, mixed.rs}`,
// `criterion/src/stats/bivariate/{mod.rs, regression.rs, resamples.rs, bootstrap.rs}`,
// and `criterion/src/kde.rs`.

import {
    MAX_SAMPLE_CAP, MAX_DIST_CAP, PI, SQRT_2PI,
    mathAbs, mathMin, mathMax, mathSqrt, mathExp, mathPow, normalCdf, sortF64Asc,
    XorShiftRng, Sample, Distribution, Percentiles, StatTuple2,
} from "./stats_core.cp";

const FEATURE_STD: bool = true;
const FEATURE_RAYON: bool = true;

/// Maximum number of KDE evaluation points returned by `sweep`.
pub const MAX_KDE_POINTS: usize = 512;

// ============================================================================
// `stats/univariate/outliers/tukey.rs` — Tukey's outlier classification
// ============================================================================

/// Classification label assigned to each data point by Tukey's fence test.
/// Mirrors `criterion::stats::univariate::outliers::tukey::Label`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum OutlierLabel {
    /// Strictly above the upper outer fence (`Q3 + 3.0 * IQR`).
    HighSevere,
    /// Between the upper inner fence (`Q3 + 1.5 * IQR`) and upper outer fence.
    HighMild,
    /// Within the inner fences (`[Q1 - 1.5 * IQR, Q3 + 1.5 * IQR]`).
    NotAnOutlier,
    /// Between the lower outer fence and lower inner fence (`Q1 - 1.5 * IQR`).
    LowMild,
    /// Strictly below the lower outer fence (`Q1 - 3.0 * IQR`).
    LowSevere,

    /// Returns true if this label represents any outlier (mild or severe).
    pub fn isOutlier(): bool {
        match (_) {
            OutlierLabel.NotAnOutlier => return false,
            _ => return true,
        }
    }

    /// Returns true if this label represents a severe outlier.
    pub fn isSevere(): bool {
        match (_) {
            OutlierLabel.HighSevere => return true,
            OutlierLabel.LowSevere => return true,
            _ => return false,
        }
    }
}

/// The four Tukey fences `(low_severe, low_mild, high_mild, high_severe)`.
@[Copy, Clone, PartialEq, Debug]
pub struct TukeyFences {
    pub low_severe: f64;
    pub low_mild: f64;
    pub high_mild: f64;
    pub high_severe: f64;
}

/// Counts of observations in each Tukey outlier category.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct OutlierCounts {
    pub low_severe: usize;
    pub low_mild: usize;
    pub high_mild: usize;
    pub high_severe: usize;

    /// Returns total number of outliers (mild + severe).
    pub fn total(): usize {
        return _.low_severe + _.low_mild + _.high_mild + _.high_severe;
    }
}

/// A sample paired with Tukey outlier labels and fences.
/// Mirrors `criterion::stats::univariate::outliers::tukey::LabeledSample`.
@[Copy, Clone, PartialEq, Debug]
pub struct LabeledSample {
    pub sample: Sample;
    pub labels: [512]OutlierLabel;
    pub fences: TukeyFences;
    pub counts: OutlierCounts;

    /// Returns the number of observations in the labeled sample.
    pub fn len(): usize {
        return _.sample.len;
    }

    /// Returns the counts of `(low_severe, low_mild, high_mild, high_severe)` outliers.
    /// Mirrors `LabeledSample::count`.
    pub fn count(): OutlierCounts {
        return _.counts;
    }

    /// Returns the percentage of observations classified as outliers (`0.0..100.0`).
    pub fn outlierPercentage(): f64 {
        if (_.sample.len == 0) { return 0.0; }
        return (_.counts.total() as f64) * 100.0 / (_.sample.len as f64);
    }

    /// Returns a `Sample` containing only the non-outlier observations.
    pub fn nonOutliers(): Sample {
        let out = Sample.empty();
        let i: usize = 0;
        while (i < _.sample.len) {
            if (!_.labels[i].isOutlier()) {
                out.push(_.sample.data[i]);
            }
            i += 1;
        }
        return out;
    }
}

/// Computes Tukey's four fences `(Q1 - 3*IQR, Q1 - 1.5*IQR, Q3 + 1.5*IQR, Q3 + 3*IQR)`.
/// Mirrors `criterion::stats::univariate::outliers::tukey::fences`.
pub fn tukeyFences(sample: Sample): TukeyFences {
    const q = sample.percentiles().quartiles();
    const iqr = q.q3 - q.q1;
    return TukeyFences {
        low_severe: q.q1 - 3.0 * iqr,
        low_mild: q.q1 - 1.5 * iqr,
        high_mild: q.q3 + 1.5 * iqr,
        high_severe: q.q3 + 3.0 * iqr,
    };
}

/// Classifies every observation in `sample` using Tukey's fences.
/// Mirrors `criterion::stats::univariate::outliers::tukey::classify`.
pub fn tukeyClassify(sample: Sample): LabeledSample {
    const f = tukeyFences(sample);
    let labels: [512]OutlierLabel = [OutlierLabel.NotAnOutlier; 512];
    let counts = OutlierCounts { low_severe: 0, low_mild: 0, high_mild: 0, high_severe: 0 };
    let i: usize = 0;
    while (i < sample.len) {
        const x = sample.data[i];
        if (x < f.low_severe) {
            labels[i] = OutlierLabel.LowSevere;
            counts.low_severe += 1;
        } else if (x > f.high_severe) {
            labels[i] = OutlierLabel.HighSevere;
            counts.high_severe += 1;
        } else if (x < f.low_mild) {
            labels[i] = OutlierLabel.LowMild;
            counts.low_mild += 1;
        } else if (x > f.high_mild) {
            labels[i] = OutlierLabel.HighMild;
            counts.high_mild += 1;
        } else {
            labels[i] = OutlierLabel.NotAnOutlier;
        }
        i += 1;
    }
    return LabeledSample {
        sample: sample,
        labels: labels,
        fences: f,
        counts: counts,
    };
}

// ============================================================================
// `stats/univariate/kde/kernel.rs` — `pub trait Kernel` & `Gaussian`
// ============================================================================

/// Smoothing kernel trait for Kernel Density Estimation.
/// Mirrors `criterion::stats::univariate::kde::kernel::Kernel`.
pub trait Kernel {
    /// Evaluates the kernel function `K(x)` at `x`.
    fn evaluate(x: f64): f64;
}

/// Standard Gaussian kernel `K(x) = exp(-x^2 / 2) / sqrt(2 * pi)`.
/// Mirrors `criterion::stats::univariate::kde::kernel::Gaussian`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Gaussian {
    pub tag: u8 = 0;

    /// Constructs a `Gaussian` kernel instance.
    pub static fn create(): Gaussian {
        return Gaussian { tag: 0 };
    }
}

impl Kernel for Gaussian {
    fn evaluate(x: f64): f64 {
        return mathExp(-0.5 * x * x) / SQRT_2PI;
    }
}

/// Epanechnikov parabolic kernel `K(x) = 0.75 * (1 - x^2)` for `|x| <= 1`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Epanechnikov {
    pub tag: u8 = 1;

    /// Constructs an `Epanechnikov` kernel instance.
    pub static fn create(): Epanechnikov {
        return Epanechnikov { tag: 1 };
    }
}

impl Kernel for Epanechnikov {
    fn evaluate(x: f64): f64 {
        if (mathAbs(x) > 1.0) { return 0.0; }
        return 0.75 * (1.0 - x * x);
    }
}

// ============================================================================
// Migrated Rust `macro_rules!` #6: `stats/univariate/kde/kernel.rs` `test!`
// ============================================================================

/// Verification harness migrated from `macro_rules! test!` in
/// `criterion/src/stats/univariate/kde/kernel.rs`.
/// Verifies symmetry `K(-x) == K(x)` and approximate unit integral of the Gaussian kernel.
pub fn macroKernelTest(): bool {
    const g = Gaussian.create();
    const sym_ok = mathAbs(g.evaluate(1.5) - g.evaluate(-1.5)) < 1.0e-12;
    // Numerical integration over [-6, 6] with 240 steps
    const steps: usize = 240;
    const dx: f64 = 12.0 / (steps as f64);
    let area: f64 = 0.0;
    let i: usize = 0;
    while (i < steps) {
        const x = -6.0 + ((i as f64) + 0.5) * dx;
        area += g.evaluate(x) * dx;
        i += 1;
    }
    return sym_ok && mathAbs(area - 1.0) < 0.01;
}

// ============================================================================
// `stats/univariate/kde/mod.rs` & `kde.rs` — Kernel Density Estimation
// ============================================================================

/// Bandwidth selection strategy for KDE.
/// Mirrors `criterion::stats::univariate::kde::Bandwidth`.
@[Copy, Clone, PartialEq, Debug]
pub enum Bandwidth {
    /// Silverman's rule of thumb: `h = (4 / (3n))^(1/5) * sigma`.
    Silverman,
    /// Explicit user-supplied bandwidth value.
    Manual,
}

/// Pair of `(xs, ys)` vectors produced by sweeping a KDE over a grid.
@[Copy, Clone, PartialEq, Debug]
pub struct KdeSweep {
    pub xs: [512]f64;
    pub ys: [512]f64;
    pub len: usize = 0;
    pub max_y: f64 = 0.0;

    /// Creates an empty `KdeSweep`.
    pub static fn empty(): KdeSweep {
        const zero: [512]f64 = [0.0; 512];
        return KdeSweep { xs: zero, ys: zero, len: 0, max_y: 0.0 };
    }
}

/// Kernel Density Estimator using a Gaussian kernel.
/// Mirrors `criterion::stats::univariate::kde::Kde`.
@[Copy, Clone, PartialEq, Debug]
pub struct Kde {
    pub sample: Sample;
    pub bandwidth: f64;
    pub kernel: Gaussian;

    /// Computes Silverman's rule-of-thumb bandwidth for `sample`.
    pub static fn silvermanBandwidth(sample: Sample): f64 {
        if (sample.len <= 1) { return 1.0; }
        const n = sample.len as f64;
        const m = sample.mean();
        const sigma = sample.stdDev(m);
        const iqr_sigma = sample.percentiles().iqr() / 1.34;
        let s = sigma;
        if (iqr_sigma > 0.0 && iqr_sigma < s) {
            s = iqr_sigma;
        }
        if (s <= 0.0) {
            return 1.0;
        }
        return mathPow(4.0 / (3.0 * n), 0.2) * s;
    }

    /// Creates a new `Kde` for `sample` with the chosen `Bandwidth` rule.
    /// Mirrors `Kde::new`.
    pub static fn create(sample: Sample, bw_mode: Bandwidth, manual_bw: f64): Kde {
        let bw = manual_bw;
        match (bw_mode) {
            Bandwidth.Silverman => { bw = Kde.silvermanBandwidth(sample); }
            Bandwidth.Manual => {
                if (bw <= 0.0) { bw = 1.0; }
            }
        }
        return Kde {
            sample: sample,
            bandwidth: bw,
            kernel: Gaussian.create(),
        };
    }

    /// Estimates the probability density at a single point `x`.
    /// Mirrors `Kde::estimate`.
    pub fn estimate(x: f64): f64 {
        if (_.sample.len == 0) { return 0.0; }
        const inv_h = 1.0 / _.bandwidth;
        let sum: f64 = 0.0;
        let i: usize = 0;
        while (i < _.sample.len) {
            sum += _.kernel.evaluate((x - _.sample.data[i]) * inv_h);
            i += 1;
        }
        return sum * inv_h / (_.sample.len as f64);
    }

    /// Evaluates the KDE across `n` linearly spaced points covering `[start, end]`.
    pub fn mapRange(start: f64, end_val: f64, n: usize): KdeSweep {
        let sweep = KdeSweep.empty();
        let count = n;
        if (count > MAX_KDE_POINTS) { count = MAX_KDE_POINTS; }
        if (count == 0) { return sweep; }
        const step = if (count > 1) { (end_val - start) / ((count - 1) as f64) } else { 0.0 };
        let max_y: f64 = 0.0;
        let i: usize = 0;
        while (i < count) {
            const x = start + (i as f64) * step;
            const y = _.estimate(x);
            sweep.xs[i] = x;
            sweep.ys[i] = y;
            if (y > max_y) { max_y = y; }
            i += 1;
        }
        sweep.len = count;
        sweep.max_y = max_y;
        return sweep;
    }
}

/// Sweeps a Gaussian KDE over `sample` with `npoints` grid points and optional
/// `(min_x, max_x)` range override. Mirrors `criterion::kde::sweep`.
pub fn kdeSweep(sample: Sample, npoints: usize, has_range: bool, range_min: f64, range_max: f64): KdeSweep {
    const kde = Kde.create(sample, Bandwidth.Silverman, 0.0);
    let lo = sample.min();
    let hi = sample.max();
    if (has_range) {
        lo = mathMin(lo, range_min);
        hi = mathMax(hi, range_max);
    }
    const pad = 3.0 * kde.bandwidth;
    return kde.mapRange(lo - pad, hi + pad, npoints);
}

/// Sweeps a KDE and also evaluates the density at a single target `point_to_estimate`.
/// Mirrors `criterion::kde::sweep_and_estimate`.
@[Copy, Clone, PartialEq, Debug]
pub struct KdeSweepAndEstimate {
    pub sweep: KdeSweep;
    pub point_density: f64;
}

/// Computes both the full KDE sweep and the density at `point_to_estimate`.
pub fn kdeSweepAndEstimate(sample: Sample, npoints: usize, point_to_estimate: f64): KdeSweepAndEstimate {
    const kde = Kde.create(sample, Bandwidth.Silverman, 0.0);
    const pad = 3.0 * kde.bandwidth;
    const sweep = kde.mapRange(sample.min() - pad, sample.max() + pad, npoints);
    const density = kde.estimate(point_to_estimate);
    return KdeSweepAndEstimate {
        sweep: sweep,
        point_density: density,
    };
}

// ============================================================================
// Migrated Rust `macro_rules!` #7: `stats/univariate/kde/mod.rs` `test!`
// ============================================================================

/// Verification harness migrated from `macro_rules! test!` in
/// `criterion/src/stats/univariate/kde/mod.rs`.
/// Verifies that the swept KDE integrates to approximately 1.0 and is non-negative.
pub fn macroKdeTest(sample: Sample): bool {
    if (sample.len < 2) { return false; }
    const sweep = kdeSweep(sample, 128, false, 0.0, 0.0);
    if (sweep.len < 2) { return false; }
    const dx = sweep.xs[1] - sweep.xs[0];
    let area: f64 = 0.0;
    let i: usize = 0;
    while (i < sweep.len) {
        if (sweep.ys[i] < 0.0) { return false; }
        area += sweep.ys[i] * dx;
        i += 1;
    }
    return area > 0.85 && area < 1.15;
}

// ============================================================================
// `stats/univariate/mixed.rs` — Mixed two-sample bootstrap
// ============================================================================

/// Result of a two-sample mixed bootstrap test (t-statistic distribution).
@[Copy, Clone, PartialEq, Debug]
pub struct MixedBootstrapResult {
    pub t_distribution: Distribution;
    pub observed_t: f64;
    pub p_value: f64;
}

/// Performs Criterion's mixed two-sample permutation/bootstrap t-test comparing
/// `sample_a` (new) against `sample_b` (base).
/// Mirrors `criterion::stats::univariate::mixed::bootstrap`.
@cfg(FEATURE_RAYON)
pub fn mixedBootstrapT(sample_a: Sample, sample_b: Sample, nresamples: usize): MixedBootstrapResult {
    let count = nresamples;
    if (count > MAX_DIST_CAP) { count = MAX_DIST_CAP; }
    const observed_t = sample_a.tScore(sample_b);
    let dist = Distribution.empty();
    if (sample_a.len == 0 || sample_b.len == 0) {
        return MixedBootstrapResult {
            t_distribution: dist,
            observed_t: observed_t,
            p_value: 1.0,
        };
    }

    // Pool both samples (up to MAX_SAMPLE_CAP)
    let pooled: [512]f64 = [0.0; 512];
    let total_len: usize = 0;
    let i: usize = 0;
    while (i < sample_a.len && total_len < MAX_SAMPLE_CAP) {
        pooled[total_len] = sample_a.data[i];
        total_len += 1;
        i += 1;
    }
    let j: usize = 0;
    while (j < sample_b.len && total_len < MAX_SAMPLE_CAP) {
        pooled[total_len] = sample_b.data[j];
        total_len += 1;
        j += 1;
    }

    let rng = XorShiftRng.newRng();
    let r: usize = 0;
    while (r < count) {
        let ra = Sample.empty();
        let rb = Sample.empty();
        let k: usize = 0;
        while (k < sample_a.len) {
            ra.push(pooled[rng.genRange(total_len)]);
            k += 1;
        }
        let m: usize = 0;
        while (m < sample_b.len) {
            rb.push(pooled[rng.genRange(total_len)]);
            m += 1;
        }
        dist.push(ra.tScore(rb));
        r += 1;
    }

    // Two-tailed p-value
    let extreme: usize = 0;
    const abs_obs = mathAbs(observed_t);
    let idx: usize = 0;
    while (idx < dist.len) {
        if (mathAbs(dist.data[idx]) >= abs_obs) {
            extreme += 1;
        }
        idx += 1;
    }
    const p_val = if (dist.len > 0) { (extreme as f64) / (dist.len as f64) } else { 1.0 };
    return MixedBootstrapResult {
        t_distribution: dist,
        observed_t: observed_t,
        p_value: p_val,
    };
}

// ============================================================================
// `stats/bivariate/{mod.rs, regression.rs, resamples.rs, bootstrap.rs}`
// ============================================================================

/// Bivariate paired dataset `(xs, ys)` used for OLS slope regression of iteration count vs time.
/// Mirrors `criterion::stats::bivariate::Data`.
@[Copy, Clone, PartialEq, Debug]
pub struct BivariateData {
    pub xs: [512]f64;
    pub ys: [512]f64;
    pub len: usize = 0;

    /// Creates an empty `BivariateData`.
    pub static fn empty(): BivariateData {
        const zero: [512]f64 = [0.0; 512];
        return BivariateData { xs: zero, ys: zero, len: 0 };
    }

    /// Creates `BivariateData` from parallel `xs` and `ys` slices.
    pub static fn fromSlices(xs: []const f64, ys: []const f64): BivariateData {
        let d = BivariateData.empty();
        let n = xs.len;
        if (ys.len < n) { n = ys.len; }
        if (n > MAX_SAMPLE_CAP) { n = MAX_SAMPLE_CAP; }
        let i: usize = 0;
        while (i < n) {
            d.xs[i] = xs[i];
            d.ys[i] = ys[i];
            i += 1;
        }
        d.len = n;
        return d;
    }

    /// Appends an `(x, y)` pair.
    pub fn push(*_, x: f64, y: f64) {
        if (_.len < MAX_SAMPLE_CAP) {
            _.xs[_.len] = x;
            _.ys[_.len] = y;
            _.len += 1;
        }
    }

    /// Returns the `x` values as a `Sample`.
    pub fn xSample(): Sample {
        return Sample { data: _.xs, len: _.len };
    }

    /// Returns the `y` values as a `Sample`.
    pub fn ySample(): Sample {
        return Sample { data: _.ys, len: _.len };
    }
}

/// Ordinary Least Squares (OLS) regression through the origin (`y = slope * x`).
/// Mirrors `criterion::stats::bivariate::regression::Slope`.
@[Copy, Clone, PartialEq, Debug]
pub struct Slope {
    pub value: f64;

    /// Fits `y = slope * x` through the origin via `sum(x*y) / sum(x*x)`.
    /// Mirrors `Slope::fit`.
    pub static fn fit(data: BivariateData): Slope {
        let xy: f64 = 0.0;
        let x2: f64 = 0.0;
        let i: usize = 0;
        while (i < data.len) {
            xy += data.xs[i] * data.ys[i];
            x2 += data.xs[i] * data.xs[i];
            i += 1;
        }
        if (x2 == 0.0) {
            return Slope { value: 0.0 };
        }
        return Slope { value: xy / x2 };
    }

    /// Computes the coefficient of determination `R^2` of this slope fit on `data`.
    /// Mirrors `Slope::r_squared`.
    pub fn rSquared(data: BivariateData): f64 {
        if (data.len == 0) { return 0.0; }
        const y_mean = data.ySample().mean();
        let ss_res: f64 = 0.0;
        let ss_tot: f64 = 0.0;
        let i: usize = 0;
        while (i < data.len) {
            const pred = _.value * data.xs[i];
            const err = data.ys[i] - pred;
            ss_res += err * err;
            const dev = data.ys[i] - y_mean;
            ss_tot += dev * dev;
            i += 1;
        }
        if (ss_tot == 0.0) { return 1.0; }
        return 1.0 - (ss_res / ss_tot);
    }
}

/// Bivariate bootstrap resampler mirroring `criterion::stats::bivariate::Resamples`.
@[Copy, Clone, PartialEq, Debug]
pub struct BivariateResamples {
    pub rng: XorShiftRng;
    pub data: BivariateData;

    /// Creates a new `BivariateResamples` generator.
    pub static fn create(data: BivariateData): BivariateResamples {
        return BivariateResamples {
            rng: XorShiftRng.newRng(),
            data: data,
        };
    }

    /// Draws the next resampled `BivariateData` with replacement.
    pub fn next(*_): BivariateData {
        let out = BivariateData.empty();
        const n = _.data.len;
        let i: usize = 0;
        while (i < n) {
            const idx = _.rng.genRange(n);
            out.xs[i] = _.data.xs[idx];
            out.ys[i] = _.data.ys[idx];
            i += 1;
        }
        out.len = n;
        return out;
    }
}

/// Bootstraps the OLS `Slope` over `nresamples` bivariate resamples.
/// Mirrors `BivariateData::bootstrap`.
@cfg(FEATURE_RAYON)
pub fn bivariateBootstrapSlope(data: BivariateData, nresamples: usize): Distribution {
    let count = nresamples;
    if (count > MAX_DIST_CAP) { count = MAX_DIST_CAP; }
    let dist = Distribution.empty();
    if (data.len == 0) { return dist; }
    let resampler = BivariateResamples.create(data);
    let i: usize = 0;
    while (i < count) {
        const rs = resampler.next();
        const slope = Slope.fit(rs);
        dist.push(slope.value);
        i += 1;
    }
    return dist;
}

// ============================================================================
// Migrated Rust `macro_rules!` #8: `stats/bivariate/bootstrap.rs` `test!`
// ============================================================================

/// Verification harness migrated from `macro_rules! test!` in
/// `criterion/src/stats/bivariate/bootstrap.rs`.
pub fn macroBivariateBootstrapTest(data: BivariateData, nresamples: usize): bool {
    if (data.len < 2) { return false; }
    const dist = bivariateBootstrapSlope(data, nresamples);
    const ci = dist.confidenceInterval(0.95);
    return dist.len > 0 && ci.lower <= ci.upper;
}

// ============================================================================
// Classical Non-Parametric & Parametric Hypothesis Tests:
// `TTest`, `Wilcoxon`, `MannWhitney`
// ============================================================================

/// Result of Welch's two-sample Student t-test.
@[Copy, Clone, PartialEq, Debug]
pub struct TTestResult {
    pub t_statistic: f64;
    pub degrees_of_freedom: f64;
    pub p_value: f64;
    pub significant: bool;
}

/// Welch's two-sample t-test engine.
pub struct TTest {
    pub significance_level: f64 = 0.05;

    /// Creates a `TTest` with the given significance level (default `0.05`).
    pub static fn create(alpha: f64): TTest {
        return TTest { significance_level: alpha };
    }

    /// Runs Welch's two-sample t-test comparing `a` and `b`.
    pub fn evaluate(a: Sample, b: Sample): TTestResult {
        if (a.len <= 1 || b.len <= 1) {
            return TTestResult {
                t_statistic: 0.0,
                degrees_of_freedom: 0.0,
                p_value: 1.0,
                significant: false,
            };
        }
        const ma = a.mean();
        const mb = b.mean();
        const va = a.variance(ma);
        const vb = b.variance(mb);
        const na = a.len as f64;
        const nb = b.len as f64;
        const se_a = va / na;
        const se_b = vb / nb;
        const se_sum = se_a + se_b;
        if (se_sum <= 0.0) {
            return TTestResult {
                t_statistic: 0.0,
                degrees_of_freedom: na + nb - 2.0,
                p_value: 1.0,
                significant: false,
            };
        }
        const t = (ma - mb) / mathSqrt(se_sum);
        // Welch-Satterthwaite degrees of freedom
        const df_num = se_sum * se_sum;
        const df_den = (se_a * se_a) / (na - 1.0) + (se_b * se_b) / (nb - 1.0);
        const df = if (df_den > 0.0) { df_num / df_den } else { na + nb - 2.0 };
        // Two-tailed normal approximation for large df
        const p = 2.0 * (1.0 - normalCdf(mathAbs(t)));
        return TTestResult {
            t_statistic: t,
            degrees_of_freedom: df,
            p_value: p,
            significant: p < _.significance_level,
        };
    }
}

/// Result of a Wilcoxon signed-rank test on paired samples.
@[Copy, Clone, PartialEq, Debug]
pub struct WilcoxonResult {
    pub w_statistic: f64;
    pub z_score: f64;
    pub p_value: f64;
    pub significant: bool;
}

/// Wilcoxon signed-rank test for paired benchmark samples.
pub struct Wilcoxon {
    pub significance_level: f64 = 0.05;

    /// Creates a `Wilcoxon` test with the given significance level.
    pub static fn create(alpha: f64): Wilcoxon {
        return Wilcoxon { significance_level: alpha };
    }

    /// Evaluates the Wilcoxon signed-rank test on paired samples `a` and `b`.
    pub fn evaluate(a: Sample, b: Sample): WilcoxonResult {
        let n = a.len;
        if (b.len < n) { n = b.len; }
        if (n < 2) {
            return WilcoxonResult { w_statistic: 0.0, z_score: 0.0, p_value: 1.0, significant: false };
        }
        let abs_diffs: [512]f64 = [0.0; 512];
        let signs: [512]i8 = [0; 512];
        let count: usize = 0;
        let i: usize = 0;
        while (i < n) {
            const diff = a.data[i] - b.data[i];
            if (diff != 0.0) {
                abs_diffs[count] = mathAbs(diff);
                signs[count] = if (diff > 0.0) { 1 } else { -1 };
                count += 1;
            }
            i += 1;
        }
        if (count == 0) {
            return WilcoxonResult { w_statistic: 0.0, z_score: 0.0, p_value: 1.0, significant: false };
        }
        // Compute signed rank sum W+
        let w_pos: f64 = 0.0;
        let w_neg: f64 = 0.0;
        let j: usize = 0;
        while (j < count) {
            let less: usize = 0;
            let eq: usize = 0;
            let k: usize = 0;
            while (k < count) {
                if (abs_diffs[k] < abs_diffs[j]) { less += 1; }
                else if (abs_diffs[k] == abs_diffs[j]) { eq += 1; }
                k += 1;
            }
            const avg_rank = (less as f64) + 0.5 * ((eq + 1) as f64);
            if (signs[j] > 0) { w_pos += avg_rank; } else { w_neg += avg_rank; }
            j += 1;
        }
        const w = mathMin(w_pos, w_neg);
        const nf = count as f64;
        const mean_w = nf * (nf + 1.0) / 4.0;
        const sd_w = mathSqrt(nf * (nf + 1.0) * (2.0 * nf + 1.0) / 24.0);
        const z = if (sd_w > 0.0) { (w - mean_w) / sd_w } else { 0.0 };
        const p = 2.0 * (1.0 - normalCdf(mathAbs(z)));
        return WilcoxonResult {
            w_statistic: w,
            z_score: z,
            p_value: p,
            significant: p < _.significance_level,
        };
    }
}

/// Result of a Mann-Whitney U test comparing two independent samples.
@[Copy, Clone, PartialEq, Debug]
pub struct MannWhitneyResult {
    pub u_statistic: f64;
    pub z_score: f64;
    pub p_value: f64;
    pub significant: bool;
}

/// Mann-Whitney U non-parametric rank-sum test for two independent samples.
pub struct MannWhitney {
    pub significance_level: f64 = 0.05;

    /// Creates a `MannWhitney` test with the given significance level.
    pub static fn create(alpha: f64): MannWhitney {
        return MannWhitney { significance_level: alpha };
    }

    /// Evaluates the Mann-Whitney U test comparing `a` and `b`.
    pub fn evaluate(a: Sample, b: Sample): MannWhitneyResult {
        if (a.len == 0 || b.len == 0) {
            return MannWhitneyResult { u_statistic: 0.0, z_score: 0.0, p_value: 1.0, significant: false };
        }
        let u_a: f64 = 0.0;
        let i: usize = 0;
        while (i < a.len) {
            let j: usize = 0;
            while (j < b.len) {
                if (a.data[i] > b.data[j]) {
                    u_a += 1.0;
                } else if (a.data[i] == b.data[j]) {
                    u_a += 0.5;
                }
                j += 1;
            }
            i += 1;
        }
        const na = a.len as f64;
        const nb = b.len as f64;
        const u_b = na * nb - u_a;
        const u = mathMin(u_a, u_b);
        const mean_u = (na * nb) / 2.0;
        const sd_u = mathSqrt((na * nb * (na + nb + 1.0)) / 12.0);
        const z = if (sd_u > 0.0) { (u - mean_u) / sd_u } else { 0.0 };
        const p = 2.0 * (1.0 - normalCdf(mathAbs(z)));
        return MannWhitneyResult {
            u_statistic: u,
            z_score: z,
            p_value: p,
            significant: p < _.significance_level,
        };
    }
}
