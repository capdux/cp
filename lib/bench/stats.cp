// Origin: Absorbed from _ref/blood/apps/bbench/{stats,welch,schedule}.blood (MIT, anomalyco/blood)
// lib/bench/stats.cp
// Statistical Benchmarking Judge:
//   - Exact two-sided Student-t p-value (Lanczos lgamma + Lentz continued fraction betai)
//   - Welch's unequal-variance two-sample t-test
//   - Robust sample summary statistics (mean, stddev, median, MAD, p25/p75/IQR, p95, CV, outliers, NOISY)
//   - Deterministic SplitMix64 2,000-resample percentile bootstrap 95% CI (paired & independent)
//   - ABBA / Balanced / Sequential / Random execution scheduling
//   - Benchmark regression judge with NOISY and mean-vs-median MixedInconclusive guards

const std = @import("std");
import { ManagedVec } from "cap:col";

pub const WELCH_ALPHA: f64 = 0.05;
pub const DEFAULT_BOOTSTRAP_RESAMPLES: usize = 2000;
pub const MAX_BOOTSTRAP_RESAMPLES: usize = 100000;
pub const DEFAULT_BOOTSTRAP_SEED: u64 = 0xb100d000c0de7777;
pub const MAX_SCHEDULE_SLOTS: usize = 1000000;

/// 0.5 * ln(2 * pi), the Lanczos constant term.
const LN_SQRT_2PI: f64 = 0.91893853320467274;

/// Lanczos g = 7, n = 9 coefficients for ln Gamma(z) (normalized so lgamma(1) = 0).
const LANCZOS_COEFFS: [9]f64 = [
    0.99999999999980993,
    676.5203681218851,
    -1259.1392167224028,
    771.3234287776531,
    -176.6150291621406,
    12.507343278686905,
    -0.13857109526572012,
    9.984369578019572e-6,
    1.5056327351493116e-7,
];

const BETA_MAX_ITER: usize = 300;
const BETA_EPS: f64 = 3.0e-14;
const BETA_TINY: f64 = 1.0e-300;

fn absF64(x: f64): f64 {
    return if (x < 0.0) -x else x;
}

/// Deterministic SplitMix64 PRNG for reproducible bootstrap resampling and random schedules.
pub struct SplitMix64 {
    state: u64,

    pub static fn init(seed: u64): SplitMix64 {
        return SplitMix64{ state: seed };
    }

    pub fn nextU64(*_): u64 {
        _.state +%= 0x9e3779b97f4a7c15;
        let z: u64 = _.state;
        z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
        z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
        return z ^ (z >> 31);
    }

    /// Unbiased uniform integer in [0, bound).
    pub fn nextBelow(*_, bound: usize): usize {
        if (bound <= 1) return 0;
        const b: u64 = bound as u64;
        const threshold: u64 = (~b +% 1) % b;
        while (true) {
            const r = _.nextU64();
            if (r >= threshold) {
                return (r % b) as usize;
            }
        }
        return 0;
    }
}

/// Computes ln(Gamma(z)) via the Lanczos g = 7, n = 9 approximation (~15 significant digits).
pub fn lgamma(z: f64): f64 {
    if (z < 0.5) {
        const s = std.math.sin(std.math.pi * z);
        if (s == 0.0) return std.math.inf(f64);
        return @log(std.math.pi / absF64(s)) - lgamma(1.0 - z);
    }
    const zz: f64 = z - 1.0;
    let x: f64 = LANCZOS_COEFFS[0];
    let i: usize = 1;
    while (i < 9) : (i += 1) {
        x += LANCZOS_COEFFS[i] / (zz + (i as f64));
    }
    const t: f64 = zz + 7.5;
    return LN_SQRT_2PI + (zz + 0.5) * @log(t) - t + @log(x);
}

