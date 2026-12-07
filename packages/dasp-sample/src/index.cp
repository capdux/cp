// Source: crates.io/dasp_sample@0.11.0 (https://github.com/rustaudio/sample.git, MIT OR Apache-2.0) | Upstream LOC: 1334 -> CP LOC: 1106 (82.9%)
//
// Digital audio PCM sample abstractions, equilibrium/identity constants,
// amplitude arithmetic (`addAmp`, `mulAmp`, `amplify`), and full lossless/scaling
// conversions across i8, u8, i16, u16, I24, U24, i32, u32, I48, U48, i64, u64, f32, f64.

const std = @import("std");
import * as types_mod from "./types.cp";
import * as conv_mod from "./conv.cp";

pub const I11 = types_mod.I11;
pub const U11 = types_mod.U11;
pub const I20 = types_mod.I20;
pub const U20 = types_mod.U20;
pub const I24 = types_mod.I24;
pub const U24 = types_mod.U24;
pub const I48 = types_mod.I48;
pub const U48 = types_mod.U48;

pub const conv = conv_mod;

// ---------------------------------------------------------------------------
// Equilibrium & Identity Constants (mirroring `Sample::EQUILIBRIUM` / `IDENTITY`)
// ---------------------------------------------------------------------------

pub const EQUILIBRIUM_I8: i8 = 0;
pub const EQUILIBRIUM_I16: i16 = 0;
pub const EQUILIBRIUM_I32: i32 = 0;
pub const EQUILIBRIUM_I64: i64 = 0;
pub const EQUILIBRIUM_U8: u8 = 128;
pub const EQUILIBRIUM_U16: u16 = 32768;
pub const EQUILIBRIUM_U32: u32 = 2147483648;
pub const EQUILIBRIUM_U64: u64 = 9223372036854775808;
pub const EQUILIBRIUM_F32: f32 = 0.0;
pub const EQUILIBRIUM_F64: f64 = 0.0;

pub const IDENTITY_F32: f32 = 1.0;
pub const IDENTITY_F64: f64 = 1.0;

/// Returns the equilibrium value for any supported PCM sample type `T`.
pub fn equilibrium(comptime T: type): T {
    if (T == i8) return EQUILIBRIUM_I8;
    if (T == i16) return EQUILIBRIUM_I16;
    if (T == I24) return I24.equilibrium();
    if (T == i32) return EQUILIBRIUM_I32;
    if (T == I48) return I48.equilibrium();
    if (T == i64) return EQUILIBRIUM_I64;
    if (T == u8) return EQUILIBRIUM_U8;
    if (T == u16) return EQUILIBRIUM_U16;
    if (T == U24) return U24.equilibrium();
    if (T == u32) return EQUILIBRIUM_U32;
    if (T == U48) return U48.equilibrium();
    if (T == u64) return EQUILIBRIUM_U64;
    if (T == f32) return EQUILIBRIUM_F32;
    if (T == f64) return EQUILIBRIUM_F64;
    @compileError("Unsupported dasp_sample type");
}

/// Returns the associated `Signed` sample type for `T` (mirrors `Sample::Signed`).
pub fn SignedType(comptime T: type): type {
    if (T == i8 || T == u8) return i8;
    if (T == i16 || T == u16) return i16;
    if (T == I24) return I24;
    if (T == i32 || T == U24 || T == u32) return i32;
    if (T == I48) return I48;
    if (T == i64 || T == U48 || T == u64) return i64;
    if (T == f32) return f32;
    if (T == f64) return f64;
    @compileError("Unsupported dasp_sample type");
}

/// Returns the associated `Float` sample type for `T` (mirrors `Sample::Float`).
pub fn FloatType(comptime T: type): type {
    if (T == I48 || T == i64 || T == U48 || T == u64 || T == f64) return f64;
    return f32;
}

// ---------------------------------------------------------------------------
// Generic FromSample / ToSample Conversion Dispatch
// ---------------------------------------------------------------------------

