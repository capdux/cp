// Ramda 0.32.0 — Function Module
// Covers: identity, always, apply, applyTo, call, flip, unary, binary, nAry, nthArg,
// unapply, bind, partial, partialRight, curry, curryN, uncurryN, pipe, pipe2..6, pipeV,
// pipeWith, compose, compose2..6, composeV, composeWith, o, flow, converge, juxt,
// useWith, on, tap, once, memoizeWith, tryCatch, thunkify, invoker, construct,
// constructN, lift, liftN, promap, addIndex, addIndexRight, andThen, otherwise.

import { RValue, isPlaceholder, equals } from "./value.cp";
import { strEq } from "cap:ascii";
const std = @import("std");

// ============================================================================
// Core Combinators: identity, always, applyTo, call, apply, flip, on, tap, o
// ============================================================================

/// Returns its argument unchanged (`R.identity`).
pub fn identity(comptime T: type, x: T): T {
    return x;
}

/// `RValue` `R.identity`.
pub fn identityV(x: RValue): RValue {
    return x;
}

/// Returns a callable struct that always yields the captured constant `value` (`R.always`).
pub fn AlwaysFn(comptime T: type): type {
    return struct {
        value: T,

        pub fn call(): T {
            return _.value;
        }

        pub fn callWith(comptime U: type, ignored: U): T {
            * = ignored;
            return _.value;
        }
    };
}

/// Constructs an `AlwaysFn(T)` constant function (`R.always`).
pub fn always(comptime T: type, value: T): AlwaysFn(T) {
    const FnT = AlwaysFn(T);
    return FnT{ value: value };
}

/// `RValue` constant function.
pub struct AlwaysV {
    value: RValue,

    pub fn call(): RValue {
        return _.value;
    }

    pub fn callWith(ignored: RValue): RValue {
        * = ignored;
        return _.value;
    }
}

pub fn alwaysV(value: RValue): AlwaysV {
    return AlwaysV{ value: value };
}

/// Takes a value and applies a function to it (`R.applyTo`).
pub fn applyTo(comptime A: type, comptime B: type, val: A, func: fn (A) B): B {
    return func(val);
}

/// `RValue` `R.applyTo`.
pub fn applyToV(val: RValue, func: fn (RValue) RValue): RValue {
    return func(val);
}

/// Calls a unary function with one argument (`R.call`).
pub fn call1(comptime A: type, comptime R: type, func: fn (A) R, a: A): R {
    return func(a);
}

/// Calls a binary function with two arguments (`R.call`).
pub fn call2(comptime A: type, comptime B: type, comptime R: type, func: fn (A, B) R, a: A, b: B): R {
    return func(a, b);
}

/// Calls a ternary function with three arguments (`R.call`).
pub fn call3(comptime A: type, comptime B: type, comptime C: type, comptime R: type, func: fn (A, B, C) R, a: A, b: B, c: C): R {
    return func(a, b, c);
}

/// Applies a slice-taking function to an argument slice (`R.apply`).
pub fn apply(comptime A: type, comptime R: type, func: fn ([]const A) R, args: []const A): R {
    return func(args);
}

/// `RValue` `R.apply`.
pub fn applyV(func: fn ([]const RValue) RValue, args: []const RValue): RValue {
    return func(args);
}

/// Invokes a binary function with its two arguments reversed (`R.flip`).
pub fn flip(comptime A: type, comptime B: type, comptime R: type, func: fn (A, B) R, b: B, a: A): R {
    return func(a, b);
}

/// `RValue` `R.flip`.
pub fn flipV(func: fn (RValue, RValue) RValue, b: RValue, a: RValue): RValue {
    return func(a, b);
}

/// Reusable flipped binary function wrapper.
pub struct FlippedV {
    func: fn (RValue, RValue) RValue,

    pub fn call(a: RValue, b: RValue): RValue {
        return _.func(b, a);
    }
}

pub fn makeFlipV(func: fn (RValue, RValue) RValue): FlippedV {
    return FlippedV{ func: func };
}

/// Transforms two inputs with `unary_fn` and passes the results to `binary_fn` (`R.on`).
pub fn on(
    comptime A: type,
    comptime B: type,
    comptime R: type,
    binary_fn: fn (B, B) R,
    unary_fn: fn (A) B,
    a: A,
    b: A,
): R {
    return binary_fn(unary_fn(a), unary_fn(b));
}

