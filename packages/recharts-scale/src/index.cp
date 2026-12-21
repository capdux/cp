// Source: npm/recharts-scale@0.4.5 (https://github.com/recharts/recharts-scale, MIT) | Upstream LOC: 463 -> CP LOC: 455 (98.3%)
const std = @import("std");

/// Maximum iterations guard for `rangeStep` (matching upstream `i < 100000`).
pub const MAX_RANGE_STEPS: usize = 100000;

/// Ordered `[min, max]` interval pair.
pub struct Interval {
    pub min: f64,
    pub max: f64,
}

/// Step computation result returned by `calculateStep`.
pub struct StepResult {
    pub step: f64,
    pub tick_min: f64,
    pub tick_max: f64,
}

/// Compute `10^exp` accurately for signed integer exponents.
pub fn pow10(exp: i32): f64 {
    if (exp == 0) return 1.0;
    let abs_exp: usize = if (exp < 0) @intCast(-exp) else @intCast(exp);
    let base: f64 = 10.0;
    let acc: f64 = 1.0;
    while (abs_exp > 0) {
        if ((abs_exp & 1) == 1) {
            acc *= base;
        }
        base *= base;
        abs_exp >>= 1;
    }
    return if (exp < 0) 1.0 / acc else acc;
}

/// Normalize IEEE-754 decimal rounding artifacts (equivalent to `decimal.js-light` 12-digit precision).
pub fn cleanDecimal(value: f64): f64 {
    if (!std.math.isFinite(value) || value == 0.0) {
        return if (value == 0.0) 0.0 else value;
    }
    const abs_v = @abs(value);
    const exp: i32 = @intFromFloat(@floor(@log10(abs_v)));
    const shift: i32 = 12 - exp;
    if (shift >= -12 && shift <= 15) {
        const scale = pow10(shift);
        const rounded = @round(value * scale) / scale;
        return if (rounded == 0.0) 0.0 else rounded;
    }
    return value;
}

/// Exact-ish decimal addition avoiding `0.1 + 0.2 = 0.30000000000000004`.
fn dAdd(a: f64, b: f64): f64 {
    return cleanDecimal(a + b);
}

/// Exact-ish decimal subtraction.
fn dSub(a: f64, b: f64): f64 {
    return cleanDecimal(a - b);
}

/// Exact-ish decimal multiplication.
fn dMul(a: f64, b: f64): f64 {
    return cleanDecimal(a * b);
}

/// Exact-ish decimal division.
fn dDiv(a: f64, b: f64): f64 {
    return cleanDecimal(a / b);
}

/// Exact-ish decimal modulo matching `Decimal.mod` (same sign as dividend).
fn dMod(a: f64, b: f64): f64 {
    if (b == 0.0) return 0.0;
    const q = @trunc(dDiv(a, b));
    return cleanDecimal(a - dMul(q, b));
}

/// Return whether `value` is an exact integer (matching `Decimal.isint()`).
fn isIntFloat(value: f64): bool {
    if (!std.math.isFinite(value)) return false;
    return @trunc(value) == value;
}

// ---------------------------------------------------------------------------
// Arithmetic Utilities (`src/util/arithmetic.js` & `src/util/utils.js`)
// ---------------------------------------------------------------------------

/// Compute the base-10 digit count of `value`:
/// - `0` -> `1`
/// - `[0.1, 1)` -> `0`
/// - `[0.01, 0.1)` -> `-1`
/// - `[1, 10)` -> `1`
/// - `[10, 100)` -> `2`
pub fn getDigitCount(value: f64): i32 {
    if (value == 0.0) {
        return 1;
    }
    const abs_v = @abs(value);
    const log_v = cleanDecimal(@log10(abs_v));
    return @as(i32, @intFromFloat(@floor(log_v))) + 1;
}

/// Generate numbers in `[start, end)` with fixed decimal `step`, guarding against infinite loops.
pub fn rangeStep(alloc: std.mem.Allocator, start: f64, end: f64, step: f64): ([]f64) ! anyerror {
    let result = std.ArrayList(f64).empty;
    errdefer result.deinit(alloc);

    if (step <= 0.0 || !std.math.isFinite(start) || !std.math.isFinite(end) || !std.math.isFinite(step)) {
        return try result.toOwnedSlice(alloc);
    }

    let num = cleanDecimal(start);
    let i: usize = 0;
    while (num < end && i < MAX_RANGE_STEPS) {
        try result.append(alloc, num);
        i += 1;
        num = dAdd(start, dMul(@floatFromInt(i), step));
    }
    return try result.toOwnedSlice(alloc);
}

