// packages/kasuari/src/expression.cp
// Linear algebraic expression (`sum(coeff_i * var_i) + constant`) matching crates.io/kasuari@0.4.13.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Variable } from "./variable.cp";
import { Term } from "./term.cp";

/// A linear expression of variables and a scalar constant (`kasuari::Expression`):
/// `terms[0] + terms[1] + ... + constant`.
pub struct Expression {
    terms: std.ArrayListUnmanaged(Term),
    constant: f64,
    alloc: std.mem.Allocator,

    /// Construct an empty expression equal to `constant` (`Expression::from_constant`).
    pub static fn fromConstant(alloc: std.mem.Allocator, c: f64): Expression {
        return Expression{
            .terms = .{},
            .constant = c,
            .alloc = alloc,
        };
    }

    /// Construct a zero expression (`0.0`).
    pub static fn zero(alloc: std.mem.Allocator): Expression {
        return Expression.fromConstant(alloc, 0.0);
    }

    /// Construct an expression from a slice of `Term`s and a `constant` (`Expression::new`).
    pub static fn init(alloc: std.mem.Allocator, initial_terms: []const Term, c: f64): !Expression {
        let list: std.ArrayListUnmanaged(Term) = .empty;
        try list.appendSlice(alloc, initial_terms);
        return Expression{
            .terms = list,
            .constant = c,
            .alloc = alloc,
        };
    }

    /// Construct an expression from a single `Term` (`Expression::from_term`).
    pub static fn fromTerm(alloc: std.mem.Allocator, t: Term): !Expression {
        let list = ManagedVec<Term>.init(alloc);
        try list.push(t);
        return Expression{
            .terms = list,
            .constant = 0.0,
            .alloc = alloc,
        };
    }

    /// Construct an expression from a slice of `Term`s with zero constant (`Expression::from_terms`).
    pub static fn fromTerms(alloc: std.mem.Allocator, initial_terms: []const Term): !Expression {
        return Expression.init(alloc, initial_terms, 0.0);
    }

    /// Construct an expression representing a single `Variable` (`1.0 * v`, `Expression::from_variable`).
    pub static fn fromVariable(alloc: std.mem.Allocator, v: Variable): !Expression {
        return Expression.fromTerm(alloc, Term.fromVariable(v));
    }

    /// Deep-clone this expression using the same allocator.
    pub fn clone(): !Expression {
        return Expression.init(_.alloc, _.terms.items, _.constant);
    }

    /// Deep-clone this expression using an explicit allocator.
    pub fn cloneWith(target_alloc: std.mem.Allocator): !Expression {
        return Expression.init(target_alloc, _.terms.items, _.constant);
    }

    /// Release all heap memory owned by this expression.
    pub fn deinit(*_) {
        _.terms.deinit(_.alloc);
    }

    /// Return a read-only slice of all terms in this expression.
    pub fn termsSlice(): []const Term {
        return _.terms.items;
    }

    /// Return the number of terms in this expression.
    pub fn termCount(): usize {
        return _.terms.items.len;
    }

    /// Add a scalar constant in place (`self += c`).
    pub fn addConstInPlace(*_, c: f64) {
        _.constant += c;
    }

    /// Subtract a scalar constant in place (`self -= c`).
    pub fn subConstInPlace(*_, c: f64) {
        _.constant -= c;
    }

    /// Add a `Term` in place (`self += term`).
    pub fn addTermInPlace(*_, t: Term): !void {
        try _.terms.append(_.alloc, t);
    }

    /// Subtract a `Term` in place (`self -= term`).
    pub fn subTermInPlace(*_, t: Term): !void {
        try _.terms.append(_.alloc, t.neg());
    }

    /// Add `coeff * v` in place.
    pub fn addVarCoeff(*_, v: Variable, coeff: f64): !void {
        try _.terms.append(_.alloc, Term.init(v, coeff));
    }

    /// Add `1.0 * v` in place.
    pub fn addVar(*_, v: Variable): !void {
        try _.terms.append(_.alloc, Term.fromVariable(v));
    }

    /// Subtract `1.0 * v` in place.
    pub fn subVar(*_, v: Variable): !void {
        try _.terms.append(_.alloc, Term.init(v, -1.0));
    }

