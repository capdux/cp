// Fixed-point bit math, integer logarithms, and Rational32 frame-rate utilities.
const std = @import("std");

/// Exact 32-bit signed rational number (`numer / denom`) used for video frame rates and timebases.
pub const Rational32 = struct {
    numer: i32,
    denom: i32,

    pub static fn new(numer: i32, denom: i32): Rational32 {
        if (denom == 0) {
            return Rational32 { numer: numer, denom: 1 };
        }
        let n = numer;
        let d = denom;
        if (d < 0) {
            n = -n;
            d = -d;
        }
        const g = gcdI32(if (n < 0) -n else n, d);
        if (g > 1) {
            return Rational32 { numer: @divTrunc(n, g), denom: @divTrunc(d, g) };
        }
        return Rational32 { numer: n, denom: d };
    }

    pub static fn fromInt(n: i32): Rational32 {
        return Rational32 { numer: n, denom: 1 };
    }

    pub fn recip(): Rational32 {
        if (_.numer == 0) return Rational32 { numer: 0, denom: 1 };
        return Rational32.new(_.denom, _.numer);
    }

    pub fn toF64(): f64 {
        return @as(f64, @floatFromInt(_.numer)) / @as(f64, @floatFromInt(_.denom));
    }

    pub fn mul(other: Rational32): Rational32 {
        const n: i64 = @as(i64, _.numer) * @as(i64, other.numer);
        const d: i64 = @as(i64, _.denom) * @as(i64, other.denom);
        const g = gcdI64(if (n < 0) -n else n, if (d < 0) -d else d);
        const rn = if (g > 1) @divTrunc(n, g) else n;
        const rd = if (g > 1) @divTrunc(d, g) else d;
        return Rational32.new(@intCast(rn), @intCast(rd));
    }

    pub fn eql(other: Rational32): bool {
        return @as(i64, _.numer) * @as(i64, other.denom) == @as(i64, other.numer) * @as(i64, _.denom);
    }

    pub fn isPositive(): bool {
        return (_.numer > 0 and _.denom > 0) or (_.numer < 0 and _.denom < 0);
    }
};

fn gcdI32(a_in: i32, b_in: i32): i32 {
    let a = a_in;
    let b = b_in;
    while (b != 0) {
        const t = @mod(a, b);
        a = b;
        b = t;
    }
    return if (a == 0) 1 else a;
}

fn gcdI64(a_in: i64, b_in: i64): i64 {
    let a = a_in;
    let b = b_in;
    while (b != 0) {
        const t = @mod(a, b);
        a = b;
        b = t;
    }
    return if (a == 0) 1 else a;
}

/// Floors `val` to a multiple of `1 << n`.
pub fn floorLog2(val: usize, n: u6): usize {
    const mask: usize = (@as(usize, 1) << n) - 1;
    return val & ~mask;
}

/// Ceils `val` to a multiple of `1 << n`.
pub fn ceilLog2(val: usize, n: u6): usize {
    const add: usize = (@as(usize, 1) << n) - 1;
    return floorLog2(val + add, n);
}

/// Aligns `val` up to a multiple of `1 << n`.
pub fn alignPowerOfTwo(val: usize, n: u6): usize {
    return ceilLog2(val, n);
}

/// Aligns `val` up to a multiple of `1 << n` and shifts right by `n`.
pub fn alignPowerOfTwoAndShift(val: usize, n: u6): usize {
    const add: usize = (@as(usize, 1) << n) - 1;
    return (val + add) >> n;
}

/// Fast division by a nonzero power-of-two divisor `d`.
pub fn fastIdiv(n: usize, d: usize): usize {
    const shift: u6 = @intCast(@ctz(d));
    return n >> shift;
}

/// Clamps `input` into `[min_val, max_val]`.
pub fn clamp(comptime T: type, input: T, min_val: T, max_val: T): T {
    if (input < min_val) return min_val;
    if (input > max_val) return max_val;
    return input;
}

/// Integer binary logarithm: `floor(log2(x)) + 1`, or `0` if `x == 0`.
pub fn ilogUsize(x: usize): usize {
    if (x == 0) return 0;
    return @bitSizeOf(usize) - @as(usize, @clz(x));
}

/// Integer binary logarithm for `u32`.
pub fn ilogU32(x: u32): usize {
    if (x == 0) return 0;
    return 32 - @as(usize, @clz(x));
}

/// Most significant set bit index for positive `i32` (`x > 0`).
pub fn msb(x: i32): i32 {
    if (x <= 0) return 0;
    const ux: u32 = @intCast(x);
    return 31 ^ @as(i32, @intCast(@clz(ux)));
}

/// Rounded arithmetic right shift `(value + (1 << bit >> 1)) >> bit`.
pub fn roundShift(value: i32, bit: u5): i32 {
    if (bit == 0) return value;
    const half: i32 = @as(i32, 1) << (bit - 1);
    return (value + half) >> bit;
}

/// Unsigned absolute difference between two `i32` values.
pub fn absDiffI32(a: i32, b: i32): u32 {
    return if (a >= b) @intCast(a - b) else @intCast(b - a);
}

/// Unsigned absolute difference between two `i64` values.
pub fn absDiffI64(a: i64, b: i64): u64 {
    return if (a >= b) @intCast(a - b) else @intCast(b - a);
}

/// Integer square root (floor) for `u64`.
pub fn isqrtU64(n: u64): u64 {
    return std.math.sqrt(n);
}