/// Converts sample `s` of type `Src` to target sample type `Dst` (mirrors `ToSample` / `FromSample`).
pub fn toSample(comptime Dst: type, s: anytype): Dst {
    const Src = @TypeOf(s);
    if (Src == Dst) return s;

    if (Src == i8) {
        if (Dst == i16) return conv_mod.i8ToI16(s);
        if (Dst == I24) return conv_mod.i8ToI24(s);
        if (Dst == i32) return conv_mod.i8ToI32(s);
        if (Dst == I48) return conv_mod.i8ToI48(s);
        if (Dst == i64) return conv_mod.i8ToI64(s);
        if (Dst == u8) return conv_mod.i8ToU8(s);
        if (Dst == u16) return conv_mod.i8ToU16(s);
        if (Dst == U24) return conv_mod.i8ToU24(s);
        if (Dst == u32) return conv_mod.i8ToU32(s);
        if (Dst == U48) return conv_mod.i8ToU48(s);
        if (Dst == u64) return conv_mod.i8ToU64(s);
        if (Dst == f32) return conv_mod.i8ToF32(s);
        if (Dst == f64) return conv_mod.i8ToF64(s);
    }
    if (Src == i16) {
        if (Dst == i8) return conv_mod.i16ToI8(s);
        if (Dst == I24) return conv_mod.i16ToI24(s);
        if (Dst == i32) return conv_mod.i16ToI32(s);
        if (Dst == I48) return conv_mod.i16ToI48(s);
        if (Dst == i64) return conv_mod.i16ToI64(s);
        if (Dst == u8) return conv_mod.i16ToU8(s);
        if (Dst == u16) return conv_mod.i16ToU16(s);
        if (Dst == U24) return conv_mod.i16ToU24(s);
        if (Dst == u32) return conv_mod.i16ToU32(s);
        if (Dst == U48) return conv_mod.i16ToU48(s);
        if (Dst == u64) return conv_mod.i16ToU64(s);
        if (Dst == f32) return conv_mod.i16ToF32(s);
        if (Dst == f64) return conv_mod.i16ToF64(s);
    }
    if (Src == I24) {
        if (Dst == i8) return conv_mod.i24ToI8(s);
        if (Dst == i16) return conv_mod.i24ToI16(s);
        if (Dst == i32) return conv_mod.i24ToI32(s);
        if (Dst == I48) return conv_mod.i24ToI48(s);
        if (Dst == i64) return conv_mod.i24ToI64(s);
        if (Dst == u8) return conv_mod.i24ToU8(s);
        if (Dst == u16) return conv_mod.i24ToU16(s);
        if (Dst == U24) return conv_mod.i24ToU24(s);
        if (Dst == u32) return conv_mod.i24ToU32(s);
        if (Dst == U48) return conv_mod.i24ToU48(s);
        if (Dst == u64) return conv_mod.i24ToU64(s);
        if (Dst == f32) return conv_mod.i24ToF32(s);
        if (Dst == f64) return conv_mod.i24ToF64(s);
    }
    if (Src == i32) {
        if (Dst == i8) return conv_mod.i32ToI8(s);
        if (Dst == i16) return conv_mod.i32ToI16(s);
        if (Dst == I24) return conv_mod.i32ToI24(s);
        if (Dst == I48) return conv_mod.i32ToI48(s);
        if (Dst == i64) return conv_mod.i32ToI64(s);
        if (Dst == u8) return conv_mod.i32ToU8(s);
        if (Dst == u16) return conv_mod.i32ToU16(s);
        if (Dst == U24) return conv_mod.i32ToU24(s);
        if (Dst == u32) return conv_mod.i32ToU32(s);
        if (Dst == U48) return conv_mod.i32ToU48(s);
        if (Dst == u64) return conv_mod.i32ToU64(s);
        if (Dst == f32) return conv_mod.i32ToF32(s);
        if (Dst == f64) return conv_mod.i32ToF64(s);
    }
    if (Src == I48) {
        if (Dst == i8) return conv_mod.i48ToI8(s);
        if (Dst == i16) return conv_mod.i48ToI16(s);
        if (Dst == I24) return conv_mod.i48ToI24(s);
        if (Dst == i32) return conv_mod.i48ToI32(s);
        if (Dst == i64) return conv_mod.i48ToI64(s);
        if (Dst == u8) return conv_mod.i48ToU8(s);
        if (Dst == u16) return conv_mod.i48ToU16(s);
        if (Dst == U24) return conv_mod.i48ToU24(s);
        if (Dst == u32) return conv_mod.i48ToU32(s);
        if (Dst == U48) return conv_mod.i48ToU48(s);
        if (Dst == u64) return conv_mod.i48ToU64(s);
        if (Dst == f32) return conv_mod.i48ToF32(s);
        if (Dst == f64) return conv_mod.i48ToF64(s);
    }
    if (Src == i64) {
        if (Dst == i8) return conv_mod.i64ToI8(s);
        if (Dst == i16) return conv_mod.i64ToI16(s);
        if (Dst == I24) return conv_mod.i64ToI24(s);
        if (Dst == i32) return conv_mod.i64ToI32(s);
        if (Dst == I48) return conv_mod.i64ToI48(s);
        if (Dst == u8) return conv_mod.i64ToU8(s);
        if (Dst == u16) return conv_mod.i64ToU16(s);
        if (Dst == U24) return conv_mod.i64ToU24(s);
        if (Dst == u32) return conv_mod.i64ToU32(s);
        if (Dst == U48) return conv_mod.i64ToU48(s);
        if (Dst == u64) return conv_mod.i64ToU64(s);
        if (Dst == f32) return conv_mod.i64ToF32(s);
        if (Dst == f64) return conv_mod.i64ToF64(s);
    }
    if (Src == u8) {
        if (Dst == i8) return conv_mod.u8ToI8(s);
        if (Dst == i16) return conv_mod.u8ToI16(s);
        if (Dst == I24) return conv_mod.u8ToI24(s);
        if (Dst == i32) return conv_mod.u8ToI32(s);
        if (Dst == I48) return conv_mod.u8ToI48(s);
        if (Dst == i64) return conv_mod.u8ToI64(s);
        if (Dst == u16) return conv_mod.u8ToU16(s);
        if (Dst == U24) return conv_mod.u8ToU24(s);
        if (Dst == u32) return conv_mod.u8ToU32(s);
        if (Dst == U48) return conv_mod.u8ToU48(s);
        if (Dst == u64) return conv_mod.u8ToU64(s);
        if (Dst == f32) return conv_mod.u8ToF32(s);
        if (Dst == f64) return conv_mod.u8ToF64(s);
    }
    if (Src == u16) {
        if (Dst == i8) return conv_mod.u16ToI8(s);
        if (Dst == i16) return conv_mod.u16ToI16(s);
        if (Dst == I24) return conv_mod.u16ToI24(s);
        if (Dst == i32) return conv_mod.u16ToI32(s);
        if (Dst == I48) return conv_mod.u16ToI48(s);
        if (Dst == i64) return conv_mod.u16ToI64(s);
        if (Dst == u8) return conv_mod.u16ToU8(s);
        if (Dst == U24) return conv_mod.u16ToU24(s);
        if (Dst == u32) return conv_mod.u16ToU32(s);
        if (Dst == U48) return conv_mod.u16ToU48(s);
        if (Dst == u64) return conv_mod.u16ToU64(s);
        if (Dst == f32) return conv_mod.u16ToF32(s);
        if (Dst == f64) return conv_mod.u16ToF64(s);
    }
    if (Src == U24) {
        if (Dst == i8) return conv_mod.u24ToI8(s);
        if (Dst == i16) return conv_mod.u24ToI16(s);
        if (Dst == I24) return conv_mod.u24ToI24(s);
        if (Dst == i32) return conv_mod.u24ToI32(s);
        if (Dst == I48) return conv_mod.u24ToI48(s);
        if (Dst == i64) return conv_mod.u24ToI64(s);
        if (Dst == u8) return conv_mod.u24ToU8(s);
        if (Dst == u16) return conv_mod.u24ToU16(s);
        if (Dst == u32) return conv_mod.u24ToU32(s);
        if (Dst == U48) return conv_mod.u24ToU48(s);
        if (Dst == u64) return conv_mod.u24ToU64(s);
        if (Dst == f32) return conv_mod.u24ToF32(s);
        if (Dst == f64) return conv_mod.u24ToF64(s);
    }
    if (Src == u32) {
        if (Dst == i8) return conv_mod.u32ToI8(s);
        if (Dst == i16) return conv_mod.u32ToI16(s);
        if (Dst == I24) return conv_mod.u32ToI24(s);
        if (Dst == i32) return conv_mod.u32ToI32(s);
        if (Dst == I48) return conv_mod.u32ToI48(s);
        if (Dst == i64) return conv_mod.u32ToI64(s);
        if (Dst == u8) return conv_mod.u32ToU8(s);
        if (Dst == u16) return conv_mod.u32ToU16(s);
        if (Dst == U24) return conv_mod.u32ToU24(s);
        if (Dst == U48) return conv_mod.u32ToU48(s);
        if (Dst == u64) return conv_mod.u32ToU64(s);
        if (Dst == f32) return conv_mod.u32ToF32(s);
        if (Dst == f64) return conv_mod.u32ToF64(s);
    }
    if (Src == U48) {
        if (Dst == i8) return conv_mod.u48ToI8(s);
        if (Dst == i16) return conv_mod.u48ToI16(s);
        if (Dst == I24) return conv_mod.u48ToI24(s);
        if (Dst == i32) return conv_mod.u48ToI32(s);
        if (Dst == I48) return conv_mod.u48ToI48(s);
        if (Dst == i64) return conv_mod.u48ToI64(s);
        if (Dst == u8) return conv_mod.u48ToU8(s);
        if (Dst == u16) return conv_mod.u48ToU16(s);
        if (Dst == U24) return conv_mod.u48ToU24(s);
        if (Dst == u32) return conv_mod.u48ToU32(s);
        if (Dst == u64) return conv_mod.u48ToU64(s);
        if (Dst == f32) return conv_mod.u48ToF32(s);
        if (Dst == f64) return conv_mod.u48ToF64(s);
    }
    if (Src == u64) {
        if (Dst == i8) return conv_mod.u64ToI8(s);
        if (Dst == i16) return conv_mod.u64ToI16(s);
        if (Dst == I24) return conv_mod.u64ToI24(s);
        if (Dst == i32) return conv_mod.u64ToI32(s);
        if (Dst == I48) return conv_mod.u64ToI48(s);
        if (Dst == i64) return conv_mod.u64ToI64(s);
        if (Dst == u8) return conv_mod.u64ToU8(s);
        if (Dst == u16) return conv_mod.u64ToU16(s);
        if (Dst == U24) return conv_mod.u64ToU24(s);
        if (Dst == u32) return conv_mod.u64ToU32(s);
        if (Dst == U48) return conv_mod.u64ToU48(s);
        if (Dst == f32) return conv_mod.u64ToF32(s);
        if (Dst == f64) return conv_mod.u64ToF64(s);
    }
    if (Src == f32) {
        if (Dst == i8) return conv_mod.f32ToI8(s);
        if (Dst == i16) return conv_mod.f32ToI16(s);
        if (Dst == I24) return conv_mod.f32ToI24(s);
        if (Dst == i32) return conv_mod.f32ToI32(s);
        if (Dst == I48) return conv_mod.f32ToI48(s);
        if (Dst == i64) return conv_mod.f32ToI64(s);
        if (Dst == u8) return conv_mod.f32ToU8(s);
        if (Dst == u16) return conv_mod.f32ToU16(s);
        if (Dst == U24) return conv_mod.f32ToU24(s);
        if (Dst == u32) return conv_mod.f32ToU32(s);
        if (Dst == U48) return conv_mod.f32ToU48(s);
        if (Dst == u64) return conv_mod.f32ToU64(s);
        if (Dst == f64) return conv_mod.f32ToF64(s);
    }
    if (Src == f64) {
        if (Dst == i8) return conv_mod.f64ToI8(s);
        if (Dst == i16) return conv_mod.f64ToI16(s);
        if (Dst == I24) return conv_mod.f64ToI24(s);
        if (Dst == i32) return conv_mod.f64ToI32(s);
        if (Dst == I48) return conv_mod.f64ToI48(s);
        if (Dst == i64) return conv_mod.f64ToI64(s);
        if (Dst == u8) return conv_mod.f64ToU8(s);
        if (Dst == u16) return conv_mod.f64ToU16(s);
        if (Dst == U24) return conv_mod.f64ToU24(s);
        if (Dst == u32) return conv_mod.f64ToU32(s);
        if (Dst == U48) return conv_mod.f64ToU48(s);
        if (Dst == u64) return conv_mod.f64ToU64(s);
        if (Dst == f32) return conv_mod.f64ToF32(s);
    }
    @compileError("Unsupported dasp_sample conversion");
}

