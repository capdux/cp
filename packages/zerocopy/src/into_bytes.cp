// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// `IntoBytes` and `Unaligned` serialization, byte-view, and write_to_prefix/suffix helpers.
// Mirrors `zerocopy/src/lib.rs` (`IntoBytes` & `Unaligned` methods).

import { copyBytes, zeroBytes } from "./util.cp";
import { SizeError, SizeResult } from "./error.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

/// Copies `src` into `dst` requiring exact length equality (`IntoBytes::write_to`).
pub fn writeToExact(src: []const u8, dst: []u8): SizeResult<usize> {
    if (dst.len != src.len) {
        return SizeResult<usize>.fromErr(
            SizeError.forDst(dst.len, src.len, 0, true, "IntoBytes"),
            0,
        );
    }
    * = copyBytes(dst, src);
    return SizeResult<usize>.fromOk(src.len);
}

/// Copies `src` into the prefix of `dst` and returns the remaining tail slice
/// (`IntoBytes::write_to_prefix`).
pub fn writeToPrefixChecked(src: []const u8, dst: []u8): SizeResult<[]u8> {
    const empty: []u8 = [];
    if (dst.len < src.len) {
        return SizeResult<[]u8>.fromErr(
            SizeError.forDst(dst.len, src.len, 0, false, "IntoBytes"),
            empty,
        );
    }
    * = copyBytes(dst, src);
    return SizeResult<[]u8>.fromOk(dst[src.len..dst.len]);
}

/// Copies `src` into the suffix of `dst` and returns the leading prefix slice
/// (`IntoBytes::write_to_suffix`).
pub fn writeToSuffixChecked(src: []const u8, dst: []u8): SizeResult<[]u8> {
    const empty: []u8 = [];
    if (dst.len < src.len) {
        return SizeResult<[]u8>.fromErr(
            SizeError.forDst(dst.len, src.len, 0, false, "IntoBytes"),
            empty,
        );
    }
    const split = dst.len - src.len;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        dst[split + i] = src[i];
    }
    return SizeResult<[]u8>.fromOk(dst[0..split]);
}

/// Converts a `u16` to its native little-endian 2-byte array (`u16::as_bytes`).
pub fn u16ToBytes(v: u16): [2]u8 {
    return [(v & 0xFF) as u8, ((v >> 8) & 0xFF) as u8];
}

/// Converts a `u32` to its native little-endian 4-byte array (`u32::as_bytes`).
pub fn u32ToBytes(v: u32): [4]u8 {
    return [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
    ];
}

/// Converts a `u64` to its native little-endian 8-byte array (`u64::as_bytes`).
pub fn u64ToBytes(v: u64): [8]u8 {
    let out: [8]u8 = [0; 8];
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        out[i] = ((v >> ((i * 8) as u6)) & 0xFF) as u8;
    }
    return out;
}

/// Converts a `u128` to its native little-endian 16-byte array (`u128::as_bytes`).
pub fn u128ToBytes(v: u128): [16]u8 {
    let out: [16]u8 = [0; 16];
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        out[i] = ((v >> ((i * 8) as u7)) & 0xFF) as u8;
    }
    return out;
}

/// Converts an `i16` to its native little-endian 2-byte array (`i16::as_bytes`).
pub fn i16ToBytes(v: i16): [2]u8 {
    const bits: u16 = @bitCast(v);
    return u16ToBytes(bits);
}

/// Converts an `i32` to its native little-endian 4-byte array (`i32::as_bytes`).
pub fn i32ToBytes(v: i32): [4]u8 {
    const bits: u32 = @bitCast(v);
    return u32ToBytes(bits);
}

/// Converts an `i64` to its native little-endian 8-byte array (`i64::as_bytes`).
pub fn i64ToBytes(v: i64): [8]u8 {
    const bits: u64 = @bitCast(v);
    return u64ToBytes(bits);
}

/// Converts an `i128` to its native little-endian 16-byte array (`i128::as_bytes`).
pub fn i128ToBytes(v: i128): [16]u8 {
    const bits: u128 = @bitCast(v);
    return u128ToBytes(bits);
}

/// Converts an `f32` to its IEEE-754 little-endian 4-byte array (`f32::as_bytes`).
pub fn f32ToBytes(v: f32): [4]u8 {
    const bits: u32 = @bitCast(v);
    return u32ToBytes(bits);
}

/// Converts an `f64` to its IEEE-754 little-endian 8-byte array (`f64::as_bytes`).
pub fn f64ToBytes(v: f64): [8]u8 {
    const bits: u64 = @bitCast(v);
    return u64ToBytes(bits);
}

