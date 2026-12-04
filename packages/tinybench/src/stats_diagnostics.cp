// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Extended statistical diagnostics, distribution normality tests, sample autocorrelation
// drift detection, power/sample-size analysis, multi-benchmark comparison matrix,
// and Criterion statistical self-verification helpers.
// Mirrors `criterion/src/stats/test.rs` and statistical diagnostics across `criterion::stats`.

import { TextBuf, LargeBuf } from "./error.cp";
import { formatFixed, time, change } from "./format.cp";
import {
    MAX_SAMPLE_CAP, mathAbs, mathMin, mathMax, mathSqrt, mathExp, mathLn, normalCdf,
    Sample, Distribution, Percentiles, XorShiftRng,
} from "./stats_core.cp";
import {
    LabeledSample, tukeyClassify, BivariateData, Slope, TTest, Wilcoxon, MannWhitney,
    macroKernelTest, macroKdeTest, macroBivariateBootstrapTest,
} from "./stats_advanced.cp";
import { macroUnivariateBootstrapTest } from "./stats_core.cp";
import { Estimate, Estimates } from "./estimate.cp";

const FEATURE_STD: bool = true;

// ============================================================================
// Higher-order moments & normality diagnostics (Skewness, Kurtosis, Jarque-Bera)
// ============================================================================

/// Higher-order distribution shape metrics for a benchmark `Sample`.
@[Copy, Clone, PartialEq, Debug]
pub struct DistributionMoments {
    pub count: usize;
    pub mean: f64;
    pub variance: f64;
    pub std_dev: f64;
    pub skewness: f64;
    pub excess_kurtosis: f64;
    pub jarque_bera_stat: f64;
    pub is_approximately_normal: bool;
    pub coefficient_of_variation: f64;

    /// Computes central moments, skewness, excess kurtosis, and Jarque-Bera normality
    /// statistic for `sample`.
    pub static fn compute(sample: Sample): DistributionMoments {
        if (sample.len < 3) {
            return DistributionMoments {
                count: sample.len,
                mean: sample.mean(),
                variance: 0.0,
                std_dev: 0.0,
                skewness: 0.0,
                excess_kurtosis: 0.0,
                jarque_bera_stat: 0.0,
                is_approximately_normal: true,
                coefficient_of_variation: 0.0,
            };
        }
        const n = sample.len as f64;
        const m = sample.mean();
        const v = sample.variance(m);
        const sd = mathSqrt(v);
        if (sd <= 0.0) {
            return DistributionMoments {
                count: sample.len,
                mean: m,
                variance: 0.0,
                std_dev: 0.0,
                skewness: 0.0,
                excess_kurtosis: 0.0,
                jarque_bera_stat: 0.0,
                is_approximately_normal: true,
                coefficient_of_variation: 0.0,
            };
        }
        let m3: f64 = 0.0;
        let m4: f64 = 0.0;
        let i: usize = 0;
        while (i < sample.len) {
            const z = (sample.data[i] - m) / sd;
            const z2 = z * z;
            m3 += z2 * z;
            m4 += z2 * z2;
            i += 1;
        }
        const skew = m3 / n;
        const kurt = (m4 / n) - 3.0;
        // Jarque-Bera statistic: JB = (n / 6) * (S^2 + (K^2 / 4))
        // Chi-squared(df=2) critical value at alpha=0.05 is 5.9915
        const jb = (n / 6.0) * (skew * skew + (kurt * kurt) * 0.25);
        const cv = if (m != 0.0) { sd / mathAbs(m) } else { 0.0 };
        return DistributionMoments {
            count: sample.len,
            mean: m,
            variance: v,
            std_dev: sd,
            skewness: skew,
            excess_kurtosis: kurt,
            jarque_bera_stat: jb,
            is_approximately_normal: jb < 5.9915,
            coefficient_of_variation: cv,
        };
    }
}

// ============================================================================
// Sample autocorrelation & thermal/frequency drift diagnostics
// ============================================================================

/// Result of lag-1 autocorrelation and linear trend drift analysis across sample order.
@[Copy, Clone, PartialEq, Debug]
pub struct DriftDiagnostics {
    pub lag1_autocorrelation: f64;
    pub trend_slope_per_sample: f64;
    pub trend_r_squared: f64;
    pub drift_detected: bool;
    pub autocorrelation_warning: bool;

