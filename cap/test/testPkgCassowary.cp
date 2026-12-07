// cap/test/testPkgCassowary.cp — Comprehensive tests for cassowary package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Variable,
    Term,
    Expression,
    REQUIRED,
    STRONG,
    MEDIUM,
    WEAK,
    strengthCreate,
    strengthClip,
    RelationalOperator,
    relationalOperatorStr,
    EQ,
    LE,
    GE,
    Constraint,
    Solver,
    AddConstraintErrorKind,
    AddEditVariableError,
    SuggestValueErrorKind,
    constrainVarF64,
    constrainVarVar,
    constrainExprF64,
    constrainExprExpr,
    varSubVar,
    exprDivF64,
    varAddF64,
    nearZero,
} from "cassowary";

fn approxEq(a: f64, b: f64): bool {
    return nearZero(a - b);
}

test("cassowary: strengths, operators, and variables", () => {
    expect(REQUIRED == 1_001_001_000.0).toBe(true);
    expect(STRONG == 1_000_000.0).toBe(true);
    expect(MEDIUM == 1_000.0).toBe(true);
    expect(WEAK == 1.0).toBe(true);
    expect(strengthCreate(1.0, 0.0, 0.0, 1.0) == STRONG).toBe(true);
    expect(strengthClip(-5.0) == 0.0).toBe(true);
    expect(strengthClip(REQUIRED * 2.0) == REQUIRED).toBe(true);

    expect(relationalOperatorStr(RelationalOperator.Equal).len == 2).toBe(true);
    expect(relationalOperatorStr(RelationalOperator.LessOrEqual).len == 2).toBe(true);
    expect(relationalOperatorStr(RelationalOperator.GreaterOrEqual).len == 2).toBe(true);

    const v1 = Variable.new();
    const v2 = Variable.new();
    expect(!v1.eql(v2)).toBe(true);
    expect(v1.eql(v1)).toBe(true);
});

