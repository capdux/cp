// Type definitions for CP

export class Variable {
    id: usize,
    fn new(): Variable;
    fn fromId(id: usize): Variable;
    fn getId(): usize;
    fn eql(other: Variable): bool;
    fn cmp(other: Variable): i32;
}

export class Term {
    variable: Variable,
    coefficient: f64,
    fn new(variable: Variable, coefficient: f64): Term;
    fn negated(): Term;
    fn scaled(v: f64): Term;
    fn divided(v: f64): Term;
}

export class Expression {
    terms: std.ArrayListUnmanaged(Term),
    constant: f64,
    fn fromConstant(v: f64): Expression;
    fn fromTerm(alloc: std.mem.Allocator, term: Term): Expression;
    fn fromVariable(alloc: std.mem.Allocator, v: Variable): Expression;
    fn new(alloc: std.mem.Allocator, initial_terms: &[]Term, constant: f64): Expression;
    fn clone(alloc: std.mem.Allocator): Expression;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn negate(_: auto);
    fn pushTerm(_: auto, alloc: std.mem.Allocator, term: Term);
    fn addConstantInPlace(_: auto, v: f64);
    fn subConstantInPlace(_: auto, v: f64);
    fn mulScalarInPlace(_: auto, v: f64);
    fn divScalarInPlace(_: auto, v: f64);
    fn termCount(): usize;
}

export fn strengthCreate(a: f64, b: f64, c: f64, w: f64): f64;
export fn strengthClip(s: f64): f64;
export enum RelationalOperator {
    LessOrEqual,
    Equal,
    GreaterOrEqual
}

export fn relationalOperatorStr(op: RelationalOperator): &[]u8;
export fn relationalOperatorEq(a: RelationalOperator, b: RelationalOperator): bool;
export class WeightedRelation {
    op: RelationalOperator,
    strength: f64,
    fn EQ(s: f64): WeightedRelation;
    fn LE(s: f64): WeightedRelation;
    fn GE(s: f64): WeightedRelation;
    fn getOp(): RelationalOperator;
    fn getStrength(): f64;
}

export fn EQ(s: f64): WeightedRelation;
export fn LE(s: f64): WeightedRelation;
export fn GE(s: f64): WeightedRelation;
export class Constraint {
    id: usize,
    expression: Expression,
    op: RelationalOperator,
    strength: f64,
    fn new(e: Expression, op: RelationalOperator, strength: f64): Constraint;
    fn clone(alloc: std.mem.Allocator): Constraint;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getId(): usize;
    fn expr(_: auto): &Expression;
    fn getOp(): RelationalOperator;
    fn getStrength(): f64;
    fn eql(other: &Constraint): bool;
}

export class PartialConstraint {
    expr: Expression,
    rel: WeightedRelation,
    fn init(expr: Expression, rel: WeightedRelation): PartialConstraint;
}

export enum SymbolType {
    Invalid,
    External,
    Slack,
    ErrorSym,
    Dummy
}

export class Symbol {
    id: usize,
    kind: SymbolType,
    fn invalid(): Symbol;
    fn init(id: usize, kind: SymbolType): Symbol;
    fn symbolType(): SymbolType;
    fn eql(other: Symbol): bool;
}

export fn nearZero(value: f64): bool;
export class Row {
    cells: std.AutoHashMapUnmanaged(Symbol, f64),
    constant: f64,
    fn init(constant: f64): Row;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): Row;
    fn add(_: auto, v: f64): f64;
    fn insertSymbol(_: auto, alloc: std.mem.Allocator, s: Symbol, coefficient: f64);
    fn insertRow(_: auto, alloc: std.mem.Allocator, other: &Row, coefficient: f64): bool;
    fn remove(_: auto, s: Symbol);
    fn reverseSign(_: auto);
    fn solveForSymbol(_: auto, s: Symbol);
    fn solveForSymbols(_: auto, alloc: std.mem.Allocator, lhs: Symbol, rhs: Symbol);
    fn coefficientFor(s: Symbol): f64;
    fn substitute(_: auto, alloc: std.mem.Allocator, s: Symbol, row: &Row): bool;
}

