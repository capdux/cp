// Tests for json-parse-better-errors (npm/json-parse-better-errors@1.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DEFAULT_CONTEXT,
    parseJson,
    extractErrorIndex,
    formatContextMessage,
    formatNonStringError,
} from "json-parse-better-errors";

test("json-parse-better-errors: valid JSON parses cleanly", () => {
    const alloc = std.testing.allocator;
    let outcome = try parseJson(alloc, "{\"a\":1,\"b\":\"ok\"}", null);
    defer outcome.deinit(alloc);

    switch (outcome) {
        .ok => |parsed| {
            expect(parsed.value == .object).toBe(true);
        },
        .err => {
            expect(false).toBe(true);
        },
    }
});

test("json-parse-better-errors: invalid JSON includes context snippet", () => {
    const alloc = std.testing.allocator;
    let outcome = try parseJson(alloc, "{\"foo\": bar}", 5);
    defer outcome.deinit(alloc);

    switch (outcome) {
        .ok => {
            expect(false).toBe(true);
        },
        .err => |info| {
            expect(std.mem.indexOf(u8, info.message, "while parsing near") != null).toBe(true);
            expect(info.position != null).toBe(true);
        },
    }
});

test("json-parse-better-errors: helpers match upstream formatting", () => {
    const alloc = std.testing.allocator;
    expect(DEFAULT_CONTEXT == 20).toBe(true);

    const idx = extractErrorIndex("Unexpected token b in JSON at position 8", 12);
    expect(idx != null && idx.? == 8).toBe(true);

    const eof_idx = extractErrorIndex("Unexpected end of JSON input", 10);
    expect(eof_idx != null && eof_idx.? == 9).toBe(true);

    const e1 = try formatNonStringError(alloc, true, "");
    defer alloc.free(e1);
    expect(std.mem.eql(u8, e1, "Cannot parse an empty array")).toBe(true);

    const e2 = try formatNonStringError(alloc, false, "undefined");
    defer alloc.free(e2);
    expect(std.mem.eql(u8, e2, "Cannot parse undefined")).toBe(true);

    const ctx_msg = try formatContextMessage(alloc, "Bad JSON", "0123456789abcdef", null, 4);
    defer alloc.free(ctx_msg);
    expect(std.mem.eql(u8, ctx_msg, "Bad JSON while parsing '01234567'")).toBe(true);
});