/// Alias for `toSample` matching Rust `Sample::from_sample` / `FromSample`.
pub fn fromSample(comptime Dst: type, s: anytype): Dst {
    return toSample(Dst, s);
}

/// Converts `s` to its associated `Signed` sample type.
pub fn toSignedSample(s: anytype): SignedType(@TypeOf(s)) {
    return toSample(SignedType(@TypeOf(s)), s);
}

/// Converts `s` to its associated `Float` sample type.
pub fn toFloatSample(s: anytype): FloatType(@TypeOf(s)) {
    return toSample(FloatType(@TypeOf(s)), s);
}

// ---------------------------------------------------------------------------
// Amplitude Math Operations (`addAmp`, `mulAmp`, `amplify`, `sampleSqrt`)
// ---------------------------------------------------------------------------

/// Offsets the amplitude of `s` by `amp` (in `SignedType(@TypeOf(s))`).
/// Correctly handles unsigned PCM formats by converting through `SignedType`.
pub fn addAmp(s: anytype, amp: SignedType(@TypeOf(s))): @TypeOf(s) {
    const T = @TypeOf(s);
    const S = SignedType(T);
    const self_s: S = toSample(S, s);
    if (S == I24 || S == I48) {
        return toSample(T, self_s.add(amp));
    }
    return toSample(T, self_s + amp);
}

