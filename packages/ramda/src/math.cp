// Ramda 0.32.0 — Math Module
// Covers: add, subtract, multiply, divide, modulo, mathMod, negate, inc, decVal,
// sum, product, mean, median, range, plus i64/f64/RValue variants and curried operator structs.

import { RValue, compareValues } from "./value.cp";
const std = @import("std");

// ============================================================================
// Typed f64 Math Primitives
// ============================================================================

/// Adds two `f64` values (`R.add`).
pub fn add(a: f64, b: f64): f64 {
    return a + b;
}

/// Adds two `i64` values.
pub fn addI64(a: i64, b: i64): i64 {
    return a + b;
}

/// Subtracts the second argument from the first (`R.subtract`).
pub fn subtract(a: f64, b: f64): f64 {
    return a - b;
}

/// Subtracts the second `i64` argument from the first.
pub fn subtractI64(a: i64, b: i64): i64 {
    return a - b;
}

/// Multiplies two `f64` values (`R.multiply`).
pub fn multiply(a: f64, b: f64): f64 {
    return a * b;
}

/// Multiplies two `i64` values.
pub fn multiplyI64(a: i64, b: i64): i64 {
    return a * b;
}

/// Divides the first `f64` argument by the second (`R.divide`).
pub fn divide(a: f64, b: f64): f64 {
    return a / b;
}

/// Integer division of two `i64` values (returns `null` if divisor is 0).
pub fn divideI64(a: i64, b: i64): i64? {
    if (b == 0) return null;
    return @divTrunc(a, b);
}

/// Divides the first parameter by the second and returns the remainder (`R.modulo`).
/// Matches JavaScript `%` remainder semantics (sign follows dividend `a`).
pub fn modulo(a: i64, b: i64): i64? {
    if (b == 0) return null;
    return @rem(a, b);
}

/// Floating-point remainder matching JavaScript `%` semantics.
pub fn moduloF64(a: f64, b: f64): f64 {
    if (b == 0.0 || std.math.isNan(a) || std.math.isNan(b) || std.math.isInf(a)) {
        return std.math.nan(f64);
    }
    return @rem(a, b);
}

/// Mathematical modulo (`R.mathMod`): `((m % p) + p) % p` for `p >= 1`.
/// Returns `null` if `p < 1` (matching Ramda's `NaN` behavior for non-positive modulus).
pub fn mathMod(m: i64, p: i64): i64? {
    if (p < 1) return null;
    const r = @rem(m, p);
    return @rem(r + p, p);
}

/// Floating-point `mathMod`: only valid for integer `m` and positive integer `p >= 1`, else `NaN`.
pub fn mathModF64(m: f64, p: f64): f64 {
    if (std.math.isNan(m) || std.math.isNan(p) || std.math.isInf(m) || std.math.isInf(p)) {
        return std.math.nan(f64);
    }
    if (@floor(m) != m || @floor(p) != p || p < 1.0) {
        return std.math.nan(f64);
    }
    const mi: i64 = @intFromFloat(m);
    const pi: i64 = @intFromFloat(p);
    if (res := mathMod(mi, pi)) {
        return @floatFromInt(res);
    }
    return std.math.nan(f64);
}

/// Negates its `f64` argument (`R.negate`).
pub fn negate(n: f64): f64 {
    return -n;
}

/// Negates its `i64` argument.
pub fn negateI64(n: i64): i64 {
    return -n;
}

/// Increments its `f64` argument by 1 (`R.inc`).
pub fn inc(n: f64): f64 {
    return n + 1.0;
}

/// Increments its `i64` argument by 1.
pub fn incI64(n: i64): i64 {
    return n + 1;
}

/// Decrements its `f64` argument by 1 (`R.dec` — named `decVal` because `dec` is a CP keyword).
pub fn decVal(n: f64): f64 {
    return n - 1.0;
}

/// Decrements its `i64` argument by 1.
pub fn decI64(n: i64): i64 {
    return n - 1;
}

// ============================================================================
// Aggregations: sum, product, mean, median, range
// ============================================================================

/// Adds together all the `f64` elements of a list (`R.sum`).
pub fn sum(list: []const f64): f64 {
    let total: f64 = 0.0;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        total += list[i];
    }
    return total;
}

/// Adds together all the `i64` elements of a list.
pub fn sumI64(list: []const i64): i64 {
    let total: i64 = 0;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        total += list[i];
    }
    return total;
}

