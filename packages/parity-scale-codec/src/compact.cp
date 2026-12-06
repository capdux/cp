// packages/parity-scale-codec/src/compact.cp
// 1:1 port of parity-scale-codec@3.7.5 `compact.rs` (all 4 SCALE compact encoding modes,
// strict canonical / minimal encoding validation, CompactLen, Compact wrappers, and length helpers).

const std = @import("std");
import {
    DecodeU8Result,
    DecodeU16Result,
    DecodeU32Result,
    DecodeU64Result,
    DecodeU128Result,
    DecodeUsizeResult,
    ScaleError,
    U8_OUT_OF_RANGE,
    U16_OUT_OF_RANGE,
    U32_OUT_OF_RANGE,
    U64_OUT_OF_RANGE,
    U128_OUT_OF_RANGE,
} from "./error.cp";
import {
    FixedOutput,
    SliceInput,
    VecOutput,
} from "./io.cp";

/// Threshold for single-byte compact encoding mode (`0b00`: 0..=63).
pub const COMPACT_MODE_SINGLE_MAX: u128 = 0b0011_1111;

/// Threshold for two-byte compact encoding mode (`0b01`: 64..=16383).
pub const COMPACT_MODE_TWO_MAX: u128 = 0b0011_1111_1111_1111;

/// Threshold for four-byte compact encoding mode (`0b10`: 16384..=1073741823).
pub const COMPACT_MODE_FOUR_MAX: u128 = 0b0011_1111_1111_1111_1111_1111_1111_1111;

/// Compact-encoded wrapper for `u8`.
pub struct CompactU8 {
    pub value: u8,

    pub static fn from(v: u8): CompactU8 {
        return CompactU8 { value: v };
    }

    pub fn intoInner(): u8 {
        return _.value;
    }

    pub fn compactLen(): usize {
        return compactLenU8(_.value);
    }

    pub fn encodeTo(out: *VecOutput): !void {
        try encodeCompactU8(out, _.value);
    }

    pub fn encode(allocator: std.mem.Allocator): ![]u8 {
        let out = try VecOutput.initCapacity(allocator, _.compactLen());
        errdefer out.deinit();
        try encodeCompactU8(&out, _.value);
        return out.toOwnedSlice();
    }

    pub static fn decode(input: *SliceInput): DecodeU8Result {
        return decodeCompactU8(input);
    }
}

/// Compact-encoded wrapper for `u16`.
pub struct CompactU16 {
    pub value: u16,

    pub static fn from(v: u16): CompactU16 {
        return CompactU16 { value: v };
    }

    pub fn intoInner(): u16 {
        return _.value;
    }

    pub fn compactLen(): usize {
        return compactLenU16(_.value);
    }

    pub fn encodeTo(out: *VecOutput): !void {
        try encodeCompactU16(out, _.value);
    }

    pub fn encode(allocator: std.mem.Allocator): ![]u8 {
        let out = try VecOutput.initCapacity(allocator, _.compactLen());
        errdefer out.deinit();
        try encodeCompactU16(&out, _.value);
        return out.toOwnedSlice();
    }

    pub static fn decode(input: *SliceInput): DecodeU16Result {
        return decodeCompactU16(input);
    }
}

/// Compact-encoded wrapper for `u32`.
pub struct CompactU32 {
    pub value: u32,

    pub static fn from(v: u32): CompactU32 {
        return CompactU32 { value: v };
    }

    pub fn intoInner(): u32 {
        return _.value;
    }

    pub fn compactLen(): usize {
        return compactLenU32(_.value);
    }

    pub fn encodeTo(out: *VecOutput): !void {
        try encodeCompactU32(out, _.value);
    }

    pub fn encode(allocator: std.mem.Allocator): ![]u8 {
        let out = try VecOutput.initCapacity(allocator, _.compactLen());
        errdefer out.deinit();
        try encodeCompactU32(&out, _.value);
        return out.toOwnedSlice();
    }

    pub static fn decode(input: *SliceInput): DecodeU32Result {
        return decodeCompactU32(input);
    }
}

/// Compact-encoded wrapper for `u64`.
pub struct CompactU64 {
    pub value: u64,

    pub static fn from(v: u64): CompactU64 {
        return CompactU64 { value: v };
    }

