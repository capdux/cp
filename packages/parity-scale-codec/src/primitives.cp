// packages/parity-scale-codec/src/primitives.cp
// 1:1 port of parity-scale-codec@3.7.5 primitive, NonZero, OptionBool, Duration,
// Range, RangeInclusive, Option, Result, DecodeAll, DecodeLimit, and DecodeWithMemLimit codecs.

const std = @import("std");
import {
    DECODE_ALL_ERR_MSG,
    INVALID_BOOL_MSG,
    INVALID_OPTION_BOOL_MSG,
    INVALID_OPTION_MSG,
    INVALID_RESULT_MSG,
    ZERO_VALUE_MSG,
    DecodeBoolResult,
    DecodeU8Result,
    DecodeU16Result,
    DecodeU32Result,
    DecodeU64Result,
    DecodeU128Result,
    ScaleError,
} from "./error.cp";
import {
    SliceInput,
    VecOutput,
} from "./io.cp";

// ============================================================================
// Result containers for signed integers, floats, OptionBool, Duration, Ranges
// ============================================================================

pub struct DecodeI8Result {
    pub value: i8?,
    pub err: ScaleError?,

    pub static fn ok(v: i8): DecodeI8Result {
        return DecodeI8Result { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeI8Result {
        return DecodeI8Result { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

pub struct DecodeI16Result {
    pub value: i16?,
    pub err: ScaleError?,

    pub static fn ok(v: i16): DecodeI16Result {
        return DecodeI16Result { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeI16Result {
        return DecodeI16Result { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

pub struct DecodeI32Result {
    pub value: i32?,
    pub err: ScaleError?,

    pub static fn ok(v: i32): DecodeI32Result {
        return DecodeI32Result { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeI32Result {
        return DecodeI32Result { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

pub struct DecodeI64Result {
    pub value: i64?,
    pub err: ScaleError?,

    pub static fn ok(v: i64): DecodeI64Result {
        return DecodeI64Result { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeI64Result {
        return DecodeI64Result { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

pub struct DecodeI128Result {
    pub value: i128?,
    pub err: ScaleError?,

    pub static fn ok(v: i128): DecodeI128Result {
        return DecodeI128Result { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeI128Result {
        return DecodeI128Result { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

pub struct DecodeF32Result {
    pub value: f32?,
    pub err: ScaleError?,

    pub static fn ok(v: f32): DecodeF32Result {
        return DecodeF32Result { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeF32Result {
        return DecodeF32Result { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

pub struct DecodeF64Result {
    pub value: f64?,
    pub err: ScaleError?,

    pub static fn ok(v: f64): DecodeF64Result {
        return DecodeF64Result { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeF64Result {
        return DecodeF64Result { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

// ============================================================================
// Primitive Little-Endian Encoders
// ============================================================================

pub fn encodeU8(out: *VecOutput, v: u8): !void {
    try out.pushByte(v);
}

pub fn encodeU16(out: *VecOutput, v: u16): !void {
    let buf: [2]u8 = undefined;
    std.mem.writeInt(u16, &buf, v, .little);
    try out.write(&buf);
}

pub fn encodeU32(out: *VecOutput, v: u32): !void {
    let buf: [4]u8 = undefined;
    std.mem.writeInt(u32, &buf, v, .little);
    try out.write(&buf);
}

pub fn encodeU64(out: *VecOutput, v: u64): !void {
    let buf: [8]u8 = undefined;
    std.mem.writeInt(u64, &buf, v, .little);
    try out.write(&buf);
}

pub fn encodeU128(out: *VecOutput, v: u128): !void {
    let buf: [16]u8 = undefined;
    std.mem.writeInt(u128, &buf, v, .little);
    try out.write(&buf);
}

pub fn encodeI8(out: *VecOutput, v: i8): !void {
    try out.pushByte(@as(u8, @bitCast(v)));
}

pub fn encodeI16(out: *VecOutput, v: i16): !void {
    let buf: [2]u8 = undefined;
    std.mem.writeInt(i16, &buf, v, .little);
    try out.write(&buf);
}

pub fn encodeI32(out: *VecOutput, v: i32): !void {
    let buf: [4]u8 = undefined;
    std.mem.writeInt(i32, &buf, v, .little);
    try out.write(&buf);
}

pub fn encodeI64(out: *VecOutput, v: i64): !void {
    let buf: [8]u8 = undefined;
    std.mem.writeInt(i64, &buf, v, .little);
    try out.write(&buf);
}

pub fn encodeI128(out: *VecOutput, v: i128): !void {
    let buf: [16]u8 = undefined;
    std.mem.writeInt(i128, &buf, v, .little);
    try out.write(&buf);
}

pub fn encodeF32(out: *VecOutput, v: f32): !void {
    const bits: u32 = @bitCast(v);
    try encodeU32(out, bits);
}

pub fn encodeF64(out: *VecOutput, v: f64): !void {
    const bits: u64 = @bitCast(v);
    try encodeU64(out, bits);
}

pub fn encodeBool(out: *VecOutput, v: bool): !void {
    try out.pushByte(if (v) 1 else 0);
}

// ============================================================================
// Primitive Little-Endian Decoders
// ============================================================================

pub fn decodeU8(input: *SliceInput): DecodeU8Result {
    return input.readByte();
}

pub fn decodeU16(input: *SliceInput): DecodeU16Result {
    let buf: [2]u8 = undefined;
    if (err := input.read(&buf)) return DecodeU16Result.fail(err);
    return DecodeU16Result.ok(std.mem.readInt(u16, &buf, .little));
}

pub fn decodeU32(input: *SliceInput): DecodeU32Result {
    let buf: [4]u8 = undefined;
    if (err := input.read(&buf)) return DecodeU32Result.fail(err);
    return DecodeU32Result.ok(std.mem.readInt(u32, &buf, .little));
}

pub fn decodeU64(input: *SliceInput): DecodeU64Result {
    let buf: [8]u8 = undefined;
    if (err := input.read(&buf)) return DecodeU64Result.fail(err);
    return DecodeU64Result.ok(std.mem.readInt(u64, &buf, .little));
}

pub fn decodeU128(input: *SliceInput): DecodeU128Result {
    let buf: [16]u8 = undefined;
    if (err := input.read(&buf)) return DecodeU128Result.fail(err);
    return DecodeU128Result.ok(std.mem.readInt(u128, &buf, .little));
}

pub fn decodeI8(input: *SliceInput): DecodeI8Result {
    const r = input.readByte();
    const b = r.value ?? return DecodeI8Result.fail(r.err ?? ScaleError.fromStr("Failed to read i8"));
    return DecodeI8Result.ok(@as(i8, @bitCast(b)));
}

pub fn decodeI16(input: *SliceInput): DecodeI16Result {
    let buf: [2]u8 = undefined;
    if (err := input.read(&buf)) return DecodeI16Result.fail(err);
    return DecodeI16Result.ok(std.mem.readInt(i16, &buf, .little));
}

pub fn decodeI32(input: *SliceInput): DecodeI32Result {
    let buf: [4]u8 = undefined;
    if (err := input.read(&buf)) return DecodeI32Result.fail(err);
    return DecodeI32Result.ok(std.mem.readInt(i32, &buf, .little));
}

pub fn decodeI64(input: *SliceInput): DecodeI64Result {
    let buf: [8]u8 = undefined;
    if (err := input.read(&buf)) return DecodeI64Result.fail(err);
    return DecodeI64Result.ok(std.mem.readInt(i64, &buf, .little));
}

pub fn decodeI128(input: *SliceInput): DecodeI128Result {
    let buf: [16]u8 = undefined;
    if (err := input.read(&buf)) return DecodeI128Result.fail(err);
    return DecodeI128Result.ok(std.mem.readInt(i128, &buf, .little));
}

pub fn decodeF32(input: *SliceInput): DecodeF32Result {
    const r = decodeU32(input);
    const bits = r.value ?? return DecodeF32Result.fail(r.err ?? ScaleError.fromStr("Failed to read f32"));
    return DecodeF32Result.ok(@as(f32, @bitCast(bits)));
}

pub fn decodeF64(input: *SliceInput): DecodeF64Result {
    const r = decodeU64(input);
    const bits = r.value ?? return DecodeF64Result.fail(r.err ?? ScaleError.fromStr("Failed to read f64"));
    return DecodeF64Result.ok(@as(f64, @bitCast(bits)));
}

pub fn decodeBool(input: *SliceInput): DecodeBoolResult {
    const r = input.readByte();
    const b = r.value ?? return DecodeBoolResult.fail(r.err ?? ScaleError.fromStr(INVALID_BOOL_MSG));
    if (b == 0) return DecodeBoolResult.ok(false);
    if (b == 1) return DecodeBoolResult.ok(true);
    return DecodeBoolResult.fail(ScaleError.fromStr(INVALID_BOOL_MSG));
}

// ============================================================================
// NonZero Integer Decoders (rejecting 0 per parity-scale-codec/src/codec.rs)
// ============================================================================

pub fn decodeNonZeroU8(input: *SliceInput): DecodeU8Result {
    const r = decodeU8(input);
    const v = r.value ?? return r;
    if (v == 0) return DecodeU8Result.fail(ScaleError.fromStr(ZERO_VALUE_MSG));
    return DecodeU8Result.ok(v);
}

pub fn decodeNonZeroU16(input: *SliceInput): DecodeU16Result {
    const r = decodeU16(input);
    const v = r.value ?? return r;
    if (v == 0) return DecodeU16Result.fail(ScaleError.fromStr(ZERO_VALUE_MSG));
    return DecodeU16Result.ok(v);
}

pub fn decodeNonZeroU32(input: *SliceInput): DecodeU32Result {
    const r = decodeU32(input);
    const v = r.value ?? return r;
    if (v == 0) return DecodeU32Result.fail(ScaleError.fromStr(ZERO_VALUE_MSG));
    return DecodeU32Result.ok(v);
}

pub fn decodeNonZeroU64(input: *SliceInput): DecodeU64Result {
    const r = decodeU64(input);
    const v = r.value ?? return r;
    if (v == 0) return DecodeU64Result.fail(ScaleError.fromStr(ZERO_VALUE_MSG));
    return DecodeU64Result.ok(v);
}

pub fn decodeNonZeroU128(input: *SliceInput): DecodeU128Result {
    const r = decodeU128(input);
    const v = r.value ?? return r;
    if (v == 0) return DecodeU128Result.fail(ScaleError.fromStr(ZERO_VALUE_MSG));
    return DecodeU128Result.ok(v);
}

pub fn decodeNonZeroI8(input: *SliceInput): DecodeI8Result {
    const r = decodeI8(input);
    const v = r.value ?? return r;
    if (v == 0) return DecodeI8Result.fail(ScaleError.fromStr(ZERO_VALUE_MSG));
    return DecodeI8Result.ok(v);
}

pub fn decodeNonZeroI16(input: *SliceInput): DecodeI16Result {
    const r = decodeI16(input);
    const v = r.value ?? return r;
    if (v == 0) return DecodeI16Result.fail(ScaleError.fromStr(ZERO_VALUE_MSG));
    return DecodeI16Result.ok(v);
}

pub fn decodeNonZeroI32(input: *SliceInput): DecodeI32Result {
    const r = decodeI32(input);
    const v = r.value ?? return r;
    if (v == 0) return DecodeI32Result.fail(ScaleError.fromStr(ZERO_VALUE_MSG));
    return DecodeI32Result.ok(v);
}

pub fn decodeNonZeroI64(input: *SliceInput): DecodeI64Result {
    const r = decodeI64(input);
    const v = r.value ?? return r;
    if (v == 0) return DecodeI64Result.fail(ScaleError.fromStr(ZERO_VALUE_MSG));
    return DecodeI64Result.ok(v);
}

pub fn decodeNonZeroI128(input: *SliceInput): DecodeI128Result {
    const r = decodeI128(input);
    const v = r.value ?? return r;
    if (v == 0) return DecodeI128Result.fail(ScaleError.fromStr(ZERO_VALUE_MSG));
    return DecodeI128Result.ok(v);
}

// ============================================================================
// OptionBool (single-byte SCALE encoding: 0x00 = None, 0x01 = Some(true), 0x02 = Some(false))
// ============================================================================

/// Special single-byte encoding for `Option<bool>` matching `parity_scale_codec::OptionBool`.
pub struct OptionBool {
    pub value: bool?,

    pub static fn none(): OptionBool {
        return OptionBool { value: null };
    }

    pub static fn some(b: bool): OptionBool {
        return OptionBool { value: b };
    }

    pub fn eql(other: OptionBool): bool {
        if (a := _.value) {
            if (b := other.value) return a == b;
            return false;
        }
        return other.value == null;
    }

    pub fn sizeHint(): usize {
        return 1;
    }

    pub fn encodeTo(out: *VecOutput): !void {
        if (b := _.value) {
            try out.pushByte(if (b) 0x01 else 0x02);
        } else {
            try out.pushByte(0x00);
        }
    }

    pub fn encode(allocator: std.mem.Allocator): ![]u8 {
        let out = try VecOutput.initCapacity(allocator, 1);
        errdefer out.deinit();
        try _.encodeTo(&out);
        return out.toOwnedSlice();
    }

    pub static fn decode(input: *SliceInput): DecodeOptionBoolResult {
        const r = input.readByte();
        const b = r.value ?? return DecodeOptionBoolResult.fail(r.err ?? ScaleError.fromStr(INVALID_OPTION_BOOL_MSG));
        if (b == 0x00) return DecodeOptionBoolResult.ok(OptionBool.none());
        if (b == 0x01) return DecodeOptionBoolResult.ok(OptionBool.some(true));
        if (b == 0x02) return DecodeOptionBoolResult.ok(OptionBool.some(false));
        return DecodeOptionBoolResult.fail(ScaleError.fromStr(INVALID_OPTION_BOOL_MSG));
    }
}

pub struct DecodeOptionBoolResult {
    pub value: OptionBool?,
    pub err: ScaleError?,

    pub static fn ok(v: OptionBool): DecodeOptionBoolResult {
        return DecodeOptionBoolResult { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeOptionBoolResult {
        return DecodeOptionBoolResult { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

// ============================================================================
// Standard SCALE Option / Result tag helpers
// ============================================================================

/// Encodes the SCALE `Option` discriminant byte (`0x00` for `None`, `0x01` for `Some`).
pub fn encodeOptionTag(out: *VecOutput, is_some: bool): !void {
    try out.pushByte(if (is_some) 0x01 else 0x00);
}

/// Decodes a SCALE `Option` discriminant byte (`false` = None, `true` = Some).
pub fn decodeOptionTag(input: *SliceInput): DecodeBoolResult {
    const r = input.readByte();
    const b = r.value ?? return DecodeBoolResult.fail(r.err ?? ScaleError.fromStr(INVALID_OPTION_MSG));
    if (b == 0x00) return DecodeBoolResult.ok(false);
    if (b == 0x01) return DecodeBoolResult.ok(true);
    return DecodeBoolResult.fail(ScaleError.fromStr(INVALID_OPTION_MSG));
}

/// Encodes the SCALE `Result` discriminant byte (`0x00` for `Ok`, `0x01` for `Err`).
pub fn encodeResultTag(out: *VecOutput, is_ok: bool): !void {
    try out.pushByte(if (is_ok) 0x00 else 0x01);
}

/// Decodes a SCALE `Result` discriminant byte (`true` = Ok, `false` = Err).
pub fn decodeResultTag(input: *SliceInput): DecodeBoolResult {
    const r = input.readByte();
    const b = r.value ?? return DecodeBoolResult.fail(r.err ?? ScaleError.fromStr(INVALID_RESULT_MSG));
    if (b == 0x00) return DecodeBoolResult.ok(true);
    if (b == 0x01) return DecodeBoolResult.ok(false);
    return DecodeBoolResult.fail(ScaleError.fromStr(INVALID_RESULT_MSG));
}

// ============================================================================
// Duration (u64 secs + u32 nanos, nanos < 1_000_000_000)
// ============================================================================

/// SCALE-compatible `core::time::Duration` (encoded as `(u64, u32)` little-endian).
pub struct ScaleDuration {
    pub secs: u64,
    pub nanos: u32,

    pub static fn new(secs: u64, nanos: u32): ScaleDuration {
        const extra_secs: u64 = @as(u64, @intCast(nanos / 1_000_000_000));
        const rem_nanos: u32 = nanos % 1_000_000_000;
        return ScaleDuration {
            secs: secs + extra_secs,
            nanos: rem_nanos,
        };
    }

    pub fn eql(other: ScaleDuration): bool {
        return _.secs == other.secs && _.nanos == other.nanos;
    }

    pub fn encodeTo(out: *VecOutput): !void {
        try encodeU64(out, _.secs);
        try encodeU32(out, _.nanos);
    }

    pub static fn decode(input: *SliceInput): DecodeDurationResult {
        const s_res = decodeU64(input);
        const secs = s_res.value ?? return DecodeDurationResult.fail(s_res.err ?? ScaleError.fromStr("Failed to decode Duration secs"));
        const n_res = decodeU32(input);
        const nanos = n_res.value ?? return DecodeDurationResult.fail(n_res.err ?? ScaleError.fromStr("Failed to decode Duration nanos"));
        if (nanos >= 1_000_000_000) {
            return DecodeDurationResult.fail(ScaleError.fromStr("Invalid Duration: nanos >= 1_000_000_000"));
        }
        return DecodeDurationResult.ok(ScaleDuration { secs: secs, nanos: nanos });
    }
}

pub struct DecodeDurationResult {
    pub value: ScaleDuration?,
    pub err: ScaleError?,

    pub static fn ok(v: ScaleDuration): DecodeDurationResult {
        return DecodeDurationResult { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeDurationResult {
        return DecodeDurationResult { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

// ============================================================================
// Range / RangeInclusive for u32 & u64
// ============================================================================

/// SCALE-compatible `core::ops::Range<u64>`.
pub struct ScaleRangeU64 {
    pub start: u64,
    pub end: u64,

    pub static fn new(start: u64, end: u64): ScaleRangeU64 {
        return ScaleRangeU64 { start: start, end: end };
    }

    pub fn eql(other: ScaleRangeU64): bool {
        return _.start == other.start && _.end == other.end;
    }

    pub fn encodeTo(out: *VecOutput): !void {
        try encodeU64(out, _.start);
        try encodeU64(out, _.end);
    }

    pub static fn decode(input: *SliceInput): DecodeRangeU64Result {
        const s_res = decodeU64(input);
        const start = s_res.value ?? return DecodeRangeU64Result.fail(s_res.err ?? ScaleError.fromStr("Failed to decode Range start"));
        const e_res = decodeU64(input);
        const end = e_res.value ?? return DecodeRangeU64Result.fail(e_res.err ?? ScaleError.fromStr("Failed to decode Range end"));
        return DecodeRangeU64Result.ok(ScaleRangeU64 { start: start, end: end });
    }
}

pub struct DecodeRangeU64Result {
    pub value: ScaleRangeU64?,
    pub err: ScaleError?,

    pub static fn ok(v: ScaleRangeU64): DecodeRangeU64Result {
        return DecodeRangeU64Result { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeRangeU64Result {
        return DecodeRangeU64Result { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

// ============================================================================
// DecodeAll verification helper
// ============================================================================

/// Verifies that a `SliceInput` has been completely consumed (`DecodeAll` post-condition).
pub fn ensureAllConsumed(input: *SliceInput): ScaleError? {
    if (!input.isEmpty()) {
        return ScaleError.fromStr(DECODE_ALL_ERR_MSG);
    }
    return null;
}

/// Decodes a `u32` and requires all input bytes to be consumed (`u32::decode_all`).
pub fn decodeAllU32(bytes: []const u8): DecodeU32Result {
    let input = SliceInput.init(bytes);
    const res = decodeU32(&input);
    if (!res.isOk()) return res;
    if (err := ensureAllConsumed(&input)) return DecodeU32Result.fail(err);
    return res;
}

/// Decodes a `u64` and requires all input bytes to be consumed (`u64::decode_all`).
pub fn decodeAllU64(bytes: []const u8): DecodeU64Result {
    let input = SliceInput.init(bytes);
    const res = decodeU64(&input);
    if (!res.isOk()) return res;
    if (err := ensureAllConsumed(&input)) return DecodeU64Result.fail(err);
    return res;
}
