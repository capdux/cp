// Shrinking iterators for primitive, string, collection, and composite types.
const std = @import("std");

/// Shrinker for `bool`: `true` shrinks to `false`; `false` has no shrinks.
pub struct BoolShrinker {
    emitted: bool,
    val: bool,

    pub static fn init(val: bool): BoolShrinker {
        return BoolShrinker { emitted: !val, val: val };
    }

    pub fn next(*_): bool? {
        if (_.emitted) {
            return null;
        }
        _.emitted = true;
        return false;
    }
}

/// Generic shrinker for unsigned integer types (`u8`, `u16`, `u32`, `u64`, `u128`, `usize`):
/// yields `0` first, then `x - i` while halving `i` toward `0`.
pub struct UnsignedShrinker<T> {
    x: T,
    i: T,
    yielded_zero: bool,

    pub static fn init(x: T): UnsignedShrinker<T> {
        return UnsignedShrinker<T> { x: x, i: x / 2, yielded_zero: x == 0 };
    }

    pub fn next(*_): T? {
        if (!_.yielded_zero) {
            _.yielded_zero = true;
            return 0;
        }
        if (_.i > 0 && (_.x - _.i) < _.x) {
            const res = _.x - _.i;
            _.i /= 2;
            return res;
        }
        return null;
    }
}

pub type UnsignedShrinkerU8 = UnsignedShrinker<u8>;
pub type UnsignedShrinkerU16 = UnsignedShrinker<u16>;
pub type UnsignedShrinkerU32 = UnsignedShrinker<u32>;
pub type UnsignedShrinkerU64 = UnsignedShrinker<u64>;
pub type UnsignedShrinkerU128 = UnsignedShrinker<u128>;
pub type UnsignedShrinkerUsize = UnsignedShrinker<usize>;

/// Generic shrinker for signed integer types (`i8`, `i16`, `i32`, `i64`, `i128`, `isize`):
/// yields `0`, then `abs(x)` if negative and `!= MIN`, then `x - i` while halving `i`.
pub struct SignedShrinker<T> {
    x: T,
    i: T,
    stage: u8,

    pub static fn init(x: T): SignedShrinker<T> {
        if (x == 0) {
            return SignedShrinker<T> { x: 0, i: 0, stage: 3 };
        }
        return SignedShrinker<T> { x: x, i: @divTrunc(x, 2), stage: 0 };
    }

    pub fn next(*_): T? {
        if (_.stage == 0) {
            _.stage = 1;
            return 0;
        }
        if (_.stage == 1) {
            _.stage = 2;
            if (_.x < 0 && _.x != std.math.minInt(T)) {
                return -_.x;
            }
        }
        if (_.stage == 2 && _.i != 0) {
            const res = _.x - _.i;
            _.i = @divTrunc(_.i, 2);
            return res;
        }
        _.stage = 3;
        return null;
    }
}

pub type SignedShrinkerI8 = SignedShrinker<i8>;
pub type SignedShrinkerI16 = SignedShrinker<i16>;
pub type SignedShrinkerI32 = SignedShrinker<i32>;
pub type SignedShrinkerI64 = SignedShrinker<i64>;
pub type SignedShrinkerI128 = SignedShrinker<i128>;
pub type SignedShrinkerIsize = SignedShrinker<isize>;

/// Generic shrinker for IEEE-754 floats (`f32`, `f64`): shrinks NaN/Inf to `0.0`,
/// negative to positive, fractional to truncated integer, and finite values toward `0.0`.
pub struct FloatShrinker<T> {
    x: T,
    cur: T,
    stage: u8,
    steps: u32,

    pub static fn init(x: T): FloatShrinker<T> {
        if (x == 0.0) {
            return FloatShrinker<T> { x: 0.0, cur: 0.0, stage: 4, steps: 0 };
        }
        return FloatShrinker<T> { x: x, cur: x, stage: 0, steps: 0 };
    }

