// Tests for filename-reserved-regex (npm filename-reserved-regex@4.1.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    FILENAME_RESERVED_PATTERN,
    WINDOWS_RESERVED_NAME_PATTERN,
    isReservedChar,
    hasFilenameReserved,
    replaceFilenameReserved,
    isWindowsReservedName,
} from "../../packages/filename-reserved-regex/src/index.cp";

test("1. filename-reserved-regex — reserved characters & trailing space/dot", () => {
    const alloc = std.testing.allocator;

    expect(FILENAME_RESERVED_PATTERN.len > 0).toBe(true);
    expect(WINDOWS_RESERVED_NAME_PATTERN.len > 0).toBe(true);

    expect(isReservedChar('/')).toBe(true);
    expect(isReservedChar('\\')).toBe(true);
    expect(isReservedChar(':')).toBe(true);
    expect(isReservedChar(0x00)).toBe(true);
    expect(isReservedChar(0x1F)).toBe(true);
    expect(isReservedChar('a')).toBe(false);

    expect(hasFilenameReserved("foo/bar")).toBe(true);
    expect(hasFilenameReserved("foo:bar")).toBe(true);
    expect(hasFilenameReserved("foo?bar")).toBe(true);
    expect(hasFilenameReserved("foo*bar")).toBe(true);
    expect(hasFilenameReserved("foo|bar")).toBe(true);
    expect(hasFilenameReserved("foo ")).toBe(true);
    expect(hasFilenameReserved("foo.")).toBe(true);
    expect(hasFilenameReserved("foo-bar.txt")).toBe(false);
    expect(hasFilenameReserved("")).toBe(false);

    const r1 = try replaceFilenameReserved(alloc, "foo/bar:baz.", "!");
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "foo!bar!baz!")).toBe(true);

    const r2 = try replaceFilenameReserved(alloc, "safe-name.txt", "_");
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "safe-name.txt")).toBe(true);
});

test("2. filename-reserved-regex — Windows reserved device names", () => {
    expect(isWindowsReservedName("CON")).toBe(true);
    expect(isWindowsReservedName("con")).toBe(true);
    expect(isWindowsReservedName("PRN")).toBe(true);
    expect(isWindowsReservedName("aux")).toBe(true);
    expect(isWindowsReservedName("NUL.txt")).toBe(true);
    expect(isWindowsReservedName("nul.tar.gz")).toBe(true);
    expect(isWindowsReservedName("CONIN$")).toBe(true);
    expect(isWindowsReservedName("conout$.log")).toBe(true);
    expect(isWindowsReservedName("COM1")).toBe(true);
    expect(isWindowsReservedName("com9.txt")).toBe(true);
    expect(isWindowsReservedName("LPT1")).toBe(true);
    expect(isWindowsReservedName("lpt9  .txt")).toBe(true);
    expect(isWindowsReservedName("COM\xC2\xB9")).toBe(true);
    expect(isWindowsReservedName("COM\xC2\xB2.txt")).toBe(true);
    expect(isWindowsReservedName("LPT\xC2\xB3")).toBe(true);

    expect(isWindowsReservedName("COM10")).toBe(false);
    expect(isWindowsReservedName("LPT10")).toBe(false);
    expect(isWindowsReservedName("console")).toBe(false);
    expect(isWindowsReservedName("foo.txt")).toBe(false);
    expect(isWindowsReservedName("")).toBe(false);
});
