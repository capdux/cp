// Tests for remove-trailing-separator (npm/remove-trailing-separator@1.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { removeTrailingSeparator, removeTrailingSeparatorWith } from "remove-trailing-separator";

test("remove-trailing-separator: POSIX paths", () => {
    expect(std.mem.eql(u8, removeTrailingSeparatorWith("/foo/bar/", false), "/foo/bar")).toBe(true);
    expect(std.mem.eql(u8, removeTrailingSeparatorWith("/foo/bar///", false), "/foo/bar")).toBe(true);
    expect(std.mem.eql(u8, removeTrailingSeparatorWith("/foo/bar", false), "/foo/bar")).toBe(true);
    expect(std.mem.eql(u8, removeTrailingSeparatorWith("/", false), "/")).toBe(true);
    expect(std.mem.eql(u8, removeTrailingSeparatorWith("///", false), "/")).toBe(true);
    expect(std.mem.eql(u8, removeTrailingSeparatorWith("", false), "")).toBe(true);
    // Backslash is not a separator on POSIX
    expect(std.mem.eql(u8, removeTrailingSeparatorWith("\\foo\\", false), "\\foo\\")).toBe(true);
    // Host-default call
    expect(std.mem.eql(u8, removeTrailingSeparator("/a/b/c///"), "/a/b/c")).toBe(true);
});

test("remove-trailing-separator: Windows paths", () => {
    expect(std.mem.eql(u8, removeTrailingSeparatorWith("\\foo\\", true), "\\foo")).toBe(true);
    expect(std.mem.eql(u8, removeTrailingSeparatorWith("\\foo\\\\\\", true), "\\foo")).toBe(true);
    expect(std.mem.eql(u8, removeTrailingSeparatorWith("C:\\dir\\/\\", true), "C:\\dir")).toBe(true);
    expect(std.mem.eql(u8, removeTrailingSeparatorWith("\\\\\\", true), "\\")).toBe(true);
});