/// Continued fraction of the incomplete beta function (modified Lentz algorithm).
fn betacf(a: f64, b: f64, x: f64): f64 {
    const qab: f64 = a + b;
    const qap: f64 = a + 1.0;
    const qam: f64 = a - 1.0;
    let c: f64 = 1.0;
    let d: f64 = 1.0 - qab * x / qap;
    if (absF64(d) < BETA_TINY) d = BETA_TINY;
    d = 1.0 / d;
    let h: f64 = d;

    let m: usize = 1;
    while (m <= BETA_MAX_ITER) : (m += 1) {
        const mf: f64 = m as f64;
        const m2: f64 = 2.0 * mf;
        const aa: f64 = mf * (b - mf) * x / ((qam + m2) * (a + m2));
        d = 1.0 + aa * d;
        if (absF64(d) < BETA_TINY) d = BETA_TINY;
        c = 1.0 + aa / c;
        if (absF64(c) < BETA_TINY) c = BETA_TINY;
        d = 1.0 / d;
        h *= d * c;

        const bb: f64 = -(a + mf) * (qab + mf) * x / ((a + m2) * (qap + m2));
        d = 1.0 + bb * d;
        if (absF64(d) < BETA_TINY) d = BETA_TINY;
        c = 1.0 + bb / c;
        if (absF64(c) < BETA_TINY) c = BETA_TINY;
        d = 1.0 / d;
        const delta: f64 = d * c;
        h *= delta;
        if (absF64(delta - 1.0) < BETA_EPS) break;
    }
    return h;
}

/// Regularized incomplete beta function I_x(a, b) in [0, 1].
pub fn betai(a: f64, b: f64, x: f64): f64 {
    if (x <= 0.0) return 0.0;
    if (x >= 1.0) return 1.0;
    if (a <= 0.0 || b <= 0.0) return 0.0;
    const ln_bt: f64 = lgamma(a + b) - lgamma(a) - lgamma(b) + a * @log(x) + b * @log(1.0 - x);
    const bt: f64 = @exp(ln_bt);
    let res: f64 = 0.0;
    if (x < (a + 1.0) / (a + b + 2.0)) {
        res = bt * betacf(a, b, x) / a;
    } else {
        res = 1.0 - bt * betacf(b, a, 1.0 - x) / b;
    }
    if (res < 0.0) return 0.0;
    if (res > 1.0) return 1.0;
    return res;
}

/// Exact two-sided Student-t tail probability P(|T_df| >= |t_stat|) = I_{df/(df+t^2)}(df/2, 1/2).
pub fn welchTwoSidedPValue(t_stat: f64, df: f64): f64 {
    if (df <= 0.0 || std.math.isNan(t_stat) || std.math.isNan(df)) return 1.0;
    if (std.math.isInf(t_stat)) return 0.0;
    if (t_stat == 0.0) return 1.0;
    const t2: f64 = t_stat * t_stat;
    const denom: f64 = df + t2;
    if (denom <= 0.0 || !std.math.isFinite(denom)) return 0.0;
    return betai(df / 2.0, 0.5, df / denom);
}

/// In-place O(n log n) heapsort for f64 slices (no recursion, zero extra heap allocation).
fn sortF64Slice(xs: []f64) {
    const n = xs.len;
    if (n <= 1) return;

    // Build max-heap
    let start: usize = n / 2;
    while (start > 0) {
        start -= 1;
        siftDownF64(xs, start, n);
    }

    // Extract max elements
    let end: usize = n;
    while (end > 1) {
        end -= 1;
        const tmp = xs[0];
        xs[0] = xs[end];
        xs[end] = tmp;
        siftDownF64(xs, 0, end);
    }
}

fn siftDownF64(xs: []f64, root_in: usize, heap_len: usize) {
    let root = root_in;
    while (true) {
        const left = root * 2 + 1;
        if (left >= heap_len) break;
        let largest = root;
        if (xs[left] > xs[largest]) {
            largest = left;
        }
        const right = left + 1;
        if (right < heap_len && xs[right] > xs[largest]) {
            largest = right;
        }
        if (largest == root) break;
        const tmp = xs[root];
        xs[root] = xs[largest];
        xs[largest] = tmp;
        root = largest;
    }
}

