// Tests for format (npm/format@1.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    FormatArg,
    format,
    vsprintf,
} from "format";

test("format: %s, %d, %i, %% specifiers", () => {
    const alloc = std.testing.allocator;
    const args: [3]FormatArg = .{
        FormatArg { str: "world" },
        FormatArg { int: 42 },
        FormatArg { int: -7 },
    };
    const res = try format(alloc, "hello %s %d %i 100%%", &args);
    defer alloc.free(res);
    expect(std.mem.eql(u8, res, "hello world 42 -7 100%")).toBe(true);
});

test("format: %f precision and leading-zero stripping", () => {
    const alloc = std.testing.allocator;
    const args: [3]FormatArg = .{
        FormatArg { float: 3.14159 },
        FormatArg { float: 0.5 },
        FormatArg { float: 0.5 },
    };
    const res = try format(alloc, "%.2f %.2f %0.2f", &args);
    defer alloc.free(res);
    expect(std.mem.eql(u8, res, "3.14 .50 0.50")).toBe(true);
});

test("format: %j, %o, %b, %x, %X, %c and extra args", () => {
    const alloc = std.testing.allocator;
    const args: [8]FormatArg = .{
        FormatArg { str: "hi" },
        FormatArg { int: 8 },
        FormatArg { int: 5 },
        FormatArg { int: 255 },
        FormatArg { int: 255 },
        FormatArg { int: 65 },
        FormatArg { str: "extra1" },
        FormatArg { int: 99 },
    };
    const res = try vsprintf(alloc, "%j %o %b %x %X %c", &args);
    defer alloc.free(res);
    expect(std.mem.eql(u8, res, "\"hi\" 010 101 0xff 0xFF A extra1 99")).toBe(true);
});
