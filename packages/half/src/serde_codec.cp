// Source: crates.io/half (https://github.com/VoidStarKat/half-rs)
// Port of `serde`, `rkyv`, `arbitrary`, `bytemuck`, and `core::fmt` (`Display`, `Debug`,
// `LowerExp`, `UpperExp`) support from `half/src/binary16.rs` and `half/src/bfloat.rs`.

import { F16 } from "./binary16.cp";
import { Bf16 } from "./bfloat.cp";
import { u16_to_le_bytes, u16_from_le_bytes } from "./leading_zeros.cp";

// ============================================================================
// Decimal & Scientific Notation Formatting (`Display`, `Debug`, `LowerExp`, `UpperExp`)
// Mirrors `impl Display / Debug / LowerExp / UpperExp for f16 / bf16`.
// ============================================================================

/// Write an ASCII string literal into `buf` at offset `pos`. Returns updated offset.
fn write_str_at(buf: []u8, pos: usize, s: string): usize {
    let p: usize = pos;
    let i: usize = 0;
    while (i < s.len && p < buf.len) {
        buf[p] = s[i];
        p += 1;
        i += 1;
    }
    return p;
}

/// Write an unsigned 64-bit integer in base 10 into `buf` at offset `pos`.
fn write_u64_at(buf: []u8, pos: usize, value: u64): usize {
    if (pos >= buf.len) {
        return pos;
    }
    if (value == 0) {
        buf[pos] = '0';
        return pos + 1;
    }
    let tmp: [24]u8 = undefined;
    let n: usize = 0;
    let v: u64 = value;
    while (v > 0 && n < 24) {
        tmp[n] = '0' + ((v % 10) as u8);
        v = v / 10;
        n += 1;
    }
    let p: usize = pos;
    let i: usize = 0;
    while (i < n && p < buf.len) {
        buf[p] = tmp[n - 1 - i];
        p += 1;
        i += 1;
    }
    return p;
}

/// Format an `f32` value in standard decimal notation (`Display` / `Debug`) into `buf`.
///
/// Handles `NaN`, `inf`, `-inf`, `0`, `-0`, integer values, and up to 6 fractional digits.
pub fn fmt_f32_decimal(val: f32, buf: []u8): usize {
    if (buf.len == 0) {
        return 0;
    }
    if (std.math.isNan(val)) {
        return write_str_at(buf, 0, "NaN");
    }
    let pos: usize = 0;
    let x: f64 = val as f64;
    const raw_bits: u32 = @bitCast(val);
    const is_neg: bool = (raw_bits & 0x80000000) != 0;
    if (is_neg) {
        pos = write_str_at(buf, pos, "-");
        x = -x;
    }
    if (std.math.isInf(val)) {
        return write_str_at(buf, pos, "inf");
    }
    if (x == 0.0) {
        return write_str_at(buf, pos, "0");
    }

    // For very large or very small magnitudes, fall back to scientific notation
    if (x >= 1000000.0 || x < 0.0001) {
        return fmt_f32_exp(val, buf, false);
    }

    const int_part: u64 = @intFromFloat(@trunc(x));
    pos = write_u64_at(buf, pos, int_part);
    let frac: f64 = x - (int_part as f64);
    if (frac > 0.0000005 && pos < buf.len) {
        pos = write_str_at(buf, pos, ".");
        let digits: [6]u8 = undefined;
        let last_nonzero: usize = 0;
        let i: usize = 0;
        while (i < 6) {
            frac = frac * 10.0;
            let d: u64 = @intFromFloat(@trunc(frac));
            if (d > 9) {
                d = 9;
            }
            digits[i] = '0' + (d as u8);
            if (d != 0) {
                last_nonzero = i + 1;
            }
            frac = frac - (d as f64);
            i += 1;
        }
        let j: usize = 0;
        while (j < last_nonzero && pos < buf.len) {
            buf[pos] = digits[j];
            pos += 1;
            j += 1;
        }
    }
    return pos;
}

