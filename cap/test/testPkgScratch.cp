// Tests for scratch (crates.io/scratch@1.0.9)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DEFAULT_BASE_DIR,
    LOCK_FILE_NAME,
    resolveBaseDir,
    dirExists,
    pathWithBase,
    path,
    lockFilePathWithBase,
    lockFilePath,
} from "scratch";

test("scratch: resolveBaseDir returns a non-empty base directory", () => {
    const base = resolveBaseDir();
    expect(base.len > 0).toBe(true);
    expect(DEFAULT_BASE_DIR.len > 0).toBe(true);
    expect(std.mem.eql(u8, LOCK_FILE_NAME, ".lock")).toBe(true);
});

test("scratch: pathWithBase creates shared scratch directory and is idempotent", () => {
    const alloc = std.testing.allocator;
    const base = "/tmp/cp-scratch-test-root";
    const p1 = try pathWithBase(alloc, base, "mycrate");
    defer alloc.free(p1);
    expect(std.mem.eql(u8, p1, "/tmp/cp-scratch-test-root/mycrate")).toBe(true);
    expect(dirExists(p1)).toBe(true);

    // Second call returns identical path and succeeds even when directory already exists
    const p2 = try pathWithBase(alloc, base, "mycrate");
    defer alloc.free(p2);
    expect(std.mem.eql(u8, p1, p2)).toBe(true);
});

test("scratch: lockFilePathWithBase returns .lock inside scratch dir", () => {
    const alloc = std.testing.allocator;
    const base = "/tmp/cp-scratch-test-root";
    const lp = try lockFilePathWithBase(alloc, base, "demo");
    defer alloc.free(lp);
    expect(std.mem.eql(u8, lp, "/tmp/cp-scratch-test-root/demo/.lock")).toBe(true);
    expect(dirExists("/tmp/cp-scratch-test-root/demo")).toBe(true);
});

test("scratch: path and lockFilePath work with default resolved base", () => {
    const alloc = std.testing.allocator;
    const p = try path(alloc, "cp-unit-test-scratch");
    defer alloc.free(p);
    expect(dirExists(p)).toBe(true);

    const lp = try lockFilePath(alloc, "cp-unit-test-scratch");
    defer alloc.free(lp);
    expect(std.mem.endsWith(u8, lp, "/.lock")).toBe(true);
});
