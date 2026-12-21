// Cassowary constraint solving algorithm — Core types, expressions, constraints, strengths, errors, and tableau Row.
// Ported 1:1 from `crates.io/cassowary@0.3.0` (`src/lib.rs`).
//
// Based upon the work by G.J. Badros et al. in 2001. Designed primarily for use
// constraining elements in user interfaces. Constraints are linear combinations
// of problem variables with incremental updates and strength-ordered violation.

const std = @import("std");

import { ManagedVec } from "cap:col";

/// Global atomic counter for unique `Variable` IDs.
let g_variable_id: std.atomic.Value(usize) = std.atomic.Value(usize).init(1);

/// Global atomic counter for unique `Constraint` identity IDs (equivalent to `Arc<ConstraintData>` pointer identity).
let g_constraint_id: std.atomic.Value(usize) = std.atomic.Value(usize).init(1);

/// Identifies a variable for the constraint solver.
/// Each new variable is unique in the view of the solver, but copying or cloning
/// the variable produces a copy of the same variable.
pub struct Variable {
    id: usize;

    /// Produces a new unique variable for use in constraint solving.
    pub static fn new(): Variable {
        const next_id = g_variable_id.fetchAdd(1, .monotonic);
        return Variable { id: next_id };
    }

    /// Constructs a `Variable` with an explicit ID (useful for deterministic serialization/testing).
    pub static fn fromId(id: usize): Variable {
        return Variable { id: id };
    }

    /// Returns the underlying numeric identifier.
    pub fn getId(): usize {
        return _.id;
    }

    /// Equality comparison by variable ID.
    pub fn eql(other: Variable): bool {
        return _.id == other.id;
    }

    /// Ordering comparison by variable ID (-1, 0, +1).
    pub fn cmp(other: Variable): i32 {
        if (_.id < other.id) return -1;
        if (_.id > other.id) return 1;
        return 0;
    }
}

/// A variable and a coefficient to multiply that variable by.
/// This is a sub-expression in a constraint equation.
pub struct Term {
    variable: Variable;
    coefficient: f64;

    /// Construct a new `Term` from a variable and a coefficient.
    pub static fn new(variable: Variable, coefficient: f64): Term {
        return Term {
            variable: variable,
            coefficient: coefficient,
        };
    }

    /// Returns `-self` (negated coefficient).
    pub fn negated(): Term {
        return Term {
            variable: _.variable,
            coefficient: -_.coefficient,
        };
    }

    /// Returns `self * v`.
    pub fn scaled(v: f64): Term {
        return Term {
            variable: _.variable,
            coefficient: _.coefficient * v,
        };
    }

    /// Returns `self / v`.
    pub fn divided(v: f64): Term {
        return Term {
            variable: _.variable,
            coefficient: _.coefficient / v,
        };
    }
}

/// An expression that can be the left hand or right hand side of a constraint equation.
/// It is a linear combination of variables (a sum of variables weighted by coefficients),
/// plus an optional constant.
pub struct Expression {
    terms: std.ArrayListUnmanaged(Term);
    constant: f64;

    /// Constructs an expression of the form `v`, where `v` is a constant real number.
    pub static fn fromConstant(v: f64): Expression {
        return Expression {
            terms: .empty,
            constant: v,
        };
    }

    /// Constructs an expression from a single `Term` (`coeff * var + 0.0`).
    pub static fn fromTerm(alloc: std.mem.Allocator, term: Term): Expression {
        let terms = ManagedVec<Term>.init(alloc);
        terms.push(term) catch @panic("cassowary: out of memory");
        return Expression {
            terms: terms,
            constant: 0.0,
        };
    }

    /// Constructs an expression from a single `Variable` (`1.0 * var + 0.0`).
    pub static fn fromVariable(alloc: std.mem.Allocator, v: Variable): Expression {
        return Expression.fromTerm(alloc, Term.new(v, 1.0));
    }

    /// General constructor copying a slice of `Term`s plus a `constant`.
    pub static fn new(alloc: std.mem.Allocator, initial_terms: []const Term, constant: f64): Expression {
        let terms: std.ArrayListUnmanaged(Term) = .empty;
        if (initial_terms.len > 0) {
            terms.appendSlice(alloc, initial_terms) catch @panic("cassowary: out of memory");
        }
        return Expression {
            terms: terms,
            constant: constant,
        };
    }