/// Arithmetic mean shifted by first sample to preserve precision on near-constant series.
fn meanOfSlice(xs: []const f64): f64 {
    if (xs.len == 0) return 0.0;
    const base = xs[0];
    let sum: f64 = 0.0;
    let i: usize = 1;
    while (i < xs.len) : (i += 1) {
        sum += xs[i] - base;
    }
    return base + sum / (xs.len as f64);
}

/// Bessel-corrected sample variance around `mean`; 0.0 when n < 2.
fn sampleVarianceOfSlice(xs: []const f64, mean: f64): f64 {
    if (xs.len < 2) return 0.0;
    let sq: f64 = 0.0;
    let i: usize = 0;
    while (i < xs.len) : (i += 1) {
        const d = xs[i] - mean;
        sq += d * d;
    }
    return sq / ((xs.len - 1) as f64);
}

/// Median of a sorted f64 slice (0.0 if empty).
fn medianSorted(sorted: []const f64): f64 {
    const n = sorted.len;
    if (n == 0) return 0.0;
    if ((n & 1) == 1) {
        return sorted[n / 2];
    }
    return sorted[n / 2 - 1] * 0.5 + sorted[n / 2] * 0.5;
}

/// Linear-interpolated quantile (R type 7, p in [0, 1]) over a sorted f64 slice.
fn quantileSorted(sorted: []const f64, p: f64): f64 {
    const n = sorted.len;
    if (n == 0) return 0.0;
    if (n == 1) return sorted[0];
    const pc = if (p < 0.0) 0.0 else if (p > 1.0) 1.0 else p;
    const pos: f64 = pc * ((n - 1) as f64);
    const lo: usize = (@floor(pos)) as usize;
    const hi: usize = if (lo + 1 < n) (lo + 1) else lo;
    const frac: f64 = pos - (lo as f64);
    return sorted[lo] * (1.0 - frac) + sorted[hi] * frac;
}

/// O(n) bootstrap resample median via cumulative-count rank scan over a pre-sorted slice.
fn resampleMedian(sorted: []const f64, counts: []usize, rng: *SplitMix64): f64 {
    const n = sorted.len;
    if (n == 0) return 0.0;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        counts[i] = 0;
    }
    i = 0;
    while (i < n) : (i += 1) {
        const at = rng.nextBelow(n);
        counts[at] += 1;
    }
    if ((n & 1) == 1) {
        const target = n / 2;
        let acc: usize = 0;
        i = 0;
        while (i < n) : (i += 1) {
            acc += counts[i];
            if (acc > target) return sorted[i];
        }
        return sorted[n - 1];
    }
    const t0 = n / 2 - 1;
    const t1 = n / 2;
    let acc: usize = 0;
    let v0: f64 = 0.0;
    let got0: bool = false;
    i = 0;
    while (i < n) : (i += 1) {
        acc += counts[i];
        if (!got0 && acc > t0) {
            v0 = sorted[i];
            got0 = true;
        }
        if (acc > t1) {
            return v0 * 0.5 + sorted[i] * 0.5;
        }
    }
    return v0 * 0.5 + sorted[n - 1] * 0.5;
}

/// Welch's two-sample t-test result with exact Student-t p-value.
pub struct WelchTResult {
    t_stat: f64 = 0.0,
    df: f64 = 0.0,
    p_value: f64 = 1.0,
    significant: bool = false,
    n_base: usize = 0,
    n_cand: usize = 0,
}

