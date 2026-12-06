// Source: crates.io/dpi@0.1.2 (https://github.com/rust-windowing/winit, Apache-2.0 AND MIT) | Upstream LOC: 982 -> CP LOC: 969 (98.7%)
//
// # DPI
//
// Types for handling UI scaling across displays with differing pixel densities.
//
// The `PhysicalPosition` / `PhysicalSize` / `PhysicalUnit` / `PhysicalInsets` types
// correspond with the actual pixels on the device, and the `LogicalPosition` /
// `LogicalSize` / `LogicalUnit` / `LogicalInsets` types correspond to the physical
// pixels divided by the device's scale factor.
//
// All float-to-integer conversions round to the nearest integer (half away from 0.0)
// using portable IEEE-754 `libm`-compatible arithmetic rather than truncating.

// ============================================================================
// 1. Portable IEEE-754 Math Helpers (1:1 parity with `dpi/src/libm.rs`)
// ============================================================================

/// Machine epsilon for IEEE-754 `f64` (`2^-52`).
pub const F64_EPSILON: f64 = 2.2204460492503131e-16;
/// Maximum finite `f64` value.
pub const F64_MAX: f64 = 1.7976931348623157e+308;
/// Minimum finite `f64` value.
pub const F64_MIN: f64 = -1.7976931348623157e+308;

/// Error set returned by checked DPI operations.
pub err DpiError {
    /// Scale factor was not a normal positive `f64` (e.g. `<= 0.0`, `NaN`, `Inf`, or subnormal).
    InvalidScaleFactor,
}

/// Returns a value with the magnitude of `x` and the sign of `y`.
/// Ported from `dpi/src/libm.rs::copysign`.
pub fn copysign(x: f64, y: f64): f64 {
    let ux: u64 = @bitCast(x);
    const uy: u64 = @bitCast(y);
    ux &= 0x7FFFFFFFFFFFFFFF;
    ux |= uy & 0x8000000000000000;
    return @bitCast(ux);
}

/// Truncates the fractional part of `x`, rounding toward zero.
/// Ported from `dpi/src/libm.rs::trunc`.
pub fn trunc(x: f64): f64 {
    let i: u64 = @bitCast(x);
    const exp_bits: u64 = (i >> 52) & 0x7FF;
    let e: i64 = (exp_bits as i64) - 0x3FF + 12;

    if (e >= 52 + 12) {
        return x;
    }
    if (e < 12) {
        e = 1;
    }
    const shift: u6 = (e as u6);
    const all_ones: u64 = 0xFFFFFFFFFFFFFFFF;
    const m: u64 = all_ones >> shift;
    if ((i & m) == 0) {
        return x;
    }
    i &= ~m;
    return @bitCast(i);
}

/// Round `x` to the closest integer, rounding halfway cases away from `0.0`.
/// Ported from `dpi/src/libm.rs::round`.
pub fn round(x: f64): f64 {
    return trunc(x + copysign(0.5 - 0.25 * F64_EPSILON, x));
}