    /// Analyzes sequential sample measurements for thermal throttling, GC pauses,
    /// or CPU frequency scaling drift.
    pub static fn analyze(sample: Sample): DriftDiagnostics {
        if (sample.len < 4) {
            return DriftDiagnostics {
                lag1_autocorrelation: 0.0,
                trend_slope_per_sample: 0.0,
                trend_r_squared: 0.0,
                drift_detected: false,
                autocorrelation_warning: false,
            };
        }
        const m = sample.mean();
        let num: f64 = 0.0;
        let den: f64 = 0.0;
        let i: usize = 0;
        while (i < sample.len) {
            const d = sample.data[i] - m;
            den += d * d;
            if (i + 1 < sample.len) {
                num += d * (sample.data[i + 1] - m);
            }
            i += 1;
        }
        const r1 = if (den > 0.0) { num / den } else { 0.0 };

        // Linear regression of sample value against sample index (0..n-1)
        const n = sample.len as f64;
        const x_mean = (n - 1.0) * 0.5;
        let sxy: f64 = 0.0;
        let sxx: f64 = 0.0;
        let j: usize = 0;
        while (j < sample.len) {
            const dx = (j as f64) - x_mean;
            const dy = sample.data[j] - m;
            sxy += dx * dy;
            sxx += dx * dx;
            j += 1;
        }
        const slope = if (sxx > 0.0) { sxy / sxx } else { 0.0 };
        let ss_res: f64 = 0.0;
        let k: usize = 0;
        while (k < sample.len) {
            const pred = m + slope * ((k as f64) - x_mean);
            const err = sample.data[k] - pred;
            ss_res += err * err;
            k += 1;
        }
        const r2 = if (den > 0.0) { 1.0 - (ss_res / den) } else { 0.0 };
        // Bartlett 95% threshold for white noise autocorrelation: 1.96 / sqrt(n)
        const ac_thresh = 1.96 / mathSqrt(n);
        return DriftDiagnostics {
            lag1_autocorrelation: r1,
            trend_slope_per_sample: slope,
            trend_r_squared: r2,
            drift_detected: r2 > 0.25,
            autocorrelation_warning: mathAbs(r1) > ac_thresh,
        };
    }
}

// ============================================================================
// Statistical power & minimum sample size estimation
// ============================================================================

/// Result of a statistical power and minimum sample size calculation.
@[Copy, Clone, PartialEq, Debug]
pub struct PowerAnalysis {
    pub effect_size_cohens_d: f64;
    pub estimated_power: f64;
    pub recommended_sample_size: usize;

    /// Computes Cohen's d, achieved power, and recommended per-group sample size
    /// to detect a `min_detectable_pct` relative difference (e.g. `0.02` = 2%)
    /// at 95% confidence and 80% power.
    pub static fn evaluate(baseline: Sample, candidate: Sample, min_detectable_pct: f64): PowerAnalysis {
        if (baseline.len < 2 || candidate.len < 2) {
            return PowerAnalysis {
                effect_size_cohens_d: 0.0,
                estimated_power: 0.0,
                recommended_sample_size: 100,
            };
        }
        const mb = baseline.mean();
        const mc = candidate.mean();
        const vb = baseline.variance(mb);
        const vc = candidate.variance(mc);
        const pooled_sd = mathSqrt(0.5 * (vb + vc));
        if (pooled_sd <= 0.0) {
            return PowerAnalysis {
                effect_size_cohens_d: 0.0,
                estimated_power: 1.0,
                recommended_sample_size: 10,
            };
        }
        const d = mathAbs(mc - mb) / pooled_sd;
        const n_eff = mathMin(baseline.len as f64, candidate.len as f64);
        // Approximate power: Phi(d * sqrt(n/2) - 1.96)
        const z_power = d * mathSqrt(n_eff * 0.5) - 1.96;
        const power = normalCdf(z_power);

        // Recommended sample size for target relative effect `min_detectable_pct * mb`
        const target_delta = mathAbs(min_detectable_pct * mb);
        const target_d = if (target_delta > 0.0) { target_delta / pooled_sd } else { 0.5 };
        // n = 2 * ((z_alpha/2 + z_beta) / d)^2 = 2 * (2.8016 / d)^2
        let rec: usize = 10;
        if (target_d > 0.01) {
            const raw_n = 2.0 * (2.8016 / target_d) * (2.8016 / target_d);
            rec = raw_n as usize;
            if (rec < 10) { rec = 10; }
            if (rec > 10000) { rec = 10000; }
        } else {
            rec = 10000;
        }
        return PowerAnalysis {
            effect_size_cohens_d: d,
            estimated_power: power,
            recommended_sample_size: rec,
        };
    }
}

