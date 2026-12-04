// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Core statistical primitives: Float trait, XorShift RNG, Tuple traits, Distribution,
// Percentiles, Resamples, Sample, and Univariate Bootstrap.
// Mirrors `criterion/src/stats/{float.rs, rand_util.rs, tuple.rs, mod.rs}` and
// `criterion/src/stats/univariate/{percentiles.rs, resamples.rs, sample.rs, bootstrap.rs}`.

const FEATURE_STD: bool = true;
const FEATURE_RAYON: bool = true;

/// Maximum number of samples stored in a zero-heap `SampleBuf`.
pub const MAX_SAMPLE_CAP: usize = 512;

/// Maximum number of bootstrap distribution points stored in a `Distribution`.
pub const MAX_DIST_CAP: usize = 512;

/// Mathematical constant pi.
pub const PI: f64 = 3.14159265358979323846;

/// Mathematical constant `sqrt(2 * pi)`.
pub const SQRT_2PI: f64 = 2.50662827463100050241;

/// Mathematical constant `sqrt(2)`.
pub const SQRT_2: f64 = 1.41421356237309504880;

// ============================================================================
// Pure CP floating-point math helpers (zero external C math dependencies)
// ============================================================================

/// Returns the absolute value of `x`.
pub fn mathAbs(x: f64): f64 {
    if (x < 0.0) { return 0.0 - x; }
    return x;
}

/// Returns the minimum of two `f64` values.
pub fn mathMin(a: f64, b: f64): f64 {
    if (a < b) { return a; }
    return b;
}

/// Returns the maximum of two `f64` values.
pub fn mathMax(a: f64, b: f64): f64 {
    if (a > b) { return a; }
    return b;
}

/// Computes `sqrt(x)` using Newton-Raphson iteration (32 steps, full IEEE-754 f64 precision).
pub fn mathSqrt(x: f64): f64 {
    if (x <= 0.0) {
        return 0.0;
    }
    let g = x;
    if (g < 1.0) {
        g = 1.0;
    }
    let i: usize = 0;
    while (i < 40) {
        g = 0.5 * (g + x / g);
        i += 1;
    }
    return g;
}

/// Computes `exp(x)` using range reduction and Taylor series.
pub fn mathExp(x: f64): f64 {
    if (x < -700.0) { return 0.0; }
    if (x > 700.0) { return 1.0e300; }
    const neg = x < 0.0;
    let ax = if (neg) { 0.0 - x } else { x };
    // Halve until ax <= 0.5, then square back
    let halvings: u32 = 0;
    while (ax > 0.5 && halvings < 20) {
        ax = ax * 0.5;
        halvings += 1;
    }
    let term: f64 = 1.0;
    let sum: f64 = 1.0;
    let k: u32 = 1;
    while (k <= 20) {
        term = term * ax / (k as f64);
        sum += term;
        k += 1;
    }
    let h: u32 = 0;
    while (h < halvings) {
        sum = sum * sum;
        h += 1;
    }
    if (neg) {
        return 1.0 / sum;
    }
    return sum;
}

/// Computes natural logarithm `ln(x)` for `x > 0` via range reduction and atanh series.
pub fn mathLn(x: f64): f64 {
    if (x <= 0.0) { return -1.0e300; }
    const ln2: f64 = 0.69314718055994530942;
    let v = x;
    let k: i32 = 0;
    while (v >= 2.0) {
        v = v * 0.5;
        k += 1;
    }
    while (v < 1.0) {
        v = v * 2.0;
        k -= 1;
    }
    const y = (v - 1.0) / (v + 1.0);
    const y2 = y * y;
    let term = y;
    let sum = y;
    let n: u32 = 1;
    while (n <= 18) {
        term = term * y2;
        sum += term / ((2 * n + 1) as f64);
        n += 1;
    }
    return 2.0 * sum + (k as f64) * ln2;
}

/// Computes `base^exp` for `base > 0`.
pub fn mathPow(base: f64, exp: f64): f64 {
    if (base <= 0.0) {
        if (exp == 0.0) { return 1.0; }
        return 0.0;
    }
    return mathExp(exp * mathLn(base));
}

/// Computes `floor(x)` for finite `f64` values.
pub fn mathFloor(x: f64): f64 {
    const i = x as i64;
    const f = i as f64;
    if (x < f) {
        return f - 1.0;
    }
    return f;
}