/// Two-sided Welch's unequal-variance t-test for independent samples.
/// `t_stat = (mean_base - mean_cand) / SE`, so `t_stat < 0` means candidate is slower (larger).
pub fn welchTest(base_samples: []const f64, cand_samples: []const f64): WelchTResult {
    if (base_samples.len < 2 || cand_samples.len < 2) {
        return WelchTResult{
            t_stat: 0.0,
            df: 0.0,
            p_value: 1.0,
            significant: false,
            n_base: base_samples.len,
            n_cand: cand_samples.len,
        };
    }
    const mean_a = meanOfSlice(base_samples);
    const mean_b = meanOfSlice(cand_samples);
    const var_a = sampleVarianceOfSlice(base_samples, mean_a);
    const var_b = sampleVarianceOfSlice(cand_samples, mean_b);
    const na: f64 = base_samples.len as f64;
    const nb: f64 = cand_samples.len as f64;
    const ta: f64 = var_a / na;
    const tb: f64 = var_b / nb;
    const se2: f64 = ta + tb;

    if (!std.math.isFinite(mean_a) || !std.math.isFinite(mean_b) || !std.math.isFinite(var_a) || !std.math.isFinite(var_b) || !std.math.isFinite(se2)) {
        return WelchTResult{
            t_stat: 0.0,
            df: 0.0,
            p_value: 1.0,
            significant: false,
            n_base: base_samples.len,
            n_cand: cand_samples.len,
        };
    }
    if (!(se2 > 0.0)) {
        const p: f64 = if (mean_a == mean_b) 1.0 else 0.0;
        return WelchTResult{
            t_stat: 0.0,
            df: 0.0,
            p_value: p,
            significant: p < WELCH_ALPHA,
            n_base: base_samples.len,
            n_cand: cand_samples.len,
        };
    }

    const t: f64 = (mean_a - mean_b) / @sqrt(se2);
    const ra: f64 = ta / se2;
    const rb: f64 = tb / se2;
    const df: f64 = 1.0 / ((ra * ra) / (na - 1.0) + (rb * rb) / (nb - 1.0));
    if (!std.math.isFinite(t) || !std.math.isFinite(df)) {
        return WelchTResult{
            t_stat: 0.0,
            df: 0.0,
            p_value: 1.0,
            significant: false,
            n_base: base_samples.len,
            n_cand: cand_samples.len,
        };
    }
    const p = welchTwoSidedPValue(t, df);
    return WelchTResult{
        t_stat: t,
        df: df,
        p_value: p,
        significant: p < WELCH_ALPHA,
        n_base: base_samples.len,
        n_cand: cand_samples.len,
    };
}

/// Descriptive & robust dispersion statistics for a benchmark sample series.
pub struct SampleStats {
    n: usize = 0,
    mean: f64 = 0.0,
    stddev: f64 = 0.0,
    median: f64 = 0.0,
    mad: f64 = 0.0,
    p25: f64 = 0.0,
    p75: f64 = 0.0,
    iqr: f64 = 0.0,
    p95: f64 = 0.0,
    min: f64 = 0.0,
    max: f64 = 0.0,
    cv_pct: f64 = 0.0,
    outlier_count: usize = 0,
    is_noisy: bool = false,

    pub static fn compute(alloc: std.mem.Allocator, samples: []const f64): SampleStats! {
        const n = samples.len;
        if (n == 0) {
            return SampleStats{};
        }

        let sorted = ManagedVec<f64>.init(alloc);
        sorted.appendSlice(samples)?;
        sortF64Slice(sorted.asMutSlice());
        const s_slice = sorted.asSlice();

        const mean = meanOfSlice(s_slice);
        const variance = sampleVarianceOfSlice(s_slice, mean);
        const stddev = if (variance > 0.0) @sqrt(variance) else 0.0;
        const median = medianSorted(s_slice);

        let devs = ManagedVec<f64>.init(alloc);
        devs.reserve(n)?;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            devs.push(absF64(s_slice[i] - median))?;
        }
        sortF64Slice(devs.asMutSlice());
        const mad = medianSorted(devs.asSlice());

        const p25 = quantileSorted(s_slice, 0.25);
        const p75 = quantileSorted(s_slice, 0.75);
        const iqr = if (p75 > p25) (p75 - p25) else 0.0;
        const p95 = quantileSorted(s_slice, 0.95);
        const min_val = s_slice[0];
        const max_val = s_slice[n - 1];
        const cv_pct = if (mean > 0.0) ((stddev / mean) * 100.0) else 0.0;

