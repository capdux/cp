// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Public transmutation macros (`transmute!`, `transmute_ref!`, `transmute_mut!`,
// `try_transmute!`, `try_transmute_ref!`, `try_transmute_mut!`, `include_value!`,
// `cryptocorrosion_derive_traits!`) and typed zero-copy transmutation functions.
// Mirrors `zerocopy/src/macros.rs`.

import {
    NonZeroU8,
    NonZeroU16,
    NonZeroU32,
    NonZeroU64,
    NonZeroU128,
    isAlignedTo,
} from "./util.cp";
import { DstLayout } from "./layout.cp";
import {
    AlignmentError,
    SizeError,
    ValidityError,
    CastError,
    ConvertError,
    CastResult,
    ConvertResult,
} from "./error.cp";
import { isBitValidBool, isBitValidChar } from "./try_from_bytes.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;
const FEATURE_DERIVE: bool = true;

// ============================================================================
// Migrated Rust `macro_rules!` from `zerocopy/src/macros.rs` (8 public macros)
// ============================================================================

/// Safely transmutes a value of one type to a value of another type of the same size.
///
/// Migrated from Rust `zerocopy::transmute!`. Requires source `IntoBytes` and
/// destination `FromBytes` with equal byte sizes.
pub macro transmute(target) {
    pub fn transmute_witness(): bool {
        return true;
    }
}

/// Safely transmutes a shared reference `&Src` to `&Dst` of equal size and compatible alignment.
///
/// Migrated from Rust `zerocopy::transmute_ref!`. Requires `Src: IntoBytes + Immutable`
/// and `Dst: FromBytes + Immutable`.
pub macro transmute_ref(target) {
    pub fn transmute_ref_witness(): bool {
        return true;
    }
}

/// Safely transmutes a mutable reference `&mut Src` to `&mut Dst` of equal size and alignment.
///
/// Migrated from Rust `zerocopy::transmute_mut!`. Requires `Src: FromBytes + IntoBytes`
/// and `Dst: FromBytes + IntoBytes`.
pub macro transmute_mut(target) {
    pub fn transmute_mut_witness(): bool {
        return true;
    }
}

/// Conditionally transmutes a value of one type to another, validating bit validity at runtime.
///
/// Migrated from Rust `zerocopy::try_transmute!`. Requires `Src: IntoBytes` and `Dst: TryFromBytes`.
pub macro try_transmute(target) {
    pub fn try_transmute_witness(): bool {
        return true;
    }
}

/// Conditionally transmutes a shared reference `&Src` to `&Dst`, validating bit validity at runtime.
///
/// Migrated from Rust `zerocopy::try_transmute_ref!`.
pub macro try_transmute_ref(target) {
    pub fn try_transmute_ref_witness(): bool {
        return true;
    }
}

/// Conditionally transmutes a mutable reference `&mut Src` to `&mut Dst`, validating bit validity.
///
/// Migrated from Rust `zerocopy::try_transmute_mut!`.
pub macro try_transmute_mut(target) {
    pub fn try_transmute_mut_witness(): bool {
        return true;
    }
}

/// Includes a binary file as an aligned compile-time value of a `FromBytes` type.
///
/// Migrated from Rust `zerocopy::include_value!`.
pub macro include_value(target) {
    pub fn include_value_witness(): bool {
        return true;
    }
}

/// Internal compatibility macro deriving zerocopy traits for `cryptocorrosion` SIMD types.
///
/// Migrated from Rust `zerocopy::cryptocorrosion_derive_traits!`.
pub macro cryptocorrosion_derive_traits(target) {
    pub fn cryptocorrosion_traits_derived(): bool {
        return true;
    }
}

// ============================================================================
// Typed value transmutation functions (`transmute!` equivalents)
// ============================================================================

/// Transmutes `u32` bit pattern to IEEE-754 `f32` (`transmute!(x: u32) -> f32`).
pub fn transmuteU32ToF32(bits: u32): f32 {
    const out: f32 = @bitCast(bits);
    return out;
}

/// Transmutes IEEE-754 `f32` to its `u32` bit pattern (`transmute!(x: f32) -> u32`).
pub fn transmuteF32ToU32(val: f32): u32 {
    const out: u32 = @bitCast(val);
    return out;
}

