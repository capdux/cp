// packages/kasuari/src/ops.cp
// Algebraic expression & constraint composition helpers matching upstream operator overloads
// in `kasuari/src/variable.rs`, `kasuari/src/term.rs`, and `kasuari/src/expression.rs`.

const std = @import("std");
import { Variable } from "./variable.cp";
import { Term } from "./term.cp";
import { Expression } from "./expression.cp";
import { RelationalOperator, WeightedRelation } from "./relations.cp";
import { Strength } from "./strength.cp";
import { Constraint } from "./constraint.cp";
import { Solver } from "./solver.cp";

/// Build `v * coeff` as a `Term`.
pub fn varMul(v: Variable, coeff: f64): Term {
    return Term.init(v, coeff);
}

/// Build `v / divisor` as a `Term`.
pub fn varDiv(v: Variable, divisor: f64): Term {
    return Term.init(v, 1.0 / divisor);
}

/// Build `-v` as a `Term`.
pub fn varNeg(v: Variable): Term {
    return Term.init(v, -1.0);
}

/// Build `v + c` as an `Expression`.
pub fn varAddConst(alloc: std.mem.Allocator, v: Variable, c: f64): !Expression {
    let ex = try Expression.fromVariable(alloc, v);
    ex.addConstInPlace(c);
    return ex;
}

/// Build `v - c` as an `Expression`.
pub fn varSubConst(alloc: std.mem.Allocator, v: Variable, c: f64): !Expression {
    let ex = try Expression.fromVariable(alloc, v);
    ex.subConstInPlace(c);
    return ex;
}

/// Build `a + b` as an `Expression`.
pub fn varAddVar(alloc: std.mem.Allocator, a: Variable, b: Variable): !Expression {
    let ex = try Expression.fromVariable(alloc, a);
    errdefer ex.deinit();
    try ex.addVar(b);
    return ex;
}

/// Build `a - b` as an `Expression`.
pub fn varSubVar(alloc: std.mem.Allocator, a: Variable, b: Variable): !Expression {
    let ex = try Expression.fromVariable(alloc, a);
    errdefer ex.deinit();
    try ex.subVar(b);
    return ex;
}

/// Build `t + c` as an `Expression`.
pub fn termAddConst(alloc: std.mem.Allocator, t: Term, c: f64): !Expression {
    let ex = try Expression.fromTerm(alloc, t);
    ex.addConstInPlace(c);
    return ex;
}

/// Build `t1 + t2` as an `Expression`.
pub fn termAddTerm(alloc: std.mem.Allocator, t1: Term, t2: Term): !Expression {
    let ex = try Expression.fromTerm(alloc, t1);
    errdefer ex.deinit();
    try ex.addTermInPlace(t2);
    return ex;
}

/// Build `t1 - t2` as an `Expression`.
pub fn termSubTerm(alloc: std.mem.Allocator, t1: Term, t2: Term): !Expression {
    let ex = try Expression.fromTerm(alloc, t1);
    errdefer ex.deinit();
    try ex.subTermInPlace(t2);
    return ex;
}

/// Build a constraint `lhs <rel> rhs` directly from two expressions and a `WeightedRelation`.
pub fn relateExprs(
    alloc: std.mem.Allocator,
    lhs: *const Expression,
    rel: WeightedRelation,
    rhs: *const Expression,
): !Constraint {
    return Constraint.fromLhsRhs(alloc, lhs, rel.operator(), rhs, rel.strength());
}

/// Add a stay constraint `v == target` with strength `s` to `solver`.
pub fn addStay(solver: *Solver, v: Variable, target: f64, s: Strength): !Constraint {
    let cn = try Constraint.varConst(solver.alloc, v, RelationalOperator.Equal, target, s);
    errdefer cn.deinit();
    try solver.addConstraint(&cn);
    return cn;
}

/// Add lower and upper bound constraints `min_val <= v <= max_val` to `solver`.
pub struct BoundConstraints {
    lower: Constraint,
    upper: Constraint,

    pub fn deinit(*_) {
        _.lower.deinit();
        _.upper.deinit();
    }
}

/// Add `v >= min_val` and `v <= max_val` with strength `s` to `solver`.
pub fn addBounds(
    solver: *Solver,
    v: Variable,
    min_val: f64,
    max_val: f64,
    s: Strength,
): !BoundConstraints {
    let lo = try Constraint.varConst(solver.alloc, v, RelationalOperator.GreaterOrEqual, min_val, s);
    errdefer lo.deinit();
    let hi = try Constraint.varConst(solver.alloc, v, RelationalOperator.LessOrEqual, max_val, s);
    errdefer hi.deinit();
    try solver.addConstraint(&lo);
    try solver.addConstraint(&hi);
    return BoundConstraints{ .lower = lo, .upper = hi };
}