        // Far-out fence: > Q3 + 3*IQR (plus spike guard when IQR == 0 on constant core)
        const extreme_fence = p75 + 3.0 * iqr;
        let outliers: usize = 0;
        if (n >= 4) {
            i = 0;
            while (i < n) : (i += 1) {
                const v = s_slice[i];
                if (iqr > 0.0) {
                    if (v > extreme_fence) {
                        outliers += 1;
                    }
                } else if (p75 > 0.0 && v > p75 * 1.5) {
                    outliers += 1;
                }
            }
        }

        const is_noisy = (n >= 3 && cv_pct > 10.0) || outliers > 0;
        return SampleStats{
            n: n,
            mean: mean,
            stddev: stddev,
            median: median,
            mad: mad,
            p25: p25,
            p75: p75,
            iqr: iqr,
            p95: p95,
            min: min_val,
            max: max_val,
            cv_pct: cv_pct,
            outlier_count: outliers,
            is_noisy: is_noisy,
        };
    }
}

/// Top-level convenience wrapper for `SampleStats.compute`.
pub fn computeSampleStats(alloc: std.mem.Allocator, samples: []const f64): SampleStats! {
    return SampleStats.compute(alloc, samples);
}

/// Deterministic percentile bootstrap 95% confidence interval for speedup ratio (`baseline / candidate`).
pub struct BootstrapCi {
    lo: f64 = 1.0,
    hi: f64 = 1.0,
    median_ratio: f64 = 1.0,
    resamples: usize = DEFAULT_BOOTSTRAP_RESAMPLES,

    /// Paired ABBA bootstrap 95% CI over per-round `baseline[i] / candidate[i]` ratios.
    pub static fn paired(
        alloc: std.mem.Allocator,
        base_samples: []const f64,
        cand_samples: []const f64,
        resamples: usize,
        seed: u64
    ): BootstrapCi! {
        return bootstrapPairedRatioCi(alloc, base_samples, cand_samples, resamples, seed);
    }

    /// Independent-samples bootstrap 95% CI for `median(baseline) / median(candidate)`.
    pub static fn independent(
        alloc: std.mem.Allocator,
        base_samples: []const f64,
        cand_samples: []const f64,
        resamples: usize,
        seed: u64
    ): BootstrapCi! {
        return bootstrapIndependentRatioCi(alloc, base_samples, cand_samples, resamples, seed);
    }
}

fn clampResamples(resamples: usize): usize {
    if (resamples == 0) return DEFAULT_BOOTSTRAP_RESAMPLES;
    if (resamples > MAX_BOOTSTRAP_RESAMPLES) return MAX_BOOTSTRAP_RESAMPLES;
    return resamples;
}

/// Paired ABBA percentile bootstrap 95% CI for `median(baseline[i] / candidate[i])`.
pub fn bootstrapPairedRatioCi(
    alloc: std.mem.Allocator,
    base_samples: []const f64,
    cand_samples: []const f64,
    resamples: usize,
    seed: u64
): BootstrapCi! {
    const n_pairs = if (base_samples.len < cand_samples.len) base_samples.len else cand_samples.len;
    const iters = clampResamples(resamples);
    if (n_pairs == 0) {
        return BootstrapCi{ lo: 1.0, hi: 1.0, median_ratio: 1.0, resamples: iters };
    }

    let ratios = ManagedVec<f64>.init(alloc);
    ratios.reserve(n_pairs)?;
    let i: usize = 0;
    while (i < n_pairs) : (i += 1) {
        const b = base_samples[i];
        const c = cand_samples[i];
        if (b > 0.0 && c > 0.0 && std.math.isFinite(b) && std.math.isFinite(c)) {
            ratios.push(b / c)?;
        }
    }
    if (ratios.len == 0) {
        return BootstrapCi{ lo: 1.0, hi: 1.0, median_ratio: 1.0, resamples: iters };
    }

    sortF64Slice(ratios.asMutSlice());
    const r_slice = ratios.asSlice();
    const point = medianSorted(r_slice);
    if (ratios.len < 2) {
        return BootstrapCi{ lo: point, hi: point, median_ratio: point, resamples: iters };
    }

    let counts = ManagedVec<usize>.init(alloc);
    counts.reserve(ratios.len)?;
    i = 0;
    while (i < ratios.len) : (i += 1) {
        counts.push(0)?;
    }

    let rng = SplitMix64.init(seed);
    let boot = ManagedVec<f64>.init(alloc);
    boot.reserve(iters)?;
    i = 0;
    while (i < iters) : (i += 1) {
        const m = resampleMedian(r_slice, counts.asMutSlice(), *rng);
        boot.push(m)?;
    }

    sortF64Slice(boot.asMutSlice());
    const b_slice = boot.asSlice();
    const raw_lo = quantileSorted(b_slice, 0.025);
    const raw_hi = quantileSorted(b_slice, 0.975);
    const lo = if (raw_lo < point) raw_lo else point;
    const hi = if (raw_hi > point) raw_hi else point;
    return BootstrapCi{ lo: lo, hi: hi, median_ratio: point, resamples: iters };
}

