const std = @import("std");
import * as tcc from "../../packages/test-case-core/src/index.cp";

fn expectEscaped(allocator: std.mem.Allocator, input: []const u8, expected: []const u8): !void {
    const actual = try tcc.escapeTestName(allocator, input);
    defer allocator.free(actual);
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("escape mismatch: {s} -> {s} (expected {s})\n", .{ input, actual, expected });
        return error.EscapeMismatch;
    }
}

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Upstream escape_test_name suite
    try expectEscaped(allocator, "", "_empty");
    try expectEscaped(allocator, "word", "word");
    try expectEscaped(allocator, "a simple sentence", "a_simple_sentence");
    try expectEscaped(allocator, "extra  spaces  inbetween", "extra_spaces_inbetween");
    try expectEscaped(allocator, "ALL UPPER", "all_upper");
    try expectEscaped(allocator, "1test", "_1test");

    // 2. TestCase parsing & rendering (simple, panic, complex DSL, comment, inconclusive)
    const empty_attrs_backing: [1][]const u8 = .{""};
    const fn_info = tcc.TestFnInfo{
        .ident = "add",
        .is_async = false,
        .return_type = "i32",
        .extra_attrs = empty_attrs_backing[0..0],
    };

    const r1 = try tcc.renderSingleTestCase(allocator, "2, 3 => 5 ; \"two plus three\"", fn_info, 1);
    defer allocator.free(r1);
    if (std.mem.indexOf(u8, r1, "fn test_case_1_two_plus_three()") == null) return error.MissingName1;
    if (std.mem.indexOf(u8, r1, "assert_eq!(_result, 5)") == null) return error.MissingAssert1;

    const r2 = try tcc.renderSingleTestCase(allocator, "1, 0 => inconclusive[\"todo\"] panics \"div zero\"", fn_info, 2);
    defer allocator.free(r2);
    if (std.mem.indexOf(u8, r2, "#[ignore = \"todo\"]") == null) return error.MissingIgnoreReason;
    if (std.mem.indexOf(u8, r2, "#[should_panic(expected = \"div zero\")]") == null) return error.MissingShouldPanic;

    const r3 = try tcc.renderSingleTestCase(allocator, "4 => is gt 2 and lt 10", fn_info, 3);
    defer allocator.free(r3);
    if (std.mem.indexOf(u8, r3, "assert!(((_result > 2) && (_result < 10)))") == null) return error.MissingComplexAssert;

    // 3. TestMatrix Cartesian product with range + array
    const mat = try tcc.renderTestMatrix(allocator, "[1, 2], 0..=1", fn_info);
    defer allocator.free(mat);
    if (std.mem.indexOf(u8, mat, "super::add(1, 0)") == null) return error.MissingMatrix10;
    if (std.mem.indexOf(u8, mat, "super::add(2, 1)") == null) return error.MissingMatrix21;

    // 4. Malformed panic message rejected
    try std.testing.expectError(tcc.TestCaseCoreError.MalformedPanicMessage, tcc.TestCaseExpression.parse(allocator, "=> panics 1 +"));

    std.debug.print("testPkgTestCaseCore: PASS\n", .{});
}
