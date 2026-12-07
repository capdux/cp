// Tests for unc-path-regex (npm/unc-path-regex@0.1.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { UNC_PATH_PATTERN, uncPathRegex, matchUncPath, testUncPath } from "unc-path-regex";

test("unc-path-regex: pattern constant and getter", () => {
    expect(std.mem.eql(u8, uncPathRegex(), UNC_PATH_PATTERN)).toBe(true);
    expect(UNC_PATH_PATTERN.len > 0).toBe(true);
});

test("unc-path-regex: matches valid Windows UNC paths", () => {
    expect(testUncPath("\\\\server\\share")).toBe(true);
    expect(testUncPath("\\\\server\\share\\file.txt")).toBe(true);
    expect(testUncPath("//server/share/folder")).toBe(true);
    expect(testUncPath("\\\\127.0.0.1\\c$\\dir")).toBe(true);
    expect(testUncPath("///server//share")).toBe(true);

    const m = matchUncPath("\\\\host\\share\\sub\\a.txt").?;
    expect(std.mem.eql(u8, m, "\\\\host\\share")).toBe(true);
});

test("unc-path-regex: rejects non-UNC paths", () => {
    expect(testUncPath("")).toBe(false);
    expect(testUncPath("\\server\\share")).toBe(false);
    expect(testUncPath("/server/share")).toBe(false);
    expect(testUncPath("\\\\server")).toBe(false);
    expect(testUncPath("\\\\server\\")).toBe(false);
    expect(testUncPath("C:\\Users\\alice")).toBe(false);
    expect(testUncPath("relative/path")).toBe(false);
    expect(matchUncPath("\\\\onlyhost") == null).toBe(true);
});
