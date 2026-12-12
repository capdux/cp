const std = @import("std");
import * as iname from "../../packages/interpolate-name/src/index.cp";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    const r1 = try iname.interpolateName(allocator, "spec", "fn foo() {}");
    defer allocator.free(r1);
    if (std.mem.indexOf(u8, r1, "fn foo_spec()") == null) return error.MissingSpecFn;
    if (std.mem.indexOf(u8, r1, "return foo();") == null) return error.MissingInnerCall;

    const r2 = try iname.interpolateTest(
        allocator,
        "some, \"hello\", 42",
        "#[ignore]\nfn bar(a: &str, b: usize) {}",
    );
    defer allocator.free(r2);
    if (std.mem.indexOf(u8, r2, "#[test]\n#[ignore]\nfn bar_some()") == null) return error.MissingTestFn;
    if (std.mem.indexOf(u8, r2, "return bar(\"hello\", 42);") == null) return error.MissingArgsCall;

    try std.testing.expectError(iname.InterpolateNameError.InvalidAttributeArgs, iname.interpolateTest(allocator, "only_spec", "fn f() {}"));
    try std.testing.expectError(iname.InterpolateNameError.NotAFunction, iname.interpolateName(allocator, "x", "struct S;"));

    std.debug.print("testPkgInterpolateName: PASS\n", .{});
}