/// Independent-samples percentile bootstrap 95% CI for `median(baseline) / median(candidate)`.
pub fn bootstrapIndependentRatioCi(
    alloc: std.mem.Allocator,
    base_samples: []const f64,
    cand_samples: []const f64,
    resamples: usize,
    seed: u64
): BootstrapCi! {
    const iters = clampResamples(resamples);
    if (base_samples.len == 0 || cand_samples.len == 0) {
        return BootstrapCi{ lo: 1.0, hi: 1.0, median_ratio: 1.0, resamples: iters };
    }

    let base_v = ManagedVec<f64>.init(alloc);
    base_v.reserve(base_samples.len)?;
    let i: usize = 0;
    while (i < base_samples.len) : (i += 1) {
        const x = base_samples[i];
        if (x > 0.0 && std.math.isFinite(x)) {
            base_v.push(x)?;
        }
    }

    let cand_v = ManagedVec<f64>.init(alloc);
    cand_v.reserve(cand_samples.len)?;
    i = 0;
    while (i < cand_samples.len) : (i += 1) {
        const x = cand_samples[i];
        if (x > 0.0 && std.math.isFinite(x)) {
            cand_v.push(x)?;
        }
    }

    if (base_v.len == 0 || cand_v.len == 0) {
        return BootstrapCi{ lo: 1.0, hi: 1.0, median_ratio: 1.0, resamples: iters };
    }

    sortF64Slice(base_v.asMutSlice());
    sortF64Slice(cand_v.asMutSlice());
    const mb_obs = medianSorted(base_v.asSlice());
    const mc_obs = medianSorted(cand_v.asSlice());
    const point = if (mb_obs > 0.0 && mc_obs > 0.0) (mb_obs / mc_obs) else 1.0;

    if (base_v.len < 2 || cand_v.len < 2) {
        return BootstrapCi{ lo: point, hi: point, median_ratio: point, resamples: iters };
    }

    let base_counts = ManagedVec<usize>.init(alloc);
    base_counts.reserve(base_v.len)?;
    i = 0;
    while (i < base_v.len) : (i += 1) {
        base_counts.push(0)?;
    }

    let cand_counts = ManagedVec<usize>.init(alloc);
    cand_counts.reserve(cand_v.len)?;
    i = 0;
    while (i < cand_v.len) : (i += 1) {
        cand_counts.push(0)?;
    }

    let rng = SplitMix64.init(seed);
    let boot = ManagedVec<f64>.init(alloc);
    boot.reserve(iters)?;
    const b_sorted = base_v.asSlice();
    const c_sorted = cand_v.asSlice();
    i = 0;
    while (i < iters) : (i += 1) {
        const mb = resampleMedian(b_sorted, base_counts.asMutSlice(), *rng);
        const mc = resampleMedian(c_sorted, cand_counts.asMutSlice(), *rng);
        if (mb > 0.0 && mc > 0.0) {
            boot.push(mb / mc)?;
        }
    }

    if (boot.len < 2) {
        return BootstrapCi{ lo: point, hi: point, median_ratio: point, resamples: iters };
    }

    sortF64Slice(boot.asMutSlice());
    const boot_slice = boot.asSlice();
    const raw_lo = quantileSorted(boot_slice, 0.025);
    const raw_hi = quantileSorted(boot_slice, 0.975);
    const lo = if (raw_lo < point) raw_lo else point;
    const hi = if (raw_hi > point) raw_hi else point;
    return BootstrapCi{ lo: lo, hi: hi, median_ratio: point, resamples: iters };
}