/// Format an `f32` value in scientific notation (`LowerExp` `'e'` or `UpperExp` `'E'`) into `buf`.
pub fn fmt_f32_exp(val: f32, buf: []u8, upper: bool): usize {
    if (buf.len == 0) {
        return 0;
    }
    if (std.math.isNan(val)) {
        return write_str_at(buf, 0, "NaN");
    }
    let pos: usize = 0;
    let x: f64 = val as f64;
    const raw_bits: u32 = @bitCast(val);
    const is_neg: bool = (raw_bits & 0x80000000) != 0;
    if (is_neg) {
        pos = write_str_at(buf, pos, "-");
        x = -x;
    }
    if (std.math.isInf(val)) {
        return write_str_at(buf, pos, "inf");
    }
    if (x == 0.0) {
        return write_str_at(buf, pos, if (upper) "0E0" else "0e0");
    }

    let exp10: i32 = 0;
    while (x >= 10.0 && exp10 < 100) {
        x = x * 0.1;
        exp10 += 1;
    }
    while (x < 1.0 && exp10 > -100) {
        x = x * 10.0;
        exp10 -= 1;
    }

    const lead: u64 = @intFromFloat(@trunc(x));
    pos = write_u64_at(buf, pos, lead);
    let frac: f64 = x - (lead as f64);
    if (frac > 0.00005 && pos < buf.len) {
        pos = write_str_at(buf, pos, ".");
        let digits: [4]u8 = undefined;
        let last_nonzero: usize = 0;
        let i: usize = 0;
        while (i < 4) {
            frac = frac * 10.0;
            let d: u64 = @intFromFloat(@trunc(frac));
            if (d > 9) {
                d = 9;
            }
            digits[i] = '0' + (d as u8);
            if (d != 0) {
                last_nonzero = i + 1;
            }
            frac = frac - (d as f64);
            i += 1;
        }
        let j: usize = 0;
        while (j < last_nonzero && pos < buf.len) {
            buf[pos] = digits[j];
            pos += 1;
            j += 1;
        }
    }

    pos = write_str_at(buf, pos, if (upper) "E" else "e");
    if (exp10 < 0) {
        pos = write_str_at(buf, pos, "-");
        pos = write_u64_at(buf, pos, (-exp10) as u64);
    } else {
        pos = write_u64_at(buf, pos, exp10 as u64);
    }
    return pos;
}

/// Format `F16` using decimal `Display` formatting into `buf`.
pub fn f16_fmt_display(v: F16, buf: []u8): usize {
    return fmt_f32_decimal(v.to_f32(), buf);
}

/// Format `F16` using `Debug` formatting into `buf`.
pub fn f16_fmt_debug(v: F16, buf: []u8): usize {
    return fmt_f32_decimal(v.to_f32(), buf);
}

/// Format `F16` using lowercase scientific `LowerExp` formatting into `buf`.
pub fn f16_fmt_lower_exp(v: F16, buf: []u8): usize {
    return fmt_f32_exp(v.to_f32(), buf, false);
}

/// Format `F16` using uppercase scientific `UpperExp` formatting into `buf`.
pub fn f16_fmt_upper_exp(v: F16, buf: []u8): usize {
    return fmt_f32_exp(v.to_f32(), buf, true);
}

/// Format `Bf16` using decimal `Display` formatting into `buf`.
pub fn bf16_fmt_display(v: Bf16, buf: []u8): usize {
    return fmt_f32_decimal(v.to_f32(), buf);
}

/// Format `Bf16` using `Debug` formatting into `buf`.
pub fn bf16_fmt_debug(v: Bf16, buf: []u8): usize {
    return fmt_f32_decimal(v.to_f32(), buf);
}

/// Format `Bf16` using lowercase scientific `LowerExp` formatting into `buf`.
pub fn bf16_fmt_lower_exp(v: Bf16, buf: []u8): usize {
    return fmt_f32_exp(v.to_f32(), buf, false);
}

