// Tests for has-value (npm/has-value@2.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { hasValue, hasValueSegments, HasValueOptions } from "has-value";

test("has-value: nested dot paths and empty value checks", () => {
    const alloc = std.testing.allocator;
    const json_src = "{\"a\":{\"b\":\"c\",\"empty_str\":\"\",\"empty_arr\":[],\"empty_obj\":{},\"zero\":0,\"flag\":false,\"nil\":null,\"nested_empty\":[{},\"\"],\"arr\":[10,20]}}";
    const parsed = try std.json.parseFromSlice(std.json.Value, alloc, json_src, .{});
    defer parsed.deinit();

    expect(try hasValue(alloc, parsed.value, "a.b", HasValueOptions {})).toBe(true);
    expect(try hasValue(alloc, parsed.value, "a.zero", HasValueOptions {})).toBe(true);
    expect(try hasValue(alloc, parsed.value, "a.flag", HasValueOptions {})).toBe(true);
    expect(try hasValue(alloc, parsed.value, "a.nil", HasValueOptions {})).toBe(true);
    expect(try hasValue(alloc, parsed.value, "a.arr.1", HasValueOptions {})).toBe(true);

    expect(try hasValue(alloc, parsed.value, "a.empty_str", HasValueOptions {})).toBe(false);
    expect(try hasValue(alloc, parsed.value, "a.empty_arr", HasValueOptions {})).toBe(false);
    expect(try hasValue(alloc, parsed.value, "a.empty_obj", HasValueOptions {})).toBe(false);
    expect(try hasValue(alloc, parsed.value, "a.nested_empty", HasValueOptions {})).toBe(false);
    expect(try hasValue(alloc, parsed.value, "a.missing", HasValueOptions {})).toBe(false);

    // Non-object root returns false
    expect(try hasValue(alloc, std.json.Value { .integer = 5 }, "a", HasValueOptions {})).toBe(false);

    // Pre-split segments
    const segs: [2][]const u8 = ["a", "b"];
    expect(try hasValueSegments(alloc, parsed.value, &segs, HasValueOptions {})).toBe(true);
});
