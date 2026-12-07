// cap/test/testPkgDeprecation.cp — Tests for deprecation package
const std = @import("std");
import { test, expect } from "cap:test";
import { Deprecation } from "deprecation";

test("deprecation: init sets name and message", () => {
    const err = Deprecation.init("oldMethod() is deprecated");
    expect(std.mem.eql(u8, err.name, "Deprecation")).toBe(true);
    expect(std.mem.eql(u8, err.message, "oldMethod() is deprecated")).toBe(true);
    expect(err.isDeprecation()).toBe(true);
});

test("deprecation: empty message", () => {
    const err = Deprecation.init("");
    expect(std.mem.eql(u8, err.name, "Deprecation")).toBe(true);
    expect(err.message.len == 0).toBe(true);
});