    /// Add another `Expression` in place (`self += other`).
    pub fn addExprInPlace(*_, other: *const Expression): !void {
        _.constant += other.constant;
        try _.terms.appendSlice(_.alloc, other.terms.items);
    }

    /// Subtract another `Expression` in place (`self -= other`).
    pub fn subExprInPlace(*_, other: *const Expression): !void {
        _.constant -= other.constant;
        let i: usize = 0;
        while (i < other.terms.items.len) {
            try _.terms.append(_.alloc, other.terms.items[i].neg());
            i += 1;
        }
    }

    /// Negate this expression in place (`self = -self`).
    pub fn negateInPlace(*_) {
        _.constant = -_.constant;
        let i: usize = 0;
        while (i < _.terms.items.len) {
            _.terms.items[i].coefficient = -_.terms.items[i].coefficient;
            i += 1;
        }
    }

    /// Multiply this expression by a scalar `f64` in place (`self *= factor`).
    pub fn mulInPlace(*_, factor: f64) {
        _.constant *= factor;
        let i: usize = 0;
        while (i < _.terms.items.len) {
            _.terms.items[i].coefficient *= factor;
            i += 1;
        }
    }

    /// Divide this expression by a scalar `f64` in place (`self /= divisor`).
    pub fn divInPlace(*_, divisor: f64) {
        _.constant /= divisor;
        let i: usize = 0;
        while (i < _.terms.items.len) {
            _.terms.items[i].coefficient /= divisor;
            i += 1;
        }
    }

    /// Return a new negated copy of this expression.
    pub fn negated(): !Expression {
        let out = try _.clone();
        out.negateInPlace();
        return out;
    }

    /// Return a new copy of `self + other`.
    pub fn plus(other: *const Expression): !Expression {
        let out = try _.clone();
        try out.addExprInPlace(other);
        return out;
    }

    /// Return a new copy of `self - other`.
    pub fn minus(other: *const Expression): !Expression {
        let out = try _.clone();
        try out.subExprInPlace(other);
        return out;
    }

    /// Return a new copy of `self * factor`.
    pub fn scaled(factor: f64): !Expression {
        let out = try _.clone();
        out.mulInPlace(factor);
        return out;
    }

    /// Combine duplicate variable terms and drop near-zero terms in place.
    pub fn simplify(*_): !void {
        let merged: std.AutoHashMapUnmanaged(Variable, f64) = .{};
        defer merged.deinit(_.alloc);

        let i: usize = 0;
        while (i < _.terms.items.len) {
            const t = _.terms.items[i];
            let gop = try merged.getOrPut(_.alloc, t.variable);
            if (gop.found_existing) {
                gop.value_ptr.* += t.coefficient;
            } else {
                gop.value_ptr.* = t.coefficient;
            }
            i += 1;
        }

        _.terms.clearRetainingCapacity();
        let it = merged.iterator();
        while (entry := it.next()) {
            const c = entry.value_ptr.*;
            const abs_c = if (c < 0.0) -c else c;
            if (abs_c >= 1.0e-8) {
                try _.terms.append(_.alloc, Term.init(entry.key_ptr.*, c));
            }
        }
    }

    /// Evaluate the expression given a callback/lookup array of `(Variable, f64)` values.
    pub fn evaluateWith(values: []const struct { v: Variable, val: f64 }): f64 {
        let sum: f64 = _.constant;
        let i: usize = 0;
        while (i < _.terms.items.len) {
            const t = _.terms.items[i];
            let j: usize = 0;
            while (j < values.len) {
                if (values[j].v.eql(t.variable)) {
                    sum += t.coefficient * values[j].val;
                    break;
                }
                j += 1;
            }
            i += 1;
        }
        return sum;
    }

    /// Structural equality check between two expressions.
    pub fn eql(other: *const Expression): bool {
        if (_.constant != other.constant) return false;
        if (_.terms.items.len != other.terms.items.len) return false;
        let i: usize = 0;
        while (i < _.terms.items.len) {
            if (!_.terms.items[i].eql(other.terms.items[i])) return false;
            i += 1;
        }
        return true;
    }
}