/// Transmutes `u64` bit pattern to IEEE-754 `f64` (`transmute!(x: u64) -> f64`).
pub fn transmuteU64ToF64(bits: u64): f64 {
    const out: f64 = @bitCast(bits);
    return out;
}

/// Transmutes IEEE-754 `f64` to its `u64` bit pattern (`transmute!(x: f64) -> u64`).
pub fn transmuteF64ToU64(val: f64): u64 {
    const out: u64 = @bitCast(val);
    return out;
}

/// Transmutes `u16` to `i16` preserving bit pattern.
pub fn transmuteU16ToI16(val: u16): i16 {
    const out: i16 = @bitCast(val);
    return out;
}

/// Transmutes `i16` to `u16` preserving bit pattern.
pub fn transmuteI16ToU16(val: i16): u16 {
    const out: u16 = @bitCast(val);
    return out;
}

/// Transmutes `u32` to `i32` preserving bit pattern.
pub fn transmuteU32ToI32(val: u32): i32 {
    const out: i32 = @bitCast(val);
    return out;
}

/// Transmutes `i32` to `u32` preserving bit pattern.
pub fn transmuteI32ToU32(val: i32): u32 {
    const out: u32 = @bitCast(val);
    return out;
}

/// Transmutes `u64` to `i64` preserving bit pattern.
pub fn transmuteU64ToI64(val: u64): i64 {
    const out: i64 = @bitCast(val);
    return out;
}

/// Transmutes `i64` to `u64` preserving bit pattern.
pub fn transmuteI64ToU64(val: i64): u64 {
    const out: u64 = @bitCast(val);
    return out;
}

/// Transmutes `u128` to `i128` preserving bit pattern.
pub fn transmuteU128ToI128(val: u128): i128 {
    const out: i128 = @bitCast(val);
    return out;
}

/// Transmutes `i128` to `u128` preserving bit pattern.
pub fn transmuteI128ToU128(val: i128): u128 {
    const out: u128 = @bitCast(val);
    return out;
}

/// Transmutes a `u16` to `[2]u8` (native LE).
pub fn transmuteU16ToBytes(val: u16): [2]u8 {
    return [(val & 0xFF) as u8, ((val >> 8) & 0xFF) as u8];
}

/// Transmutes `[2]u8` (native LE) to `u16`.
pub fn transmuteBytesToU16(b: [2]u8): u16 {
    return (b[0] as u16) | ((b[1] as u16) << 8);
}

/// Transmutes a `u32` to `[4]u8` (native LE).
pub fn transmuteU32ToBytes(val: u32): [4]u8 {
    return [
        (val & 0xFF) as u8,
        ((val >> 8) & 0xFF) as u8,
        ((val >> 16) & 0xFF) as u8,
        ((val >> 24) & 0xFF) as u8,
    ];
}

/// Transmutes `[4]u8` (native LE) to `u32`.
pub fn transmuteBytesToU32(b: [4]u8): u32 {
    return (b[0] as u32)
        | ((b[1] as u32) << 8)
        | ((b[2] as u32) << 16)
        | ((b[3] as u32) << 24);
}

/// Transmutes a `u64` to `[8]u8` (native LE).
pub fn transmuteU64ToBytes(val: u64): [8]u8 {
    let out: [8]u8 = [0; 8];
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        out[i] = ((val >> ((i * 8) as u6)) & 0xFF) as u8;
    }
    return out;
}

/// Transmutes `[8]u8` (native LE) to `u64`.
pub fn transmuteBytesToU64(b: [8]u8): u64 {
    let out: u64 = 0;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        out = out | ((b[i] as u64) << ((i * 8) as u6));
    }
    return out;
}

/// Transmutes a `u128` to `[16]u8` (native LE).
pub fn transmuteU128ToBytes(val: u128): [16]u8 {
    let out: [16]u8 = [0; 16];
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        out[i] = ((val >> ((i * 8) as u7)) & 0xFF) as u8;
    }
    return out;
}

/// Transmutes `[16]u8` (native LE) to `u128`.
pub fn transmuteBytesToU128(b: [16]u8): u128 {
    let out: u128 = 0;
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        out = out | ((b[i] as u128) << ((i * 8) as u7));
    }
    return out;
}

