// Ordering, equality, FNV-1a hashing, and exact cross-width integer matching.
// Mirrors crates.io/monostate@1.0.3 src/eq.rs, partial_eq.rs, ord.rs, partial_ord.rs, hash.rs.

const std = @import("std");
import { JsonValue } from "cap:json";
import { MonostateErr } from "./format.cp";

pub enum Ordering: i8 {
    Less = -1,
    Equal = 0,
    Greater = 1,

    pub fn isLess(): bool {
        return _ == Ordering.Less;
    }

    pub fn isEqual(): bool {
        return _ == Ordering.Equal;
    }

    pub fn isGreater(): bool {
        return _ == Ordering.Greater;
    }

    pub fn reverse(): Ordering {
        switch (_) {
            Ordering.Less => return Ordering.Greater,
            Ordering.Equal => return Ordering.Equal,
            Ordering.Greater => return Ordering.Less,
        }
    }
}

/// Deterministic 64-bit FNV-1a hasher for monostate values.
pub struct MonostateHasher {
    state: u64 = 0xcbf29ce484222325;

    pub static fn init(): MonostateHasher {
        return .{ .state = 0xcbf29ce484222325 };
    }

    pub fn writeByte(*_, b: u8) {
        _.state = (_.state ^ @as(u64, b)) *% 0x100000001b3;
    }

    pub fn writeBytes(*_, bytes: []const u8) {
        for (b of bytes) {
            _.writeByte(b);
        }
    }

    pub fn writeBool(*_, v: bool) {
        _.writeByte(if (v) 1 else 0);
    }

    pub fn writeU64(*_, v: u64) {
        let x = v;
        for (_i of 0..8) {
            _.writeByte(@truncate(x));
            x = x >> 8;
        }
    }

    pub fn writeU128(*_, v: u128) {
        _.writeU64(@truncate(v));
        _.writeU64(@truncate(v >> 64));
    }

    pub fn writeI128(*_, v: i128) {
        _.writeU128(@bitCast(v));
    }

    pub fn finish(): u64 {
        return _.state;
    }
}

pub fn hashBool(v: bool): u64 {
    let h = MonostateHasher.init();
    h.writeBool(v);
    return h.finish();
}

pub fn hashU128(v: u128): u64 {
    let h = MonostateHasher.init();
    h.writeU128(v);
    return h.finish();
}

pub fn hashI128(v: i128): u64 {
    let h = MonostateHasher.init();
    h.writeI128(v);
    return h.finish();
}

pub fn hashStr(s: []const u8): u64 {
    let h = MonostateHasher.init();
    h.writeBytes(s);
    h.writeByte(0xFF);
    return h.finish();
}

pub fn cmpBool(a: bool, b: bool): Ordering {
    if (a == b) return Ordering.Equal;
    return if (!a and b) Ordering.Less else Ordering.Greater;
}

pub fn cmpU128(a: u128, b: u128): Ordering {
    if (a < b) return Ordering.Less;
    if (a > b) return Ordering.Greater;
    return Ordering.Equal;
}

pub fn cmpI128(a: i128, b: i128): Ordering {
    if (a < b) return Ordering.Less;
    if (a > b) return Ordering.Greater;
    return Ordering.Equal;
}

pub fn cmpStr(a: []const u8, b: []const u8): Ordering {
    const min_len = if (a.len < b.len) a.len else b.len;
    for (i of 0..min_len) {
        if (a[i] < b[i]) return Ordering.Less;
        if (a[i] > b[i]) return Ordering.Greater;
    }
    if (a.len < b.len) return Ordering.Less;
    if (a.len > b.len) return Ordering.Greater;
    return Ordering.Equal;
}

/// Validates that a `JsonValue` represents an integer exactly equal to `expected: u128`.
pub fn matchJsonUnsigned(jv: JsonValue, expected: u128): void! {
    if (jv.tag == .Number) {
        const f = jv.num_val;
        if (f < 0.0 or @floor(f) != f) return MonostateErr.InvalidValue;
        const u: u128 = @intFromFloat(f);
        if (u == expected) return;
        return MonostateErr.InvalidValue;
    }
    return MonostateErr.InvalidType;
}

/// Validates that a `JsonValue` represents an integer exactly equal to `expected: i128`.
pub fn matchJsonSigned(jv: JsonValue, expected: i128): void! {
    if (jv.tag == .Number) {
        const f = jv.num_val;
        if (@floor(f) != f) return MonostateErr.InvalidValue;
        const s: i128 = @intFromFloat(f);
        if (s == expected) return;
        return MonostateErr.InvalidValue;
    }
    return MonostateErr.InvalidType;
}

/// Parses a decimal integer string (supporting full u128/i128 precision beyond JSON i64)
/// and checks exact equality with `expected: u128`.
pub fn matchRawUnsignedJson(src: []const u8, expected: u128): void! {
    const trimmed = std.mem.trim(u8, src, " \t\r\n");
    if (trimmed.len == 0) return MonostateErr.InvalidType;
    if (trimmed[0] == '-') return MonostateErr.InvalidValue;
    const parsed = std.fmt.parseInt(u128, trimmed, 10) catch return MonostateErr.InvalidType;
    if (parsed != expected) return MonostateErr.InvalidValue;
}

/// Parses a decimal integer string (supporting full i128 precision beyond JSON i64)
/// and checks exact equality with `expected: i128`.
pub fn matchRawSignedJson(src: []const u8, expected: i128): void! {
    const trimmed = std.mem.trim(u8, src, " \t\r\n");
    if (trimmed.len == 0) return MonostateErr.InvalidType;
    const parsed = std.fmt.parseInt(i128, trimmed, 10) catch return MonostateErr.InvalidType;
    if (parsed != expected) return MonostateErr.InvalidValue;
}