    pub fn intoInner(): u64 {
        return _.value;
    }

    pub fn compactLen(): usize {
        return compactLenU64(_.value);
    }

    pub fn encodeTo(out: *VecOutput): !void {
        try encodeCompactU64(out, _.value);
    }

    pub fn encode(allocator: std.mem.Allocator): ![]u8 {
        let out = try VecOutput.initCapacity(allocator, _.compactLen());
        errdefer out.deinit();
        try encodeCompactU64(&out, _.value);
        return out.toOwnedSlice();
    }

    pub static fn decode(input: *SliceInput): DecodeU64Result {
        return decodeCompactU64(input);
    }
}

/// Compact-encoded wrapper for `u128`.
pub struct CompactU128 {
    pub value: u128,

    pub static fn from(v: u128): CompactU128 {
        return CompactU128 { value: v };
    }

    pub fn intoInner(): u128 {
        return _.value;
    }

    pub fn compactLen(): usize {
        return compactLenU128(_.value);
    }

    pub fn encodeTo(out: *VecOutput): !void {
        try encodeCompactU128(out, _.value);
    }

    pub fn encode(allocator: std.mem.Allocator): ![]u8 {
        let out = try VecOutput.initCapacity(allocator, _.compactLen());
        errdefer out.deinit();
        try encodeCompactU128(&out, _.value);
        return out.toOwnedSlice();
    }

    pub static fn decode(input: *SliceInput): DecodeU128Result {
        return decodeCompactU128(input);
    }
}

/// Returns the SCALE compact encoded byte length of a `u8` (1 or 2).
pub fn compactLenU8(val: u8): usize {
    return if (val <= 0b0011_1111) 1 else 2;
}

/// Returns the SCALE compact encoded byte length of a `u16` (1, 2, or 4).
pub fn compactLenU16(val: u16): usize {
    if (val <= 0b0011_1111) return 1;
    if (val <= 0b0011_1111_1111_1111) return 2;
    return 4;
}

/// Returns the SCALE compact encoded byte length of a `u32` (1, 2, 4, or 5).
pub fn compactLenU32(val: u32): usize {
    if (val <= 0b0011_1111) return 1;
    if (val <= 0b0011_1111_1111_1111) return 2;
    if (val <= 0b0011_1111_1111_1111_1111_1111_1111_1111) return 4;
    return 5;
}

/// Returns the SCALE compact encoded byte length of a `u64` (1..=9).
pub fn compactLenU64(val: u64): usize {
    if (val <= 0b0011_1111) return 1;
    if (val <= 0b0011_1111_1111_1111) return 2;
    if (val <= 0b0011_1111_1111_1111_1111_1111_1111_1111) return 4;
    const lz: usize = @as(usize, @intCast(@clz(val)));
    return (8 - (lz / 8)) + 1;
}

/// Returns the SCALE compact encoded byte length of a `u128` (1..=17).
pub fn compactLenU128(val: u128): usize {
    if (val <= 0b0011_1111) return 1;
    if (val <= 0b0011_1111_1111_1111) return 2;
    if (val <= 0b0011_1111_1111_1111_1111_1111_1111_1111) return 4;
    const lz: usize = @as(usize, @intCast(@clz(val)));
    return (16 - (lz / 8)) + 1;
}

/// Encodes a `u8` in SCALE compact format into a `FixedOutput` stack buffer.
pub fn encodeCompactU8Fixed(out: *FixedOutput, val: u8) {
    if (val <= 0b0011_1111) {
        * = out.pushByte(val << 2);
    } else {
        const v: u16 = (@as(u16, @intCast(val)) << 2) | 0b01;
        let bytes: [2]u8 = undefined;
        std.mem.writeInt(u16, &bytes, v, .little);
        * = out.write(&bytes);
    }
}

/// Encodes a `u16` in SCALE compact format into a `FixedOutput` stack buffer.
pub fn encodeCompactU16Fixed(out: *FixedOutput, val: u16) {
    if (val <= 0b0011_1111) {
        * = out.pushByte(@as(u8, @intCast(val)) << 2);
    } else if (val <= 0b0011_1111_1111_1111) {
        const v: u16 = (val << 2) | 0b01;
        let bytes: [2]u8 = undefined;
        std.mem.writeInt(u16, &bytes, v, .little);
        * = out.write(&bytes);
    } else {
        const v: u32 = (@as(u32, @intCast(val)) << 2) | 0b10;
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(u32, &bytes, v, .little);
        * = out.write(&bytes);
    }
}