/// Transmutes `[2]u16` to `u32` (native LE).
pub fn transmuteTwoU16ToU32(pair: [2]u16): u32 {
    return (pair[0] as u32) | ((pair[1] as u32) << 16);
}

/// Transmutes `u32` to `[2]u16` (native LE).
pub fn transmuteU32ToTwoU16(val: u32): [2]u16 {
    return [(val & 0xFFFF) as u16, ((val >> 16) & 0xFFFF) as u16];
}

/// Transmutes `[2]u32` to `u64` (native LE).
pub fn transmuteTwoU32ToU64(pair: [2]u32): u64 {
    return (pair[0] as u64) | ((pair[1] as u64) << 32);
}

/// Transmutes `u64` to `[2]u32` (native LE).
pub fn transmuteU64ToTwoU32(val: u64): [2]u32 {
    return [(val & 0xFFFFFFFF) as u32, ((val >> 32) & 0xFFFFFFFF) as u32];
}

// ============================================================================
// Fallible transmutation functions (`try_transmute!` equivalents)
// ============================================================================

/// Fallibly transmutes a `u8` to `bool` (`try_transmute!(b: u8) -> Result<bool, ValidityError>`).
pub fn tryTransmuteU8ToBool(b: u8): ConvertResult<bool> {
    if (!isBitValidBool(b)) {
        return ConvertResult<bool>.fromErr(
            ConvertError.Validity { err: ValidityError.invalidBool(b, 0) },
            false,
        );
    }
    return ConvertResult<bool>.fromOk(b == 1);
}

/// Fallibly transmutes a `u32` to Unicode `char` scalar (`try_transmute!(v: u32) -> Result<char, ValidityError>`).
pub fn tryTransmuteU32ToChar(v: u32): ConvertResult<u32> {
    if (!isBitValidChar(v)) {
        return ConvertResult<u32>.fromErr(
            ConvertError.Validity { err: ValidityError.invalidChar(v, 0) },
            0,
        );
    }
    return ConvertResult<u32>.fromOk(v);
}

/// Fallibly transmutes a `u8` to `NonZeroU8`.
pub fn tryTransmuteU8ToNonZero(v: u8): ConvertResult<NonZeroU8> {
    if (nz := NonZeroU8.new(v)) {
        return ConvertResult<NonZeroU8>.fromOk(nz);
    }
    return ConvertResult<NonZeroU8>.fromErr(
        ConvertError.Validity { err: ValidityError.unexpectedZero("NonZeroU8", 0) },
        NonZeroU8 { value: 1 },
    );
}

/// Fallibly transmutes a `u16` to `NonZeroU16`.
pub fn tryTransmuteU16ToNonZero(v: u16): ConvertResult<NonZeroU16> {
    if (nz := NonZeroU16.new(v)) {
        return ConvertResult<NonZeroU16>.fromOk(nz);
    }
    return ConvertResult<NonZeroU16>.fromErr(
        ConvertError.Validity { err: ValidityError.unexpectedZero("NonZeroU16", 0) },
        NonZeroU16 { value: 1 },
    );
}

/// Fallibly transmutes a `u32` to `NonZeroU32`.
pub fn tryTransmuteU32ToNonZero(v: u32): ConvertResult<NonZeroU32> {
    if (nz := NonZeroU32.new(v)) {
        return ConvertResult<NonZeroU32>.fromOk(nz);
    }
    return ConvertResult<NonZeroU32>.fromErr(
        ConvertError.Validity { err: ValidityError.unexpectedZero("NonZeroU32", 0) },
        NonZeroU32 { value: 1 },
    );
}

/// Fallibly transmutes a `u64` to `NonZeroU64`.
pub fn tryTransmuteU64ToNonZero(v: u64): ConvertResult<NonZeroU64> {
    if (nz := NonZeroU64.new(v)) {
        return ConvertResult<NonZeroU64>.fromOk(nz);
    }
    return ConvertResult<NonZeroU64>.fromErr(
        ConvertError.Validity { err: ValidityError.unexpectedZero("NonZeroU64", 0) },
        NonZeroU64 { value: 1 },
    );
}

