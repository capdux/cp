// Tests for globwalk (crates.io/globwalk@0.9.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    FileType,
    DirEntry,
    GlobWalkerBuilder,
    GlobWalker,
    globBuilder,
    glob,
} from "globwalk";

fn cmpByPath(a: *const DirEntry, b: *const DirEntry): i32 {
    const order = std.mem.order(u8, a.relPath(), b.relPath());
    return switch (order) {
        .lt => -1,
        .eq => 0,
        .gt => 1,
    };
}

test("globwalk: FileType bitflags operations", () => {
    const f = FileType.FILE;
    const d = FileType.DIR;
    const fd = f.unionWith(d);
    expect(fd.contains(FileType.FILE)).toBe(true);
    expect(fd.contains(FileType.DIR)).toBe(true);
    expect(!fd.contains(FileType.SYMLINK)).toBe(true);
    expect(fd.intersection(FileType.FILE).eql(FileType.FILE)).toBe(true);
    expect(FileType.empty().isEmpty()).toBe(true);
    expect(FileType.all().contains(FileType.SYMLINK)).toBe(true);
});

test("globwalk: recursive walk with patterns, negation, maxDepth, sortBy, fileType", () => {
    const alloc = std.testing.allocator;
    const io = std.Io.Threaded.global_single_threaded.io();
    const base = "/tmp/cp_test_globwalk_b29";

    // Clean and populate test fixture directory
    std.Io.Dir.cwd().deleteTree(io, base) catch {};
    try std.Io.Dir.cwd().createDirPath(io, "/tmp/cp_test_globwalk_b29/sub/deep");
    try std.Io.Dir.cwd().createDirPath(io, "/tmp/cp_test_globwalk_b29/ignored");

    try std.Io.Dir.cwd().writeFile(io, .{ .sub_path = "/tmp/cp_test_globwalk_b29/a.txt", .data = "a" });
    try std.Io.Dir.cwd().writeFile(io, .{ .sub_path = "/tmp/cp_test_globwalk_b29/b.rs", .data = "b" });
    try std.Io.Dir.cwd().writeFile(io, .{ .sub_path = "/tmp/cp_test_globwalk_b29/sub/c.txt", .data = "c" });
    try std.Io.Dir.cwd().writeFile(io, .{ .sub_path = "/tmp/cp_test_globwalk_b29/sub/deep/d.txt", .data = "d" });
    try std.Io.Dir.cwd().writeFile(io, .{ .sub_path = "/tmp/cp_test_globwalk_b29/ignored/e.txt", .data = "e" });
    defer std.Io.Dir.cwd().deleteTree(io, base) catch {};

    // 1. Multi-pattern with negation (!ignored) and sorting
    const pats: [2][]const u8 = ["*.txt", "!ignored"];
    let b1 = try GlobWalkerBuilder.fromPatterns(alloc, base, &pats);
    defer b1.deinit();
    * = b1.sortBy(cmpByPath).fileType(FileType.FILE);
    let w1 = try b1.build();
    defer w1.deinit();

    expect(w1.count() == 3).toBe(true);
    const e0 = w1.next().?;
    expect(std.mem.eql(u8, e0.relPath(), "a.txt")).toBe(true);
    expect(e0.depth() == 1).toBe(true);
    const e1 = w1.next().?;
    expect(std.mem.eql(u8, e1.relPath(), "sub/c.txt")).toBe(true);
    expect(e1.depth() == 2).toBe(true);
    const e2 = w1.next().?;
    expect(std.mem.eql(u8, e2.relPath(), "sub/deep/d.txt")).toBe(true);
    expect(e2.depth() == 3).toBe(true);
    expect(w1.next() == null).toBe(true);

    // 2. maxDepth(2) skips sub/deep/d.txt
    let b2 = try GlobWalkerBuilder.fromPatterns(alloc, base, &pats);
    defer b2.deinit();
    * = b2.maxDepth(2).fileType(FileType.FILE);
    let w2 = try b2.build();
    defer w2.deinit();
    expect(w2.count() == 2).toBe(true);

    // 3. Absolute glob() splits base and pattern automatically
    let w3 = try glob(alloc, "/tmp/cp_test_globwalk_b29/*.rs");
    defer w3.deinit();
    expect(w3.count() == 1).toBe(true);
    const r0 = w3.next().?;
    expect(std.mem.eql(u8, r0.fileName(), "b.rs")).toBe(true);
});
