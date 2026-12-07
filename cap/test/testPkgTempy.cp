// Tests for tempy (npm/tempy@3.2.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { exists, readFileSync, remove, rmdir } from "cap:fs";
import {
    TempyError,
    TempDirOptions,
    TempFileOptions,
    assertSafePathComponent,
    uniqueString,
    rootTemporaryDirectory,
    temporaryDirectory,
    temporaryFile,
    temporaryWriteSync,
} from "tempy";

test("tempy: uniqueString generates 32-char lowercase hex", () => {
    const alloc = std.testing.allocator;
    const s1 = try uniqueString(alloc);
    defer alloc.free(s1);
    const s2 = try uniqueString(alloc);
    defer alloc.free(s2);
    expect(s1.len).toBe(32);
    expect(s2.len).toBe(32);
    expect(std.mem.eql(u8, s1, s2)).toBe(false);
});

test("tempy: rootTemporaryDirectory returns non-empty path", () => {
    const alloc = std.testing.allocator;
    const root = try rootTemporaryDirectory(alloc);
    defer alloc.free(root);
    expect(root.len > 0).toBe(true);
    expect(root[0] == '/').toBe(true);
});

test("tempy: assertSafePathComponent rejects traversal and separators", () => {
    try assertSafePathComponent("valid-name.txt");
    const r1 = assertSafePathComponent("..");
    expect(r1 == TempyError.UnsafePathComponent).toBe(true);
    const r2 = assertSafePathComponent("a/b");
    expect(r2 == TempyError.UnsafePathComponent).toBe(true);
    const r3 = assertSafePathComponent("   ");
    expect(r3 == TempyError.UnsafePathComponent).toBe(true);
});

test("tempy: temporaryDirectory creates directory with prefix", () => {
    const alloc = std.testing.allocator;
    const dir = try temporaryDirectory(alloc, TempDirOptions { prefix: "cp_tempy_" });
    defer alloc.free(dir);
    expect(exists(dir)).toBe(true);
    expect(std.mem.indexOf(u8, dir, "cp_tempy_") != null).toBe(true);
    rmdir(dir);
});

test("tempy: temporaryFile with extension and name options", () => {
    const alloc = std.testing.allocator;
    const f1 = try temporaryFile(alloc, TempFileOptions { extension: ".json" });
    defer alloc.free(f1);
    expect(std.mem.endsWith(u8, f1, ".json")).toBe(true);

    const f2 = try temporaryFile(alloc, TempFileOptions { name: "hello.txt" });
    defer alloc.free(f2);
    expect(std.mem.endsWith(u8, f2, "/hello.txt")).toBe(true);
    if (idx := std.mem.lastIndexOfScalar(u8, f2, '/')) {
        rmdir(f2[0..idx]);
    }

    const both = temporaryFile(alloc, TempFileOptions { name: "a.txt", extension: "txt" });
    expect(both == TempyError.MutuallyExclusiveOptions).toBe(true);
});

test("tempy: temporaryWriteSync writes content and can be read back", () => {
    const alloc = std.testing.allocator;
    const file_path = try temporaryWriteSync(alloc, "hello tempy!", TempFileOptions { extension: "txt" });
    defer alloc.free(file_path);
    expect(exists(file_path)).toBe(true);
    const content = readFileSync(file_path);
    expect(std.mem.eql(u8, content, "hello tempy!")).toBe(true);
    remove(file_path);
});
