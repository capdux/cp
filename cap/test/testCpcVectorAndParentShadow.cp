import { test, expect_eq } from "cap:test";

fn castToU64(val: anytype): u64 {
    return val as u64;
}

fn castToI32(val: anytype): i32 {
    return val as i32;
}

test("CPS epilogue does not shadow local variable p", () => {
    const p = 42;
    expect_eq(p, 42);
});

test("CPS epilogue does not shadow mutable local variable p", () => {
    let p: i32 = 10;
    p += 32;
    expect_eq(p, 42);
});

test("SIMD @Vector != returns @Vector(N, bool) for @bitCast and @reduce", () => {
    const a: @Vector(4, u8) = .{ 1, 2, 3, 4 };
    const b: @Vector(4, u8) = .{ 1, 9, 3, 4 };
    const neq = a != b;
    const eq = a == b;

    expect_eq(@reduce(.Or, neq), true);
    expect_eq(@reduce(.And, eq), false);

    const neq_mask: u4 = @bitCast(neq);
    const eq_mask: u4 = @bitCast(eq);
    expect_eq(neq_mask, 0b0010);
    expect_eq(eq_mask, 0b1101);

    // SIMD alias type u8x16
    const v1: u8x16 = @splat(7);
    const v2: u8x16 = @splat(8);
    const v_neq = v1 != v2;
    expect_eq(@reduce(.And, v_neq), true);
    const v_same = v1 != v1;
    expect_eq(@reduce(.Or, v_same), false);

    // Vector vs @splat and @as(@Vector(...), ...)
    const ones: @Vector(4, u8) = @splat(1);
    const s_neq = a != ones;
    expect_eq(@reduce(.Or, s_neq), true);
    const c = @as(@Vector(4, u8), .{ 5, 6, 7, 8 });
    const d = @as(@Vector(4, u8), .{ 5, 6, 7, 8 });
    expect_eq(@reduce(.Or, c != d), false);
});

test("cp_cast_int handles f64 and f32 float operands cleanly", () => {
    const f64_val: f64 = 123.75;
    const f32_val: f32 = -45.5;

    // Direct casts
    const u_val: u64 = f64_val as u64;
    const i_val: i32 = f32_val as i32;
    expect_eq(u_val, 123);
    expect_eq(i_val, -45);

    // Generic anytype casts guaranteed to exercise runtime cp_cast_int
    expect_eq(castToU64(f64_val), 123);
    expect_eq(castToU64(99.9), 99);
    expect_eq(castToI32(f32_val), -45);
    expect_eq(castToI32(-12.25), -12);
    expect_eq(castToU64(@as(f32, 77.2)), 77);
});
