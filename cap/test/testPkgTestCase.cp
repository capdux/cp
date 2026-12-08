const std = @import("std");
import * as tc from "../../packages/test-case/src/index.cp";

fn doubleVal(x: i32): i32 {
    return x * 2;
}

fn eqI32(a: i32, b: i32): bool {
    return a == b;
}

fn checkProd(x: i32, y: i32): bool {
    const p = x * y;
    return (if (p < 0) -p else p) == 8;
}

pub fn main(): !void {
    const allocator = std.heap.page_allocator;
    const cases: [3]tc.TestCase(i32, i32) = .{
        tc.TestCase(i32, i32).init(-2, -4, "negative"),
        tc.TestCase(i32, i32).init(0, 0, "zero"),
        tc.TestCase(i32, i32).init(4, 8, "positive"),
    };
    const rep = tc.runCases(i32, i32, &cases, &doubleVal, &eqI32);
    if (!rep.allPassed() or rep.total != 3) return error.BadCases;

    const xs: [2]i32 = .{ -2, 2 };
    const ys: [2]i32 = .{ -4, 4 };
    const mrep = tc.runMatrix2(i32, i32, &xs, &ys, &checkProd);
    if (!mrep.allPassed() or mrep.total != 4) return error.BadMatrix;

    const id = try tc.formatCaseIdentifier(allocator, 1, "when both positive");
    defer allocator.free(id);
    if (!std.mem.eql(u8, id, "test_case_1_when_both_positive")) return error.BadId;
}
