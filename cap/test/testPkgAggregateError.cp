// Tests for aggregate-error (npm/aggregate-error@5.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { AggregateError, ErrorItem, cleanInternalStack } from "aggregate-error";

test("aggregate-error: aggregates messages and stacks with 4-space indent", () => {
    const alloc = std.testing.allocator;
    const items: [2]ErrorItem = [
        ErrorItem { name: "Error", message: "foo", stack: "" },
        ErrorItem {
            name: "TypeError",
            message: "bar",
            stack: "TypeError: bar\n    at userFn (/app/main.js:10:5)\n    at new AggregateError (/app/node_modules/aggregate-error/index.js:14:9)\n    at internal (node:internal/main:1:1)",
        },
    ];

    let agg = try AggregateError.init(alloc, items[0..]);
    defer agg.deinit();

    expect(std.mem.eql(u8, agg.name, "AggregateError")).toBe(true);
    expect(agg.errors().len == 2).toBe(true);
    expect(std.mem.startsWith(u8, agg.message, "\n    Error: foo\n    TypeError: bar\n")).toBe(true);
    expect(std.mem.indexOf(u8, agg.message, "aggregate-error/index.js") == null).toBe(true);
    expect(std.mem.indexOf(u8, agg.message, "node:internal/main") == null).toBe(true);
    expect(std.mem.indexOf(u8, agg.message, "userFn") != null).toBe(true);
});

test("aggregate-error: cleanInternalStack filters internal frames", () => {
    const alloc = std.testing.allocator;
    const raw = "Error: boom\n    at foo (/a/b.js:1:1)\n    at x (/pkg/aggregate-error/index.js:22:3)";
    const cleaned = try cleanInternalStack(alloc, raw);
    defer alloc.free(cleaned);
    expect(std.mem.eql(u8, cleaned, "Error: boom\n    at foo (/a/b.js:1:1)")).toBe(true);
});