/// Format `Bf16` using uppercase scientific `UpperExp` formatting into `buf`.
pub fn bf16_fmt_upper_exp(v: Bf16, buf: []u8): usize {
    return fmt_f32_exp(v.to_f32(), buf, true);
}

// ============================================================================
// Serde Multi-Format Serialization & Deserialization Adapters
// Mirrors `serde::Serialize` / `serde::Deserialize` / `serialize_as_f32` / `serialize_as_string`.
// ============================================================================

/// Discriminator for serialized `half` wire values (mirrors serde visitor variants).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SerdeWireKind {
    /// Newtype `u16` raw bit encoding (default binary format).
    BitsU16,
    /// Single-precision `f32` value (`serialize_as_f32`).
    Float32,
    /// Double-precision `f64` value.
    Float64,
    /// Decimal string encoding (`serialize_as_string`).
    StringValue,
    /// Two little-endian raw bytes.
    Bytes2,
}

/// Multi-format wire container for `F16` / `Bf16` serde adapters.
@[Copy, Clone, PartialEq, Debug]
pub struct SerdeHalfValue {
    pub kind: SerdeWireKind,
    pub u16_val: u16,
    pub f32_val: f32,
    pub f64_val: f64,
    pub bytes_val: [2]u8,

    /// Encode as default `u16` newtype.
    pub static fn from_u16(b: u16): SerdeHalfValue {
        return SerdeHalfValue {
            kind: SerdeWireKind.BitsU16,
            u16_val: b,
            f32_val: 0.0,
            f64_val: 0.0,
            bytes_val: u16_to_le_bytes(b),
        };
    }

    /// Encode as `f32`.
    pub static fn from_f32(v: f32): SerdeHalfValue {
        return SerdeHalfValue {
            kind: SerdeWireKind.Float32,
            u16_val: 0,
            f32_val: v,
            f64_val: v as f64,
            bytes_val: [0, 0],
        };
    }

    /// Encode as `f64`.
    pub static fn from_f64(v: f64): SerdeHalfValue {
        return SerdeHalfValue {
            kind: SerdeWireKind.Float64,
            u16_val: 0,
            f32_val: v as f32,
            f64_val: v,
            bytes_val: [0, 0],
        };
    }

    /// Encode as 2 little-endian bytes.
    pub static fn from_bytes(b: [2]u8): SerdeHalfValue {
        return SerdeHalfValue {
            kind: SerdeWireKind.Bytes2,
            u16_val: u16_from_le_bytes(b),
            f32_val: 0.0,
            f64_val: 0.0,
            bytes_val: b,
        };
    }
}

/// Serialize `F16` using default `u16` newtype encoding (mirrors `impl Serialize for f16`).
@cfg(FEATURE_SERDE)
pub fn f16_serde_serialize(v: F16): SerdeHalfValue {
    return SerdeHalfValue.from_u16(v.to_bits());
}

/// Serialize `F16` as `f32` (mirrors `f16::serialize_as_f32`).
@cfg(FEATURE_SERDE)
pub fn f16_serde_serialize_as_f32(v: F16): SerdeHalfValue {
    return SerdeHalfValue.from_f32(v.to_f32());
}

/// Serialize `F16` as string into `buf` (mirrors `f16::serialize_as_string`).
@cfg(FEATURE_SERDE)
pub fn f16_serde_serialize_as_string(v: F16, buf: []u8): usize {
    return f16_fmt_display(v, buf);
}

/// Deserialize `F16` from `SerdeHalfValue` (supports `u16`, `f32`, `f64`, and 2-byte buffers).
@cfg(FEATURE_SERDE)
pub fn f16_serde_deserialize(wire: SerdeHalfValue): F16? {
    if (wire.kind == SerdeWireKind.BitsU16) {
        return F16.from_bits(wire.u16_val);
    }
    if (wire.kind == SerdeWireKind.Float32) {
        return F16.from_f32(wire.f32_val);
    }
    if (wire.kind == SerdeWireKind.Float64) {
        return F16.from_f64(wire.f64_val);
    }
    if (wire.kind == SerdeWireKind.Bytes2) {
        return F16.from_le_bytes(wire.bytes_val);
    }
    return null;
}

