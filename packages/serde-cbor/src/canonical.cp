// RFC 7049 Section 3.9 & RFC 8949 Section 4.2 — Deterministic / Canonical CBOR
// encoder and structural/canonical validator.
//
// Canonical CBOR guarantees:
//   1. Integers, lengths, and tags use the shortest possible representation.
//   2. Floating-point numbers use the shortest lossless IEEE-754 representation
//      (f16 via `packages/half` -> f32 -> f64), and NaN is canonical `0xf97e00`.
//   3. No indefinite-length byte strings, text strings, arrays, or maps.
//   4. Map keys are sorted by:
//      - RFC 7049 §3.9: shorter encoded byte length first, then lexicographical bytes.
//      - RFC 8949 §4.2 (CDE): pure lexicographical order of encoded key bytes.

const std = @import("std");
import { f64_to_f16, f16_to_f64 } from "half";
import { CborError } from "./error.cp";
import { VecWrite } from "./write.cp";
import { SliceRead } from "./read.cp";
import { Serializer, SerializerConfig, CBOR_F16, CBOR_F32, CBOR_F64 } from "./ser.cp";
import { Value, MapEntry } from "./value.cp";

/// Map key ordering rule for deterministic CBOR encoding.
export enum CanonicalOrder {
    /// RFC 7049 §3.9: length-first, then bytewise lexicographical.
    Rfc7049,
    /// RFC 8949 §4.2 (Core Deterministic Encoding): pure bytewise lexicographical.
    Rfc8949,
}

/// Encoded `(key_bytes, val_bytes)` pair used when sorting canonical map entries.
struct EncodedPair {
    key_bytes: []u8,
    val_bytes: []u8,

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key_bytes); }
        unsafe { alloc.free(_.val_bytes); }
    }
}

/// Encodes a `Value` into canonical/deterministic CBOR bytes using RFC 8949 §4.2
/// (or RFC 7049 §3.9) key ordering and minimal integer/float widths.
export fn toVecCanonical(
    alloc: std.mem.Allocator,
    val: *const Value,
    order_mode: CanonicalOrder,
) -> ![]u8 {
    let writer = VecWrite.init(alloc);
    errdefer writer.deinit();
    let ser = Serializer(VecWrite).initWithConfig(writer, SerializerConfig {
        minimal_floats: true,
    });
    try writeCanonicalValue(alloc, &ser, val, order_mode);
    return try ser.writer.toOwnedSlice();
}

fn writeCanonicalValue(
    alloc: std.mem.Allocator,
    ser: *Serializer(VecWrite),
    val: *const Value,
    order_mode: CanonicalOrder,
) -> !void {
    switch (val.*) {
        .Null => try ser.writeNull(),
        .Bool => |b| try ser.writeBool(b),
        .Integer => |n| try ser.writeInt128(n),
        .Float => |f| {
            if (std.math.isNan(f)) {
                // Canonical quiet NaN in f16: 0xf9 0x7e 0x00
                try ser.writeF16Bits(0x7e00);
            } else {
                try ser.writeF64(f);
            }
        },
        .Bytes => |b| try ser.writeBytes(b),
        .Text => |t| try ser.writeText(t),
        .Array => |arr| {
            try ser.writeArrayHeader(arr.len);
            for (i of 0..arr.len) {
                try writeCanonicalValue(alloc, ser, &arr[i], order_mode);
            }
        },
        .Map => |entries| {
            let pairs = unsafe { alloc.alloc(EncodedPair, entries.len) } catch return CborError.OutOfMemory;
            let done: usize = 0;
            errdefer {
                for (i of 0..done) pairs[i].deinit(alloc);
                unsafe { alloc.free(pairs); }
            }

            for (i of 0..entries.len) {
                const kb = try toVecCanonical(alloc, &entries[i].key, order_mode);
                errdefer { unsafe { alloc.free(kb); } }
                const vb = try toVecCanonical(alloc, &entries[i].value, order_mode);
                pairs[i] = EncodedPair { key_bytes: kb, val_bytes: vb };
                done += 1;
            }

            sortEncodedPairs(pairs, order_mode);

            // Reject duplicate encoded keys in canonical CBOR
            for (i of 1..pairs.len) {
                if (std.mem.eql(u8, pairs[i - 1].key_bytes, pairs[i].key_bytes)) {
                    for (j of 0..pairs.len) pairs[j].deinit(alloc);
                    unsafe { alloc.free(pairs); }
                    return CborError.DuplicateKey;
                }
            }

            try ser.writeMapHeader(pairs.len);
            for (i of 0..pairs.len) {
                try ser.writer.writeAll(pairs[i].key_bytes);
                try ser.writer.writeAll(pairs[i].val_bytes);
            }

            for (i of 0..pairs.len) pairs[i].deinit(alloc);
            unsafe { alloc.free(pairs); }
        },
        .Tag => |entry| {
            try ser.writeTag(entry.tag);
            try writeCanonicalValue(alloc, ser, &entry.value, order_mode);
        },
    }
}

