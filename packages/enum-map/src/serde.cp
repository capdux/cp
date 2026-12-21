// packages/enum-map/src/serde.cp — JSON serialization/deserialization, bytemuck byte-casts, and arbitrary support
// Mirrors crates.io/enum-map src/serde.rs, src/bytemuck.rs, and src/arbitrary.rs.

const std = @import("std");
import {
    EnumMapError,
    enumLen,
    intoUsize,
    fromUsize,
    keyName,
    keyFromName,
} from "./internal.cp";
import { EnumMap } from "./map.cp";

/// Serialize an `EnumMap<K, V>` to a compact JSON object `{"Key":val,...}`
/// using a caller-supplied value formatter `fmtVal(alloc, v)`.
pub fn toJsonAlloc(
    comptime K: type,
    comptime V: type,
    alloc: std.mem.Allocator,
    map: EnumMap<K, V>,
    fmtVal: auto,
): ([]u8) ! EnumMapError {
    let buf: std.ArrayList(u8) = .empty;
    errdefer buf.deinit(alloc);

    buf.append(alloc, '{') catch return EnumMapError.OutOfMemory;
    const n = enumLen(K);
    for (i of 0..n) {
        if (i > 0) {
            buf.append(alloc, ',') catch return EnumMapError.OutOfMemory;
        }
        const k = fromUsize(K, i);
        const name = keyName(K, k);
        buf.append(alloc, '"') catch return EnumMapError.OutOfMemory;
        buf.appendSlice(alloc, name) catch return EnumMapError.OutOfMemory;
        buf.appendSlice(alloc, "\":") catch return EnumMapError.OutOfMemory;
        const val_str = fmtVal(alloc, map.array[i])?;
        defer { unsafe { alloc.free(val_str); } }
        buf.appendSlice(alloc, val_str) catch return EnumMapError.OutOfMemory;
    }
    buf.append(alloc, '}') catch return EnumMapError.OutOfMemory;
    return buf.toOwnedSlice(alloc) catch return EnumMapError.OutOfMemory;
}

/// Serialize an `EnumMap<K, i64>` directly to JSON without a custom formatter.
pub fn toJsonI64Alloc(
    comptime K: type,
    alloc: std.mem.Allocator,
    map: EnumMap<K, i64>,
): ([]u8) ! EnumMapError {
    return toJsonAlloc(K, i64, alloc, map, formatI64Value);
}

fn formatI64Value(alloc: std.mem.Allocator, v: i64): ([]u8) ! EnumMapError {
    return std.fmt.allocPrint(alloc, "{d}", .{v}) catch return EnumMapError.OutOfMemory;
}

fn skipWs(s: string, pos_in: usize): usize {
    let p = pos_in;
    while (p < s.len and (s[p] == ' ' or s[p] == '\t' or s[p] == '\n' or s[p] == '\r')) {
        p += 1;
    }
    return p;
}