/// `RValue` `R.on`.
pub fn onV(
    binary_fn: fn (RValue, RValue) RValue,
    unary_fn: fn (RValue) RValue,
    a: RValue,
    b: RValue,
): RValue {
    return binary_fn(unary_fn(a), unary_fn(b));
}

/// Runs side-effect function `func` on `x` and returns `x` unchanged (`R.tap`).
pub fn tap(comptime T: type, func: fn (T) void, x: T): T {
    func(x);
    return x;
}

/// `RValue` `R.tap`.
pub fn tapV(func: fn (RValue) void, x: RValue): RValue {
    func(x);
    return x;
}

/// Composition of two unary functions `f(g(x))` (`R.o`).
pub fn o(comptime A: type, comptime B: type, comptime C: type, f: fn (B) C, g: fn (A) B, x: A): C {
    return f(g(x));
}

/// `RValue` `R.o`.
pub fn oV(f: fn (RValue) RValue, g: fn (RValue) RValue, x: RValue): RValue {
    return f(g(x));
}

/// Profunctor map: pre-processes input with `pre`, applies `func`, then post-processes with `post` (`R.promap`).
pub fn promap(
    comptime A: type,
    comptime B: type,
    comptime C: type,
    comptime D: type,
    pre: fn (A) B,
    post: fn (C) D,
    func: fn (B) C,
    x: A,
): D {
    return post(func(pre(x)));
}

// ============================================================================
// Arity, Argument Selection & Partial Application:
// unary, binary, nAry, nthArg, unapply, partial, partialRight, curry2, curry3, curryN, uncurryN
// ============================================================================

/// Calls variadic `func` with at most the first `n` arguments from `args` (`R.nAry`).
pub fn nAry(comptime A: type, comptime R: type, n: usize, func: fn ([]const A) R, args: []const A): R {
    const end = if (n < args.len) n else args.len;
    return func(args[0..end]);
}

/// Calls variadic `func` with at most 1 argument (`R.unary`).
pub fn unary(comptime A: type, comptime R: type, func: fn ([]const A) R, args: []const A): R {
    return nAry(A, R, 1, func, args);
}

/// Calls variadic `func` with at most 2 arguments (`R.binary`).
pub fn binary(comptime A: type, comptime R: type, func: fn ([]const A) R, args: []const A): R {
    return nAry(A, R, 2, func, args);
}

/// Returns the `n`-th argument from `args` (supports negative indices), or `null` (`R.nthArg`).
pub fn nthArg(comptime T: type, n: i64, args: []const T): T? {
    const ilen: i64 = @intCast(args.len);
    const resolved: i64 = if (n < 0) ilen + n else n;
    if (resolved < 0 || resolved >= ilen) return null;
    const idx: usize = @intCast(resolved);
    return args[idx];
}

/// `RValue` `R.nthArg`.
pub fn nthArgV(n: i64, args: []const RValue): RValue {
    if (v := nthArg(RValue, n, args)) return v;
    return RValue.nil();
}

/// Collects two arguments into a 2-element array and passes it to `func` (`R.unapply`).
pub fn unapply2(comptime T: type, comptime R: type, func: fn ([]const T) R, a: T, b: T): R {
    const arr: [2]T = [ a, b ];
    return func(&arr);
}

/// Collects three arguments into a 3-element array and passes it to `func` (`R.unapply`).
pub fn unapply3(comptime T: type, comptime R: type, func: fn ([]const T) R, a: T, b: T, c: T): R {
    const arr: [3]T = [ a, b, c ];
    return func(&arr);
}

/// Left-partial application for a variadic `RValue` function (`R.partial`).
pub struct PartialFnV {
    func: fn ([]const RValue) RValue,
    bound: []const RValue,

    pub fn call(alloc: std.mem.Allocator, rest: []const RValue): RValue! {
        let combined = try unsafe { alloc.alloc(RValue, _.bound.len + rest.len) };
        defer { unsafe { alloc.free(combined); } }
        let i: usize = 0;
        while (i < _.bound.len) : (i += 1) {
            combined[i] = _.bound[i];
        }
        let j: usize = 0;
        while (j < rest.len) : (j += 1) {
            combined[_.bound.len + j] = rest[j];
        }
        return _.func(combined);
    }
}

pub fn partial(func: fn ([]const RValue) RValue, bound: []const RValue): PartialFnV {
    return PartialFnV{ func: func, bound: bound };
}

