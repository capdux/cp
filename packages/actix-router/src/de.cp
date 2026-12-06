// packages/actix-router/src/de.cp — Percent-decoding PathDeserializer for typed segment extraction
// Ported 1:1 from actix-router 0.5.6 `src/de.rs`

import { Quoter } from "./quoter.cp";
import { Path } from "./path.cp";
import { sliceEq } from "./pattern.cp";

/// Error kind returned by `PathDeserializer`.
pub enum DeErrorKind {
    /// No error.
    Ok,
    /// Parameter count did not match expected count.
    WrongParamCount,
    /// Named or indexed parameter was not found.
    MissingParam,
    /// Value could not be parsed into the requested scalar type.
    ParseError,
    /// Requested type is unsupported by `PathDeserializer`.
    UnsupportedType,
    /// Decoded value exceeded destination buffer capacity.
    BufferTooSmall,
}

/// Typed deserialization result for `bool`.
pub struct BoolDeResult {
    pub ok: bool,
    pub value: bool,
    pub err: DeErrorKind,

    pub static fn success(v: bool): BoolDeResult {
        return BoolDeResult { ok: true, value: v, err: DeErrorKind.Ok };
    }

    pub static fn failure(e: DeErrorKind): BoolDeResult {
        return BoolDeResult { ok: false, value: false, err: e };
    }
}

/// Typed deserialization result for signed 64-bit integers.
pub struct I64DeResult {
    pub ok: bool,
    pub value: i64,
    pub err: DeErrorKind,

    pub static fn success(v: i64): I64DeResult {
        return I64DeResult { ok: true, value: v, err: DeErrorKind.Ok };
    }

    pub static fn failure(e: DeErrorKind): I64DeResult {
        return I64DeResult { ok: false, value: 0, err: e };
    }
}

/// Typed deserialization result for unsigned 64-bit integers.
pub struct U64DeResult {
    pub ok: bool,
    pub value: u64,
    pub err: DeErrorKind,

    pub static fn success(v: u64): U64DeResult {
        return U64DeResult { ok: true, value: v, err: DeErrorKind.Ok };
    }

    pub static fn failure(e: DeErrorKind): U64DeResult {
        return U64DeResult { ok: false, value: 0, err: e };
    }
}

/// Typed deserialization result for `f64`.
pub struct F64DeResult {
    pub ok: bool,
    pub value: f64,
    pub err: DeErrorKind,

    pub static fn success(v: f64): F64DeResult {
        return F64DeResult { ok: true, value: v, err: DeErrorKind.Ok };
    }

    pub static fn failure(e: DeErrorKind): F64DeResult {
        return F64DeResult { ok: false, value: 0.0, err: e };
    }
}

/// Parse a `bool` (`"true"` or `"false"`).
pub fn parseBool(s: []const u8): BoolDeResult {
    if (sliceEq(s, "true")) return BoolDeResult.success(true);
    if (sliceEq(s, "false")) return BoolDeResult.success(false);
    return BoolDeResult.failure(DeErrorKind.ParseError);
}

/// Parse an unsigned 64-bit decimal integer with overflow detection.
pub fn parseU64(s: []const u8): U64DeResult {
    if (s.len == 0) return U64DeResult.failure(DeErrorKind.ParseError);
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c < '0' || c > '9') return U64DeResult.failure(DeErrorKind.ParseError);
        const digit = u64(c - '0');
        if (acc > (0xFFFFFFFFFFFFFFFF - digit) / 10) {
            return U64DeResult.failure(DeErrorKind.ParseError);
        }
        acc = acc * 10 + digit;
        i += 1;
    }
    return U64DeResult.success(acc);
}

/// Parse a signed 64-bit decimal integer with optional leading `+` or `-`.
pub fn parseI64(s: []const u8): I64DeResult {
    if (s.len == 0) return I64DeResult.failure(DeErrorKind.ParseError);
    let neg = false;
    let start: usize = 0;
    if (s[0] == '-') {
        neg = true;
        start = 1;
    } else if (s[0] == '+') {
        start = 1;
    }
    if (start >= s.len) return I64DeResult.failure(DeErrorKind.ParseError);

    const ures = parseU64(s[start..s.len]);
    if (!ures.ok) return I64DeResult.failure(DeErrorKind.ParseError);
    const mag = ures.value;

    if (neg) {
        if (mag > 0x8000000000000000) return I64DeResult.failure(DeErrorKind.ParseError);
        if (mag == 0x8000000000000000) return I64DeResult.success(-9223372036854775807 - 1);
        return I64DeResult.success(-(mag as i64));
    }
    if (mag > 0x7FFFFFFFFFFFFFFF) return I64DeResult.failure(DeErrorKind.ParseError);
    return I64DeResult.success(mag as i64);
}