/// Multiplies together all the `f64` elements of a list (`R.product`).
pub fn product(list: []const f64): f64 {
    let acc: f64 = 1.0;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        acc *= list[i];
    }
    return acc;
}

/// Multiplies together all the `i64` elements of a list.
pub fn productI64(list: []const i64): i64 {
    let acc: i64 = 1;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        acc *= list[i];
    }
    return acc;
}

/// Returns the arithmetic mean of the given list of `f64` numbers (`R.mean`).
/// Returns `NaN` for an empty list, matching Ramda's `R.mean([])`.
pub fn mean(list: []const f64): f64 {
    if (list.len == 0) return std.math.nan(f64);
    const n: f64 = @floatFromInt(list.len);
    return sum(list) / n;
}

/// Returns the arithmetic mean of an `i64` slice as `f64`, or `null` if empty.
pub fn meanI64(list: []const i64): f64? {
    if (list.len == 0) return null;
    const total: f64 = @floatFromInt(sumI64(list));
    const n: f64 = @floatFromInt(list.len);
    return total / n;
}

fn sortSliceAsc(comptime T: type, slice: []T) {
    if (slice.len <= 1) return;
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j = i;
        while (j > 0 && slice[j - 1] > key) : (j -= 1) {
            slice[j] = slice[j - 1];
        }
        slice[j] = key;
    }
}

/// Returns the median of the given list of `f64` numbers (`R.median`).
/// Returns `NaN` for an empty list, matching Ramda's `R.median([])`.
pub fn median(alloc: std.mem.Allocator, list: []const f64): f64! {
    if (list.len == 0) return std.math.nan(f64);
    let copy = try unsafe { alloc.dupe(f64, list) };
    defer { unsafe { alloc.free(copy); } }
    sortSliceAsc(f64, copy);
    const width: usize = if (copy.len % 2 == 0) 2 else 1;
    const idx: usize = (copy.len - width) / 2;
    if (width == 1) return copy[idx];
    return (copy[idx] + copy[idx + 1]) / 2.0;
}

/// Returns the median of an `i64` slice as `f64`, or `null` if empty.
pub fn medianI64(alloc: std.mem.Allocator, list: []const i64): (f64?)! {
    if (list.len == 0) return null;
    let copy = try unsafe { alloc.dupe(i64, list) };
    defer { unsafe { alloc.free(copy); } }
    sortSliceAsc(i64, copy);
    const mid: usize = copy.len / 2;
    if (copy.len % 2 == 1) {
        return @floatFromInt(copy[mid]);
    }
    const a: f64 = @floatFromInt(copy[mid - 1]);
    const b: f64 = @floatFromInt(copy[mid]);
    return (a + b) / 2.0;
}

/// Returns a list of numbers from `start_val` (inclusive) to `end_val` (exclusive) (`R.range`).
pub fn range(alloc: std.mem.Allocator, start_val: i64, end_val: i64): ([]i64)! {
    if (start_val >= end_val) {
        return unsafe { alloc.alloc(i64, 0) };
    }
    const elem_cnt: usize = @intCast(end_val - start_val);
    let out = try unsafe { alloc.alloc(i64, elem_cnt) };
    let i: usize = 0;
    let cur: i64 = start_val;
    while (i < elem_cnt) : (i += 1) {
        out[i] = cur;
        cur += 1;
    }
    return out;
}

/// Returns a list of numbers from `start_val` (inclusive) to `end_val` (exclusive) with custom `step`.
pub fn rangeStep(alloc: std.mem.Allocator, start_val: i64, end_val: i64, step: i64): ([]i64)! {
    if (step == 0) return unsafe { alloc.alloc(i64, 0) };
    if (step > 0 && start_val >= end_val) return unsafe { alloc.alloc(i64, 0) };
    if (step < 0 && start_val <= end_val) return unsafe { alloc.alloc(i64, 0) };
    let out: std.ArrayList(i64) = .empty;
    let cur = start_val;
    if (step > 0) {
        while (cur < end_val) : (cur += step) {
            try out.append(alloc, cur);
        }
    } else {
        while (cur > end_val) : (cur += step) {
            try out.append(alloc, cur);
        }
    }
    return out.toOwnedSlice(alloc);
}

// ============================================================================
// Curried / Partially Applied Math Function Objects
// ============================================================================