test("cassowary: two-box UI layout with ratio constraint and edit variable", () => {
    const alloc = std.heap.page_allocator;
    let solver = Solver.init(alloc);
    defer solver.deinit();

    const window_width = Variable.new();
    const box1_left = Variable.new();
    const box1_right = Variable.new();
    const box2_left = Variable.new();
    const box2_right = Variable.new();

    let c1 = constrainVarF64(alloc, window_width, GE(REQUIRED), 0.0);
    defer c1.deinit(alloc);
    let c2 = constrainVarF64(alloc, box1_left, EQ(REQUIRED), 0.0);
    defer c2.deinit(alloc);
    let c3 = constrainVarVar(alloc, box2_right, EQ(REQUIRED), window_width);
    defer c3.deinit(alloc);
    let c4 = constrainVarVar(alloc, box2_left, GE(REQUIRED), box1_right);
    defer c4.deinit(alloc);
    let c5 = constrainVarVar(alloc, box1_left, LE(REQUIRED), box1_right);
    defer c5.deinit(alloc);
    let c6 = constrainVarVar(alloc, box2_left, LE(REQUIRED), box2_right);
    defer c6.deinit(alloc);
    let c7 = constrainExprF64(varSubVar(alloc, box1_right, box1_left), EQ(WEAK), 50.0);
    defer c7.deinit(alloc);
    let c8 = constrainExprF64(varSubVar(alloc, box2_right, box2_left), EQ(WEAK), 100.0);
    defer c8.deinit(alloc);

    expect(solver.addConstraint(&c1).isOk()).toBe(true);
    expect(solver.addConstraint(&c2).isOk()).toBe(true);
    expect(solver.addConstraint(&c3).isOk()).toBe(true);
    expect(solver.addConstraint(&c4).isOk()).toBe(true);
    expect(solver.addConstraint(&c5).isOk()).toBe(true);
    expect(solver.addConstraint(&c6).isOk()).toBe(true);
    expect(solver.addConstraint(&c7).isOk()).toBe(true);
    expect(solver.addConstraint(&c8).isOk()).toBe(true);

    expect(solver.hasConstraint(&c1)).toBe(true);
    expect(@intFromEnum(solver.addEditVariable(window_width, STRONG)) == @intFromEnum(AddEditVariableError.None)).toBe(true);
    expect(solver.hasEditVariable(window_width)).toBe(true);
    expect(solver.suggestValue(window_width, 300.0).isOk()).toBe(true);

    const changes1 = solver.fetchChanges();
    expect(changes1.len > 0).toBe(true);
    expect(approxEq(solver.getValue(window_width), 300.0)).toBe(true);
    expect(approxEq(solver.getValue(box1_left), 0.0)).toBe(true);
    expect(approxEq(solver.getValue(box1_right), 50.0)).toBe(true);
    expect(approxEq(solver.getValue(box2_left), 200.0)).toBe(true);
    expect(approxEq(solver.getValue(box2_right), 300.0)).toBe(true);

    // Add MEDIUM ratio constraint: (box1.w)/50 == (box2.w)/100, then shrink to 75
    let ratio_cn = constrainExprExpr(
        alloc,
        exprDivF64(varSubVar(alloc, box1_right, box1_left), 50.0),
        EQ(MEDIUM),
        exprDivF64(varSubVar(alloc, box2_right, box2_left), 100.0),
    );
    defer ratio_cn.deinit(alloc);
    expect(solver.addConstraint(&ratio_cn).isOk()).toBe(true);
    expect(solver.suggestValue(window_width, 75.0).isOk()).toBe(true);

    * = solver.fetchChanges();
    expect(approxEq(solver.getValue(box1_right), 25.0)).toBe(true);
    expect(approxEq(solver.getValue(box2_left), 25.0)).toBe(true);
    expect(approxEq(solver.getValue(box2_right), 75.0)).toBe(true);

    // Remove constraint and edit variable
    expect(solver.removeConstraint(&ratio_cn).isOk()).toBe(true);
    expect(!solver.hasConstraint(&ratio_cn)).toBe(true);
    expect(solver.removeEditVariable(window_width).isOk()).toBe(true);
    expect(!solver.hasEditVariable(window_width)).toBe(true);
});

test("cassowary: error conditions (duplicate, unsatisfiable, bad strength, reset)", () => {
    const alloc = std.heap.page_allocator;
    let solver = Solver.init(alloc);
    defer solver.deinit();

    const x = Variable.new();
    let c1 = constrainVarF64(alloc, x, EQ(REQUIRED), 10.0);
    defer c1.deinit(alloc);
    let c2 = constrainVarF64(alloc, x, EQ(REQUIRED), 20.0);
    defer c2.deinit(alloc);

    expect(solver.addConstraint(&c1).isOk()).toBe(true);
    const dup = solver.addConstraint(&c1);
    expect(@intFromEnum(dup.kind) == @intFromEnum(AddConstraintErrorKind.DuplicateConstraint)).toBe(true);

    const unsat = solver.addConstraint(&c2);
    expect(@intFromEnum(unsat.kind) == @intFromEnum(AddConstraintErrorKind.UnsatisfiableConstraint)).toBe(true);

    const bad_edit = solver.addEditVariable(x, REQUIRED);
    expect(@intFromEnum(bad_edit) == @intFromEnum(AddEditVariableError.BadRequiredStrength)).toBe(true);

    const unk_suggest = solver.suggestValue(x, 5.0);
    expect(@intFromEnum(unk_suggest.kind) == @intFromEnum(SuggestValueErrorKind.UnknownEditVariable)).toBe(true);

    solver.reset();
    expect(!solver.hasConstraint(&c1)).toBe(true);
    expect(solver.addConstraint(&c2).isOk()).toBe(true);
    expect(approxEq(solver.getValue(x), 20.0)).toBe(true);

    // Exercise varAddF64 helper
    let e = varAddF64(alloc, x, 5.0);
    defer e.deinit(alloc);
    expect(e.termCount() == 1).toBe(true);
});
