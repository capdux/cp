// Source: crates.io/half (https://github.com/VoidStarKat/half-rs)
// Port of `half/src/rand_distr.rs` — random distribution sampling, weighted sampling,
// and uniform samplers for `F16` and `Bf16`.
// Migrates Rust `macro_rules! impl_distribution_via_f32!` (#8).

import { F16 } from "./binary16.cp";
import { Bf16 } from "./bfloat.cp";

// ============================================================================
// Lightweight Deterministic PRNG (Xorshift64*) & Distribution Core
// ============================================================================

/// Error returned when constructing an invalid uniform distribution range.
///
/// Mirrors `rand_distr::uniform::Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum UniformError {
    /// Range is empty (`low >= high` for half-open or `low > high` for inclusive).
    EmptyRange,
    /// Either bound is NaN or infinite.
    NonFinite,
}

/// Deterministic Xorshift64* PRNG for standalone pure-CP random distribution sampling.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HalfRng {
    pub state: u64,

    /// Seed a new PRNG (zero seed is mapped to SplitMix64 default constant).
    pub static fn seed(s: u64): HalfRng {
        const init_state: u64 = if (s == 0) 0x9E3779B97F4A7C15 else s;
        return HalfRng { state: init_state };
    }

    /// Generate the next `u64` pseudo-random value.
    pub fn next_u64(*_): u64 {
        let x: u64 = _.state;
        x = x ^ (x >> 12);
        x = x ^ (x << 25);
        x = x ^ (x >> 27);
        _.state = x;
        return x *% 0x2545F4914F6CDD1D;
    }

    /// Generate the next `u32` pseudo-random value.
    pub fn next_u32(*_): u32 {
        return (_.next_u64() >> 32) as u32;
    }

    /// Sample `StandardUniform` in `[0.0, 1.0)` as `f32`.
    pub fn sample_standard_uniform_f32(*_): f32 {
        const u: u32 = _.next_u32() >> 8; // 24-bit mantissa precision
        return (u as f32) * (1.0 / 16777216.0);
    }

    /// Sample `Open01` in `(0.0, 1.0)` as `f32`.
    pub fn sample_open01_f32(*_): f32 {
        const u: u32 = _.next_u32() >> 8;
        return ((u as f32) + 0.5) * (1.0 / 16777216.0);
    }

    /// Sample `OpenClosed01` in `(0.0, 1.0]` as `f32`.
    pub fn sample_open_closed01_f32(*_): f32 {
        const u: u32 = _.next_u32() >> 8;
        return ((u as f32) + 1.0) * (1.0 / 16777216.0);
    }

    /// Sample `StandardNormal` `N(0, 1)` as `f32` via Box-Muller transform.
    pub fn sample_standard_normal_f32(*_): f32 {
        const sample_u1: f32 = _.sample_open01_f32();
        const sample_u2: f32 = _.sample_standard_uniform_f32();
        const r: f32 = @sqrt(-2.0 * @log(sample_u1));
        const theta: f32 = 6.28318530717958647692 * sample_u2;
        return r * @cos(theta);
    }

    /// Sample `Exp1` (exponential distribution with `lambda = 1`) as `f32`.
    pub fn sample_exp1_f32(*_): f32 {
        const u: f32 = _.sample_open_closed01_f32();
        return -@log(u);
    }
}

// ============================================================================
// Migrated Rust `macro_rules! impl_distribution_via_f32!` (#8, `rand_distr.rs:6-26`)
// ============================================================================

/// Sample `F16` from `StandardUniform` `[0, 1)` via `f32`.
///
/// Ported from Rust `macro_rules! impl_distribution_via_f32!(f16, StandardUniform)`.
pub fn sample_f16_standard_uniform(rng: *HalfRng): F16 {
    return F16.from_f32(rng.sample_standard_uniform_f32());
}

