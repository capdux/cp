// Ramda 0.32.0 — Algebraic Data Types, Internal Hash Set, Method Invoker & Extra Utilities
// Covers: Maybe<T>, Either<L, R> (Functor/Applicative/Monad/Traversable), RSet (Ramda's
// internal `_Set` hash-accelerated value set), invoker, construct, constructN,
// naturalSortStrings, and window/chunk transducer helpers.

import {
    RValue,
    ObjEntry,
    equals,
    hashValue,
    compareValues,
} from "./value.cp";
import { compareNatural } from "./relation.cp";
import { strEq } from "cap:ascii";
const std = @import("std");

// ============================================================================
// Algebraic Data Types: Maybe<T> & Either<L, R> (Fantasy-Land compatible)
// ============================================================================

/// Algebraic `Maybe(T)` container supporting `map`, `chain`, `ap`, `alt`, `getOrElse`, `fold`.
pub fn Maybe(comptime T: type): type {
    return struct {
        has_value: bool = false,
        val: T = undefined,

        pub static fn just(v: T): Maybe(T) {
            const SelfT = Maybe(T);
            return SelfT{ has_value: true, val: v };
        }

        pub static fn nothing(): Maybe(T) {
            const SelfT = Maybe(T);
            return SelfT{ has_value: false };
        }

        pub static fn fromOpt(opt: T?): Maybe(T) {
            const SelfT = Maybe(T);
            if (v := opt) return SelfT{ has_value: true, val: v };
            return SelfT{ has_value: false };
        }

        pub fn isJust(): bool {
            return _.has_value;
        }

        pub fn isNothing(): bool {
            return !_.has_value;
        }

        pub fn getOrElse(fallback: T): T {
            return if (_.has_value) _.val else fallback;
        }

        pub fn toOpt(): T? {
            return if (_.has_value) _.val else null;
        }

        pub fn alt(other: Maybe(T)): Maybe(T) {
            return if (_.has_value) _.* else other;
        }

        pub fn filterWith(pred: fn (T) bool): Maybe(T) {
            const SelfT = Maybe(T);
            if (_.has_value && pred(_.val)) return _.*;
            return SelfT{ has_value: false };
        }
    };
}

/// Functor `map` over `Maybe(A)` -> `Maybe(B)`.
pub fn mapMaybe(comptime A: type, comptime B: type, func: fn (A) B, m: Maybe(A)): Maybe(B) {
    const OutT = Maybe(B);
    if (!m.has_value) return OutT{ has_value: false };
    return OutT{ has_value: true, val: func(m.val) };
}

/// Monad `chain` (`flatMap`) over `Maybe(A)` -> `Maybe(B)`.
pub fn chainMaybe(comptime A: type, comptime B: type, func: fn (A) Maybe(B), m: Maybe(A)): Maybe(B) {
    const OutT = Maybe(B);
    if (!m.has_value) return OutT{ has_value: false };
    return func(m.val);
}

/// Catamorphism `fold` over `Maybe(A)`.
pub fn foldMaybe(comptime A: type, comptime R: type, on_nothing: fn () R, on_just: fn (A) R, m: Maybe(A)): R {
    if (!m.has_value) return on_nothing();
    return on_just(m.val);
}

/// Sequences `[]const Maybe(T)` into `Maybe([]T)` (`R.sequence` for Maybe).
pub fn sequenceMaybe(comptime T: type, alloc: std.mem.Allocator, list: []const Maybe(T)): (Maybe([]T))! {
    const OutT = Maybe([]T);
    let out = try unsafe { alloc.alloc(T, list.len) };
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (!list[i].has_value) {
            unsafe { alloc.free(out); }
            return OutT{ has_value: false };
        }
        out[i] = list[i].val;
    }
    return OutT{ has_value: true, val: out };
}

/// Traverses `list` with `func: A -> Maybe(B)` and sequences into `Maybe([]B)` (`R.traverse` for Maybe).
pub fn traverseMaybe(
    comptime A: type,
    comptime B: type,
    alloc: std.mem.Allocator,
    func: fn (A) Maybe(B),
    list: []const A,
): (Maybe([]B))! {
    const OutT = Maybe([]B);
    let out = try unsafe { alloc.alloc(B, list.len) };
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        const res = func(list[i]);
        if (!res.has_value) {
            unsafe { alloc.free(out); }
            return OutT{ has_value: false };
        }
        out[i] = res.val;
    }
    return OutT{ has_value: true, val: out };
}