/// Linear interpolation between `a` and `b` at parameter `t`.
pub fn interpolateNumber(a: f64, b: f64, t: f64): f64 {
    return a + t * (b - a);
}

/// Inverse linear interpolation: maps `x` in `[a, b]` to `[0, 1]`.
pub fn uninterpolateNumber(a: f64, b: f64, x: f64): f64 {
    const raw_diff = b - a;
    const diff = if (raw_diff == 0.0) std.math.inf(f64) else raw_diff;
    return (x - a) / diff;
}

/// Clamped inverse linear interpolation: maps `x` to `[0, 1]`.
pub fn uninterpolateTruncation(a: f64, b: f64, x: f64): f64 {
    const raw_diff = b - a;
    const diff = if (raw_diff == 0.0) std.math.inf(f64) else raw_diff;
    const ratio = (x - a) / diff;
    if (ratio < 0.0) return 0.0;
    if (ratio > 1.0) return 1.0;
    return ratio;
}

/// Build an integer sequence `[begin, end)` (matching `util/utils.js` `range`).
pub fn range(alloc: std.mem.Allocator, begin: i64, end: i64): ([]i64) ! anyerror {
    let out = std.ArrayList(i64).empty;
    errdefer out.deinit(alloc);

    let i = begin;
    while (i < end) : (i += 1) {
        try out.append(alloc, i);
    }
    return try out.toOwnedSlice(alloc);
}

/// Reverse a slice of `f64` in-place.
pub fn reverseSlice(items: []f64) {
    if (items.len <= 1) return;
    let lo: usize = 0;
    let hi: usize = items.len - 1;
    while (lo < hi) {
        const tmp = items[lo];
        items[lo] = items[hi];
        items[hi] = tmp;
        lo += 1;
        hi -= 1;
    }
}

// ---------------------------------------------------------------------------
// Core Nice-Number Tick Scale Generator (`src/getNiceTickValues.js`)
// ---------------------------------------------------------------------------

/// Ensure `min <= max` by swapping if reversed.
pub fn getValidInterval(min: f64, max: f64): Interval {
    if (min > max) {
        return Interval { min: max, max: min };
    }
    return Interval { min: min, max: max };
}

/// Calculate a human-friendly step size (e.g. 1, 2, 2.5, 5, 10, 20, 25) from `rough_step`.
pub fn getFormatStep(rough_step: f64, allow_decimals: bool, correction_factor: i32): f64 {
    if (rough_step <= 0.0) {
        return 0.0;
    }
    const digit_count = getDigitCount(rough_step);
    const digit_count_value = pow10(digit_count);
    const step_ratio = dDiv(rough_step, digit_count_value);
    const step_ratio_scale: f64 = if (digit_count != 1) 0.05 else 0.1;
    const ceiled = @ceil(dDiv(step_ratio, step_ratio_scale));
    const amend_step_ratio = dMul(dAdd(ceiled, @floatFromInt(correction_factor)), step_ratio_scale);
    const format_step = dMul(amend_step_ratio, digit_count_value);

    return if (allow_decimals) format_step else @ceil(format_step);
}

/// Compute tick values when `min == max`.
pub fn getTickOfSingleValue(
    alloc: std.mem.Allocator,
    value: f64,
    tick_count: usize,
    allow_decimals: bool,
): ([]f64) ! anyerror {
    let step: f64 = 1.0;
    let middle: f64 = cleanDecimal(value);

    if (!isIntFloat(middle) && allow_decimals) {
        const abs_val = @abs(value);
        if (abs_val < 1.0) {
            step = pow10(getDigitCount(value) - 1);
            middle = dMul(@floor(dDiv(middle, step)), step);
        } else if (abs_val > 1.0) {
            middle = @floor(value);
        }
    } else if (value == 0.0) {
        middle = @floatFromInt((if (tick_count > 0) tick_count - 1 else 0) / 2);
    } else if (!allow_decimals) {
        middle = @floor(value);
    }

    const middle_index: i64 = @intCast((if (tick_count > 0) tick_count - 1 else 0) / 2);
    let out = std.ArrayList(f64).empty;
    errdefer out.deinit(alloc);

    for (n of 0..tick_count) {
        const offset: f64 = @floatFromInt(@as(i64, @intCast(n)) - middle_index);
        try out.append(alloc, dAdd(middle, dMul(offset, step)));
    }
    return try out.toOwnedSlice(alloc);
}

