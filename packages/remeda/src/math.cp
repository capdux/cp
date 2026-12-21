const std = @import("std");

pub struct ClampLimitsF64 {
    min: f64? = null,
    max: f64? = null,
}

pub struct ClampLimitsI64 {
    min: i64? = null,
    max: i64? = null,
}

pub fn add(a: f64, b: f64): f64 {
    return a + b;
}

pub fn addI64(a: i64, b: i64): i64 {
    return a + b;
}

pub fn subtract(a: f64, b: f64): f64 {
    return a - b;
}

pub fn subtractI64(a: i64, b: i64): i64 {
    return a - b;
}

pub fn multiply(a: f64, b: f64): f64 {
    return a * b;
}

pub fn multiplyI64(a: i64, b: i64): i64 {
    return a * b;
}

pub fn divide(a: f64, b: f64): f64 {
    return a / b;
}

pub fn clamp(value: f64, limits: ClampLimitsF64): f64 {
    let v = value;
    if (lo := limits.min) {
        if (v < lo) v = lo;
    }
    if (hi := limits.max) {
        if (v > hi) v = hi;
    }
    return v;
}

pub fn clampI64(value: i64, limits: ClampLimitsI64): i64 {
    let v = value;
    if (lo := limits.min) {
        if (v < lo) v = lo;
    }
    if (hi := limits.max) {
        if (v > hi) v = hi;
    }
    return v;
}

pub fn withPrecision(value: f64, precision: i32, mode: u8): f64 {
    if (precision == 0) {
        if (mode == 0) return @round(value);
        if (mode == 1) return @ceil(value);
        return @floor(value);
    }
    const factor: f64 = std.math.pow(f64, 10.0, @as(f64, @floatFromInt(precision)));
    const scaled = value * factor;
    const rounded = if (mode == 0) @round(scaled) else if (mode == 1) @ceil(scaled) else @floor(scaled);
    return rounded / factor;
}

pub fn round(value: f64, precision: i32): f64 {
    return withPrecision(value, precision, 0);
}

pub fn ceil(value: f64, precision: i32): f64 {
    return withPrecision(value, precision, 1);
}

pub fn floor(value: f64, precision: i32): f64 {
    return withPrecision(value, precision, 2);
}

pub fn sum(data: []const f64): f64 {
    let acc: f64 = 0.0;
    for (v of data) {
        acc += v;
    }
    return acc;
}

pub fn sumI64(data: []const i64): i64 {
    let acc: i64 = 0;
    for (v of data) {
        acc += v;
    }
    return acc;
}

pub fn sumBy(comptime T: type, data: []const T, f: fn (T) f64): f64 {
    let acc: f64 = 0.0;
    for (item of data) {
        acc += f(item);
    }
    return acc;
}

pub fn sumByI64(comptime T: type, data: []const T, f: fn (T) i64): i64 {
    let acc: i64 = 0;
    for (item of data) {
        acc += f(item);
    }
    return acc;
}

pub fn product(data: []const f64): f64 {
    if (data.len == 0) return 1.0;
    let acc: f64 = 1.0;
    for (v of data) {
        acc *= v;
    }
    return acc;
}

pub fn productI64(data: []const i64): i64 {
    if (data.len == 0) return 1;
    let acc: i64 = 1;
    for (v of data) {
        acc *= v;
    }
    return acc;
}

pub fn mean(data: []const f64): f64? {
    if (data.len == 0) return null;
    return sum(data) / @as(f64, @floatFromInt(data.len));
}

pub fn meanBy(comptime T: type, data: []const T, f: fn (T) f64): f64? {
    if (data.len == 0) return null;
    return sumBy(T, data, f) / @as(f64, @floatFromInt(data.len));
}

pub fn median(alloc: std.mem.Allocator, data: []const f64): !f64? {
    if (data.len == 0) return null;
    let copy = try unsafe { alloc.dupe(f64, data) };
    defer { unsafe { alloc.free(copy); } }
    // Insertion sort for small slices, shell/merge sort for larger
    let i: usize = 1;
    while (i < copy.len) : (i += 1) {
        const key = copy[i];
        let j: usize = i;
        while (j > 0 && copy[j - 1] > key) : (j -= 1) {
            copy[j] = copy[j - 1];
        }
        copy[j] = key;
    }
    const mid = copy.len / 2;
    if ((copy.len & 1) == 1) {
        return copy[mid];
    }
    return (copy[mid - 1] + copy[mid]) / 2.0;
}

pub fn range(alloc: std.mem.Allocator, start: i64, end: i64): ![]i64 {
    if (end <= start) return &.{};
    const count: usize = @intCast(end - start);
    let out = try unsafe { alloc.alloc(i64, count) };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        out[i] = start + @as(i64, @intCast(i));
    }
    return out;
}

pub fn rangeStep(alloc: std.mem.Allocator, start: i64, end: i64, step: i64): ![]i64 {
    if (step == 0) return &.{};
    if (step > 0 && end <= start) return &.{};
    if (step < 0 && end >= start) return &.{};
    let out: std.ArrayList(i64) = .empty;
    let cur = start;
    if (step > 0) {
        while (cur < end) : (cur += step) {
            try out.append(alloc, cur);
        }
    } else {
        while (cur > end) : (cur += step) {
            try out.append(alloc, cur);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Deterministic xorshift64* PRNG for reproducible `randomInteger`, `randomBigInt`, `randomString`, `sample`, `shuffle`.
pub struct RemedaRng {
    state: u64 = 0x9E3779B97F4A7C15,

    pub static fn init(seed: u64): RemedaRng {
        return RemedaRng{ state: if (seed == 0) 0x9E3779B97F4A7C15 else seed };
    }

    pub fn nextU64(*_): u64 {
        let x = _.state;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        _.state = x;
        return x *% 0x2545F4914F6CDD1D;
    }

    pub fn nextRange(*_, min_val: i64, max_val: i64): i64 {
        if (max_val <= min_val) return min_val;
        const span: u64 = @intCast(max_val - min_val + 1);
        const r = _.nextU64() % span;
        return min_val + @as(i64, @intCast(r));
    }
}

pub fn randomInteger(rng: *RemedaRng, min_val: i64, max_val: i64): i64 {
    return rng.nextRange(min_val, max_val);
}

pub fn randomBigInt(rng: *RemedaRng, min_val: i128, max_val: i128): i128 {
    if (max_val <= min_val) return min_val;
    const span: u128 = @intCast(max_val - min_val + 1);
    const hi: u128 = @as(u128, rng.nextU64()) << 64;
    const lo: u128 = @as(u128, rng.nextU64());
    const r = (hi | lo) % span;
    return min_val + @as(i128, @intCast(r));
}

pub fn minBy(comptime T: type, data: []const T, score: fn (T) f64): T? {
    if (data.len == 0) return null;
    let best = data[0];
    let best_score = score(best);
    let i: usize = 1;
    while (i < data.len) : (i += 1) {
        const s = score(data[i]);
        if (s < best_score) {
            best = data[i];
            best_score = s;
        }
    }
    return best;
}

pub fn maxBy(comptime T: type, data: []const T, score: fn (T) f64): T? {
    if (data.len == 0) return null;
    let best = data[0];
    let best_score = score(best);
    let i: usize = 1;
    while (i < data.len) : (i += 1) {
        const s = score(data[i]);
        if (s > best_score) {
            best = data[i];
            best_score = s;
        }
    }
    return best;
}
