// Ramda 0.32.0 — Logic Module
// Covers: T, F, andOp, orOp, not, xor, both, either, complement, allPass, anyPass,
// cond, ifElse, when, unless, until, defaultTo, isEmpty, isNotEmpty,
// pathSatisfies, propSatisfies, plus typed & RValue predicate combinators.

import { RValue, PathSegment, ObjEntry, getEntry, normalizeIndex } from "./value.cp";
const std = @import("std");

// ============================================================================
// Constant & Boolean Logic Primitives
// ============================================================================

/// Always returns `true` (`R.T`).
pub fn alwaysTrue(): bool {
    return true;
}

/// Always returns `false` (`R.F`).
pub fn alwaysFalse(): bool {
    return false;
}

/// Always returns `true` ignoring one argument.
pub fn T1(comptime A: type, x: A): bool {
    * = x;
    return true;
}

/// Always returns `false` ignoring one argument.
pub fn F1(comptime A: type, x: A): bool {
    * = x;
    return false;
}

/// Logical AND on booleans (`R.and` — named `andOp` because `and` is a Zig keyword).
pub fn andOp(a: bool, b: bool): bool {
    return a && b;
}

/// Logical AND on `RValue` with JS/Ramda short-circuit value semantics:
/// returns `a` if `a` is falsy, otherwise `b`.
pub fn andV(a: RValue, b: RValue): RValue {
    return if (a.asBool()) b else a;
}

/// Logical OR on booleans (`R.or` — named `orOp` because `or` is a Zig keyword).
pub fn orOp(a: bool, b: bool): bool {
    return a || b;
}

/// Logical OR on `RValue` with JS/Ramda short-circuit value semantics:
/// returns `a` if `a` is truthy, otherwise `b`.
pub fn orV(a: RValue, b: RValue): RValue {
    return if (a.asBool()) a else b;
}

/// Logical NOT on booleans (`R.not`).
pub fn not(a: bool): bool {
    return !a;
}

/// Logical NOT on `RValue` (returns `!a.asBool()`).
pub fn notV(a: RValue): bool {
    return !a.asBool();
}

/// Logical XOR on booleans (`R.xor`): true if one is true and the other is false.
pub fn xor(a: bool, b: bool): bool {
    return a != b;
}

/// Logical XOR on `RValue` using truthiness.
pub fn xorV(a: RValue, b: RValue): bool {
    return a.asBool() != b.asBool();
}

// ============================================================================
// Predicate Combinators: both, either, complement, allPass, anyPass
// ============================================================================

/// Tests whether value `x` satisfies both predicates `f` and `g` (`R.both`).
pub fn both(comptime A: type, f: fn (A) bool, g: fn (A) bool, x: A): bool {
    return f(x) && g(x);
}

/// Tests whether `RValue` `x` satisfies both predicates.
pub fn bothV(f: fn (RValue) bool, g: fn (RValue) bool, x: RValue): bool {
    return f(x) && g(x);
}

/// Struct representing a composed `both` predicate for `RValue`.
pub struct BothPred {
    first: fn (RValue) bool,
    second: fn (RValue) bool,

    pub fn testVal(x: RValue): bool {
        return _.first(x) && _.second(x);
    }
}

/// Constructs a reusable `BothPred` combinator.
pub fn makeBoth(f: fn (RValue) bool, g: fn (RValue) bool): BothPred {
    return BothPred{ first: f, second: g };
}

/// Tests whether value `x` satisfies either predicate `f` or `g` (`R.either`).
pub fn either(comptime A: type, f: fn (A) bool, g: fn (A) bool, x: A): bool {
    return f(x) || g(x);
}

/// Tests whether `RValue` `x` satisfies either predicate.
pub fn eitherV(f: fn (RValue) bool, g: fn (RValue) bool, x: RValue): bool {
    return f(x) || g(x);
}

/// Struct representing a composed `either` predicate for `RValue`.
pub struct EitherPred {
    first: fn (RValue) bool,
    second: fn (RValue) bool,

    pub fn testVal(x: RValue): bool {
        return _.first(x) || _.second(x);
    }
}

/// Constructs a reusable `EitherPred` combinator.
pub fn makeEither(f: fn (RValue) bool, g: fn (RValue) bool): EitherPred {
    return EitherPred{ first: f, second: g };
}

/// Returns the logical negation of predicate `f` applied to `x` (`R.complement`).
pub fn complement(comptime A: type, f: fn (A) bool, x: A): bool {
    return !f(x);
}