/// Curried adder: `Adder{ lhs: 10 }.call(5) == 15`.
pub struct Adder {
    lhs: f64,

    pub fn call(rhs: f64): f64 {
        return _.lhs + rhs;
    }
}

/// Curried subtractor: `Subtractor{ lhs: 10 }.call(3) == 7`.
pub struct Subtractor {
    lhs: f64,

    pub fn call(rhs: f64): f64 {
        return _.lhs - rhs;
    }
}

/// Curried multiplier: `Multiplier{ lhs: 4 }.call(5) == 20`.
pub struct Multiplier {
    lhs: f64,

    pub fn call(rhs: f64): f64 {
        return _.lhs * rhs;
    }
}

/// Curried divider: `Divider{ lhs: 20 }.call(4) == 5`.
pub struct Divider {
    lhs: f64,

    pub fn call(rhs: f64): f64 {
        return _.lhs / rhs;
    }
}

/// Curried `i64` adder.
pub struct AdderI64 {
    lhs: i64,

    pub fn call(rhs: i64): i64 {
        return _.lhs + rhs;
    }
}

/// Curried `i64` multiplier.
pub struct MultiplierI64 {
    lhs: i64,

    pub fn call(rhs: i64): i64 {
        return _.lhs * rhs;
    }
}

pub fn addWith(lhs: f64): Adder {
    return Adder{ lhs: lhs };
}

pub fn subtractWith(lhs: f64): Subtractor {
    return Subtractor{ lhs: lhs };
}

pub fn multiplyWith(lhs: f64): Multiplier {
    return Multiplier{ lhs: lhs };
}

pub fn divideWith(lhs: f64): Divider {
    return Divider{ lhs: lhs };
}

// ============================================================================
// Dynamic RValue Math Variants
// ============================================================================

fn toNumOrNan(v: RValue): f64 {
    if (n := v.asNumber()) return n;
    return std.math.nan(f64);
}

/// Polymorphic `R.add` on `RValue`. Preserves `Int` when both operands are `Int`.
pub fn addV(a: RValue, b: RValue): RValue {
    if (a.tag == .Int && b.tag == .Int) {
        return RValue.fromInt(a.int_v + b.int_v);
    }
    return RValue.fromFloat(toNumOrNan(a) + toNumOrNan(b));
}

/// Polymorphic `R.subtract` on `RValue`.
pub fn subtractV(a: RValue, b: RValue): RValue {
    if (a.tag == .Int && b.tag == .Int) {
        return RValue.fromInt(a.int_v - b.int_v);
    }
    return RValue.fromFloat(toNumOrNan(a) - toNumOrNan(b));
}

/// Polymorphic `R.multiply` on `RValue`.
pub fn multiplyV(a: RValue, b: RValue): RValue {
    if (a.tag == .Int && b.tag == .Int) {
        return RValue.fromInt(a.int_v * b.int_v);
    }
    return RValue.fromFloat(toNumOrNan(a) * toNumOrNan(b));
}

/// Polymorphic `R.divide` on `RValue`.
pub fn divideV(a: RValue, b: RValue): RValue {
    return RValue.fromFloat(toNumOrNan(a) / toNumOrNan(b));
}

/// Polymorphic `R.modulo` on `RValue`.
pub fn moduloV(a: RValue, b: RValue): RValue {
    if (a.tag == .Int && b.tag == .Int) {
        if (r := modulo(a.int_v, b.int_v)) {
            return RValue.fromInt(r);
        }
        return RValue.fromFloat(std.math.nan(f64));
    }
    return RValue.fromFloat(moduloF64(toNumOrNan(a), toNumOrNan(b)));
}

/// Polymorphic `R.mathMod` on `RValue`.
pub fn mathModV(a: RValue, b: RValue): RValue {
    if (a.tag == .Int && b.tag == .Int) {
        if (r := mathMod(a.int_v, b.int_v)) {
            return RValue.fromInt(r);
        }
        return RValue.fromFloat(std.math.nan(f64));
    }
    return RValue.fromFloat(mathModF64(toNumOrNan(a), toNumOrNan(b)));
}

/// Polymorphic `R.negate` on `RValue`.
pub fn negateV(v: RValue): RValue {
    if (v.tag == .Int) return RValue.fromInt(-v.int_v);
    return RValue.fromFloat(-toNumOrNan(v));
}

