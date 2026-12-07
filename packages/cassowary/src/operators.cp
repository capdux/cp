// Cassowary constraint expression & relation operators.
// Ported 1:1 from `crates.io/cassowary@0.3.0` (`src/operators.rs`).
//
// Provides full algebraic combinators for `Variable`, `Term`, `Expression`,
// `f64`, `f32`, `WeightedRelation`, `PartialConstraint`, and `Constraint`.

const std = @import("std");

import {
    Variable,
    Term,
    Expression,
    WeightedRelation,
    PartialConstraint,
    Constraint,
} from "./types.cp";

// ============================================================================
// Relation (PartialConstraint construction & finishing)
// ============================================================================

/// `f64 |rel|` -> `PartialConstraint`
pub fn f64Rel(lhs: f64, r: WeightedRelation): PartialConstraint {
    return PartialConstraint.init(Expression.fromConstant(lhs), r);
}

/// `f32 |rel|` -> `PartialConstraint`
pub fn f32Rel(lhs: f32, r: WeightedRelation): PartialConstraint {
    return f64Rel(@as(f64, lhs), r);
}

/// `Variable |rel|` -> `PartialConstraint`
pub fn varRel(alloc: std.mem.Allocator, lhs: Variable, r: WeightedRelation): PartialConstraint {
    return PartialConstraint.init(Expression.fromVariable(alloc, lhs), r);
}

/// `Term |rel|` -> `PartialConstraint`
pub fn termRel(alloc: std.mem.Allocator, lhs: Term, r: WeightedRelation): PartialConstraint {
    return PartialConstraint.init(Expression.fromTerm(alloc, lhs), r);
}

/// `Expression |rel|` -> `PartialConstraint` (takes ownership of `lhs`)
pub fn exprRel(lhs: Expression, r: WeightedRelation): PartialConstraint {
    return PartialConstraint.init(lhs, r);
}

/// Finishes `PartialConstraint | rhs: f64` -> `Constraint`
pub fn finishF64(pc: PartialConstraint, rhs: f64): Constraint {
    let e = Expression { terms: pc.expr.terms, constant: pc.expr.constant };
    e.subConstantInPlace(rhs);
    return Constraint.new(e, pc.rel.op, pc.rel.strength);
}

/// Finishes `PartialConstraint | rhs: f32` -> `Constraint`
pub fn finishF32(pc: PartialConstraint, rhs: f32): Constraint {
    return finishF64(pc, @as(f64, rhs));
}

/// Finishes `PartialConstraint | rhs: Variable` -> `Constraint`
pub fn finishVar(alloc: std.mem.Allocator, pc: PartialConstraint, rhs: Variable): Constraint {
    let e = Expression { terms: pc.expr.terms, constant: pc.expr.constant };
    e.pushTerm(alloc, Term.new(rhs, -1.0));
    return Constraint.new(e, pc.rel.op, pc.rel.strength);
}

/// Finishes `PartialConstraint | rhs: Term` -> `Constraint`
pub fn finishTerm(alloc: std.mem.Allocator, pc: PartialConstraint, rhs: Term): Constraint {
    let e = Expression { terms: pc.expr.terms, constant: pc.expr.constant };
    e.pushTerm(alloc, rhs.negated());
    return Constraint.new(e, pc.rel.op, pc.rel.strength);
}

/// Finishes `PartialConstraint | rhs: Expression` -> `Constraint` (consumes both `pc.expr` and `rhs`)
pub fn finishExpr(alloc: std.mem.Allocator, pc: PartialConstraint, rhs: Expression): Constraint {
    let lhs = Expression { terms: pc.expr.terms, constant: pc.expr.constant };
    let r = Expression { terms: rhs.terms, constant: rhs.constant };
    r.negate();
    let i: usize = 0;
    while (i < r.terms.items.len) {
        lhs.pushTerm(alloc, r.terms.items[i]);
        i += 1;
    }
    lhs.addConstantInPlace(r.constant);
    r.deinit(alloc);
    return Constraint.new(lhs, pc.rel.op, pc.rel.strength);
}

// ============================================================================
// Direct Constraint Shorthand Builders
// ============================================================================

