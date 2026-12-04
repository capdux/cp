// Source: crates.io/bytes (https://github.com/tokio-rs/bytes)
// @cap/bytes::error — TryGetError, typed read results, range bounds, endianness & slice helpers
// 1:1 parity port of crates.io `bytes` v1.11.1 `lib.rs` core error types and helpers.

import { writeU64, writeStr } from "cap:fmt";

/// Feature gate mirroring Cargo `feature = "std"` in `bytes`.
pub const FEATURE_STD: bool = true;

/// Feature gate mirroring Cargo `feature = "serde"` in `bytes`.
pub const FEATURE_SERDE: bool = true;

/// Feature gate mirroring Cargo `feature = "extra-platforms"` in `bytes`.
pub const FEATURE_EXTRA_PLATFORMS: bool = true;

/// Compile-time endianness indicator (`false` on little-endian targets).
pub const TARGET_BIG_ENDIAN: bool = false;

/// Maximum value representable in `usize` on 64-bit targets.
pub const USIZE_MAX: usize = 0xFFFFFFFFFFFFFFFF as usize;

// ============================================================================
// Ordering, Comparison, and Hashing Helpers
// ============================================================================

/// Lexicographical comparison ordering mirroring `core::cmp::Ordering`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// Compare two byte slices for exact equality.
pub fn eqSlices(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

/// Lexicographically compare two byte slices, mirroring `[u8]::cmp`.
pub fn cmpSlices(a: []const u8, b: []const u8): Ordering {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] < b[i]) {
            return Ordering.Less;
        }
        if (a[i] > b[i]) {
            return Ordering.Greater;
        }
    }
    if (a.len < b.len) {
        return Ordering.Less;
    }
    if (a.len > b.len) {
        return Ordering.Greater;
    }
    return Ordering.Equal;
}

/// Compute a deterministic 64-bit FNV-1a hash of a byte slice (mirrors `Hash` for `Bytes`/`BytesMut`).
pub fn fnv1aHashBytes(data: []const u8): u64 {
    let h: u64 = ((0xcbf29ce4 as u64) << 32) | (0x84222325 as u64);
    const prime: u64 = ((0x00000100 as u64) << 32) | (0x000001b3 as u64);
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h = h ^ (data[i] as u64);
        h = h *% prime;
    }
    return h;
}

/// Saturating `usize` addition mirroring `usize::saturating_add`.
pub fn saturatingAddUsize(a: usize, b: usize): usize {
    if (USIZE_MAX - a < b) {
        return USIZE_MAX;
    }
    return a + b;
}

/// Saturating `usize` subtraction mirroring `usize::saturating_sub`.
pub fn saturatingSubUsize(a: usize, b: usize): usize {
    if (a <= b) {
        return 0;
    }
    return a - b;
}

/// Mirrors `bytes::saturating_sub_usize_u64` under `#[cfg(feature = "std")]`.
@cfg(FEATURE_STD)
pub fn saturatingSubUsizeU64(a: usize, b: u64): usize {
    if (b >= (a as u64)) {
        return 0;
    }
    return a - (b as usize);
}

/// Mirrors `bytes::min_u64_usize` under `#[cfg(feature = "std")]`.
@cfg(FEATURE_STD)
pub fn minU64Usize(a: u64, b: usize): usize {
    if (a >= (b as u64)) {
        return b;
    }
    return a as usize;
}

/// Minimum of two `usize` values.
pub fn minUsize(a: usize, b: usize): usize {
    return if (a < b) a else b;
}

/// Maximum of two `usize` values.
pub fn maxUsize(a: usize, b: usize): usize {
    return if (a > b) a else b;
}

/// Copy `n` bytes from `src[0..n]` into `dst[0..n]`.
pub fn bytesCopySlice(dst: []u8, src: []const u8, n: usize) {
    if (n > 0) {
        @memcpy(dst[0..n], src[0..n]);
    }
}

/// Fill `dst[0..n]` with `val`.
pub fn fillBytes(dst: []u8, val: u8, n: usize) {
    let i: usize = 0;
    while (i < n) : (i += 1) {
        dst[i] = val;
    }
}