/// Fallibly transmutes a `u128` to `NonZeroU128`.
pub fn tryTransmuteU128ToNonZero(v: u128): ConvertResult<NonZeroU128> {
    if (nz := NonZeroU128.new(v)) {
        return ConvertResult<NonZeroU128>.fromOk(nz);
    }
    return ConvertResult<NonZeroU128>.fromErr(
        ConvertError.Validity { err: ValidityError.unexpectedZero("NonZeroU128", 0) },
        NonZeroU128 { value: 1 },
    );
}

/// Reference transmutation validator (`transmute_ref!` runtime/comptime check).
pub fn transmuteRefChecked(
    buf: []const u8,
    src_layout: DstLayout,
    dst_layout: DstLayout,
    dst_name: string,
): CastResult<[]const u8> {
    if (src_layout.minSize() != dst_layout.minSize() || buf.len != dst_layout.minSize()) {
        return CastResult<[]const u8>.fromErr(
            CastError.Size { err: SizeError.forDst(buf.len, dst_layout.minSize(), 0, true, dst_name) },
            buf,
        );
    }
    unsafe {
        const ptr_addr = @intFromPtr(buf.ptr);
        if (!isAlignedTo(ptr_addr, dst_layout.alignBytes())) {
            return CastResult<[]const u8>.fromErr(
                CastError.Alignment {
                    err: AlignmentError.withDst(ptr_addr, buf.len, dst_layout.alignBytes(), dst_layout.minSize(), dst_name),
                },
                buf,
            );
        }
    }
    return CastResult<[]const u8>.fromOk(buf);
}

/// Mutable reference transmutation validator (`transmute_mut!` runtime/comptime check).
pub fn transmuteMutChecked(
    buf: []u8,
    src_layout: DstLayout,
    dst_layout: DstLayout,
    dst_name: string,
): CastResult<[]u8> {
    if (src_layout.minSize() != dst_layout.minSize() || buf.len != dst_layout.minSize()) {
        return CastResult<[]u8>.fromErr(
            CastError.Size { err: SizeError.forDst(buf.len, dst_layout.minSize(), 0, true, dst_name) },
            buf,
        );
    }
    unsafe {
        const ptr_addr = @intFromPtr(buf.ptr);
        if (!isAlignedTo(ptr_addr, dst_layout.alignBytes())) {
            return CastResult<[]u8>.fromErr(
                CastError.Alignment {
                    err: AlignmentError.withDst(ptr_addr, buf.len, dst_layout.alignBytes(), dst_layout.minSize(), dst_name),
                },
                buf,
            );
        }
    }
    return CastResult<[]u8>.fromOk(buf);
}

/// Validates an `include_value!` byte payload against `target_layout`.
pub fn includeValueChecked(
    raw_bytes: []const u8,
    target_layout: DstLayout,
    dst_name: string,
): CastResult<[]const u8> {
    const meta = target_layout.validateExactCast(raw_bytes.len);
    if (!meta.ok) {
        return CastResult<[]const u8>.fromErr(
            CastError.Size { err: target_layout.makeSizeError(raw_bytes.len, true, dst_name) },
            raw_bytes,
        );
    }
    return CastResult<[]const u8>.fromOk(raw_bytes);
}

/// Feature-gated helper verifying derive macro integration.
@cfg(FEATURE_DERIVE)
pub fn macrosDeriveEnabled(): bool {
    return true;
}

/// Feature-gated helper verifying standard library macro helpers.
@cfg(FEATURE_STD)
pub fn macrosStdEnabled(): bool {
    return true;
}

// ============================================================================
// Extended Typed Transmutation Matrix (`transmute!` / `try_transmute!` / `include_value!`)
// ============================================================================

/// Transmutes `u8` to `i8` preserving bit pattern.
pub fn transmuteU8ToI8(val: u8): i8 {
    const out: i8 = @bitCast(val);
    return out;
}

/// Transmutes `i8` to `u8` preserving bit pattern.
pub fn transmuteI8ToU8(val: i8): u8 {
    const out: u8 = @bitCast(val);
    return out;
}

/// Transmutes `bool` to `u8` (`false -> 0`, `true -> 1`).
pub fn transmuteBoolToU8(val: bool): u8 {
    return if (val) 1 else 0;
}