/// Builds `lhs <rel> rhs` (`Variable` vs `f64`).
pub fn constrainVarF64(alloc: std.mem.Allocator, lhs: Variable, rel: WeightedRelation, rhs: f64): Constraint {
    return finishF64(varRel(alloc, lhs, rel), rhs);
}

/// Builds `lhs <rel> rhs` (`Variable` vs `Variable`).
pub fn constrainVarVar(alloc: std.mem.Allocator, lhs: Variable, rel: WeightedRelation, rhs: Variable): Constraint {
    return finishVar(alloc, varRel(alloc, lhs, rel), rhs);
}

/// Builds `lhs <rel> rhs` (`Expression` vs `f64`, consumes `lhs`).
pub fn constrainExprF64(lhs: Expression, rel: WeightedRelation, rhs: f64): Constraint {
    return finishF64(exprRel(lhs, rel), rhs);
}

/// Builds `lhs <rel> rhs` (`Expression` vs `Variable`, consumes `lhs`).
pub fn constrainExprVar(alloc: std.mem.Allocator, lhs: Expression, rel: WeightedRelation, rhs: Variable): Constraint {
    return finishVar(alloc, exprRel(lhs, rel), rhs);
}

/// Builds `lhs <rel> rhs` (`Expression` vs `Expression`, consumes both).
pub fn constrainExprExpr(alloc: std.mem.Allocator, lhs: Expression, rel: WeightedRelation, rhs: Expression): Constraint {
    return finishExpr(alloc, exprRel(lhs, rel), rhs);
}

/// Builds `lhs <rel> rhs` (`Term` vs `f64`).
pub fn constrainTermF64(alloc: std.mem.Allocator, lhs: Term, rel: WeightedRelation, rhs: f64): Constraint {
    return finishF64(termRel(alloc, lhs, rel), rhs);
}

/// Builds `lhs <rel> rhs` (`Term` vs `Term`).
pub fn constrainTermTerm(alloc: std.mem.Allocator, lhs: Term, rel: WeightedRelation, rhs: Term): Constraint {
    return finishTerm(alloc, termRel(alloc, lhs, rel), rhs);
}

// ============================================================================
// Variable operators
// ============================================================================

/// `Variable + f64` -> `Expression`
pub fn varAddF64(alloc: std.mem.Allocator, v: Variable, c: f64): Expression {
    const terms: [1]Term = [Term.new(v, 1.0)];
    return Expression.new(alloc, terms[0..1], c);
}

/// `Variable + f32` -> `Expression`
pub fn varAddF32(alloc: std.mem.Allocator, v: Variable, c: f32): Expression {
    return varAddF64(alloc, v, @as(f64, c));
}

/// `f64 + Variable` -> `Expression`
pub fn f64AddVar(alloc: std.mem.Allocator, c: f64, v: Variable): Expression {
    return varAddF64(alloc, v, c);
}

/// `f32 + Variable` -> `Expression`
pub fn f32AddVar(alloc: std.mem.Allocator, c: f32, v: Variable): Expression {
    return varAddF64(alloc, v, @as(f64, c));
}

/// `Variable + Variable` -> `Expression`
pub fn varAddVar(alloc: std.mem.Allocator, a: Variable, b: Variable): Expression {
    const terms: [2]Term = [Term.new(a, 1.0), Term.new(b, 1.0)];
    return Expression.new(alloc, terms[0..2], 0.0);
}

/// `Variable + Term` -> `Expression`
pub fn varAddTerm(alloc: std.mem.Allocator, v: Variable, t: Term): Expression {
    const terms: [2]Term = [Term.new(v, 1.0), t];
    return Expression.new(alloc, terms[0..2], 0.0);
}

/// `Term + Variable` -> `Expression`
pub fn termAddVar(alloc: std.mem.Allocator, t: Term, v: Variable): Expression {
    const terms: [2]Term = [t, Term.new(v, 1.0)];
    return Expression.new(alloc, terms[0..2], 0.0);
}

/// `Variable + Expression` -> `Expression` (consumes `e`)
pub fn varAddExpr(alloc: std.mem.Allocator, v: Variable, e: Expression): Expression {
    let out = Expression { terms: e.terms, constant: e.constant };
    out.pushTerm(alloc, Term.new(v, 1.0));
    return out;
}

