// Regression test for:
// 1. Sync `test("name", syncFn)` not generating `syncFn_Context` (both void and error-returning sync fns)
// 2. `cp_eq` / `cp_neq` on many-item pointers (`[*]const u8`, `[*]u8`) such as `slice1.ptr == slice2.ptr`

import { test, expect_eq } from "cap:test";

let syncVoidRan: i32 = 0;
let syncErrRan: i32 = 0;

fn syncVoidTest() {
    syncVoidRan = 1;
    const a: []const u8 = "hello world";
    const b: []const u8 = a[0..5];
    const c: []const u8 = a[6..11];
    const eqSame: bool = a.ptr == b.ptr;
    const neqDiff: bool = a.ptr != c.ptr;
    const eqDiff: bool = a.ptr == c.ptr;
    const neqSame: bool = a.ptr != b.ptr;
    if (!eqSame || !neqDiff || eqDiff || neqSame) {
        @panic("pointer equality check failed in syncVoidTest");
    }
}

fn syncErrTest(): !void {
    syncErrRan = 1;
    const a: []const u8 = "abcdef";
    const b: []const u8 = a[0..3];
    const c: []const u8 = a[3..6];
    expect_eq(a.ptr == b.ptr, true);
    expect_eq(a.ptr != c.ptr, true);
    expect_eq(a.ptr == c.ptr, false);
    expect_eq(a.ptr != b.ptr, false);

    // Also test direct expect_eq on [*]const u8 pointers
    expect_eq(a.ptr, b.ptr);

    // Also test mutable [*]u8 many-item pointers
    let buf: [8]u8 = [1, 2, 3, 4, 5, 6, 7, 8];
    const s1: []u8 = buf[0..4];
    const s2: []u8 = buf[0..2];
    const s3: []u8 = buf[4..8];
    expect_eq(s1.ptr == s2.ptr, true);
    expect_eq(s1.ptr != s3.ptr, true);
    expect_eq(s1.ptr == a.ptr, false);
    expect_eq(s1.ptr != a.ptr, true);
}

fn main() {
    test("sync void fn", syncVoidTest);
    test("sync error-returning fn", syncErrTest);
    test("verify sync fns ran", () => {
        expect_eq(syncVoidRan, 1);
        expect_eq(syncErrRan, 1);
    });
}
