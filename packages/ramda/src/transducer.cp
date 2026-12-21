// Ramda 0.32.0 — Transducers Module
// Covers: transduce, into, intoList, intoStr, intoObj, reduced, isReduced, unreduced,
// and composable zero-intermediate-allocation transducer stages:
// mapXf, filterXf, rejectXf, takeXf, takeWhileXf, dropXf, dropWhileXf,
// dropRepeatsXf, dropRepeatsWithXf, catXf, mapcatXf, apertureXf, splitEveryXf.

import {
    RValue,
    ObjEntry,
    equals,
    isReduced,
    unreduced,
} from "./value.cp";
import { strEq } from "cap:ascii";
const std = @import("std");

// ============================================================================
// Transducer Stage Specification (Composable Single-Pass Pipeline)
// ============================================================================

pub enum XfKind {
    Map,
    Filter,
    Reject,
    Take,
    TakeWhile,
    Drop,
    DropWhile,
    DropRepeats,
    DropRepeatsWith,
    Cat,
    MapCat,
}

/// A single stateless or stateful transducer stage operating on `RValue` streams.
pub struct TransducerOp {
    kind: XfKind,
    map_fn: (fn (RValue) RValue)? = null,
    pred_fn: (fn (RValue) bool)? = null,
    eq_fn: (fn (RValue, RValue) bool)? = null,
    count_limit: usize = 0,
}

/// Creates a `map` transducer stage (`R.map` in transducer position).
pub fn mapXf(func: fn (RValue) RValue): TransducerOp {
    return TransducerOp{ kind: .Map, map_fn: func };
}

/// Creates a `filter` transducer stage (`R.filter` in transducer position).
pub fn filterXf(pred: fn (RValue) bool): TransducerOp {
    return TransducerOp{ kind: .Filter, pred_fn: pred };
}

/// Creates a `reject` transducer stage (`R.reject` in transducer position).
pub fn rejectXf(pred: fn (RValue) bool): TransducerOp {
    return TransducerOp{ kind: .Reject, pred_fn: pred };
}

/// Creates a `take(n)` transducer stage with early termination (`R.take` in transducer position).
pub fn takeXf(n: usize): TransducerOp {
    return TransducerOp{ kind: .Take, count_limit: n };
}

/// Creates a `takeWhile(pred)` transducer stage with early termination (`R.takeWhile`).
pub fn takeWhileXf(pred: fn (RValue) bool): TransducerOp {
    return TransducerOp{ kind: .TakeWhile, pred_fn: pred };
}

/// Creates a `drop(n)` transducer stage (`R.drop`).
pub fn dropXf(n: usize): TransducerOp {
    return TransducerOp{ kind: .Drop, count_limit: n };
}

/// Creates a `dropWhile(pred)` transducer stage (`R.dropWhile`).
pub fn dropWhileXf(pred: fn (RValue) bool): TransducerOp {
    return TransducerOp{ kind: .DropWhile, pred_fn: pred };
}

/// Creates a `dropRepeats` transducer stage using deep `equals` (`R.dropRepeats`).
pub fn dropRepeatsXf(): TransducerOp {
    return TransducerOp{ kind: .DropRepeats };
}

/// Creates a `dropRepeatsWith(eq_fn)` transducer stage (`R.dropRepeatsWith`).
pub fn dropRepeatsWithXf(eq_fn: fn (RValue, RValue) bool): TransducerOp {
    return TransducerOp{ kind: .DropRepeatsWith, eq_fn: eq_fn };
}

/// Creates a flattening (`unnest` / `cat`) transducer stage that expands `RValue.List` elements.
pub fn catXf(): TransducerOp {
    return TransducerOp{ kind: .Cat };
}

/// Creates a `chain` (`flatMap` / `mapcat`) transducer stage: maps each item to a list and expands it.
pub fn mapcatXf(func: fn (RValue) RValue): TransducerOp {
    return TransducerOp{ kind: .MapCat, map_fn: func };
}

// ============================================================================
// Runtime State for Stateful Transducer Stages
// ============================================================================

struct StageState {
    seen_count: usize = 0,
    dropping: bool = true,
    has_prev: bool = false,
    prev_val: RValue = RValue.nil(),
    stopped: bool = false,
}