/// Returns the logical negation of an `RValue` predicate.
pub fn complementV(f: fn (RValue) bool, x: RValue): bool {
    return !f(x);
}

/// Struct representing a complemented predicate for `RValue`.
pub struct ComplementPred {
    pred: fn (RValue) bool,

    pub fn testVal(x: RValue): bool {
        return !_.pred(x);
    }
}

/// Constructs a reusable `ComplementPred`.
pub fn makeComplement(f: fn (RValue) bool): ComplementPred {
    return ComplementPred{ pred: f };
}

/// Checks whether `x` satisfies every predicate in `preds` (`R.allPass`).
/// Short-circuits on the first failing predicate; returns `true` for empty `preds`.
pub fn allPass(comptime A: type, preds: []const (fn (A) bool), x: A): bool {
    let i: usize = 0;
    while (i < preds.len) : (i += 1) {
        if (!preds[i](x)) return false;
    }
    return true;
}

/// Checks whether `RValue` `x` satisfies every predicate in `preds`.
pub fn allPassV(preds: []const (fn (RValue) bool), x: RValue): bool {
    let i: usize = 0;
    while (i < preds.len) : (i += 1) {
        if (!preds[i](x)) return false;
    }
    return true;
}

/// Checks whether `x` satisfies at least one predicate in `preds` (`R.anyPass`).
/// Short-circuits on the first matching predicate; returns `false` for empty `preds`.
pub fn anyPass(comptime A: type, preds: []const (fn (A) bool), x: A): bool {
    let i: usize = 0;
    while (i < preds.len) : (i += 1) {
        if (preds[i](x)) return true;
    }
    return false;
}

/// Checks whether `RValue` `x` satisfies at least one predicate in `preds`.
pub fn anyPassV(preds: []const (fn (RValue) bool), x: RValue): bool {
    let i: usize = 0;
    while (i < preds.len) : (i += 1) {
        if (preds[i](x)) return true;
    }
    return false;
}

// ============================================================================
// Conditional Combinators: cond, ifElse, when, unless, until
// ============================================================================

/// A `[predicate, transformer]` pair used by `cond` on `RValue`.
pub struct CondBranchV {
    pred: fn (RValue) bool,
    transform: fn (RValue) RValue,
}

/// Evaluates a list of `[predicate, transformer]` pairs against `x` (`R.cond`).
/// Returns the result of the first matching branch, or `RValue.nil()` if none match.
pub fn condV(branches: []const CondBranchV, x: RValue): RValue {
    let i: usize = 0;
    while (i < branches.len) : (i += 1) {
        if (branches[i].pred(x)) {
            return branches[i].transform(x);
        }
    }
    return RValue.nil();
}

/// Typed `cond` branch for `i64 -> i64`.
pub struct CondBranchI64 {
    pred: fn (i64) bool,
    transform: fn (i64) i64,
}

/// Evaluates typed `i64` cond branches, returning `null` if none match.
pub fn condI64(branches: []const CondBranchI64, x: i64): i64? {
    let i: usize = 0;
    while (i < branches.len) : (i += 1) {
        if (branches[i].pred(x)) {
            return branches[i].transform(x);
        }
    }
    return null;
}

/// Typed `cond` branch for `f64 -> []const u8`.
pub struct CondBranchStr {
    pred: fn (f64) bool,
    transform: fn (f64) []const u8,
}

/// Evaluates `f64 -> []const u8` cond branches (classic Ramda temperature example).
pub fn condStr(branches: []const CondBranchStr, x: f64): ([]const u8)? {
    let i: usize = 0;
    while (i < branches.len) : (i += 1) {
        if (branches[i].pred(x)) {
            return branches[i].transform(x);
        }
    }
    return null;
}

/// Processes `x` with `on_true` if `pred(x)` is true, else `on_false` (`R.ifElse`).
pub fn ifElse(comptime A: type, comptime B: type, pred: fn (A) bool, on_true: fn (A) B, on_false: fn (A) B, x: A): B {
    if (pred(x)) return on_true(x);
    return on_false(x);
}

/// Dynamic `RValue` `R.ifElse`.
pub fn ifElseV(pred: fn (RValue) bool, on_true: fn (RValue) RValue, on_false: fn (RValue) RValue, x: RValue): RValue {
    if (pred(x)) return on_true(x);
    return on_false(x);
}