/// `Expression + Variable` -> `Expression` (consumes `e`)
pub fn exprAddVar(alloc: std.mem.Allocator, e: Expression, v: Variable): Expression {
    let out = Expression { terms: e.terms, constant: e.constant };
    out.pushTerm(alloc, Term.new(v, 1.0));
    return out;
}

/// `-Variable` -> `Term`
pub fn varNeg(v: Variable): Term {
    return Term.new(v, -1.0);
}

/// `Variable - f64` -> `Expression`
pub fn varSubF64(alloc: std.mem.Allocator, v: Variable, c: f64): Expression {
    const terms: [1]Term = [Term.new(v, 1.0)];
    return Expression.new(alloc, terms[0..1], -c);
}

/// `Variable - f32` -> `Expression`
pub fn varSubF32(alloc: std.mem.Allocator, v: Variable, c: f32): Expression {
    return varSubF64(alloc, v, @as(f64, c));
}

/// `f64 - Variable` -> `Expression`
pub fn f64SubVar(alloc: std.mem.Allocator, c: f64, v: Variable): Expression {
    const terms: [1]Term = [Term.new(v, -1.0)];
    return Expression.new(alloc, terms[0..1], c);
}

/// `f32 - Variable` -> `Expression`
pub fn f32SubVar(alloc: std.mem.Allocator, c: f32, v: Variable): Expression {
    return f64SubVar(alloc, @as(f64, c), v);
}

/// `Variable - Variable` -> `Expression`
pub fn varSubVar(alloc: std.mem.Allocator, a: Variable, b: Variable): Expression {
    const terms: [2]Term = [Term.new(a, 1.0), Term.new(b, -1.0)];
    return Expression.new(alloc, terms[0..2], 0.0);
}

/// `Variable - Term` -> `Expression`
pub fn varSubTerm(alloc: std.mem.Allocator, v: Variable, t: Term): Expression {
    const terms: [2]Term = [Term.new(v, 1.0), t.negated()];
    return Expression.new(alloc, terms[0..2], 0.0);
}

/// `Term - Variable` -> `Expression`
pub fn termSubVar(alloc: std.mem.Allocator, t: Term, v: Variable): Expression {
    const terms: [2]Term = [t, Term.new(v, -1.0)];
    return Expression.new(alloc, terms[0..2], 0.0);
}

/// `Variable - Expression` -> `Expression` (consumes `e`)
pub fn varSubExpr(alloc: std.mem.Allocator, v: Variable, e: Expression): Expression {
    let out = Expression { terms: e.terms, constant: e.constant };
    out.negate();
    out.pushTerm(alloc, Term.new(v, 1.0));
    return out;
}

/// `Expression - Variable` -> `Expression` (consumes `e`)
pub fn exprSubVar(alloc: std.mem.Allocator, e: Expression, v: Variable): Expression {
    let out = Expression { terms: e.terms, constant: e.constant };
    out.pushTerm(alloc, Term.new(v, -1.0));
    return out;
}

/// `Variable * f64` -> `Term`
pub fn varMulF64(v: Variable, c: f64): Term {
    return Term.new(v, c);
}

/// `Variable * f32` -> `Term`
pub fn varMulF32(v: Variable, c: f32): Term {
    return Term.new(v, @as(f64, c));
}

/// `f64 * Variable` -> `Term`
pub fn f64MulVar(c: f64, v: Variable): Term {
    return Term.new(v, c);
}

/// `f32 * Variable` -> `Term`
pub fn f32MulVar(c: f32, v: Variable): Term {
    return Term.new(v, @as(f64, c));
}

/// `Variable / f64` -> `Term`
pub fn varDivF64(v: Variable, c: f64): Term {
    return Term.new(v, 1.0 / c);
}

/// `Variable / f32` -> `Term`
pub fn varDivF32(v: Variable, c: f32): Term {
    return Term.new(v, 1.0 / @as(f64, c));
}

// ============================================================================
// Term operators
// ============================================================================

/// `Term * f64` -> `Term`
pub fn termMulF64(t: Term, c: f64): Term {
    return t.scaled(c);
}

/// `Term * f32` -> `Term`
pub fn termMulF32(t: Term, c: f32): Term {
    return t.scaled(@as(f64, c));
}

/// `f64 * Term` -> `Term`
pub fn f64MulTerm(c: f64, t: Term): Term {
    return t.scaled(c);
}