export enum AddConstraintErrorKind {
    None,
    DuplicateConstraint,
    UnsatisfiableConstraint,
    InternalSolverError
}

export class AddConstraintError {
    kind: AddConstraintErrorKind,
    message: &[]u8,
    fn ok(): AddConstraintError;
    fn duplicate(): AddConstraintError;
    fn unsatisfiable(): AddConstraintError;
    fn internal(msg: &[]u8): AddConstraintError;
    fn isOk(): bool;
    fn isErr(): bool;
}

export enum RemoveConstraintErrorKind {
    None,
    UnknownConstraint,
    InternalSolverError
}

export class RemoveConstraintError {
    kind: RemoveConstraintErrorKind,
    message: &[]u8,
    fn ok(): RemoveConstraintError;
    fn unknown(): RemoveConstraintError;
    fn internal(msg: &[]u8): RemoveConstraintError;
    fn isOk(): bool;
    fn isErr(): bool;
}

export enum AddEditVariableError {
    None,
    DuplicateEditVariable,
    BadRequiredStrength
}

export enum RemoveEditVariableErrorKind {
    None,
    UnknownEditVariable,
    InternalSolverError
}

export class RemoveEditVariableError {
    kind: RemoveEditVariableErrorKind,
    message: &[]u8,
    fn ok(): RemoveEditVariableError;
    fn unknown(): RemoveEditVariableError;
    fn internal(msg: &[]u8): RemoveEditVariableError;
    fn isOk(): bool;
    fn isErr(): bool;
}

export enum SuggestValueErrorKind {
    None,
    UnknownEditVariable,
    InternalSolverError
}

