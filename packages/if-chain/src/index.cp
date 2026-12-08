// Source: crates.io/if_chain@1.0.3 (https://github.com/lambda-fairy/if_chain, MIT/Apache-2.0) | Upstream LOC: 243 -> CP LOC: 225 (92.6%)
//
// Structured `if` / `if let` / multi-pattern / `let` chaining without rightward drift.
// Mirrors `crates.io/if_chain@1.0.3` semantics (`@init`, `@expand`, `then`, `else`).

const std = @import("std");

/// Outcome of evaluating a conditional chain.
pub enum ChainOutcome {
    Matched,
    Fallback,
}

/// Fluent optional value chain supporting `if let`, `if` guards, `let` transforms,
/// multi-pattern checks, and `then` / `else` resolution.
pub struct Chain<T> {
    pub value: T?,

    pub static fn some(v: T): Chain<T> {
        return Chain<T>{ value: v };
    }

    pub static fn none(): Chain<T> {
        return Chain<T>{ value: null };
    }

    pub static fn fromOptional(v: T?): Chain<T> {
        return Chain<T>{ value: v };
    }

    /// `if <cond>;` — keep current value only if `cond` is true.
    pub fn when(cond: bool): Chain<T> {
        if (!cond) return Chain<T>{ value: null };
        return Chain<T>{ value: _.value };
    }

    /// `if <pred(val)>;` — keep current value only if `pred` returns true.
    pub fn filter(pred: fn(T): bool): Chain<T> {
        if (v := _.value) {
            if (pred(v)) return Chain<T>{ value: v };
        }
        return Chain<T>{ value: null };
    }

    /// `if let P1 | P2 | ... = val;` — keep value if it equals any candidate in `patterns`.
    pub fn ifIn(patterns: []const T): Chain<T> {
        if (v := _.value) {
            for (i of 0..patterns.len) {
                if (v == patterns[i]) return Chain<T>{ value: v };
            }
        }
        return Chain<T>{ value: null };
    }

    /// `let y = f(x);` — irrefutable transformation on the bound value.
    pub fn letMap(f: fn(T): T): Chain<T> {
        if (v := _.value) return Chain<T>{ value: f(v) };
        return Chain<T>{ value: null };
    }

    /// `if let Some(y) = f(x);` — refutable step producing a new optional of the same type.
    pub fn andThen(f: fn(T): T?): Chain<T> {
        if (v := _.value) return Chain<T>{ value: f(v) };
        return Chain<T>{ value: null };
    }

    /// Check whether all chain clauses succeeded.
    pub fn isMatched(): bool {
        return _.value != null;
    }

    /// `then { val } else { fallback }`.
    pub fn unwrapOr(fallback: T): T {
        return _.value ?? fallback;
    }

    /// `then { on_then(val) } else { on_else() }`.
    pub fn thenElse(comptime R: type, on_then: fn(T): R, on_else: fn(): R): R {
        if (v := _.value) return on_then(v);
        return on_else();
    }

    /// `then { on_then(val) }` without fallback.
    pub fn thenDo(on_then: fn(T)): ChainOutcome {
        if (v := _.value) {
            on_then(v);
            return ChainOutcome.Matched;
        }
        return ChainOutcome.Fallback;
    }
}

/// Transform a `Chain<T>` into a `Chain<U>` via an irrefutable `let` binding.
pub fn chainMap(comptime T: type, comptime U: type, c: Chain<T>, f: fn(T): U): Chain<U> {
    if (v := c.value) return Chain<U>.some(f(v));
    return Chain<U>.none();
}

/// Transform a `Chain<T>` into a `Chain<U>` via a refutable `if let Some(u) = f(t)` step.
pub fn chainFlatMap(comptime T: type, comptime U: type, c: Chain<T>, f: fn(T): U?): Chain<U> {
    if (v := c.value) return Chain<U>.fromOptional(f(v));
    return Chain<U>.none();
}