/// Right-partial application for a variadic `RValue` function (`R.partialRight`).
pub struct PartialRightFnV {
    func: fn ([]const RValue) RValue,
    bound: []const RValue,

    pub fn call(alloc: std.mem.Allocator, leading: []const RValue): RValue! {
        let combined = try unsafe { alloc.alloc(RValue, leading.len + _.bound.len) };
        defer { unsafe { alloc.free(combined); } }
        let i: usize = 0;
        while (i < leading.len) : (i += 1) {
            combined[i] = leading[i];
        }
        let j: usize = 0;
        while (j < _.bound.len) : (j += 1) {
            combined[leading.len + j] = _.bound[j];
        }
        return _.func(combined);
    }
}

pub fn partialRight(func: fn ([]const RValue) RValue, bound: []const RValue): PartialRightFnV {
    return PartialRightFnV{ func: func, bound: bound };
}

/// Curried binary `RValue` function supporting Ramda's `__` placeholder (`R.curry` for arity 2).
pub struct Curried2V {
    func: fn (RValue, RValue) RValue,
    arg1: RValue = RValue.placeholder(),
    arg2: RValue = RValue.placeholder(),

    pub fn apply1(v: RValue): Curried2V {
        if (isPlaceholder(_.arg1)) {
            return Curried2V{ func: _.func, arg1: v, arg2: _.arg2 };
        }
        return Curried2V{ func: _.func, arg1: _.arg1, arg2: v };
    }

    pub fn eval1(v: RValue): RValue {
        if (isPlaceholder(_.arg1) && !isPlaceholder(_.arg2)) {
            return _.func(v, _.arg2);
        }
        if (!isPlaceholder(_.arg1) && isPlaceholder(_.arg2)) {
            return _.func(_.arg1, v);
        }
        return RValue.nil();
    }

    pub fn call2(a: RValue, b: RValue): RValue {
        return _.func(a, b);
    }
}

pub fn curry2(func: fn (RValue, RValue) RValue): Curried2V {
    return Curried2V{ func: func };
}

/// Curried N-ary `RValue` function supporting incremental application and `__` placeholders (`R.curryN`).
pub struct CurriedNV {
    arity: usize,
    func: fn ([]const RValue) RValue,
    collected: []const RValue = [],

    pub fn applyArgs(alloc: std.mem.Allocator, new_args: []const RValue): CurriedNV! {
        let slots: std.ArrayList(RValue) = .empty;
        let i: usize = 0;
        while (i < _.collected.len) : (i += 1) {
            try slots.append(alloc, _.collected[i]);
        }
        let n_idx: usize = 0;
        // Fill existing placeholders first
        let s: usize = 0;
        while (s < slots.items.len && n_idx < new_args.len) : (s += 1) {
            if (isPlaceholder(slots.items[s])) {
                slots.items[s] = new_args[n_idx];
                n_idx += 1;
            }
        }
        // Append remaining new_args
        while (n_idx < new_args.len) : (n_idx += 1) {
            try slots.append(alloc, new_args[n_idx]);
        }
        return CurriedNV{
            arity: _.arity,
            func: _.func,
            collected: try slots.toOwnedSlice(alloc),
        };
    }

    pub fn isReady(): bool {
        if (_.collected.len < _.arity) return false;
        let i: usize = 0;
        while (i < _.arity) : (i += 1) {
            if (isPlaceholder(_.collected[i])) return false;
        }
        return true;
    }

    pub fn eval(): RValue? {
        if (!_.isReady()) return null;
        return _.func(_.collected[0.._.arity]);
    }
}

pub fn curryN(arity: usize, func: fn ([]const RValue) RValue): CurriedNV {
    return CurriedNV{ arity: arity, func: func };
}

/// Alias for `curryN` (`R.curry`).
pub fn curry(arity: usize, func: fn ([]const RValue) RValue): CurriedNV {
    return curryN(arity, func);
}

/// Uncurries a `CurriedNV` back into a direct variadic call (`R.uncurryN`).
pub fn uncurryN(c: CurriedNV, args: []const RValue): RValue {
    const end = if (c.arity < args.len) c.arity else args.len;
    return c.func(args[0..end]);
}

/// Thunk wrapper capturing arguments and delaying invocation (`R.thunkify`).
pub struct ThunkV {
    func: fn ([]const RValue) RValue,
    args: []const RValue,

    pub fn run(): RValue {
        return _.func(_.args);
    }
}

