// Tests for is-installed-globally (npm/is-installed-globally@1.0.1)
const std = @import("std");
import {
    GlobalPackageDirs,
    isInsideDir,
    isNvmGlobalPath,
    isInstalledGloballyForDir,
} from "../../packages/is-installed-globally/src/index.cp";

fn main(): !void {
    const alloc = std.heap.page_allocator;
    const io = std.Io.Threaded.global_single_threaded.io();
    const base_dir = "/tmp/cp_test_is_installed_globally";
    std.Io.Dir.cwd().deleteTree(io, base_dir) catch {};
    defer std.Io.Dir.cwd().deleteTree(io, base_dir) catch {};

    try std.Io.Dir.cwd().createDirPath(io, "/tmp/cp_test_is_installed_globally/npm/lib/node_modules/my-cli");
    try std.Io.Dir.cwd().createDirPath(io, "/tmp/cp_test_is_installed_globally/yarn/global/node_modules/yarn-cli");
    try std.Io.Dir.cwd().createDirPath(io, "/tmp/cp_test_is_installed_globally/local/my-project");

    const dirs = GlobalPackageDirs{
        .npm_packages = "/tmp/cp_test_is_installed_globally/npm/lib/node_modules",
        .yarn_packages = "/tmp/cp_test_is_installed_globally/yarn/global/node_modules",
    };

    // 1. Package inside npm / yarn global node_modules -> true
    try std.testing.expect(isInstalledGloballyForDir(
        alloc,
        "/tmp/cp_test_is_installed_globally/npm/lib/node_modules/my-cli",
        dirs,
        null,
        null,
    ));
    try std.testing.expect(isInstalledGloballyForDir(
        alloc,
        "/tmp/cp_test_is_installed_globally/yarn/global/node_modules/yarn-cli",
        dirs,
        null,
        null,
    ));

    // 2. Local project directory -> false
    try std.testing.expect(!isInstalledGloballyForDir(
        alloc,
        "/tmp/cp_test_is_installed_globally/local/my-project",
        dirs,
        null,
        null,
    ));

    // 3. Direct isInsideDir check
    try std.testing.expect(isInsideDir(
        alloc,
        "/tmp/cp_test_is_installed_globally/npm/lib/node_modules/my-cli",
        "/tmp/cp_test_is_installed_globally/npm/lib/node_modules",
    ));
    try std.testing.expect(!isInsideDir(
        alloc,
        "/tmp/cp_test_is_installed_globally/local/my-project",
        "/tmp/cp_test_is_installed_globally/npm/lib/node_modules",
    ));

    // 4. NVM_DIR & NVM_HOME global path matching
    try std.testing.expect(isNvmGlobalPath(
        "/home/dev/.nvm/versions/node/v20.11.1/lib/node_modules/eslint/lib",
        "/home/dev/.nvm",
        null,
    ));
    try std.testing.expect(!isNvmGlobalPath(
        "/home/dev/projects/versions/node/v20.11.1/lib/node_modules/eslint",
        "/home/dev/.nvm",
        null,
    ));
    try std.testing.expect(isNvmGlobalPath(
        "/nvm-win/v18.19.0/node_modules/prettier",
        null,
        "/nvm-win",
    ));
    try std.testing.expect(isInstalledGloballyForDir(
        alloc,
        "/home/dev/.nvm/versions/node/v22.0.0/lib/node_modules/pkg",
        dirs,
        "/home/dev/.nvm",
        null,
    ));
}