/// Sign-extend an unsigned `nbytes`-wide two's complement value into `i64`.
/// Mirrors `bytes::buf::buf_impl::sign_extend`.
pub fn signExtend(val: u64, nbytes: usize): i64 {
    const shift: u6 = ((8 - nbytes) * 8) as u6;
    const shifted_u: u64 = val << shift;
    const shifted_i: i64 = @bitCast(shifted_u);
    return shifted_i >> shift;
}

// ============================================================================
// Endianness & Bitcast Primitives (u16/u32/u64/u128, i*, f32/f64, uint/int)
// ============================================================================

/// Read an unsigned 16-bit big-endian integer from `src[0..2]`.
pub fn decodeU16Be(src: []const u8): u16 {
    return (((src[0] as u16) << 8) | (src[1] as u16));
}

/// Read an unsigned 16-bit little-endian integer from `src[0..2]`.
pub fn decodeU16Le(src: []const u8): u16 {
    return ((src[0] as u16) | ((src[1] as u16) << 8));
}

/// Read an unsigned 16-bit native-endian integer from `src[0..2]`.
pub fn decodeU16Ne(src: []const u8): u16 {
    if (TARGET_BIG_ENDIAN) {
        return decodeU16Be(src);
    }
    return decodeU16Le(src);
}

/// Read an unsigned 32-bit big-endian integer from `src[0..4]`.
pub fn decodeU32Be(src: []const u8): u32 {
    return (((src[0] as u32) << 24)
        | ((src[1] as u32) << 16)
        | ((src[2] as u32) << 8)
        | (src[3] as u32));
}

/// Read an unsigned 32-bit little-endian integer from `src[0..4]`.
pub fn decodeU32Le(src: []const u8): u32 {
    return ((src[0] as u32)
        | ((src[1] as u32) << 8)
        | ((src[2] as u32) << 16)
        | ((src[3] as u32) << 24));
}

/// Read an unsigned 32-bit native-endian integer from `src[0..4]`.
pub fn decodeU32Ne(src: []const u8): u32 {
    if (TARGET_BIG_ENDIAN) {
        return decodeU32Be(src);
    }
    return decodeU32Le(src);
}

/// Read an unsigned 64-bit big-endian integer from `src[0..8]`.
pub fn decodeU64Be(src: []const u8): u64 {
    const hi: u64 = decodeU32Be(src[0..4]) as u64;
    const lo: u64 = decodeU32Be(src[4..8]) as u64;
    return (hi << 32) | lo;
}

/// Read an unsigned 64-bit little-endian integer from `src[0..8]`.
pub fn decodeU64Le(src: []const u8): u64 {
    const lo: u64 = decodeU32Le(src[0..4]) as u64;
    const hi: u64 = decodeU32Le(src[4..8]) as u64;
    return (hi << 32) | lo;
}

/// Read an unsigned 64-bit native-endian integer from `src[0..8]`.
pub fn decodeU64Ne(src: []const u8): u64 {
    if (TARGET_BIG_ENDIAN) {
        return decodeU64Be(src);
    }
    return decodeU64Le(src);
}

/// Read an unsigned 128-bit big-endian integer from `src[0..16]`.
pub fn decodeU128Be(src: []const u8): u128 {
    const hi: u128 = decodeU64Be(src[0..8]) as u128;
    const lo: u128 = decodeU64Be(src[8..16]) as u128;
    return (hi << 64) | lo;
}

/// Read an unsigned 128-bit little-endian integer from `src[0..16]`.
pub fn decodeU128Le(src: []const u8): u128 {
    const lo: u128 = decodeU64Le(src[0..8]) as u128;
    const hi: u128 = decodeU64Le(src[8..16]) as u128;
    return (hi << 64) | lo;
}

/// Read an unsigned 128-bit native-endian integer from `src[0..16]`.
pub fn decodeU128Ne(src: []const u8): u128 {
    if (TARGET_BIG_ENDIAN) {
        return decodeU128Be(src);
    }
    return decodeU128Le(src);
}