/// Multiplies (scales) the amplitude of `s` by float multiplier `amp`.
/// `amp == 0.0` yields `equilibrium(T)`; `amp == 1.0` preserves `s`.
pub fn mulAmp(s: anytype, amp: FloatType(@TypeOf(s))): @TypeOf(s) {
    const T = @TypeOf(s);
    const F = FloatType(T);
    const self_f: F = toSample(F, s);
    return toSample(T, self_f * amp);
}

/// Alias for `mulAmp` (scales audio sample amplitude by `gain`).
pub fn amplify(s: anytype, gain: FloatType(@TypeOf(s))): @TypeOf(s) {
    return mulAmp(s, gain);
}

/// Computes the square root of a floating-point sample (`f32` or `f64`).
pub fn sampleSqrt(s: anytype): @TypeOf(s) {
    return @sqrt(s);
}

/// Converts a slice of PCM samples of type `Src` into an output slice of type `Dst`.
pub fn convertSlice(comptime Src: type, comptime Dst: type, src: []const Src, dst: []Dst) {
    const n = if (src.len < dst.len) src.len else dst.len;
    for (i of 0..n) {
        dst[i] = toSample(Dst, src[i]);
    }
}

/// Applies gain amplification in-place across a buffer of PCM samples.
pub fn amplifySlice(comptime T: type, buf: []T, gain: FloatType(T)) {
    const F = FloatType(T);
    for (i of 0..buf.len) {
        buf[i] = toSample(T, toSample(F, buf[i]) * gain);
    }
}

/// Mixes (sums) `src` into `dst` in-place via `addAmp`.
pub fn mixSlice(comptime T: type, dst: []T, src: []const T) {
    const S = SignedType(T);
    const n = if (dst.len < src.len) dst.len else src.len;
    for (i of 0..n) {
        const a: S = toSample(S, dst[i]);
        const b: S = toSample(S, src[i]);
        dst[i] = if (S == I24 || S == I48) toSample(T, a.add(b)) else toSample(T, a + b);
    }
}

/// Computes the Root-Mean-Square (RMS) amplitude of a PCM sample buffer as `f64`.
pub fn rmsAmplitude(comptime T: type, buf: []const T): f64 {
    if (buf.len == 0) return 0.0;
    let sum_sq: f64 = 0.0;
    for (i of 0..buf.len) {
        const f = toSample(f64, buf[i]);
        sum_sq += f * f;
    }
    return @sqrt(sum_sq / @as(f64, @floatFromInt(buf.len)));
}