/// Clamp `v` into `[lo, hi]`.
fn clampF64(v: f64, lo: f64, hi: f64): f64 {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/// Checks that the scale factor is a normal positive `f64`.
///
/// Mirrors `dpi::validate_scale_factor`: returns `true` iff `scale_factor` has
/// a positive sign bit and a normal (non-zero, non-infinite, non-NaN) exponent.
pub fn validateScaleFactor(scale_factor: f64): bool {
    const bits: u64 = @bitCast(scale_factor);
    const is_positive: bool = (bits >> 63) == 0;
    const exp: u64 = (bits >> 52) & 0x7FF;
    const is_normal: bool = exp > 0 && exp < 0x7FF;
    return is_positive && is_normal;
}

// ============================================================================
// 2. Pixel Trait & Saturating Rounded Conversions (1:1 parity with `dpi::Pixel`)
// ============================================================================

/// A trait representing a numeric pixel coordinate or dimension type (`u8`, `u16`,
/// `u32`, `i8`, `i16`, `i32`, `f32`, `f64`).
pub trait Pixel {
    /// Convert this pixel value into `f64`.
    fn toF64(): f64;
    /// Construct a pixel value from `f64` (rounding away from zero for integer types).
    fn fromF64(f: f64): Self;
}

/// Convert `f64` to `u8` with round-half-away-from-zero and saturation.
pub fn pixelFromF64ToU8(f: f64): u8 {
    if (f != f) return 0; // NaN -> 0
    const r = round(f);
    if (r <= 0.0) return 0;
    if (r >= 255.0) return 255;
    return r as u8;
}

/// Convert `f64` to `u16` with round-half-away-from-zero and saturation.
pub fn pixelFromF64ToU16(f: f64): u16 {
    if (f != f) return 0;
    const r = round(f);
    if (r <= 0.0) return 0;
    if (r >= 65535.0) return 65535;
    return r as u16;
}

/// Convert `f64` to `u32` with round-half-away-from-zero and saturation.
pub fn pixelFromF64ToU32(f: f64): u32 {
    if (f != f) return 0;
    const r = round(f);
    if (r <= 0.0) return 0;
    if (r >= 4294967295.0) return 4294967295;
    return r as u32;
}

/// Convert `f64` to `i8` with round-half-away-from-zero and saturation.
pub fn pixelFromF64ToI8(f: f64): i8 {
    if (f != f) return 0;
    const r = round(f);
    if (r <= -128.0) return -128;
    if (r >= 127.0) return 127;
    return r as i8;
}

/// Convert `f64` to `i16` with round-half-away-from-zero and saturation.
pub fn pixelFromF64ToI16(f: f64): i16 {
    if (f != f) return 0;
    const r = round(f);
    if (r <= -32768.0) return -32768;
    if (r >= 32767.0) return 32767;
    return r as i16;
}

/// Convert `f64` to `i32` with round-half-away-from-zero and saturation.
pub fn pixelFromF64ToI32(f: f64): i32 {
    if (f != f) return 0;
    const r = round(f);
    if (r <= -2147483648.0) return -2147483648;
    if (r >= 2147483647.0) return 2147483647;
    return r as i32;
}

/// Convert `f64` to `f32`.
pub fn pixelFromF64ToF32(f: f64): f32 {
    return f as f32;
}

/// Identity conversion for `f64`.
pub fn pixelFromF64ToF64(f: f64): f64 {
    return f;
}

// ============================================================================
// 3. Discriminant Enum for Tagged Physical / Logical Values
// ============================================================================

/// Tag indicating whether a `PixelUnit`, `Position`, `Size`, or `Insets` value
/// is represented in physical or logical pixels.
pub enum PixelSpace {
    Physical,
    Logical,
}

// ============================================================================
// 4. LogicalUnit & PhysicalUnit & PixelUnit (1:1 parity with `dpi`)
// ============================================================================

/// A logical pixel unit (`dpi::LogicalUnit<f64>`).
pub struct LogicalUnit {
    pub value: f64,

    /// Create a new `LogicalUnit`.
    pub static fn new(v: f64): LogicalUnit {
        return LogicalUnit { value: v };
    }

    /// Represents a maximum logical unit (`f64::MAX`).
    pub static fn maxValue(): LogicalUnit {
        return LogicalUnit { value: F64_MAX };
    }

    /// Represents a minimum logical unit (`f64::MIN`).
    pub static fn minValue(): LogicalUnit {
        return LogicalUnit { value: F64_MIN };
    }

    /// Represents a logical unit of `0.0`.
    pub static fn zero(): LogicalUnit {
        return LogicalUnit { value: 0.0 };
    }

    /// Create a `LogicalUnit` from a `PhysicalUnit` and `scale_factor`.
    pub static fn fromPhysical(physical: PhysicalUnit, scale_factor: f64): LogicalUnit {
        return physical.toLogical(scale_factor);
    }

    /// Convert to a `PhysicalUnit` (rounded `i32`) using `scale_factor`.
    pub fn toPhysical(scale_factor: f64): PhysicalUnit {
        return PhysicalUnit { value: pixelFromF64ToI32(_.value * scale_factor) };
    }

    /// Convert to a `PhysicalUnit` with `DpiError.InvalidScaleFactor` validation.
    pub fn tryToPhysical(scale_factor: f64): PhysicalUnit ! DpiError {
        if (!validateScaleFactor(scale_factor)) return DpiError.InvalidScaleFactor;
        return _.toPhysical(scale_factor);
    }

    /// Convert to a floating-point `PhysicalUnitF64` using `scale_factor`.
    pub fn toPhysicalF64(scale_factor: f64): PhysicalUnitF64 {
        return PhysicalUnitF64 { value: _.value * scale_factor };
    }

    /// Cast to `u8`, `u16`, `u32`, `i8`, `i16`, `i32`, `f32`, `f64`.
    pub fn toU8(): u8 { return pixelFromF64ToU8(_.value); }
    pub fn toU16(): u16 { return pixelFromF64ToU16(_.value); }
    pub fn toU32(): u32 { return pixelFromF64ToU32(_.value); }
    pub fn toI8(): i8 { return pixelFromF64ToI8(_.value); }
    pub fn toI16(): i16 { return pixelFromF64ToI16(_.value); }
    pub fn toI32(): i32 { return pixelFromF64ToI32(_.value); }
    pub fn toF32(): f32 { return pixelFromF64ToF32(_.value); }
    pub fn toF64(): f64 { return _.value; }

    pub fn eq(other: LogicalUnit): bool {
        return _.value == other.value;
    }
}

/// A physical pixel unit backed by `i32` (`dpi::PhysicalUnit<i32>`).
pub struct PhysicalUnit {
    pub value: i32,

    /// Create a new `PhysicalUnit`.
    pub static fn new(v: i32): PhysicalUnit {
        return PhysicalUnit { value: v };
    }

    /// Create a `PhysicalUnit` from a `LogicalUnit` and `scale_factor`.
    pub static fn fromLogical(logical: LogicalUnit, scale_factor: f64): PhysicalUnit {
        return logical.toPhysical(scale_factor);
    }

    /// Convert to a `LogicalUnit` (`f64`) using `scale_factor`.
    pub fn toLogical(scale_factor: f64): LogicalUnit {
        return LogicalUnit { value: (_.value as f64) / scale_factor };
    }

    /// Convert to a `LogicalUnit` with `DpiError.InvalidScaleFactor` validation.
    pub fn tryToLogical(scale_factor: f64): LogicalUnit ! DpiError {
        if (!validateScaleFactor(scale_factor)) return DpiError.InvalidScaleFactor;
        return _.toLogical(scale_factor);
    }

    /// Cast to `PhysicalUnitF64`.
    pub fn castF64(): PhysicalUnitF64 {
        return PhysicalUnitF64 { value: _.value as f64 };
    }

    pub fn toU8(): u8 { return pixelFromF64ToU8(_.value as f64); }
    pub fn toU16(): u16 { return pixelFromF64ToU16(_.value as f64); }
    pub fn toU32(): u32 { return pixelFromF64ToU32(_.value as f64); }
    pub fn toI8(): i8 { return pixelFromF64ToI8(_.value as f64); }
    pub fn toI16(): i16 { return pixelFromF64ToI16(_.value as f64); }
    pub fn toI32(): i32 { return _.value; }
    pub fn toF32(): f32 { return _.value as f32; }
    pub fn toF64(): f64 { return _.value as f64; }

    pub fn eq(other: PhysicalUnit): bool {
        return _.value == other.value;
    }
}

/// A physical pixel unit backed by `f64` (`dpi::PhysicalUnit<f64>`).
pub struct PhysicalUnitF64 {
    pub value: f64,

    pub static fn new(v: f64): PhysicalUnitF64 {
        return PhysicalUnitF64 { value: v };
    }

    pub fn toLogical(scale_factor: f64): LogicalUnit {
        return LogicalUnit { value: _.value / scale_factor };
    }

    pub fn castI32(): PhysicalUnit {
        return PhysicalUnit { value: pixelFromF64ToI32(_.value) };
    }

    pub fn eq(other: PhysicalUnitF64): bool {
        return _.value == other.value;
    }
}

/// A pixel unit that is either physical (`PhysicalUnit`) or logical (`LogicalUnit`).
/// Mirrors `dpi::PixelUnit`.
pub struct PixelUnit {
    pub space: PixelSpace,
    pub physical: PhysicalUnit,
    pub logical: LogicalUnit,

    /// Construct a `PixelUnit` from a `PhysicalUnit`.
    pub static fn fromPhysical(unit: PhysicalUnit): PixelUnit {
        return PixelUnit {
            space: PixelSpace.Physical,
            physical: unit,
            logical: LogicalUnit.zero(),
        };
    }

    /// Construct a `PixelUnit` from a `LogicalUnit`.
    pub static fn fromLogical(unit: LogicalUnit): PixelUnit {
        return PixelUnit {
            space: PixelSpace.Logical,
            physical: PhysicalUnit.new(0),
            logical: unit,
        };
    }

    pub static fn maxValue(): PixelUnit {
        return PixelUnit.fromLogical(LogicalUnit.maxValue());
    }

    pub static fn minValue(): PixelUnit {
        return PixelUnit.fromLogical(LogicalUnit.minValue());
    }

    pub static fn zero(): PixelUnit {
        return PixelUnit.fromLogical(LogicalUnit.zero());
    }

    pub fn isPhysical(): bool { return _.space == PixelSpace.Physical; }
    pub fn isLogical(): bool { return _.space == PixelSpace.Logical; }

    /// Convert to `LogicalUnit` using `scale_factor`.
    pub fn toLogical(scale_factor: f64): LogicalUnit {
        if (_.space == PixelSpace.Physical) {
            return _.physical.toLogical(scale_factor);
        }
        return _.logical;
    }

    /// Convert to `PhysicalUnit` using `scale_factor`.
    pub fn toPhysical(scale_factor: f64): PhysicalUnit {
        if (_.space == PixelSpace.Physical) {
            return _.physical;
        }
        return _.logical.toPhysical(scale_factor);
    }

    pub fn eq(other: PixelUnit): bool {
        if (_.space != other.space) return false;
        if (_.space == PixelSpace.Physical) return _.physical.eq(other.physical);
        return _.logical.eq(other.logical);
    }
}

// ============================================================================
// 5. LogicalPosition & PhysicalPosition & Position (1:1 parity with `dpi`)
// ============================================================================

/// A position represented in logical pixels (`dpi::LogicalPosition<f64>`).
pub struct LogicalPosition {
    pub x: f64,
    pub y: f64,

    /// Create a new `LogicalPosition`.
    pub static fn new(x: f64, y: f64): LogicalPosition {
        return LogicalPosition { x: x, y: y };
    }

    /// Create from an integer `(i32, i32)` pair.
    pub static fn fromI32(x: i32, y: i32): LogicalPosition {
        return LogicalPosition { x: x as f64, y: y as f64 };
    }

    /// Create from a 2-element array `[f64; 2]`.
    pub static fn fromArray(arr: [2]f64): LogicalPosition {
        return LogicalPosition { x: arr[0], y: arr[1] };
    }

    /// Convert from a `PhysicalPosition` given `scale_factor`.
    pub static fn fromPhysical(physical: PhysicalPosition, scale_factor: f64): LogicalPosition {
        return physical.toLogical(scale_factor);
    }

    /// Convert to a `PhysicalPosition` (rounded `i32`) using `scale_factor`.
    pub fn toPhysical(scale_factor: f64): PhysicalPosition {
        return PhysicalPosition {
            x: pixelFromF64ToI32(_.x * scale_factor),
            y: pixelFromF64ToI32(_.y * scale_factor),
        };
    }

    /// Checked conversion to `PhysicalPosition` validating `scale_factor`.
    pub fn tryToPhysical(scale_factor: f64): PhysicalPosition ! DpiError {
        if (!validateScaleFactor(scale_factor)) return DpiError.InvalidScaleFactor;
        return _.toPhysical(scale_factor);
    }

    /// Convert to a `PhysicalPositionF64` without integer rounding.
    pub fn toPhysicalF64(scale_factor: f64): PhysicalPositionF64 {
        return PhysicalPositionF64 {
            x: _.x * scale_factor,
            y: _.y * scale_factor,
        };
    }

    /// Convert to `[f64; 2]`.
    pub fn toArray(): [2]f64 {
        return [_.x, _.y];
    }

    /// Cast to rounded `[i32; 2]`.
    pub fn toArrayI32(): [2]i32 {
        return [pixelFromF64ToI32(_.x), pixelFromF64ToI32(_.y)];
    }

    /// Cast to rounded `[u32; 2]`.
    pub fn toArrayU32(): [2]u32 {
        return [pixelFromF64ToU32(_.x), pixelFromF64ToU32(_.y)];
    }

    /// Cast to `[f32; 2]`.
    pub fn toArrayF32(): [2]f32 {
        return [pixelFromF64ToF32(_.x), pixelFromF64ToF32(_.y)];
    }

    pub fn eq(other: LogicalPosition): bool {
        return _.x == other.x && _.y == other.y;
    }
}

/// A position represented in physical pixels (`dpi::PhysicalPosition<i32>`).
pub struct PhysicalPosition {
    pub x: i32,
    pub y: i32,

    /// Create a new `PhysicalPosition`.
    pub static fn new(x: i32, y: i32): PhysicalPosition {
        return PhysicalPosition { x: x, y: y };
    }

    /// Create from floating-point coordinates (rounding half away from zero).
    pub static fn fromF64(x: f64, y: f64): PhysicalPosition {
        return PhysicalPosition {
            x: pixelFromF64ToI32(x),
            y: pixelFromF64ToI32(y),
        };
    }

    /// Create from `[i32; 2]`.
    pub static fn fromArray(arr: [2]i32): PhysicalPosition {
        return PhysicalPosition { x: arr[0], y: arr[1] };
    }

    /// Convert from a `LogicalPosition` given `scale_factor`.
    pub static fn fromLogical(logical: LogicalPosition, scale_factor: f64): PhysicalPosition {
        return logical.toPhysical(scale_factor);
    }

    /// Convert to a `LogicalPosition` (`f64`) using `scale_factor`.
    pub fn toLogical(scale_factor: f64): LogicalPosition {
        return LogicalPosition {
            x: (_.x as f64) / scale_factor,
            y: (_.y as f64) / scale_factor,
        };
    }

    /// Checked conversion to `LogicalPosition` validating `scale_factor`.
    pub fn tryToLogical(scale_factor: f64): LogicalPosition ! DpiError {
        if (!validateScaleFactor(scale_factor)) return DpiError.InvalidScaleFactor;
        return _.toLogical(scale_factor);
    }

    /// Cast to `PhysicalPositionF64`.
    pub fn castF64(): PhysicalPositionF64 {
        return PhysicalPositionF64 { x: _.x as f64, y: _.y as f64 };
    }

    /// Convert to `[i32; 2]`.
    pub fn toArray(): [2]i32 {
        return [_.x, _.y];
    }

    /// Convert to `[f64; 2]`.
    pub fn toArrayF64(): [2]f64 {
        return [_.x as f64, _.y as f64];
    }

    pub fn eq(other: PhysicalPosition): bool {
        return _.x == other.x && _.y == other.y;
    }
}

/// A position represented in physical floating-point pixels (`dpi::PhysicalPosition<f64>`).
pub struct PhysicalPositionF64 {
    pub x: f64,
    pub y: f64,

    pub static fn new(x: f64, y: f64): PhysicalPositionF64 {
        return PhysicalPositionF64 { x: x, y: y };
    }

    pub fn toLogical(scale_factor: f64): LogicalPosition {
        return LogicalPosition {
            x: _.x / scale_factor,
            y: _.y / scale_factor,
        };
    }

    pub fn castI32(): PhysicalPosition {
        return PhysicalPosition {
            x: pixelFromF64ToI32(_.x),
            y: pixelFromF64ToI32(_.y),
        };
    }

    pub fn eq(other: PhysicalPositionF64): bool {
        return _.x == other.x && _.y == other.y;
    }
}

/// A position that is either physical (`PhysicalPosition`) or logical (`LogicalPosition`).
/// Mirrors `dpi::Position`.
pub struct Position {
    pub space: PixelSpace,
    pub physical: PhysicalPosition,
    pub logical: LogicalPosition,

    /// Construct a `Position` from a `PhysicalPosition`.
    pub static fn fromPhysical(pos: PhysicalPosition): Position {
        return Position {
            space: PixelSpace.Physical,
            physical: pos,
            logical: LogicalPosition.new(0.0, 0.0),
        };
    }

    /// Construct a `Position` from a `LogicalPosition`.
    pub static fn fromLogical(pos: LogicalPosition): Position {
        return Position {
            space: PixelSpace.Logical,
            physical: PhysicalPosition.new(0, 0),
            logical: pos,
        };
    }

    pub fn isPhysical(): bool { return _.space == PixelSpace.Physical; }
    pub fn isLogical(): bool { return _.space == PixelSpace.Logical; }

    /// Convert to `LogicalPosition` using `scale_factor`.
    pub fn toLogical(scale_factor: f64): LogicalPosition {
        if (_.space == PixelSpace.Physical) {
            return _.physical.toLogical(scale_factor);
        }
        return _.logical;
    }

    /// Convert to `PhysicalPosition` using `scale_factor`.
    pub fn toPhysical(scale_factor: f64): PhysicalPosition {
        if (_.space == PixelSpace.Physical) {
            return _.physical;
        }
        return _.logical.toPhysical(scale_factor);
    }

    /// Convert to `PhysicalPositionF64` using `scale_factor`.
    pub fn toPhysicalF64(scale_factor: f64): PhysicalPositionF64 {
        if (_.space == PixelSpace.Physical) {
            return _.physical.castF64();
        }
        return _.logical.toPhysicalF64(scale_factor);
    }

    pub fn eq(other: Position): bool {
        if (_.space != other.space) return false;
        if (_.space == PixelSpace.Physical) return _.physical.eq(other.physical);
        return _.logical.eq(other.logical);
    }
}

// ============================================================================
// 6. LogicalSize & PhysicalSize & Size (1:1 parity with `dpi`)
// ============================================================================

/// A size represented in logical pixels (`dpi::LogicalSize<f64>`).
pub struct LogicalSize {
    pub width: f64,
    pub height: f64,

    /// Create a new `LogicalSize`.
    pub static fn new(width: f64, height: f64): LogicalSize {
        return LogicalSize { width: width, height: height };
    }

    /// Create from `(u32, u32)`.
    pub static fn fromU32(width: u32, height: u32): LogicalSize {
        return LogicalSize { width: width as f64, height: height as f64 };
    }

    /// Create from `[f64; 2]`.
    pub static fn fromArray(arr: [2]f64): LogicalSize {
        return LogicalSize { width: arr[0], height: arr[1] };
    }

    /// Convert from a `PhysicalSize` given `scale_factor`.
    pub static fn fromPhysical(physical: PhysicalSize, scale_factor: f64): LogicalSize {
        return physical.toLogical(scale_factor);
    }

    /// Convert to a `PhysicalSize` (rounded `u32`) using `scale_factor`.
    pub fn toPhysical(scale_factor: f64): PhysicalSize {
        return PhysicalSize {
            width: pixelFromF64ToU32(_.width * scale_factor),
            height: pixelFromF64ToU32(_.height * scale_factor),
        };
    }

    /// Checked conversion to `PhysicalSize` validating `scale_factor`.
    pub fn tryToPhysical(scale_factor: f64): PhysicalSize ! DpiError {
        if (!validateScaleFactor(scale_factor)) return DpiError.InvalidScaleFactor;
        return _.toPhysical(scale_factor);
    }

    /// Convert to `PhysicalSizeF64` without integer rounding.
    pub fn toPhysicalF64(scale_factor: f64): PhysicalSizeF64 {
        return PhysicalSizeF64 {
            width: _.width * scale_factor,
            height: _.height * scale_factor,
        };
    }

    /// Convert to `[f64; 2]`.
    pub fn toArray(): [2]f64 {
        return [_.width, _.height];
    }

    /// Cast to rounded `[u32; 2]`.
    pub fn toArrayU32(): [2]u32 {
        return [pixelFromF64ToU32(_.width), pixelFromF64ToU32(_.height)];
    }

    /// Cast to rounded `[i32; 2]`.
    pub fn toArrayI32(): [2]i32 {
        return [pixelFromF64ToI32(_.width), pixelFromF64ToI32(_.height)];
    }

    pub fn eq(other: LogicalSize): bool {
        return _.width == other.width && _.height == other.height;
    }
}

/// A size represented in physical pixels (`dpi::PhysicalSize<u32>`).
pub struct PhysicalSize {
    pub width: u32,
    pub height: u32,

    /// Create a new `PhysicalSize`.
    pub static fn new(width: u32, height: u32): PhysicalSize {
        return PhysicalSize { width: width, height: height };
    }

    /// Create from floating-point dimensions (rounding half away from zero).
    pub static fn fromF64(width: f64, height: f64): PhysicalSize {
        return PhysicalSize {
            width: pixelFromF64ToU32(width),
            height: pixelFromF64ToU32(height),
        };
    }

    /// Create from `[u32; 2]`.
    pub static fn fromArray(arr: [2]u32): PhysicalSize {
        return PhysicalSize { width: arr[0], height: arr[1] };
    }

    /// Convert from a `LogicalSize` given `scale_factor`.
    pub static fn fromLogical(logical: LogicalSize, scale_factor: f64): PhysicalSize {
        return logical.toPhysical(scale_factor);
    }

    /// Convert to a `LogicalSize` (`f64`) using `scale_factor`.
    pub fn toLogical(scale_factor: f64): LogicalSize {
        return LogicalSize {
            width: (_.width as f64) / scale_factor,
            height: (_.height as f64) / scale_factor,
        };
    }

    /// Checked conversion to `LogicalSize` validating `scale_factor`.
    pub fn tryToLogical(scale_factor: f64): LogicalSize ! DpiError {
        if (!validateScaleFactor(scale_factor)) return DpiError.InvalidScaleFactor;
        return _.toLogical(scale_factor);
    }

    /// Cast to `PhysicalSizeF64`.
    pub fn castF64(): PhysicalSizeF64 {
        return PhysicalSizeF64 { width: _.width as f64, height: _.height as f64 };
    }

    /// Convert to `[u32; 2]`.
    pub fn toArray(): [2]u32 {
        return [_.width, _.height];
    }

    /// Convert to `[f64; 2]`.
    pub fn toArrayF64(): [2]f64 {
        return [_.width as f64, _.height as f64];
    }

    pub fn eq(other: PhysicalSize): bool {
        return _.width == other.width && _.height == other.height;
    }
}

/// A size represented in physical floating-point pixels (`dpi::PhysicalSize<f64>`).
pub struct PhysicalSizeF64 {
    pub width: f64,
    pub height: f64,

    pub static fn new(width: f64, height: f64): PhysicalSizeF64 {
        return PhysicalSizeF64 { width: width, height: height };
    }

    pub fn toLogical(scale_factor: f64): LogicalSize {
        return LogicalSize {
            width: _.width / scale_factor,
            height: _.height / scale_factor,
        };
    }

    pub fn castU32(): PhysicalSize {
        return PhysicalSize {
            width: pixelFromF64ToU32(_.width),
            height: pixelFromF64ToU32(_.height),
        };
    }

    pub fn eq(other: PhysicalSizeF64): bool {
        return _.width == other.width && _.height == other.height;
    }
}

/// A size that is either physical (`PhysicalSize`) or logical (`LogicalSize`).
/// Mirrors `dpi::Size`.
pub struct Size {
    pub space: PixelSpace,
    pub physical: PhysicalSize,
    pub logical: LogicalSize,

    /// Construct a `Size` from a `PhysicalSize`.
    pub static fn fromPhysical(size: PhysicalSize): Size {
        return Size {
            space: PixelSpace.Physical,
            physical: size,
            logical: LogicalSize.new(0.0, 0.0),
        };
    }

    /// Construct a `Size` from a `LogicalSize`.
    pub static fn fromLogical(size: LogicalSize): Size {
        return Size {
            space: PixelSpace.Logical,
            physical: PhysicalSize.new(0, 0),
            logical: size,
        };
    }

    pub fn isPhysical(): bool { return _.space == PixelSpace.Physical; }
    pub fn isLogical(): bool { return _.space == PixelSpace.Logical; }

    /// Convert to `LogicalSize` using `scale_factor`.
    pub fn toLogical(scale_factor: f64): LogicalSize {
        if (_.space == PixelSpace.Physical) {
            return _.physical.toLogical(scale_factor);
        }
        return _.logical;
    }

    /// Convert to `PhysicalSize` using `scale_factor`.
    pub fn toPhysical(scale_factor: f64): PhysicalSize {
        if (_.space == PixelSpace.Physical) {
            return _.physical;
        }
        return _.logical.toPhysical(scale_factor);
    }

    /// Convert to `PhysicalSizeF64` using `scale_factor`.
    pub fn toPhysicalF64(scale_factor: f64): PhysicalSizeF64 {
        if (_.space == PixelSpace.Physical) {
            return _.physical.castF64();
        }
        return _.logical.toPhysicalF64(scale_factor);
    }

    /// Clamp `input` between `min_size` and `max_size` in physical pixel space,
    /// returning a physical `Size`. Mirrors `dpi::Size::clamp`.
    pub static fn clamp(input: Size, min_size: Size, max_size: Size, scale_factor: f64): Size {
        const inp = input.toPhysicalF64(scale_factor);
        const lo = min_size.toPhysicalF64(scale_factor);
        const hi = max_size.toPhysicalF64(scale_factor);
        const w = clampF64(inp.width, lo.width, hi.width);
        const h = clampF64(inp.height, lo.height, hi.height);
        return Size.fromPhysical(PhysicalSize.fromF64(w, h));
    }

    pub fn eq(other: Size): bool {
        if (_.space != other.space) return false;
        if (_.space == PixelSpace.Physical) return _.physical.eq(other.physical);
        return _.logical.eq(other.logical);
    }
}

// ============================================================================
// 7. LogicalInsets & PhysicalInsets & Insets (1:1 parity with `dpi`)
// ============================================================================

/// The logical distance between the edges of two rectangles (`dpi::LogicalInsets<f64>`).
pub struct LogicalInsets {
    /// The distance to the top edge.
    pub top: f64,
    /// The distance to the left edge.
    pub left: f64,
    /// The distance to the bottom edge.
    pub bottom: f64,
    /// The distance to the right edge.
    pub right: f64,

    /// Create new `LogicalInsets`.
    pub static fn new(top: f64, left: f64, bottom: f64, right: f64): LogicalInsets {
        return LogicalInsets { top: top, left: left, bottom: bottom, right: right };
    }

    /// Convert from `PhysicalInsets` given `scale_factor`.
    pub static fn fromPhysical(physical: PhysicalInsets, scale_factor: f64): LogicalInsets {
        return physical.toLogical(scale_factor);
    }

    /// Convert to `PhysicalInsets` (rounded `u32`) using `scale_factor`.
    pub fn toPhysical(scale_factor: f64): PhysicalInsets {
        return PhysicalInsets {
            top: pixelFromF64ToU32(_.top * scale_factor),
            left: pixelFromF64ToU32(_.left * scale_factor),
            bottom: pixelFromF64ToU32(_.bottom * scale_factor),
            right: pixelFromF64ToU32(_.right * scale_factor),
        };
    }

    /// Checked conversion to `PhysicalInsets` validating `scale_factor`.
    pub fn tryToPhysical(scale_factor: f64): PhysicalInsets ! DpiError {
        if (!validateScaleFactor(scale_factor)) return DpiError.InvalidScaleFactor;
        return _.toPhysical(scale_factor);
    }

    pub fn eq(other: LogicalInsets): bool {
        return _.top == other.top
            && _.left == other.left
            && _.bottom == other.bottom
            && _.right == other.right;
    }
}

/// The physical distance between the edges of two rectangles (`dpi::PhysicalInsets<u32>`).
pub struct PhysicalInsets {
    /// The distance to the top edge.
    pub top: u32,
    /// The distance to the left edge.
    pub left: u32,
    /// The distance to the bottom edge.
    pub bottom: u32,
    /// The distance to the right edge.
    pub right: u32,

    /// Create new `PhysicalInsets`.
    pub static fn new(top: u32, left: u32, bottom: u32, right: u32): PhysicalInsets {
        return PhysicalInsets { top: top, left: left, bottom: bottom, right: right };
    }

    /// Convert from `LogicalInsets` given `scale_factor`.
    pub static fn fromLogical(logical: LogicalInsets, scale_factor: f64): PhysicalInsets {
        return logical.toPhysical(scale_factor);
    }

    /// Convert to `LogicalInsets` (`f64`) using `scale_factor`.
    pub fn toLogical(scale_factor: f64): LogicalInsets {
        return LogicalInsets {
            top: (_.top as f64) / scale_factor,
            left: (_.left as f64) / scale_factor,
            bottom: (_.bottom as f64) / scale_factor,
            right: (_.right as f64) / scale_factor,
        };
    }

    /// Checked conversion to `LogicalInsets` validating `scale_factor`.
    pub fn tryToLogical(scale_factor: f64): LogicalInsets ! DpiError {
        if (!validateScaleFactor(scale_factor)) return DpiError.InvalidScaleFactor;
        return _.toLogical(scale_factor);
    }

    pub fn eq(other: PhysicalInsets): bool {
        return _.top == other.top
            && _.left == other.left
            && _.bottom == other.bottom
            && _.right == other.right;
    }
}

/// Insets that are either physical (`PhysicalInsets`) or logical (`LogicalInsets`).
/// Mirrors `dpi::Insets`.
pub struct Insets {
    pub space: PixelSpace,
    pub physical: PhysicalInsets,
    pub logical: LogicalInsets,

    /// Construct `Insets` from `PhysicalInsets`.
    pub static fn fromPhysical(insets: PhysicalInsets): Insets {
        return Insets {
            space: PixelSpace.Physical,
            physical: insets,
            logical: LogicalInsets.new(0.0, 0.0, 0.0, 0.0),
        };
    }

    /// Construct `Insets` from `LogicalInsets`.
    pub static fn fromLogical(insets: LogicalInsets): Insets {
        return Insets {
            space: PixelSpace.Logical,
            physical: PhysicalInsets.new(0, 0, 0, 0),
            logical: insets,
        };
    }

    pub fn isPhysical(): bool { return _.space == PixelSpace.Physical; }
    pub fn isLogical(): bool { return _.space == PixelSpace.Logical; }

    /// Convert to `LogicalInsets` using `scale_factor`.
    pub fn toLogical(scale_factor: f64): LogicalInsets {
        if (_.space == PixelSpace.Physical) {
            return _.physical.toLogical(scale_factor);
        }
        return _.logical;
    }

    /// Convert to `PhysicalInsets` using `scale_factor`.
    pub fn toPhysical(scale_factor: f64): PhysicalInsets {
        if (_.space == PixelSpace.Physical) {
            return _.physical;
        }
        return _.logical.toPhysical(scale_factor);
    }

    pub fn eq(other: Insets): bool {
        if (_.space != other.space) return false;
        if (_.space == PixelSpace.Physical) return _.physical.eq(other.physical);
        return _.logical.eq(other.logical);
    }
}