/// Parse a decimal floating-point number (`[+-]?digits(.digits)?([eE][+-]?digits)?`).
pub fn parseF64(s: []const u8): F64DeResult {
    if (s.len == 0) return F64DeResult.failure(DeErrorKind.ParseError);
    let idx: usize = 0;
    let neg = false;
    if (s[idx] == '-') {
        neg = true;
        idx += 1;
    } else if (s[idx] == '+') {
        idx += 1;
    }
    if (idx >= s.len) return F64DeResult.failure(DeErrorKind.ParseError);

    let int_part: f64 = 0.0;
    let saw_digit = false;
    while (idx < s.len && s[idx] >= '0' && s[idx] <= '9') {
        saw_digit = true;
        int_part = int_part * 10.0 + f64(s[idx] - '0');
        idx += 1;
    }

    let frac_part: f64 = 0.0;
    let frac_scale: f64 = 0.1;
    if (idx < s.len && s[idx] == '.') {
        idx += 1;
        while (idx < s.len && s[idx] >= '0' && s[idx] <= '9') {
            saw_digit = true;
            frac_part += f64(s[idx] - '0') * frac_scale;
            frac_scale *= 0.1;
            idx += 1;
        }
    }

    if (!saw_digit) return F64DeResult.failure(DeErrorKind.ParseError);
    let val = int_part + frac_part;

    if (idx < s.len && (s[idx] == 'e' || s[idx] == 'E')) {
        idx += 1;
        let exp_neg = false;
        if (idx < s.len && s[idx] == '-') {
            exp_neg = true;
            idx += 1;
        } else if (idx < s.len && s[idx] == '+') {
            idx += 1;
        }
        if (idx >= s.len || s[idx] < '0' || s[idx] > '9') {
            return F64DeResult.failure(DeErrorKind.ParseError);
        }
        let exp_val: i32 = 0;
        while (idx < s.len && s[idx] >= '0' && s[idx] <= '9') {
            exp_val = exp_val * 10 + i32(s[idx] - '0');
            if (exp_val > 308) return F64DeResult.failure(DeErrorKind.ParseError);
            idx += 1;
        }
        let k: i32 = 0;
        while (k < exp_val) {
            if (exp_neg) {
                val *= 0.1;
            } else {
                val *= 10.0;
            }
            k += 1;
        }
    }

    if (idx != s.len) return F64DeResult.failure(DeErrorKind.ParseError);
    if (neg) val = -val;
    return F64DeResult.success(val);
}

/// Percent-decoding deserializer over captured dynamic segments of a `Path`.
///
/// Mirrors upstream `actix_router::PathDeserializer`: decodes `%XX` sequences
/// using `Quoter.full()` before parsing scalar or string values.
pub struct PathDeserializer {
    /// Snapshot of the matched `Path`.
    pub path: Path,

    /// Construct a `PathDeserializer` from a matched `Path`.
    pub static fn new(path: Path): PathDeserializer {
        return PathDeserializer { path: path };
    }

    /// Percent-decode raw segment value `raw` into `dst`, returning the decoded slice.
    static fn decodeValue(raw: []const u8, dst: []u8): ([]const u8)? {
        const q = Quoter.full();
        if (n := q.requoteInto(raw, dst)) {
            return dst[0..n];
        }
        if (raw.len > dst.len) return null;
        let i: usize = 0;
        while (i < raw.len) {
            dst[i] = raw[i];
            i += 1;
        }
        return dst[0..raw.len];
    }

    /// Deserialize the single captured segment as a `bool`.
    pub fn deserializeBool(): BoolDeResult {
        if (_.path.segmentCount() != 1) return BoolDeResult.failure(DeErrorKind.WrongParamCount);
        return _.deserializeBoolAt(0);
    }

    /// Deserialize segment at `idx` as a `bool`.
    pub fn deserializeBoolAt(idx: usize): BoolDeResult {
        const raw = _.path.at(idx) orelse return BoolDeResult.failure(DeErrorKind.MissingParam);
        let buf: [256]u8 = [0; 256];
        const decoded = PathDeserializer.decodeValue(raw, buf[0..256]) orelse return BoolDeResult.failure(DeErrorKind.BufferTooSmall);
        return parseBool(decoded);
    }

    /// Deserialize named segment `name` as a `bool`.
    pub fn deserializeBoolByName(name: []const u8): BoolDeResult {
        const raw = _.path.get(name) orelse return BoolDeResult.failure(DeErrorKind.MissingParam);
        let buf: [256]u8 = [0; 256];
        const decoded = PathDeserializer.decodeValue(raw, buf[0..256]) orelse return BoolDeResult.failure(DeErrorKind.BufferTooSmall);
        return parseBool(decoded);
    }