/// Recursively calculate the nice `step`, `tick_min`, and `tick_max` covering `[min, max]`.
pub fn calculateStep(
    min: f64,
    max: f64,
    tick_count: usize,
    allow_decimals: bool,
    correction_factor: i32,
): StepResult {
    const denom: f64 = @floatFromInt(tick_count - 1);
    if (!std.math.isFinite((max - min) / denom)) {
        return StepResult { step: 0.0, tick_min: 0.0, tick_max: 0.0 };
    }

    const rough_step = dDiv(dSub(max, min), denom);
    const step = getFormatStep(rough_step, allow_decimals, correction_factor);
    if (step <= 0.0 || !std.math.isFinite(step)) {
        return StepResult { step: 0.0, tick_min: 0.0, tick_max: 0.0 };
    }

    let middle: f64 = 0.0;
    if (min <= 0.0 && max >= 0.0) {
        middle = 0.0;
    } else {
        const avg = dDiv(dAdd(min, max), 2.0);
        middle = dSub(avg, dMod(avg, step));
    }

    let below_count: i64 = @intFromFloat(@ceil(dDiv(dSub(middle, min), step)));
    let up_count: i64 = @intFromFloat(@ceil(dDiv(dSub(max, middle), step)));
    const scale_count: i64 = below_count + up_count + 1;
    const target: i64 = @intCast(tick_count);

    if (scale_count > target && correction_factor < 1000) {
        return calculateStep(min, max, tick_count, allow_decimals, correction_factor + 1);
    }
    if (scale_count < target) {
        const extra = target - scale_count;
        if (max > 0.0) {
            up_count += extra;
        } else {
            below_count += extra;
        }
    }

    return StepResult {
        step: step,
        tick_min: dSub(middle, dMul(@floatFromInt(below_count), step)),
        tick_max: dAdd(middle, dMul(@floatFromInt(up_count), step)),
    };
}

/// Calculate nice tick values for `[min, max]` with guaranteed `tick_count` (default 6).
pub fn getNiceTickValues(
    alloc: std.mem.Allocator,
    min: f64,
    max: f64,
    tick_count_opt: usize?,
    allow_decimals_opt: bool?,
): ([]f64) ! anyerror {
    const raw_tick_count = tick_count_opt ?? 6;
    const allow_decimals = allow_decimals_opt ?? true;
    const count: usize = if (raw_tick_count < 2) 2 else raw_tick_count;
    const iv = getValidInterval(min, max);
    const cormin = iv.min;
    const cormax = iv.max;

    if (cormin == -std.math.inf(f64) || cormax == std.math.inf(f64)) {
        let out = std.ArrayList(f64).empty;
        errdefer out.deinit(alloc);
        const fill_count: usize = if (raw_tick_count > 1) raw_tick_count - 1 else 0;
        if (cormax == std.math.inf(f64)) {
            try out.append(alloc, cormin);
            for (_i of 0..fill_count) {
                try out.append(alloc, std.math.inf(f64));
            }
        } else {
            for (_i of 0..fill_count) {
                try out.append(alloc, -std.math.inf(f64));
            }
            try out.append(alloc, cormax);
        }
        const slice = try out.toOwnedSlice(alloc);
        if (min > max) reverseSlice(slice);
        return slice;
    }

    if (cormin == cormax) {
        return try getTickOfSingleValue(alloc, cormin, raw_tick_count, allow_decimals);
    }

    const res = calculateStep(cormin, cormax, count, allow_decimals, 0);
    const values = try rangeStep(alloc, res.tick_min, dAdd(res.tick_max, dMul(0.1, res.step)), res.step);
    if (min > max) reverseSlice(values);
    return values;
}