/// Deserialize an `EnumMap<K, V>` from a flat JSON object `{"Key":val,...}`.
/// Enforces strict upstream `enum-map` serde semantics: rejects unknown keys,
/// duplicate keys, and missing variants.
pub fn fromJsonSlice(
    comptime K: type,
    comptime V: type,
    input: string,
    parseVal: auto,
): EnumMap<K, V> ! EnumMapError {
    const N = comptime enumLen(K);
    let out = EnumMap<K, V>.default();
    let seen: [N]bool = [false; N];

    let p = skipWs(input, 0);
    if (p >= input.len or input[p] != '{') return EnumMapError.ParseError;
    p = skipWs(input, p + 1);

    if (p < input.len and input[p] == '}') {
        if (N == 0) return out;
        return EnumMapError.MissingKey;
    }

    while (p < input.len) {
        p = skipWs(input, p);
        if (p >= input.len or input[p] != '"') return EnumMapError.ParseError;
        p += 1;
        const k_start = p;
        while (p < input.len and input[p] != '"') {
            p += 1;
        }
        if (p >= input.len) return EnumMapError.ParseError;
        const k_str = input[k_start..p];
        p = skipWs(input, p + 1);
        if (p >= input.len or input[p] != ':') return EnumMapError.ParseError;
        p = skipWs(input, p + 1);

        const v_start = p;
        if (p < input.len and input[p] == '"') {
            p += 1;
            while (p < input.len and input[p] != '"') {
                if (input[p] == '\\' and p + 1 < input.len) p += 1;
                p += 1;
            }
            if (p >= input.len) return EnumMapError.ParseError;
            p += 1;
        } else {
            while (p < input.len and input[p] != ',' and input[p] != '}' and input[p] != ' ' and input[p] != '\t' and input[p] != '\n' and input[p] != '\r') {
                p += 1;
            }
        }
        const v_str = input[v_start..p];

        const key = keyFromName(K, k_str) orelse return EnumMapError.InvalidKey;
        const idx = intoUsize(K, key);
        if (seen[idx]) return EnumMapError.DuplicateKey;
        seen[idx] = true;
        out.array[idx] = parseVal(v_str)?;

        p = skipWs(input, p);
        if (p < input.len and input[p] == ',') {
            p += 1;
            continue;
        }
        if (p < input.len and input[p] == '}') {
            p += 1;
            break;
        }
        return EnumMapError.ParseError;
    }

    for (i of 0..N) {
        if (!seen[i]) return EnumMapError.MissingKey;
    }
    return out;
}

/// Deserialize an `EnumMap<K, i64>` directly from a JSON object.
pub fn fromJsonI64(comptime K: type, input: string): EnumMap<K, i64> ! EnumMapError {
    return fromJsonSlice(K, i64, input, parseI64Value);
}

fn parseI64Value(raw: string): i64 ! EnumMapError {
    return std.fmt.parseInt(i64, raw, 10) catch return EnumMapError.ParseError;
}

/// Zero-copy POD byte view of an `EnumMap<K, V>` backing array (mirrors `src/bytemuck.rs`).
pub fn asPodBytes(comptime K: type, comptime V: type, map: *const EnumMap<K, V>): []const u8 {
    return std.mem.sliceAsBytes(&map.array);
}

/// Copy an `EnumMap<K, V>` from a raw POD byte slice (mirrors `bytemuck::from_bytes`).
pub fn fromPodBytes(comptime K: type, comptime V: type, bytes: []const u8): EnumMap<K, V> ! EnumMapError {
    const needed = enumLen(K) * @sizeOf(V);
    if (bytes.len != needed) return EnumMapError.BufferTooSmall;
    let out = EnumMap<K, V>.default();
    const dst = std.mem.sliceAsBytes(&out.array);
    @memcpy(dst, bytes);
    return out;
}

/// Arbitrary byte-stream constructor mirroring `src/arbitrary.rs`.
pub struct ArbitrarySource {
    data: []const u8;
    pos: usize = 0;

    pub static fn init(src: []const u8): ArbitrarySource {
        return ArbitrarySource { data: src, pos: 0 };
    }

    pub fn remaining(): usize {
        return if (_.pos <= _.data.len) _.data.len - _.pos else 0;
    }

    pub fn takeBytes(*_, dst: []u8): void ! EnumMapError {
        if (_.remaining() < dst.len) return EnumMapError.NotEnoughData;
        @memcpy(dst, _.data[_.pos .. _.pos + dst.len]);
        _.pos += dst.len;
    }

    /// Construct an `EnumMap<K, V>` by consuming `enumLen(K) * @sizeOf(V)` bytes.
    pub fn arbitraryEnumMap(*_, comptime K: type, comptime V: type): EnumMap<K, V> ! EnumMapError {
        let out = EnumMap<K, V>.default();
        const dst = std.mem.sliceAsBytes(&out.array);
        _.takeBytes(dst)?;
        return out;
    }
}