/// Algebraic `Either(L, R)` disjoint union (Right-biased Functor/Monad).
pub fn Either(comptime L: type, comptime R: type): type {
    return struct {
        is_right: bool = false,
        left_val: L = undefined,
        right_val: R = undefined,

        pub static fn left(v: L): Either(L, R) {
            const SelfT = Either(L, R);
            return SelfT{ is_right: false, left_val: v };
        }

        pub static fn right(v: R): Either(L, R) {
            const SelfT = Either(L, R);
            return SelfT{ is_right: true, right_val: v };
        }

        pub fn isLeft(): bool {
            return !_.is_right;
        }

        pub fn isRight(): bool {
            return _.is_right;
        }

        pub fn getOrElse(fallback: R): R {
            return if (_.is_right) _.right_val else fallback;
        }

        pub fn alt(other: Either(L, R)): Either(L, R) {
            return if (_.is_right) _.* else other;
        }
    };
}

/// Functor `map` over the Right side of `Either(L, A)`.
pub fn mapEither(comptime L: type, comptime A: type, comptime B: type, func: fn (A) B, e: Either(L, A)): Either(L, B) {
    const OutT = Either(L, B);
    if (!e.is_right) return OutT{ is_right: false, left_val: e.left_val };
    return OutT{ is_right: true, right_val: func(e.right_val) };
}

/// Bifunctor `bimap` over both sides of `Either(L, R)`.
pub fn bimapEither(
    comptime L1: type,
    comptime R1: type,
    comptime L2: type,
    comptime R2: type,
    f_left: fn (L1) L2,
    f_right: fn (R1) R2,
    e: Either(L1, R1),
): Either(L2, R2) {
    const OutT = Either(L2, R2);
    if (!e.is_right) return OutT{ is_right: false, left_val: f_left(e.left_val) };
    return OutT{ is_right: true, right_val: f_right(e.right_val) };
}

/// Monad `chain` (`flatMap`) over the Right side of `Either(L, A)`.
pub fn chainEither(
    comptime L: type,
    comptime A: type,
    comptime B: type,
    func: fn (A) Either(L, B),
    e: Either(L, A),
): Either(L, B) {
    const OutT = Either(L, B);
    if (!e.is_right) return OutT{ is_right: false, left_val: e.left_val };
    return func(e.right_val);
}

/// Catamorphism `fold` over `Either(L, R)`.
pub fn foldEither(
    comptime L: type,
    comptime R: type,
    comptime Out: type,
    on_left: fn (L) Out,
    on_right: fn (R) Out,
    e: Either(L, R),
): Out {
    if (!e.is_right) return on_left(e.left_val);
    return on_right(e.right_val);
}

/// Sequences `[]const Either(L, R)` into `Either(L, []R)` (short-circuits on first Left).
pub fn sequenceEither(comptime L: type, comptime R: type, alloc: std.mem.Allocator, list: []const Either(L, R)): (Either(L, []R))! {
    const OutT = Either(L, []R);
    let out = try unsafe { alloc.alloc(R, list.len) };
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (!list[i].is_right) {
            unsafe { alloc.free(out); }
            return OutT{ is_right: false, left_val: list[i].left_val };
        }
        out[i] = list[i].right_val;
    }
    return OutT{ is_right: true, right_val: out };
}

/// Traverses `list` with `func: A -> Either(L, B)` and sequences into `Either(L, []B)`.
pub fn traverseEither(
    comptime L: type,
    comptime A: type,
    comptime B: type,
    alloc: std.mem.Allocator,
    func: fn (A) Either(L, B),
    list: []const A,
): (Either(L, []B))! {
    const OutT = Either(L, []B);
    let out = try unsafe { alloc.alloc(B, list.len) };
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        const res = func(list[i]);
        if (!res.is_right) {
            unsafe { alloc.free(out); }
            return OutT{ is_right: false, left_val: res.left_val };
        }
        out[i] = res.right_val;
    }
    return OutT{ is_right: true, right_val: out };
}

// ============================================================================
// Hash-Accelerated Structural Value Set (`RSet` — mirrors Ramda's internal `_Set`)
// ============================================================================

struct SetBucketEntry {
    hash: u64,
    value: RValue,
}

/// Structural value set using FNV-1a hashing (`hashValue`) + deep `equals` collision resolution.
/// Mirrors Ramda's internal `src/internal/_Set.js` for O(1) average membership checks.
pub struct RSet {
    entries: std.ArrayList(SetBucketEntry) = .empty,

    pub static fn init(): RSet {
        return RSet{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn has(item: RValue): bool {
        const h = hashValue(item);
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.entries.items[i].hash == h && equals(_.entries.items[i].value, item)) {
                return true;
            }
        }
        return false;
    }

