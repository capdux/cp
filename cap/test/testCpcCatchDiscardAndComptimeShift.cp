import { test, expect_eq } from "cap:test";

fn fallibleVoid(should_fail: bool): !void {
    if (should_fail) {
        return error.Boom;
    }
}

fn fallibleVal(should_fail: bool): !i64 {
    if (should_fail) {
        return error.Boom;
    }
    return 42;
}

fn nextOptional(counter: *usize): usize? {
    if (counter.* == 0) return null;
    counter.* -= 1;
    return counter.*;
}

fn testCatchDiscardStmt(): !void {
    let handled = false;
    fallibleVoid(true) catch |_| {
        handled = true;
    };
    expect_eq(handled, true);

    let ok_handled = false;
    fallibleVoid(false) catch |_| {
        ok_handled = true;
    };
    expect_eq(ok_handled, false);

    let val_handled = false;
    fallibleVal(true) catch |_| {
        val_handled = true;
    };
    expect_eq(val_handled, true);
}

fn testCatchDiscardExpr(): !void {
    const v1 = fallibleVal(true) catch |_| 0;
    expect_eq(v1, 0);

    const v2 = fallibleVal(false) catch |_| 0;
    expect_eq(v2, 42);

    const v3: i64 = fallibleVal(true) catch |_| {
        let fallback: i64 = 99;
        fallback
    };
    expect_eq(v3, 99);

    let opt: i32? = 7;
    let saw_opt = false;
    if (_ := opt) {
        saw_opt = true;
    }
    expect_eq(saw_opt, true);

    let count: usize = 3;
    let iters: usize = 0;
    while (_ := nextOptional(&count)) {
        iters += 1;
    }
    expect_eq(iters, 3);
}

fn testComptimeAndRuntimeShifts(): !void {
    // Runtime shift amounts with untyped comptime_int LHS
    let shift_u5: u5 = 2;
    const x = 32 >> shift_u5;
    expect_eq(x, 8);

    const y = 1 << shift_u5;
    expect_eq(y, 4);

    let shift_u5_b: u5 = 5;
    expect_eq(1 << shift_u5_b, 32);
    expect_eq(32 >> shift_u5_b, 1);

    let shift_usize: usize = 3;
    expect_eq(1 << shift_usize, 8);
    expect_eq(64 >> shift_usize, 8);

    let shift_i32: i32 = 4;
    expect_eq(1 << shift_i32, 16);
    expect_eq(256 >> shift_i32, 16);

    // Typed shifts with runtime shift amounts
    const z: u32 = @as(u32, 1) << shift_u5;
    expect_eq(z, 4);

    const w: usize = @as(usize, 48) >> shift_u5;
    expect_eq(w, 12);

    // Pure comptime shifts remain comptime_int (coercible to any int / array len)
    const c_u8: u8 = 1 << 4;
    expect_eq(c_u8, 16);

    const c_u32: u32 = 1 << 4;
    expect_eq(c_u32, 16);

    let arr: [1 << 4]u8 = undefined;
    expect_eq(arr.len, 16);
}

test("catch |_| statement form", () => {
    testCatchDiscardStmt() catch unreachable;
});

test("catch |_| expression form and wildcard captures", () => {
    testCatchDiscardExpr() catch unreachable;
});

test("cp_shl and cp_shr with comptime_int LHS and runtime/comptime RHS", () => {
    testComptimeAndRuntimeShifts() catch unreachable;
});
