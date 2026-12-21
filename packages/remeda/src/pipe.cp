const std = @import("std");

import { ManagedVec } from "cap:col";

/// Lazy evaluation control result mirroring Remeda's `lazyControl`.
pub struct LazyResult<T> {
    done: bool,
    has_next: bool,
    next: T,
}

pub fn lazySkip(comptime T: type): LazyResult<T> {
    return LazyResult<T>{ done: false, has_next: false, next: undefined };
}

pub fn lazyNext(comptime T: type, val: T): LazyResult<T> {
    return LazyResult<T>{ done: false, has_next: true, next: val };
}

pub fn lazyDone(comptime T: type): LazyResult<T> {
    return LazyResult<T>{ done: true, has_next: false, next: undefined };
}

pub fn lazyDoneWith(comptime T: type, val: T): LazyResult<T> {
    return LazyResult<T>{ done: true, has_next: true, next: val };
}

/// Composes 2 unary functions in data-first pipeline order: `f2(f1(x))`.
pub fn pipe2(comptime A: type, comptime B: type, comptime C: type, x: A, f1: fn (A) B, f2: fn (B) C): C {
    return f2(f1(x));
}

/// Composes 3 unary functions in data-first pipeline order: `f3(f2(f1(x)))`.
pub fn pipe3(comptime A: type, comptime B: type, comptime C: type, comptime D: type, x: A, f1: fn (A) B, f2: fn (B) C, f3: fn (C) D): D {
    return f3(f2(f1(x)));
}

/// Composes 4 unary functions in data-first pipeline order.
pub fn pipe4(
    comptime A: type,
    comptime B: type,
    comptime C: type,
    comptime D: type,
    comptime E: type,
    x: A,
    f1: fn (A) B,
    f2: fn (B) C,
    f3: fn (C) D,
    f4: fn (D) E,
): E {
    return f4(f3(f2(f1(x))));
}

/// Composes 5 unary functions in data-first pipeline order.
pub fn pipe5(
    comptime A: type,
    comptime B: type,
    comptime C: type,
    comptime D: type,
    comptime E: type,
    comptime F: type,
    x: A,
    f1: fn (A) B,
    f2: fn (B) C,
    f3: fn (C) D,
    f4: fn (D) E,
    f5: fn (E) F,
): F {
    return f5(f4(f3(f2(f1(x)))));
}

/// Composes 6 unary functions in data-first pipeline order.
pub fn pipe6(
    comptime A: type,
    comptime B: type,
    comptime C: type,
    comptime D: type,
    comptime E: type,
    comptime F: type,
    comptime G: type,
    x: A,
    f1: fn (A) B,
    f2: fn (B) C,
    f3: fn (C) D,
    f4: fn (D) E,
    f5: fn (E) F,
    f6: fn (F) G,
): G {
    return f6(f5(f4(f3(f2(f1(x))))));
}

/// Conditional case branch for `conditional()`.
pub struct CondCase<T, R> {
    pred: fn (T) bool,
    transform: fn (T) R,
}

/// Evaluates ordered `(pred, transform)` branches and returns the first match, or `default_fn(x)`.
pub fn conditional(
    comptime T: type,
    comptime R: type,
    x: T,
    cases: []const CondCase<T, R>,
    default_fn: fn (T) R,
): R {
    for (c of cases) {
        if (c.pred(x)) return c.transform(x);
    }
    return default_fn(x);
}

/// Lazy single-pass pipeline over `i64` slices supporting filter, map, drop, take, takeWhile, dropWhile, and unique
/// with zero intermediate allocations and early termination once `take(n)` is satisfied.
pub enum LazyOpKind {
    filter_op,
    map_op,
    drop_op,
    take_op,
    take_while_op,
    drop_while_op,
    unique_op,
}

pub struct LazyOpI64 {
    kind: LazyOpKind,
    pred: (fn (i64) bool)? = null,
    mapper: (fn (i64) i64)? = null,
    count: usize = 0,
}

pub struct LazyPipelineI64 {
    alloc: std.mem.Allocator,
    ops: std.ArrayList(LazyOpI64) = .empty,

    pub static fn init(alloc: std.mem.Allocator): LazyPipelineI64 {
        return LazyPipelineI64{ alloc: alloc };
    }

    pub fn filter(*_, pred: fn (i64) bool): !void {
        try _.ops.append(_.alloc, LazyOpI64{ kind: .filter_op, pred: pred });
    }

    pub fn map(*_, mapper: fn (i64) i64): !void {
        try _.ops.append(_.alloc, LazyOpI64{ kind: .map_op, mapper: mapper });
    }

    pub fn drop(*_, n: usize): !void {
        try _.ops.append(_.alloc, LazyOpI64{ kind: .drop_op, count: n });
    }

    pub fn take(*_, n: usize): !void {
        try _.ops.append(_.alloc, LazyOpI64{ kind: .take_op, count: n });
    }

    pub fn takeWhile(*_, pred: fn (i64) bool): !void {
        try _.ops.append(_.alloc, LazyOpI64{ kind: .take_while_op, pred: pred });
    }

    pub fn dropWhile(*_, pred: fn (i64) bool): !void {
        try _.ops.append(_.alloc, LazyOpI64{ kind: .drop_while_op, pred: pred });
    }

    pub fn unique(*_): !void {
        try _.ops.append(_.alloc, LazyOpI64{ kind: .unique_op });
    }

    /// Executes the lazy pipeline in a single fused pass with early termination.
    pub fn run(input: []const i64): ![]i64 {
        const op_count = _.ops.items.len;
        let counters = try unsafe { _.alloc.alloc(usize, op_count) };
        defer { unsafe { _.alloc.free(counters); } }
        let flags = try unsafe { _.alloc.alloc(bool, op_count) };
        defer { unsafe { _.alloc.free(flags); } }
        let i_init: usize = 0;
        while (i_init < op_count) : (i_init += 1) {
            counters[i_init] = 0;
            flags[i_init] = false;
        }

        let unique_seen = ManagedVec<i64>.init(_.alloc);

        let out: std.ArrayList(i64) = .empty;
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
                        if (!p(val)) {
                            keep = false;
                            break;
                        }
                    }
                } else if (op.kind == .map_op) {
                    if (m := op.mapper) {
                        val = m(val);
                    }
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
                    if (counters[op_idx] == op.count) {
                        stop_all = true;
                    }
                } else if (op.kind == .take_while_op) {
                    if (p := op.pred) {
                        if (!p(val)) {
                            keep = false;
                            stop_all = true;
                            break;
                        }
                    }
                } else if (op.kind == .drop_while_op) {
                    if (!flags[op_idx]) {
                        if (p := op.pred) {
                            if (p(val)) {
                                keep = false;
                                break;
                            }
                        }
                        flags[op_idx] = true;
                    }
                } else if (op.kind == .unique_op) {
                    let dup = false;
                    for (s of unique_seen.items) {
                        if (s == val) {
                            dup = true;
                            break;
                        }
                    }
                    if (dup) {
                        keep = false;
                        break;
                    }
                    try unique_seen.push(val);
                }
            }

            if (keep) {
                try out.append(_.alloc, val);
            }
        }

        return out.toOwnedSlice(_.alloc);
    }
}

/// Fused reduce over a lazy `i64` pipeline.
pub fn runPipelineSum(pipe: LazyPipelineI64, input: []const i64): !i64 {
    const items = try pipe.run(input);
    defer { unsafe { pipe.alloc.free(items); } }
    let acc: i64 = 0;
    for (v of items) {
        acc += v;
    }
    return acc;
}
