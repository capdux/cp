// nan::bigint_ops — V8 BigInt (i64/u64/multi-word) & SafeInteger conversion utilities
const std = @import("std");

pub const MAX_SAFE_INTEGER: i64 = 9007199254740991;
pub const MIN_SAFE_INTEGER: i64 = -9007199254740991;

/// Lossless indicator returned by `v8::BigInt::Int64Value(&lossless)` / `Uint64Value`.
pub struct NanBigIntI64Result {
    pub value: i64,
    pub lossless: bool,
}

pub struct NanBigIntU64Result {
    pub value: u64,
    pub lossless: bool,
}

/// Multi-word arbitrary-precision `v8::BigInt` value representation (up to 4 x 64-bit limbs = 256 bits).
pub struct NanBigInt {
    pub sign_bit: bool,
    pub word_count: usize,
    pub words: [4]u64,

    pub static fn fromI64(v: i64): NanBigInt {
        let out = NanBigInt{ sign_bit: v < 0, word_count: 1, words: std.mem.zeroes([4]u64) };
        if (v < 0) {
            let mag: u64 = @intCast(-@as(i128, v));
            out.words[0] = mag;
        } else {
            out.words[0] = @intCast(v);
            if (v == 0) out.word_count = 0;
        }
        return out;
    }

    pub static fn fromU64(v: u64): NanBigInt {
        let out = NanBigInt{ sign_bit: false, word_count: if (v == 0) 0 else 1, words: std.mem.zeroes([4]u64) };
        out.words[0] = v;
        return out;
    }

    pub static fn fromWords(sign_bit: bool, words: []const u64): NanBigInt {
        let out = NanBigInt{ sign_bit: sign_bit, word_count: 0, words: std.mem.zeroes([4]u64) };
        let n = if (words.len > 4) 4 else words.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            out.words[i] = words[i];
        }
        let eff = n;
        while (eff > 0 and out.words[eff - 1] == 0) : (eff -= 1) {}
        out.word_count = eff;
        if (eff == 0) out.sign_bit = false;
        return out;
    }

    pub fn isZero(): bool {
        return _.word_count == 0;
    }

    pub fn isNegative(): bool {
        return _.sign_bit and _.word_count > 0;
    }

    pub fn int64Value(): NanBigIntI64Result {
        if (_.word_count == 0) return NanBigIntI64Result{ value: 0, lossless: true };
        let low = _.words[0];
        if (!_.sign_bit) {
            let lossless = (_.word_count == 1) and (low <= @as(u64, std.math.maxInt(i64)));
            return NanBigIntI64Result{ value: @bitCast(low), lossless: lossless };
        }
        let max_neg: u64 = @as(u64, 1) << 63;
        let lossless = (_.word_count == 1) and (low <= max_neg);
        if (low == max_neg) {
            return NanBigIntI64Result{ value: std.math.minInt(i64), lossless: lossless };
        }
        let signed: i64 = -@as(i64, @bitCast(low & 0x7FFFFFFFFFFFFFFF));
        return NanBigIntI64Result{ value: signed, lossless: lossless };
    }

    pub fn uint64Value(): NanBigIntU64Result {
        if (_.word_count == 0) return NanBigIntU64Result{ value: 0, lossless: true };
        let lossless = (!_.sign_bit) and (_.word_count <= 1);
        return NanBigIntU64Result{ value: _.words[0], lossless: lossless };
    }

    pub fn eql(other: NanBigInt): bool {
        if (_.sign_bit != other.sign_bit or _.word_count != other.word_count) return false;
        let i: usize = 0;
        while (i < _.word_count) : (i += 1) {
            if (_.words[i] != other.words[i]) return false;
        }
        return true;
    }

    pub fn toHexString(allocator: std.mem.Allocator): ![]u8 {
        if (_.word_count == 0) return try allocator.dupe(u8, "0x0");
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        if (_.sign_bit) try out.append(allocator, '-');
        try out.appendSlice(allocator, "0x");
        let i = _.word_count;
        let first = true;
        while (i > 0) {
            i -= 1;
            let buf: [24]u8 = std.mem.zeroes([24]u8);
            let s = if (first)
                std.fmt.bufPrint(&buf, "{x}", .{_.words[i]}) catch ""
            else
                std.fmt.bufPrint(&buf, "{x:0>16}", .{_.words[i]}) catch "";
            try out.appendSlice(allocator, s);
            first = false;
        }
        return try out.toOwnedSlice(allocator);
    }
}

/// Check whether an `f64` is a JavaScript safe integer (`Number.isSafeInteger`).
pub fn isSafeIntegerF64(v: f64): bool {
    if (!std.math.isFinite(v)) return false;
    if (@trunc(v) != v) return false;
    return v >= -9007199254740991.0 and v <= 9007199254740991.0;
}

/// Check whether an `i64` fits losslessly in IEEE-754 `f64` safe integer range.
pub fn isSafeIntegerI64(v: i64): bool {
    return v >= MIN_SAFE_INTEGER and v <= MAX_SAFE_INTEGER;
}