export class SuggestValueError {
    kind: SuggestValueErrorKind,
    message: &[]u8,
    fn ok(): SuggestValueError;
    fn unknown(): SuggestValueError;
    fn internal(msg: &[]u8): SuggestValueError;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class InternalSolverError {
    ok: bool,
    message: &[]u8,
    fn success(): InternalSolverError;
    fn fail(msg: &[]u8): InternalSolverError;
}

export class VarChange {
    variable: Variable,
    value: f64,
}

export fn f64Rel(lhs: f64, r: WeightedRelation): PartialConstraint;
export fn f32Rel(lhs: f32, r: WeightedRelation): PartialConstraint;
export fn varRel(alloc: std.mem.Allocator, lhs: Variable, r: WeightedRelation): PartialConstraint;
export fn termRel(alloc: std.mem.Allocator, lhs: Term, r: WeightedRelation): PartialConstraint;
export fn exprRel(lhs: Expression, r: WeightedRelation): PartialConstraint;
export fn finishF64(pc: PartialConstraint, rhs: f64): Constraint;
export fn finishF32(pc: PartialConstraint, rhs: f32): Constraint;
export fn finishVar(alloc: std.mem.Allocator, pc: PartialConstraint, rhs: Variable): Constraint;
export fn finishTerm(alloc: std.mem.Allocator, pc: PartialConstraint, rhs: Term): Constraint;
export fn finishExpr(alloc: std.mem.Allocator, pc: PartialConstraint, rhs: Expression): Constraint;
export fn constrainVarF64(alloc: std.mem.Allocator, lhs: Variable, rel: WeightedRelation, rhs: f64): Constraint;
export fn constrainVarVar(alloc: std.mem.Allocator, lhs: Variable, rel: WeightedRelation, rhs: Variable): Constraint;
export fn constrainExprF64(lhs: Expression, rel: WeightedRelation, rhs: f64): Constraint;
export fn constrainExprVar(alloc: std.mem.Allocator, lhs: Expression, rel: WeightedRelation, rhs: Variable): Constraint;
export fn constrainExprExpr(alloc: std.mem.Allocator, lhs: Expression, rel: WeightedRelation, rhs: Expression): Constraint;
export fn constrainTermF64(alloc: std.mem.Allocator, lhs: Term, rel: WeightedRelation, rhs: f64): Constraint;
export fn constrainTermTerm(alloc: std.mem.Allocator, lhs: Term, rel: WeightedRelation, rhs: Term): Constraint;
export fn varAddF64(alloc: std.mem.Allocator, v: Variable, c: f64): Expression;
export fn varAddF32(alloc: std.mem.Allocator, v: Variable, c: f32): Expression;
export fn f64AddVar(alloc: std.mem.Allocator, c: f64, v: Variable): Expression;
export fn f32AddVar(alloc: std.mem.Allocator, c: f32, v: Variable): Expression;
export fn varAddVar(alloc: std.mem.Allocator, a: Variable, b: Variable): Expression;
export fn varAddTerm(alloc: std.mem.Allocator, v: Variable, t: Term): Expression;
export fn termAddVar(alloc: std.mem.Allocator, t: Term, v: Variable): Expression;
export fn varAddExpr(alloc: std.mem.Allocator, v: Variable, e: Expression): Expression;
export fn exprAddVar(alloc: std.mem.Allocator, e: Expression, v: Variable): Expression;
export fn varNeg(v: Variable): Term;
export fn varSubF64(alloc: std.mem.Allocator, v: Variable, c: f64): Expression;
export fn varSubF32(alloc: std.mem.Allocator, v: Variable, c: f32): Expression;
export fn f64SubVar(alloc: std.mem.Allocator, c: f64, v: Variable): Expression;
export fn f32SubVar(alloc: std.mem.Allocator, c: f32, v: Variable): Expression;
export fn varSubVar(alloc: std.mem.Allocator, a: Variable, b: Variable): Expression;
export fn varSubTerm(alloc: std.mem.Allocator, v: Variable, t: Term): Expression;
export fn termSubVar(alloc: std.mem.Allocator, t: Term, v: Variable): Expression;
export fn varSubExpr(alloc: std.mem.Allocator, v: Variable, e: Expression): Expression;
export fn exprSubVar(alloc: std.mem.Allocator, e: Expression, v: Variable): Expression;
export fn varMulF64(v: Variable, c: f64): Term;
export fn varMulF32(v: Variable, c: f32): Term;
export fn f64MulVar(c: f64, v: Variable): Term;
export fn f32MulVar(c: f32, v: Variable): Term;
export fn varDivF64(v: Variable, c: f64): Term;
export fn varDivF32(v: Variable, c: f32): Term;
export fn termMulF64(t: Term, c: f64): Term;
export fn termMulF32(t: Term, c: f32): Term;
export fn f64MulTerm(c: f64, t: Term): Term;
export fn f32MulTerm(c: f32, t: Term): Term;
export fn termDivF64(t: Term, c: f64): Term;
export fn termDivF32(t: Term, c: f32): Term;
export fn termAddF64(alloc: std.mem.Allocator, t: Term, c: f64): Expression;
export fn termAddF32(alloc: std.mem.Allocator, t: Term, c: f32): Expression;
export fn f64AddTerm(alloc: std.mem.Allocator, c: f64, t: Term): Expression;
export fn f32AddTerm(alloc: std.mem.Allocator, c: f32, t: Term): Expression;
export fn termAddTerm(alloc: std.mem.Allocator, a: Term, b: Term): Expression;
export fn termAddExpr(alloc: std.mem.Allocator, t: Term, e: Expression): Expression;
export fn exprAddTerm(alloc: std.mem.Allocator, e: Expression, t: Term): Expression;
export fn termNeg(t: Term): Term;
export fn termSubF64(alloc: std.mem.Allocator, t: Term, c: f64): Expression;
export fn termSubF32(alloc: std.mem.Allocator, t: Term, c: f32): Expression;
export fn f64SubTerm(alloc: std.mem.Allocator, c: f64, t: Term): Expression;
export fn f32SubTerm(alloc: std.mem.Allocator, c: f32, t: Term): Expression;
export fn termSubTerm(alloc: std.mem.Allocator, a: Term, b: Term): Expression;
export fn termSubExpr(alloc: std.mem.Allocator, t: Term, e: Expression): Expression;
export fn exprSubTerm(alloc: std.mem.Allocator, e: Expression, t: Term): Expression;
export fn exprMulF64(e: Expression, c: f64): Expression;
export fn exprMulF32(e: Expression, c: f32): Expression;
export fn f64MulExpr(c: f64, e: Expression): Expression;
export fn f32MulExpr(c: f32, e: Expression): Expression;
export fn exprDivF64(e: Expression, c: f64): Expression;
export fn exprDivF32(e: Expression, c: f32): Expression;
export fn exprAddF64(e: Expression, c: f64): Expression;
export fn exprAddF32(e: Expression, c: f32): Expression;
export fn f64AddExpr(c: f64, e: Expression): Expression;
export fn f32AddExpr(c: f32, e: Expression): Expression;
export fn exprAddExpr(alloc: std.mem.Allocator, a: Expression, b: Expression): Expression;
export fn exprNeg(e: Expression): Expression;
export fn exprSubF64(e: Expression, c: f64): Expression;
export fn exprSubF32(e: Expression, c: f32): Expression;
export fn f64SubExpr(c: f64, e: Expression): Expression;
export fn f32SubExpr(c: f32, e: Expression): Expression;
export fn exprSubExpr(alloc: std.mem.Allocator, a: Expression, b: Expression): Expression;
export class Solver {
    alloc: std.mem.Allocator,
    cns: std.AutoHashMapUnmanaged(usize, Tag),
    var_data: std.AutoHashMapUnmanaged(Variable, VarData),
    var_for_symbol: std.AutoHashMapUnmanaged(Symbol, Variable),
    public_changes: std.ArrayListUnmanaged(VarChange),
    changed: std.AutoHashMapUnmanaged(Variable, void),
    should_clear_changes: bool,
    rows: std.AutoHashMapUnmanaged(Symbol, Row),
    edits: std.AutoHashMapUnmanaged(Variable, EditInfo),
    infeasible_rows: std.ArrayListUnmanaged(Symbol),
    objective: Row,
    has_artificial: bool,
    artificial: Row,
    id_tick: usize,
    fn init(alloc: std.mem.Allocator): Solver;
    fn deinit(_: auto);
    fn freeAllRows(_: auto);
    fn freeAllEdits(_: auto);
    fn addConstraints(_: auto, constraints: &[]Constraint): AddConstraintError;
    fn addConstraint(_: auto, constraint: &Constraint): AddConstraintError;
    fn removeConstraint(_: auto, constraint: &Constraint): RemoveConstraintError;
    fn hasConstraint(constraint: &Constraint): bool;
    fn addEditVariable(_: auto, v: Variable, strength: f64): AddEditVariableError;
    fn removeEditVariable(_: auto, v: Variable): RemoveEditVariableError;
    fn hasEditVariable(v: Variable): bool;
    fn suggestValue(_: auto, variable: Variable, value: f64): SuggestValueError;
    fn varChanged(_: auto, v: Variable);
    fn fetchChanges(_: auto): &[]VarChange;
    fn reset(_: auto);
    fn getVarSymbol(_: auto, v: Variable): Symbol;
    fn createRow(_: auto, constraint: &Constraint): CreatedRow;
    fn chooseSubject(row: &Row, tag: &Tag): Symbol;
    fn addWithArtificialVariable(_: auto, row: &Row): ArtificialResult;
    fn substitute(_: auto, symbol: Symbol, row: &Row);
    fn optimisePrimary(_: auto): InternalSolverError;
    fn optimiseArtificial(_: auto): InternalSolverError;
    fn dualOptimise(_: auto): InternalSolverError;
    fn getEnteringSymbol(objective: &Row): Symbol;
    fn getDualEnteringSymbol(row: &Row): Symbol;
    fn anyPivotableSymbol(row: &Row): Symbol;
    fn getLeavingRow(_: auto, entering: Symbol): LeavingRow?;
    fn getMarkerLeavingRow(_: auto, marker: Symbol): LeavingRow?;
    fn removeConstraintEffects(_: auto, cn: &Constraint, tag: &Tag);
    fn removeMarkerEffects(_: auto, marker: Symbol, strength: f64);
    fn allDummies(row: &Row): bool;
    fn getValue(v: Variable): f64;
}