/// Encodes a `u32` in SCALE compact format into a `FixedOutput` stack buffer.
pub fn encodeCompactU32Fixed(out: *FixedOutput, val: u32) {
    if (val <= 0b0011_1111) {
        * = out.pushByte(@as(u8, @intCast(val)) << 2);
    } else if (val <= 0b0011_1111_1111_1111) {
        const v: u16 = (@as(u16, @intCast(val)) << 2) | 0b01;
        let bytes: [2]u8 = undefined;
        std.mem.writeInt(u16, &bytes, v, .little);
        * = out.write(&bytes);
    } else if (val <= 0b0011_1111_1111_1111_1111_1111_1111_1111) {
        const v: u32 = (val << 2) | 0b10;
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(u32, &bytes, v, .little);
        * = out.write(&bytes);
    } else {
        * = out.pushByte(0b11);
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(u32, &bytes, val, .little);
        * = out.write(&bytes);
    }
}

/// Encodes a `u64` in SCALE compact format into a `FixedOutput` stack buffer.
pub fn encodeCompactU64Fixed(out: *FixedOutput, val: u64) {
    if (val <= 0b0011_1111) {
        * = out.pushByte(@as(u8, @intCast(val)) << 2);
    } else if (val <= 0b0011_1111_1111_1111) {
        const v: u16 = (@as(u16, @intCast(val)) << 2) | 0b01;
        let bytes: [2]u8 = undefined;
        std.mem.writeInt(u16, &bytes, v, .little);
        * = out.write(&bytes);
    } else if (val <= 0b0011_1111_1111_1111_1111_1111_1111_1111) {
        const v: u32 = (@as(u32, @intCast(val)) << 2) | 0b10;
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(u32, &bytes, v, .little);
        * = out.write(&bytes);
    } else {
        const bytes_needed: usize = 8 - (@as(usize, @intCast(@clz(val))) / 8);
        const prefix: u8 = 0b11 + (@as(u8, @intCast(bytes_needed - 4)) << 2);
        * = out.pushByte(prefix);
        let v = val;
        let i: usize = 0;
        while (i < bytes_needed) {
            * = out.pushByte(@as(u8, @truncate(v)));
            v = v >> 8;
            i += 1;
        }
    }
}

/// Encodes a `u128` in SCALE compact format into a `FixedOutput` stack buffer.
pub fn encodeCompactU128Fixed(out: *FixedOutput, val: u128) {
    if (val <= 0b0011_1111) {
        * = out.pushByte(@as(u8, @intCast(val)) << 2);
    } else if (val <= 0b0011_1111_1111_1111) {
        const v: u16 = (@as(u16, @intCast(val)) << 2) | 0b01;
        let bytes: [2]u8 = undefined;
        std.mem.writeInt(u16, &bytes, v, .little);
        * = out.write(&bytes);
    } else if (val <= 0b0011_1111_1111_1111_1111_1111_1111_1111) {
        const v: u32 = (@as(u32, @intCast(val)) << 2) | 0b10;
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(u32, &bytes, v, .little);
        * = out.write(&bytes);
    } else {
        const bytes_needed: usize = 16 - (@as(usize, @intCast(@clz(val))) / 8);
        const prefix: u8 = 0b11 + (@as(u8, @intCast(bytes_needed - 4)) << 2);
        * = out.pushByte(prefix);
        let v = val;
        let i: usize = 0;
        while (i < bytes_needed) {
            * = out.pushByte(@as(u8, @truncate(v)));
            v = v >> 8;
            i += 1;
        }
    }
}

/// Encodes a `u8` in SCALE compact format into a `VecOutput`.
pub fn encodeCompactU8(out: *VecOutput, val: u8): !void {
    let tmp = FixedOutput.init();
    encodeCompactU8Fixed(&tmp, val);
    try out.write(tmp.asSlice());
}