/// Writes a `u16` into `dst` (exact 2 bytes) (`u16::write_to`).
pub fn writeU16To(v: u16, dst: []u8): SizeResult<usize> {
    const b = u16ToBytes(v);
    return writeToExact(b[0..2], dst);
}

/// Writes a `u32` into `dst` (exact 4 bytes) (`u32::write_to`).
pub fn writeU32To(v: u32, dst: []u8): SizeResult<usize> {
    const b = u32ToBytes(v);
    return writeToExact(b[0..4], dst);
}

/// Writes a `u64` into `dst` (exact 8 bytes) (`u64::write_to`).
pub fn writeU64To(v: u64, dst: []u8): SizeResult<usize> {
    const b = u64ToBytes(v);
    return writeToExact(b[0..8], dst);
}

/// Writes a `u128` into `dst` (exact 16 bytes) (`u128::write_to`).
pub fn writeU128To(v: u128, dst: []u8): SizeResult<usize> {
    const b = u128ToBytes(v);
    return writeToExact(b[0..16], dst);
}

/// Writes a `u16` into the prefix of `dst`, returning the remaining tail (`u16::write_to_prefix`).
pub fn writeU16ToPrefix(v: u16, dst: []u8): SizeResult<[]u8> {
    const b = u16ToBytes(v);
    return writeToPrefixChecked(b[0..2], dst);
}

/// Writes a `u32` into the prefix of `dst`, returning the remaining tail (`u32::write_to_prefix`).
pub fn writeU32ToPrefix(v: u32, dst: []u8): SizeResult<[]u8> {
    const b = u32ToBytes(v);
    return writeToPrefixChecked(b[0..4], dst);
}

/// Writes a `u64` into the prefix of `dst`, returning the remaining tail (`u64::write_to_prefix`).
pub fn writeU64ToPrefix(v: u64, dst: []u8): SizeResult<[]u8> {
    const b = u64ToBytes(v);
    return writeToPrefixChecked(b[0..8], dst);
}

/// Writes a `u128` into the prefix of `dst`, returning the remaining tail (`u128::write_to_prefix`).
pub fn writeU128ToPrefix(v: u128, dst: []u8): SizeResult<[]u8> {
    const b = u128ToBytes(v);
    return writeToPrefixChecked(b[0..16], dst);
}

/// Writes a `u16` into the suffix of `dst`, returning the leading prefix (`u16::write_to_suffix`).
pub fn writeU16ToSuffix(v: u16, dst: []u8): SizeResult<[]u8> {
    const b = u16ToBytes(v);
    return writeToSuffixChecked(b[0..2], dst);
}

/// Writes a `u32` into the suffix of `dst`, returning the leading prefix (`u32::write_to_suffix`).
pub fn writeU32ToSuffix(v: u32, dst: []u8): SizeResult<[]u8> {
    const b = u32ToBytes(v);
    return writeToSuffixChecked(b[0..4], dst);
}

/// Writes a `u64` into the suffix of `dst`, returning the leading prefix (`u64::write_to_suffix`).
pub fn writeU64ToSuffix(v: u64, dst: []u8): SizeResult<[]u8> {
    const b = u64ToBytes(v);
    return writeToSuffixChecked(b[0..8], dst);
}

/// Writes a `u128` into the suffix of `dst`, returning the leading prefix (`u128::write_to_suffix`).
pub fn writeU128ToSuffix(v: u128, dst: []u8): SizeResult<[]u8> {
    const b = u128ToBytes(v);
    return writeToSuffixChecked(b[0..16], dst);
}

/// Zero-copy view of a `[]const u16` slice as `[]const u8` (`<[u16]>::as_bytes`).
pub fn u16SliceAsBytes(src: []const u16): []const u8 {
    unsafe {
        if (src.len == 0) {
            const empty: []const u8 = [];
            return empty;
        }
        const ptr: [*]const u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 2)];
    }
}

/// Zero-copy view of a `[]const u32` slice as `[]const u8` (`<[u32]>::as_bytes`).
pub fn u32SliceAsBytes(src: []const u32): []const u8 {
    unsafe {
        if (src.len == 0) {
            const empty: []const u8 = [];
            return empty;
        }
        const ptr: [*]const u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 4)];
    }
}

/// Zero-copy view of a `[]const u64` slice as `[]const u8` (`<[u64]>::as_bytes`).
pub fn u64SliceAsBytes(src: []const u64): []const u8 {
    unsafe {
        if (src.len == 0) {
            const empty: []const u8 = [];
            return empty;
        }
        const ptr: [*]const u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 8)];
    }
}