/// Computes `ceil(x)` for finite `f64` values.
pub fn mathCeil(x: f64): f64 {
    const i = x as i64;
    const f = i as f64;
    if (x > f) {
        return f + 1.0;
    }
    return f;
}

/// Computes `round(x)` to nearest integer.
pub fn mathRound(x: f64): f64 {
    if (x >= 0.0) {
        return mathFloor(x + 0.5);
    }
    return mathCeil(x - 0.5);
}

/// Abramowitz & Stegun approximation (7.1.26) of the Gauss error function `erf(x)`.
/// Maximum absolute error < 1.5e-7.
pub fn mathErf(x: f64): f64 {
    const sign: f64 = if (x < 0.0) { -1.0 } else { 1.0 };
    const ax = mathAbs(x);
    const t = 1.0 / (1.0 + 0.3275911 * ax);
    const a1: f64 = 0.254829592;
    const a2: f64 = -0.284496736;
    const a3: f64 = 1.421413741;
    const a4: f64 = -1.453152027;
    const a5: f64 = 1.061405429;
    const poly = (((((a5 * t + a4) * t) + a3) * t + a2) * t + a1) * t;
    const y = 1.0 - poly * mathExp(0.0 - ax * ax);
    return sign * y;
}

/// Standard normal cumulative distribution function `Phi(z)`.
pub fn normalCdf(z: f64): f64 {
    return 0.5 * (1.0 + mathErf(z / SQRT_2));
}

/// In-place ascending sort (insertion sort + shell sort gap sequence) for `[]f64`.
pub fn sortF64Asc(arr: []f64) {
    const n = arr.len;
    if (n <= 1) { return; }
    // Ciura gap sequence for fast O(n log n) zero-alloc sorting
    const gaps: [6]usize = [132, 57, 23, 10, 4, 1];
    let g_idx: usize = 0;
    while (g_idx < 6) {
        const gap = gaps[g_idx];
        if (gap < n) {
            let i = gap;
            while (i < n) {
                const temp = arr[i];
                let j = i;
                while (j >= gap && arr[j - gap] > temp) {
                    arr[j] = arr[j - gap];
                    j -= gap;
                }
                arr[j] = temp;
                i += 1;
            }
        }
        g_idx += 1;
    }
}

// ============================================================================
// `stats/float.rs` — `pub trait Float`
// ============================================================================

/// Trait abstracting floating-point operations used across `criterion::stats`.
/// Mirrors `criterion::stats::float::Float`.
pub trait Float {
    /// Casts a `usize` to this floating-point type.
    fn castUsize(v: usize): f64;
    /// Returns the absolute value.
    fn floatAbs(): f64;
    /// Returns the square root.
    fn floatSqrt(): f64;
    /// Returns `e^self`.
    fn floatExp(): f64;
    /// Returns the natural logarithm.
    fn floatLn(): f64;
    /// Returns `self^exp`.
    fn floatPowf(exp: f64): f64;
    /// Returns the floor of `self`.
    fn floatFloor(): f64;
}

/// Wrapper struct implementing `Float` for `f64` values.
@[Copy, Clone, PartialEq, Debug]
pub struct F64Float {
    pub val: f64;

    /// Wraps a raw `f64`.
    pub static fn of(v: f64): F64Float {
        return F64Float { val: v };
    }
}

impl Float for F64Float {
    fn castUsize(v: usize): f64 {
        return v as f64;
    }
    fn floatAbs(): f64 {
        return mathAbs(_.val);
    }
    fn floatSqrt(): f64 {
        return mathSqrt(_.val);
    }
    fn floatExp(): f64 {
        return mathExp(_.val);
    }
    fn floatLn(): f64 {
        return mathLn(_.val);
    }
    fn floatPowf(exp: f64): f64 {
        return mathPow(_.val, exp);
    }
    fn floatFloor(): f64 {
        return mathFloor(_.val);
    }
}

// ============================================================================
// `stats/rand_util.rs` — Deterministic XorShift64* PRNG
// ============================================================================