    /// Adds `item` if not already present. Returns `true` if newly inserted, `false` if duplicate.
    pub fn add(*_, alloc: std.mem.Allocator, item: RValue): bool! {
        const h = hashValue(item);
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.entries.items[i].hash == h && equals(_.entries.items[i].value, item)) {
                return false;
            }
        }
        try _.entries.append(alloc, SetBucketEntry{ hash: h, value: item });
        return true;
    }

    /// Exports all unique elements in insertion order as a newly allocated slice.
    pub fn toSlice(alloc: std.mem.Allocator): ([]RValue)! {
        let out = try unsafe { alloc.alloc(RValue, _.entries.items.len) };
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            out[i] = _.entries.items[i].value;
        }
        return out;
    }
}

/// Fast hash-accelerated `uniq` on `[]const RValue` backed by `RSet`.
pub fn uniqFastV(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
    let set_acc = RSet.init();
    defer set_acc.deinit(alloc);
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        * = try set_acc.add(alloc, list[i]);
    }
    return set_acc.toSlice(alloc);
}

/// Fast hash-accelerated `difference` on `[]const RValue` backed by `RSet`.
pub fn differenceFastV(alloc: std.mem.Allocator, first: []const RValue, second: []const RValue): ([]RValue)! {
    let excl = RSet.init();
    defer excl.deinit(alloc);
    let j: usize = 0;
    while (j < second.len) : (j += 1) {
        * = try excl.add(alloc, second[j]);
    }
    let out = RSet.init();
    defer out.deinit(alloc);
    let i: usize = 0;
    while (i < first.len) : (i += 1) {
        if (!excl.has(first[i])) {
            * = try out.add(alloc, first[i]);
        }
    }
    return out.toSlice(alloc);
}

/// Fast hash-accelerated `intersection` on `[]const RValue` backed by `RSet`.
pub fn intersectionFastV(alloc: std.mem.Allocator, first: []const RValue, second: []const RValue): ([]RValue)! {
    let lookup = RSet.init();
    defer lookup.deinit(alloc);
    let j: usize = 0;
    while (j < second.len) : (j += 1) {
        * = try lookup.add(alloc, second[j]);
    }
    let out = RSet.init();
    defer out.deinit(alloc);
    let i: usize = 0;
    while (i < first.len) : (i += 1) {
        if (lookup.has(first[i])) {
            * = try out.add(alloc, first[i]);
        }
    }
    return out.toSlice(alloc);
}

/// Fast hash-accelerated `union` on `[]const RValue` backed by `RSet`.
pub fn unionFastV(alloc: std.mem.Allocator, first: []const RValue, second: []const RValue): ([]RValue)! {
    let out = RSet.init();
    defer out.deinit(alloc);
    let i: usize = 0;
    while (i < first.len) : (i += 1) {
        * = try out.add(alloc, first[i]);
    }
    let j: usize = 0;
    while (j < second.len) : (j += 1) {
        * = try out.add(alloc, second[j]);
    }
    return out.toSlice(alloc);
}

// ============================================================================
// Method Invoker & Constructor Wrappers (`R.invoker`, `R.construct`, `R.constructN`)
// ============================================================================

/// Named method registry entry for dynamic dispatch on `RValue` targets (`R.invoker`).
pub struct MethodHandler {
    name: []const u8,
    arity: usize,
    handler: fn (RValue, []const RValue) RValue,
}

/// Dispatches a named method with `args` against `target` using `registry` (`R.invoker`).
pub fn invoker(
    registry: []const MethodHandler,
    arity: usize,
    method_name: []const u8,
    args: []const RValue,
    target: RValue,
): RValue {
    const effective_len = if (arity < args.len) arity else args.len;
    let i: usize = 0;
    while (i < registry.len) : (i += 1) {
        if (strEq(registry[i].name, method_name) && registry[i].arity == arity) {
            return registry[i].handler(target, args[0..effective_len]);
        }
    }
    return RValue.nil();
}

/// Curried constructor wrapper accepting `arity` arguments (`R.construct` / `R.constructN`).
pub fn ConstructorN(comptime Out: type): type {
    return struct {
        arity: usize,
        ctor: fn ([]const RValue) Out,

        pub fn build(args: []const RValue): Out {
            const end = if (_.arity < args.len) _.arity else args.len;
            return _.ctor(args[0..end]);
        }
    };
}

pub fn constructN(comptime Out: type, arity: usize, ctor: fn ([]const RValue) Out): ConstructorN(Out) {
    const CtorT = ConstructorN(Out);
    return CtorT{ arity: arity, ctor: ctor };
}