/// Deserialize `F16` from a string wire representation.
@cfg(FEATURE_SERDE)
pub fn f16_serde_deserialize_str(src: string): F16? {
    return F16.from_str(src);
}

/// Serialize `Bf16` using default `u16` newtype encoding (mirrors `impl Serialize for bf16`).
@cfg(FEATURE_SERDE)
pub fn bf16_serde_serialize(v: Bf16): SerdeHalfValue {
    return SerdeHalfValue.from_u16(v.to_bits());
}

/// Serialize `Bf16` as `f32` (mirrors `bf16::serialize_as_f32`).
@cfg(FEATURE_SERDE)
pub fn bf16_serde_serialize_as_f32(v: Bf16): SerdeHalfValue {
    return SerdeHalfValue.from_f32(v.to_f32());
}

/// Serialize `Bf16` as string into `buf` (mirrors `bf16::serialize_as_string`).
@cfg(FEATURE_SERDE)
pub fn bf16_serde_serialize_as_string(v: Bf16, buf: []u8): usize {
    return bf16_fmt_display(v, buf);
}

/// Deserialize `Bf16` from `SerdeHalfValue` (supports `u16`, `f32`, `f64`, and 2-byte buffers).
@cfg(FEATURE_SERDE)
pub fn bf16_serde_deserialize(wire: SerdeHalfValue): Bf16? {
    if (wire.kind == SerdeWireKind.BitsU16) {
        return Bf16.from_bits(wire.u16_val);
    }
    if (wire.kind == SerdeWireKind.Float32) {
        return Bf16.from_f32(wire.f32_val);
    }
    if (wire.kind == SerdeWireKind.Float64) {
        return Bf16.from_f64(wire.f64_val);
    }
    if (wire.kind == SerdeWireKind.Bytes2) {
        return Bf16.from_le_bytes(wire.bytes_val);
    }
    return null;
}

/// Deserialize `Bf16` from a string wire representation.
@cfg(FEATURE_SERDE)
pub fn bf16_serde_deserialize_str(src: string): Bf16? {
    return Bf16.from_str(src);
}

// ============================================================================
// Zero-Copy Archived Representation (`rkyv` Parity)
// ============================================================================

/// Zero-copy little-endian archived `F16` representation (mirrors `rkyv::Archive` for `f16`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ArchivedF16 {
    pub le_bytes: [2]u8,

    /// Archive an `F16` into portable little-endian bytes.
    pub static fn archive(v: F16): ArchivedF16 {
        return ArchivedF16 { le_bytes: v.to_le_bytes() };
    }

    /// Deserialize back into a native `F16`.
    pub fn deserialize(): F16 {
        return F16.from_le_bytes(_.le_bytes);
    }

    /// Convert directly to `f32` without intermediate allocation.
    pub fn to_f32(): f32 {
        return _.deserialize().to_f32();
    }
}

/// Zero-copy little-endian archived `Bf16` representation (mirrors `rkyv::Archive` for `bf16`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ArchivedBf16 {
    pub le_bytes: [2]u8,

    /// Archive a `Bf16` into portable little-endian bytes.
    pub static fn archive(v: Bf16): ArchivedBf16 {
        return ArchivedBf16 { le_bytes: v.to_le_bytes() };
    }

    /// Deserialize back into a native `Bf16`.
    pub fn deserialize(): Bf16 {
        return Bf16.from_le_bytes(_.le_bytes);
    }

    /// Convert directly to `f32` without intermediate allocation.
    pub fn to_f32(): f32 {
        return _.deserialize().to_f32();
    }
}