/// Fast deterministic XorShift64* PRNG mirroring `criterion::stats::rand_util::Rng`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct XorShiftRng {
    pub state: u64;

    /// Creates a new RNG seeded with `seed` (falls back to a non-zero default if 0).
    pub static fn fromSeed(seed: u64): XorShiftRng {
        let s = seed;
        if (s == 0) {
            s = 0x9E3779B97F4A7C15;
        }
        return XorShiftRng { state: s };
    }

    /// Creates a default seeded RNG mirroring `criterion::stats::rand_util::new_rng`.
    pub static fn newRng(): XorShiftRng {
        return XorShiftRng.fromSeed(0x2545F4914F6CDD1D);
    }

    /// Generates the next pseudo-random `u64`.
    pub fn nextU64(*_): u64 {
        let x = _.state;
        x = x ^ (x >> 12);
        x = x ^ (x << 25);
        x = x ^ (x >> 27);
        _.state = x;
        return x *% 2685821657736338717;
    }

    /// Generates a uniform random `usize` in `[0, bound)`.
    pub fn genRange(*_, bound: usize): usize {
        if (bound <= 1) {
            return 0;
        }
        const r = _.nextU64();
        return (r % (bound as u64)) as usize;
    }

    /// Generates a uniform random `f64` in `[0.0, 1.0)`.
    pub fn nextF64(*_): f64 {
        const r = _.nextU64() >> 11;
        return (r as f64) * (1.0 / 9007199254740992.0);
    }
}

// ============================================================================
// `stats/tuple.rs` — `Tuple`, `TupledDistributions`, `TupledDistributionsBuilder`
// ============================================================================

/// Trait representing a tuple of statistics computed on each bootstrap resample.
/// Mirrors `criterion::stats::tuple::Tuple`.
pub trait Tuple {
    /// Returns the number of scalar elements in this tuple.
    fn arity(): usize;
    /// Returns the `idx`-th scalar statistic.
    fn getAt(idx: usize): f64;
}

/// Trait representing a tuple of bootstrap `Distribution`s.
/// Mirrors `criterion::stats::tuple::TupledDistributions`.
pub trait TupledDistributions {
    /// Returns the number of distributions in the tuple.
    fn distCount(): usize;
    /// Returns the sample count of each distribution.
    fn distLen(): usize;
}

/// Trait representing a builder that accumulates resampled `Tuple` values into
/// `TupledDistributions`.
/// Mirrors `criterion::stats::tuple::TupledDistributionsBuilder`.
pub trait TupledDistributionsBuilder {
    /// Pushes one resampled tuple value into the builder.
    fn pushTuple(*_, idx: usize, v0: f64, v1: f64, v2: f64, v3: f64);
    /// Returns the current number of accumulated resamples.
    fn builderLen(): usize;
}

/// 1-tuple of `f64` statistics.
@[Copy, Clone, PartialEq, Debug]
pub struct StatTuple1 {
    pub v0: f64;
}

impl Tuple for StatTuple1 {
    fn arity(): usize { return 1; }
    fn getAt(idx: usize): f64 {
        if (idx == 0) { return _.v0; }
        return 0.0;
    }
}

/// 2-tuple of `f64` statistics (e.g. `(mean, median)` for comparison bootstrap).
@[Copy, Clone, PartialEq, Debug]
pub struct StatTuple2 {
    pub v0: f64;
    pub v1: f64;
}

impl Tuple for StatTuple2 {
    fn arity(): usize { return 2; }
    fn getAt(idx: usize): f64 {
        if (idx == 0) { return _.v0; }
        if (idx == 1) { return _.v1; }
        return 0.0;
    }
}

/// 4-tuple of `f64` statistics `(mean, std_dev, median, mad)` used in Criterion analysis.
@[Copy, Clone, PartialEq, Debug]
pub struct StatTuple4 {
    pub v0: f64;
    pub v1: f64;
    pub v2: f64;
    pub v3: f64;
}

impl Tuple for StatTuple4 {
    fn arity(): usize { return 4; }
    fn getAt(idx: usize): f64 {
        if (idx == 0) { return _.v0; }
        if (idx == 1) { return _.v1; }
        if (idx == 2) { return _.v2; }
        if (idx == 3) { return _.v3; }
        return 0.0;
    }
}

// ============================================================================
// `stats/univariate/percentiles.rs` — `Percentiles`
// ============================================================================

/// Sorted copy of a sample enabling O(1) percentile, median, quartile, and IQR queries.
/// Mirrors `criterion::stats::univariate::Percentiles`.
@[Copy, Clone, PartialEq, Debug]
pub struct Percentiles {
    pub sorted: [512]f64;
    pub len: usize = 0;

