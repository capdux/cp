// Tests for walk-up-path (npm walk-up-path@4.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    walkUp,
    walkUpFrom,
    walkUpAll,
    freeWalkUpPaths,
    dirnamePath,
    resolvePath,
    resolvePathWithBase,
    isAbsolutePath,
    hasWindowsDrive,
} from "../../packages/walk-up-path/src/index.cp";

test("1. walk-up-path — walks absolute POSIX path to root", () => {
    let alloc = std.testing.allocator;
    let iter = try walkUp(alloc, "/a/b/c/d");
    defer iter.deinit();

    expect(std.mem.eql(u8, iter.next() ?? "", "/a/b/c/d")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/a/b/c")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/a/b")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/a")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/")).toBe(true);
    expect(iter.next() == null).toBe(true);
    expect(iter.next() == null).toBe(true);
});

test("2. walk-up-path — root path yields only root", () => {
    let alloc = std.testing.allocator;
    let iter = try walkUp(alloc, "/");
    defer iter.deinit();

    expect(std.mem.eql(u8, iter.next() ?? "", "/")).toBe(true);
    expect(iter.next() == null).toBe(true);
});

test("3. walk-up-path — normalizes dots, double dots, and trailing slashes", () => {
    let alloc = std.testing.allocator;
    let iter = try walkUpFrom(alloc, "/home/user/proj", "./sub/../pkg/src/");
    defer iter.deinit();

    expect(std.mem.eql(u8, iter.next() ?? "", "/home/user/proj/pkg/src")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/home/user/proj/pkg")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/home/user/proj")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/home/user")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/home")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "/")).toBe(true);
    expect(iter.next() == null).toBe(true);
});

test("4. walk-up-path — Windows drive path walks up to drive root", () => {
    let alloc = std.testing.allocator;
    let iter = try walkUp(alloc, "C:\\foo\\bar\\baz");
    defer iter.deinit();

    expect(std.mem.eql(u8, iter.next() ?? "", "C:\\foo\\bar\\baz")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "C:\\foo\\bar")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "C:\\foo")).toBe(true);
    expect(std.mem.eql(u8, iter.next() ?? "", "C:\\")).toBe(true);
    expect(iter.next() == null).toBe(true);
});

test("5. walk-up-path — walkUpAll, reset, dirnamePath & resolvePath helpers", () => {
    let alloc = std.testing.allocator;
    let all = try walkUpAll(alloc, "/x/y");
    defer freeWalkUpPaths(alloc, all);

    expect(all.len).toBe(3);
    expect(std.mem.eql(u8, all[0], "/x/y")).toBe(true);
    expect(std.mem.eql(u8, all[1], "/x")).toBe(true);
    expect(std.mem.eql(u8, all[2], "/")).toBe(true);

    expect(std.mem.eql(u8, dirnamePath("/a/b"), "/a")).toBe(true);
    expect(std.mem.eql(u8, dirnamePath("/a"), "/")).toBe(true);
    expect(std.mem.eql(u8, dirnamePath("/"), "/")).toBe(true);
    expect(isAbsolutePath("/foo")).toBe(true);
    expect(isAbsolutePath("rel/path")).toBe(false);
    expect(hasWindowsDrive("C:\\Users")).toBe(true);

    let r = try resolvePath(alloc, "/a/b/../c");
    defer alloc.free(r);
    expect(std.mem.eql(u8, r, "/a/c")).toBe(true);

    let r2 = try resolvePathWithBase(alloc, "/base", "child");
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "/base/child")).toBe(true);
});
