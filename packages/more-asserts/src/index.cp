// Source: crates.io/more-asserts@0.3.1 (https://github.com/thomcc/rust-more-asserts, Unlicense OR MIT OR Apache-2.0 OR CC0-1.0) | Upstream LOC: 452 -> CP LOC: 377 (83.4%)
// Rich comparison, range, float-tolerance, slice, and debug assertions with structured diagnostics.

const std = @import("std");
import * as inner_mod from "./inner.cp";

pub const AssertOp = inner_mod.AssertOp;
pub const isDebugBuild = inner_mod.isDebugBuild;
pub const failComparison = inner_mod.failComparison;
pub const failUnreachable = inner_mod.failUnreachable;

/// Assert that `left > right`, panicking with a diagnostic message otherwise.
pub fn assertGt(comptime T: type, left: T, right: T) {
    if (!(left > right)) failComparison(T, AssertOp.Gt, left, right, null);
}

/// Assert that `left > right` with a custom diagnostic message.
pub fn assertGtMsg(comptime T: type, left: T, right: T, msg: []const u8) {
    if (!(left > right)) failComparison(T, AssertOp.Gt, left, right, msg);
}

/// Assert that `left >= right`, panicking with a diagnostic message otherwise.
pub fn assertGe(comptime T: type, left: T, right: T) {
    if (!(left >= right)) failComparison(T, AssertOp.Ge, left, right, null);
}

/// Assert that `left >= right` with a custom diagnostic message.
pub fn assertGeMsg(comptime T: type, left: T, right: T, msg: []const u8) {
    if (!(left >= right)) failComparison(T, AssertOp.Ge, left, right, msg);
}

/// Assert that `left < right`, panicking with a diagnostic message otherwise.
pub fn assertLt(comptime T: type, left: T, right: T) {
    if (!(left < right)) failComparison(T, AssertOp.Lt, left, right, null);
}

/// Assert that `left < right` with a custom diagnostic message.
pub fn assertLtMsg(comptime T: type, left: T, right: T, msg: []const u8) {
    if (!(left < right)) failComparison(T, AssertOp.Lt, left, right, msg);
}

/// Assert that `left <= right`, panicking with a diagnostic message otherwise.
pub fn assertLe(comptime T: type, left: T, right: T) {
    if (!(left <= right)) failComparison(T, AssertOp.Le, left, right, null);
}

/// Assert that `left <= right` with a custom diagnostic message.
pub fn assertLeMsg(comptime T: type, left: T, right: T, msg: []const u8) {
    if (!(left <= right)) failComparison(T, AssertOp.Le, left, right, msg);
}

/// Debug-only assertion that `left > right`.
pub fn debugAssertGt(comptime T: type, left: T, right: T) {
    if (isDebugBuild()) assertGt(T, left, right);
}

/// Debug-only assertion that `left >= right`.
pub fn debugAssertGe(comptime T: type, left: T, right: T) {
    if (isDebugBuild()) assertGe(T, left, right);
}

/// Debug-only assertion that `left < right`.
pub fn debugAssertLt(comptime T: type, left: T, right: T) {
    if (isDebugBuild()) assertLt(T, left, right);
}

/// Debug-only assertion that `left <= right`.
pub fn debugAssertLe(comptime T: type, left: T, right: T) {
    if (isDebugBuild()) assertLe(T, left, right);
}

/// Debug-only assertion marking unreachable code.
pub fn debugAssertUnreachable(msg: ([]const u8)?) {
    if (isDebugBuild()) failUnreachable(msg);
}

/// Non-panicking error-returning check that `left > right`.
pub fn expectGt(comptime T: type, left: T, right: T): !void {
    if (!(left > right)) return error.AssertionFailedGt;
}

/// Non-panicking error-returning check that `left >= right`.
pub fn expectGe(comptime T: type, left: T, right: T): !void {
    if (!(left >= right)) return error.AssertionFailedGe;
}

/// Non-panicking error-returning check that `left < right`.
pub fn expectLt(comptime T: type, left: T, right: T): !void {
    if (!(left < right)) return error.AssertionFailedLt;
}

/// Non-panicking error-returning check that `left <= right`.
pub fn expectLe(comptime T: type, left: T, right: T): !void {
    if (!(left <= right)) return error.AssertionFailedLe;
}

/// Non-panicking error-returning check that `low <= value && value <= high`.
pub fn expectInRangeInclusive(comptime T: type, value: T, low: T, high: T): !void {
    if (value < low || value > high) return error.AssertionFailedInRange;
}