/// Encode an unsigned 16-bit integer in big-endian byte order into `dst[0..2]`.
pub fn encodeU16Be(dst: []u8, v: u16) {
    dst[0] = ((v >> 8) & 0xFF) as u8;
    dst[1] = (v & 0xFF) as u8;
}

/// Encode an unsigned 16-bit integer in little-endian byte order into `dst[0..2]`.
pub fn encodeU16Le(dst: []u8, v: u16) {
    dst[0] = (v & 0xFF) as u8;
    dst[1] = ((v >> 8) & 0xFF) as u8;
}

/// Encode an unsigned 16-bit integer in native-endian byte order into `dst[0..2]`.
pub fn encodeU16Ne(dst: []u8, v: u16) {
    if (TARGET_BIG_ENDIAN) {
        encodeU16Be(dst, v);
    } else {
        encodeU16Le(dst, v);
    }
}

/// Encode an unsigned 32-bit integer in big-endian byte order into `dst[0..4]`.
pub fn encodeU32Be(dst: []u8, v: u32) {
    dst[0] = ((v >> 24) & 0xFF) as u8;
    dst[1] = ((v >> 16) & 0xFF) as u8;
    dst[2] = ((v >> 8) & 0xFF) as u8;
    dst[3] = (v & 0xFF) as u8;
}

/// Encode an unsigned 32-bit integer in little-endian byte order into `dst[0..4]`.
pub fn encodeU32Le(dst: []u8, v: u32) {
    dst[0] = (v & 0xFF) as u8;
    dst[1] = ((v >> 8) & 0xFF) as u8;
    dst[2] = ((v >> 16) & 0xFF) as u8;
    dst[3] = ((v >> 24) & 0xFF) as u8;
}

/// Encode an unsigned 32-bit integer in native-endian byte order into `dst[0..4]`.
pub fn encodeU32Ne(dst: []u8, v: u32) {
    if (TARGET_BIG_ENDIAN) {
        encodeU32Be(dst, v);
    } else {
        encodeU32Le(dst, v);
    }
}

/// Encode an unsigned 64-bit integer in big-endian byte order into `dst[0..8]`.
pub fn encodeU64Be(dst: []u8, v: u64) {
    encodeU32Be(dst[0..4], ((v >> 32) & 0xFFFFFFFF) as u32);
    encodeU32Be(dst[4..8], (v & 0xFFFFFFFF) as u32);
}

/// Encode an unsigned 64-bit integer in little-endian byte order into `dst[0..8]`.
pub fn encodeU64Le(dst: []u8, v: u64) {
    encodeU32Le(dst[0..4], (v & 0xFFFFFFFF) as u32);
    encodeU32Le(dst[4..8], ((v >> 32) & 0xFFFFFFFF) as u32);
}

/// Encode an unsigned 64-bit integer in native-endian byte order into `dst[0..8]`.
pub fn encodeU64Ne(dst: []u8, v: u64) {
    if (TARGET_BIG_ENDIAN) {
        encodeU64Be(dst, v);
    } else {
        encodeU64Le(dst, v);
    }
}

/// Encode an unsigned 128-bit integer in big-endian byte order into `dst[0..16]`.
pub fn encodeU128Be(dst: []u8, v: u128) {
    const hi: u64 = ((v >> 64) & 0xFFFFFFFFFFFFFFFF) as u64;
    const lo: u64 = (v & 0xFFFFFFFFFFFFFFFF) as u64;
    encodeU64Be(dst[0..8], hi);
    encodeU64Be(dst[8..16], lo);
}

/// Encode an unsigned 128-bit integer in little-endian byte order into `dst[0..16]`.
pub fn encodeU128Le(dst: []u8, v: u128) {
    const lo: u64 = (v & 0xFFFFFFFFFFFFFFFF) as u64;
    const hi: u64 = ((v >> 64) & 0xFFFFFFFFFFFFFFFF) as u64;
    encodeU64Le(dst[0..8], lo);
    encodeU64Le(dst[8..16], hi);
}

