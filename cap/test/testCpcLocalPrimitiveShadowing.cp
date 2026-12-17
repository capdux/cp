import { test, expect_eq } from "cap:test";

fn addPrims(u1: i32, i1: i32, f16: f64): f64 {
    const sum: i32 = u1 + i1;
    const sz: usize = @sizeOf(u64);
    const base: f64 = @as(f64, 1.0);
    return @as(f64, @floatFromInt(sum)) + f16 + base + @as(f64, @floatFromInt(sz));
}

fn mayFail(flag: bool): !i32 {
    if (flag) {
        return error.Boom;
    }
    return 7;
}

test("1. Local const/let with Zig primitive names + builtins in same scope", () => {
    const u1 = 10;
    const u2 = 20;
    let i1: i32 = 30;
    i1 += 5;
    const f32 = 3.5;
    const c_short = 99;

    expect_eq(u1 + u2 + i1, 65);
    expect_eq(c_short, 99);
    expect_eq(f32 > 3.0, true);

    const sz64: usize = @sizeOf(u64);
    const sz32: usize = @sizeOf(f32);
    const one: f64 = @as(f64, 1.0);
    expect_eq(sz64, 8);
    expect_eq(sz32, 4);
    expect_eq(one, 1.0);
});

test("2. Function parameters with Zig primitive names", () => {
    const res = addPrims(10, 20, 2.5);
    // 10 + 20 + 2.5 + 1.0 + 8.0 = 41.5
    expect_eq(res, 41.5);
});

test("3. Range for loop, if-capture, catch-capture with Zig primitive names", () => {
    let acc: i32 = 0;
    for (u0 of 0..3) {
        acc += u0;
    }
    expect_eq(acc, 3);

    const optVal: i32? = 42;
    let captured: i32 = 0;
    if (u4 := optVal) {
        captured = u4;
    }
    expect_eq(captured, 42);

    const recovered: i32 = mayFail(true) catch (u8) {
        * = u8;
        123
    };
    expect_eq(recovered, 123);
});
