import { findPackagePathSync, findPackageSync, fileExistsSync } from "../../packages/fd-package-json/src/index.cp";
import { mkdir, writeFileSync, remove, rmdir } from "cap:fs";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;
    const base = "/tmp/test_fd_pkg_json_cp";
    const sub = "/tmp/test_fd_pkg_json_cp/a/b";
    mkdir(base);
    mkdir("/tmp/test_fd_pkg_json_cp/a");
    mkdir(sub);
    const pkg_file = "/tmp/test_fd_pkg_json_cp/package.json";
    writeFileSync(pkg_file, "{\"name\":\"demo-pkg\",\"version\":\"1.2.3\"}");
    defer {
        remove(pkg_file);
        rmdir(sub);
        rmdir("/tmp/test_fd_pkg_json_cp/a");
        rmdir(base);
    }

    try std.testing.expect(fileExistsSync(pkg_file));
    try std.testing.expect(!fileExistsSync(base));

    const found_path = (try findPackagePathSync(alloc, sub)).?;
    defer alloc.free(found_path);
    try std.testing.expectEqualStrings(pkg_file, found_path);

    let pkg = (try findPackageSync(alloc, sub)).?;
    defer pkg.deinit(alloc);
    try std.testing.expectEqualStrings("demo-pkg", pkg.getString("name").?);
    try std.testing.expectEqualStrings("1.2.3", pkg.getString("version").?);
}