/// Non-panicking error-returning check that `low <= value && value < high`.
pub fn expectInRangeExclusive(comptime T: type, value: T, low: T, high: T): !void {
    if (value < low || value >= high) return error.AssertionFailedInRange;
}

/// Assert that `low <= value && value <= high`.
pub fn assertInRangeInclusive(comptime T: type, value: T, low: T, high: T) {
    if (value < low) failComparison(T, AssertOp.Ge, value, low, "value below inclusive lower bound");
    if (value > high) failComparison(T, AssertOp.Le, value, high, "value above inclusive upper bound");
}

/// Assert that `low <= value && value < high`.
pub fn assertInRangeExclusive(comptime T: type, value: T, low: T, high: T) {
    if (value < low) failComparison(T, AssertOp.Ge, value, low, "value below exclusive lower bound");
    if (value >= high) failComparison(T, AssertOp.Lt, value, high, "value not below exclusive upper bound");
}

/// Check that two `f64` values are within `epsilon` absolute tolerance (NaN fails).
pub fn expectNearF64(left: f64, right: f64, epsilon: f64): !void {
    if (std.math.isNan(left) || std.math.isNan(right) || std.math.isNan(epsilon)) {
        return error.AssertionFailedNear;
    }
    if (@abs(left - right) > epsilon) return error.AssertionFailedNear;
}

/// Check that two `f32` values are within `epsilon` absolute tolerance (NaN fails).
pub fn expectNearF32(left: f32, right: f32, epsilon: f32): !void {
    if (std.math.isNan(left) || std.math.isNan(right) || std.math.isNan(epsilon)) {
        return error.AssertionFailedNear;
    }
    if (@abs(left - right) > epsilon) return error.AssertionFailedNear;
}

/// Assert that two `f64` values are within `epsilon` tolerance.
pub fn assertNearF64(left: f64, right: f64, epsilon: f64) {
    if (std.math.isNan(left) || std.math.isNan(right) || @abs(left - right) > epsilon) {
        failComparison(f64, AssertOp.Near, left, right, "float difference exceeds epsilon");
    }
}

/// Assert that two `f32` values are within `epsilon` tolerance.
pub fn assertNearF32(left: f32, right: f32, epsilon: f32) {
    if (std.math.isNan(left) || std.math.isNan(right) || @abs(left - right) > epsilon) {
        failComparison(f32, AssertOp.Near, left, right, "float difference exceeds epsilon");
    }
}

/// Lexicographical comparison check `left > right` for byte slices.
pub fn expectStrGt(left: []const u8, right: []const u8): !void {
    if (std.mem.order(u8, left, right) != .gt) return error.AssertionFailedGt;
}

/// Lexicographical comparison check `left >= right` for byte slices.
pub fn expectStrGe(left: []const u8, right: []const u8): !void {
    const ord = std.mem.order(u8, left, right);
    if (ord != .gt && ord != .eq) return error.AssertionFailedGe;
}

/// Lexicographical comparison check `left < right` for byte slices.
pub fn expectStrLt(left: []const u8, right: []const u8): !void {
    if (std.mem.order(u8, left, right) != .lt) return error.AssertionFailedLt;
}

/// Lexicographical comparison check `left <= right` for byte slices.
pub fn expectStrLe(left: []const u8, right: []const u8): !void {
    const ord = std.mem.order(u8, left, right);
    if (ord != .lt && ord != .eq) return error.AssertionFailedLe;
}

/// Check that `haystack` contains `needle`.
pub fn expectContains(haystack: []const u8, needle: []const u8): !void {
    if (std.mem.indexOf(u8, haystack, needle) == null) return error.AssertionFailedContains;
}

/// Check that `haystack` starts with `prefix`.
pub fn expectStartsWith(haystack: []const u8, prefix: []const u8): !void {
    if (!std.mem.startsWith(u8, haystack, prefix)) return error.AssertionFailedStartsWith;
}

/// Check that `haystack` ends with `suffix`.
pub fn expectEndsWith(haystack: []const u8, suffix: []const u8): !void {
    if (!std.mem.endsWith(u8, haystack, suffix)) return error.AssertionFailedEndsWith;
}

/// Check that a slice is strictly sorted in ascending order.
pub fn expectStrictlySorted(comptime T: type, items: []const T): !void {
    if (items.len < 2) return;
    for (i of 1..items.len) {
        if (!(items[i - 1] < items[i])) return error.AssertionFailedOrder;
    }
}

