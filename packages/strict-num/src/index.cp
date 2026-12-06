// Source: crates.io/strict-num@0.2.0 (https://github.com/RazrFalcon/strict-num, MIT) | Upstream LOC: 842 -> CP LOC: 993 (117.9%)
//
// A collection of bounded numeric types:
// - `FiniteF32`, `FiniteF64`
// - `PositiveF32`, `PositiveF64`
// - `NonZeroPositiveF32`, `NonZeroPositiveF64`
// - `NormalizedF32`, `NormalizedF64`
//
// Unlike raw `f32`/`f64`, all float types implement total ordering (`cmp`),
// hashing (`hash`), approximate equality (`approxEq` / `approxEqUlps`),
// and validated deserialization (`deserialize*`).
//
// 1:1 port of Rust `strict-num` v0.2.0 (`src/lib.rs` + `src/serde.rs`).

const std = @import("std");

// ============================================================================
// Ordering, Bit Helpers, Clamping & Approximate Equality
// ============================================================================

/// Total ordering result mirroring `core::cmp::Ordering`.
pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// Error set for validated numeric deserialization (`src/serde.rs`).
pub const SerdeError = error{
    InvalidValue,
    OutOfMemory,
};

/// Returns `true` if `n` is a finite `f32` (neither NaN nor +/-infinity).
pub fn isFiniteF32(n: f32): bool {
    return std.math.isFinite(n);
}

/// Returns `true` if `n` is a finite `f64` (neither NaN nor +/-infinity).
pub fn isFiniteF64(n: f64): bool {
    return std.math.isFinite(n);
}

/// Returns the IEEE-754 bit pattern of `n: f32` as `u32` (`f32::to_bits`).
pub fn f32ToBits(n: f32): u32 {
    return @bitCast(n);
}

/// Returns the IEEE-754 bit pattern of `n: f64` as `u64` (`f64::to_bits`).
pub fn f64ToBits(n: f64): u64 {
    return @bitCast(n);
}

/// Clamps `val` into `[min_val, max_val]` for `f32` (`clamp_f32`).
pub fn clampF32(min_val: f32, val: f32, max_val: f32): f32 {
    const hi = if (val < max_val) val else max_val;
    return if (hi > min_val) hi else min_val;
}

/// Clamps `val` into `[min_val, max_val]` for `f64` (`clamp_f64`).
pub fn clampF64(min_val: f64, val: f64, max_val: f64): f64 {
    const hi = if (val < max_val) val else max_val;
    return if (hi > min_val) hi else min_val;
}

/// Deterministic FNV-1a 64-bit hash of a 32-bit IEEE-754 bit pattern.
pub fn hashU32(bits: u32): u64 {
    let h: u64 = 14695981039346656037;
    h = (h ^ @as(u64, bits & 0xFF)) *% 1099511628211;
    h = (h ^ @as(u64, (bits >> 8) & 0xFF)) *% 1099511628211;
    h = (h ^ @as(u64, (bits >> 16) & 0xFF)) *% 1099511628211;
    h = (h ^ @as(u64, (bits >> 24) & 0xFF)) *% 1099511628211;
    return h;
}

/// Deterministic FNV-1a 64-bit hash of a 64-bit IEEE-754 bit pattern.
pub fn hashU64(bits: u64): u64 {
    let h: u64 = 14695981039346656037;
    let shift: u6 = 0;
    let i: usize = 0;
    while (i < 8) {
        h = (h ^ ((bits >> shift) & 0xFF)) *% 1099511628211;
        if (i < 7) {
            shift += 8;
        }
        i += 1;
    }
    return h;
}

/// Margin for approximate `f32` equality (`float_cmp::F32Margin`).
pub struct F32Margin {
    pub epsilon: f32,
    pub ulps: i32,

    /// Default `F32Margin` (`epsilon = std.math.floatEps(f32)`, `ulps = 4`).
    pub static fn default(): F32Margin {
        return F32Margin {
            epsilon: std.math.floatEps(f32),
            ulps: 4,
        };
    }

    /// Creates an `F32Margin` with custom `epsilon` and `ulps`.
    pub static fn new(epsilon: f32, ulps: i32): F32Margin {
        return F32Margin { epsilon: epsilon, ulps: ulps };
    }
}

/// Margin for approximate `f64` equality (`float_cmp::F64Margin`).
pub struct F64Margin {
    pub epsilon: f64,
    pub ulps: i64,