/// Polymorphic `R.inc` on `RValue`.
pub fn incV(v: RValue): RValue {
    if (v.tag == .Int) return RValue.fromInt(v.int_v + 1);
    return RValue.fromFloat(toNumOrNan(v) + 1.0);
}

/// Polymorphic `R.dec` on `RValue`.
pub fn decV(v: RValue): RValue {
    if (v.tag == .Int) return RValue.fromInt(v.int_v - 1);
    return RValue.fromFloat(toNumOrNan(v) - 1.0);
}

/// Polymorphic `R.sum` on a slice of `RValue`.
pub fn sumV(list: []const RValue): RValue {
    let all_int = true;
    let total_i: i64 = 0;
    let total_f: f64 = 0.0;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (all_int && list[i].tag == .Int) {
            total_i += list[i].int_v;
        } else {
            if (all_int) {
                total_f = @floatFromInt(total_i);
                all_int = false;
            }
            total_f += toNumOrNan(list[i]);
        }
    }
    if (all_int) return RValue.fromInt(total_i);
    return RValue.fromFloat(total_f);
}

/// Polymorphic `R.product` on a slice of `RValue`.
pub fn productV(list: []const RValue): RValue {
    let all_int = true;
    let acc_i: i64 = 1;
    let acc_f: f64 = 1.0;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (all_int && list[i].tag == .Int) {
            acc_i *= list[i].int_v;
        } else {
            if (all_int) {
                acc_f = @floatFromInt(acc_i);
                all_int = false;
            }
            acc_f *= toNumOrNan(list[i]);
        }
    }
    if (all_int) return RValue.fromInt(acc_i);
    return RValue.fromFloat(acc_f);
}

/// Polymorphic `R.mean` on a slice of `RValue`.
pub fn meanV(list: []const RValue): RValue {
    if (list.len == 0) return RValue.fromFloat(std.math.nan(f64));
    const s = sumV(list);
    const n: f64 = @floatFromInt(list.len);
    return RValue.fromFloat(toNumOrNan(s) / n);
}

/// Polymorphic `R.median` on a slice of `RValue`.
pub fn medianV(alloc: std.mem.Allocator, list: []const RValue): RValue! {
    if (list.len == 0) return RValue.fromFloat(std.math.nan(f64));
    let nums = try unsafe { alloc.alloc(f64, list.len) };
    defer { unsafe { alloc.free(nums); } }
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        nums[i] = toNumOrNan(list[i]);
    }
    const m = try median(alloc, nums);
    return RValue.fromFloat(m);
}

/// Polymorphic `R.range` returning a `RValue.List` of `Int` values.
pub fn rangeV(alloc: std.mem.Allocator, start_val: i64, end_val: i64): RValue! {
    if (start_val >= end_val) return RValue.fromList([]);
    const elem_cnt: usize = @intCast(end_val - start_val);
    let out = try unsafe { alloc.alloc(RValue, elem_cnt) };
    let i: usize = 0;
    let cur = start_val;
    while (i < elem_cnt) : (i += 1) {
        out[i] = RValue.fromInt(cur);
        cur += 1;
    }
    return RValue.fromList(out);
}

/// Computes `sumBy` over a typed slice using an `f64` projection function.
pub fn sumBy(comptime T: type, list: []const T, proj: fn (T) f64): f64 {
    let total: f64 = 0.0;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        total += proj(list[i]);
    }
    return total;
}

/// Computes `productBy` over a typed slice using an `f64` projection function.
pub fn productBy(comptime T: type, list: []const T, proj: fn (T) f64): f64 {
    let acc: f64 = 1.0;
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        acc *= proj(list[i]);
    }
    return acc;
}

/// Computes `meanBy` over a typed slice using an `f64` projection function.
pub fn meanBy(comptime T: type, list: []const T, proj: fn (T) f64): f64 {
    if (list.len == 0) return std.math.nan(f64);
    const n: f64 = @floatFromInt(list.len);
    return sumBy(T, list, proj) / n;
}

/// Checks whether a value is strictly greater than another using `compareValues` (helper for math bounds).
pub fn isFiniteNumber(v: RValue): bool {
    if (v.tag == .Int) return true;
    if (v.tag == .Float) return !std.math.isNan(v.float_v) && !std.math.isInf(v.float_v);
    return false;
}

/// Compares two `RValue` numbers via `compareValues`.
pub fn compareNumV(a: RValue, b: RValue): i32 {
    return compareValues(a, b);
}
