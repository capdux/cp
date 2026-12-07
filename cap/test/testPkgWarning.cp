// Tests for warning (npm/warning@4.0.3)
const std = @import("std");
import { test, expect } from "cap:test";
import { warning, checkWarning, formatWarning, WarningError } from "warning";

test("warning: formats %s placeholders when condition is false", () => {
    const alloc = std.testing.allocator;
    const args: [2][]const u8 = ["foo", "bar"];

    const ok_res = try warning(alloc, true, "bad %s and %s", &args);
    expect(ok_res == null).toBe(true);

    const warn_res = (try warning(alloc, false, "deprecated %s, use %s", &args)).?;
    defer alloc.free(warn_res);
    expect(std.mem.eql(u8, warn_res, "Warning: deprecated foo, use bar")).toBe(true);

    // Production mode suppresses warnings and missing-format error
    const prod_res = try checkWarning(alloc, false, null, &args, true);
    expect(prod_res == null).toBe(true);

    // Missing format in dev mode returns MissingFormat error
    const err_res = warning(alloc, true, null, &args);
    expect(err_res == WarningError.MissingFormat).toBe(true);
});