    /// Default `F64Margin` (`epsilon = std.math.floatEps(f64)`, `ulps = 4`).
    pub static fn default(): F64Margin {
        return F64Margin {
            epsilon: std.math.floatEps(f64),
            ulps: 4,
        };
    }

    /// Creates an `F64Margin` with custom `epsilon` and `ulps`.
    pub static fn new(epsilon: f64, ulps: i64): F64Margin {
        return F64Margin { epsilon: epsilon, ulps: ulps };
    }
}

/// Checks approximate equality of two `f32` values within `ulps` ULPs.
pub fn approxEqUlpsF32(a: f32, b: f32, ulps: i32): bool {
    if (a == b) {
        return true;
    }
    if ((a < 0.0) != (b < 0.0)) {
        return false;
    }
    const ia: i32 = @bitCast(a);
    const ib: i32 = @bitCast(b);
    const diff: i64 = @as(i64, ia) - @as(i64, ib);
    const abs_diff: i64 = if (diff < 0) -diff else diff;
    return abs_diff <= @as(i64, ulps);
}

/// Checks approximate equality of two `f32` values within `margin`.
pub fn approxEqF32(a: f32, b: f32, margin: F32Margin): bool {
    const diff = if (a > b) a - b else b - a;
    if (diff <= margin.epsilon) {
        return true;
    }
    return approxEqUlpsF32(a, b, margin.ulps);
}

/// Checks approximate equality of two `f64` values within `ulps` ULPs.
pub fn approxEqUlpsF64(a: f64, b: f64, ulps: i64): bool {
    if (a == b) {
        return true;
    }
    if ((a < 0.0) != (b < 0.0)) {
        return false;
    }
    const ia: i64 = @bitCast(a);
    const ib: i64 = @bitCast(b);
    const diff: i128 = @as(i128, ia) - @as(i128, ib);
    const abs_diff: i128 = if (diff < 0) -diff else diff;
    return abs_diff <= @as(i128, ulps);
}

/// Checks approximate equality of two `f64` values within `margin`.
pub fn approxEqF64(a: f64, b: f64, margin: F64Margin): bool {
    const diff = if (a > b) a - b else b - a;
    if (diff <= margin.epsilon) {
        return true;
    }
    return approxEqUlpsF64(a, b, margin.ulps);
}

// ============================================================================
// FiniteF32
// ============================================================================

/// An immutable, finite `f32`.
///
/// Unlike `f32`, implements total ordering (`cmp`), `eq`, and `hash`.
pub struct FiniteF32 {
    val: f32,

    /// Creates a finite `f32`. Returns `null` for NaN and infinity.
    pub static fn new(n: f32): FiniteF32? {
        if (isFiniteF32(n)) {
            return FiniteF32 { val: n };
        }
        return null;
    }

    /// Creates a finite `f32` without checking the value.
    /// Safety: `n` must be finite.
    pub static fn newUnchecked(n: f32): FiniteF32 {
        return FiniteF32 { val: n };
    }

    /// Default value (`0.0`).
    pub static fn default(): FiniteF32 {
        return FiniteF32 { val: 0.0 };
    }

    /// Returns the value as a primitive `f32`.
    pub fn get(): f32 {
        return _.val;
    }

    /// Equality against another `FiniteF32`.
    pub fn eq(other: FiniteF32): bool {
        return _.val == other.val;
    }

    /// Equality against a primitive `f32` (`PartialEq<f32>`).
    pub fn eqF32(other: f32): bool {
        return _.val == other;
    }

    /// Total ordering comparison (`Ord::cmp`).
    pub fn cmp(other: FiniteF32): Ordering {
        if (_.val < other.val) {
            return .Less;
        }
        if (_.val > other.val) {
            return .Greater;
        }
        return .Equal;
    }

    /// Partial ordering comparison (`PartialOrd::partial_cmp`).
    pub fn partialCmp(other: FiniteF32): Ordering? {
        return _.cmp(other);
    }

    /// Hashes the IEEE-754 bit pattern (`Hash::hash`).
    pub fn hash(): u64 {
        return hashU32(f32ToBits(_.val));
    }

    /// Approximate equality with `F32Margin` (`ApproxEq::approx_eq`).
    pub fn approxEq(other: FiniteF32, margin: F32Margin): bool {
        return approxEqF32(_.val, other.val, margin);
    }

    /// Approximate equality within `ulps` ULPs (`ApproxEqUlps::approx_eq_ulps`).
    pub fn approxEqUlps(other: FiniteF32, ulps: i32): bool {
        return approxEqUlpsF32(_.val, other.val, ulps);
    }