pub fn thunkify(func: fn ([]const RValue) RValue, args: []const RValue): ThunkV {
    return ThunkV{ func: func, args: args };
}

/// Context-bound unary function wrapper (`R.bind`).
pub struct BoundFnV {
    ctx: RValue,
    func: fn (RValue, RValue) RValue,

    pub fn call(arg: RValue): RValue {
        return _.func(_.ctx, arg);
    }
}

pub fn bind(func: fn (RValue, RValue) RValue, ctx: RValue): BoundFnV {
    return BoundFnV{ ctx: ctx, func: func };
}

// ============================================================================
// Pipelines & Composition: pipe, pipe2..5, pipeV, pipeWith, compose, compose2..5, composeV, composeWith, flow
// ============================================================================

/// Left-to-right composition of a slice of unary functions (`R.pipe`).
pub fn pipe(comptime T: type, fns: []const (fn (T) T), init_val: T): T {
    let acc = init_val;
    let i: usize = 0;
    while (i < fns.len) : (i += 1) {
        acc = fns[i](acc);
    }
    return acc;
}

/// `RValue` `R.pipe`.
pub fn pipeV(fns: []const (fn (RValue) RValue), init_val: RValue): RValue {
    return pipe(RValue, fns, init_val);
}

/// Value-first pipeline (`R.flow`): applies `fns` left-to-right starting with `seed`.
pub fn flow(comptime T: type, seed: T, fns: []const (fn (T) T)): T {
    return pipe(T, fns, seed);
}

/// Typed 2-stage heterogeneous pipeline `f2(f1(x))`.
pub fn pipe2(comptime A: type, comptime B: type, comptime C: type, x: A, f1: fn (A) B, f2: fn (B) C): C {
    return f2(f1(x));
}

/// Typed 3-stage heterogeneous pipeline `f3(f2(f1(x)))`.
pub fn pipe3(
    comptime A: type,
    comptime B: type,
    comptime C: type,
    comptime D: type,
    x: A,
    f1: fn (A) B,
    f2: fn (B) C,
    f3: fn (C) D,
): D {
    return f3(f2(f1(x)));
}

/// Typed 4-stage heterogeneous pipeline.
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

/// Left-to-right composition using a custom transformer `xf(next_fn, acc)` (`R.pipeWith`).
pub fn pipeWith(
    comptime T: type,
    xf: fn (fn (T) T, T) T,
    fns: []const (fn (T) T),
    init_val: T,
): T {
    if (fns.len == 0) return init_val;
    let acc = fns[0](init_val);
    let i: usize = 1;
    while (i < fns.len) : (i += 1) {
        acc = xf(fns[i], acc);
    }
    return acc;
}

/// Right-to-left composition of a slice of unary functions (`R.compose`).
pub fn compose(comptime T: type, fns: []const (fn (T) T), init_val: T): T {
    let acc = init_val;
    let i: usize = fns.len;
    while (i > 0) {
        i -= 1;
        acc = fns[i](acc);
    }
    return acc;
}

/// `RValue` `R.compose`.
pub fn composeV(fns: []const (fn (RValue) RValue), init_val: RValue): RValue {
    return compose(RValue, fns, init_val);
}

/// Typed 2-stage right-to-left composition `f1(f2(x))`.
pub fn compose2(comptime A: type, comptime B: type, comptime C: type, f1: fn (B) C, f2: fn (A) B, x: A): C {
    return f1(f2(x));
}

/// Typed 3-stage right-to-left composition `f1(f2(f3(x)))`.
pub fn compose3(
    comptime A: type,
    comptime B: type,
    comptime C: type,
    comptime D: type,
    f1: fn (C) D,
    f2: fn (B) C,
    f3: fn (A) B,
    x: A,
): D {
    return f1(f2(f3(x)));
}

/// Right-to-left composition using a custom transformer `xf(next_fn, acc)` (`R.composeWith`).
pub fn composeWith(
    comptime T: type,
    xf: fn (fn (T) T, T) T,
    fns: []const (fn (T) T),
    init_val: T,
): T {
    if (fns.len == 0) return init_val;
    let i: usize = fns.len - 1;
    let acc = fns[i](init_val);
    while (i > 0) {
        i -= 1;
        acc = xf(fns[i], acc);
    }
    return acc;
}

// ============================================================================
// Converge, Juxt, UseWith, Once, MemoizeWith, TryCatch, Lift, AddIndex
// ============================================================================