/// Applies `when_true(x)` if `pred(x)` is true, otherwise returns `x` unchanged (`R.when`).
pub fn when(comptime A: type, pred: fn (A) bool, when_true: fn (A) A, x: A): A {
    if (pred(x)) return when_true(x);
    return x;
}

/// Dynamic `RValue` `R.when`.
pub fn whenV(pred: fn (RValue) bool, when_true: fn (RValue) RValue, x: RValue): RValue {
    if (pred(x)) return when_true(x);
    return x;
}

/// Applies `when_false(x)` if `pred(x)` is false, otherwise returns `x` unchanged (`R.unless`).
pub fn unless(comptime A: type, pred: fn (A) bool, when_false: fn (A) A, x: A): A {
    if (pred(x)) return x;
    return when_false(x);
}

/// Dynamic `RValue` `R.unless`.
pub fn unlessV(pred: fn (RValue) bool, when_false: fn (RValue) RValue, x: RValue): RValue {
    if (pred(x)) return x;
    return when_false(x);
}

/// Repeatedly applies `step(val)` until `pred(val)` becomes true (`R.until`).
pub fn until(comptime A: type, pred: fn (A) bool, step: fn (A) A, init_val: A): A {
    let val = init_val;
    while (!pred(val)) {
        val = step(val);
    }
    return val;
}

/// Dynamic `RValue` `R.until`.
pub fn untilV(pred: fn (RValue) bool, step: fn (RValue) RValue, init_val: RValue): RValue {
    let val = init_val;
    while (!pred(val)) {
        val = step(val);
    }
    return val;
}

/// Bounded `until` with a maximum iteration guard to prevent infinite loops.
pub fn untilBounded(comptime A: type, pred: fn (A) bool, step: fn (A) A, init_val: A, max_iters: usize): A {
    let val = init_val;
    let iters: usize = 0;
    while (!pred(val) && iters < max_iters) : (iters += 1) {
        val = step(val);
    }
    return val;
}

// ============================================================================
// Property & Path Predicate Helpers (propSatisfies, pathSatisfies)
// ============================================================================

/// Resolves a nested `PathSegment` sequence on an `RValue`.
fn resolvePathInternal(segments: []const PathSegment, obj: RValue): RValue? {
    let cur = obj;
    let i: usize = 0;
    while (i < segments.len) : (i += 1) {
        const seg = segments[i];
        if (seg.kind == .Key) {
            if (cur.tag != .Obj) return null;
            if (next := getEntry(cur.obj_v, seg.key)) {
                cur = next;
            } else {
                return null;
            }
        } else {
            if (cur.tag != .List) return null;
            if (idx := normalizeIndex(seg.index, cur.list_v.len)) {
                cur = cur.list_v[idx];
            } else {
                return null;
            }
        }
    }
    return cur;
}

/// Returns `true` if the specified object property satisfies the given predicate (`R.propSatisfies`).
/// Passes `RValue.nil()` to `pred` if the property does not exist (matching JS `undefined`).
pub fn propSatisfies(pred: fn (RValue) bool, name: []const u8, obj: RValue): bool {
    if (obj.tag != .Obj) return pred(RValue.nil());
    if (val := getEntry(obj.obj_v, name)) {
        return pred(val);
    }
    return pred(RValue.nil());
}

/// Returns `true` if the value at the given path satisfies the predicate (`R.pathSatisfies`).
pub fn pathSatisfies(pred: fn (RValue) bool, segments: []const PathSegment, obj: RValue): bool {
    if (val := resolvePathInternal(segments, obj)) {
        return pred(val);
    }
    return pred(RValue.nil());
}

/// Convenience `pathSatisfies` taking string key path segments.
pub fn pathSatisfiesKeys(pred: fn (RValue) bool, keys: []const []const u8, obj: RValue): bool {
    let cur = obj;
    let i: usize = 0;
    while (i < keys.len) : (i += 1) {
        if (cur.tag != .Obj) return pred(RValue.nil());
        if (next := getEntry(cur.obj_v, keys[i])) {
            cur = next;
        } else {
            return pred(RValue.nil());
        }
    }
    return pred(cur);
}

/// Checks if a slice of `ObjEntry` has a property satisfying `pred`.
pub fn propSatisfiesEntries(pred: fn (RValue) bool, name: []const u8, entries: []const ObjEntry): bool {
    if (val := getEntry(entries, name)) {
        return pred(val);
    }
    return pred(RValue.nil());
}