/// Sample `F16` from `StandardNormal` `N(0, 1)` via `f32`.
///
/// Ported from Rust `macro_rules! impl_distribution_via_f32!(f16, StandardNormal)`.
pub fn sample_f16_standard_normal(rng: *HalfRng): F16 {
    return F16.from_f32(rng.sample_standard_normal_f32());
}

/// Sample `F16` from `Exp1` (`Exp(1)`) via `f32`.
///
/// Ported from Rust `macro_rules! impl_distribution_via_f32!(f16, Exp1)`.
pub fn sample_f16_exp1(rng: *HalfRng): F16 {
    return F16.from_f32(rng.sample_exp1_f32());
}

/// Sample `F16` from `Open01` `(0, 1)` via `f32`.
///
/// Ported from Rust `macro_rules! impl_distribution_via_f32!(f16, Open01)`.
pub fn sample_f16_open01(rng: *HalfRng): F16 {
    return F16.from_f32(rng.sample_open01_f32());
}

/// Sample `F16` from `OpenClosed01` `(0, 1]` via `f32`.
///
/// Ported from Rust `macro_rules! impl_distribution_via_f32!(f16, OpenClosed01)`.
pub fn sample_f16_open_closed01(rng: *HalfRng): F16 {
    return F16.from_f32(rng.sample_open_closed01_f32());
}

/// Sample `Bf16` from `StandardUniform` `[0, 1)` via `f32`.
///
/// Ported from Rust `macro_rules! impl_distribution_via_f32!(bf16, StandardUniform)`.
pub fn sample_bf16_standard_uniform(rng: *HalfRng): Bf16 {
    return Bf16.from_f32(rng.sample_standard_uniform_f32());
}

/// Sample `Bf16` from `StandardNormal` `N(0, 1)` via `f32`.
///
/// Ported from Rust `macro_rules! impl_distribution_via_f32!(bf16, StandardNormal)`.
pub fn sample_bf16_standard_normal(rng: *HalfRng): Bf16 {
    return Bf16.from_f32(rng.sample_standard_normal_f32());
}

/// Sample `Bf16` from `Exp1` (`Exp(1)`) via `f32`.
///
/// Ported from Rust `macro_rules! impl_distribution_via_f32!(bf16, Exp1)`.
pub fn sample_bf16_exp1(rng: *HalfRng): Bf16 {
    return Bf16.from_f32(rng.sample_exp1_f32());
}

/// Sample `Bf16` from `Open01` `(0, 1)` via `f32`.
///
/// Ported from Rust `macro_rules! impl_distribution_via_f32!(bf16, Open01)`.
pub fn sample_bf16_open01(rng: *HalfRng): Bf16 {
    return Bf16.from_f32(rng.sample_open01_f32());
}

/// Sample `Bf16` from `OpenClosed01` `(0, 1]` via `f32`.
///
/// Ported from Rust `macro_rules! impl_distribution_via_f32!(bf16, OpenClosed01)`.
pub fn sample_bf16_open_closed01(rng: *HalfRng): Bf16 {
    return Bf16.from_f32(rng.sample_open_closed01_f32());
}

// ============================================================================
// Weighted Sampling (`rand::distr::weighted::Weight`, mirrors `rand_distr.rs:28-46`)
// ============================================================================

/// Trait for weighted index sampling (mirrors `rand::distr::weighted::Weight`).
pub trait HalfWeight {
    /// Return `true` if weight is strictly positive and finite.
    fn weight_is_valid(): bool;
}

impl HalfWeight for F16 {
    fn weight_is_valid(): bool {
        return _.is_finite() && _.gt(F16.ZERO);
    }
}

impl HalfWeight for Bf16 {
    fn weight_is_valid(): bool {
        return _.is_finite() && _.gt(Bf16.ZERO);
    }
}

/// Checked in-place weight accumulation for `F16` (floats have explicit overflow representation).
pub fn f16_weight_checked_add_assign(acc: *F16, v: F16): bool {
    acc.add_assign(v);
    return true;
}

