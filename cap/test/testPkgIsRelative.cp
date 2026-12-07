// Tests for is-relative (npm/is-relative@1.0.0)
import { test, expect } from "cap:test";
import { isRelative, isRelativePosix } from "is-relative";

test("is-relative: relative paths return true", () => {
    expect(isRelative("a/b/c.js")).toBe(true);
    expect(isRelative("./a/b/c.js")).toBe(true);
    expect(isRelative("../a/b/c.js")).toBe(true);
    expect(isRelative("foo\\bar\\baz")).toBe(true);
    expect(isRelative("C:foo\\bar")).toBe(true);
    expect(isRelative("")).toBe(true);
    expect(isRelative("README.md")).toBe(true);
});

test("is-relative: absolute and UNC paths return false", () => {
    expect(isRelative("/a/b/c.js")).toBe(false);
    expect(isRelative("/")).toBe(false);
    expect(isRelative("\\a\\b\\c")).toBe(false);
    expect(isRelative("\\\\server\\share\\file.txt")).toBe(false);
    expect(isRelative("C:\\Users\\alice")).toBe(false);
    expect(isRelative("c:/Users/alice")).toBe(false);
    expect(isRelative("D:/")).toBe(false);
});

test("is-relative: posix helper", () => {
    expect(isRelativePosix("a/b/c")).toBe(true);
    expect(isRelativePosix("./foo")).toBe(true);
    expect(isRelativePosix("/usr/bin")).toBe(false);
    expect(isRelativePosix("C:\\foo")).toBe(true);
});