    /// Deep-clones the expression using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): Expression {
        let copy_terms: std.ArrayListUnmanaged(Term) = .empty;
        if (_.terms.items.len > 0) {
            copy_terms.appendSlice(alloc, _.terms.items) catch @panic("cassowary: out of memory");
        }
        return Expression {
            terms: copy_terms,
            constant: _.constant,
        };
    }

    /// Releases the internal terms buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.terms.deinit(alloc);
    }

    /// Mutates this expression by multiplying it by `-1.0`.
    pub fn negate(*_) {
        _.constant = -_.constant;
        let i: usize = 0;
        while (i < _.terms.items.len) {
            _.terms.items[i].coefficient = -_.terms.items[i].coefficient;
            i += 1;
        }
    }

    /// Appends a single `Term` to this expression.
    pub fn pushTerm(*_, alloc: std.mem.Allocator, term: Term) {
        _.terms.append(alloc, term) catch @panic("cassowary: out of memory");
    }

    /// Adds a constant `v` in place.
    pub fn addConstantInPlace(*_, v: f64) {
        _.constant += v;
    }

    /// Subtracts a constant `v` in place.
    pub fn subConstantInPlace(*_, v: f64) {
        _.constant -= v;
    }

    /// Multiplies every term and the constant by `v` in place.
    pub fn mulScalarInPlace(*_, v: f64) {
        _.constant *= v;
        let i: usize = 0;
        while (i < _.terms.items.len) {
            _.terms.items[i].coefficient *= v;
            i += 1;
        }
    }

    /// Divides every term and the constant by `v` in place.
    pub fn divScalarInPlace(*_, v: f64) {
        _.constant /= v;
        let i: usize = 0;
        while (i < _.terms.items.len) {
            _.terms.items[i].coefficient /= v;
            i += 1;
        }
    }

    /// Returns the number of terms in this expression.
    pub fn termCount(): usize {
        return _.terms.items.len;
    }
}

/// Strength constants and helpers for specifying constraint violation precedence.
///
/// The strongest legal strength is `1_001_001_000.0` (`REQUIRED`). The weakest is `0.0`.
pub const REQUIRED: f64 = 1_001_001_000.0;
pub const STRONG: f64 = 1_000_000.0;
pub const MEDIUM: f64 = 1_000.0;
pub const WEAK: f64 = 1.0;

fn clampRange(x: f64, lo: f64, hi: f64): f64 {
    let v = x;
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    return v;
}

/// Create a constraint strength as a linear combination of `STRONG`, `MEDIUM`, and `WEAK`
/// strengths, corresponding to `a`, `b`, and `c` respectively, scaled by `w`.
pub fn strengthCreate(a: f64, b: f64, c: f64, w: f64): f64 {
    return clampRange(a * w, 0.0, 1000.0) * 1_000_000.0 +
        clampRange(b * w, 0.0, 1000.0) * 1000.0 +
        clampRange(c * w, 0.0, 1000.0);
}

/// Clips a strength value to the legal range `[0.0, REQUIRED]`.
pub fn strengthClip(s: f64): f64 {
    return clampRange(s, 0.0, REQUIRED);
}

/// The possible relations that a constraint can specify.
pub enum RelationalOperator {
    /// `<=`
    LessOrEqual,
    /// `==`
    Equal,
    /// `>=`
    GreaterOrEqual,
}

/// Formats a `RelationalOperator` as `"<="`, `"=="`, or `">="`.
pub fn relationalOperatorStr(op: RelationalOperator): []const u8 {
    return match (op) {
        RelationalOperator.LessOrEqual => "<=",
        RelationalOperator.Equal => "==",
        RelationalOperator.GreaterOrEqual => ">=",
    };
}

/// Equality check for two `RelationalOperator` values.
pub fn relationalOperatorEq(a: RelationalOperator, b: RelationalOperator): bool {
    return @intFromEnum(a) == @intFromEnum(b);
}

/// Syntactic sugar enum combining a `RelationalOperator` with a strength weight.
pub struct WeightedRelation {
    op: RelationalOperator;
    strength: f64;

    /// Equality relation (`==`) with the given strength.
    pub static fn EQ(s: f64): WeightedRelation {
        return WeightedRelation { op: RelationalOperator.Equal, strength: s };
    }

    /// Less-or-equal relation (`<=`) with the given strength.
    pub static fn LE(s: f64): WeightedRelation {
        return WeightedRelation { op: RelationalOperator.LessOrEqual, strength: s };
    }

    /// Greater-or-equal relation (`>=`) with the given strength.
    pub static fn GE(s: f64): WeightedRelation {
        return WeightedRelation { op: RelationalOperator.GreaterOrEqual, strength: s };
    }