/// Check that a slice is monotonically non-decreasing.
pub fn expectSorted(comptime T: type, items: []const T): !void {
    if (items.len < 2) return;
    for (i of 1..items.len) {
        if (!(items[i - 1] <= items[i])) return error.AssertionFailedOrder;
    }
}

/// Check that `slice.len > min_len`.
pub fn expectLenGt(comptime T: type, items: []const T, min_len: usize): !void {
    if (!(items.len > min_len)) return error.AssertionFailedGt;
}

/// Check that `slice.len >= min_len`.
pub fn expectLenGe(comptime T: type, items: []const T, min_len: usize): !void {
    if (!(items.len >= min_len)) return error.AssertionFailedGe;
}

/// Check that `slice.len < max_len`.
pub fn expectLenLt(comptime T: type, items: []const T, max_len: usize): !void {
    if (!(items.len < max_len)) return error.AssertionFailedLt;
}

/// Check that `slice.len <= max_len`.
pub fn expectLenLe(comptime T: type, items: []const T, max_len: usize): !void {
    if (!(items.len <= max_len)) return error.AssertionFailedLe;
}

/// Check that `left` and `right` slices have identical length and all pairs satisfy `left[i] > right[i]`.
pub fn expectAllGt(comptime T: type, left: []const T, right: []const T): !void {
    if (left.len != right.len) return error.AssertionFailedLength;
    for (i of 0..left.len) {
        if (!(left[i] > right[i])) return error.AssertionFailedGt;
    }
}

/// Check that `left` and `right` slices have identical length and all pairs satisfy `left[i] >= right[i]`.
pub fn expectAllGe(comptime T: type, left: []const T, right: []const T): !void {
    if (left.len != right.len) return error.AssertionFailedLength;
    for (i of 0..left.len) {
        if (!(left[i] >= right[i])) return error.AssertionFailedGe;
    }
}

/// Check that `left` and `right` slices have identical length and all pairs satisfy `left[i] < right[i]`.
pub fn expectAllLt(comptime T: type, left: []const T, right: []const T): !void {
    if (left.len != right.len) return error.AssertionFailedLength;
    for (i of 0..left.len) {
        if (!(left[i] < right[i])) return error.AssertionFailedLt;
    }
}

/// Check that `left` and `right` slices have identical length and all pairs satisfy `left[i] <= right[i]`.
pub fn expectAllLe(comptime T: type, left: []const T, right: []const T): !void {
    if (left.len != right.len) return error.AssertionFailedLength;
    for (i of 0..left.len) {
        if (!(left[i] <= right[i])) return error.AssertionFailedLe;
    }
}

/// Assert that `left` and `right` are equal using `==`.
pub fn assertEq(comptime T: type, left: T, right: T) {
    if (left != right) failComparison(T, AssertOp.Eq, left, right, null);
}

/// Assert that `left` and `right` are not equal using `!=`.
pub fn assertNe(comptime T: type, left: T, right: T) {
    if (left == right) failComparison(T, AssertOp.Ne, left, right, null);
}

/// Check that `value` is finite (neither NaN nor +/-Inf).
pub fn expectFiniteF64(value: f64): !void {
    if (!std.math.isFinite(value)) return error.AssertionFailedFinite;
}

/// Check that `value` is finite (neither NaN nor +/-Inf).
pub fn expectFiniteF32(value: f32): !void {
    if (!std.math.isFinite(value)) return error.AssertionFailedFinite;
}

/// Check that `a` and `b` have the same relative ordering as `expected`.
pub fn expectOrder(comptime T: type, left: T, right: T, expected: std.math.Order): !void {
    if (std.math.order(left, right) != expected) return error.AssertionFailedOrder;
}

/// Check that all elements in `items` lie within `[low, high]`.
pub fn expectAllInRange(comptime T: type, items: []const T, low: T, high: T): !void {
    for (v of items) {
        if (v < low || v > high) return error.AssertionFailedInRange;
    }
}

/// Check that `value` is strictly positive (`> 0`).
pub fn expectPositive(comptime T: type, value: T): !void {
    if (!(value > 0)) return error.AssertionFailedGt;
}

/// Check that `value` is non-negative (`>= 0`).
pub fn expectNonNegative(comptime T: type, value: T): !void {
    if (!(value >= 0)) return error.AssertionFailedGe;
}
