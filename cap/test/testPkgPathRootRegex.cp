// Tests for path-root-regex (npm/path-root-regex@0.1.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { PATH_ROOT_PATTERN, pathRootRegex, matchPathRoot, execPathRoot } from "path-root-regex";

test("path-root-regex: pattern constant and POSIX roots", () => {
    expect(std.mem.eql(u8, pathRootRegex(), PATH_ROOT_PATTERN)).toBe(true);
    expect(std.mem.eql(u8, execPathRoot("/foo/bar"), "/")).toBe(true);
    expect(std.mem.eql(u8, execPathRoot("/"), "/")).toBe(true);
    expect(std.mem.eql(u8, execPathRoot("\\foo\\bar"), "\\")).toBe(true);
    expect(std.mem.eql(u8, execPathRoot("foo/bar"), "")).toBe(true);
    expect(std.mem.eql(u8, execPathRoot(""), "")).toBe(true);
});

test("path-root-regex: Windows drive roots", () => {
    const m1 = matchPathRoot("C:\\Users\\alice");
    expect(std.mem.eql(u8, m1.root, "C:\\")).toBe(true);
    expect(std.mem.eql(u8, m1.device, "C:")).toBe(true);
    expect(std.mem.eql(u8, m1.sep, "\\")).toBe(true);

    const m2 = matchPathRoot("d:/projects/cp");
    expect(std.mem.eql(u8, m2.root, "d:/")).toBe(true);
    expect(std.mem.eql(u8, m2.device, "d:")).toBe(true);
    expect(std.mem.eql(u8, m2.sep, "/")).toBe(true);

    const m3 = matchPathRoot("C:relative");
    expect(std.mem.eql(u8, m3.root, "C:")).toBe(true);
    expect(std.mem.eql(u8, m3.sep, "")).toBe(true);
});

test("path-root-regex: Windows UNC roots", () => {
    const m1 = matchPathRoot("\\\\server\\share\\file.txt");
    expect(std.mem.eql(u8, m1.root, "\\\\server\\share\\")).toBe(true);
    expect(std.mem.eql(u8, m1.device, "\\\\server\\share")).toBe(true);
    expect(std.mem.eql(u8, m1.sep, "\\")).toBe(true);

    const m2 = matchPathRoot("//host/share");
    expect(std.mem.eql(u8, m2.root, "//host/share")).toBe(true);
    expect(std.mem.eql(u8, m2.sep, "")).toBe(true);

    expect(std.mem.eql(u8, execPathRoot("///host/share"), "/")).toBe(true);
});