    /// Formats the value (`Display`).
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{d}", .{_.val});
    }

    /// Deserializes from `f32` (`serde::Deserialize`).
    pub static fn deserializeF32(v: f32): SerdeError!FiniteF32 {
        return FiniteF32.new(v) orelse return error.InvalidValue;
    }

    /// Deserializes from `f64`.
    pub static fn deserializeF64(v: f64): SerdeError!FiniteF32 {
        const f: f32 = @floatCast(v);
        return FiniteF32.new(f) orelse return error.InvalidValue;
    }

    /// Deserializes from `i64`.
    pub static fn deserializeI64(v: i64): SerdeError!FiniteF32 {
        return FiniteF32.new(@as(f32, @floatFromInt(v))) orelse return error.InvalidValue;
    }

    /// Deserializes from `u64`.
    pub static fn deserializeU64(v: u64): SerdeError!FiniteF32 {
        return FiniteF32.new(@as(f32, @floatFromInt(v))) orelse return error.InvalidValue;
    }
}

// ============================================================================
// FiniteF64
// ============================================================================

/// An immutable, finite `f64`.
///
/// Unlike `f64`, implements total ordering (`cmp`), `eq`, and `hash`.
pub struct FiniteF64 {
    val: f64,

    /// Creates a finite `f64`. Returns `null` for NaN and infinity.
    pub static fn new(n: f64): FiniteF64? {
        if (isFiniteF64(n)) {
            return FiniteF64 { val: n };
        }
        return null;
    }

    /// Creates a finite `f64` without checking the value.
    /// Safety: `n` must be finite.
    pub static fn newUnchecked(n: f64): FiniteF64 {
        return FiniteF64 { val: n };
    }

    /// Default value (`0.0`).
    pub static fn default(): FiniteF64 {
        return FiniteF64 { val: 0.0 };
    }

    /// Returns the value as a primitive `f64`.
    pub fn get(): f64 {
        return _.val;
    }

    /// Equality against another `FiniteF64`.
    pub fn eq(other: FiniteF64): bool {
        return _.val == other.val;
    }

    /// Equality against a primitive `f64` (`PartialEq<f64>`).
    pub fn eqF64(other: f64): bool {
        return _.val == other;
    }

    /// Total ordering comparison (`Ord::cmp`).
    pub fn cmp(other: FiniteF64): Ordering {
        if (_.val < other.val) {
            return .Less;
        }
        if (_.val > other.val) {
            return .Greater;
        }
        return .Equal;
    }

    /// Partial ordering comparison (`PartialOrd::partial_cmp`).
    pub fn partialCmp(other: FiniteF64): Ordering? {
        return _.cmp(other);
    }

    /// Hashes the IEEE-754 bit pattern (`Hash::hash`).
    pub fn hash(): u64 {
        return hashU64(f64ToBits(_.val));
    }

    /// Approximate equality with `F64Margin` (`ApproxEq::approx_eq`).
    pub fn approxEq(other: FiniteF64, margin: F64Margin): bool {
        return approxEqF64(_.val, other.val, margin);
    }

    /// Approximate equality within `ulps` ULPs (`ApproxEqUlps::approx_eq_ulps`).
    pub fn approxEqUlps(other: FiniteF64, ulps: i64): bool {
        return approxEqUlpsF64(_.val, other.val, ulps);
    }

    /// Formats the value (`Display`).
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{d}", .{_.val});
    }

    /// Deserializes from `f64`.
    pub static fn deserializeF64(v: f64): SerdeError!FiniteF64 {
        return FiniteF64.new(v) orelse return error.InvalidValue;
    }

    /// Deserializes from `f32`.
    pub static fn deserializeF32(v: f32): SerdeError!FiniteF64 {
        return FiniteF64.new(@as(f64, v)) orelse return error.InvalidValue;
    }

    /// Deserializes from `i64`.
    pub static fn deserializeI64(v: i64): SerdeError!FiniteF64 {
        return FiniteF64.new(@as(f64, @floatFromInt(v))) orelse return error.InvalidValue;
    }

    /// Deserializes from `u64`.
    pub static fn deserializeU64(v: u64): SerdeError!FiniteF64 {
        return FiniteF64.new(@as(f64, @floatFromInt(v))) orelse return error.InvalidValue;
    }
}

// ============================================================================
// PositiveF32 & PositiveF64 (>= 0.0)
// ============================================================================

/// An immutable, finite `f32` that is known to be `>= 0.0`.
pub struct PositiveF32 {
    inner: FiniteF32,