/// Zero-copy mutable view of a `[]u16` slice as `[]u8` (`<[u16]>::as_mut_bytes`).
pub fn u16SliceAsMutBytes(src: []u16): []u8 {
    unsafe {
        if (src.len == 0) {
            const empty: []u8 = [];
            return empty;
        }
        const ptr: [*]u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 2)];
    }
}

/// Zero-copy mutable view of a `[]u32` slice as `[]u8` (`<[u32]>::as_mut_bytes`).
pub fn u32SliceAsMutBytes(src: []u32): []u8 {
    unsafe {
        if (src.len == 0) {
            const empty: []u8 = [];
            return empty;
        }
        const ptr: [*]u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 4)];
    }
}

/// Zero-copy mutable view of a `[]u64` slice as `[]u8` (`<[u64]>::as_mut_bytes`).
pub fn u64SliceAsMutBytes(src: []u64): []u8 {
    unsafe {
        if (src.len == 0) {
            const empty: []u8 = [];
            return empty;
        }
        const ptr: [*]u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 8)];
    }
}

/// Feature-gated helper indicating whether `IntoBytes::write_to_io` is enabled.
@cfg(FEATURE_STD)
pub fn intoBytesStdIoEnabled(): bool {
    return true;
}

/// Feature-gated helper indicating whether allocator-backed `IntoBytes` helpers are enabled.
@cfg(FEATURE_ALLOC)
pub fn intoBytesAllocEnabled(): bool {
    return true;
}

// ============================================================================
// Extended Signed, Float, Bool, and Streaming `IntoBytes` Writers
// ============================================================================

/// Writes a `u8` into `dst` (exact 1 byte).
pub fn writeU8To(v: u8, dst: []u8): SizeResult<usize> {
    if (dst.len != 1) {
        return SizeResult<usize>.fromErr(SizeError.forDst(dst.len, 1, 0, true, "u8"), 0);
    }
    dst[0] = v;
    return SizeResult<usize>.fromOk(1);
}

/// Writes an `i8` into `dst` (exact 1 byte).
pub fn writeI8To(v: i8, dst: []u8): SizeResult<usize> {
    const bits: u8 = @bitCast(v);
    return writeU8To(bits, dst);
}

/// Writes an `i16` into `dst` (exact 2 bytes).
pub fn writeI16To(v: i16, dst: []u8): SizeResult<usize> {
    const b = i16ToBytes(v);
    return writeToExact(b[0..2], dst);
}

/// Writes an `i32` into `dst` (exact 4 bytes).
pub fn writeI32To(v: i32, dst: []u8): SizeResult<usize> {
    const b = i32ToBytes(v);
    return writeToExact(b[0..4], dst);
}

/// Writes an `i64` into `dst` (exact 8 bytes).
pub fn writeI64To(v: i64, dst: []u8): SizeResult<usize> {
    const b = i64ToBytes(v);
    return writeToExact(b[0..8], dst);
}

/// Writes an `i128` into `dst` (exact 16 bytes).
pub fn writeI128To(v: i128, dst: []u8): SizeResult<usize> {
    const b = i128ToBytes(v);
    return writeToExact(b[0..16], dst);
}

/// Writes an `f32` into `dst` (exact 4 bytes).
pub fn writeF32To(v: f32, dst: []u8): SizeResult<usize> {
    const b = f32ToBytes(v);
    return writeToExact(b[0..4], dst);
}

/// Writes an `f64` into `dst` (exact 8 bytes).
pub fn writeF64To(v: f64, dst: []u8): SizeResult<usize> {
    const b = f64ToBytes(v);
    return writeToExact(b[0..8], dst);
}

/// Writes a `bool` into `dst` (exact 1 byte: `0` or `1`).
pub fn writeBoolTo(v: bool, dst: []u8): SizeResult<usize> {
    return writeU8To(if (v) 1 else 0, dst);
}

/// Writes a `u8` into the prefix of `dst`, returning the remaining tail.
pub fn writeU8ToPrefix(v: u8, dst: []u8): SizeResult<[]u8> {
    const empty: []u8 = [];
    if (dst.len < 1) {
        return SizeResult<[]u8>.fromErr(SizeError.forDst(dst.len, 1, 0, false, "u8"), empty);
    }
    dst[0] = v;
    return SizeResult<[]u8>.fromOk(dst[1..dst.len]);
}

