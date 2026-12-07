// Tests for path-root (npm/path-root@0.1.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { pathRoot, pathRootOpt, pathRootParts, hasPathRoot, PathRootError } from "path-root";

test("path-root: extracts POSIX, Windows drive, and UNC roots", () => {
    expect(std.mem.eql(u8, pathRoot("/a/b/c"), "/")).toBe(true);
    expect(std.mem.eql(u8, pathRoot("C:\\Users\\bob"), "C:\\")).toBe(true);
    expect(std.mem.eql(u8, pathRoot("c:/a/b"), "c:/")).toBe(true);
    expect(std.mem.eql(u8, pathRoot("\\\\server\\share\\dir"), "\\\\server\\share\\")).toBe(true);
    expect(std.mem.eql(u8, pathRoot("relative/path.txt"), "")).toBe(true);

    expect(hasPathRoot("/etc/hosts")).toBe(true);
    expect(hasPathRoot("C:\\")).toBe(true);
    expect(hasPathRoot("relative/path.txt")).toBe(false);
});

test("path-root: pathRootOpt and pathRootParts", () => {
    const ok = try pathRootOpt("/usr/local");
    expect(std.mem.eql(u8, ok, "/")).toBe(true);

    const errRes = pathRootOpt(null);
    let gotExpectedErr: bool = false;
    errRes catch |e| {
        if (e == PathRootError.ExpectedString) gotExpectedErr = true;
    };
    expect(gotExpectedErr).toBe(true);

    const parts = pathRootParts("\\\\fs\\docs\\readme.md");
    expect(std.mem.eql(u8, parts.device, "\\\\fs\\docs")).toBe(true);
    expect(std.mem.eql(u8, parts.sep, "\\")).toBe(true);
});