// ============================================================================
// Outlier impact analysis & trimmed / Winsorized estimators
// ============================================================================

/// Robust location estimators comparing raw mean, trimmed mean, Winsorized mean,
/// and non-outlier mean.
@[Copy, Clone, PartialEq, Debug]
pub struct RobustEstimators {
    pub raw_mean: f64;
    pub trimmed_mean_5pct: f64;
    pub winsorized_mean_5pct: f64;
    pub clean_mean: f64;
    pub outlier_bias_pct: f64;

    /// Computes robust trimmed and Winsorized estimators alongside Tukey clean mean.
    pub static fn compute(sample: Sample): RobustEstimators {
        if (sample.len == 0) {
            return RobustEstimators {
                raw_mean: 0.0,
                trimmed_mean_5pct: 0.0,
                winsorized_mean_5pct: 0.0,
                clean_mean: 0.0,
                outlier_bias_pct: 0.0,
            };
        }
        const raw_m = sample.mean();
        const pct = sample.percentiles();
        const n = pct.len;
        const trim_k = n / 20; // 5% on each tail
        let trim_sum: f64 = 0.0;
        let trim_cnt: usize = 0;
        let i = trim_k;
        while (i + trim_k < n) {
            trim_sum += pct.sorted[i];
            trim_cnt += 1;
            i += 1;
        }
        const trimmed = if (trim_cnt > 0) { trim_sum / (trim_cnt as f64) } else { raw_m };

        // Winsorized mean clamps tails to sorted[trim_k] and sorted[n - 1 - trim_k]
        const lo_val = pct.sorted[trim_k];
        const hi_val = pct.sorted[n - 1 - trim_k];
        let win_sum: f64 = 0.0;
        let j: usize = 0;
        while (j < n) {
            if (j < trim_k) {
                win_sum += lo_val;
            } else if (j >= n - trim_k) {
                win_sum += hi_val;
            } else {
                win_sum += pct.sorted[j];
            }
            j += 1;
        }
        const winsor = win_sum / (n as f64);

        const labeled = tukeyClassify(sample);
        const clean = labeled.nonOutliers();
        const clean_m = if (clean.len > 0) { clean.mean() } else { raw_m };
        const bias = if (clean_m > 0.0) { ((raw_m - clean_m) / clean_m) * 100.0 } else { 0.0 };

        return RobustEstimators {
            raw_mean: raw_m,
            trimmed_mean_5pct: trimmed,
            winsorized_mean_5pct: winsor,
            clean_mean: clean_m,
            outlier_bias_pct: bias,
        };
    }
}

// ============================================================================
// Multi-benchmark comparison table & speedup ranking
// ============================================================================

/// Single row in a multi-benchmark comparison leaderboard.
@[Copy, Clone, PartialEq, Debug]
pub struct BenchRankEntry {
    pub name: TextBuf;
    pub mean_ns: f64;
    pub median_ns: f64;
    pub std_dev_ns: f64;
    pub ops_per_sec: f64;
    pub relative_speedup: f64;

    /// Creates an empty `BenchRankEntry`.
    pub static fn empty(): BenchRankEntry {
        return BenchRankEntry {
            name: TextBuf.empty(),
            mean_ns: 0.0,
            median_ns: 0.0,
            std_dev_ns: 0.0,
            ops_per_sec: 0.0,
            relative_speedup: 1.0,
        };
    }
}

/// Multi-benchmark comparison table ranking up to 16 benchmarks by fastest mean time.
@[Copy, Clone, PartialEq, Debug]
pub struct ComparisonTable {
    pub entries: [16]BenchRankEntry;
    pub len: usize;

    /// Creates an empty `ComparisonTable`.
    pub static fn create(): ComparisonTable {
        const arr: [16]BenchRankEntry = [BenchRankEntry.empty(); 16];
        return ComparisonTable { entries: arr, len: 0 };
    }

