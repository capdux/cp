// Tests for getenv (npm/getenv@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    GetEnv,
    MultiSpec,
    parseInt,
    parseFloat,
    parseBool,
    parseBoolish,
} from "getenv";

test("getenv: typecast converters and error handling", () => {
    expect((try parseInt("42")) == 42).toBe(true);
    expect((try parseInt("-17")) == -17).toBe(true);
    expect(parseInt("3.14") == error.NoInteger).toBe(true);
    expect(parseInt("") == error.NoInteger).toBe(true);

    expect((try parseFloat("3.5")) == 3.5).toBe(true);
    expect(parseFloat("") == error.NoFloat).toBe(true);
    expect(parseFloat("inf") == error.Infinity).toBe(true);

    expect((try parseBool("TRUE")) == true).toBe(true);
    expect((try parseBool("false")) == false).toBe(true);
    expect(parseBool("1") == error.NoBoolean).toBe(true);

    expect((try parseBoolish("1")) == true).toBe(true);
    expect((try parseBoolish("0")) == false).toBe(true);
    expect((try parseBoolish("true")) == true).toBe(true);
    expect(parseBoolish("yes") == error.NoBoolean).toBe(true);
});

test("getenv: fallbacks, disableFallbacks, disableErrors, array, multi", () => {
    const alloc = std.testing.allocator;
    let env = GetEnv.init();

    const s = (try env.str("CP_TEST_UNSET_VAR_XYZ", "fallback_val")).?;
    expect(std.mem.eql(u8, s, "fallback_val")).toBe(true);
    expect((try env.int("CP_TEST_UNSET_VAR_XYZ", "8080")).? == 8080).toBe(true);
    expect((try env.boolean("CP_TEST_UNSET_VAR_XYZ", "true")).? == true).toBe(true);
    expect((try env.boolish("CP_TEST_UNSET_VAR_XYZ", "1")).? == true).toBe(true);

    const u = (try env.url("CP_TEST_UNSET_VAR_XYZ", "https://example.com:8443/api")).?;
    expect(std.mem.eql(u8, u.hostname, "example.com")).toBe(true);

    const arr = try env.array(alloc, "CP_TEST_UNSET_VAR_XYZ", .int, "10, 20, 30", ',');
    defer alloc.free(arr);
    expect(arr.len == 3).toBe(true);
    expect(arr[0].int == 10 && arr[1].int == 20 && arr[2].int == 30).toBe(true);

    const specs: [2]MultiSpec = [
        MultiSpec{ key: "host", var_name: "CP_TEST_UNSET_VAR_XYZ", fallback: "localhost", value_type: .str },
        MultiSpec{ key: "port", var_name: "CP_TEST_UNSET_VAR_XYZ", fallback: "3000", value_type: .int },
    ];
    const entries = try env.multi(alloc, &specs);
    defer alloc.free(entries);
    expect(entries.len == 2).toBe(true);
    expect(std.mem.eql(u8, entries[0].value.str, "localhost")).toBe(true);
    expect(entries[1].value.int == 3000).toBe(true);

    expect(env.str("CP_TEST_UNSET_VAR_XYZ", null) == error.Nonexistent).toBe(true);

    env.disableFallbacks();
    expect(env.str("CP_TEST_UNSET_VAR_XYZ", "fb") == error.DisabledFallbacks).toBe(true);
    env.enableFallbacks();

    env.disableErrors();
    expect((try env.str("CP_TEST_UNSET_VAR_XYZ", null)) == null).toBe(true);
    env.enableErrors();
});