/// Checked in-place weight accumulation for `Bf16` (floats have explicit overflow representation).
pub fn bf16_weight_checked_add_assign(acc: *Bf16, v: Bf16): bool {
    acc.add_assign(v);
    return true;
}

// ============================================================================
// Uniform Samplers (`Float16Sampler` & `BFloat16Sampler`, mirrors `rand_distr.rs:48-114`)
// ============================================================================

/// Underlying `UniformFloat<f32>` range sampler.
@[Copy, Clone, PartialEq, Debug]
pub struct UniformFloatF32 {
    pub low: f32,
    pub scale: f32,
    pub inclusive: bool,

    /// Construct half-open uniform sampler `[low, high)`.
    pub static fn new(low: f32, high: f32): UniformFloatF32? {
        if (std.math.isNan(low) || std.math.isNan(high) ||
            std.math.isInf(low) || std.math.isInf(high)) {
            return null;
        }
        if (low >= high) {
            return null;
        }
        return UniformFloatF32 {
            low: low,
            scale: high - low,
            inclusive: false,
        };
    }

    /// Construct closed uniform sampler `[low, high]`.
    pub static fn new_inclusive(low: f32, high: f32): UniformFloatF32? {
        if (std.math.isNan(low) || std.math.isNan(high) ||
            std.math.isInf(low) || std.math.isInf(high)) {
            return null;
        }
        if (low > high) {
            return null;
        }
        return UniformFloatF32 {
            low: low,
            scale: high - low,
            inclusive: true,
        };
    }

    /// Sample an `f32` from this uniform range.
    pub fn sample(rng: *HalfRng): f32 {
        const u: f32 = if (_.inclusive) rng.sample_open_closed01_f32() else rng.sample_standard_uniform_f32();
        return _.low + u * _.scale;
    }
}

/// Uniform sampler for `F16` values.
///
/// Mirrors `half::rand_distr::Float16Sampler`.
@[Copy, Clone, PartialEq, Debug]
pub struct Float16Sampler {
    pub inner: UniformFloatF32,

    /// Construct a half-open uniform `F16` sampler over `[low, high)`.
    pub static fn new(low: F16, high: F16): Float16Sampler? {
        if (u := UniformFloatF32.new(low.to_f32(), high.to_f32())) {
            return Float16Sampler { inner: u };
        }
        return null;
    }

    /// Construct an inclusive uniform `F16` sampler over `[low, high]`.
    pub static fn new_inclusive(low: F16, high: F16): Float16Sampler? {
        if (u := UniformFloatF32.new_inclusive(low.to_f32(), high.to_f32())) {
            return Float16Sampler { inner: u };
        }
        return null;
    }

    /// Sample an `F16` value from the uniform range.
    pub fn sample(rng: *HalfRng): F16 {
        return F16.from_f32(_.inner.sample(rng));
    }
}

/// Uniform sampler for `Bf16` values.
///
/// Mirrors `half::rand_distr::BFloat16Sampler`.
@[Copy, Clone, PartialEq, Debug]
pub struct BFloat16Sampler {
    pub inner: UniformFloatF32,

    /// Construct a half-open uniform `Bf16` sampler over `[low, high)`.
    pub static fn new(low: Bf16, high: Bf16): BFloat16Sampler? {
        if (u := UniformFloatF32.new(low.to_f32(), high.to_f32())) {
            return BFloat16Sampler { inner: u };
        }
        return null;
    }

    /// Construct an inclusive uniform `Bf16` sampler over `[low, high]`.
    pub static fn new_inclusive(low: Bf16, high: Bf16): BFloat16Sampler? {
        if (u := UniformFloatF32.new_inclusive(low.to_f32(), high.to_f32())) {
            return BFloat16Sampler { inner: u };
        }
        return null;
    }

    /// Sample a `Bf16` value from the uniform range.
    pub fn sample(rng: *HalfRng): Bf16 {
        return Bf16.from_f32(_.inner.sample(rng));
    }
}
