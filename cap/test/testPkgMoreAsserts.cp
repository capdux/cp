import {
    AssertOp,
    assertGt,
    assertGe,
    assertLt,
    assertLe,
    debugAssertGt,
    debugAssertGe,
    debugAssertLt,
    debugAssertLe,
    expectGt,
    expectGe,
    expectLt,
    expectLe,
    expectInRangeInclusive,
    expectInRangeExclusive,
    assertInRangeInclusive,
    assertInRangeExclusive,
    expectNearF64,
    expectNearF32,
    assertNearF64,
    expectStrGt,
    expectStrLt,
    expectContains,
    expectStartsWith,
    expectEndsWith,
    expectStrictlySorted,
    expectSorted,
    expectAllGt,
    expectAllLe,
    expectPositive,
    expectNonNegative,
    expectFiniteF64,
    assertEq,
    assertNe,
} from "../../packages/more-asserts/src/index.cp";
const std = @import("std");

fn main(): !void {
    try std.testing.expectEqualStrings(">", AssertOp.Gt.symbol());
    try std.testing.expectEqualStrings("assert_le", AssertOp.Le.label());

    assertGt(i32, 10, 5);
    assertGe(i32, 5, 5);
    assertLt(i32, 3, 7);
    assertLe(i32, 7, 7);
    debugAssertGt(u32, 2, 1);
    debugAssertGe(u32, 2, 2);
    debugAssertLt(u32, 1, 2);
    debugAssertLe(u32, 2, 2);
    assertEq(i32, 42, 42);
    assertNe(i32, 42, 43);

    try expectGt(i32, 10, 9);
    try std.testing.expectError(error.AssertionFailedGt, expectGt(i32, 5, 5));
    try expectGe(i32, 5, 5);
    try std.testing.expectError(error.AssertionFailedGe, expectGe(i32, 4, 5));
    try expectLt(i32, 4, 5);
    try std.testing.expectError(error.AssertionFailedLt, expectLt(i32, 5, 5));
    try expectLe(i32, 5, 5);
    try std.testing.expectError(error.AssertionFailedLe, expectLe(i32, 6, 5));

    assertInRangeInclusive(i32, 5, 1, 5);
    assertInRangeExclusive(i32, 4, 1, 5);
    try expectInRangeInclusive(i32, 1, 1, 5);
    try std.testing.expectError(error.AssertionFailedInRange, expectInRangeExclusive(i32, 5, 1, 5));

    assertNearF64(3.14159, 3.14160, 0.001);
    try expectNearF64(1.0, 1.0001, 0.01);
    try expectNearF32(2.0, 2.01, 0.05);
    try std.testing.expectError(error.AssertionFailedNear, expectNearF64(1.0, 2.0, 0.1));
    try expectFiniteF64(42.5);

    try expectStrGt("zebra", "apple");
    try expectStrLt("apple", "banana");
    try expectContains("hello world", "world");
    try expectStartsWith("hello world", "hello");
    try expectEndsWith("hello world", "world");

    const asc: [4]i32 = [1, 2, 3, 4];
    const nondec: [4]i32 = [1, 2, 2, 4];
    const hi: [4]i32 = [10, 20, 30, 40];
    try expectStrictlySorted(i32, &asc);
    try expectSorted(i32, &nondec);
    try std.testing.expectError(error.AssertionFailedOrder, expectStrictlySorted(i32, &nondec));
    try expectAllGt(i32, &hi, &asc);
    try expectAllLe(i32, &asc, &hi);
    try expectPositive(i32, 1);
    try expectNonNegative(i32, 0);
}