    /// A `PositiveF32` value initialized with zero.
    pub const ZERO: PositiveF32 = PositiveF32 { inner: FiniteF32 { val: 0.0 } };

    /// Creates a new `PositiveF32` if `n` is finite and `>= 0.0`.
    pub static fn new(n: f32): PositiveF32? {
        if (isFiniteF32(n) && n >= 0.0) {
            return PositiveF32 { inner: FiniteF32 { val: n } };
        }
        return null;
    }

    /// Creates a new `PositiveF32` without checking the value.
    /// Safety: `n` must be finite and `>= 0.0`.
    pub static fn newUnchecked(n: f32): PositiveF32 {
        return PositiveF32 { inner: FiniteF32 { val: n } };
    }

    /// Default value (`0.0`).
    pub static fn default(): PositiveF32 {
        return PositiveF32.ZERO;
    }

    /// Returns the value as a primitive `f32`.
    pub fn get(): f32 {
        return _.inner.get();
    }

    /// Returns the value as a `FiniteF32`.
    pub fn getFinite(): FiniteF32 {
        return _.inner;
    }

    /// Equality against another `PositiveF32`.
    pub fn eq(other: PositiveF32): bool {
        return _.inner.eq(other.inner);
    }

    /// Equality against a primitive `f32`.
    pub fn eqF32(other: f32): bool {
        return _.get() == other;
    }

    /// Total ordering comparison.
    pub fn cmp(other: PositiveF32): Ordering {
        return _.inner.cmp(other.inner);
    }

    /// Hashes the IEEE-754 bit pattern.
    pub fn hash(): u64 {
        return _.inner.hash();
    }

    /// Approximate equality with `F32Margin`.
    pub fn approxEq(other: PositiveF32, margin: F32Margin): bool {
        return _.inner.approxEq(other.inner, margin);
    }

    /// Approximate equality within `ulps` ULPs.
    pub fn approxEqUlps(other: PositiveF32, ulps: i32): bool {
        return _.inner.approxEqUlps(other.inner, ulps);
    }

    /// Formats the value (`Display`).
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return try _.inner.toString(allocator);
    }

    /// Deserializes from `f32`.
    pub static fn deserializeF32(v: f32): SerdeError!PositiveF32 {
        return PositiveF32.new(v) orelse return error.InvalidValue;
    }

    /// Deserializes from `f64`.
    pub static fn deserializeF64(v: f64): SerdeError!PositiveF32 {
        const f: f32 = @floatCast(v);
        return PositiveF32.new(f) orelse return error.InvalidValue;
    }

    /// Deserializes from `i64`.
    pub static fn deserializeI64(v: i64): SerdeError!PositiveF32 {
        return PositiveF32.new(@as(f32, @floatFromInt(v))) orelse return error.InvalidValue;
    }

    /// Deserializes from `u64`.
    pub static fn deserializeU64(v: u64): SerdeError!PositiveF32 {
        return PositiveF32.new(@as(f32, @floatFromInt(v))) orelse return error.InvalidValue;
    }
}

/// An immutable, finite `f64` that is known to be `>= 0.0`.
pub struct PositiveF64 {
    inner: FiniteF64,

    /// A `PositiveF64` value initialized with zero.
    pub const ZERO: PositiveF64 = PositiveF64 { inner: FiniteF64 { val: 0.0 } };

    /// Creates a new `PositiveF64` if `n` is finite and `>= 0.0`.
    pub static fn new(n: f64): PositiveF64? {
        if (isFiniteF64(n) && n >= 0.0) {
            return PositiveF64 { inner: FiniteF64 { val: n } };
        }
        return null;
    }

    /// Creates a new `PositiveF64` without checking the value.
    /// Safety: `n` must be finite and `>= 0.0`.
    pub static fn newUnchecked(n: f64): PositiveF64 {
        return PositiveF64 { inner: FiniteF64 { val: n } };
    }

    /// Default value (`0.0`).
    pub static fn default(): PositiveF64 {
        return PositiveF64.ZERO;
    }

    /// Returns the value as a primitive `f64`.
    pub fn get(): f64 {
        return _.inner.get();
    }

    /// Returns the value as a `FiniteF64`.
    pub fn getFinite(): FiniteF64 {
        return _.inner;
    }

    /// Equality against another `PositiveF64`.
    pub fn eq(other: PositiveF64): bool {
        return _.inner.eq(other.inner);
    }