fn compareEncodedKeys(a: []const u8, b: []const u8, mode: CanonicalOrder) -> std.math.Order {
    if (mode == CanonicalOrder.Rfc7049 and a.len != b.len) {
        return std.math.order(a.len, b.len);
    }
    return std.mem.order(u8, a, b);
}

fn sortEncodedPairs(pairs: []EncodedPair, mode: CanonicalOrder) {
    if (pairs.len < 2) return;
    for (i of 1..pairs.len) {
        const key = pairs[i];
        let j = i;
        while (j > 0 and compareEncodedKeys(key.key_bytes, pairs[j - 1].key_bytes, mode) == .lt) {
            pairs[j] = pairs[j - 1];
            j -= 1;
        }
        pairs[j] = key;
    }
}

/// Validates that `bytes` is a single well-formed CBOR data item with no
/// trailing bytes, respecting the maximum recursion depth.
export fn validateCbor(bytes: []const u8, max_depth: u32) -> !void {
    let reader = SliceRead.init(bytes);
    try validateItem(&reader, max_depth, false, CanonicalOrder.Rfc8949);
    if (!reader.isAtEnd()) return CborError.TrailingData;
}

/// Returns `true` if `bytes` is strictly valid canonical CBOR under `mode`
/// (minimal integer/float encodings, no indefinite lengths, sorted unique map keys).
export fn isCanonical(bytes: []const u8, mode: CanonicalOrder) -> bool {
    let reader = SliceRead.init(bytes);
    validateItem(&reader, 128, true, mode) catch return false;
    return reader.isAtEnd();
}

fn validateArg(reader: *SliceRead, ai: u8, strict_canonical: bool) -> !u64 {
    if (ai <= 23) return @as(u64, ai);
    switch (ai) {
        24 => {
            const v = try reader.nextByte();
            if (strict_canonical and v < 24) return CborError.UnexpectedCode;
            return @as(u64, v);
        },
        25 => {
            const v = try reader.readU16Be();
            if (strict_canonical and v <= 0xff) return CborError.UnexpectedCode;
            return @as(u64, v);
        },
        26 => {
            const v = try reader.readU32Be();
            if (strict_canonical and v <= 0xffff) return CborError.UnexpectedCode;
            return @as(u64, v);
        },
        27 => {
            const v = try reader.readU64Be();
            if (strict_canonical and v <= 0xffff_ffff) return CborError.UnexpectedCode;
            return v;
        },
        else => return CborError.UnassignedCode,
    }
}