    pub fn next(*_): T? {
        if (_.stage == 0) {
            _.stage = 1;
            return 0.0;
        }
        if (std.math.isNan(_.x) || std.math.isInf(_.x)) {
            _.stage = 4;
            return null;
        }
        if (_.stage == 1) {
            _.stage = 2;
            if (_.x < 0.0) {
                return -_.x;
            }
        }
        if (_.stage == 2) {
            _.stage = 3;
            const tr = @trunc(_.x);
            if (tr != _.x && tr != 0.0) {
                return tr;
            }
        }
        if (_.stage == 3 && _.steps < 64) {
            const next_val = _.cur * 0.5;
            if (next_val == _.cur || next_val == 0.0) {
                _.stage = 4;
                return null;
            }
            _.cur = next_val;
            _.steps += 1;
            return next_val;
        }
        _.stage = 4;
        return null;
    }
}

pub type FloatShrinkerF32 = FloatShrinker<f32>;
pub type FloatShrinkerF64 = FloatShrinker<f64>;

/// Returns `true` if `cp` is a valid Unicode scalar value (not a surrogate and <= 0x10FFFF).
pub fn isValidUnicodeScalar(cp: u32): bool {
    return cp <= 0x10FFFF && !(cp >= 0xD800 && cp <= 0xDFFF);
}

/// Shrinker for Unicode scalar values (`u21`).
pub struct CharShrinker {
    inner: UnsignedShrinker<u32>,

    pub static fn init(c: u21): CharShrinker {
        return CharShrinker { inner: UnsignedShrinker<u32>.init(@intCast(c)) };
    }

    pub fn next(*_): u21? {
        while (cand := _.inner.next()) {
            if (isValidUnicodeScalar(cand)) {
                return @intCast(cand);
            }
        }
        return null;
    }
}

/// Two-phase slice shrinker matching upstream `VecShrinker`:
/// tries empty slice, then removes contiguous chunks of size `len/2`, `len/4`, ..., `1`.
pub struct SliceChunkShrinker<T> {
    seed: []const T,
    chunk_size: usize,
    offset: usize,
    done: bool,

    pub static fn init(seed: []const T): SliceChunkShrinker<T> {
        return SliceChunkShrinker<T> {
            seed: seed,
            chunk_size: seed.len,
            offset: seed.len,
            done: seed.len == 0,
        };
    }

    pub fn next(*_, alloc: std.mem.Allocator): !([]T)? {
        if (_.done) {
            return null;
        }
        if (_.chunk_size == _.seed.len) {
            _.chunk_size /= 2;
            _.offset = _.chunk_size;
            return try unsafe { alloc.alloc(T, 0) };
        }
        if (_.chunk_size != 0) {
            const cut_start = _.offset - _.chunk_size;
            const cut_end = _.offset;
            const new_len = _.seed.len - _.chunk_size;
            const out = try unsafe { alloc.alloc(T, new_len) };
            @memcpy(out[0..cut_start], _.seed[0..cut_start]);
            @memcpy(out[cut_start..], _.seed[cut_end..]);
            _.offset += _.chunk_size;
            if (_.offset > _.seed.len) {
                _.chunk_size /= 2;
                _.offset = _.chunk_size;
            }
            return out;
        }
        _.done = true;
        return null;
    }
}

/// Shrinker for `[]const bool`: shrinks length via chunk removal, then flips `true` -> `false`.
pub struct BoolSliceShrinker {
    chunks: SliceChunkShrinker<bool>,
    elem_idx: usize,

    pub static fn init(seed: []const bool): BoolSliceShrinker {
        return BoolSliceShrinker {
            chunks: SliceChunkShrinker<bool>.init(seed),
            elem_idx: 0,
        };
    }

    pub fn next(*_, alloc: std.mem.Allocator): !([]bool)? {
        if (cand := try _.chunks.next(alloc)) {
            return cand;
        }
        while (_.elem_idx < _.chunks.seed.len) {
            const idx = _.elem_idx;
            _.elem_idx += 1;
            if (_.chunks.seed[idx]) {
                let out = try unsafe { alloc.dupe(bool, _.chunks.seed) };
                out[idx] = false;
                return out;
            }
        }
        return null;
    }
}

