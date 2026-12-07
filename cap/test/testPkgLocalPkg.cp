// Tests for local-pkg (npm/local-pkg@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { mkdir, writeFileSync, remove, rmdir } from "cap:fs";
import {
    PackageResolvingOptions,
    resolveModule,
    getPackageInfo,
    getPackageInfoSync,
    isPackageExists,
    loadPackageJSONSync,
    isPackageListedSync,
} from "local-pkg";

test("local-pkg: resolveModule, getPackageInfo, isPackageExists, isPackageListed", () => {
    const alloc = std.testing.allocator;
    const base = "/tmp/cp_test_local_pkg_ws";
    const nm = "/tmp/cp_test_local_pkg_ws/node_modules";
    const pkgDir = "/tmp/cp_test_local_pkg_ws/node_modules/demo-lib";
    const subDir = "/tmp/cp_test_local_pkg_ws/src";
    mkdir(base);
    mkdir(nm);
    mkdir(pkgDir);
    mkdir(subDir);
    writeFileSync("/tmp/cp_test_local_pkg_ws/package.json", "{\"name\":\"app\",\"dependencies\":{\"demo-lib\":\"^1.2.3\"}}");
    writeFileSync("/tmp/cp_test_local_pkg_ws/node_modules/demo-lib/package.json", "{\"name\":\"demo-lib\",\"version\":\"1.2.3\",\"main\":\"entry.js\"}");
    writeFileSync("/tmp/cp_test_local_pkg_ws/node_modules/demo-lib/entry.js", "module.exports = 1;");
    defer {
        remove("/tmp/cp_test_local_pkg_ws/node_modules/demo-lib/entry.js");
        remove("/tmp/cp_test_local_pkg_ws/node_modules/demo-lib/package.json");
        remove("/tmp/cp_test_local_pkg_ws/package.json");
        rmdir(subDir);
        rmdir(pkgDir);
        rmdir(nm);
        rmdir(base);
    }

    const roots: [1][]const u8 = .{subDir};
    const opts = PackageResolvingOptions { paths: roots[0..] };

    expect(isPackageExists(alloc, "demo-lib", opts)).toBe(true);
    expect(isPackageExists(alloc, "nonexistent-xyz", opts)).toBe(false);

    const modPath = (try resolveModule(alloc, "demo-lib", opts)).?;
    defer alloc.free(modPath);
    expect(std.mem.endsWith(u8, modPath, "/node_modules/demo-lib/entry.js")).toBe(true);

    let info = (try getPackageInfo(alloc, "demo-lib", opts)).?;
    defer info.deinit(alloc);
    expect(std.mem.eql(u8, info.name, "demo-lib")).toBe(true);
    expect(std.mem.eql(u8, info.version.?, "1.2.3")).toBe(true);
    expect(std.mem.eql(u8, info.rootPath, pkgDir)).toBe(true);

    let info2 = (try getPackageInfoSync(alloc, "demo-lib", opts)).?;
    defer info2.deinit(alloc);
    expect(std.mem.endsWith(u8, info2.packageJsonPath, "demo-lib/package.json")).toBe(true);

    let rootPkg = (try loadPackageJSONSync(alloc, subDir)).?;
    defer rootPkg.deinit(alloc);
    expect(std.mem.eql(u8, rootPkg.get("name").?.asString().?, "app")).toBe(true);

    expect(try isPackageListedSync(alloc, "demo-lib", subDir)).toBe(true);
    expect(try isPackageListedSync(alloc, "other-pkg", subDir)).toBe(false);
});