    /// Equality against a primitive `f64`.
    pub fn eqF64(other: f64): bool {
        return _.get() == other;
    }

    /// Total ordering comparison.
    pub fn cmp(other: PositiveF64): Ordering {
        return _.inner.cmp(other.inner);
    }

    /// Hashes the IEEE-754 bit pattern.
    pub fn hash(): u64 {
        return _.inner.hash();
    }

    /// Approximate equality with `F64Margin`.
    pub fn approxEq(other: PositiveF64, margin: F64Margin): bool {
        return _.inner.approxEq(other.inner, margin);
    }

    /// Approximate equality within `ulps` ULPs.
    pub fn approxEqUlps(other: PositiveF64, ulps: i64): bool {
        return _.inner.approxEqUlps(other.inner, ulps);
    }

    /// Formats the value (`Display`).
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return try _.inner.toString(allocator);
    }

    /// Deserializes from `f64`.
    pub static fn deserializeF64(v: f64): SerdeError!PositiveF64 {
        return PositiveF64.new(v) orelse return error.InvalidValue;
    }

    /// Deserializes from `f32`.
    pub static fn deserializeF32(v: f32): SerdeError!PositiveF64 {
        return PositiveF64.new(@as(f64, v)) orelse return error.InvalidValue;
    }

    /// Deserializes from `i64`.
    pub static fn deserializeI64(v: i64): SerdeError!PositiveF64 {
        return PositiveF64.new(@as(f64, @floatFromInt(v))) orelse return error.InvalidValue;
    }

    /// Deserializes from `u64`.
    pub static fn deserializeU64(v: u64): SerdeError!PositiveF64 {
        return PositiveF64.new(@as(f64, @floatFromInt(v))) orelse return error.InvalidValue;
    }
}

// ============================================================================
// NonZeroPositiveF32 & NonZeroPositiveF64 (> 0.0)
// ============================================================================

/// An immutable, finite `f32` that is known to be `> 0.0`.
pub struct NonZeroPositiveF32 {
    inner: FiniteF32,

    /// Creates a new `NonZeroPositiveF32` if `n` is finite and `> 0.0`.
    pub static fn new(n: f32): NonZeroPositiveF32? {
        if (isFiniteF32(n) && n > 0.0) {
            return NonZeroPositiveF32 { inner: FiniteF32 { val: n } };
        }
        return null;
    }

    /// Creates a new `NonZeroPositiveF32` without checking the value.
    /// Safety: `n` must be finite and `> 0.0`.
    pub static fn newUnchecked(n: f32): NonZeroPositiveF32 {
        return NonZeroPositiveF32 { inner: FiniteF32 { val: n } };
    }

    /// Returns the value as a primitive `f32`.
    pub fn get(): f32 {
        return _.inner.get();
    }

    /// Returns the value as a `FiniteF32`.
    pub fn getFinite(): FiniteF32 {
        return _.inner;
    }

    /// Equality against another `NonZeroPositiveF32`.
    pub fn eq(other: NonZeroPositiveF32): bool {
        return _.inner.eq(other.inner);
    }

    /// Equality against a primitive `f32`.
    pub fn eqF32(other: f32): bool {
        return _.get() == other;
    }

    /// Total ordering comparison.
    pub fn cmp(other: NonZeroPositiveF32): Ordering {
        return _.inner.cmp(other.inner);
    }

    /// Hashes the IEEE-754 bit pattern.
    pub fn hash(): u64 {
        return _.inner.hash();
    }

    /// Approximate equality with `F32Margin`.
    pub fn approxEq(other: NonZeroPositiveF32, margin: F32Margin): bool {
        return _.inner.approxEq(other.inner, margin);
    }

    /// Approximate equality within `ulps` ULPs.
    pub fn approxEqUlps(other: NonZeroPositiveF32, ulps: i32): bool {
        return _.inner.approxEqUlps(other.inner, ulps);
    }

    /// Formats the value (`Display`).
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return try _.inner.toString(allocator);
    }

    /// Deserializes from `f32`.
    pub static fn deserializeF32(v: f32): SerdeError!NonZeroPositiveF32 {
        return NonZeroPositiveF32.new(v) orelse return error.InvalidValue;
    }

    /// Deserializes from `f64`.
    pub static fn deserializeF64(v: f64): SerdeError!NonZeroPositiveF32 {
        const f: f32 = @floatCast(v);
        return NonZeroPositiveF32.new(f) orelse return error.InvalidValue;
    }

    /// Deserializes from `i64`.
    pub static fn deserializeI64(v: i64): SerdeError!NonZeroPositiveF32 {
        return NonZeroPositiveF32.new(@as(f32, @floatFromInt(v))) orelse return error.InvalidValue;
    }

    /// Deserializes from `u64`.
    pub static fn deserializeU64(v: u64): SerdeError!NonZeroPositiveF32 {
        return NonZeroPositiveF32.new(@as(f32, @floatFromInt(v))) orelse return error.InvalidValue;
    }
}

