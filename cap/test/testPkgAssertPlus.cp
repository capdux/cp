// cap/test/testPkgAssertPlus.cp — Tests for assert-plus package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    AssertPlus,
    AssertError,
    Value,
    isUuid,
    capitalize,
    formatAssertionMessage,
    setExports,
} from "assert-plus";

test("assert-plus: core type checks and UUID validation", () => {
    const alloc = std.testing.allocator;
    let ap = setExports(false);

    expect(try ap.assertBool(Value{ .bool_val = true }, "flag")).toBe(true);
    expect(try ap.string(Value{ .string_val = "hello" }, "name")).toBe(true);
    expect(try ap.number(Value{ .number_val = 42.5 }, "count")).toBe(true);
    expect(try ap.finite(Value{ .number_val = 10.0 }, "limit")).toBe(true);

    const valid_uuid = "550e8400-e29b-41d4-a716-446655440000";
    expect(isUuid(valid_uuid)).toBe(true);
    expect(isUuid("not-a-uuid")).toBe(false);
    expect(try ap.uuid(Value{ .string_val = valid_uuid }, "id")).toBe(true);

    const bad_uuid = ap.uuid(Value{ .string_val = "bad" }, "id");
    expect(bad_uuid == AssertError.AssertionError).toBe(true);

    const bad_nan = ap.number(Value{ .number_val = std.math.nan(f64) }, "nan");
    expect(bad_nan == AssertError.AssertionError).toBe(true);

    const bad_inf = ap.finite(Value{ .number_val = std.math.inf(f64) }, "inf");
    expect(bad_inf == AssertError.AssertionError).toBe(true);

    const cap = try capitalize(alloc, "string");
    defer alloc.free(cap);
    expect(std.mem.eql(u8, cap, "String")).toBe(true);

    const msg = try formatAssertionMessage(alloc, "opts.host", "string");
    defer alloc.free(msg);
    expect(std.mem.eql(u8, msg, "opts.host (string) is required")).toBe(true);
});

test("assert-plus: optional, arrayOf, optionalArrayOf, and ndebug mode", () => {
    let ap = setExports(false);
    expect(try ap.optionalString(Value{ .null_val = 0 }, "opt")).toBe(true);
    expect(try ap.optionalString(Value{ .undefined_val = 0 }, "opt")).toBe(true);
    expect(try ap.optionalString(Value{ .string_val = "ok" }, "opt")).toBe(true);

    const bad_opt = ap.optionalString(Value{ .number_val = 1.0 }, "opt");
    expect(bad_opt == AssertError.AssertionError).toBe(true);

    const strs: [2]Value = [
        Value{ .string_val = "a" },
        Value{ .string_val = "b" },
    ];
    expect(try ap.arrayOfString(Value{ .array_val = &strs }, "items")).toBe(true);
    expect(try ap.optionalArrayOfNumber(Value{ .null_val = 0 }, "nums")).toBe(true);

    expect(try ap.ok(true, "truthy")).toBe(true);
    expect(try ap.strictEqual(Value{ .number_val = 3.0 }, Value{ .number_val = 3.0 }, "eq")).toBe(true);

    // ndebug mode turns assertions into no-ops
    let dbg_off = setExports(true);
    expect(try dbg_off.string(Value{ .number_val = 123.0 }, "ignored")).toBe(true);
    expect(try dbg_off.ok(false, "ignored")).toBe(true);
});