    /// Adds a benchmark's `Sample` to the comparison table.
    pub fn addSample(*_, name: []const u8, sample: Sample) {
        if (_.len >= 16) { return; }
        const m = sample.mean();
        const med = sample.percentiles().median();
        const sd = sample.stdDev(m);
        const ops = if (m > 0.0) { 1000000000.0 / m } else { 0.0 };
        _.entries[_.len] = BenchRankEntry {
            name: TextBuf.fromSlice(name),
            mean_ns: m,
            median_ns: med,
            std_dev_ns: sd,
            ops_per_sec: ops,
            relative_speedup: 1.0,
        };
        _.len += 1;
    }

    /// Sorts entries ascending by `mean_ns` and computes `relative_speedup` vs the slowest entry.
    pub fn finalize(*_) {
        if (_.len <= 1) { return; }
        let i: usize = 1;
        while (i < _.len) {
            const key = _.entries[i];
            let j = i;
            while (j > 0 && _.entries[j - 1].mean_ns > key.mean_ns) {
                _.entries[j] = _.entries[j - 1];
                j -= 1;
            }
            _.entries[j] = key;
            i += 1;
        }
        const slowest = _.entries[_.len - 1].mean_ns;
        let k: usize = 0;
        while (k < _.len) {
            if (_.entries[k].mean_ns > 0.0 && slowest > 0.0) {
                _.entries[k].relative_speedup = slowest / _.entries[k].mean_ns;
            } else {
                _.entries[k].relative_speedup = 1.0;
            }
            k += 1;
        }
    }

    /// Renders the ranked leaderboard as a formatted Markdown/CLI table.
    pub fn renderMarkdown(): LargeBuf {
        let out = LargeBuf.empty();
        out.pushSlice("| Benchmark | Mean | Median | Ops/sec | Speedup |\n");
        out.pushSlice("|-----------|------|--------|---------|---------|\n");
        let i: usize = 0;
        while (i < _.len && i < 10) {
            out.pushSlice("| ");
            out.pushText(_.entries[i].name);
            out.pushSlice(" | ");
            out.pushText(time(_.entries[i].mean_ns));
            out.pushSlice(" | ");
            out.pushText(time(_.entries[i].median_ns));
            out.pushSlice(" | ");
            out.pushText(formatFixed(_.entries[i].ops_per_sec, 1));
            out.pushSlice(" | ");
            out.pushText(formatFixed(_.entries[i].relative_speedup, 2));
            out.pushSlice("x |\n");
            i += 1;
        }
        return out;
    }
}

/// Fixed-bin frequency histogram computed over a `Sample` for CLI and HTML summaries.
@[Copy, Clone, PartialEq, Debug]
pub struct SampleHistogram {
    pub bin_counts: [16]usize;
    pub bin_count: usize;
    pub min_val: f64;
    pub max_val: f64;
    pub bin_width: f64;
    pub total_count: usize;

    /// Builds a `SampleHistogram` with `nbins` (clamped to `[2, 16]`) over `sample`.
    pub static fn build(sample: Sample, nbins: usize): SampleHistogram {
        let bins: [16]usize = [0; 16];
        let nb = nbins;
        if (nb < 2) { nb = 2; }
        if (nb > 16) { nb = 16; }
        if (sample.len == 0) {
            return SampleHistogram {
                bin_counts: bins,
                bin_count: nb,
                min_val: 0.0,
                max_val: 0.0,
                bin_width: 0.0,
                total_count: 0,
            };
        }
        const lo = sample.min();
        const hi = sample.max();
        const span = hi - lo;
        const width = if (span > 0.0) { span / (nb as f64) } else { 1.0 };
        let i: usize = 0;
        while (i < sample.len) {
            let idx = ((sample.data[i] - lo) / width) as usize;
            if (idx >= nb) { idx = nb - 1; }
            bins[idx] += 1;
            i += 1;
        }
        return SampleHistogram {
            bin_counts: bins,
            bin_count: nb,
            min_val: lo,
            max_val: hi,
            bin_width: width,
            total_count: sample.len,
        };
    }

    /// Returns the index of the modal (highest-frequency) bin.
    pub fn modalBin(): usize {
        let best_idx: usize = 0;
        let best_cnt: usize = 0;
        let i: usize = 0;
        while (i < _.bin_count) {
            if (_.bin_counts[i] > best_cnt) {
                best_cnt = _.bin_counts[i];
                best_idx = i;
            }
            i += 1;
        }
        return best_idx;
    }