    /// Returns the underlying `RelationalOperator`.
    pub fn getOp(): RelationalOperator {
        return _.op;
    }

    /// Returns the underlying strength weight.
    pub fn getStrength(): f64 {
        return _.strength;
    }
}

/// Shorthand constructor for `WeightedRelation.EQ(s)`.
pub fn EQ(s: f64): WeightedRelation {
    return WeightedRelation.EQ(s);
}

/// Shorthand constructor for `WeightedRelation.LE(s)`.
pub fn LE(s: f64): WeightedRelation {
    return WeightedRelation.LE(s);
}

/// Shorthand constructor for `WeightedRelation.GE(s)`.
pub fn GE(s: f64): WeightedRelation {
    return WeightedRelation.GE(s);
}

/// A constraint consisting of an equation governed by an `Expression`,
/// a `RelationalOperator`, and an associated strength.
///
/// Each constraint created via `Constraint.new` receives a unique identity `id`
/// (matching Rust's `Arc<ConstraintData>` pointer identity semantics for `Hash`/`Eq`).
pub struct Constraint {
    id: usize;
    expression: Expression;
    op: RelationalOperator;
    strength: f64;

    /// Construct a new constraint representing `e <op> 0.0` with `strength`.
    /// Takes ownership of `e`.
    pub static fn new(e: Expression, op: RelationalOperator, strength: f64): Constraint {
        const next_id = g_constraint_id.fetchAdd(1, .monotonic);
        return Constraint {
            id: next_id,
            expression: e,
            op: op,
            strength: strength,
        };
    }

    /// Clones this constraint preserving its identity `id` (matching `Arc::clone`).
    pub fn clone(alloc: std.mem.Allocator): Constraint {
        return Constraint {
            id: _.id,
            expression: _.expression.clone(alloc),
            op: _.op,
            strength: _.strength,
        };
    }

    /// Frees the expression's terms buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.expression.deinit(alloc);
    }

    /// Returns the unique constraint identity ID.
    pub fn getId(): usize {
        return _.id;
    }

    /// Returns a pointer to the left-hand side `Expression`.
    pub fn expr(*_): *const Expression {
        return &_.expression;
    }

    /// Returns the relational operator governing this constraint.
    pub fn getOp(): RelationalOperator {
        return _.op;
    }

    /// Returns the strength of this constraint.
    pub fn getStrength(): f64 {
        return _.strength;
    }

    /// Identity equality (same underlying constraint instance).
    pub fn eql(other: *const Constraint): bool {
        return _.id == other.id;
    }
}

/// Intermediate type used in syntactic sugar for specifying constraints (`lhs |REL| rhs`).
pub struct PartialConstraint {
    expr: Expression;
    rel: WeightedRelation;

    pub static fn init(expr: Expression, rel: WeightedRelation): PartialConstraint {
        return PartialConstraint {
            expr: expr,
            rel: rel,
        };
    }
}

/// Internal symbol classification in the simplex tableau.
pub enum SymbolType {
    Invalid,
    External,
    Slack,
    ErrorSym,
    Dummy,
}

/// Internal tableau symbol pairing a unique ID with a `SymbolType`.
pub struct Symbol {
    id: usize;
    kind: SymbolType;

    pub static fn invalid(): Symbol {
        return Symbol { id: 0, kind: SymbolType.Invalid };
    }

    pub static fn init(id: usize, kind: SymbolType): Symbol {
        return Symbol { id: id, kind: kind };
    }

    pub fn symbolType(): SymbolType {
        return _.kind;
    }

    pub fn eql(other: Symbol): bool {
        return _.id == other.id && @intFromEnum(_.kind) == @intFromEnum(other.kind);
    }
}

/// Floating-point near-zero check using Cassowary's canonical `EPS = 1e-8`.
pub fn nearZero(value: f64): bool {
    const EPS: f64 = 1e-8;
    if (value < 0.0) {
        return -value < EPS;
    } else {
        return value < EPS;
    }
}

/// A single row of the Cassowary simplex tableau:
/// `basic_symbol = constant + sum(cells[s] * s)`.
pub struct Row {
    cells: std.AutoHashMapUnmanaged(Symbol, f64);
    constant: f64;

    /// Creates an empty row with the given `constant`.
    pub static fn init(constant: f64): Row {
        return Row {
            cells: .empty,
            constant: constant,
        };
    }

