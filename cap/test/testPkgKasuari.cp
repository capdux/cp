// cap/test/testPkgKasuari.cp — Comprehensive tests for kasuari Cassowary constraint solver
import { test, expect } from "cap:test";
import {
    Variable,
    Term,
    Expression,
    Constraint,
    PartialConstraint,
    RelationalOperator,
    WeightedRelation,
    Strength,
    REQUIRED,
    STRONG,
    MEDIUM,
    WEAK,
    Solver,
    SolverError,
    nearZero,
    eqConst,
    leConst,
    geConst,
    eqVar,
} from "kasuari";

const std = @import("std");

fn approxEq(a: f64, b: f64): bool {
    return nearZero(a - b);
}

test("kasuari: Strength arithmetic and clamping", () => {
    expect(REQUIRED.value() == 1001001000.0).toBe(true);
    expect(STRONG.value() == 1000000.0).toBe(true);
    expect(MEDIUM.value() == 1000.0).toBe(true);
    expect(WEAK.value() == 1.0).toBe(true);

    const custom = Strength.create(1.0, 2.0, 3.0, 1.0);
    expect(approxEq(custom.value(), 1002003.0)).toBe(true);

    // Clamping at boundaries
    expect(Strength.init(-50.0).value() == 0.0).toBe(true);
    expect(Strength.init(99999999999.0).eql(REQUIRED)).toBe(true);
    expect(WEAK.add(MEDIUM).value() == 1001.0).toBe(true);
    expect(MEDIUM.mulF64(2.5).value() == 2500.0).toBe(true);
});

test("kasuari: classic Cassowary midpoint + stay + edit variable + fetchChanges", () => {
    // Classic Cassowary example:
    //   left >= 0, right <= 100, right - left >= 10, mid == (left + right) / 2
    //   edit mid -> suggest 50, then 60, then 98 (clamped by right <= 100)
    let solver = Solver.init();
    defer solver.deinit();

    const left = Variable.init();
    const mid = Variable.init();
    const right = Variable.init();

    // left >= 0 (REQUIRED)
    let c1 = geConst(left, 0.0, REQUIRED) catch unreachable;
    defer c1.deinit();
    // right <= 100 (REQUIRED)
    let c2 = leConst(right, 100.0, REQUIRED) catch unreachable;
    defer c2.deinit();
    // right - left >= 10 (REQUIRED)  => right >= left + 10
    let c3 = Constraint.varRelVar(std.heap.page_allocator, right, RelationalOperator.GreaterOrEqual, left, 10.0, REQUIRED) catch unreachable;
    defer c3.deinit();

    // 2 * mid - left - right == 0 (REQUIRED)
    const mid_terms: [3]Term = [
        Term.init(mid, 2.0),
        Term.init(left, -1.0),
        Term.init(right, -1.0),
    ];
    let c4 = Constraint.fromTerms(std.heap.page_allocator, mid_terms[0..3], 0.0, RelationalOperator.Equal, REQUIRED) catch unreachable;
    defer c4.deinit();

    // Weak default stay: left == 20, right == 80
    let c5 = eqConst(left, 20.0, WEAK) catch unreachable;
    defer c5.deinit();
    let c6 = eqConst(right, 80.0, WEAK) catch unreachable;
    defer c6.deinit();

    solver.addConstraint(&c1) catch unreachable;
    solver.addConstraint(&c2) catch unreachable;
    solver.addConstraint(&c3) catch unreachable;
    solver.addConstraint(&c4) catch unreachable;
    solver.addConstraint(&c5) catch unreachable;
    solver.addConstraint(&c6) catch unreachable;

    expect(solver.hasConstraint(&c4)).toBe(true);
    expect(approxEq(solver.getValue(left), 20.0)).toBe(true);
    expect(approxEq(solver.getValue(right), 80.0)).toBe(true);
    expect(approxEq(solver.getValue(mid), 50.0)).toBe(true);

    // Fetch initial changes
    const ch1 = solver.fetchChanges() catch unreachable;
    expect(ch1.len == 3).toBe(true);

    // Add edit variable for `mid` with STRONG strength and suggest 70.0
    solver.addEditVariable(mid, STRONG) catch unreachable;
    expect(solver.hasEditVariable(mid)).toBe(true);

    solver.suggestValue(mid, 70.0) catch unreachable;
    expect(approxEq(solver.getValue(mid), 70.0)).toBe(true);
    expect(approxEq(solver.getValue(left) + solver.getValue(right), 140.0)).toBe(true);
    expect(solver.getValue(right) - solver.getValue(left) >= 10.0 - 1.0e-6).toBe(true);

    // Suggest extreme value 99.0 -> right clamped at 100.0, left <= 90.0, so mid <= 95.0!
    solver.suggestValue(mid, 99.0) catch unreachable;
    expect(approxEq(solver.getValue(right), 100.0)).toBe(true);
    expect(approxEq(solver.getValue(left), 90.0)).toBe(true);
    expect(approxEq(solver.getValue(mid), 95.0)).toBe(true);

    // Remove edit variable
    solver.removeEditVariable(mid) catch unreachable;
    expect(solver.hasEditVariable(mid)).toBe(false);
});

test("kasuari: constraint removal, duplicate/unsatisfiable detection, and reset", () => {
    let solver = Solver.init();
    defer solver.deinit();

    const x = Variable.init();
    const y = Variable.init();

    let c_x = eqConst(x, 10.0, REQUIRED) catch unreachable;
    defer c_x.deinit();
    let c_y = eqVar(y, x, 5.0, REQUIRED) catch unreachable;
    defer c_y.deinit();

    solver.addConstraint(&c_x) catch unreachable;
    solver.addConstraint(&c_y) catch unreachable;
    expect(approxEq(solver.getValue(x), 10.0)).toBe(true);
    expect(approxEq(solver.getValue(y), 15.0)).toBe(true);

    // Duplicate constraint returns DuplicateConstraint
    let dup_err = false;
    solver.addConstraint(&c_x) catch |e| {
        if (e == SolverError.DuplicateConstraint) dup_err = true;
    };
    expect(dup_err).toBe(true);

    // Conflicting REQUIRED constraint returns UnsatisfiableConstraint
    let c_bad = eqConst(x, 20.0, REQUIRED) catch unreachable;
    defer c_bad.deinit();
    let unsat_err = false;
    solver.addConstraint(&c_bad) catch |e| {
        if (e == SolverError.UnsatisfiableConstraint) unsat_err = true;
    };
    expect(unsat_err).toBe(true);

    // Remove c_x and replace with x == 20.0
    solver.removeConstraint(&c_x) catch unreachable;
    expect(solver.hasConstraint(&c_x)).toBe(false);
    solver.addConstraint(&c_bad) catch unreachable;
    expect(approxEq(solver.getValue(x), 20.0)).toBe(true);
    expect(approxEq(solver.getValue(y), 25.0)).toBe(true);

    // PartialConstraint builder
    let ex = Expression.fromVariable(std.heap.page_allocator, x) catch unreachable;
    let pc = PartialConstraint.init(ex, WeightedRelation.le(MEDIUM));
    let c_pc = pc.withConstant(100.0);
    defer c_pc.deinit();
    solver.addConstraint(&c_pc) catch unreachable;

    solver.reset();
    expect(solver.constraintCount() == 0).toBe(true);
    expect(approxEq(solver.getValue(x), 0.0)).toBe(true);
});