/// Encode an unsigned 128-bit integer in native-endian byte order into `dst[0..16]`.
pub fn encodeU128Ne(dst: []u8, v: u128) {
    if (TARGET_BIG_ENDIAN) {
        encodeU128Be(dst, v);
    } else {
        encodeU128Le(dst, v);
    }
}

/// Reinterpret a `u32` bit pattern as an IEEE-754 `f32`.
pub fn f32FromBits(bits: u32): f32 {
    const f: f32 = @bitCast(bits);
    return f;
}

/// Reinterpret an IEEE-754 `f32` as its `u32` bit pattern.
pub fn f32ToBits(val: f32): u32 {
    const bits: u32 = @bitCast(val);
    return bits;
}

/// Reinterpret a `u64` bit pattern as an IEEE-754 `f64`.
pub fn f64FromBits(bits: u64): f64 {
    const f: f64 = @bitCast(bits);
    return f;
}

/// Reinterpret an IEEE-754 `f64` as its `u64` bit pattern.
pub fn f64ToBits(val: f64): u64 {
    const bits: u64 = @bitCast(val);
    return bits;
}

// ============================================================================
// TryGetError & Typed Read Results (mirrors `bytes::TryGetError`)
// ============================================================================

/// Error type for the `try_get_*` methods of `Buf`.
///
/// Indicates that there were not enough remaining bytes in the buffer while
/// attempting to get a value from a `Buf` with one of the `try_get_*` methods.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryGetError {
    /// The number of bytes necessary to get the value.
    pub requested: usize,
    /// The number of bytes available in the buffer.
    pub available: usize,

    /// Create a new `TryGetError`.
    pub static fn new(requested: usize, available: usize): TryGetError {
        return TryGetError { requested: requested, available: available };
    }

    /// Format the human-readable `Display` message into `out`, returning bytes written.
    ///
    /// Output format:
    /// `"Not enough bytes remaining in buffer to read value (requested <req> but only <avail> available)"`
    pub fn fmtDisplay(out: []u8): usize {
        const prefix: string = "Not enough bytes remaining in buffer to read value (requested ";
        const mid: string = " but only ";
        const suffix: string = " available)";
        if (prefix.len + mid.len + suffix.len + 40 > out.len && out.len < prefix.len) {
            return 0;
        }
        let pos: usize = 0;
        if (pos + prefix.len > out.len) { return 0; }
        pos = writeStr(prefix, out, pos);
        if (pos + 20 > out.len) { return 0; }
        pos = writeU64(_.requested as u64, out, pos);
        if (pos + mid.len > out.len) { return 0; }
        pos = writeStr(mid, out, pos);
        if (pos + 20 > out.len) { return 0; }
        pos = writeU64(_.available as u64, out, pos);
        if (pos + suffix.len > out.len) { return 0; }
        pos = writeStr(suffix, out, pos);
        return pos;
    }

    /// Format the `panic_advance` diagnostic message into `out`.
    pub fn fmtPanicAdvance(out: []u8): usize {
        const prefix: string = "advance out of bounds: the len is ";
        const mid: string = " but advancing by ";
        let pos: usize = 0;
        if (pos + prefix.len > out.len) { return 0; }
        pos = writeStr(prefix, out, pos);
        if (pos + 20 > out.len) { return 0; }
        pos = writeU64(_.available as u64, out, pos);
        if (pos + mid.len > out.len) { return 0; }
        pos = writeStr(mid, out, pos);
        if (pos + 20 > out.len) { return 0; }
        pos = writeU64(_.requested as u64, out, pos);
        return pos;
    }
}

/// Format the `panic_does_not_fit` diagnostic message into `out`.
pub fn fmtPanicDoesNotFit(size: usize, nbytes: usize, out: []u8): usize {
    const prefix: string = "size too large: the integer type can fit ";
    const mid: string = " bytes, but nbytes is ";
    let pos: usize = 0;
    if (pos + prefix.len > out.len) { return 0; }
    pos = writeStr(prefix, out, pos);
    if (pos + 20 > out.len) { return 0; }
    pos = writeU64(size as u64, out, pos);
    if (pos + mid.len > out.len) { return 0; }
    pos = writeStr(mid, out, pos);
    if (pos + 20 > out.len) { return 0; }
    pos = writeU64(nbytes as u64, out, pos);
    return pos;
}