    /// Releases all hash map storage for this row.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.cells.deinit(alloc);
    }

    /// Deep-clones this row.
    pub fn clone(alloc: std.mem.Allocator): Row {
        let cloned = Row.init(_.constant);
        let it = _.cells.iterator();
        while (entry := it.next()) {
            cloned.cells.put(alloc, entry.key_ptr.*, entry.value_ptr.*) catch @panic("cassowary: out of memory");
        }
        return cloned;
    }

    /// Adds `v` to the row's constant and returns the updated constant.
    pub fn add(*_, v: f64): f64 {
        _.constant += v;
        return _.constant;
    }

    /// Inserts `coefficient * s` into the row, removing `s` if the resulting
    /// coefficient is near zero.
    pub fn insertSymbol(*_, alloc: std.mem.Allocator, s: Symbol, coefficient: f64) {
        if (val_ptr := _.cells.getPtr(s)) {
            const next_val = val_ptr.* + coefficient;
            if (nearZero(next_val)) {
                * = _.cells.remove(s);
            } else {
                val_ptr.* = next_val;
            }
        } else {
            if (!nearZero(coefficient)) {
                _.cells.put(alloc, s, coefficient) catch @panic("cassowary: out of memory");
            }
        }
    }

    /// Inserts `other * coefficient` into this row. Returns `true` if the constant changed.
    pub fn insertRow(*_, alloc: std.mem.Allocator, other: *const Row, coefficient: f64): bool {
        const constant_diff = other.constant * coefficient;
        _.constant += constant_diff;
        let it = other.cells.iterator();
        while (entry := it.next()) {
            _.insertSymbol(alloc, entry.key_ptr.*, entry.value_ptr.* * coefficient);
        }
        return constant_diff != 0.0;
    }

    /// Removes symbol `s` from this row if present.
    pub fn remove(*_, s: Symbol) {
        * = _.cells.remove(s);
    }

    /// Negates the constant and every cell coefficient in this row.
    pub fn reverseSign(*_) {
        _.constant = -_.constant;
        let it = _.cells.iterator();
        while (entry := it.next()) {
            entry.value_ptr.* = -entry.value_ptr.*;
        }
    }

    /// Solves the row equation `0 = constant + sum(cells)` for `s`, removing `s`
    /// from `cells` and scaling all remaining entries by `-1.0 / coeff(s)`.
    pub fn solveForSymbol(*_, s: Symbol) {
        const removed = _.cells.fetchRemove(s) orelse @panic("cassowary: solveForSymbol missing symbol");
        const coeff = -1.0 / removed.value;
        _.constant *= coeff;
        let it = _.cells.iterator();
        while (entry := it.next()) {
            entry.value_ptr.* *= coeff;
        }
    }

    /// Solves the row equation `lhs = constant + sum(cells)` for `rhs`.
    pub fn solveForSymbols(*_, alloc: std.mem.Allocator, lhs: Symbol, rhs: Symbol) {
        _.insertSymbol(alloc, lhs, -1.0);
        _.solveForSymbol(rhs);
    }

    /// Returns the coefficient for `s` in this row, or `0.0` if absent.
    pub fn coefficientFor(s: Symbol): f64 {
        return _.cells.get(s) orelse 0.0;
    }

    /// Substitutes `s` with `row` if `s` appears in this row. Returns `true` if constant changed.
    pub fn substitute(*_, alloc: std.mem.Allocator, s: Symbol, row: *const Row): bool {
        if (removed := _.cells.fetchRemove(s)) {
            return _.insertRow(alloc, row, removed.value);
        }
        return false;
    }
}

/// The possible error conditions that `Solver.addConstraint` can fail with.
pub enum AddConstraintErrorKind {
    None,
    /// The constraint specified has already been added to the solver.
    DuplicateConstraint,
    /// The constraint is required, but unsatisfiable in conjunction with existing constraints.
    UnsatisfiableConstraint,
    /// The solver entered an invalid state.
    InternalSolverError,
}

pub struct AddConstraintError {
    kind: AddConstraintErrorKind;
    message: []const u8;

    pub static fn ok(): AddConstraintError {
        return AddConstraintError { kind: AddConstraintErrorKind.None, message: "" };
    }

    pub static fn duplicate(): AddConstraintError {
        return AddConstraintError { kind: AddConstraintErrorKind.DuplicateConstraint, message: "Duplicate constraint" };
    }

    pub static fn unsatisfiable(): AddConstraintError {
        return AddConstraintError { kind: AddConstraintErrorKind.UnsatisfiableConstraint, message: "Unsatisfiable constraint" };
    }