/// Applies each branching function to `input` and passes all results to `after` (`R.converge`).
pub fn converge(
    comptime In: type,
    comptime BranchOut: type,
    comptime Out: type,
    alloc: std.mem.Allocator,
    after: fn ([]const BranchOut) Out,
    branches: []const (fn (In) BranchOut),
    input: In,
): Out! {
    let results = try unsafe { alloc.alloc(BranchOut, branches.len) };
    defer { unsafe { alloc.free(results); } }
    let i: usize = 0;
    while (i < branches.len) : (i += 1) {
        results[i] = branches[i](input);
    }
    return after(results);
}

/// Zero-allocation 2-branch `R.converge`: `after(b1(x), b2(x))`.
pub fn converge2(
    comptime In: type,
    comptime B1: type,
    comptime B2: type,
    comptime Out: type,
    after: fn (B1, B2) Out,
    b1: fn (In) B1,
    b2: fn (In) B2,
    input: In,
): Out {
    return after(b1(input), b2(input));
}

/// Zero-allocation 3-branch `R.converge`: `after(b1(x), b2(x), b3(x))`.
pub fn converge3(
    comptime In: type,
    comptime B1: type,
    comptime B2: type,
    comptime B3: type,
    comptime Out: type,
    after: fn (B1, B2, B3) Out,
    b1: fn (In) B1,
    b2: fn (In) B2,
    b3: fn (In) B3,
    input: In,
): Out {
    return after(b1(input), b2(input), b3(input));
}

/// Applies a list of functions to the same input and returns the list of results (`R.juxt`).
pub fn juxt(
    comptime In: type,
    comptime Out: type,
    alloc: std.mem.Allocator,
    fns: []const (fn (In) Out),
    input: In,
): ([]Out)! {
    let out = try unsafe { alloc.alloc(Out, fns.len) };
    let i: usize = 0;
    while (i < fns.len) : (i += 1) {
        out[i] = fns[i](input);
    }
    return out;
}

/// `RValue` `R.juxt`.
pub fn juxtV(alloc: std.mem.Allocator, fns: []const (fn (RValue) RValue), input: RValue): ([]RValue)! {
    return juxt(RValue, RValue, alloc, fns, input);
}

/// Transforms two arguments with `t1` and `t2` before passing them to `func` (`R.useWith`).
pub fn useWith2(
    comptime A: type,
    comptime B: type,
    comptime A2: type,
    comptime B2: type,
    comptime R: type,
    func: fn (A2, B2) R,
    t1: fn (A) A2,
    t2: fn (B) B2,
    a: A,
    b: B,
): R {
    return func(t1(a), t2(b));
}

/// Transforms three arguments with `t1`, `t2`, `t3` before passing them to `func` (`R.useWith`).
pub fn useWith3(
    comptime A: type,
    comptime B: type,
    comptime C: type,
    comptime A2: type,
    comptime B2: type,
    comptime C2: type,
    comptime R: type,
    func: fn (A2, B2, C2) R,
    t1: fn (A) A2,
    t2: fn (B) B2,
    t3: fn (C) C2,
    a: A,
    b: B,
    c: C,
): R {
    return func(t1(a), t2(b), t3(c));
}

/// Single-invocation memoized wrapper (`R.once`).
pub fn OnceFn(comptime In: type, comptime Out: type): type {
    return struct {
        func: fn (In) Out,
        called: bool = false,
        cached: Out = undefined,

        pub fn call(*_, x: In): Out {
            if (!_.called) {
                _.cached = _.func(x);
                _.called = true;
            }
            return _.cached;
        }

        pub fn reset(*_) {
            _.called = false;
        }
    };
}

/// Constructs an `OnceFn(In, Out)` wrapper (`R.once`).
pub fn once(comptime In: type, comptime Out: type, func: fn (In) Out): OnceFn(In, Out) {
    const FnT = OnceFn(In, Out);
    return FnT{ func: func };
}

/// Cache entry for `MemoizedFn`.
pub fn MemoEntry(comptime Out: type): type {
    return struct {
        key: []const u8,
        value: Out,
    };
}