/// Calculate tick values within `[min, max]`; tick count is not guaranteed.
pub fn getTickValues(
    alloc: std.mem.Allocator,
    min: f64,
    max: f64,
    tick_count_opt: usize?,
    allow_decimals_opt: bool?,
): ([]f64) ! anyerror {
    const raw_tick_count = tick_count_opt ?? 6;
    const allow_decimals = allow_decimals_opt ?? true;
    const count: usize = if (raw_tick_count < 2) 2 else raw_tick_count;
    const iv = getValidInterval(min, max);
    const cormin = iv.min;
    const cormax = iv.max;

    if (cormin == -std.math.inf(f64) || cormax == std.math.inf(f64)) {
        let out = try unsafe { alloc.alloc(f64, 2) };
        out[0] = min;
        out[1] = max;
        return out;
    }

    if (cormin == cormax) {
        return try getTickOfSingleValue(alloc, cormin, raw_tick_count, allow_decimals);
    }

    const step = getFormatStep(dDiv(dSub(cormax, cormin), @floatFromInt(count - 1)), allow_decimals, 0);
    let out = std.ArrayList(f64).empty;
    errdefer out.deinit(alloc);

    for (n of 0..count) {
        const entry = dAdd(cormin, dMul(@floatFromInt(n), step));
        if (entry >= cormin && entry <= cormax) {
            try out.append(alloc, entry);
        }
    }
    const slice = try out.toOwnedSlice(alloc);
    if (min > max) reverseSlice(slice);
    return slice;
}

/// Calculate tick values with fixed `[min, max]` domain endpoints; tick count is not guaranteed.
pub fn getTickValuesFixedDomain(
    alloc: std.mem.Allocator,
    min: f64,
    max: f64,
    tick_count: usize,
    allow_decimals_opt: bool?,
): ([]f64) ! anyerror {
    const allow_decimals = allow_decimals_opt ?? true;
    const iv = getValidInterval(min, max);
    const cormin = iv.min;
    const cormax = iv.max;

    if (cormin == -std.math.inf(f64) || cormax == std.math.inf(f64)) {
        let out = try unsafe { alloc.alloc(f64, 2) };
        out[0] = min;
        out[1] = max;
        return out;
    }

    if (cormin == cormax) {
        let out = try unsafe { alloc.alloc(f64, 1) };
        out[0] = cormin;
        return out;
    }

    const count: usize = if (tick_count < 2) 2 else tick_count;
    const step = getFormatStep(dDiv(dSub(cormax, cormin), @floatFromInt(count - 1)), allow_decimals, 0);
    const body = try rangeStep(alloc, cormin, dSub(cormax, dMul(0.99, step)), step);
    defer { unsafe { alloc.free(body); } }

    let out = try unsafe { alloc.alloc(f64, body.len + 1) };
    for (i of 0..body.len) {
        out[i] = body[i];
    }
    out[body.len] = cormax;

    if (min > max) reverseSlice(out);
    return out;
}

/// Single-entry memoization cache for `getNiceTickValues` (mirroring upstream `memoize`).
pub struct NiceTickCache {
    alloc: std.mem.Allocator,
    has_entry: bool = false,
    last_min: f64 = 0.0,
    last_max: f64 = 0.0,
    last_count: usize = 0,
    last_decimals: bool = true,
    last_result: []f64 = [],

    pub static fn init(alloc: std.mem.Allocator): NiceTickCache {
        return NiceTickCache { alloc: alloc };
    }

    pub fn deinit(*_) {
        if (_.has_entry) {
            unsafe { _.alloc.free(_.last_result); }
            _.has_entry = false;
            _.last_result = [];
        }
    }

    pub fn get(*_, min: f64, max: f64, tick_count: usize, allow_decimals: bool): ([]const f64) ! anyerror {
        if (_.has_entry &&
            _.last_min == min &&
            _.last_max == max &&
            _.last_count == tick_count &&
            _.last_decimals == allow_decimals)
        {
            return _.last_result;
        }
        const computed = try getNiceTickValues(_.alloc, min, max, tick_count, allow_decimals);
        if (_.has_entry) {
            unsafe { _.alloc.free(_.last_result); }
        }
        _.has_entry = true;
        _.last_min = min;
        _.last_max = max;
        _.last_count = tick_count;
        _.last_decimals = allow_decimals;
        _.last_result = computed;
        return _.last_result;
    }
}
