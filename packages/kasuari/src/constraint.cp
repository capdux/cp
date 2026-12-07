// packages/kasuari/src/constraint.cp
// Linear constraint and partial constraint builder matching crates.io/kasuari@0.4.13.

const std = @import("std");
import { Variable } from "./variable.cp";
import { Term } from "./term.cp";
import { Expression } from "./expression.cp";
import { RelationalOperator, WeightedRelation } from "./relations.cp";
import { Strength } from "./strength.cp";

/// Global atomic counter guaranteeing unique `Constraint` identity IDs
/// (mirrors upstream `Constraint(Arc<ConstraintData>)` pointer identity).
let next_constraint_id: std.atomic.Value(usize) = std.atomic.Value(usize).init(1);

/// A linear constraint of the form `expression <op> 0.0` with an associated `Strength`
/// (`kasuari::Constraint`).
///
/// For example, `x + y <= 10` is represented as `(x + y - 10) <= 0`.
pub struct Constraint {
    id: usize,
    expr_val: Expression,
    op_val: RelationalOperator,
    strength_val: Strength,

    /// Construct a new `Constraint` taking ownership of `expression` (`Constraint::new`).
    pub static fn init(
        expression: Expression,
        operator: RelationalOperator,
        s: Strength,
    ): Constraint {
        const assigned = next_constraint_id.fetchAdd(1, .monotonic);
        return Constraint{
            .id = assigned,
            .expr_val = expression,
            .op_val = operator,
            .strength_val = s,
        };
    }

    /// Construct a constraint `lhs <op> rhs` from two expressions (`lhs - rhs <op> 0`).
    pub static fn fromLhsRhs(
        alloc: std.mem.Allocator,
        lhs: *const Expression,
        operator: RelationalOperator,
        rhs: *const Expression,
        s: Strength,
    ): !Constraint {
        let diff = try lhs.cloneWith(alloc);
        try diff.subExprInPlace(rhs);
        return Constraint.init(diff, operator, s);
    }

    /// Construct a constraint `v <op> constant` (e.g. `x == 100.0`, `x >= 0.0`).
    pub static fn varConst(
        alloc: std.mem.Allocator,
        v: Variable,
        operator: RelationalOperator,
        c: f64,
        s: Strength,
    ): !Constraint {
        let ex = try Expression.fromVariable(alloc, v);
        ex.subConstInPlace(c);
        return Constraint.init(ex, operator, s);
    }

    /// Construct a constraint `v1 <op> v2 + offset` (e.g. `right == left + 10.0`).
    pub static fn varRelVar(
        alloc: std.mem.Allocator,
        lhs: Variable,
        operator: RelationalOperator,
        rhs: Variable,
        offset: f64,
        s: Strength,
    ): !Constraint {
        let ex = try Expression.fromVariable(alloc, lhs);
        try ex.subVar(rhs);
        ex.subConstInPlace(offset);
        return Constraint.init(ex, operator, s);
    }

    /// Construct a constraint from a slice of `Term`s and constant (`terms + c <op> 0`).
    pub static fn fromTerms(
        alloc: std.mem.Allocator,
        term_list: []const Term,
        c: f64,
        operator: RelationalOperator,
        s: Strength,
    ): !Constraint {
        const ex = try Expression.init(alloc, term_list, c);
        return Constraint.init(ex, operator, s);
    }

    /// Clone this constraint while preserving its unique identity `id`
    /// (so `Solver.hasConstraint` / `Solver.removeConstraint` match the same constraint).
    pub fn clone(): !Constraint {
        const ex_copy = try _.expr_val.clone();
        return Constraint{
            .id = _.id,
            .expr_val = ex_copy,
            .op_val = _.op_val,
            .strength_val = _.strength_val,
        };
    }

    /// Clone with a specific allocator, preserving identity `id`.
    pub fn cloneWith(target_alloc: std.mem.Allocator): !Constraint {
        const ex_copy = try _.expr_val.cloneWith(target_alloc);
        return Constraint{
            .id = _.id,
            .expr_val = ex_copy,
            .op_val = _.op_val,
            .strength_val = _.strength_val,
        };
    }

    /// Free heap memory owned by this constraint's expression.
    pub fn deinit(*_) {
        _.expr_val.deinit();
    }

    /// Return the unique identity ID of this constraint.
    pub fn constraintId(): usize {
        return _.id;
    }

    /// Return a copy of the constraint's `Expression` header (`Constraint::expr`).
    pub fn expr(): Expression {
        return _.expr_val;
    }

    /// Borrow a read-only pointer to the constraint's `Expression` via pointer receiver.
    pub fn exprPtr(*_): *const Expression {
        return &_.expr_val;
    }

    /// Return the slice of terms in this constraint's expression.
    pub fn terms(): []const Term {
        return _.expr_val.termsSlice();
    }

    /// Return the scalar constant of this constraint's expression.
    pub fn constant(): f64 {
        return _.expr_val.constant;
    }

    /// Return the constraint's `RelationalOperator` (`Constraint::op`).
    pub fn op(): RelationalOperator {
        return _.op_val;
    }

    /// Return the constraint's `Strength` (`Constraint::strength`).
    pub fn strength(): Strength {
        return _.strength_val;
    }

    /// Identity equality comparison (`Constraint::eq` by ID).
    pub fn eql(other: *const Constraint): bool {
        return _.id == other.id;
    }
}

/// Intermediate builder pairing an `Expression` and a `WeightedRelation` (`kasuari::PartialConstraint`).
/// Complete it by supplying a RHS constant, variable, term, or expression.
pub struct PartialConstraint {
    lhs: Expression,
    relation: WeightedRelation,

    /// Construct a `PartialConstraint` (`PartialConstraint::new`).
    pub static fn init(expression: Expression, rel: WeightedRelation): PartialConstraint {
        return PartialConstraint{
            .lhs = expression,
            .relation = rel,
        };
    }

    /// Complete the constraint against a scalar constant `rhs` (`lhs <rel> rhs`).
    pub fn withConstant(*_, rhs: f64): Constraint {
        let ex = _.lhs;
        ex.subConstInPlace(rhs);
        return Constraint.init(ex, _.relation.operator(), _.relation.strength());
    }

    /// Complete the constraint against a `Variable` `rhs` (`lhs <rel> rhs`).
    pub fn withVariable(*_, rhs: Variable): !Constraint {
        let ex = _.lhs;
        try ex.subVar(rhs);
        return Constraint.init(ex, _.relation.operator(), _.relation.strength());
    }

    /// Complete the constraint against a `Term` `rhs` (`lhs <rel> rhs`).
    pub fn withTerm(*_, rhs: Term): !Constraint {
        let ex = _.lhs;
        try ex.subTermInPlace(rhs);
        return Constraint.init(ex, _.relation.operator(), _.relation.strength());
    }

    /// Complete the constraint against an `Expression` `rhs` (`lhs <rel> rhs`).
    pub fn withExpression(*_, rhs: *const Expression): !Constraint {
        let ex = _.lhs;
        try ex.subExprInPlace(rhs);
        return Constraint.init(ex, _.relation.operator(), _.relation.strength());
    }
}