/// Imperative guard chain for boolean conditions, optional checks, and multi-pattern
/// predicates without carrying a single homogeneous payload type.
pub struct GuardChain {
    pub ok: bool,
    pub steps_evaluated: usize,
    pub failed_step: usize?,

    pub static fn begin(): GuardChain {
        return GuardChain{ ok: true, steps_evaluated: 0, failed_step: null };
    }

    pub fn ifCond(*_, cond: bool): *GuardChain {
        if (!_.ok) return _;
        _.steps_evaluated += 1;
        if (!cond) {
            _.ok = false;
            _.failed_step = _.steps_evaluated;
        }
        return _;
    }

    pub fn ifSome(*_, comptime T: type, opt: T?, out: *T): *GuardChain {
        if (!_.ok) return _;
        _.steps_evaluated += 1;
        if (v := opt) {
            out.* = v;
        } else {
            _.ok = false;
            _.failed_step = _.steps_evaluated;
        }
        return _;
    }

    pub fn ifAny(*_, comptime T: type, val: T, patterns: []const T): *GuardChain {
        if (!_.ok) return _;
        _.steps_evaluated += 1;
        for (i of 0..patterns.len) {
            if (val == patterns[i]) return _;
        }
        _.ok = false;
        _.failed_step = _.steps_evaluated;
        return _;
    }

    pub fn letAssign(*_, comptime T: type, val: T, out: *T): *GuardChain {
        if (!_.ok) return _;
        _.steps_evaluated += 1;
        out.* = val;
        return _;
    }

    pub fn passed(): bool {
        return _.ok;
    }

    pub fn thenValue(comptime R: type, then_val: R, else_val: R): R {
        return if (_.ok) then_val else else_val;
    }

    pub fn thenRun(comptime R: type, on_then: fn(): R, on_else: fn(): R): R {
        return if (_.ok) on_then() else on_else();
    }
}

/// Multi-pattern equality check mirroring `if let P1 | P2 | ... = val`.
pub fn matchesAny(comptime T: type, val: T, patterns: []const T): bool {
    for (i of 0..patterns.len) {
        if (val == patterns[i]) return true;
    }
    return false;
}

/// Evaluate a slice of boolean guard predicates short-circuiting on the first false.
pub fn allGuards(guards: []const bool): bool {
    for (i of 0..guards.len) {
        if (!guards[i]) return false;
    }
    return true;
}

/// Clause kind in a declarative `IfChain` AST representation (mirrors `__if_chain! @expand`).
pub enum ClauseKind {
    IfCond,
    IfLetSome,
    IfLetMulti,
    LetBind,
}

/// A single clause in a declarative chain plan.
pub struct ChainClause {
    pub kind: ClauseKind,
    pub passed: bool,

    pub static fn ifCond(cond: bool): ChainClause {
        return ChainClause{ kind: ClauseKind.IfCond, passed: cond };
    }

    pub static fn ifLetSome(is_some: bool): ChainClause {
        return ChainClause{ kind: ClauseKind.IfLetSome, passed: is_some };
    }

    pub static fn ifLetMulti(matched: bool): ChainClause {
        return ChainClause{ kind: ClauseKind.IfLetMulti, passed: matched };
    }

    pub static fn letBind(): ChainClause {
        return ChainClause{ kind: ClauseKind.LetBind, passed: true };
    }
}

/// Evaluate a sequence of declarative `ChainClause`s; returns `Matched` iff all refutable
/// clauses pass (empty clause list always returns `Matched`, matching `if_chain! { then { ... } }`).
pub fn evalClauses(clauses: []const ChainClause): ChainOutcome {
    for (i of 0..clauses.len) {
        const c = clauses[i];
        if (c.kind != ClauseKind.LetBind && !c.passed) {
            return ChainOutcome.Fallback;
        }
    }
    return ChainOutcome.Matched;
}