    pub static fn internal(msg: []const u8): AddConstraintError {
        return AddConstraintError { kind: AddConstraintErrorKind.InternalSolverError, message: msg };
    }

    pub fn isOk(): bool {
        return @intFromEnum(_.kind) == @intFromEnum(AddConstraintErrorKind.None);
    }

    pub fn isErr(): bool {
        return !_.isOk();
    }
}

/// The possible error conditions that `Solver.removeConstraint` can fail with.
pub enum RemoveConstraintErrorKind {
    None,
    /// The constraint specified was not already in the solver.
    UnknownConstraint,
    /// The solver entered an invalid state.
    InternalSolverError,
}

pub struct RemoveConstraintError {
    kind: RemoveConstraintErrorKind;
    message: []const u8;

    pub static fn ok(): RemoveConstraintError {
        return RemoveConstraintError { kind: RemoveConstraintErrorKind.None, message: "" };
    }

    pub static fn unknown(): RemoveConstraintError {
        return RemoveConstraintError { kind: RemoveConstraintErrorKind.UnknownConstraint, message: "Unknown constraint" };
    }

    pub static fn internal(msg: []const u8): RemoveConstraintError {
        return RemoveConstraintError { kind: RemoveConstraintErrorKind.InternalSolverError, message: msg };
    }

    pub fn isOk(): bool {
        return @intFromEnum(_.kind) == @intFromEnum(RemoveConstraintErrorKind.None);
    }

    pub fn isErr(): bool {
        return !_.isOk();
    }
}

/// The possible error conditions that `Solver.addEditVariable` can fail with.
pub enum AddEditVariableError {
    None,
    /// The specified variable is already marked as an edit variable in the solver.
    DuplicateEditVariable,
    /// The specified strength was `REQUIRED`, which is illegal for edit variables.
    BadRequiredStrength,
}

/// The possible error conditions that `Solver.removeEditVariable` can fail with.
pub enum RemoveEditVariableErrorKind {
    None,
    /// The specified variable was not an edit variable in the solver.
    UnknownEditVariable,
    /// The solver entered an invalid state.
    InternalSolverError,
}

pub struct RemoveEditVariableError {
    kind: RemoveEditVariableErrorKind;
    message: []const u8;

    pub static fn ok(): RemoveEditVariableError {
        return RemoveEditVariableError { kind: RemoveEditVariableErrorKind.None, message: "" };
    }

    pub static fn unknown(): RemoveEditVariableError {
        return RemoveEditVariableError { kind: RemoveEditVariableErrorKind.UnknownEditVariable, message: "Unknown edit variable" };
    }

    pub static fn internal(msg: []const u8): RemoveEditVariableError {
        return RemoveEditVariableError { kind: RemoveEditVariableErrorKind.InternalSolverError, message: msg };
    }

    pub fn isOk(): bool {
        return @intFromEnum(_.kind) == @intFromEnum(RemoveEditVariableErrorKind.None);
    }

    pub fn isErr(): bool {
        return !_.isOk();
    }
}

/// The possible error conditions that `Solver.suggestValue` can fail with.
pub enum SuggestValueErrorKind {
    None,
    /// The specified variable was not an edit variable in the solver.
    UnknownEditVariable,
    /// The solver entered an invalid state.
    InternalSolverError,
}

pub struct SuggestValueError {
    kind: SuggestValueErrorKind;
    message: []const u8;

    pub static fn ok(): SuggestValueError {
        return SuggestValueError { kind: SuggestValueErrorKind.None, message: "" };
    }

    pub static fn unknown(): SuggestValueError {
        return SuggestValueError { kind: SuggestValueErrorKind.UnknownEditVariable, message: "Unknown edit variable" };
    }

    pub static fn internal(msg: []const u8): SuggestValueError {
        return SuggestValueError { kind: SuggestValueErrorKind.InternalSolverError, message: msg };
    }

    pub fn isOk(): bool {
        return @intFromEnum(_.kind) == @intFromEnum(SuggestValueErrorKind.None);
    }

    pub fn isErr(): bool {
        return !_.isOk();
    }
}

/// Internal solver error carrying a static diagnostic message.
pub struct InternalSolverError {
    ok: bool;
    message: []const u8;

    pub static fn success(): InternalSolverError {
        return InternalSolverError { ok: true, message: "" };
    }

    pub static fn fail(msg: []const u8): InternalSolverError {
        return InternalSolverError { ok: false, message: msg };
    }
}

/// A single variable value change reported by `Solver.fetchChanges`.
pub struct VarChange {
    variable: Variable;
    value: f64;
}
