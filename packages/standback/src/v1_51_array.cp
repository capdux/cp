// standback::v1_51_array — Rust 1.51+ fixed-array IntoIter, map, zip, and peekable helpers
const std = @import("std");

/// Double-ended `IntoIter` over a fixed-capacity buffer of up to 32 `i64` elements (`core::array::IntoIter`).
pub struct ArrayIntoIterI64 {
    pub buf: [32]i64,
    pub alive_start: usize,
    pub alive_end: usize,

    pub static fn init(src: []const i64): ArrayIntoIterI64 {
        let out = ArrayIntoIterI64{
            buf: std.mem.zeroes([32]i64),
            alive_start: 0,
            alive_end: if (src.len > 32) 32 else src.len,
        };
        let i: usize = 0;
        while (i < out.alive_end) : (i += 1) {
            out.buf[i] = src[i];
        }
        return out;
    }

    pub fn next(*_): i64? {
        if (_.alive_start >= _.alive_end) return null;
        let v = _.buf[_.alive_start];
        _.alive_start += 1;
        return v;
    }

    pub fn nextBack(*_): i64? {
        if (_.alive_start >= _.alive_end) return null;
        _.alive_end -= 1;
        return _.buf[_.alive_end];
    }

    pub fn len(): usize {
        if (_.alive_end <= _.alive_start) return 0;
        return _.alive_end - _.alive_start;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    pub fn asSlice(): []const i64 {
        return _.buf[_.alive_start.._.alive_end];
    }

    pub fn clone(): ArrayIntoIterI64 {
        return ArrayIntoIterI64{
            buf: _.buf,
            alive_start: _.alive_start,
            alive_end: _.alive_end,
        };
    }
}

/// Double-ended `IntoIter` over a fixed-capacity buffer of up to 64 `u8` elements.
pub struct ArrayIntoIterU8 {
    pub buf: [64]u8,
    pub alive_start: usize,
    pub alive_end: usize,

    pub static fn init(src: []const u8): ArrayIntoIterU8 {
        let out = ArrayIntoIterU8{
            buf: std.mem.zeroes([64]u8),
            alive_start: 0,
            alive_end: if (src.len > 64) 64 else src.len,
        };
        let i: usize = 0;
        while (i < out.alive_end) : (i += 1) {
            out.buf[i] = src[i];
        }
        return out;
    }

    pub fn next(*_): u8? {
        if (_.alive_start >= _.alive_end) return null;
        let v = _.buf[_.alive_start];
        _.alive_start += 1;
        return v;
    }

    pub fn nextBack(*_): u8? {
        if (_.alive_start >= _.alive_end) return null;
        _.alive_end -= 1;
        return _.buf[_.alive_end];
    }

    pub fn len(): usize {
        if (_.alive_end <= _.alive_start) return 0;
        return _.alive_end - _.alive_start;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    pub fn asSlice(): []const u8 {
        return _.buf[_.alive_start.._.alive_end];
    }
}

/// Rust 1.55 `array::map` for `[4]i64`.
pub fn array4MapI64(arr: [4]i64, f: *const fn (i64) i64): [4]i64 {
    let out: [4]i64 = std.mem.zeroes([4]i64);
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        out[i] = f(arr[i]);
    }
    return out;
}

/// Rust 1.55 `array::map` for `[8]i64`.
pub fn array8MapI64(arr: [8]i64, f: *const fn (i64) i64): [8]i64 {
    let out: [8]i64 = std.mem.zeroes([8]i64);
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        out[i] = f(arr[i]);
    }
    return out;
}

/// Rust 1.63 `array::from_fn` for `[8]i64`.
pub fn array8FromFn(f: *const fn (usize) i64): [8]i64 {
    let out: [8]i64 = std.mem.zeroes([8]i64);
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        out[i] = f(i);
    }
    return out;
}

/// Rust 1.63 `array::from_fn` for `[16]u8`.
pub fn array16FromFnU8(f: *const fn (usize) u8): [16]u8 {
    let out: [16]u8 = std.mem.zeroes([16]u8);
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        out[i] = f(i);
    }
    return out;
}