/// Shrinker for `[]const i64`: shrinks length via chunk removal, then shrinks each element.
pub struct I64SliceShrinker {
    chunks: SliceChunkShrinker<i64>,
    elem_idx: usize,
    elem_shrinker: SignedShrinker<i64>,
    elem_started: bool,

    pub static fn init(seed: []const i64): I64SliceShrinker {
        return I64SliceShrinker {
            chunks: SliceChunkShrinker<i64>.init(seed),
            elem_idx: 0,
            elem_shrinker: SignedShrinker<i64>.init(0),
            elem_started: false,
        };
    }

    pub fn next(*_, alloc: std.mem.Allocator): !([]i64)? {
        if (cand := try _.chunks.next(alloc)) {
            return cand;
        }
        while (_.elem_idx < _.chunks.seed.len) {
            if (!_.elem_started) {
                _.elem_shrinker = SignedShrinker<i64>.init(_.chunks.seed[_.elem_idx]);
                _.elem_started = true;
            }
            if (sv := _.elem_shrinker.next()) {
                let out = try unsafe { alloc.dupe(i64, _.chunks.seed) };
                out[_.elem_idx] = sv;
                return out;
            }
            _.elem_idx += 1;
            _.elem_started = false;
        }
        return null;
    }
}

/// Shrinker for UTF-8 strings: removes chunks preserving UTF-8, then shrinks bytes toward 0.
pub struct StringShrinker {
    chunks: SliceChunkShrinker<u8>,
    elem_idx: usize,
    elem_shrinker: UnsignedShrinker<u8>,
    elem_started: bool,

    pub static fn init(seed: []const u8): StringShrinker {
        return StringShrinker {
            chunks: SliceChunkShrinker<u8>.init(seed),
            elem_idx: 0,
            elem_shrinker: UnsignedShrinker<u8>.init(0),
            elem_started: false,
        };
    }

    pub fn next(*_, alloc: std.mem.Allocator): !([]u8)? {
        while (cand := try _.chunks.next(alloc)) {
            if (std.unicode.utf8ValidateSlice(cand)) {
                return cand;
            }
            unsafe { alloc.free(cand); }
        }
        while (_.elem_idx < _.chunks.seed.len) {
            if (!_.elem_started) {
                _.elem_shrinker = UnsignedShrinker<u8>.init(_.chunks.seed[_.elem_idx]);
                _.elem_started = true;
            }
            while (sb := _.elem_shrinker.next()) {
                let out = try unsafe { alloc.dupe(u8, _.chunks.seed) };
                out[_.elem_idx] = sb;
                if (std.unicode.utf8ValidateSlice(out)) {
                    return out;
                }
                unsafe { alloc.free(out); }
            }
            _.elem_idx += 1;
            _.elem_started = false;
        }
        return null;
    }
}

/// Shrinker for `i64` pairs: shrinks the first component, then the second.
pub struct PairI64Shrinker {
    a: i64,
    b: i64,
    sa: SignedShrinker<i64>,
    sb: SignedShrinker<i64>,
    in_b: bool,

    pub static fn init(a: i64, b: i64): PairI64Shrinker {
        return PairI64Shrinker {
            a: a,
            b: b,
            sa: SignedShrinker<i64>.init(a),
            sb: SignedShrinker<i64>.init(b),
            in_b: false,
        };
    }

    pub fn next(*_): ([2]i64)? {
        if (!_.in_b) {
            if (na := _.sa.next()) {
                const pair: [2]i64 = [na, _.b];
                return pair;
            }
            _.in_b = true;
        }
        if (nb := _.sb.next()) {
            const pair: [2]i64 = [_.a, nb];
            return pair;
        }
        return null;
    }
}
