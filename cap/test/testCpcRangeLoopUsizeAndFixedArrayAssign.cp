// Regression test for cpc codegen fixes:
// 1. `for (i of start..end)` / `for (i of start..=end)` infers integer loop variable type from bounds (usize/u64/i64/u32/etc.)
// 2. Assigning array literals `[e0, e1, ...]` or `[v; N]` to fixed-size `[N]T` variables and struct fields

import { test, expect_eq } from "cap:test";

struct QuadNodeMock {
    children: [4]usize,
    weights: [3]f64,
}

test("range loop infers usize from exclusive 0..n and supports i * n and slice indexing", () => {
    const n: usize = 5;
    let buf: [5]usize = [10, 20, 30, 40, 50];
    const slice: []const usize = &buf;
    let sum_mul: usize = 0;
    let sum_elem: usize = 0;
    for (i of 0..n) {
        sum_mul += i * n;
        sum_elem += slice[i];
    }
    // (0 + 1 + 2 + 3 + 4) * 5 = 50
    expect_eq(sum_mul, usize(50));
    expect_eq(sum_elem, usize(150));
});

test("range loop infers usize from start..end where both bounds are usize", () => {
    const start: usize = 2;
    const end: usize = 6;
    let acc: usize = 0;
    for (i of start..end) {
        acc += i * end;
    }
    // (2 + 3 + 4 + 5) * 6 = 84
    expect_eq(acc, usize(84));
});

test("inclusive range loop 0..=n infers usize", () => {
    const n: usize = 4;
    let acc: usize = 0;
    for (i of 0..=n) {
        acc += i * n;
    }
    // (0 + 1 + 2 + 3 + 4) * 4 = 40
    expect_eq(acc, usize(40));
});

test("range loop infers u64 and u32 bounds and defaults to i32 for literals", () => {
    const limit_u64: u64 = 4;
    let acc_u64: u64 = 0;
    for (k of 0..limit_u64) {
        acc_u64 += k * limit_u64;
    }
    expect_eq(acc_u64, u64(24));

    const limit_u32: u32 = 3;
    let acc_u32: u32 = 0;
    for (k of 0..=limit_u32) {
        acc_u32 += k * limit_u32;
    }
    expect_eq(acc_u32, u32(18));

    let acc_i32: i32 = 0;
    for (k of 0..5) {
        acc_i32 += k;
    }
    expect_eq(acc_i32, 10);
});

test("fixed-size array literal assignment to struct field and local variable", () => {
    let node = QuadNodeMock {
        children: [0, 0, 0, 0],
        weights: [0.0, 0.0, 0.0],
    };
    node.children = [10, 20, 30, 40];
    node.weights = [1.5, 2.5, 3.5];

    expect_eq(node.children[0], usize(10));
    expect_eq(node.children[1], usize(20));
    expect_eq(node.children[2], usize(30));
    expect_eq(node.children[3], usize(40));
    expect_eq(node.weights[0], 1.5);
    expect_eq(node.weights[2], 3.5);

    let local_arr: [3]i32 = [0; 3];
    local_arr = [1, 2, 3];
    expect_eq(local_arr[0], 1);
    expect_eq(local_arr[1], 2);
    expect_eq(local_arr[2], 3);

    local_arr = [7; 3];
    expect_eq(local_arr[0], 7);
    expect_eq(local_arr[1], 7);
    expect_eq(local_arr[2], 7);
});