/// Encodes a `u16` in SCALE compact format into a `VecOutput`.
pub fn encodeCompactU16(out: *VecOutput, val: u16): !void {
    let tmp = FixedOutput.init();
    encodeCompactU16Fixed(&tmp, val);
    try out.write(tmp.asSlice());
}

/// Encodes a `u32` in SCALE compact format into a `VecOutput`.
pub fn encodeCompactU32(out: *VecOutput, val: u32): !void {
    let tmp = FixedOutput.init();
    encodeCompactU32Fixed(&tmp, val);
    try out.write(tmp.asSlice());
}

/// Encodes a `u64` in SCALE compact format into a `VecOutput`.
pub fn encodeCompactU64(out: *VecOutput, val: u64): !void {
    let tmp = FixedOutput.init();
    encodeCompactU64Fixed(&tmp, val);
    try out.write(tmp.asSlice());
}

/// Encodes a `u128` in SCALE compact format into a `VecOutput`.
pub fn encodeCompactU128(out: *VecOutput, val: u128): !void {
    let tmp = FixedOutput.init();
    encodeCompactU128Fixed(&tmp, val);
    try out.write(tmp.asSlice());
}

/// Decodes a `Compact<u8>` strictly rejecting non-minimal and out-of-range encodings.
pub fn decodeCompactU8(input: *SliceInput): DecodeU8Result {
    const p_res = input.readByte();
    const prefix = p_res.value ?? return DecodeU8Result.fail(p_res.err ?? ScaleError.fromStr(U8_OUT_OF_RANGE));
    const mode = prefix & 0b11;
    if (mode == 0) {
        return DecodeU8Result.ok(prefix >> 2);
    }
    if (mode == 1) {
        const b1_res = input.readByte();
        const b1 = b1_res.value ?? return DecodeU8Result.fail(b1_res.err ?? ScaleError.fromStr(U8_OUT_OF_RANGE));
        const raw: u16 = @as(u16, @intCast(prefix)) | (@as(u16, @intCast(b1)) << 8);
        const x = raw >> 2;
        if (x > 0b0011_1111 && x <= 255) {
            return DecodeU8Result.ok(@as(u8, @intCast(x)));
        }
        return DecodeU8Result.fail(ScaleError.fromStr(U8_OUT_OF_RANGE));
    }
    return DecodeU8Result.fail(ScaleError.fromStr(U8_OUT_OF_RANGE));
}

/// Decodes a `Compact<u16>` strictly rejecting non-minimal and out-of-range encodings.
pub fn decodeCompactU16(input: *SliceInput): DecodeU16Result {
    const p_res = input.readByte();
    const prefix = p_res.value ?? return DecodeU16Result.fail(p_res.err ?? ScaleError.fromStr(U16_OUT_OF_RANGE));
    const mode = prefix & 0b11;
    if (mode == 0) {
        return DecodeU16Result.ok(@as(u16, @intCast(prefix >> 2)));
    }
    if (mode == 1) {
        const b1_res = input.readByte();
        const b1 = b1_res.value ?? return DecodeU16Result.fail(b1_res.err ?? ScaleError.fromStr(U16_OUT_OF_RANGE));
        const raw: u16 = @as(u16, @intCast(prefix)) | (@as(u16, @intCast(b1)) << 8);
        const x = raw >> 2;
        if (x > 0b0011_1111) {
            return DecodeU16Result.ok(x);
        }
        return DecodeU16Result.fail(ScaleError.fromStr(U16_OUT_OF_RANGE));
    }
    if (mode == 2) {
        let rest: [3]u8 = undefined;
        if (err := input.read(&rest)) return DecodeU16Result.fail(err);
        const buf: [4]u8 = [prefix, rest[0], rest[1], rest[2]];
        const raw = std.mem.readInt(u32, &buf, .little);
        const x = raw >> 2;
        if (x > 0b0011_1111_1111_1111 && x <= 65535) {
            return DecodeU16Result.ok(@as(u16, @intCast(x)));
        }
        return DecodeU16Result.fail(ScaleError.fromStr(U16_OUT_OF_RANGE));
    }
    return DecodeU16Result.fail(ScaleError.fromStr(U16_OUT_OF_RANGE));
}

