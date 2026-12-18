// Tests for dlv (npm dlv@1.1.3 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import { dlv, dlvPath } from "../../packages/dlv/src/index.cp";

test("1. dlv — nested dot-path access and missing path fallback", () => {
    const alloc = std.testing.allocator;
    const parsed = try std.json.parseFromSlice(
        std.json.Value,
        alloc,
        "{\"a\":{\"b\":{\"c\":42,\"name\":\"cp-lang\",\"flag\":true},\"nul\":null},\"pi\":3.14}",
        .{},
    );
    defer parsed.deinit();
    const root = parsed.value;

    const v1 = dlv(root, "a.b.c", null);
    expect(v1 != null).toBe(true);
    expect(v1.?.integer).toBe(@as(i64, 42));

    const def_val = std.json.Value { string: "fallback" };
    const v2 = dlv(root, "a.b.missing.deep", def_val);
    expect(v2 != null).toBe(true);
    expect(std.mem.eql(u8, v2.?.string, "fallback")).toBe(true);

    // Null terminal value is returned as .null (NOT replaced by default)
    const v_null = dlv(root, "a.nul", def_val);
    expect(v_null != null).toBe(true);
    expect(std.meta.activeTag(v_null.?) == .null).toBe(true);

    // Traversing THROUGH null returns default fallback
    const v_thru_null = dlv(root, "a.nul.x", def_val);
    expect(v_thru_null != null).toBe(true);
    expect(std.mem.eql(u8, v_thru_null.?.string, "fallback")).toBe(true);

    expect(std.mem.eql(u8, dlv(root, "a.b.name", null).?.string, "cp-lang")).toBe(true);
    expect(dlv(root, "pi", null).?.float).toBe(3.14);
    expect(dlv(root, "a.b.flag", null).?.bool).toBe(true);
});

test("2. dlv — array indexing, explicit dlvPath segments (keys with dots), and null root", () => {
    const alloc = std.testing.allocator;
    const parsed = try std.json.parseFromSlice(
        std.json.Value,
        alloc,
        "{\"list\":[\"first\",\"second\"],\"a.b\":777}",
        .{},
    );
    defer parsed.deinit();
    const root = parsed.value;

    expect(std.mem.eql(u8, dlv(root, "list.1", null).?.string, "second")).toBe(true);
    expect(dlv(root, "list.99", null) == null).toBe(true);

    const path: [1]string = ["a.b"];
    const v_dot = dlvPath(root, &path, null);
    expect(v_dot != null).toBe(true);
    expect(v_dot.?.integer).toBe(@as(i64, 777));

    const v_nil = dlv(null, "a.b.c", std.json.Value { integer: 123 });
    expect(v_nil != null).toBe(true);
    expect(v_nil.?.integer).toBe(@as(i64, 123));
});