    /// Creates a `Percentiles` view by copying and sorting `values`.
    pub static fn fromSlice(values: []const f64): Percentiles {
        let buf: [512]f64 = [0.0; 512];
        let n = values.len;
        if (n > MAX_SAMPLE_CAP) {
            n = MAX_SAMPLE_CAP;
        }
        let i: usize = 0;
        while (i < n) {
            buf[i] = values[i];
            i += 1;
        }
        sortF64Asc(buf[0..n]);
        return Percentiles { sorted: buf, len: n };
    }

    /// Returns the `p`-th percentile where `p` is in `[0.0, 100.0]`.
    /// Mirrors `Percentiles::at`.
    pub fn at(p: f64): f64 {
        if (_.len == 0) { return 0.0; }
        if (_.len == 1) { return _.sorted[0]; }
        let clamped = p;
        if (clamped < 0.0) { clamped = 0.0; }
        if (clamped > 100.0) { clamped = 100.0; }
        if (clamped == 100.0) {
            return _.sorted[_.len - 1];
        }
        const rank = (clamped / 100.0) * ((_.len - 1) as f64);
        const lo = rank as usize;
        let hi = lo + 1;
        if (hi >= _.len) { hi = _.len - 1; }
        const frac = rank - (lo as f64);
        return _.sorted[lo] * (1.0 - frac) + _.sorted[hi] * frac;
    }

    /// Unchecked variant of `at` mirroring `Percentiles::at_unchecked`.
    pub fn atUnchecked(p: f64): f64 {
        return _.at(p);
    }

    /// Returns the median (50th percentile).
    pub fn median(): f64 {
        return _.at(50.0);
    }

    /// Returns the `(Q1, Q2, Q3)` quartiles (25th, 50th, 75th percentiles).
    pub fn quartiles(): Quartiles {
        return Quartiles {
            q1: _.at(25.0),
            q2: _.at(50.0),
            q3: _.at(75.0),
        };
    }

    /// Returns the interquartile range `Q3 - Q1`.
    pub fn iqr(): f64 {
        const q = _.quartiles();
        return q.q3 - q.q1;
    }
}

/// Quartiles `(Q1, Q2, Q3)` returned by `Percentiles::quartiles`.
@[Copy, Clone, PartialEq, Debug]
pub struct Quartiles {
    pub q1: f64;
    pub q2: f64;
    pub q3: f64;
}

/// Confidence interval bounds `(lower, upper)` returned by `Distribution::confidence_interval`.
@[Copy, Clone, PartialEq, Debug]
pub struct ConfidenceBounds {
    pub lower: f64;
    pub upper: f64;
}

// ============================================================================
// `stats/mod.rs` — `Distribution`
// ============================================================================

/// A distribution of bootstrap-resampled statistics.
/// Mirrors `criterion::stats::Distribution`.
@[Copy, Clone, PartialEq, Debug]
pub struct Distribution {
    pub data: [512]f64;
    pub len: usize = 0;

    /// Creates an empty `Distribution`.
    pub static fn empty(): Distribution {
        const zero: [512]f64 = [0.0; 512];
        return Distribution { data: zero, len: 0 };
    }

    /// Creates a `Distribution` from a slice of resampled values.
    pub static fn fromSlice(values: []const f64): Distribution {
        let d = Distribution.empty();
        let n = values.len;
        if (n > MAX_DIST_CAP) {
            n = MAX_DIST_CAP;
        }
        let i: usize = 0;
        while (i < n) {
            d.data[i] = values[i];
            i += 1;
        }
        d.len = n;
        return d;
    }

    /// Pushes a single resampled statistic into this distribution.
    pub fn push(*_, v: f64) {
        if (_.len < MAX_DIST_CAP) {
            _.data[_.len] = v;
            _.len += 1;
        }
    }

    /// Returns the active slice of values.
    pub fn asSlice(): []const f64 {
        return _.data[0.._.len];
    }

    /// Computes the `(lower, upper)` confidence interval at `confidence_level` (e.g. `0.95`).
    /// Mirrors `Distribution::confidence_interval`.
    pub fn confidenceInterval(confidence_level: f64): ConfidenceBounds {
        if (_.len == 0) {
            return ConfidenceBounds { lower: 0.0, upper: 0.0 };
        }
        const pct = _.percentiles();
        const alpha = (1.0 - confidence_level) * 50.0;
        return ConfidenceBounds {
            lower: pct.at(alpha),
            upper: pct.at(100.0 - alpha),
        };
    }