/// Decodes a `Compact<u32>` strictly rejecting non-minimal and out-of-range encodings.
pub fn decodeCompactU32(input: *SliceInput): DecodeU32Result {
    const p_res = input.readByte();
    const prefix = p_res.value ?? return DecodeU32Result.fail(p_res.err ?? ScaleError.fromStr(U32_OUT_OF_RANGE));
    const mode = prefix & 0b11;
    if (mode == 0) {
        return DecodeU32Result.ok(@as(u32, @intCast(prefix >> 2)));
    }
    if (mode == 1) {
        const b1_res = input.readByte();
        const b1 = b1_res.value ?? return DecodeU32Result.fail(b1_res.err ?? ScaleError.fromStr(U32_OUT_OF_RANGE));
        const raw: u16 = @as(u16, @intCast(prefix)) | (@as(u16, @intCast(b1)) << 8);
        const x: u32 = @as(u32, @intCast(raw >> 2));
        if (x > 0b0011_1111) {
            return DecodeU32Result.ok(x);
        }
        return DecodeU32Result.fail(ScaleError.fromStr(U32_OUT_OF_RANGE));
    }
    if (mode == 2) {
        let rest: [3]u8 = undefined;
        if (err := input.read(&rest)) return DecodeU32Result.fail(err);
        const buf: [4]u8 = [prefix, rest[0], rest[1], rest[2]];
        const raw = std.mem.readInt(u32, &buf, .little);
        const x = raw >> 2;
        if (x > 0b0011_1111_1111_1111) {
            return DecodeU32Result.ok(x);
        }
        return DecodeU32Result.fail(ScaleError.fromStr(U32_OUT_OF_RANGE));
    }
    // Mode 0b11: big-integer mode, only 4-byte payload (prefix == 0b11) fits in u32.
    if (prefix == 0b11) {
        let buf: [4]u8 = undefined;
        if (err := input.read(&buf)) return DecodeU32Result.fail(err);
        const x = std.mem.readInt(u32, &buf, .little);
        if (x > 0b0011_1111_1111_1111_1111_1111_1111_1111) {
            return DecodeU32Result.ok(x);
        }
    }
    return DecodeU32Result.fail(ScaleError.fromStr(U32_OUT_OF_RANGE));
}

/// Decodes a `Compact<u64>` strictly rejecting non-minimal, trailing-zero, and out-of-range encodings.
pub fn decodeCompactU64(input: *SliceInput): DecodeU64Result {
    const p_res = input.readByte();
    const prefix = p_res.value ?? return DecodeU64Result.fail(p_res.err ?? ScaleError.fromStr(U64_OUT_OF_RANGE));
    const mode = prefix & 0b11;
    if (mode == 0) {
        return DecodeU64Result.ok(@as(u64, @intCast(prefix >> 2)));
    }
    if (mode == 1) {
        const b1_res = input.readByte();
        const b1 = b1_res.value ?? return DecodeU64Result.fail(b1_res.err ?? ScaleError.fromStr(U64_OUT_OF_RANGE));
        const raw: u16 = @as(u16, @intCast(prefix)) | (@as(u16, @intCast(b1)) << 8);
        const x: u64 = @as(u64, @intCast(raw >> 2));
        if (x > 0b0011_1111) {
            return DecodeU64Result.ok(x);
        }
        return DecodeU64Result.fail(ScaleError.fromStr(U64_OUT_OF_RANGE));
    }
    if (mode == 2) {
        let rest: [3]u8 = undefined;
        if (err := input.read(&rest)) return DecodeU64Result.fail(err);
        const buf: [4]u8 = [prefix, rest[0], rest[1], rest[2]];
        const raw = std.mem.readInt(u32, &buf, .little);
        const x: u64 = @as(u64, @intCast(raw >> 2));
        if (x > 0b0011_1111_1111_1111) {
            return DecodeU64Result.ok(x);
        }
        return DecodeU64Result.fail(ScaleError.fromStr(U64_OUT_OF_RANGE));
    }
    // Mode 0b11: big-integer mode (4..=8 bytes).
    const bytes_len: usize = @as(usize, @intCast(prefix >> 2)) + 4;
    if (bytes_len > 8) {
        return DecodeU64Result.fail(ScaleError.fromStr(U64_OUT_OF_RANGE));
    }
    let buf: [8]u8 = std.mem.zeroes([8]u8);
    if (err := input.read(buf[0..bytes_len])) return DecodeU64Result.fail(err);
    if (bytes_len > 4 && buf[bytes_len - 1] == 0) {
        return DecodeU64Result.fail(ScaleError.fromStr(U64_OUT_OF_RANGE));
    }
    const x = std.mem.readInt(u64, &buf, .little);
    if (x > 0b0011_1111_1111_1111_1111_1111_1111_1111) {
        return DecodeU64Result.ok(x);
    }
    return DecodeU64Result.fail(ScaleError.fromStr(U64_OUT_OF_RANGE));
}

