import {
    VirtualVolume, FsTarget, patchFs, patchRequire,
    unixify, correctPath, stripBom, FS_SYNC_METHODS, FS_ASYNC_METHODS,
} from "../../packages/fs-monkey/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // Path normalization & unixify
    const ux1 = try unixify(alloc, "C:\\foo\\bar\\", true, true);
    defer alloc.free(ux1);
    try std.testing.expectEqualStrings("/foo/bar", ux1);

    const c1 = try correctPath(alloc, "\\\\?\\C:\\dir\\file.js", true);
    defer alloc.free(c1);
    try std.testing.expectEqualStrings("/dir/file.js", c1);

    const bom_bytes: [6]u8 = [0xEF, 0xBB, 0xBF, 'a', 'b', 'c'];
    try std.testing.expectEqualStrings("abc", stripBom(&bom_bytes));
    try std.testing.expectEqual(39 as usize, FS_SYNC_METHODS.len);
    try std.testing.expectEqual(40 as usize, FS_ASYNC_METHODS.len);

    // VirtualVolume + patchFs + unpatch
    let vol = VirtualVolume.init(alloc, 42);
    defer vol.deinit();
    try vol.mkdirSync("/app");
    try vol.mkdirSync("/app/pkg");
    try vol.writeFileSync("/app/pkg/package.json", "{\"main\":\"./entry.js\"}");
    try vol.writeFileSync("/app/pkg/entry.js", "module.exports = 123;");
    try vol.writeFileSync("/app/hello.js", "module.exports = 'hi';");
    try vol.symlinkSync("/app/hello.js", "/app/link.js");

    let fs_target = try FsTarget.initDefault(alloc);
    defer fs_target.deinit();
    try std.testing.expectEqual(0 as u64, fs_target.ownerOf("readFileSync").?);

    let guard = try patchFs(alloc, &vol, &fs_target);
    defer guard.deinit();
    try std.testing.expectEqual(42 as u64, fs_target.ownerOf("readFileSync").?);
    try std.testing.expectEqual(42 as u64, fs_target.promises_owner);
    guard.unpatch();
    try std.testing.expectEqual(0 as u64, fs_target.ownerOf("readFileSync").?);
    try std.testing.expectEqual(0 as u64, fs_target.promises_owner);

    // patchRequire module resolution
    let resolver = patchRequire(alloc, &vol, false);
    defer resolver.deinit();
    const search: [1][]const u8 = ["/app"];
    const r1 = (try resolver.findPath("./hello", &search, false)).?;
    try std.testing.expectEqualStrings("/app/hello.js", r1);
    const r2 = (try resolver.findPath("./pkg", &search, false)).?;
    try std.testing.expectEqualStrings("/app/pkg/entry.js", r2);
    const r3 = (try resolver.findPath("/app/link.js", &search, false)).?;
    try std.testing.expectEqualStrings("/app/hello.js", r3);
    try std.testing.expectEqualStrings("module.exports = 'hi';", try resolver.loadSource(r1));
}