    /// Computes the arithmetic mean of the distribution.
    pub fn mean(): f64 {
        if (_.len == 0) { return 0.0; }
        let sum: f64 = 0.0;
        let i: usize = 0;
        while (i < _.len) {
            sum += _.data[i];
            i += 1;
        }
        return sum / (_.len as f64);
    }

    /// Computes the median of the distribution.
    pub fn median(): f64 {
        return _.percentiles().median();
    }

    /// Computes the median absolute deviation (MAD) scaled for normal consistency (`1.4826`).
    pub fn medianAbsDev(): f64 {
        const s = Sample.fromSlice(_.data[0.._.len]);
        return s.medianAbsDev(s.percentiles().median());
    }

    /// Returns the sorted `Percentiles` view of this distribution.
    pub fn percentiles(): Percentiles {
        return Percentiles.fromSlice(_.data[0.._.len]);
    }

    /// Computes the sample standard deviation of this distribution.
    pub fn stdDev(): f64 {
        const s = Sample.fromSlice(_.data[0.._.len]);
        return s.stdDev(s.mean());
    }

    /// Computes the sample variance of this distribution.
    pub fn variance(): f64 {
        const s = Sample.fromSlice(_.data[0.._.len]);
        return s.variance(s.mean());
    }

    /// Returns the minimum value in the distribution.
    pub fn min(): f64 {
        if (_.len == 0) { return 0.0; }
        let m = _.data[0];
        let i: usize = 1;
        while (i < _.len) {
            if (_.data[i] < m) { m = _.data[i]; }
            i += 1;
        }
        return m;
    }

    /// Returns the maximum value in the distribution.
    pub fn max(): f64 {
        if (_.len == 0) { return 0.0; }
        let m = _.data[0];
        let i: usize = 1;
        while (i < _.len) {
            if (_.data[i] > m) { m = _.data[i]; }
            i += 1;
        }
        return m;
    }

    /// Computes the two-tailed p-value for `observed` against this null distribution.
    pub fn pValue(observed: f64, tails: Tails): f64 {
        if (_.len == 0) { return 1.0; }
        let hits: usize = 0;
        let i: usize = 0;
        match (tails) {
            Tails.One => {
                while (i < _.len) {
                    if (_.data[i] >= observed) { hits += 1; }
                    i += 1;
                }
            }
            Tails.Two => {
                const abs_obs = mathAbs(observed);
                while (i < _.len) {
                    if (mathAbs(_.data[i]) >= abs_obs) { hits += 1; }
                    i += 1;
                }
            }
        }
        return (hits as f64) / (_.len as f64);
    }
}

/// Number of tails for hypothesis testing, mirroring `criterion::stats::Tails`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Tails {
    /// A one-tailed test.
    One,
    /// A two-tailed test.
    Two,
}

/// Concrete 4-distribution tuple `(mean, std_dev, median, mad)` implementing
/// `TupledDistributions` and `TupledDistributionsBuilder`.
@[Copy, Clone, PartialEq, Debug]
pub struct DistTuple4 {
    pub d0: Distribution;
    pub d1: Distribution;
    pub d2: Distribution;
    pub d3: Distribution;

    /// Creates an empty `DistTuple4`.
    pub static fn empty(): DistTuple4 {
        return DistTuple4 {
            d0: Distribution.empty(),
            d1: Distribution.empty(),
            d2: Distribution.empty(),
            d3: Distribution.empty(),
        };
    }
}

impl TupledDistributions for DistTuple4 {
    fn distCount(): usize { return 4; }
    fn distLen(): usize { return _.d0.len; }
}

impl TupledDistributionsBuilder for DistTuple4 {
    fn pushTuple(*_, idx: usize, v0: f64, v1: f64, v2: f64, v3: f64) {
        * = idx;
        _.d0.push(v0);
        _.d1.push(v1);
        _.d2.push(v2);
        _.d3.push(v3);
    }
    fn builderLen(): usize {
        return _.d0.len;
    }
}

// ============================================================================
// `stats/univariate/resamples.rs` — `Resamples`
// ============================================================================

