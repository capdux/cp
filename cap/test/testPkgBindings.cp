// Tests for bindings (npm/bindings@1.5.0)
const std = @import("std");
import {
    BindingsError,
    BindingsOptions,
    DEFAULT_TRY_PATHS,
    ensureNodeExtension,
    getFileName,
    getRoot,
    resolveBindings,
    bindings,
} from "../../packages/bindings/src/index.cp";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Default try paths count & .node extension handling
    try std.testing.expectEqual(@as(usize, 13), DEFAULT_TRY_PATHS.len);
    const e1 = try ensureNodeExtension(alloc, "addon");
    defer alloc.free(e1);
    try std.testing.expectEqualStrings("addon.node", e1);
    const e2 = try ensureNodeExtension(alloc, "addon.node");
    defer alloc.free(e2);
    try std.testing.expectEqualStrings("addon.node", e2);

    // 2. getFileName with skipping and file:// URI decoding
    const frames: [3][]const u8 = [
        "/app/bindings.js",
        "/app/wrapper.js",
        "file:///opt/my%20pkg/lib/index.js",
    ];
    const f1 = try getFileName(alloc, &frames, "/app/bindings.js", null);
    defer alloc.free(f1);
    try std.testing.expectEqualStrings("/app/wrapper.js", f1);

    const f2 = try getFileName(alloc, &frames, "/app/bindings.js", "/app/wrapper.js");
    defer alloc.free(f2);
    try std.testing.expectEqualStrings("/opt/my pkg/lib/index.js", f2);

    // 3. Real temp module tree: getRoot + resolveBindings + bindings
    const io = std.Io.Threaded.global_single_threaded.io();
    const base_dir = "/tmp/cp_test_bindings_root";
    std.Io.Dir.cwd().deleteTree(io, base_dir) catch {};
    defer std.Io.Dir.cwd().deleteTree(io, base_dir) catch {};

    try std.Io.Dir.cwd().createDirPath(io, "/tmp/cp_test_bindings_root/lib/nested");
    try std.Io.Dir.cwd().createDirPath(io, "/tmp/cp_test_bindings_root/build/Release");
    try std.Io.Dir.cwd().writeFile(io, .{ .sub_path = "/tmp/cp_test_bindings_root/package.json", .data = "{\"name\":\"native-mod\"}\n" });
    try std.Io.Dir.cwd().writeFile(io, .{ .sub_path = "/tmp/cp_test_bindings_root/build/Release/addon.node", .data = "ELF" });

    const root = try getRoot(alloc, "/tmp/cp_test_bindings_root/lib/nested/index.js");
    defer alloc.free(root);
    try std.testing.expectEqualStrings(base_dir, root);

    let res = try resolveBindings(alloc, BindingsOptions{
        .bindings = "addon",
        .module_root = root,
    });
    defer res.deinit(alloc);
    try std.testing.expect(res.resolved_path != null);
    try std.testing.expectEqualStrings("/tmp/cp_test_bindings_root/build/Release/addon.node", res.resolved_path.?);
    try std.testing.expectEqual(@as(usize, 3), res.tries.len);

    const found_path = try bindings(alloc, BindingsOptions{
        .bindings = "addon.node",
        .module_root = root,
    });
    defer alloc.free(found_path);
    try std.testing.expectEqualStrings("/tmp/cp_test_bindings_root/build/Release/addon.node", found_path);

    // 4. Missing binding formats all 13 tried paths with arrow
    let miss = try resolveBindings(alloc, BindingsOptions{
        .bindings = "missing",
        .module_root = root,
        .arrow = " -> ",
    });
    defer miss.deinit(alloc);
    try std.testing.expect(miss.resolved_path == null);
    try std.testing.expectEqual(@as(usize, 13), miss.tries.len);
    const err_msg = try miss.formatError(alloc);
    defer alloc.free(err_msg);
    try std.testing.expect(std.mem.indexOf(u8, err_msg, "Could not locate the bindings file. Tried:") != null);
    try std.testing.expect(std.mem.indexOf(u8, err_msg, " -> ") != null);
    try std.testing.expectError(BindingsError.BindingsNotFound, bindings(alloc, BindingsOptions{
        .bindings = "missing",
        .module_root = root,
    }));
}