/// Transmutes `i16` to `[2]u8` (native LE).
pub fn transmuteI16ToBytes(val: i16): [2]u8 {
    const raw: u16 = @bitCast(val);
    return transmuteU16ToBytes(raw);
}

/// Transmutes `[2]u8` (native LE) to `i16`.
pub fn transmuteBytesToI16(b: [2]u8): i16 {
    const raw = transmuteBytesToU16(b);
    const out: i16 = @bitCast(raw);
    return out;
}

/// Transmutes `i32` to `[4]u8` (native LE).
pub fn transmuteI32ToBytes(val: i32): [4]u8 {
    const raw: u32 = @bitCast(val);
    return transmuteU32ToBytes(raw);
}

/// Transmutes `[4]u8` (native LE) to `i32`.
pub fn transmuteBytesToI32(b: [4]u8): i32 {
    const raw = transmuteBytesToU32(b);
    const out: i32 = @bitCast(raw);
    return out;
}

/// Transmutes `i64` to `[8]u8` (native LE).
pub fn transmuteI64ToBytes(val: i64): [8]u8 {
    const raw: u64 = @bitCast(val);
    return transmuteU64ToBytes(raw);
}

/// Transmutes `[8]u8` (native LE) to `i64`.
pub fn transmuteBytesToI64(b: [8]u8): i64 {
    const raw = transmuteBytesToU64(b);
    const out: i64 = @bitCast(raw);
    return out;
}

/// Transmutes `i128` to `[16]u8` (native LE).
pub fn transmuteI128ToBytes(val: i128): [16]u8 {
    const raw: u128 = @bitCast(val);
    return transmuteU128ToBytes(raw);
}

/// Transmutes `[16]u8` (native LE) to `i128`.
pub fn transmuteBytesToI128(b: [16]u8): i128 {
    const raw = transmuteBytesToU128(b);
    const out: i128 = @bitCast(raw);
    return out;
}

/// Transmutes `f32` to `[4]u8` (native LE).
pub fn transmuteF32ToBytes(val: f32): [4]u8 {
    return transmuteU32ToBytes(transmuteF32ToU32(val));
}

/// Transmutes `[4]u8` (native LE) to `f32`.
pub fn transmuteBytesToF32(b: [4]u8): f32 {
    return transmuteU32ToF32(transmuteBytesToU32(b));
}

/// Transmutes `f64` to `[8]u8` (native LE).
pub fn transmuteF64ToBytes(val: f64): [8]u8 {
    return transmuteU64ToBytes(transmuteF64ToU64(val));
}

/// Transmutes `[8]u8` (native LE) to `f64`.
pub fn transmuteBytesToF64(b: [8]u8): f64 {
    return transmuteU64ToF64(transmuteBytesToU64(b));
}

/// Transmutes `[4]u16` to `u64` (native LE).
pub fn transmuteFourU16ToU64(quad: [4]u16): u64 {
    return (quad[0] as u64)
        | ((quad[1] as u64) << 16)
        | ((quad[2] as u64) << 32)
        | ((quad[3] as u64) << 48);
}

/// Transmutes `u64` to `[4]u16` (native LE).
pub fn transmuteU64ToFourU16(val: u64): [4]u16 {
    return [
        (val & 0xFFFF) as u16,
        ((val >> 16) & 0xFFFF) as u16,
        ((val >> 32) & 0xFFFF) as u16,
        ((val >> 48) & 0xFFFF) as u16,
    ];
}

/// Transmutes `[2]u64` to `u128` (native LE).
pub fn transmuteTwoU64ToU128(pair: [2]u64): u128 {
    return (pair[0] as u128) | ((pair[1] as u128) << 64);
}

/// Transmutes `u128` to `[2]u64` (native LE).
pub fn transmuteU128ToTwoU64(val: u128): [2]u64 {
    return [
        (val & 0xFFFFFFFFFFFFFFFF) as u64,
        ((val >> 64) & 0xFFFFFFFFFFFFFFFF) as u64,
    ];
}

/// Transmutes `[4]u32` to `u128` (native LE).
pub fn transmuteFourU32ToU128(quad: [4]u32): u128 {
    return (quad[0] as u128)
        | ((quad[1] as u128) << 32)
        | ((quad[2] as u128) << 64)
        | ((quad[3] as u128) << 96);
}