/// Try-map over `[8]i64` returning `null` if any element fails.
pub fn array8TryMapI64(arr: [8]i64, f: *const fn (i64) i64?): ([8]i64)? {
    let out: [8]i64 = std.mem.zeroes([8]i64);
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        if (v := f(arr[i])) {
            out[i] = v;
        } else {
            return null;
        }
    }
    return out;
}

/// Pair of zipped `i64` elements.
pub struct I64Pair {
    pub first: i64,
    pub second: i64,
}

/// Zip two `[4]i64` arrays into `[4]I64Pair`.
pub fn array4ZipI64(a: [4]i64, b: [4]i64): [4]I64Pair {
    let out: [4]I64Pair = std.mem.zeroes([4]I64Pair);
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        out[i] = I64Pair{ first: a[i], second: b[i] };
    }
    return out;
}

/// Peekable cursor over `[]const u8` (`Iterator::peekable` + `next_if` Rust 1.51).
pub struct PeekableBytes {
    pub data: []const u8,
    pub pos: usize,

    pub static fn init(data: []const u8): PeekableBytes {
        return PeekableBytes{ data: data, pos: 0 };
    }

    pub fn peek(): u8? {
        if (_.pos >= _.data.len) return null;
        return _.data[_.pos];
    }

    pub fn next(*_): u8? {
        if (_.pos >= _.data.len) return null;
        let b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    pub fn nextIf(*_, pred: *const fn (u8) bool): u8? {
        if (_.pos >= _.data.len) return null;
        let b = _.data[_.pos];
        if (pred(b)) {
            _.pos += 1;
            return b;
        }
        return null;
    }

    pub fn nextIfEq(*_, expected: u8): u8? {
        if (_.pos >= _.data.len) return null;
        let b = _.data[_.pos];
        if (b == expected) {
            _.pos += 1;
            return b;
        }
        return null;
    }

    pub fn remaining(): []const u8 {
        return _.data[_.pos..];
    }

    pub fn isEmpty(): bool {
        return _.pos >= _.data.len;
    }
}

/// Peekable cursor over `[]const i64` (`Iterator::peekable` + `next_if` Rust 1.51).
pub struct PeekableI64 {
    pub data: []const i64,
    pub pos: usize,

    pub static fn init(data: []const i64): PeekableI64 {
        return PeekableI64{ data: data, pos: 0 };
    }

    pub fn peek(): i64? {
        if (_.pos >= _.data.len) return null;
        return _.data[_.pos];
    }

    pub fn next(*_): i64? {
        if (_.pos >= _.data.len) return null;
        let v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    pub fn nextIf(*_, pred: *const fn (i64) bool): i64? {
        if (_.pos >= _.data.len) return null;
        let v = _.data[_.pos];
        if (pred(v)) {
            _.pos += 1;
            return v;
        }
        return null;
    }

    pub fn nextIfEq(*_, expected: i64): i64? {
        if (_.pos >= _.data.len) return null;
        let v = _.data[_.pos];
        if (v == expected) {
            _.pos += 1;
            return v;
        }
        return null;
    }

    pub fn remaining(): []const i64 {
        return _.data[_.pos..];
    }
}

/// Try to copy a slice into `[4]u8` (`TryFrom<&[u8]> for [u8; 4]`).
pub fn sliceToArray4U8(src: []const u8): ([4]u8)? {
    if (src.len != 4) return null;
    let out: [4]u8 = std.mem.zeroes([4]u8);
    @memcpy(&out, src);
    return out;
}

/// Try to copy a slice into `[8]u8`.
pub fn sliceToArray8U8(src: []const u8): ([8]u8)? {
    if (src.len != 8) return null;
    let out: [8]u8 = std.mem.zeroes([8]u8);
    @memcpy(&out, src);
    return out;
}

/// Try to copy a slice into `[16]u8`.
pub fn sliceToArray16U8(src: []const u8): ([16]u8)? {
    if (src.len != 16) return null;
    let out: [16]u8 = std.mem.zeroes([16]u8);
    @memcpy(&out, src);
    return out;
}

/// Try to copy a slice into `[32]u8`.
pub fn sliceToArray32U8(src: []const u8): ([32]u8)? {
    if (src.len != 32) return null;
    let out: [32]u8 = std.mem.zeroes([32]u8);
    @memcpy(&out, src);
    return out;
}
