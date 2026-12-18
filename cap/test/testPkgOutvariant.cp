// Tests for outvariant (npm outvariant@1.4.3 1:1 port)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    STACK_FRAMES_TO_IGNORE,
    INVARIANT_ERROR_NAME,
    OutvariantError,
    Positional,
    format,
    cleanErrorStack,
    InvariantError,
    invariant,
    invariantAs,
} from "../../packages/outvariant/src/index.cp";

fn makeTypeError(alloc: std.mem.Allocator, msg: []const u8): anyerror!InvariantError {
    return InvariantError{ .allocator = alloc, .name = "TypeError", .message = try alloc.dupe(u8, msg) };
}

test("1. outvariant — format with %s, %d, %i, %j, %o and escaped %%", () => {
    let alloc = std.testing.allocator;
    let obj: std.json.ObjectMap = .empty;
    defer obj.deinit(alloc);
    try obj.put(alloc, "ok", .{ .bool = true });
    let pos: [5]Positional = .{
        .{ .string = "Alice" },
        .{ .integer = 42 },
        .{ .string = "99" },
        .{ .object = obj },
        .{ .string = "raw" },
    };
    let s = try format(alloc, "User %s id=%d score=%i meta=%j obj=%o %%s", pos[0..]);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "User Alice id=42 score=99 meta={\"ok\":true} obj=raw %s")).toBe(true);
});

test("2. outvariant — format appends unconsumed positionals and handles empty positionals", () => {
    let alloc = std.testing.allocator;
    let dummy: [1]Positional = .{.{ .string = "" }};
    let empty: []const Positional = dummy[0..0];
    let unchanged = try format(alloc, "hello %%world", empty);
    defer alloc.free(unchanged);
    expect(std.mem.eql(u8, unchanged, "hello %%world")).toBe(true);

    let extra: [3]Positional = .{ .{ .string = "one" }, .{ .integer = 2 }, .{ .bool = true } };
    let s = try format(alloc, "First: %s", extra[0..]);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "First: one 2 true")).toBe(true);
});

test("3. outvariant — cleanErrorStack removes STACK_FRAMES_TO_IGNORE frames", () => {
    let alloc = std.testing.allocator;
    expect(STACK_FRAMES_TO_IGNORE).toBe(2);
    const raw =
        "Invariant Violation: failed\n" ++
        "    at new InvariantError (outvariant.js:10:5)\n" ++
        "    at invariant (outvariant.js:20:11)\n" ++
        "    at userCode (app.js:42:3)";
    let cleaned = try cleanErrorStack(alloc, raw);
    defer alloc.free(cleaned);
    expect(std.mem.eql(u8, cleaned, "Invariant Violation: failed\n    at userCode (app.js:42:3)")).toBe(true);
});

test("4. outvariant — InvariantError, invariant, and invariantAs", () => {
    let alloc = std.testing.allocator;
    let pos: [1]Positional = .{.{ .integer = 0 }};
    try invariant(alloc, true, "count=%d", pos[0..], null);

    let captured: InvariantError? = null;
    let res = invariant(alloc, false, "Expected positive count, got %d", pos[0..], &captured);
    expect(res == OutvariantError.InvariantViolation).toBe(true);
    if (err_val := captured) {
        let mut_err = err_val;
        defer mut_err.deinit();
        expect(std.mem.eql(u8, mut_err.name, INVARIANT_ERROR_NAME)).toBe(true);
        expect(std.mem.eql(u8, mut_err.message, "Expected positive count, got 0")).toBe(true);
    }

    let custom_captured: InvariantError? = null;
    let res2 = invariantAs(alloc, makeTypeError, false, "Bad type: %d", pos[0..], &custom_captured);
    expect(res2 == OutvariantError.CustomError).toBe(true);
    if (cerr := custom_captured) {
        let mut_cerr = cerr;
        defer mut_cerr.deinit();
        expect(std.mem.eql(u8, mut_cerr.name, "TypeError")).toBe(true);
        expect(std.mem.eql(u8, mut_cerr.message, "Bad type: 0")).toBe(true);
    }
});