/// Writes an `i16` into the prefix of `dst`, returning the remaining tail.
pub fn writeI16ToPrefix(v: i16, dst: []u8): SizeResult<[]u8> {
    const b = i16ToBytes(v);
    return writeToPrefixChecked(b[0..2], dst);
}

/// Writes an `i32` into the prefix of `dst`, returning the remaining tail.
pub fn writeI32ToPrefix(v: i32, dst: []u8): SizeResult<[]u8> {
    const b = i32ToBytes(v);
    return writeToPrefixChecked(b[0..4], dst);
}

/// Writes an `i64` into the prefix of `dst`, returning the remaining tail.
pub fn writeI64ToPrefix(v: i64, dst: []u8): SizeResult<[]u8> {
    const b = i64ToBytes(v);
    return writeToPrefixChecked(b[0..8], dst);
}

/// Writes an `i128` into the prefix of `dst`, returning the remaining tail.
pub fn writeI128ToPrefix(v: i128, dst: []u8): SizeResult<[]u8> {
    const b = i128ToBytes(v);
    return writeToPrefixChecked(b[0..16], dst);
}

/// Writes an `f32` into the prefix of `dst`, returning the remaining tail.
pub fn writeF32ToPrefix(v: f32, dst: []u8): SizeResult<[]u8> {
    const b = f32ToBytes(v);
    return writeToPrefixChecked(b[0..4], dst);
}

/// Writes an `f64` into the prefix of `dst`, returning the remaining tail.
pub fn writeF64ToPrefix(v: f64, dst: []u8): SizeResult<[]u8> {
    const b = f64ToBytes(v);
    return writeToPrefixChecked(b[0..8], dst);
}

/// Writes an `i16` into the suffix of `dst`, returning the leading prefix.
pub fn writeI16ToSuffix(v: i16, dst: []u8): SizeResult<[]u8> {
    const b = i16ToBytes(v);
    return writeToSuffixChecked(b[0..2], dst);
}

/// Writes an `i32` into the suffix of `dst`, returning the leading prefix.
pub fn writeI32ToSuffix(v: i32, dst: []u8): SizeResult<[]u8> {
    const b = i32ToBytes(v);
    return writeToSuffixChecked(b[0..4], dst);
}

/// Writes an `i64` into the suffix of `dst`, returning the leading prefix.
pub fn writeI64ToSuffix(v: i64, dst: []u8): SizeResult<[]u8> {
    const b = i64ToBytes(v);
    return writeToSuffixChecked(b[0..8], dst);
}

/// Writes an `f32` into the suffix of `dst`, returning the leading prefix.
pub fn writeF32ToSuffix(v: f32, dst: []u8): SizeResult<[]u8> {
    const b = f32ToBytes(v);
    return writeToSuffixChecked(b[0..4], dst);
}

/// Writes an `f64` into the suffix of `dst`, returning the leading prefix.
pub fn writeF64ToSuffix(v: f64, dst: []u8): SizeResult<[]u8> {
    const b = f64ToBytes(v);
    return writeToSuffixChecked(b[0..8], dst);
}

/// Zero-copy view of `[]const i16` as `[]const u8`.
pub fn i16SliceAsBytes(src: []const i16): []const u8 {
    unsafe {
        if (src.len == 0) { const e: []const u8 = []; return e; }
        const ptr: [*]const u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 2)];
    }
}

/// Zero-copy view of `[]const i32` as `[]const u8`.
pub fn i32SliceAsBytes(src: []const i32): []const u8 {
    unsafe {
        if (src.len == 0) { const e: []const u8 = []; return e; }
        const ptr: [*]const u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 4)];
    }
}

/// Zero-copy view of `[]const i64` as `[]const u8`.
pub fn i64SliceAsBytes(src: []const i64): []const u8 {
    unsafe {
        if (src.len == 0) { const e: []const u8 = []; return e; }
        const ptr: [*]const u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 8)];
    }
}

/// Zero-copy view of `[]const f32` as `[]const u8`.
pub fn f32SliceAsBytes(src: []const f32): []const u8 {
    unsafe {
        if (src.len == 0) { const e: []const u8 = []; return e; }
        const ptr: [*]const u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 4)];
    }
}

/// Zero-copy view of `[]const f64` as `[]const u8`.
pub fn f64SliceAsBytes(src: []const f64): []const u8 {
    unsafe {
        if (src.len == 0) { const e: []const u8 = []; return e; }
        const ptr: [*]const u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 8)];
    }
}

/// Zero-copy mutable view of `[]i16` as `[]u8`.
pub fn i16SliceAsMutBytes(src: []i16): []u8 {
    unsafe {
        if (src.len == 0) { const e: []u8 = []; return e; }
        const ptr: [*]u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 2)];
    }
}