/// Generates bootstrap resamples with replacement from a `Sample`.
/// Mirrors `criterion::stats::univariate::Resamples`.
@[Copy, Clone, PartialEq, Debug]
pub struct Resamples {
    pub rng: XorShiftRng;
    pub sample: Sample;
    pub stage: [512]f64;

    /// Creates a new `Resamples` generator for `sample`.
    pub static fn create(sample: Sample): Resamples {
        const zero: [512]f64 = [0.0; 512];
        return Resamples {
            rng: XorShiftRng.newRng(),
            sample: sample,
            stage: zero,
        };
    }

    /// Creates a `Resamples` generator with a specific RNG seed for reproducibility.
    pub static fn withSeed(sample: Sample, seed: u64): Resamples {
        const zero: [512]f64 = [0.0; 512];
        return Resamples {
            rng: XorShiftRng.fromSeed(seed),
            sample: sample,
            stage: zero,
        };
    }

    /// Draws the next bootstrap resample with replacement into `stage` and returns
    /// it as a `Sample`. Mirrors `Resamples::next`.
    pub fn next(*_): Sample {
        const n = _.sample.len;
        let i: usize = 0;
        while (i < n) {
            const idx = _.rng.genRange(n);
            _.stage[i] = _.sample.data[idx];
            i += 1;
        }
        return Sample { data: _.stage, len: n };
    }
}

// ============================================================================
// `stats/univariate/sample.rs` — `Sample`
// ============================================================================

/// Univariate sample of floating-point measurements.
/// Mirrors `criterion::stats::univariate::Sample`.
@[Copy, Clone, PartialEq, Debug]
pub struct Sample {
    pub data: [512]f64;
    pub len: usize = 0;

    /// Creates an empty `Sample`.
    pub static fn empty(): Sample {
        const zero: [512]f64 = [0.0; 512];
        return Sample { data: zero, len: 0 };
    }

    /// Creates a `Sample` from a slice of `f64` values (capped at `MAX_SAMPLE_CAP`).
    pub static fn fromSlice(values: []const f64): Sample {
        let s = Sample.empty();
        let n = values.len;
        if (n > MAX_SAMPLE_CAP) {
            n = MAX_SAMPLE_CAP;
        }
        let i: usize = 0;
        while (i < n) {
            s.data[i] = values[i];
            i += 1;
        }
        s.len = n;
        return s;
    }

    /// Appends a measurement value to the sample.
    pub fn push(*_, v: f64) {
        if (_.len < MAX_SAMPLE_CAP) {
            _.data[_.len] = v;
            _.len += 1;
        }
    }

    /// Returns the active slice of sample measurements.
    pub fn asSlice(): []const f64 {
        return _.data[0.._.len];
    }

    /// Returns the number of observations in the sample.
    pub fn count(): usize {
        return _.len;
    }

    /// Returns the sum of all observations. Mirrors `Sample::sum`.
    pub fn sum(): f64 {
        let total: f64 = 0.0;
        let i: usize = 0;
        while (i < _.len) {
            total += _.data[i];
            i += 1;
        }
        return total;
    }

    /// Returns the smallest observation. Mirrors `Sample::min`.
    pub fn min(): f64 {
        if (_.len == 0) { return 0.0; }
        let m = _.data[0];
        let i: usize = 1;
        while (i < _.len) {
            if (_.data[i] < m) { m = _.data[i]; }
            i += 1;
        }
        return m;
    }

    /// Returns the largest observation. Mirrors `Sample::max`.
    pub fn max(): f64 {
        if (_.len == 0) { return 0.0; }
        let m = _.data[0];
        let i: usize = 1;
        while (i < _.len) {
            if (_.data[i] > m) { m = _.data[i]; }
            i += 1;
        }
        return m;
    }

    /// Returns the arithmetic mean. Mirrors `Sample::mean`.
    pub fn mean(): f64 {
        if (_.len == 0) { return 0.0; }
        return _.sum() / (_.len as f64);
    }

    /// Returns the unbiased sample variance given a precomputed `mean`.
    /// Mirrors `Sample::var`.
    pub fn variance(mean_val: f64): f64 {
        if (_.len <= 1) { return 0.0; }
        let sum_sq: f64 = 0.0;
        let i: usize = 0;
        while (i < _.len) {
            const diff = _.data[i] - mean_val;
            sum_sq += diff * diff;
            i += 1;
        }
        return sum_sq / ((_.len - 1) as f64);
    }

