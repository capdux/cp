// Tests for global-directory (npm/global-directory@5.0.0)
const std = @import("std");
import { mkdirAll, writeFile, rmdirRecursive } from "cap:sys";
import {
    GlobalDirectoryEnv,
    untildify,
    getGlobalNpmrc,
    getYarnHomeDirectory,
    resolveGlobalDirectory,
} from "../../packages/global-directory/src/index.cp";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. untildify
    const p1 = try untildify(alloc, "~/my-npm", "/home/alice");
    defer alloc.free(p1);
    try std.testing.expectEqualStrings("/home/alice/my-npm", p1);
    const p2 = try untildify(alloc, "/opt/npm", "/home/alice");
    defer alloc.free(p2);
    try std.testing.expectEqualStrings("/opt/npm", p2);

    // 2. npm_config_prefix, yarn XDG_DATA_HOME, and pnpm PNPM_HOME
    const env1 = GlobalDirectoryEnv {
        npm_config_prefix: "~/custom-npm",
        prefix: "/opt/yarn-prefix",
        home: "/home/dev",
        xdg_data_home: "/home/dev/.xdg-data",
        pnpm_home: "/opt/pnpm-home",
        exec_path: "/usr/local/bin/node",
    };
    let gd1 = try resolveGlobalDirectory(alloc, env1);
    defer gd1.deinit(alloc);
    try std.testing.expectEqualStrings("/home/dev/custom-npm", gd1.npm.prefix);
    try std.testing.expectEqualStrings("/home/dev/custom-npm/lib/node_modules", gd1.npm.packages);
    try std.testing.expectEqualStrings("/home/dev/custom-npm/bin", gd1.npm.binaries);
    try std.testing.expectEqualStrings("/home/dev/.xdg-data/yarn", gd1.yarn.prefix);
    try std.testing.expectEqualStrings("/home/dev/.xdg-data/yarn/global/node_modules", gd1.yarn.packages);
    try std.testing.expectEqualStrings("/opt/yarn-prefix/bin", gd1.yarn.binaries);
    try std.testing.expectEqualStrings("/opt/pnpm-home", gd1.pnpm.prefix);
    try std.testing.expectEqualStrings("/opt/pnpm-home/global/5/node_modules", gd1.pnpm.packages);
    try std.testing.expectEqualStrings("/opt/pnpm-home", gd1.pnpm.binaries);

    // 3. Homebrew exec_path + root uid without FAKEROOTKEY
    const env_brew = GlobalDirectoryEnv {
        home: "/Users/dev",
        platform: "darwin",
        uid: 0,
        exec_path: "/opt/homebrew/Cellar/node/21.0.0/bin/node",
    };
    const brew_rc = (try getGlobalNpmrc(alloc, env_brew)).?;
    defer alloc.free(brew_rc);
    try std.testing.expectEqualStrings("/opt/homebrew/lib/node_modules/npm/npmrc", brew_rc);
    try std.testing.expectEqualStrings("/usr/local/share", getYarnHomeDirectory(env_brew));

    let gd_brew = try resolveGlobalDirectory(alloc, env_brew);
    defer gd_brew.deinit(alloc);
    try std.testing.expectEqualStrings("/opt/homebrew", gd_brew.npm.prefix);
    try std.testing.expectEqualStrings("/Users/dev/Library/pnpm", gd_brew.pnpm.prefix);

    // 4. Windows layout
    const env_win = GlobalDirectoryEnv {
        home: "C:/Users/Dev",
        platform: "win32",
        appdata: "C:/Users/Dev/AppData/Roaming",
        localappdata: "C:/Users/Dev/AppData/Local",
        exec_path: "C:/nodejs/node.exe",
    };
    let gd_win = try resolveGlobalDirectory(alloc, env_win);
    defer gd_win.deinit(alloc);
    try std.testing.expectEqualStrings("C:/Users/Dev/AppData/Roaming/npm", gd_win.npm.prefix);
    try std.testing.expectEqualStrings("C:/Users/Dev/AppData/Roaming/npm/node_modules", gd_win.npm.packages);
    try std.testing.expectEqualStrings("C:/Users/Dev/AppData/Roaming/npm", gd_win.npm.binaries);
    try std.testing.expectEqualStrings("C:/Users/Dev/AppData/Local/Yarn/Data", gd_win.yarn.prefix);
    try std.testing.expectEqualStrings("C:/Users/Dev/AppData/Local/Yarn/bin", gd_win.yarn.binaries);
    try std.testing.expectEqualStrings("C:/Users/Dev/AppData/Local/pnpm", gd_win.pnpm.prefix);

    // 5. Reading ~/.npmrc and pnpm rc from temp dir
    const tmp_home = "/tmp/cp_test_global_directory_home";
    rmdirRecursive(tmp_home) catch {};
    try mkdirAll("/tmp/cp_test_global_directory_home/.config/pnpm", 0o755);
    defer rmdirRecursive(tmp_home) catch {};
    try writeFile("/tmp/cp_test_global_directory_home/.npmrc", "prefix=/tmp/from-npmrc\n", 0o644);
    try writeFile("/tmp/cp_test_global_directory_home/.config/pnpm/rc", "global-dir=/tmp/pnpm-gdir\nglobal-bin-dir=/tmp/pnpm-gbin\n", 0o644);

    const env_rc = GlobalDirectoryEnv { home: tmp_home, exec_path: "/usr/local/bin/node" };
    let gd_rc = try resolveGlobalDirectory(alloc, env_rc);
    defer gd_rc.deinit(alloc);
    try std.testing.expectEqualStrings("/tmp/from-npmrc", gd_rc.npm.prefix);
    try std.testing.expectEqualStrings("/tmp/pnpm-gdir/5/node_modules", gd_rc.pnpm.packages);
    try std.testing.expectEqualStrings("/tmp/pnpm-gbin", gd_rc.pnpm.binaries);
}