/// An immutable, finite `f64` that is known to be `> 0.0`.
pub struct NonZeroPositiveF64 {
    inner: FiniteF64,

    /// Creates a new `NonZeroPositiveF64` if `n` is finite and `> 0.0`.
    pub static fn new(n: f64): NonZeroPositiveF64? {
        if (isFiniteF64(n) && n > 0.0) {
            return NonZeroPositiveF64 { inner: FiniteF64 { val: n } };
        }
        return null;
    }

    /// Creates a new `NonZeroPositiveF64` without checking the value.
    /// Safety: `n` must be finite and `> 0.0`.
    pub static fn newUnchecked(n: f64): NonZeroPositiveF64 {
        return NonZeroPositiveF64 { inner: FiniteF64 { val: n } };
    }

    /// Returns the value as a primitive `f64`.
    pub fn get(): f64 {
        return _.inner.get();
    }

    /// Returns the value as a `FiniteF64`.
    pub fn getFinite(): FiniteF64 {
        return _.inner;
    }

    /// Equality against another `NonZeroPositiveF64`.
    pub fn eq(other: NonZeroPositiveF64): bool {
        return _.inner.eq(other.inner);
    }

    /// Equality against a primitive `f64`.
    pub fn eqF64(other: f64): bool {
        return _.get() == other;
    }

    /// Total ordering comparison.
    pub fn cmp(other: NonZeroPositiveF64): Ordering {
        return _.inner.cmp(other.inner);
    }

    /// Hashes the IEEE-754 bit pattern.
    pub fn hash(): u64 {
        return _.inner.hash();
    }

    /// Approximate equality with `F64Margin`.
    pub fn approxEq(other: NonZeroPositiveF64, margin: F64Margin): bool {
        return _.inner.approxEq(other.inner, margin);
    }

    /// Approximate equality within `ulps` ULPs.
    pub fn approxEqUlps(other: NonZeroPositiveF64, ulps: i64): bool {
        return _.inner.approxEqUlps(other.inner, ulps);
    }

    /// Formats the value (`Display`).
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return try _.inner.toString(allocator);
    }

    /// Deserializes from `f64`.
    pub static fn deserializeF64(v: f64): SerdeError!NonZeroPositiveF64 {
        return NonZeroPositiveF64.new(v) orelse return error.InvalidValue;
    }

    /// Deserializes from `f32`.
    pub static fn deserializeF32(v: f32): SerdeError!NonZeroPositiveF64 {
        return NonZeroPositiveF64.new(@as(f64, v)) orelse return error.InvalidValue;
    }

    /// Deserializes from `i64`.
    pub static fn deserializeI64(v: i64): SerdeError!NonZeroPositiveF64 {
        return NonZeroPositiveF64.new(@as(f64, @floatFromInt(v))) orelse return error.InvalidValue;
    }

    /// Deserializes from `u64`.
    pub static fn deserializeU64(v: u64): SerdeError!NonZeroPositiveF64 {
        return NonZeroPositiveF64.new(@as(f64, @floatFromInt(v))) orelse return error.InvalidValue;
    }
}

// ============================================================================
// NormalizedF32 & NormalizedF64 (0.0 ..= 1.0)
// ============================================================================

/// An immutable, finite `f32` in the `0.0..=1.0` range.
pub struct NormalizedF32 {
    inner: FiniteF32,

    /// A `NormalizedF32` value initialized with zero.
    pub const ZERO: NormalizedF32 = NormalizedF32 { inner: FiniteF32 { val: 0.0 } };

    /// A `NormalizedF32` value initialized with one.
    pub const ONE: NormalizedF32 = NormalizedF32 { inner: FiniteF32 { val: 1.0 } };

    /// Creates a `NormalizedF32` if `n` is finite and in `0.0..=1.0`.
    pub static fn new(n: f32): NormalizedF32? {
        if (isFiniteF32(n) && n >= 0.0 && n <= 1.0) {
            return NormalizedF32 { inner: FiniteF32 { val: n } };
        }
        return null;
    }