/// Decodes a `Compact<u128>` strictly rejecting non-minimal, trailing-zero, and out-of-range encodings.
pub fn decodeCompactU128(input: *SliceInput): DecodeU128Result {
    const p_res = input.readByte();
    const prefix = p_res.value ?? return DecodeU128Result.fail(p_res.err ?? ScaleError.fromStr(U128_OUT_OF_RANGE));
    const mode = prefix & 0b11;
    if (mode == 0) {
        return DecodeU128Result.ok(@as(u128, @intCast(prefix >> 2)));
    }
    if (mode == 1) {
        const b1_res = input.readByte();
        const b1 = b1_res.value ?? return DecodeU128Result.fail(b1_res.err ?? ScaleError.fromStr(U128_OUT_OF_RANGE));
        const raw: u16 = @as(u16, @intCast(prefix)) | (@as(u16, @intCast(b1)) << 8);
        const x: u128 = @as(u128, @intCast(raw >> 2));
        if (x > 0b0011_1111) {
            return DecodeU128Result.ok(x);
        }
        return DecodeU128Result.fail(ScaleError.fromStr(U128_OUT_OF_RANGE));
    }
    if (mode == 2) {
        let rest: [3]u8 = undefined;
        if (err := input.read(&rest)) return DecodeU128Result.fail(err);
        const buf: [4]u8 = [prefix, rest[0], rest[1], rest[2]];
        const raw = std.mem.readInt(u32, &buf, .little);
        const x: u128 = @as(u128, @intCast(raw >> 2));
        if (x > 0b0011_1111_1111_1111) {
            return DecodeU128Result.ok(x);
        }
        return DecodeU128Result.fail(ScaleError.fromStr(U128_OUT_OF_RANGE));
    }
    // Mode 0b11: big-integer mode (4..=16 bytes).
    const bytes_len: usize = @as(usize, @intCast(prefix >> 2)) + 4;
    if (bytes_len > 16) {
        return DecodeU128Result.fail(ScaleError.fromStr(U128_OUT_OF_RANGE));
    }
    let buf: [16]u8 = std.mem.zeroes([16]u8);
    if (err := input.read(buf[0..bytes_len])) return DecodeU128Result.fail(err);
    if (bytes_len > 4 && buf[bytes_len - 1] == 0) {
        return DecodeU128Result.fail(ScaleError.fromStr(U128_OUT_OF_RANGE));
    }
    const x = std.mem.readInt(u128, &buf, .little);
    if (x > 0b0011_1111_1111_1111_1111_1111_1111_1111) {
        return DecodeU128Result.ok(x);
    }
    return DecodeU128Result.fail(ScaleError.fromStr(U128_OUT_OF_RANGE));
}

/// Encodes a collection length (`usize`) as `Compact<u32>`, matching `compact_encode_len_to`.
pub fn compactEncodeLenTo(out: *VecOutput, len: usize): ScaleError? {
    if (len > std.math.maxInt(u32)) {
        return ScaleError.fromStr("Attempted to serialize a collection with too many elements.");
    }
    encodeCompactU32(out, @as(u32, @intCast(len))) catch {
        return ScaleError.fromStr("Out of memory while encoding compact length");
    };
    return null;
}

/// Decodes a collection length (`Compact<u32>`) into `usize`, matching `DecodeLength::len`.
pub fn compactDecodeLen(input: *SliceInput): DecodeUsizeResult {
    const res = decodeCompactU32(input);
    const len32 = res.value ?? return DecodeUsizeResult.fail(
        res.err ?? ScaleError.fromStr(U32_OUT_OF_RANGE),
    );
    return DecodeUsizeResult.ok(@as(usize, @intCast(len32)));
}