/// Execution schedule ordering strategies for multi-command benchmarks.
pub enum ScheduleOrder: u8 {
    Abba,
    Balanced,
    Sequential,
    Random,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Abba => "abba",
            .Balanced => "balanced",
            .Sequential => "sequential",
            .Random => "random",
        };
    }
}

/// Builds a timed execution schedule of length `num_cmds * rounds`.
/// For 2 commands in `Abba` order, emits `0, 1, 1, 0, ...` cancelling linear thermal drift.
pub fn buildSchedule(
    alloc: std.mem.Allocator,
    order: ScheduleOrder,
    num_cmds: usize,
    rounds: usize,
    seed: u64
): ManagedVec<usize>! {
    let out = ManagedVec<usize>.init(alloc);
    if (num_cmds == 0 || rounds == 0) {
        return out;
    }
    if (rounds > MAX_SCHEDULE_SLOTS || num_cmds > MAX_SCHEDULE_SLOTS / rounds) {
        return out;
    }
    const total = num_cmds * rounds;
    out.reserve(total)?;

    switch (order) {
        .Abba => {
            let r: usize = 0;
            while (r < rounds) : (r += 1) {
                if ((r & 1) == 0) {
                    let c: usize = 0;
                    while (c < num_cmds) : (c += 1) {
                        out.push(c)?;
                    }
                } else {
                    let step: usize = 0;
                    while (step < num_cmds) : (step += 1) {
                        out.push(num_cmds - 1 - step)?;
                    }
                }
            }
        },
        .Balanced => {
            let r: usize = 0;
            while (r < rounds) : (r += 1) {
                const rot: usize = (r / 2) % num_cmds;
                if ((r & 1) == 0) {
                    let step: usize = 0;
                    while (step < num_cmds) : (step += 1) {
                        out.push((rot + step) % num_cmds)?;
                    }
                } else {
                    let step: usize = 0;
                    while (step < num_cmds) : (step += 1) {
                        out.push((rot + num_cmds - 1 - step) % num_cmds)?;
                    }
                }
            }
        },
        .Sequential => {
            let c: usize = 0;
            while (c < num_cmds) : (c += 1) {
                let r: usize = 0;
                while (r < rounds) : (r += 1) {
                    out.push(c)?;
                }
            }
        },
        .Random => {
            let rng = SplitMix64.init(seed);
            let perm = ManagedVec<usize>.init(alloc);
            perm.reserve(num_cmds)?;
            let c: usize = 0;
            while (c < num_cmds) : (c += 1) {
                perm.push(c)?;
            }
            let p_mut = perm.asMutSlice();
            let r: usize = 0;
            while (r < rounds) : (r += 1) {
                c = 0;
                while (c < num_cmds) : (c += 1) {
                    p_mut[c] = c;
                }
                if (num_cmds > 1) {
                    let step: usize = 0;
                    while (step < num_cmds - 1) : (step += 1) {
                        const i = num_cmds - 1 - step;
                        const j = rng.nextBelow(i + 1);
                        const tmp = p_mut[i];
                        p_mut[i] = p_mut[j];
                        p_mut[j] = tmp;
                    }
                }
                c = 0;
                while (c < num_cmds) : (c += 1) {
                    out.push(p_mut[c])?;
                }
            }
        },
    }

    return out;
}

