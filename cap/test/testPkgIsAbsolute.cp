// Tests for is-absolute (npm/is-absolute@1.0.0)
import { test, expect } from "cap:test";
import {
    isAbsolute,
    posix,
    win32,
    isUnc,
    isRelative,
    isRelativePosix,
} from "is-absolute";

test("is-absolute: posix absolute and relative paths", () => {
    expect(posix("/home/foo")).toBe(true);
    expect(posix("/")).toBe(true);
    expect(posix("home/foo")).toBe(false);
    expect(posix("./foo")).toBe(false);
    expect(posix("")).toBe(false);
    expect(isRelativePosix("a/b")).toBe(true);
    expect(isRelativePosix("/a/b")).toBe(false);
    expect(isAbsolute("/usr/local/bin")).toBe(true);
    expect(isAbsolute("usr/local/bin")).toBe(false);
});

test("is-absolute: win32 drive, UNC, and relative paths", () => {
    expect(win32("C:\\Users\\alice")).toBe(true);
    expect(win32("c:/Users/alice")).toBe(true);
    expect(win32("\\\\server\\share\\file.txt")).toBe(true);
    expect(win32("\\root\\file")).toBe(true);
    expect(win32("/unix/style")).toBe(true);
    expect(win32("C:relative\\path")).toBe(false);
    expect(win32("foo\\bar")).toBe(false);
    expect(win32("")).toBe(false);

    expect(isUnc("\\\\server\\share")).toBe(true);
    expect(isUnc("C:\\server\\share")).toBe(false);
    expect(isRelative("foo\\bar")).toBe(true);
    expect(isRelative("C:foo")).toBe(true);
    expect(isRelative("C:\\foo")).toBe(false);
});
