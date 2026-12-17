// Regression test for Batch 61a:
// 1. `switch (e)` on error sets (including union error sets & anyerror) preserves `else => ...`
//    and `else => return e` branches.
// 2. `testing.allocator` alias tracking in `cap test` mode:
//    `const testing = std.testing; testing.allocator` and
//    `const zstd = @import("std"); zstd.testing.allocator`.

import { test, expect_eq } from "cap:test";

const zstd = @import("std");
const topTesting = std.testing;
const topZTesting = zstd.testing;

error BaseErr {
    Timeout,
    NotFound,
}

error ExtErr {
    A,
    B,
} || BaseErr;

fn handleExtErr(e: ExtErr): !bool {
    return switch (e) {
        error.A, error.B => false,
        else => e,
    };
}

fn handleAnyErrReturn(e: anyerror): !i32 {
    const v = switch (e) {
        error.NotFound => 0,
        else => return e,
    };
    return v;
}

fn handleExtErrReturn(e: ExtErr): !i32 {
    const v = switch (e) {
        error.A, error.B => 7,
        else => return e,
    };
    return v;
}

fn allocSumWithLocalTesting(): !u32 {
    const testing = std.testing;
    const a = testing.allocator;
    let buf = try a.alloc(u8, 4);
    defer a.free(buf);
    buf[0] = 10;
    buf[1] = 20;
    buf[2] = 30;
    buf[3] = 40;
    return @as(u32, buf[0]) + @as(u32, buf[1]) + @as(u32, buf[2]) + @as(u32, buf[3]);
}

fn allocSumWithLocalZStd(): !u32 {
    const localStd = @import("std");
    const a = localStd.testing.allocator;
    let buf = try a.alloc(u8, 2);
    defer a.free(buf);
    buf[0] = 11;
    buf[1] = 31;
    return @as(u32, buf[0]) + @as(u32, buf[1]);
}

fn allocSumWithTopAliases(): !u32 {
    const a1 = topTesting.allocator;
    const a2 = zstd.testing.allocator;
    const a3 = topZTesting.allocator;
    const a4 = @import("std").testing.allocator;
    let b1 = try a1.alloc(u8, 1);
    defer a1.free(b1);
    let b2 = try a2.alloc(u8, 1);
    defer a2.free(b2);
    let b3 = try a3.alloc(u8, 1);
    defer a3.free(b3);
    let b4 = try a4.alloc(u8, 1);
    defer a4.free(b4);
    b1[0] = 1;
    b2[0] = 2;
    b3[0] = 3;
    b4[0] = 4;
    return @as(u32, b1[0]) + @as(u32, b2[0]) + @as(u32, b3[0]) + @as(u32, b4[0]);
}

fn main() {
    test("error switch preserves else => e on union error set", () => {
        const rA = handleExtErr(error.A) catch true;
        const rB = handleExtErr(error.B) catch true;
        expect_eq(rA, false);
        expect_eq(rB, false);

        const rTimeout = handleExtErr(error.Timeout) catch |e| switch (e) {
            error.Timeout => true,
            else => false,
        };
        expect_eq(rTimeout, true);
    });

    test("error switch preserves else => return e on anyerror and ExtErr", () => {
        const v0 = handleAnyErrReturn(error.NotFound) catch -1;
        expect_eq(v0, 0);

        const v1 = handleAnyErrReturn(error.Timeout) catch |e| switch (e) {
            error.Timeout => 99,
            else => -1,
        };
        expect_eq(v1, 99);

        const e0 = handleExtErrReturn(error.A) catch -1;
        expect_eq(e0, 7);

        const e1 = handleExtErrReturn(error.NotFound) catch |e| switch (e) {
            error.NotFound => 88,
            else => -1,
        };
        expect_eq(e1, 88);
    });

    test("testing.allocator aliases replaced in cap test mode", () => {
        const s1 = allocSumWithLocalTesting() catch 0;
        expect_eq(s1, 100);

        const s2 = allocSumWithLocalZStd() catch 0;
        expect_eq(s2, 42);

        const s3 = allocSumWithTopAliases() catch 0;
        expect_eq(s3, 10);
    });
}
