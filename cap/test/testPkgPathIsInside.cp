// Tests for path-is-inside (npm/path-is-inside@1.0.2)
import { test, expect } from "cap:test";
import { pathIsInside, pathIsInsideWithPlatform } from "path-is-inside";

test("path-is-inside: POSIX basic inside and equal checks", () => {
    expect(pathIsInsideWithPlatform("/a/b/c", "/a/b", '/', false)).toBe(true);
    expect(pathIsInsideWithPlatform("/a/b/c/", "/a/b/", '/', false)).toBe(true);
    expect(pathIsInsideWithPlatform("/a/b", "/a/b", '/', false)).toBe(true);
    expect(pathIsInsideWithPlatform("/a/b/", "/a/b", '/', false)).toBe(true);
    expect(pathIsInsideWithPlatform("/a/b", "/a/b/", '/', false)).toBe(true);
    expect(pathIsInsideWithPlatform("/a/bc", "/a/b", '/', false)).toBe(false);
    expect(pathIsInsideWithPlatform("/a", "/a/b", '/', false)).toBe(false);
    expect(pathIsInsideWithPlatform("/a/B/c", "/a/b", '/', false)).toBe(false);
});

test("path-is-inside: Windows case-insensitive backslash checks", () => {
    expect(pathIsInsideWithPlatform("C:\\a\\b\\c", "c:\\A\\B", '\\', true)).toBe(true);
    expect(pathIsInsideWithPlatform("C:\\a\\b\\", "c:\\A\\B\\", '\\', true)).toBe(true);
    expect(pathIsInsideWithPlatform("C:\\a\\bc", "C:\\a\\b", '\\', true)).toBe(false);
    expect(pathIsInsideWithPlatform("D:\\a\\b", "C:\\a\\b", '\\', true)).toBe(false);
});

test("path-is-inside: host pathIsInside works on POSIX", () => {
    expect(pathIsInside("/usr/local/bin", "/usr/local")).toBe(true);
    expect(pathIsInside("/usr/local2", "/usr/local")).toBe(false);
});
