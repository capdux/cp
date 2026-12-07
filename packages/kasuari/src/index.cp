// Source: crates.io/kasuari@0.4.13 (https://github.com/ratatui/kasuari, MIT OR Apache-2.0) | Upstream LOC: 2601 -> CP LOC: 2202 (84.7%)
// Cassowary incremental linear constraint solving algorithm in pure CP.
// Port of ratatui/kasuari (used by Ratatui layout engine and UI constraint systems).

const std = @import("std");

export {
    SolverError,
    InternalSolverError,
    AddConstraintError,
    RemoveConstraintError,
    AddEditVariableError,
    RemoveEditVariableError,
    SuggestValueError,
} from "./error.cp";

export {
    Strength,
    REQUIRED,
    STRONG,
    MEDIUM,
    WEAK,
    ZERO,
} from "./strength.cp";

export {
    RelationalOperator,
    WeightedRelation,
} from "./relations.cp";

export {
    Variable,
    VarChange,
} from "./variable.cp";

export { Term } from "./term.cp";
export { Expression } from "./expression.cp";
export { Constraint, PartialConstraint } from "./constraint.cp";
export {
    NEAR_ZERO_EPS,
    SymbolKind,
    Symbol,
    nearZero,
    Row,
} from "./row.cp";
export { Solver } from "./solver.cp";
export {
    varMul,
    varDiv,
    varNeg,
    varAddConst,
    varSubConst,
    varAddVar,
    varSubVar,
    termAddConst,
    termAddTerm,
    termSubTerm,
    relateExprs,
    addStay,
    BoundConstraints,
    addBounds,
} from "./ops.cp";

import { Variable } from "./variable.cp";
import { Term } from "./term.cp";
import { Expression } from "./expression.cp";
import { RelationalOperator, WeightedRelation } from "./relations.cp";
import { Strength } from "./strength.cp";
import { Constraint, PartialConstraint } from "./constraint.cp";

/// Create a new unique `Variable`.
pub fn variable(): Variable {
    return Variable.init();
}

/// Create a `Term` (`coeff * v`).
pub fn term(v: Variable, coeff: f64): Term {
    return Term.init(v, coeff);
}

/// Create a constant `Expression` using the default page allocator.
pub fn constantExpr(c: f64): Expression {
    return Expression.fromConstant(std.heap.page_allocator, c);
}

/// Create a single-variable `Expression` (`1.0 * v`) using the default page allocator.
pub fn varExpr(v: Variable): !Expression {
    return Expression.fromVariable(std.heap.page_allocator, v);
}

/// Build an equality constraint `v == c` with strength `s`.
pub fn eqConst(v: Variable, c: f64, s: Strength): !Constraint {
    return Constraint.varConst(std.heap.page_allocator, v, RelationalOperator.Equal, c, s);
}

/// Build a less-than-or-equal constraint `v <= c` with strength `s`.
pub fn leConst(v: Variable, c: f64, s: Strength): !Constraint {
    return Constraint.varConst(std.heap.page_allocator, v, RelationalOperator.LessOrEqual, c, s);
}

/// Build a greater-than-or-equal constraint `v >= c` with strength `s`.
pub fn geConst(v: Variable, c: f64, s: Strength): !Constraint {
    return Constraint.varConst(std.heap.page_allocator, v, RelationalOperator.GreaterOrEqual, c, s);
}

/// Build an equality constraint `lhs == rhs + offset` with strength `s`.
pub fn eqVar(lhs: Variable, rhs: Variable, offset: f64, s: Strength): !Constraint {
    return Constraint.varRelVar(std.heap.page_allocator, lhs, RelationalOperator.Equal, rhs, offset, s);
}

/// Build a less-than-or-equal constraint `lhs <= rhs + offset` with strength `s`.
pub fn leVar(lhs: Variable, rhs: Variable, offset: f64, s: Strength): !Constraint {
    return Constraint.varRelVar(std.heap.page_allocator, lhs, RelationalOperator.LessOrEqual, rhs, offset, s);
}

/// Build a greater-than-or-equal constraint `lhs >= rhs + offset` with strength `s`.
pub fn geVar(lhs: Variable, rhs: Variable, offset: f64, s: Strength): !Constraint {
    return Constraint.varRelVar(std.heap.page_allocator, lhs, RelationalOperator.GreaterOrEqual, rhs, offset, s);
}

/// Start a `PartialConstraint` from an expression and a `WeightedRelation`.
pub fn partial(ex: Expression, rel: WeightedRelation): PartialConstraint {
    return PartialConstraint.init(ex, rel);
}