    /// Deserialize the single captured segment as an `i64`.
    pub fn deserializeI64(): I64DeResult {
        if (_.path.segmentCount() != 1) return I64DeResult.failure(DeErrorKind.WrongParamCount);
        return _.deserializeI64At(0);
    }

    /// Deserialize segment at `idx` as an `i64`.
    pub fn deserializeI64At(idx: usize): I64DeResult {
        const raw = _.path.at(idx) orelse return I64DeResult.failure(DeErrorKind.MissingParam);
        let buf: [256]u8 = [0; 256];
        const decoded = PathDeserializer.decodeValue(raw, buf[0..256]) orelse return I64DeResult.failure(DeErrorKind.BufferTooSmall);
        return parseI64(decoded);
    }

    /// Deserialize named segment `name` as an `i64`.
    pub fn deserializeI64ByName(name: []const u8): I64DeResult {
        const raw = _.path.get(name) orelse return I64DeResult.failure(DeErrorKind.MissingParam);
        let buf: [256]u8 = [0; 256];
        const decoded = PathDeserializer.decodeValue(raw, buf[0..256]) orelse return I64DeResult.failure(DeErrorKind.BufferTooSmall);
        return parseI64(decoded);
    }

    /// Deserialize the single captured segment as a `u64`.
    pub fn deserializeU64(): U64DeResult {
        if (_.path.segmentCount() != 1) return U64DeResult.failure(DeErrorKind.WrongParamCount);
        return _.deserializeU64At(0);
    }

    /// Deserialize segment at `idx` as a `u64`.
    pub fn deserializeU64At(idx: usize): U64DeResult {
        const raw = _.path.at(idx) orelse return U64DeResult.failure(DeErrorKind.MissingParam);
        let buf: [256]u8 = [0; 256];
        const decoded = PathDeserializer.decodeValue(raw, buf[0..256]) orelse return U64DeResult.failure(DeErrorKind.BufferTooSmall);
        return parseU64(decoded);
    }

    /// Deserialize named segment `name` as a `u64`.
    pub fn deserializeU64ByName(name: []const u8): U64DeResult {
        const raw = _.path.get(name) orelse return U64DeResult.failure(DeErrorKind.MissingParam);
        let buf: [256]u8 = [0; 256];
        const decoded = PathDeserializer.decodeValue(raw, buf[0..256]) orelse return U64DeResult.failure(DeErrorKind.BufferTooSmall);
        return parseU64(decoded);
    }

    /// Deserialize the single captured segment as an `f64`.
    pub fn deserializeF64(): F64DeResult {
        if (_.path.segmentCount() != 1) return F64DeResult.failure(DeErrorKind.WrongParamCount);
        return _.deserializeF64At(0);
    }

    /// Deserialize segment at `idx` as an `f64`.
    pub fn deserializeF64At(idx: usize): F64DeResult {
        const raw = _.path.at(idx) orelse return F64DeResult.failure(DeErrorKind.MissingParam);
        let buf: [256]u8 = [0; 256];
        const decoded = PathDeserializer.decodeValue(raw, buf[0..256]) orelse return F64DeResult.failure(DeErrorKind.BufferTooSmall);
        return parseF64(decoded);
    }

    /// Deserialize named segment `name` as an `f64`.
    pub fn deserializeF64ByName(name: []const u8): F64DeResult {
        const raw = _.path.get(name) orelse return F64DeResult.failure(DeErrorKind.MissingParam);
        let buf: [256]u8 = [0; 256];
        const decoded = PathDeserializer.decodeValue(raw, buf[0..256]) orelse return F64DeResult.failure(DeErrorKind.BufferTooSmall);
        return parseF64(decoded);
    }

    /// Deserialize named segment `name` into `dst` with full percent-decoding.
    ///
    /// Returns the number of bytes written into `dst`, or `null` if missing or buffer too small.
    pub fn deserializeStringByName(name: []const u8, dst: []u8): usize? {
        const raw = _.path.get(name) orelse return null;
        const decoded = PathDeserializer.decodeValue(raw, dst) orelse return null;
        return decoded.len;
    }

    /// Deserialize segment at `idx` into `dst` with full percent-decoding.
    pub fn deserializeStringAt(idx: usize, dst: []u8): usize? {
        const raw = _.path.at(idx) orelse return null;
        const decoded = PathDeserializer.decodeValue(raw, dst) orelse return null;
        return decoded.len;
    }
}