/// Backward-compatible result type for `BytesReader.getU8()`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReadU8Result { pub ok: bool, pub val: u8 }

/// Backward-compatible result type for `BytesReader.getU16Be()` / `getU16Le()`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReadU16Result { pub ok: bool, pub val: u16 }

/// Backward-compatible result type for `BytesReader.getU32Be()` / `getU32Le()`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReadU32Result { pub ok: bool, pub val: u32 }

/// Backward-compatible result type for `BytesReader.getU64Be()` / `getU64Le()`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReadU64Result { pub ok: bool, pub val: u64 }

/// Result for `Buf::try_copy_to_slice` (`Result<(), TryGetError>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryGetUnitResult {
    pub ok: bool,
    pub err: TryGetError,
    pub static fn success(): TryGetUnitResult {
        return TryGetUnitResult { ok: true, err: TryGetError.new(0, 0) };
    }
    pub static fn failure(requested: usize, available: usize): TryGetUnitResult {
        return TryGetUnitResult { ok: false, err: TryGetError.new(requested, available) };
    }
}

/// Result for `Buf::try_get_u8` (`Result<u8, TryGetError>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryGetU8Result {
    pub ok: bool,
    pub val: u8,
    pub err: TryGetError,
    pub static fn success(v: u8): TryGetU8Result {
        return TryGetU8Result { ok: true, val: v, err: TryGetError.new(0, 0) };
    }
    pub static fn failure(requested: usize, available: usize): TryGetU8Result {
        return TryGetU8Result { ok: false, val: 0, err: TryGetError.new(requested, available) };
    }
}

/// Result for `Buf::try_get_i8` (`Result<i8, TryGetError>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryGetI8Result {
    pub ok: bool,
    pub val: i8,
    pub err: TryGetError,
    pub static fn success(v: i8): TryGetI8Result {
        return TryGetI8Result { ok: true, val: v, err: TryGetError.new(0, 0) };
    }
    pub static fn failure(requested: usize, available: usize): TryGetI8Result {
        return TryGetI8Result { ok: false, val: 0, err: TryGetError.new(requested, available) };
    }
}

/// Result for `Buf::try_get_u16*` (`Result<u16, TryGetError>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryGetU16Result {
    pub ok: bool,
    pub val: u16,
    pub err: TryGetError,
    pub static fn success(v: u16): TryGetU16Result {
        return TryGetU16Result { ok: true, val: v, err: TryGetError.new(0, 0) };
    }
    pub static fn failure(requested: usize, available: usize): TryGetU16Result {
        return TryGetU16Result { ok: false, val: 0, err: TryGetError.new(requested, available) };
    }
}

/// Result for `Buf::try_get_i16*` (`Result<i16, TryGetError>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryGetI16Result {
    pub ok: bool,
    pub val: i16,
    pub err: TryGetError,
    pub static fn success(v: i16): TryGetI16Result {
        return TryGetI16Result { ok: true, val: v, err: TryGetError.new(0, 0) };
    }
    pub static fn failure(requested: usize, available: usize): TryGetI16Result {
        return TryGetI16Result { ok: false, val: 0, err: TryGetError.new(requested, available) };
    }
}

/// Result for `Buf::try_get_u32*` (`Result<u32, TryGetError>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryGetU32Result {
    pub ok: bool,
    pub val: u32,
    pub err: TryGetError,
    pub static fn success(v: u32): TryGetU32Result {
        return TryGetU32Result { ok: true, val: v, err: TryGetError.new(0, 0) };
    }
    pub static fn failure(requested: usize, available: usize): TryGetU32Result {
        return TryGetU32Result { ok: false, val: 0, err: TryGetError.new(requested, available) };
    }
}