    /// Renders a compact ASCII bar chart of the histogram into a `LargeBuf`.
    pub fn renderAscii(): LargeBuf {
        let out = LargeBuf.empty();
        const peak_idx = _.modalBin();
        const peak = _.bin_counts[peak_idx];
        let i: usize = 0;
        while (i < _.bin_count && i < 10) {
            const lo = _.min_val + (i as f64) * _.bin_width;
            out.pushText(time(lo));
            out.pushSlice(" | ");
            const bar_len = if (peak > 0) { (_.bin_counts[i] * 20) / peak } else { 0 };
            let b: usize = 0;
            while (b < bar_len) {
                out.pushByte(35); // '#'
                b += 1;
            }
            out.pushSlice(" (");
            out.pushU64(_.bin_counts[i] as u64);
            out.pushSlice(")\n");
            i += 1;
        }
        return out;
    }
}

/// Computes Spearman's rank correlation coefficient `rho` on `BivariateData`
/// to verify monotonic scaling of iteration count vs elapsed time.
pub fn spearmanRankCorrelation(data: BivariateData): f64 {
    if (data.len < 2) { return 0.0; }
    const n = data.len;
    let rx: [512]f64 = [0.0; 512];
    let ry: [512]f64 = [0.0; 512];
    let i: usize = 0;
    while (i < n) {
        let lx: usize = 0;
        let ex: usize = 0;
        let ly: usize = 0;
        let ey: usize = 0;
        let j: usize = 0;
        while (j < n) {
            if (data.xs[j] < data.xs[i]) { lx += 1; }
            else if (data.xs[j] == data.xs[i]) { ex += 1; }
            if (data.ys[j] < data.ys[i]) { ly += 1; }
            else if (data.ys[j] == data.ys[i]) { ey += 1; }
            j += 1;
        }
        rx[i] = (lx as f64) + 0.5 * ((ex + 1) as f64);
        ry[i] = (ly as f64) + 0.5 * ((ey + 1) as f64);
        i += 1;
    }
    const mean_r = ((n + 1) as f64) * 0.5;
    let num: f64 = 0.0;
    let dx2: f64 = 0.0;
    let dy2: f64 = 0.0;
    let k: usize = 0;
    while (k < n) {
        const dx = rx[k] - mean_r;
        const dy = ry[k] - mean_r;
        num += dx * dy;
        dx2 += dx * dx;
        dy2 += dy * dy;
        k += 1;
    }
    const den = mathSqrt(dx2 * dy2);
    if (den <= 0.0) { return 0.0; }
    return num / den;
}

// ============================================================================
// `stats/test.rs` — Synthetic sample generators & self-check suite
// ============================================================================

/// Generates a synthetic deterministic sample of `size` positive values using `XorShiftRng`.
/// Mirrors `criterion::stats::test::vec`.
pub fn generateTestSample(size: usize, base_val: f64, spread: f64, seed: u64): Sample {
    let s = Sample.empty();
    let n = size;
    if (n > MAX_SAMPLE_CAP) { n = MAX_SAMPLE_CAP; }
    let rng = XorShiftRng.fromSeed(seed);
    let i: usize = 0;
    while (i < n) {
        const u = rng.nextF64() - 0.5;
        s.push(base_val + u * spread);
        i += 1;
    }
    return s;
}

/// Runs Criterion's internal statistical self-verification checks across all four
/// migrated `stats::*::test!` macro harnesses plus hypothesis tests.
pub fn runStatsSelfCheck(): bool {
    const s1 = generateTestSample(32, 100.0, 10.0, 42);
    const s2 = generateTestSample(32, 125.0, 10.0, 99);
    const ok_uni = macroUnivariateBootstrapTest(s1, 64);
    const ok_kern = macroKernelTest();
    const ok_kde = macroKdeTest(s1);

    let bv = BivariateData.empty();
    let i: usize = 1;
    while (i <= 20) {
        bv.push(i as f64, (i as f64) * 50.0 + 2.0);
        i += 1;
    }
    const ok_biv = macroBivariateBootstrapTest(bv, 64);
    const tt = TTest.create(0.05).evaluate(s1, s2);
    const wx = Wilcoxon.create(0.05).evaluate(s1, s2);
    const mw = MannWhitney.create(0.05).evaluate(s1, s2);
    return ok_uni && ok_kern && ok_kde && ok_biv && tt.significant && wx.significant && mw.significant;
}
