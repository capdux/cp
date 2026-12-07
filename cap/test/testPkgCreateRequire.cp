import { createRequire, isDir, nodeModulePaths } from "../../packages/create-require/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // Directory input appends index.js
    try std.testing.expect(isDir("/data/dev/cp/packages"));
    try std.testing.expect(!isDir("/data/dev/cp/nonexistent_dir_xyz"));

    let ctx_dir = try createRequire(alloc, "/data/dev/cp/packages");
    defer ctx_dir.deinit(alloc);
    try std.testing.expectEqualStrings("/data/dev/cp/packages/index.js", ctx_dir.filename);
    try std.testing.expectEqualStrings("/data/dev/cp/packages", ctx_dir.dirname);
    try std.testing.expect(ctx_dir.paths.items.len >= 3);
    try std.testing.expectEqualStrings("/data/dev/cp/packages/node_modules", ctx_dir.paths.items[0]);

    // File input keeps filename as-is
    let ctx_file = try createRequire(alloc, "/a/b/app.js");
    defer ctx_file.deinit(alloc);
    try std.testing.expectEqualStrings("/a/b/app.js", ctx_file.filename);
    try std.testing.expectEqualStrings("/a/b", ctx_file.dirname);
    try std.testing.expectEqualStrings("/a/b/node_modules", ctx_file.paths.items[0]);
    try std.testing.expectEqualStrings("/a/node_modules", ctx_file.paths.items[1]);

    // Null filename falls back to "."
    let ctx_null = try createRequire(alloc, null);
    defer ctx_null.deinit(alloc);
    try std.testing.expect(std.mem.endsWith(u8, ctx_null.filename, "index.js"));

    let paths = try nodeModulePaths(alloc, "/x/y");
    defer {
        for (p of paths.items) alloc.free(p);
        paths.deinit(alloc);
    }
    try std.testing.expect(paths.items.len >= 2);
}
