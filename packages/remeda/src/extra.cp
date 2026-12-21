import { RemedaValue, ValueTag } from "./object.cp";
import { LazyOpKind } from "./pipe.cp";
const std = @import("std");

/// Removes nullish (`null`) elements from an optional slice (Remeda `filter(isNonNullish)`).
pub fn compact(alloc: std.mem.Allocator, comptime T: type, data: []const T?): ![]T {
    let out: std.ArrayList(T) = .empty;
    for (item of data) {
        if (v := item) {
            try out.append(alloc, v);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Recursively flattens arbitrarily nested `RemedaValue` arrays (Remeda `flat(Infinity)`).
fn flattenValueInto(alloc: std.mem.Allocator, out: *std.ArrayList(RemedaValue), v: RemedaValue, depth: usize): !void {
    if (v.tag == .arr_val && depth > 0) {
        for (elem of v.arr_v) {
            try flattenValueInto(alloc, out, elem, depth - 1);
        }
        return;
    }
    try out.append(alloc, v);
}

pub fn flattenDeep(alloc: std.mem.Allocator, items: []const RemedaValue, max_depth: usize): ![]RemedaValue {
    let out: std.ArrayList(RemedaValue) = .empty;
    for (item of items) {
        try flattenValueInto(alloc, &out, item, max_depth);
    }
    return out.toOwnedSlice(alloc);
}

/// Element-wise equality comparison on two slices of primitive/comparable type `T`.
pub fn isShallowEqualSlice(comptime T: type, a: []const T, b: []const T): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (!std.meta.eql(a[i], b[i])) return false;
    }
    return true;
}

pub fn clampUsize(value: usize, min_val: usize, max_val: usize): usize {
    if (value < min_val) return min_val;
    if (value > max_val) return max_val;
    return value;
}

/// Generates an arithmetic progression of `f64` values `[start, end)` with step `step`.
pub fn rangeF64(alloc: std.mem.Allocator, start: f64, end: f64, step: f64): ![]f64 {
    if (step == 0.0) return &.{};
    if (step > 0.0 && end <= start) return &.{};
    if (step < 0.0 && end >= start) return &.{};
    let out: std.ArrayList(f64) = .empty;
    let cur = start;
    if (step > 0.0) {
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

/// Partial application helper for binary functions (Remeda `partialBind`).
pub struct BoundBinary<A, B, R> {
    func: fn (A, B) R,
    first_arg: A,

    pub fn call(second_arg: B): R {
        return _.func(_.first_arg, second_arg);
    }
}

pub fn partialBind(comptime A: type, comptime B: type, comptime R: type, func: fn (A, B) R, first_arg: A): BoundBinary<A, B, R> {
    return BoundBinary<A, B, R>{ func: func, first_arg: first_arg };
}

/// Partial application helper binding the trailing argument (Remeda `partialLastBind`).
pub struct BoundLastBinary<A, B, R> {
    func: fn (A, B) R,
    last_arg: B,

    pub fn call(first_arg: A): R {
        return _.func(first_arg, _.last_arg);
    }
}

pub fn partialLastBind(comptime A: type, comptime B: type, comptime R: type, func: fn (A, B) R, last_arg: B): BoundLastBinary<A, B, R> {
    return BoundLastBinary<A, B, R>{ func: func, last_arg: last_arg };
}

/// Constant value supplier mirroring Remeda's `constant()`.
pub struct ConstantFn<T> {
    val: T,

    pub fn call(): T {
        return _.val;
    }
}

pub fn constant(comptime T: type, val: T): ConstantFn<T> {
    return ConstantFn<T>{ val: val };
}

/// Lazy single-pass pipeline over `f64` slices with early termination.
pub struct LazyOpF64 {
    kind: LazyOpKind,
    pred: (fn (f64) bool)? = null,
    mapper: (fn (f64) f64)? = null,
    count: usize = 0,
}

pub struct LazyPipelineF64 {
    alloc: std.mem.Allocator,
    ops: std.ArrayList(LazyOpF64) = .empty,

    pub static fn init(alloc: std.mem.Allocator): LazyPipelineF64 {
        return LazyPipelineF64{ alloc: alloc };
    }

    pub fn filter(*_, pred: fn (f64) bool): !void {
        try _.ops.append(_.alloc, LazyOpF64{ kind: .filter_op, pred: pred });
    }

    pub fn map(*_, mapper: fn (f64) f64): !void {
        try _.ops.append(_.alloc, LazyOpF64{ kind: .map_op, mapper: mapper });
    }

    pub fn drop(*_, n: usize): !void {
        try _.ops.append(_.alloc, LazyOpF64{ kind: .drop_op, count: n });
    }

    pub fn take(*_, n: usize): !void {
        try _.ops.append(_.alloc, LazyOpF64{ kind: .take_op, count: n });
    }

    pub fn run(input: []const f64): ![]f64 {
        const op_count = _.ops.items.len;
        let counters = try unsafe { _.alloc.alloc(usize, op_count) };
        defer { unsafe { _.alloc.free(counters); } }
        let k: usize = 0;
        while (k < op_count) : (k += 1) {
            counters[k] = 0;
        }
        let out: std.ArrayList(f64) = .empty;
        let stop_all = false;
        for (raw_item of input) {
            if (stop_all) break;
            let val = raw_item;
            let keep = true;
            let op_idx: usize = 0;
            while (op_idx < op_count) : (op_idx += 1) {
                const op = _.ops.items[op_idx];
                if (op.kind == .filter_op) {
                    if (p := op.pred) {
                        if (!p(val)) { keep = false; break; }
                    }
                } else if (op.kind == .map_op) {
                    if (m := op.mapper) { val = m(val); }
                } else if (op.kind == .drop_op) {
                    if (counters[op_idx] < op.count) {
                        counters[op_idx] += 1;
                        keep = false;
                        break;
                    }
                } else if (op.kind == .take_op) {
                    if (counters[op_idx] >= op.count) {
                        keep = false;
                        stop_all = true;
                        break;
                    }
                    counters[op_idx] += 1;
                    if (counters[op_idx] == op.count) stop_all = true;
                }
            }
            if (keep) try out.append(_.alloc, val);
        }
        return out.toOwnedSlice(_.alloc);
    }
}