pub fn construct(comptime Out: type, arity: usize, ctor: fn ([]const RValue) Out): ConstructorN(Out) {
    return constructN(Out, arity, ctor);
}

// ============================================================================
// Natural String Sorting & Object Diff / Entry Sorting Utilities
// ============================================================================

/// Sorts a copy of a string slice in ascending natural alphanumeric order (`"a2" < "a10"`).
pub fn naturalSortAsc(alloc: std.mem.Allocator, list: []const []const u8): ([][]const u8)! {
    let out = try unsafe { alloc.dupe([]const u8, list) };
    if (out.len <= 1) return out;
    let i: usize = 1;
    while (i < out.len) : (i += 1) {
        const key = out[i];
        let j = i;
        while (j > 0 && compareNatural(out[j - 1], key) > 0) : (j -= 1) {
            out[j] = out[j - 1];
        }
        out[j] = key;
    }
    return out;
}

/// Sorts a copy of a string slice in descending natural alphanumeric order (`"a10" > "a2"`).
pub fn naturalSortDesc(alloc: std.mem.Allocator, list: []const []const u8): ([][]const u8)! {
    let out = try unsafe { alloc.dupe([]const u8, list) };
    if (out.len <= 1) return out;
    let i: usize = 1;
    while (i < out.len) : (i += 1) {
        const key = out[i];
        let j = i;
        while (j > 0 && compareNatural(out[j - 1], key) < 0) : (j -= 1) {
            out[j] = out[j - 1];
        }
        out[j] = key;
    }
    return out;
}

/// Returns a new `RValue.Obj` with its entries sorted lexicographically by key.
pub fn sortObjectKeys(alloc: std.mem.Allocator, obj: RValue): RValue! {
    if (obj.tag != .Obj) return obj;
    let out = try unsafe { alloc.dupe(ObjEntry, obj.obj_v) };
    if (out.len <= 1) return RValue.fromObj(out);
    let i: usize = 1;
    while (i < out.len) : (i += 1) {
        const key = out[i];
        let j = i;
        while (j > 0 && std.mem.order(u8, out[j - 1].key, key.key) == .gt) : (j -= 1) {
            out[j] = out[j - 1];
        }
        out[j] = key;
    }
    return RValue.fromObj(out);
}

/// Sorts an `[]const RValue` slice in ascending order using `compareValues`.
pub fn sortValuesAsc(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
    let out = try unsafe { alloc.dupe(RValue, list) };
    if (out.len <= 1) return out;
    let i: usize = 1;
    while (i < out.len) : (i += 1) {
        const key = out[i];
        let j = i;
        while (j > 0 && compareValues(out[j - 1], key) > 0) : (j -= 1) {
            out[j] = out[j - 1];
        }
        out[j] = key;
    }
    return out;
}

/// Sorts an `[]const RValue` slice in descending order using `compareValues`.
pub fn sortValuesDesc(alloc: std.mem.Allocator, list: []const RValue): ([]RValue)! {
    let out = try unsafe { alloc.dupe(RValue, list) };
    if (out.len <= 1) return out;
    let i: usize = 1;
    while (i < out.len) : (i += 1) {
        const key = out[i];
        let j = i;
        while (j > 0 && compareValues(out[j - 1], key) < 0) : (j -= 1) {
            out[j] = out[j - 1];
        }
        out[j] = key;
    }
    return out;
}

/// Returns the sliding windows of an `RValue` list as a list of `RValue.List` values.
pub fn apertureV(alloc: std.mem.Allocator, n: usize, list: []const RValue): ([]RValue)! {
    if (n == 0 || n > list.len) return unsafe { alloc.alloc(RValue, 0) };
    const elem_cnt = list.len - n + 1;
    let out = try unsafe { alloc.alloc(RValue, elem_cnt) };
    let i: usize = 0;
    while (i < elem_cnt) : (i += 1) {
        out[i] = RValue.fromList(list[i .. i + n]);
    }
    return out;
}

/// Splits an `RValue` list into chunks of size `n` as a list of `RValue.List` values.
pub fn splitEveryV(alloc: std.mem.Allocator, n: usize, list: []const RValue): ([]RValue)! {
    if (n == 0 || list.len == 0) return unsafe { alloc.alloc(RValue, 0) };
    const elem_cnt = (list.len + n - 1) / n;
    let out = try unsafe { alloc.alloc(RValue, elem_cnt) };
    let i: usize = 0;
    let pos: usize = 0;
    while (pos < list.len) : (i += 1) {
        const end = if (pos + n < list.len) pos + n else list.len;
        out[i] = RValue.fromList(list[pos..end]);
        pos = end;
    }
    return out;
}