/// Result for `Buf::try_get_i32*` (`Result<i32, TryGetError>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryGetI32Result {
    pub ok: bool,
    pub val: i32,
    pub err: TryGetError,
    pub static fn success(v: i32): TryGetI32Result {
        return TryGetI32Result { ok: true, val: v, err: TryGetError.new(0, 0) };
    }
    pub static fn failure(requested: usize, available: usize): TryGetI32Result {
        return TryGetI32Result { ok: false, val: 0, err: TryGetError.new(requested, available) };
    }
}

/// Result for `Buf::try_get_u64*` / `try_get_uint*` (`Result<u64, TryGetError>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryGetU64Result {
    pub ok: bool,
    pub val: u64,
    pub err: TryGetError,
    pub static fn success(v: u64): TryGetU64Result {
        return TryGetU64Result { ok: true, val: v, err: TryGetError.new(0, 0) };
    }
    pub static fn failure(requested: usize, available: usize): TryGetU64Result {
        return TryGetU64Result { ok: false, val: 0, err: TryGetError.new(requested, available) };
    }
}

/// Result for `Buf::try_get_i64*` / `try_get_int*` (`Result<i64, TryGetError>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryGetI64Result {
    pub ok: bool,
    pub val: i64,
    pub err: TryGetError,
    pub static fn success(v: i64): TryGetI64Result {
        return TryGetI64Result { ok: true, val: v, err: TryGetError.new(0, 0) };
    }
    pub static fn failure(requested: usize, available: usize): TryGetI64Result {
        return TryGetI64Result { ok: false, val: 0, err: TryGetError.new(requested, available) };
    }
}

/// Result for `Buf::try_get_u128*` (`Result<u128, TryGetError>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryGetU128Result {
    pub ok: bool,
    pub val: u128,
    pub err: TryGetError,
    pub static fn success(v: u128): TryGetU128Result {
        return TryGetU128Result { ok: true, val: v, err: TryGetError.new(0, 0) };
    }
    pub static fn failure(requested: usize, available: usize): TryGetU128Result {
        return TryGetU128Result { ok: false, val: 0, err: TryGetError.new(requested, available) };
    }
}

/// Result for `Buf::try_get_i128*` (`Result<i128, TryGetError>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryGetI128Result {
    pub ok: bool,
    pub val: i128,
    pub err: TryGetError,
    pub static fn success(v: i128): TryGetI128Result {
        return TryGetI128Result { ok: true, val: v, err: TryGetError.new(0, 0) };
    }
    pub static fn failure(requested: usize, available: usize): TryGetI128Result {
        return TryGetI128Result { ok: false, val: 0, err: TryGetError.new(requested, available) };
    }
}

/// Result for `Buf::try_get_f32*` (`Result<f32, TryGetError>`).
@[Copy, Clone, PartialEq, Debug]
pub struct TryGetF32Result {
    pub ok: bool,
    pub val: f32,
    pub err: TryGetError,
    pub static fn success(v: f32): TryGetF32Result {
        return TryGetF32Result { ok: true, val: v, err: TryGetError.new(0, 0) };
    }
    pub static fn failure(requested: usize, available: usize): TryGetF32Result {
        return TryGetF32Result { ok: false, val: 0.0, err: TryGetError.new(requested, available) };
    }
}

/// Result for `Buf::try_get_f64*` (`Result<f64, TryGetError>`).
@[Copy, Clone, PartialEq, Debug]
pub struct TryGetF64Result {
    pub ok: bool,
    pub val: f64,
    pub err: TryGetError,
    pub static fn success(v: f64): TryGetF64Result {
        return TryGetF64Result { ok: true, val: v, err: TryGetError.new(0, 0) };
    }
    pub static fn failure(requested: usize, available: usize): TryGetF64Result {
        return TryGetF64Result { ok: false, val: 0.0, err: TryGetError.new(requested, available) };
    }
}

// ============================================================================
// Range Bounds & IoSlice (mirrors `core::ops::RangeBounds` & `std::io::IoSlice`)
// ============================================================================

/// Kind of range bound mirroring `core::ops::Bound<usize>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BoundKind {
    Unbounded,
    Included,
    Excluded,
}