    /// Creates a new `NormalizedF32` without checking the value.
    /// Safety: `n` must be in `0.0..=1.0`.
    pub static fn newUnchecked(n: f32): NormalizedF32 {
        return NormalizedF32 { inner: FiniteF32 { val: n } };
    }

    /// Creates a `NormalizedF32` clamping `n` to `0.0..=1.0`.
    /// Returns `ZERO` in case of NaN or infinity.
    pub static fn newClamped(n: f32): NormalizedF32 {
        if (isFiniteF32(n)) {
            return NormalizedF32 { inner: FiniteF32 { val: clampF32(0.0, n, 1.0) } };
        }
        return NormalizedF32.ZERO;
    }

    /// Creates a `NormalizedF32` by dividing `n` by `255.0`.
    pub static fn newU8(n: u8): NormalizedF32 {
        return NormalizedF32 { inner: FiniteF32 { val: @as(f32, @floatFromInt(n)) / 255.0 } };
    }

    /// Creates a `NormalizedF32` by dividing `n` by `65535.0`.
    pub static fn newU16(n: u16): NormalizedF32 {
        return NormalizedF32 { inner: FiniteF32 { val: @as(f32, @floatFromInt(n)) / 65535.0 } };
    }

    /// Returns the value as a primitive `f32`.
    pub fn get(): f32 {
        return _.inner.get();
    }

    /// Returns the value as a `FiniteF32`.
    pub fn getFinite(): FiniteF32 {
        return _.inner;
    }

    /// Returns the value scaled and rounded to `u8` (`0..=255`).
    pub fn toU8(): u8 {
        return @as(u8, @intFromFloat(_.inner.val * 255.0 + 0.5));
    }

    /// Returns the value scaled and rounded to `u16` (`0..=65535`).
    pub fn toU16(): u16 {
        return @as(u16, @intFromFloat(_.inner.val * 65535.0 + 0.5));
    }

    /// Multiplies two `NormalizedF32` values (`core::ops::Mul`).
    pub fn mul(rhs: NormalizedF32): NormalizedF32 {
        return NormalizedF32.newClamped(_.inner.val * rhs.inner.val);
    }

    /// Equality against another `NormalizedF32`.
    pub fn eq(other: NormalizedF32): bool {
        return _.inner.eq(other.inner);
    }

    /// Equality against a primitive `f32`.
    pub fn eqF32(other: f32): bool {
        return _.get() == other;
    }

    /// Total ordering comparison.
    pub fn cmp(other: NormalizedF32): Ordering {
        return _.inner.cmp(other.inner);
    }

    /// Hashes the IEEE-754 bit pattern.
    pub fn hash(): u64 {
        return _.inner.hash();
    }

    /// Approximate equality with `F32Margin`.
    pub fn approxEq(other: NormalizedF32, margin: F32Margin): bool {
        return _.inner.approxEq(other.inner, margin);
    }

    /// Approximate equality within `ulps` ULPs.
    pub fn approxEqUlps(other: NormalizedF32, ulps: i32): bool {
        return _.inner.approxEqUlps(other.inner, ulps);
    }

    /// Formats the value (`Display`).
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return try _.inner.toString(allocator);
    }

    /// Deserializes from `f32`.
    pub static fn deserializeF32(v: f32): SerdeError!NormalizedF32 {
        return NormalizedF32.new(v) orelse return error.InvalidValue;
    }

    /// Deserializes from `f64`.
    pub static fn deserializeF64(v: f64): SerdeError!NormalizedF32 {
        const f: f32 = @floatCast(v);
        return NormalizedF32.new(f) orelse return error.InvalidValue;
    }

    /// Deserializes from `i64`.
    pub static fn deserializeI64(v: i64): SerdeError!NormalizedF32 {
        return NormalizedF32.new(@as(f32, @floatFromInt(v))) orelse return error.InvalidValue;
    }

    /// Deserializes from `u64`.
    pub static fn deserializeU64(v: u64): SerdeError!NormalizedF32 {
        return NormalizedF32.new(@as(f32, @floatFromInt(v))) orelse return error.InvalidValue;
    }
}

/// An immutable, finite `f64` in the `0.0..=1.0` range.
pub struct NormalizedF64 {
    inner: FiniteF64,

    /// A `NormalizedF64` value initialized with zero.
    pub const ZERO: NormalizedF64 = NormalizedF64 { inner: FiniteF64 { val: 0.0 } };