/// `f32 * Term` -> `Term`
pub fn f32MulTerm(c: f32, t: Term): Term {
    return t.scaled(@as(f64, c));
}

/// `Term / f64` -> `Term`
pub fn termDivF64(t: Term, c: f64): Term {
    return t.divided(c);
}

/// `Term / f32` -> `Term`
pub fn termDivF32(t: Term, c: f32): Term {
    return t.divided(@as(f64, c));
}

/// `Term + f64` -> `Expression`
pub fn termAddF64(alloc: std.mem.Allocator, t: Term, c: f64): Expression {
    const terms: [1]Term = [t];
    return Expression.new(alloc, terms[0..1], c);
}

/// `Term + f32` -> `Expression`
pub fn termAddF32(alloc: std.mem.Allocator, t: Term, c: f32): Expression {
    return termAddF64(alloc, t, @as(f64, c));
}

/// `f64 + Term` -> `Expression`
pub fn f64AddTerm(alloc: std.mem.Allocator, c: f64, t: Term): Expression {
    return termAddF64(alloc, t, c);
}

/// `f32 + Term` -> `Expression`
pub fn f32AddTerm(alloc: std.mem.Allocator, c: f32, t: Term): Expression {
    return termAddF64(alloc, t, @as(f64, c));
}

/// `Term + Term` -> `Expression`
pub fn termAddTerm(alloc: std.mem.Allocator, a: Term, b: Term): Expression {
    const terms: [2]Term = [a, b];
    return Expression.new(alloc, terms[0..2], 0.0);
}

/// `Term + Expression` -> `Expression` (consumes `e`)
pub fn termAddExpr(alloc: std.mem.Allocator, t: Term, e: Expression): Expression {
    let out = Expression { terms: e.terms, constant: e.constant };
    out.pushTerm(alloc, t);
    return out;
}

/// `Expression + Term` -> `Expression` (consumes `e`)
pub fn exprAddTerm(alloc: std.mem.Allocator, e: Expression, t: Term): Expression {
    let out = Expression { terms: e.terms, constant: e.constant };
    out.pushTerm(alloc, t);
    return out;
}

/// `-Term` -> `Term`
pub fn termNeg(t: Term): Term {
    return t.negated();
}

/// `Term - f64` -> `Expression`
pub fn termSubF64(alloc: std.mem.Allocator, t: Term, c: f64): Expression {
    const terms: [1]Term = [t];
    return Expression.new(alloc, terms[0..1], -c);
}

/// `Term - f32` -> `Expression`
pub fn termSubF32(alloc: std.mem.Allocator, t: Term, c: f32): Expression {
    return termSubF64(alloc, t, @as(f64, c));
}

/// `f64 - Term` -> `Expression`
pub fn f64SubTerm(alloc: std.mem.Allocator, c: f64, t: Term): Expression {
    const terms: [1]Term = [t.negated()];
    return Expression.new(alloc, terms[0..1], c);
}

/// `f32 - Term` -> `Expression`
pub fn f32SubTerm(alloc: std.mem.Allocator, c: f32, t: Term): Expression {
    return f64SubTerm(alloc, @as(f64, c), t);
}

/// `Term - Term` -> `Expression`
pub fn termSubTerm(alloc: std.mem.Allocator, a: Term, b: Term): Expression {
    const terms: [2]Term = [a, b.negated()];
    return Expression.new(alloc, terms[0..2], 0.0);
}

/// `Term - Expression` -> `Expression` (consumes `e`)
pub fn termSubExpr(alloc: std.mem.Allocator, t: Term, e: Expression): Expression {
    let out = Expression { terms: e.terms, constant: e.constant };
    out.negate();
    out.pushTerm(alloc, t);
    return out;
}

/// `Expression - Term` -> `Expression` (consumes `e`)
pub fn exprSubTerm(alloc: std.mem.Allocator, e: Expression, t: Term): Expression {
    let out = Expression { terms: e.terms, constant: e.constant };
    out.pushTerm(alloc, t.negated());
    return out;
}

// ============================================================================
// Expression operators
// ============================================================================

/// `Expression * f64` -> `Expression` (consumes `e`)
pub fn exprMulF64(e: Expression, c: f64): Expression {
    let out = Expression { terms: e.terms, constant: e.constant };
    out.mulScalarInPlace(c);
    return out;
}