/// Zero-copy mutable view of `[]i32` as `[]u8`.
pub fn i32SliceAsMutBytes(src: []i32): []u8 {
    unsafe {
        if (src.len == 0) { const e: []u8 = []; return e; }
        const ptr: [*]u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 4)];
    }
}

/// Zero-copy mutable view of `[]i64` as `[]u8`.
pub fn i64SliceAsMutBytes(src: []i64): []u8 {
    unsafe {
        if (src.len == 0) { const e: []u8 = []; return e; }
        const ptr: [*]u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 8)];
    }
}

/// Zero-copy mutable view of `[]f32` as `[]u8`.
pub fn f32SliceAsMutBytes(src: []f32): []u8 {
    unsafe {
        if (src.len == 0) { const e: []u8 = []; return e; }
        const ptr: [*]u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 4)];
    }
}

/// Zero-copy mutable view of `[]f64` as `[]u8`.
pub fn f64SliceAsMutBytes(src: []f64): []u8 {
    unsafe {
        if (src.len == 0) { const e: []u8 = []; return e; }
        const ptr: [*]u8 = @ptrCast(src.ptr);
        return ptr[0..(src.len * 8)];
    }
}

/// Sequential zero-copy byte serializer built on `IntoBytes::write_to_prefix`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ByteSerializer {
    pub buf: []u8,
    pub pos: usize,

    pub static fn new(buf: []u8): ByteSerializer {
        return ByteSerializer { buf: buf, pos: 0 };
    }

    pub fn written(): usize { return _.pos; }

    pub fn remaining(): usize {
        if (_.pos >= _.buf.len) { return 0; }
        return _.buf.len - _.pos;
    }

    pub fn writtenSlice(): []const u8 {
        return _.buf[0.._.pos];
    }

    pub fn writeU8(*_, v: u8): bool {
        if (_.pos + 1 > _.buf.len) { return false; }
        _.buf[_.pos] = v;
        _.pos = _.pos + 1;
        return true;
    }

    pub fn writeU16(*_, v: u16): bool {
        const res = writeU16ToPrefix(v, _.buf[_.pos.._.buf.len]);
        if (!res.ok) { return false; }
        _.pos = _.pos + 2;
        return true;
    }

    pub fn writeU32(*_, v: u32): bool {
        const res = writeU32ToPrefix(v, _.buf[_.pos.._.buf.len]);
        if (!res.ok) { return false; }
        _.pos = _.pos + 4;
        return true;
    }

    pub fn writeU64(*_, v: u64): bool {
        const res = writeU64ToPrefix(v, _.buf[_.pos.._.buf.len]);
        if (!res.ok) { return false; }
        _.pos = _.pos + 8;
        return true;
    }

    pub fn writeU128(*_, v: u128): bool {
        const res = writeU128ToPrefix(v, _.buf[_.pos.._.buf.len]);
        if (!res.ok) { return false; }
        _.pos = _.pos + 16;
        return true;
    }

    pub fn writeI32(*_, v: i32): bool {
        const res = writeI32ToPrefix(v, _.buf[_.pos.._.buf.len]);
        if (!res.ok) { return false; }
        _.pos = _.pos + 4;
        return true;
    }

    pub fn writeI64(*_, v: i64): bool {
        const res = writeI64ToPrefix(v, _.buf[_.pos.._.buf.len]);
        if (!res.ok) { return false; }
        _.pos = _.pos + 8;
        return true;
    }

    pub fn writeF32(*_, v: f32): bool {
        const res = writeF32ToPrefix(v, _.buf[_.pos.._.buf.len]);
        if (!res.ok) { return false; }
        _.pos = _.pos + 4;
        return true;
    }

    pub fn writeF64(*_, v: f64): bool {
        const res = writeF64ToPrefix(v, _.buf[_.pos.._.buf.len]);
        if (!res.ok) { return false; }
        _.pos = _.pos + 8;
        return true;
    }

    pub fn writeBytes(*_, src: []const u8): bool {
        const res = writeToPrefixChecked(src, _.buf[_.pos.._.buf.len]);
        if (!res.ok) { return false; }
        _.pos = _.pos + src.len;
        return true;
    }

    pub fn writeZeroPadding(*_, count: usize): bool {
        if (_.pos + count > _.buf.len) { return false; }
        zeroBytes(_.buf[_.pos..(_.pos + count)]);
        _.pos = _.pos + count;
        return true;
    }
}