fn StepOut(comptime Acc: type): type {
    return struct {
        acc: Acc,
        halted: bool,
    };
}

/// Generic step execution engine: pushes a single item through `ops[stage_idx..]`
/// into a custom reducer `(acc, item) -> acc`, respecting early termination (`R.reduced` / `take` / `takeWhile`).
fn pushThroughStage(
    comptime Acc: type,
    ops: []const TransducerOp,
    states: *[]StageState,
    stage_idx: usize,
    item: RValue,
    reducer: fn (Acc, RValue) Acc,
    cur_acc: Acc,
    cur_halted: bool,
): StepOut(Acc) {
    const OutT = StepOut(Acc);
    if (cur_halted) return OutT{ acc: cur_acc, halted: true };
    if (stage_idx >= ops.len) {
        return OutT{ acc: reducer(cur_acc, item), halted: false };
    }
    const op = ops[stage_idx];
    switch (op.kind) {
        .Map => {
            if (f := op.map_fn) {
                return pushThroughStage(Acc, ops, states, stage_idx + 1, f(item), reducer, cur_acc, cur_halted);
            }
            return OutT{ acc: cur_acc, halted: cur_halted };
        },
        .Filter => {
            if (p := op.pred_fn) {
                if (p(item)) {
                    return pushThroughStage(Acc, ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
                }
            }
            return OutT{ acc: cur_acc, halted: cur_halted };
        },
        .Reject => {
            if (p := op.pred_fn) {
                if (!p(item)) {
                    return pushThroughStage(Acc, ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
                }
            }
            return OutT{ acc: cur_acc, halted: cur_halted };
        },
        .Take => {
            if (op.count_limit == 0 || states[stage_idx].seen_count >= op.count_limit) {
                return OutT{ acc: cur_acc, halted: true };
            }
            states[stage_idx].seen_count += 1;
            let res = pushThroughStage(Acc, ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
            if (states[stage_idx].seen_count >= op.count_limit) {
                res.halted = true;
            }
            return res;
        },
        .TakeWhile => {
            if (p := op.pred_fn) {
                if (!p(item)) {
                    return OutT{ acc: cur_acc, halted: true };
                }
                return pushThroughStage(Acc, ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
            }
            return OutT{ acc: cur_acc, halted: cur_halted };
        },
        .Drop => {
            if (states[stage_idx].seen_count < op.count_limit) {
                states[stage_idx].seen_count += 1;
                return OutT{ acc: cur_acc, halted: cur_halted };
            }
            return pushThroughStage(Acc, ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
        },
        .DropWhile => {
            if (states[stage_idx].dropping) {
                if (p := op.pred_fn) {
                    if (p(item)) return OutT{ acc: cur_acc, halted: cur_halted };
                }
                states[stage_idx].dropping = false;
            }
            return pushThroughStage(Acc, ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
        },
        .DropRepeats => {
            if (states[stage_idx].has_prev && equals(states[stage_idx].prev_val, item)) {
                return OutT{ acc: cur_acc, halted: cur_halted };
            }
            states[stage_idx].has_prev = true;
            states[stage_idx].prev_val = item;
            return pushThroughStage(Acc, ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
        },
        .DropRepeatsWith => {
            if (states[stage_idx].has_prev) {
                if (eq := op.eq_fn) {
                    if (eq(states[stage_idx].prev_val, item)) return OutT{ acc: cur_acc, halted: cur_halted };
                }
            }
            states[stage_idx].has_prev = true;
            states[stage_idx].prev_val = item;
            return pushThroughStage(Acc, ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
        },
        .Cat => {
            if (item.tag == .List) {
                let acc = cur_acc;
                let halted = cur_halted;
                let i: usize = 0;
                while (i < item.list_v.len && !halted) : (i += 1) {
                    const r = pushThroughStage(Acc, ops, states, stage_idx + 1, item.list_v[i], reducer, acc, halted);
                    acc = r.acc;
                    halted = r.halted;
                }
                return OutT{ acc: acc, halted: halted };
            }
            return pushThroughStage(Acc, ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
        },
        .MapCat => {
            if (f := op.map_fn) {
                const mapped = f(item);
                if (mapped.tag == .List) {
                    let acc = cur_acc;
                    let halted = cur_halted;
                    let i: usize = 0;
                    while (i < mapped.list_v.len && !halted) : (i += 1) {
                        const r = pushThroughStage(Acc, ops, states, stage_idx + 1, mapped.list_v[i], reducer, acc, halted);
                        acc = r.acc;
                        halted = r.halted;
                    }
                    return OutT{ acc: acc, halted: halted };
                }
                return pushThroughStage(Acc, ops, states, stage_idx + 1, mapped, reducer, cur_acc, cur_halted);
            }
            return OutT{ acc: cur_acc, halted: cur_halted };
        },
    }
}

// ============================================================================
// Public Transduce & Into APIs (R.transduce, R.into)
// ============================================================================

/// Initializes a transducer pipeline `ops` with iterator function `reducer`, initial accumulator
/// `init_acc`, and input `list`, running in a single pass with zero intermediate arrays (`R.transduce`).
pub fn transduce(
    comptime Acc: type,
    alloc: std.mem.Allocator,
    ops: []const TransducerOp,
    reducer: fn (Acc, RValue) Acc,
    init_acc: Acc,
    list: []const RValue,
): Acc! {
    let states = try unsafe { alloc.alloc(StageState, ops.len) };
    defer { unsafe { alloc.free(states); } }
    let s: usize = 0;
    while (s < ops.len) : (s += 1) {
        states[s] = StageState{};
    }
    let acc = init_acc;
    let halted = false;
    let i: usize = 0;
    while (i < list.len && !halted) : (i += 1) {
        const step = pushThroughStage(Acc, ops, states, 0, list[i], reducer, acc, halted);
        acc = step.acc;
        halted = step.halted;
    }
    return acc;
}

struct StepOutV {
    acc: RValue,
    halted: bool,
}

/// `RValue`-accumulating `R.transduce` that also honors `R.reduced` early termination from `reducer`.
pub fn transduceV(
    alloc: std.mem.Allocator,
    ops: []const TransducerOp,
    reducer: fn (RValue, RValue) RValue,
    init_acc: RValue,
    list: []const RValue,
): RValue! {
    let states = try unsafe { alloc.alloc(StageState, ops.len) };
    defer { unsafe { alloc.free(states); } }
    let s: usize = 0;
    while (s < ops.len) : (s += 1) {
        states[s] = StageState{};
    }
    let acc = init_acc;
    let halted = false;
    let i: usize = 0;
    while (i < list.len && !halted) : (i += 1) {
        const step = pushThroughStageV(ops, states, 0, list[i], reducer, acc, halted);
        acc = step.acc;
        halted = step.halted;
    }
    return unreduced(acc);
}

fn pushThroughStageV(
    ops: []const TransducerOp,
    states: *[]StageState,
    stage_idx: usize,
    item: RValue,
    reducer: fn (RValue, RValue) RValue,
    cur_acc: RValue,
    cur_halted: bool,
): StepOutV {
    if (cur_halted) return StepOutV{ acc: cur_acc, halted: true };
    if (stage_idx >= ops.len) {
        const next_acc = reducer(cur_acc, item);
        if (isReduced(next_acc)) {
            return StepOutV{ acc: unreduced(next_acc), halted: true };
        }
        return StepOutV{ acc: next_acc, halted: false };
    }
    const op = ops[stage_idx];
    switch (op.kind) {
        .Map => {
            if (f := op.map_fn) {
                return pushThroughStageV(ops, states, stage_idx + 1, f(item), reducer, cur_acc, cur_halted);
            }
            return StepOutV{ acc: cur_acc, halted: cur_halted };
        },
        .Filter => {
            if (p := op.pred_fn) {
                if (p(item)) return pushThroughStageV(ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
            }
            return StepOutV{ acc: cur_acc, halted: cur_halted };
        },
        .Reject => {
            if (p := op.pred_fn) {
                if (!p(item)) return pushThroughStageV(ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
            }
            return StepOutV{ acc: cur_acc, halted: cur_halted };
        },
        .Take => {
            if (op.count_limit == 0 || states[stage_idx].seen_count >= op.count_limit) {
                return StepOutV{ acc: cur_acc, halted: true };
            }
            states[stage_idx].seen_count += 1;
            let res = pushThroughStageV(ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
            if (states[stage_idx].seen_count >= op.count_limit) res.halted = true;
            return res;
        },
        .TakeWhile => {
            if (p := op.pred_fn) {
                if (!p(item)) return StepOutV{ acc: cur_acc, halted: true };
                return pushThroughStageV(ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
            }
            return StepOutV{ acc: cur_acc, halted: cur_halted };
        },
        .Drop => {
            if (states[stage_idx].seen_count < op.count_limit) {
                states[stage_idx].seen_count += 1;
                return StepOutV{ acc: cur_acc, halted: cur_halted };
            }
            return pushThroughStageV(ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
        },
        .DropWhile => {
            if (states[stage_idx].dropping) {
                if (p := op.pred_fn) {
                    if (p(item)) return StepOutV{ acc: cur_acc, halted: cur_halted };
                }
                states[stage_idx].dropping = false;
            }
            return pushThroughStageV(ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
        },
        .DropRepeats => {
            if (states[stage_idx].has_prev && equals(states[stage_idx].prev_val, item)) {
                return StepOutV{ acc: cur_acc, halted: cur_halted };
            }
            states[stage_idx].has_prev = true;
            states[stage_idx].prev_val = item;
            return pushThroughStageV(ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
        },
        .DropRepeatsWith => {
            if (states[stage_idx].has_prev) {
                if (eq := op.eq_fn) {
                    if (eq(states[stage_idx].prev_val, item)) return StepOutV{ acc: cur_acc, halted: cur_halted };
                }
            }
            states[stage_idx].has_prev = true;
            states[stage_idx].prev_val = item;
            return pushThroughStageV(ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
        },
        .Cat => {
            if (item.tag == .List) {
                let acc = cur_acc;
                let halted = cur_halted;
                let i: usize = 0;
                while (i < item.list_v.len && !halted) : (i += 1) {
                    const r = pushThroughStageV(ops, states, stage_idx + 1, item.list_v[i], reducer, acc, halted);
                    acc = r.acc;
                    halted = r.halted;
                }
                return StepOutV{ acc: acc, halted: halted };
            }
            return pushThroughStageV(ops, states, stage_idx + 1, item, reducer, cur_acc, cur_halted);
        },
        .MapCat => {
            if (f := op.map_fn) {
                const mapped = f(item);
                if (mapped.tag == .List) {
                    let acc = cur_acc;
                    let halted = cur_halted;
                    let i: usize = 0;
                    while (i < mapped.list_v.len && !halted) : (i += 1) {
                        const r = pushThroughStageV(ops, states, stage_idx + 1, mapped.list_v[i], reducer, acc, halted);
                        acc = r.acc;
                        halted = r.halted;
                    }
                    return StepOutV{ acc: acc, halted: halted };
                }
                return pushThroughStageV(ops, states, stage_idx + 1, mapped, reducer, cur_acc, cur_halted);
            }
            return StepOutV{ acc: cur_acc, halted: cur_halted };
        },
    }
}

struct ListCollector {
    alloc: std.mem.Allocator,
    items: std.ArrayList(RValue) = .empty,
}

fn collectListItem(c: ListCollector, item: RValue): ListCollector {
    let next = ListCollector{ alloc: c.alloc, items: c.items };
    next.items.append(next.alloc, item) catch {};
    return next;
}

/// Transforms `list` through transducer pipeline `ops` and collects into a new `[]RValue` (`R.into([], xf, list)`).
pub fn intoList(alloc: std.mem.Allocator, ops: []const TransducerOp, list: []const RValue): ([]RValue)! {
    let collector = try transduce(ListCollector, alloc, ops, collectListItem, ListCollector{ alloc: alloc }, list);
    return collector.items.toOwnedSlice(alloc);
}

struct StrCollector {
    alloc: std.mem.Allocator,
    buf: std.ArrayList(u8) = .empty,
}

fn collectStrItem(c: StrCollector, item: RValue): StrCollector {
    let next = StrCollector{ alloc: c.alloc, buf: c.buf };
    if (item.tag == .Str) {
        next.buf.appendSlice(next.alloc, item.str_v) catch {};
    }
    return next;
}

/// Transforms `list` through transducer pipeline `ops` and concatenates string results (`R.into("", xf, list)`).
pub fn intoStr(alloc: std.mem.Allocator, ops: []const TransducerOp, list: []const RValue): ([]u8)! {
    let collector = try transduce(StrCollector, alloc, ops, collectStrItem, StrCollector{ alloc: alloc }, list);
    return collector.buf.toOwnedSlice(alloc);
}

struct ObjCollector {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(ObjEntry) = .empty,
}

fn collectObjItem(c: ObjCollector, item: RValue): ObjCollector {
    let next = ObjCollector{ alloc: c.alloc, entries: c.entries };
    if (item.tag == .List && item.list_v.len >= 2 && item.list_v[0].tag == .Str) {
        const k = item.list_v[0].str_v;
        const v = item.list_v[1];
        let updated = false;
        let i: usize = 0;
        while (i < next.entries.items.len) : (i += 1) {
            if (strEq(next.entries.items[i].key, k)) {
                next.entries.items[i].value = v;
                updated = true;
                break;
            }
        }
        if (!updated) {
            next.entries.append(next.alloc, ObjEntry{ key: k, value: v }) catch {};
        }
    } else if (item.tag == .Obj) {
        let i: usize = 0;
        while (i < item.obj_v.len) : (i += 1) {
            const e = item.obj_v[i];
            let updated = false;
            let j: usize = 0;
            while (j < next.entries.items.len) : (j += 1) {
                if (strEq(next.entries.items[j].key, e.key)) {
                    next.entries.items[j].value = e.value;
                    updated = true;
                    break;
                }
            }
            if (!updated) {
                next.entries.append(next.alloc, e) catch {};
            }
        }
    }
    return next;
}

/// Transforms `list` through transducer pipeline `ops` and merges `[key, val]` pairs or objects into an `RValue.Obj` (`R.into({}, xf, list)`).
pub fn intoObj(alloc: std.mem.Allocator, ops: []const TransducerOp, list: []const RValue): RValue! {
    let collector = try transduce(ObjCollector, alloc, ops, collectObjItem, ObjCollector{ alloc: alloc }, list);
    return RValue.fromObj(try collector.entries.toOwnedSlice(alloc));
}

/// Polymorphic `R.into`: dispatches on `accumulator`'s tag (`List`, `Str`, or `Obj`),
/// prepending any existing items in `accumulator` before appending transduced items.
pub fn into(alloc: std.mem.Allocator, accumulator: RValue, ops: []const TransducerOp, list: []const RValue): RValue! {
    switch (accumulator.tag) {
        .List => {
            const added = try intoList(alloc, ops, list);
            defer { unsafe { alloc.free(added); } }
            let out = try unsafe { alloc.alloc(RValue, accumulator.list_v.len + added.len) };
            let i: usize = 0;
            while (i < accumulator.list_v.len) : (i += 1) {
                out[i] = accumulator.list_v[i];
            }
            let j: usize = 0;
            while (j < added.len) : (j += 1) {
                out[accumulator.list_v.len + j] = added[j];
            }
            return RValue.fromList(out);
        },
        .Str => {
            const added = try intoStr(alloc, ops, list);
            defer { unsafe { alloc.free(added); } }
            let out = try unsafe { alloc.alloc(u8, accumulator.str_v.len + added.len) };
            std.mem.copyForwards(u8, out[0..accumulator.str_v.len], accumulator.str_v);
            std.mem.copyForwards(u8, out[accumulator.str_v.len..], added);
            return RValue.fromStr(out);
        },
        .Obj => {
            let init_col = ObjCollector{ alloc: alloc };
            let i: usize = 0;
            while (i < accumulator.obj_v.len) : (i += 1) {
                try init_col.entries.append(alloc, accumulator.obj_v[i]);
            }
            let collector = try transduce(ObjCollector, alloc, ops, collectObjItem, init_col, list);
            return RValue.fromObj(try collector.entries.toOwnedSlice(alloc));
        },
        else => return accumulator,
    }
}

/// Composes two slices of `TransducerOp` into a single combined pipeline (`R.compose` for transducers).
pub fn composeXf(alloc: std.mem.Allocator, first: []const TransducerOp, second: []const TransducerOp): ([]TransducerOp)! {
    let out = try unsafe { alloc.alloc(TransducerOp, first.len + second.len) };
    let i: usize = 0;
    while (i < first.len) : (i += 1) {
        out[i] = first[i];
    }
    let j: usize = 0;
    while (j < second.len) : (j += 1) {
        out[first.len + j] = second[j];
    }
    return out;
}