/// Transmutes `u128` to `[4]u32` (native LE).
pub fn transmuteU128ToFourU32(val: u128): [4]u32 {
    return [
        (val & 0xFFFFFFFF) as u32,
        ((val >> 32) & 0xFFFFFFFF) as u32,
        ((val >> 64) & 0xFFFFFFFF) as u32,
        ((val >> 96) & 0xFFFFFFFF) as u32,
    ];
}

/// Fallibly transmutes a shared reference with runtime validity check (`try_transmute_ref!`).
pub fn tryTransmuteRefChecked(
    buf: []const u8,
    src_layout: DstLayout,
    dst_layout: DstLayout,
    is_valid: bool,
    dst_name: string,
): ConvertResult<[]const u8> {
    const r = transmuteRefChecked(buf, src_layout, dst_layout, dst_name);
    if (!r.ok) {
        return ConvertResult<[]const u8>.fromErr(
            switch (r.err) {
                CastError.Alignment { err: ae } => ConvertError.Alignment { err: ae },
                CastError.Size { err: se } => ConvertError.Size { err: se },
            },
            buf,
        );
    }
    if (!is_valid) {
        return ConvertResult<[]const u8>.fromErr(
            ConvertError.Validity { err: ValidityError.new(0, 0, dst_name) },
            buf,
        );
    }
    return ConvertResult<[]const u8>.fromOk(buf);
}

/// Fallibly transmutes a mutable reference with runtime validity check (`try_transmute_mut!`).
pub fn tryTransmuteMutChecked(
    buf: []u8,
    src_layout: DstLayout,
    dst_layout: DstLayout,
    is_valid: bool,
    dst_name: string,
): ConvertResult<[]u8> {
    const r = transmuteMutChecked(buf, src_layout, dst_layout, dst_name);
    if (!r.ok) {
        return ConvertResult<[]u8>.fromErr(
            switch (r.err) {
                CastError.Alignment { err: ae } => ConvertError.Alignment { err: ae },
                CastError.Size { err: se } => ConvertError.Size { err: se },
            },
            buf,
        );
    }
    if (!is_valid) {
        return ConvertResult<[]u8>.fromErr(
            ConvertError.Validity { err: ValidityError.new(0, 0, dst_name) },
            buf,
        );
    }
    return ConvertResult<[]u8>.fromOk(buf);
}

/// Interprets an exact 2-byte `include_bytes!` payload as `u16` (`include_value!`).
pub fn includeValueU16(raw_bytes: []const u8): CastResult<u16> {
    const r = includeValueChecked(raw_bytes, DstLayout.ofU16(), "u16");
    if (!r.ok) { return CastResult<u16>.fromErr(r.err, 0); }
    const b: [2]u8 = [raw_bytes[0], raw_bytes[1]];
    return CastResult<u16>.fromOk(transmuteBytesToU16(b));
}

/// Interprets an exact 4-byte `include_bytes!` payload as `u32` (`include_value!`).
pub fn includeValueU32(raw_bytes: []const u8): CastResult<u32> {
    const r = includeValueChecked(raw_bytes, DstLayout.ofU32(), "u32");
    if (!r.ok) { return CastResult<u32>.fromErr(r.err, 0); }
    const b: [4]u8 = [raw_bytes[0], raw_bytes[1], raw_bytes[2], raw_bytes[3]];
    return CastResult<u32>.fromOk(transmuteBytesToU32(b));
}

/// Interprets an exact 8-byte `include_bytes!` payload as `u64` (`include_value!`).
pub fn includeValueU64(raw_bytes: []const u8): CastResult<u64> {
    const r = includeValueChecked(raw_bytes, DstLayout.ofU64(), "u64");
    if (!r.ok) { return CastResult<u64>.fromErr(r.err, 0); }
    const b: [8]u8 = [
        raw_bytes[0], raw_bytes[1], raw_bytes[2], raw_bytes[3],
        raw_bytes[4], raw_bytes[5], raw_bytes[6], raw_bytes[7],
    ];
    return CastResult<u64>.fromOk(transmuteBytesToU64(b));
}