/// `Expression * f32` -> `Expression` (consumes `e`)
pub fn exprMulF32(e: Expression, c: f32): Expression {
    return exprMulF64(e, @as(f64, c));
}

/// `f64 * Expression` -> `Expression` (consumes `e`)
pub fn f64MulExpr(c: f64, e: Expression): Expression {
    return exprMulF64(e, c);
}

/// `f32 * Expression` -> `Expression` (consumes `e`)
pub fn f32MulExpr(c: f32, e: Expression): Expression {
    return exprMulF64(e, @as(f64, c));
}

/// `Expression / f64` -> `Expression` (consumes `e`)
pub fn exprDivF64(e: Expression, c: f64): Expression {
    let out = Expression { terms: e.terms, constant: e.constant };
    out.divScalarInPlace(c);
    return out;
}

/// `Expression / f32` -> `Expression` (consumes `e`)
pub fn exprDivF32(e: Expression, c: f32): Expression {
    return exprDivF64(e, @as(f64, c));
}

/// `Expression + f64` -> `Expression` (consumes `e`)
pub fn exprAddF64(e: Expression, c: f64): Expression {
    let out = Expression { terms: e.terms, constant: e.constant };
    out.addConstantInPlace(c);
    return out;
}

/// `Expression + f32` -> `Expression` (consumes `e`)
pub fn exprAddF32(e: Expression, c: f32): Expression {
    return exprAddF64(e, @as(f64, c));
}

/// `f64 + Expression` -> `Expression` (consumes `e`)
pub fn f64AddExpr(c: f64, e: Expression): Expression {
    return exprAddF64(e, c);
}

/// `f32 + Expression` -> `Expression` (consumes `e`)
pub fn f32AddExpr(c: f32, e: Expression): Expression {
    return exprAddF64(e, @as(f64, c));
}

/// `Expression + Expression` -> `Expression` (consumes both `a` and `b`)
pub fn exprAddExpr(alloc: std.mem.Allocator, a: Expression, b: Expression): Expression {
    let out = Expression { terms: a.terms, constant: a.constant };
    let rhs = Expression { terms: b.terms, constant: b.constant };
    let i: usize = 0;
    while (i < rhs.terms.items.len) {
        out.pushTerm(alloc, rhs.terms.items[i]);
        i += 1;
    }
    out.addConstantInPlace(rhs.constant);
    rhs.deinit(alloc);
    return out;
}

/// `-Expression` -> `Expression` (consumes `e`)
pub fn exprNeg(e: Expression): Expression {
    let out = Expression { terms: e.terms, constant: e.constant };
    out.negate();
    return out;
}

/// `Expression - f64` -> `Expression` (consumes `e`)
pub fn exprSubF64(e: Expression, c: f64): Expression {
    let out = Expression { terms: e.terms, constant: e.constant };
    out.subConstantInPlace(c);
    return out;
}

/// `Expression - f32` -> `Expression` (consumes `e`)
pub fn exprSubF32(e: Expression, c: f32): Expression {
    return exprSubF64(e, @as(f64, c));
}

/// `f64 - Expression` -> `Expression` (consumes `e`)
pub fn f64SubExpr(c: f64, e: Expression): Expression {
    let out = Expression { terms: e.terms, constant: e.constant };
    out.negate();
    out.addConstantInPlace(c);
    return out;
}

/// `f32 - Expression` -> `Expression` (consumes `e`)
pub fn f32SubExpr(c: f32, e: Expression): Expression {
    return f64SubExpr(@as(f64, c), e);
}

/// `Expression - Expression` -> `Expression` (consumes both `a` and `b`)
pub fn exprSubExpr(alloc: std.mem.Allocator, a: Expression, b: Expression): Expression {
    let out = Expression { terms: a.terms, constant: a.constant };
    let rhs = Expression { terms: b.terms, constant: b.constant };
    rhs.negate();
    let i: usize = 0;
    while (i < rhs.terms.items.len) {
        out.pushTerm(alloc, rhs.terms.items[i]);
        i += 1;
    }
    out.addConstantInPlace(rhs.constant);
    rhs.deinit(alloc);
    return out;
}