/// Memoizes a function using a string key generator `key_fn` (`R.memoizeWith`).
pub fn MemoizedFn(comptime In: type, comptime Out: type): type {
    return struct {
        key_fn: fn (In) []const u8,
        func: fn (In) Out,
        entries: std.ArrayList(MemoEntry(Out)) = .empty,
        hits: usize = 0,
        misses: usize = 0,

        pub fn call(*_, alloc: std.mem.Allocator, x: In): Out! {
            const k = _.key_fn(x);
            let i: usize = 0;
            while (i < _.entries.items.len) : (i += 1) {
                if (strEq(_.entries.items[i].key, k)) {
                    _.hits += 1;
                    return _.entries.items[i].value;
                }
            }
            _.misses += 1;
            const val = _.func(x);
            const EntryT = MemoEntry(Out);
            try _.entries.append(alloc, EntryT{ key: k, value: val });
            return val;
        }

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.entries.deinit(alloc);
        }
    };
}

/// Constructs a `MemoizedFn(In, Out)` (`R.memoizeWith`).
pub fn memoizeWith(
    comptime In: type,
    comptime Out: type,
    key_fn: fn (In) []const u8,
    func: fn (In) Out,
): MemoizedFn(In, Out) {
    const MemoT = MemoizedFn(In, Out);
    return MemoT{ key_fn: key_fn, func: func };
}

/// Executes `tryer(x)` returning an error union; if it fails, invokes `catcher(x)` (`R.tryCatch`).
pub fn tryCatch(
    comptime A: type,
    comptime R: type,
    tryer: fn (A) anyerror!R,
    catcher: fn (A) R,
    x: A,
): R {
    return tryer(x) catch catcher(x);
}

/// Lifts a binary function over two lists (Cartesian product application) (`R.lift` / `R.liftN(2)`).
pub fn lift2(
    comptime A: type,
    comptime B: type,
    comptime R: type,
    alloc: std.mem.Allocator,
    func: fn (A, B) R,
    xs: []const A,
    ys: []const B,
): ([]R)! {
    let out = try unsafe { alloc.alloc(R, xs.len * ys.len) };
    let pos: usize = 0;
    let i: usize = 0;
    while (i < xs.len) : (i += 1) {
        let j: usize = 0;
        while (j < ys.len) : (j += 1) {
            out[pos] = func(xs[i], ys[j]);
            pos += 1;
        }
    }
    return out;
}

/// Lifts a ternary function over three lists (`R.liftN(3)`).
pub fn lift3(
    comptime A: type,
    comptime B: type,
    comptime C: type,
    comptime R: type,
    alloc: std.mem.Allocator,
    func: fn (A, B, C) R,
    xs: []const A,
    ys: []const B,
    zs: []const C,
): ([]R)! {
    let out = try unsafe { alloc.alloc(R, xs.len * ys.len * zs.len) };
    let pos: usize = 0;
    let i: usize = 0;
    while (i < xs.len) : (i += 1) {
        let j: usize = 0;
        while (j < ys.len) : (j += 1) {
            let k: usize = 0;
            while (k < zs.len) : (k += 1) {
                out[pos] = func(xs[i], ys[j], zs[k]);
                pos += 1;
            }
        }
    }
    return out;
}

/// Indexed map left-to-right (`R.addIndex(R.map)`).
pub fn addIndexMap(
    comptime A: type,
    comptime B: type,
    alloc: std.mem.Allocator,
    func: fn (A, usize, []const A) B,
    list: []const A,
): ([]B)! {
    let out = try unsafe { alloc.alloc(B, list.len) };
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        out[i] = func(list[i], i, list);
    }
    return out;
}

/// Indexed right fold (`R.addIndexRight(R.reduceRight)`).
pub fn addIndexRightReduce(
    comptime A: type,
    comptime Acc: type,
    func: fn (A, Acc, usize, []const A) Acc,
    init_acc: Acc,
    list: []const A,
): Acc {
    let acc = init_acc;
    let i: usize = list.len;
    while (i > 0) {
        i -= 1;
        acc = func(list[i], acc, i, list);
    }
    return acc;
}

/// Monadic optional/result chaining (`R.andThen` for optional values).
pub fn andThenOpt(comptime A: type, comptime B: type, func: fn (A) B?, opt: A?): B? {
    if (v := opt) return func(v);
    return null;
}

/// Error-recovery combinator (`R.otherwise` for optional values).
pub fn otherwiseOpt(comptime T: type, fallback_fn: fn () T, opt: T?): T {
    if (v := opt) return v;
    return fallback_fn();
}

/// Compares two `RValue` results for equality (helper for function tests).
pub fn eqResult(a: RValue, b: RValue): bool {
    return equals(a, b);
}