/// Endpoint bound for slicing operations on `Bytes` and `UninitSlice`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RangeBound {
    pub kind: BoundKind,
    pub value: usize,

    pub static fn unbounded(): RangeBound {
        return RangeBound { kind: BoundKind.Unbounded, value: 0 };
    }
    pub static fn included(v: usize): RangeBound {
        return RangeBound { kind: BoundKind.Included, value: v };
    }
    pub static fn excluded(v: usize): RangeBound {
        return RangeBound { kind: BoundKind.Excluded, value: v };
    }
}

/// Generalized range descriptor covering `Range`, `RangeFrom`, `RangeFull`,
/// `RangeInclusive`, `RangeTo`, and `RangeToInclusive`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SliceRange {
    pub start: RangeBound,
    pub end: RangeBound,

    /// Half-open range `start..end` (`Range<usize>`).
    pub static fn range(start: usize, end: usize): SliceRange {
        return SliceRange {
            start: RangeBound.included(start),
            end: RangeBound.excluded(end),
        };
    }

    /// Open-ended range `start..` (`RangeFrom<usize>`).
    pub static fn rangeFrom(start: usize): SliceRange {
        return SliceRange {
            start: RangeBound.included(start),
            end: RangeBound.unbounded(),
        };
    }

    /// Full range `..` (`RangeFull`).
    pub static fn rangeFull(): SliceRange {
        return SliceRange {
            start: RangeBound.unbounded(),
            end: RangeBound.unbounded(),
        };
    }

    /// Closed range `start..=end` (`RangeInclusive<usize>`).
    pub static fn rangeInclusive(start: usize, end: usize): SliceRange {
        return SliceRange {
            start: RangeBound.included(start),
            end: RangeBound.included(end),
        };
    }

    /// Prefix range `..end` (`RangeTo<usize>`).
    pub static fn rangeTo(end: usize): SliceRange {
        return SliceRange {
            start: RangeBound.unbounded(),
            end: RangeBound.excluded(end),
        };
    }

    /// Inclusive prefix range `..=end` (`RangeToInclusive<usize>`).
    pub static fn rangeToInclusive(end: usize): SliceRange {
        return SliceRange {
            start: RangeBound.unbounded(),
            end: RangeBound.included(end),
        };
    }

    /// Resolve concrete `[begin, end)` bounds against container length `len`.
    /// Returns `ok = false` when bounds are inverted or exceed `len`.
    pub fn resolve(len: usize): ResolvedRange {
        let begin: usize = 0;
        if (_.start.kind == BoundKind.Included) {
            begin = _.start.value;
        } else if (_.start.kind == BoundKind.Excluded) {
            if (_.start.value == USIZE_MAX) {
                return ResolvedRange { ok: false, begin: 0, end: 0 };
            }
            begin = _.start.value + 1;
        }

        let finish: usize = len;
        if (_.end.kind == BoundKind.Excluded) {
            finish = _.end.value;
        } else if (_.end.kind == BoundKind.Included) {
            if (_.end.value == USIZE_MAX) {
                return ResolvedRange { ok: false, begin: 0, end: 0 };
            }
            finish = _.end.value + 1;
        }

        if (begin > finish || finish > len) {
            return ResolvedRange { ok: false, begin: 0, end: 0 };
        }
        return ResolvedRange { ok: true, begin: begin, end: finish };
    }
}

/// Resolved half-open range `[begin, end)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ResolvedRange {
    pub ok: bool,
    pub begin: usize,
    pub end: usize,
}

/// Vectored I/O read slice mirroring `std::io::IoSlice<'a>` under `@cfg(FEATURE_STD)`.
@cfg(FEATURE_STD)
@[Copy, Clone, Debug]
pub struct IoSlice {
    pub data: []const u8,

    /// Construct a new `IoSlice` referencing `buf`.
    pub static fn new(buf: []const u8): IoSlice {
        return IoSlice { data: buf };
    }

    /// Return the underlying byte slice length.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Return `true` if the slice is empty.
    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    /// Return the underlying byte slice.
    pub fn asSlice(): []const u8 {
        return _.data;
    }
}