    /// Returns the unbiased sample standard deviation given a precomputed `mean`.
    /// Mirrors `Sample::std_dev`.
    pub fn stdDev(mean_val: f64): f64 {
        return mathSqrt(_.variance(mean_val));
    }

    /// Returns the `Percentiles` structure for this sample.
    /// Mirrors `Sample::percentiles`.
    pub fn percentiles(): Percentiles {
        return Percentiles.fromSlice(_.data[0.._.len]);
    }

    /// Returns the median absolute deviation (MAD) scaled by `1.4826` for normal consistency.
    /// Mirrors `Sample::median_abs_dev`.
    pub fn medianAbsDev(median_val: f64): f64 {
        if (_.len == 0) { return 0.0; }
        let devs: [512]f64 = [0.0; 512];
        let i: usize = 0;
        while (i < _.len) {
            devs[i] = mathAbs(_.data[i] - median_val);
            i += 1;
        }
        const pct = Percentiles.fromSlice(devs[0.._.len]);
        return pct.median() * 1.4826;
    }

    /// Returns the median absolute deviation in percentage terms relative to `median_val`.
    /// Mirrors `Sample::median_abs_dev_pct`.
    pub fn medianAbsDevPct(): f64 {
        const med = _.percentiles().median();
        if (med == 0.0) { return 0.0; }
        return (_.medianAbsDev(med) / med) * 100.0;
    }

    /// Computes Welch's two-sample t-statistic comparing `self` against `other`.
    /// Mirrors `Sample::t`.
    pub fn tScore(other: Sample): f64 {
        if (_.len <= 1 || other.len <= 1) { return 0.0; }
        const x_bar = _.mean();
        const y_bar = other.mean();
        const s2_x = _.variance(x_bar);
        const s2_y = other.variance(y_bar);
        const denom = mathSqrt(s2_x / (_.len as f64) + s2_y / (other.len as f64));
        if (denom == 0.0) { return 0.0; }
        return (x_bar - y_bar) / denom;
    }

    /// Computes the `(mean, std_dev, median, mad)` point estimates for this sample.
    pub fn summaryTuple(): StatTuple4 {
        const m = _.mean();
        const sd = _.stdDev(m);
        const pct = _.percentiles();
        const med = pct.median();
        const mad = _.medianAbsDev(med);
        return StatTuple4 { v0: m, v1: sd, v2: med, v3: mad };
    }

    /// Performs univariate non-parametric bootstrap for `(mean, std_dev, median, mad)`
    /// over `nresamples` iterations (capped at `MAX_DIST_CAP`).
    /// Mirrors `Sample::bootstrap`.
    @cfg(FEATURE_RAYON)
    pub fn bootstrapSummary(nresamples: usize): DistTuple4 {
        let n_iters = nresamples;
        if (n_iters > MAX_DIST_CAP) {
            n_iters = MAX_DIST_CAP;
        }
        let dists = DistTuple4.empty();
        if (_.len == 0) {
            return dists;
        }
        let resampler = Resamples.create(Sample { data: _.data, len: _.len });
        let i: usize = 0;
        while (i < n_iters) {
            const rs = resampler.next();
            const t = rs.summaryTuple();
            dists.d0.push(t.v0);
            dists.d1.push(t.v1);
            dists.d2.push(t.v2);
            dists.d3.push(t.v3);
            i += 1;
        }
        return dists;
    }
}

// ============================================================================
// Migrated Rust `macro_rules!` #5: `stats/univariate/bootstrap.rs` `test!`
// ============================================================================

/// Verification harness migrated from `macro_rules! test!` in
/// `criterion/src/stats/univariate/bootstrap.rs`.
/// Checks that bootstrap mean/median distributions bracket the true sample statistics.
pub fn macroUnivariateBootstrapTest(sample: Sample, nresamples: usize): bool {
    if (sample.len < 2) { return false; }
    const dists = sample.bootstrapSummary(nresamples);
    const point = sample.summaryTuple();
    const mean_ci = dists.d0.confidenceInterval(0.95);
    const med_ci = dists.d2.confidenceInterval(0.95);
    return dists.d0.len > 0 &&
        mean_ci.lower <= mean_ci.upper &&
        med_ci.lower <= med_ci.upper &&
        point.v0 >= sample.min() &&
        point.v0 <= sample.max();
}
