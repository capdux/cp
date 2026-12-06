// Tests for invariant (npm invariant@2.2.4 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    MISSING_FORMAT_MESSAGE,
    MINIFIED_MESSAGE,
    VIOLATION_NAME,
    setProduction,
    isProduction,
    formatMessage,
    formatMessageBuf,
    checkWithEnv,
    check,
    check6,
    invariant,
} from "../../packages/invariant/src/index.cp";

test("1. invariant — %s formatting (allocating & zero-alloc buffer)", () => {
    const alloc = std.testing.allocator;
    const args: [2]string = ["42", "string"];
    const msg = try formatMessage(alloc, "Expected %s to be a %s", &args);
    defer alloc.free(msg);
    expect(std.mem.eql(u8, msg, "Expected 42 to be a string")).toBe(true);

    // Missing arguments substitute "undefined" just like JS args[argIndex++]
    const one_arg: [1]string = ["foo"];
    const msg2 = try formatMessage(alloc, "%s and %s", &one_arg);
    defer alloc.free(msg2);
    expect(std.mem.eql(u8, msg2, "foo and undefined")).toBe(true);

    // Zero-alloc buffer variant
    let buf: [64]u8 = undefined;
    const written = formatMessageBuf(&buf, "Value=%s!", &one_arg);
    expect(std.mem.eql(u8, buf[0..written], "Value=foo!")).toBe(true);
});

test("2. invariant — dev mode vs production mode behavior", () => {
    const alloc = std.testing.allocator;
    const empty_args: [0]string = [];

    // Dev mode: missing format fails even when condition is true
    const v1_opt = try checkWithEnv(alloc, true, null, &empty_args, false);
    expect(v1_opt != null).toBe(true);
    let v1 = v1_opt.?;
    defer v1.deinit(alloc);
    expect(std.mem.eql(u8, v1.message, MISSING_FORMAT_MESSAGE)).toBe(true);

    // Production mode: missing format with true condition succeeds (returns null)
    const v2_opt = try checkWithEnv(alloc, true, null, &empty_args, true);
    expect(v2_opt == null).toBe(true);

    // Production mode: missing format with false condition returns MINIFIED_MESSAGE & framesToPop = 1
    const v3_opt = try checkWithEnv(alloc, false, null, &empty_args, true);
    expect(v3_opt != null).toBe(true);
    let v3 = v3_opt.?;
    defer v3.deinit(alloc);
    expect(std.mem.eql(u8, v3.message, MINIFIED_MESSAGE)).toBe(true);
    expect(v3.framesToPop).toBe(@as(u32, 1));
});

test("3. invariant — formatted Violation name, framesToPop, check6 & throwing invariant()", () => {
    const alloc = std.testing.allocator;
    setProduction(false);
    expect(isProduction()).toBe(false);

    const args: [3]string = ["alpha", "beta", "gamma"];
    const v_opt = try check(alloc, false, "Failed: %s, %s, %s", &args);
    expect(v_opt != null).toBe(true);
    let v = v_opt.?;
    defer v.deinit(alloc);
    expect(std.mem.eql(u8, v.name, VIOLATION_NAME)).toBe(true);
    expect(std.mem.eql(u8, v.message, "Failed: alpha, beta, gamma")).toBe(true);
    expect(v.framesToPop).toBe(@as(u32, 1));

    // check6 mirrors upstream 6-arg signature
    const v6_opt = try check6(alloc, false, "%s-%s-%s", "a", "b", null, null, null, null);
    expect(v6_opt != null).toBe(true);
    let v6 = v6_opt.?;
    defer v6.deinit(alloc);
    expect(std.mem.eql(u8, v6.message, "a-b-undefined")).toBe(true);

    // Passing invariant succeeds without error
    try invariant(true, "should not fail", &args);

    // Failing invariant returns error.InvariantViolation
    let failed = false;
    invariant(false, "boom", &args) catch {
        failed = true;
    };
    expect(failed).toBe(true);
});