// ============================================================================
// Fuzzing / Arbitrary Byte-Stream Construction (`arbitrary` & `bytemuck` Parity)
// ============================================================================

/// Cursor over unstructured fuzzing bytes (mirrors `arbitrary::Unstructured`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ArbitraryCursor {
    pub data: []const u8,
    pub offset: usize,

    /// Create a cursor over `data`.
    pub static fn new(data: []const u8): ArbitraryCursor {
        return ArbitraryCursor { data: data, offset: 0 };
    }

    /// Return remaining unread byte count.
    pub fn remaining(): usize {
        return if (_.offset < _.data.len) (_.data.len - _.offset) else 0;
    }

    /// Read an arbitrary `u16` (returns `0` if fewer than 2 bytes remain).
    pub fn next_u16(*_): u16 {
        if (_.offset + 2 > _.data.len) {
            return 0;
        }
        const b0: u16 = _.data[_.offset] as u16;
        const b1: u16 = _.data[_.offset + 1] as u16;
        _.offset += 2;
        return b0 | (b1 << 8);
    }

    /// Construct an arbitrary `F16` (mirrors `impl Arbitrary for f16`).
    pub fn next_f16(*_): F16 {
        return F16.from_bits(_.next_u16());
    }

    /// Construct an arbitrary `Bf16` (mirrors `impl Arbitrary for bf16`).
    pub fn next_bf16(*_): Bf16 {
        return Bf16.from_bits(_.next_u16());
    }
}

/// Encode a slice of `F16` values into a raw little-endian byte slice (`bytemuck::cast_slice`).
/// Returns number of bytes written (`2 * count`).
pub fn f16_slice_to_le_bytes(src: []const F16, dst: []u8): usize {
    const max_items: usize = dst.len / 2;
    const n: usize = if (src.len < max_items) src.len else max_items;
    let i: usize = 0;
    while (i < n) {
        const b: [2]u8 = src[i].to_le_bytes();
        dst[i * 2] = b[0];
        dst[i * 2 + 1] = b[1];
        i += 1;
    }
    return n * 2;
}

/// Decode a raw little-endian byte slice into a slice of `F16` values.
/// Returns number of `F16` elements decoded.
pub fn le_bytes_to_f16_slice(src: []const u8, dst: []F16): usize {
    const max_items: usize = src.len / 2;
    const n: usize = if (dst.len < max_items) dst.len else max_items;
    let i: usize = 0;
    while (i < n) {
        let b: [2]u8 = undefined;
        b[0] = src[i * 2];
        b[1] = src[i * 2 + 1];
        dst[i] = F16.from_le_bytes(b);
        i += 1;
    }
    return n;
}

/// Encode a slice of `Bf16` values into a raw little-endian byte slice (`bytemuck::cast_slice`).
/// Returns number of bytes written (`2 * count`).
pub fn bf16_slice_to_le_bytes(src: []const Bf16, dst: []u8): usize {
    const max_items: usize = dst.len / 2;
    const n: usize = if (src.len < max_items) src.len else max_items;
    let i: usize = 0;
    while (i < n) {
        const b: [2]u8 = src[i].to_le_bytes();
        dst[i * 2] = b[0];
        dst[i * 2 + 1] = b[1];
        i += 1;
    }
    return n * 2;
}

/// Decode a raw little-endian byte slice into a slice of `Bf16` values.
/// Returns number of `Bf16` elements decoded.
pub fn le_bytes_to_bf16_slice(src: []const u8, dst: []Bf16): usize {
    const max_items: usize = src.len / 2;
    const n: usize = if (dst.len < max_items) dst.len else max_items;
    let i: usize = 0;
    while (i < n) {
        let b: [2]u8 = undefined;
        b[0] = src[i * 2];
        b[1] = src[i * 2 + 1];
        dst[i] = Bf16.from_le_bytes(b);
        i += 1;
    }
    return n;
}