fn validateItem(
    reader: *SliceRead,
    depth: u32,
    strict_canonical: bool,
    mode: CanonicalOrder,
) -> !void {
    if (depth == 0) return CborError.RecursionLimitExceeded;
    const ib = try reader.nextByte();
    const major = ib >> 5;
    const ai = ib & 0x1f;

    switch (major) {
        0, 1 => {
            * = try validateArg(reader, ai, strict_canonical);
        },
        2 => {
            if (ai == 31) {
                if (strict_canonical) return CborError.UnexpectedCode;
                while (true) {
                    const cb = try reader.nextByte();
                    if (cb == 0xff) break;
                    if ((cb >> 5) != 2 or (cb & 0x1f) == 31) return CborError.UnexpectedCode;
                    const clen = try validateArg(reader, cb & 0x1f, false);
                    if (clen > reader.remaining()) return CborError.EofWhileParsingValue;
                    * = try reader.readSlice(@as(usize, @intCast(clen)));
                }
            } else {
                const len_u64 = try validateArg(reader, ai, strict_canonical);
                if (len_u64 > reader.remaining()) return CborError.EofWhileParsingValue;
                * = try reader.readSlice(@as(usize, @intCast(len_u64)));
            }
        },
        3 => {
            if (ai == 31) {
                if (strict_canonical) return CborError.UnexpectedCode;
                while (true) {
                    const cb = try reader.nextByte();
                    if (cb == 0xff) break;
                    if ((cb >> 5) != 3 or (cb & 0x1f) == 31) return CborError.UnexpectedCode;
                    const clen = try validateArg(reader, cb & 0x1f, false);
                    if (clen > reader.remaining()) return CborError.EofWhileParsingValue;
                    const sl = try reader.readSlice(@as(usize, @intCast(clen)));
                    if (!std.unicode.utf8ValidateSlice(sl.asSlice())) return CborError.InvalidUtf8;
                }
            } else {
                const len_u64 = try validateArg(reader, ai, strict_canonical);
                if (len_u64 > reader.remaining()) return CborError.EofWhileParsingValue;
                const sl = try reader.readSlice(@as(usize, @intCast(len_u64)));
                if (!std.unicode.utf8ValidateSlice(sl.asSlice())) return CborError.InvalidUtf8;
            }
        },
        4 => {
            if (ai == 31) {
                if (strict_canonical) return CborError.UnexpectedCode;
                while (true) {
                    const nb = reader.peek() orelse return CborError.EofWhileParsingArray;
                    if (nb == 0xff) {
                        reader.discard();
                        break;
                    }
                    try validateItem(reader, depth - 1, false, mode);
                }
            } else {
                const count = try validateArg(reader, ai, strict_canonical);
                let i: u64 = 0;
                while (i < count) {
                    try validateItem(reader, depth - 1, strict_canonical, mode);
                    i += 1;
                }
            }
        },
        5 => {
            if (ai == 31) {
                if (strict_canonical) return CborError.UnexpectedCode;
                while (true) {
                    const nb = reader.peek() orelse return CborError.EofWhileParsingMap;
                    if (nb == 0xff) {
                        reader.discard();
                        break;
                    }
                    try validateItem(reader, depth - 1, false, mode);
                    try validateItem(reader, depth - 1, false, mode);
                }
            } else {
                const count = try validateArg(reader, ai, strict_canonical);
                let prev_key: ([]const u8)? = null;
                let i: u64 = 0;
                while (i < count) {
                    const key_start = reader.byteOffset();
                    try validateItem(reader, depth - 1, strict_canonical, mode);
                    const key_end = reader.byteOffset();
                    if (strict_canonical) {
                        const cur_key = reader.slice[key_start..key_end];
                        if (pk := prev_key) {
                            const ord = compareEncodedKeys(pk, cur_key, mode);
                            if (ord != .lt) return CborError.DuplicateKey;
                        }
                        prev_key = cur_key;
                    }
                    try validateItem(reader, depth - 1, strict_canonical, mode);
                    i += 1;
                }
            }
        },
        6 => {
            * = try validateArg(reader, ai, strict_canonical);
            try validateItem(reader, depth - 1, strict_canonical, mode);
        },
        7 => {
            switch (ai) {
                0..23 => {},
                24 => {
                    const sv = try reader.nextByte();
                    if (sv < 32) return CborError.UnassignedCode;
                },
                25 => {
                    const bits = try reader.readU16Be();
                    if (strict_canonical) {
                        const f = f16_to_f64(bits);
                        if (std.math.isNan(f) and bits != 0x7e00) return CborError.UnexpectedCode;
                    }
                },
                26 => {
                    const bits = try reader.readU32Be();
                    if (strict_canonical) {
                        const f: f32 = @bitCast(bits);
                        const f64v: f64 = @as(f64, f);
                        if (std.math.isNan(f64v)) return CborError.UnexpectedCode;
                        const h = f64_to_f16(f64v);
                        if (@as(u64, @bitCast(f16_to_f64(h))) == @as(u64, @bitCast(f64v))) {
                            return CborError.UnexpectedCode;
                        }
                    }
                },
                27 => {
                    const bits = try reader.readU64Be();
                    if (strict_canonical) {
                        const f: f64 = @bitCast(bits);
                        if (std.math.isNan(f)) return CborError.UnexpectedCode;
                        const as32: f32 = @floatCast(f);
                        if (@as(u64, @bitCast(@as(f64, as32))) == bits) {
                            return CborError.UnexpectedCode;
                        }
                    }
                },
                else => return CborError.UnexpectedCode,
            }
        },
        else => return CborError.UnexpectedCode,
    }
}