    /// A `NormalizedF64` value initialized with one.
    pub const ONE: NormalizedF64 = NormalizedF64 { inner: FiniteF64 { val: 1.0 } };

    /// Creates a `NormalizedF64` if `n` is in `0.0..=1.0`.
    pub static fn new(n: f64): NormalizedF64? {
        if (isFiniteF64(n) && n >= 0.0 && n <= 1.0) {
            return NormalizedF64 { inner: FiniteF64 { val: n } };
        }
        return null;
    }

    /// Creates a new `NormalizedF64` without checking the value.
    /// Safety: `n` must be in `0.0..=1.0`.
    pub static fn newUnchecked(n: f64): NormalizedF64 {
        return NormalizedF64 { inner: FiniteF64 { val: n } };
    }

    /// Creates a `NormalizedF64` clamping `n` to `0.0..=1.0`.
    /// Returns `ZERO` in case of NaN or infinity.
    pub static fn newClamped(n: f64): NormalizedF64 {
        if (isFiniteF64(n)) {
            return NormalizedF64 { inner: FiniteF64 { val: clampF64(0.0, n, 1.0) } };
        }
        return NormalizedF64.ZERO;
    }

    /// Creates a `NormalizedF64` by dividing `n` by `255.0`.
    pub static fn newU8(n: u8): NormalizedF64 {
        return NormalizedF64 { inner: FiniteF64 { val: @as(f64, @floatFromInt(n)) / 255.0 } };
    }

    /// Creates a `NormalizedF64` by dividing `n` by `65535.0`.
    pub static fn newU16(n: u16): NormalizedF64 {
        return NormalizedF64 { inner: FiniteF64 { val: @as(f64, @floatFromInt(n)) / 65535.0 } };
    }

    /// Returns the value as a primitive `f64`.
    pub fn get(): f64 {
        return _.inner.get();
    }

    /// Returns the value as a `FiniteF64`.
    pub fn getFinite(): FiniteF64 {
        return _.inner;
    }

    /// Returns the value scaled and rounded to `u8` (`0..=255`).
    pub fn toU8(): u8 {
        return @as(u8, @intFromFloat(_.inner.val * 255.0 + 0.5));
    }

    /// Returns the value scaled and rounded to `u16` (`0..=65535`).
    pub fn toU16(): u16 {
        return @as(u16, @intFromFloat(_.inner.val * 65535.0 + 0.5));
    }

    /// Multiplies two `NormalizedF64` values (`core::ops::Mul`).
    pub fn mul(rhs: NormalizedF64): NormalizedF64 {
        return NormalizedF64.newClamped(_.inner.val * rhs.inner.val);
    }

    /// Equality against another `NormalizedF64`.
    pub fn eq(other: NormalizedF64): bool {
        return _.inner.eq(other.inner);
    }

    /// Equality against a primitive `f64`.
    pub fn eqF64(other: f64): bool {
        return _.get() == other;
    }

    /// Total ordering comparison.
    pub fn cmp(other: NormalizedF64): Ordering {
        return _.inner.cmp(other.inner);
    }

    /// Hashes the IEEE-754 bit pattern.
    pub fn hash(): u64 {
        return _.inner.hash();
    }

    /// Approximate equality with `F64Margin`.
    pub fn approxEq(other: NormalizedF64, margin: F64Margin): bool {
        return _.inner.approxEq(other.inner, margin);
    }

    /// Approximate equality within `ulps` ULPs.
    pub fn approxEqUlps(other: NormalizedF64, ulps: i64): bool {
        return _.inner.approxEqUlps(other.inner, ulps);
    }

    /// Formats the value (`Display`).
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return try _.inner.toString(allocator);
    }

    /// Deserializes from `f64`.
    pub static fn deserializeF64(v: f64): SerdeError!NormalizedF64 {
        return NormalizedF64.new(v) orelse return error.InvalidValue;
    }

    /// Deserializes from `f32`.
    pub static fn deserializeF32(v: f32): SerdeError!NormalizedF64 {
        return NormalizedF64.new(@as(f64, v)) orelse return error.InvalidValue;
    }

    /// Deserializes from `i64`.
    pub static fn deserializeI64(v: i64): SerdeError!NormalizedF64 {
        return NormalizedF64.new(@as(f64, @floatFromInt(v))) orelse return error.InvalidValue;
    }

    /// Deserializes from `u64`.
    pub static fn deserializeU64(v: u64): SerdeError!NormalizedF64 {
        return NormalizedF64.new(@as(f64, @floatFromInt(v))) orelse return error.InvalidValue;
    }
}