/// Statistical verdict for benchmark comparison.
pub enum StatVerdict: u8 {
    Faster,
    Slower,
    NoChange,
    InconclusiveNoisy,
    MixedInconclusive,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Faster => "Faster",
            .Slower => "Slower",
            .NoChange => "NoChange",
            .InconclusiveNoisy => "InconclusiveNoisy",
            .MixedInconclusive => "MixedInconclusive",
        };
    }
}

/// Full statistical verdict report produced by `judgeBenchmark`.
pub struct BenchJudgeReport {
    base_stats: SampleStats,
    cand_stats: SampleStats,
    welch: WelchTResult,
    bootstrap: BootstrapCi,
    mean_change_pct: f64,
    median_change_pct: f64,
    speedup_ratio: f64,
    verdict: StatVerdict,
    should_fail_regression: bool,
}

/// Evaluates `cand_samples` against `base_samples` using bbench's statistical judge rules:
///   - Fails regression ONLY when `p < 0.05` AND both mean & median say slower AND regression > `fail_regression_pct`.
///   - If mean and median disagree on direction, returns `MixedInconclusive` and NEVER triggers regression.
///   - If host noise (CV > 10% or outliers > Q3 + 3*IQR) prevents a clean verdict, returns `InconclusiveNoisy`.
pub fn judgeBenchmark(
    alloc: std.mem.Allocator,
    base_samples: []const f64,
    cand_samples: []const f64,
    fail_regression_pct: f64,
    seed: u64
): BenchJudgeReport! {
    const base_stats = SampleStats.compute(alloc, base_samples)?;
    const cand_stats = SampleStats.compute(alloc, cand_samples)?;
    const welch = welchTest(base_samples, cand_samples);
    const bootstrap = bootstrapIndependentRatioCi(
        alloc,
        base_samples,
        cand_samples,
        DEFAULT_BOOTSTRAP_RESAMPLES,
        seed
    )?;

    const mean_change_pct: f64 = if (base_stats.mean > 0.0) (((cand_stats.mean - base_stats.mean) / base_stats.mean) * 100.0) else 0.0;
    const median_change_pct: f64 = if (base_stats.median > 0.0) (((cand_stats.median - base_stats.median) / base_stats.median) * 100.0) else 0.0;
    const speedup_ratio: f64 = bootstrap.median_ratio;
    const eff_threshold: f64 = if (fail_regression_pct < 0.0) 0.0 else fail_regression_pct;
    const any_noisy: bool = base_stats.is_noisy || cand_stats.is_noisy;
    const ci_spans_one: bool = bootstrap.lo <= 1.0 && bootstrap.hi >= 1.0;

    let verdict = StatVerdict.NoChange;
    let should_fail = false;

    if (welch.significant && median_change_pct != 0.0) {
        // Zero-variance deterministic pair has t_stat == 0 with p == 0; sign follows median_change_pct.
        const t_eff: f64 = if (welch.t_stat != 0.0) welch.t_stat else if (median_change_pct > 0.0) -1.0 else 1.0;
        if (t_eff < 0.0 && median_change_pct > 0.0) {
            if (any_noisy && ci_spans_one) {
                verdict = StatVerdict.InconclusiveNoisy;
            } else {
                verdict = StatVerdict.Slower;
                should_fail = median_change_pct > eff_threshold;
            }
        } else if (t_eff > 0.0 && median_change_pct < 0.0) {
            if (any_noisy && ci_spans_one) {
                verdict = StatVerdict.InconclusiveNoisy;
            } else {
                verdict = StatVerdict.Faster;
            }
        } else {
            // Mean and median disagree on direction: never a regression!
            verdict = StatVerdict.MixedInconclusive;
        }
    } else if (any_noisy) {
        verdict = StatVerdict.InconclusiveNoisy;
    } else {
        verdict = StatVerdict.NoChange;
    }

    return BenchJudgeReport{
        base_stats: base_stats,
        cand_stats: cand_stats,
        welch: welch,
        bootstrap: bootstrap,
        mean_change_pct: mean_change_pct,
        median_change_pct: median_change_pct,
        speedup_ratio: speedup_ratio,
        verdict: verdict,
        should_fail_regression: should_fail,
    };
}
